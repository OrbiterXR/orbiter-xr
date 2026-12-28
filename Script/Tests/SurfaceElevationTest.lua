-- Copyright (c) 2026 Douglas Beachy
-- SPDX-License-Identifier: MIT

local function fail(message)
	oapi.write_log("SurfaceElevationTest: FAILED: " .. message)
	oapi.exit(1)
end

local function assert_true(condition, message)
	if not condition then
		fail(message)
	end
end

local function touchdown_clearances(v, body)
	local clearances = {}
	local count = v:get_touchdownpointcount()
	assert_true(count >= 3, v:get_name() .. " has fewer than three touchdown points")

	for i = 0, count - 1 do
		local point = v:get_touchdownpoints(i)
		local equ = oapi.global_to_equ(body, v:local2global(point.pos))
		local elevation = oapi.surface_elevation(body, equ.lng, equ.lat, 25)
		clearances[#clearances + 1] = equ.rad - elevation - oapi.get_size(body)
	end

	return clearances
end

local function phobos_mars_discrimination(v, phobos)
	local mars = oapi.get_objhandle("Mars")
	assert_true(mars ~= nil, "Mars body is missing")
	local phobos_size = oapi.get_size(phobos)
	local discriminating_support = false
	local sample = nil
	local count = v:get_touchdownpointcount()

	for i = 0, count - 1 do
		local point = v:get_touchdownpoints(i)
		local equ = oapi.global_to_equ(phobos, v:local2global(point.pos))
		local phobos_elevation = oapi.surface_elevation(phobos, equ.lng, equ.lat, 25)
		local mars_elevation = oapi.surface_elevation(mars, equ.lng, equ.lat, 25)
		local phobos_clearance = equ.rad - phobos_elevation - phobos_size
		local zero_elevation_clearance = equ.rad - phobos_size
		local mars_sampled_clearance = equ.rad - mars_elevation - phobos_size

		-- The -2 m tile clears this vertex while the zero-elevation sphere buries it.
		if math.abs(phobos_elevation + 2.0) < 0.001
			and math.abs(mars_elevation - 150.0) < 0.001
			and phobos_clearance > 0.02
			and zero_elevation_clearance < -0.5
			and mars_sampled_clearance < -10.0 then
			discriminating_support = true
		end

		if sample == nil or mars_sampled_clearance < sample.mars_clearance then
			sample = {
				longitude = equ.lng,
				latitude = equ.lat,
				phobos_elevation = phobos_elevation,
				mars_elevation = mars_elevation,
				phobos_clearance = phobos_clearance,
				zero_elevation_clearance = zero_elevation_clearance,
				mars_clearance = mars_sampled_clearance
			}
		end
	end

	return discriminating_support, sample
end

local function minimum(values)
	local result = values[1]
	for i = 2, #values do
		result = math.min(result, values[i])
	end
	return result
end

local function check_static_flight_state(vessel_name, surface_name, gravity_name)
	local v = vessel.get_interface(vessel_name)
	local surface = oapi.get_objhandle(surface_name)
	assert_true(v ~= nil, "missing vessel " .. vessel_name)
	assert_true(surface ~= nil, "missing surface body " .. surface_name)
	assert_true(v:get_surfaceref() == surface, vessel_name .. " has an unexpected surface reference")
	assert_true(not v:get_groundcontact(), vessel_name .. " started in ground contact")

	local relative_position = v:get_relativepos(surface)
	local radial_speed = vec.dotp(v:get_relativevel(surface), vec.unit(relative_position))
	assert_true(math.abs(radial_speed - 2.70) < 0.2,
		vessel_name .. " does not have the measured 2.70 m/s radial launch speed")

	local clearances = touchdown_clearances(v, surface)
	local minimum_clearance = minimum(clearances)
	assert_true(minimum_clearance > 0.02,
		vessel_name .. " touchdown points are not clear of " .. surface_name)
	if surface_name == "Phobos" then
		local is_discriminating, sample = phobos_mars_discrimination(v, surface)
		if not is_discriminating then
			fail(string.format(
				"no support matches Phobos -2 m, Mars +150 m, clearances >0.02/<-0.5/<-10 m; " ..
				"lng=%.9f deg lat=%.9f deg elev=%.6f/%.6f m clear=%.6f/%.6f/%.6f m",
				math.deg(sample.longitude),
				math.deg(sample.latitude),
				sample.phobos_elevation,
				sample.mars_elevation,
				sample.phobos_clearance,
				sample.zero_elevation_clearance,
				sample.mars_clearance))
		end
	end
	local origin = oapi.global_to_equ(surface, v:get_globalpos())
	local origin_elevation = oapi.surface_elevation(surface, origin.lng, origin.lat, 25)
	local origin_agl = origin.rad - origin_elevation - oapi.get_size(surface)
	assert_true(origin_agl < 2.0 * v:get_size(),
		vessel_name .. " started outside the surface-force evaluation band")

	local gravity = v:get_gravityref()
	assert_true(gravity ~= nil and oapi.get_objname(gravity) == gravity_name,
		vessel_name .. " has an unexpected gravity reference")

	return {
		vessel = v,
		surface = surface,
		surface_name = surface_name,
		origin_agl = origin_agl,
		minimum_clearance = minimum_clearance,
		initial_radial_speed = radial_speed
	}
end

local function check_published_state(case, label)
	assert_true(not case.vessel:get_groundcontact(),
		case.vessel:get_name() .. " reported ground contact with touchdown points initially clear (" .. label .. ")")
	local radial_speed = vec.dotp(case.vessel:get_relativevel(case.surface),
		vec.unit(case.vessel:get_relativepos(case.surface)))
	assert_true(radial_speed - case.initial_radial_speed < 0.2,
		case.vessel:get_name() .. " gained radial speed while clear of the surface (" .. label .. ")")
	if case.surface_name == "Phobos" then
		assert_true(math.abs(radial_speed - case.initial_radial_speed) < 0.2,
			"Phobos launch speed changed beyond the expected gravity effect (" .. label .. ")")
	else
		assert_true(radial_speed > 0.2,
			"Earth launch did not remain in upward free flight (" .. label .. ")")
	end
end

oapi.set_tacc(1)
oapi.write_log("SurfaceElevationTest: checking static Phobos/Mars and Earth free-flight fixtures")
local phobos = check_static_flight_state("PB-Phobos", "Phobos", "Mars")
local earth = check_static_flight_state("PB-Earth", "Earth", "Earth")
local fixture_simt = oapi.get_simtime()
for _, case in ipairs({phobos, earth}) do
	oapi.write_log(string.format(
		"SurfaceElevationTest: initial geometry vessel=%s origin-agl=%.6f m minimum-support-clearance=%.6f m radial-speed=%.6f m/s",
		case.vessel:get_name(), case.origin_agl, case.minimum_clearance, case.initial_radial_speed))
end

proc.skip()
local first_frame_simt = oapi.get_simtime()
oapi.write_log(string.format(
	"SurfaceElevationTest: first-frame timing fixture-simt=%.6f s sample-simt=%.6f s elapsed=%.6f s",
	fixture_simt, first_frame_simt, first_frame_simt - fixture_simt))
check_published_state(phobos, "first published frame")
check_published_state(earth, "first published frame")

proc.wait_simdt(0.2)
check_published_state(phobos, "0.2 seconds")
check_published_state(earth, "0.2 seconds")

oapi.write_log("Surface elevation regression passed")
oapi.write_log("=== All tests passed ===")
oapi.exit(0)
