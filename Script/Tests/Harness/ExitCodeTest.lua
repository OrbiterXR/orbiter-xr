-- Check of the scenario test harness itself: fail on purpose.
-- Scenario.ExitCodeIsPropagated passes only if this exit code reaches ctest.
oapi.write_log("ExitCodeTest: exiting with code 1 on purpose")
oapi.exit(1)
