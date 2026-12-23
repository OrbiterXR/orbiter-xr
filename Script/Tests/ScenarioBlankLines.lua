-- SPDX-License-Identifier: MIT

local function check(condition, message)
	if not condition then
		oapi.write_log("ScenarioBlankLines: " .. message)
		oapi.exit(1)
	end
end

check(vessel.get_count() == 2, "Expected exactly two vessels")
for index, name in ipairs({"Test-01", "Test-02"}) do
	local ship = vessel.get_interface(index - 1)
	check(ship ~= nil, "Missing vessel " .. name)
	check(ship:get_name() == name, "Unexpected vessel at index " .. (index - 1))
end

oapi.write_log("=== All tests passed ===")
oapi.exit(0)
