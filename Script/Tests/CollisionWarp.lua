-- SPDX-License-Identifier: MIT

-- Check that the vessels remain nearby after several seconds of free flight.
proc.wait_simdt(6)
local station = vessel.get_interface("Station")
local nearby = vessel.get_interface("Nearby")
if not station or not nearby then
	oapi.write_log("CollisionWarp: missing background vessels")
	oapi.exit(1)
end

local p = oapi.get_relativepos(nearby:get_handle(), station:get_handle())
local v = oapi.get_relativevel(nearby:get_handle(), station:get_handle())
local distance = math.sqrt(p.x*p.x + p.y*p.y + p.z*p.z)
local radialSpeed = (p.x*v.x + p.y*v.y + p.z*v.z) / distance
local radiusSum = station:get_size() + nearby:get_size()
oapi.write_log(string.format("CollisionWarp: sizes %.3f + %.3f, distance %.3f, radial speed %.6f",
	station:get_size(), nearby:get_size(), distance, radialSpeed))
if radiusSum ~= 20 or distance <= radiusSum or distance >= radiusSum + 5 then
	oapi.write_log("CollisionWarp: background vessels outside the intended broad phase")
	oapi.exit(1)
end
oapi.set_tacc(10)
proc.wait_simdt(2)

local warp = oapi.get_tacc()
if warp ~= 10 then
	oapi.write_log("CollisionWarp: expected warp 10, got " .. tostring(warp))
	oapi.exit(1)
end

oapi.write_log("=== All tests passed ===")
oapi.exit(0)
