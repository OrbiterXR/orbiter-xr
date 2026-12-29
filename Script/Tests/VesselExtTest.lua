-- SPDX-License-Identifier: MIT

-- The vessel module of the scenario does the checking and logs the success line
-- that the test requires (Scenario.VesselExt, Scenario.VesselLegacyCallbacks); this script only gives it time to run.
proc.wait_simdt(3)
oapi.exit(0)
