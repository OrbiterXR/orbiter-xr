# Tests

Catch2 unit tests, run by `ctest --preset windows-x64-debug`. Naming and the scenario-test contract are in [README.md](README.md).

- Register with `add_core_test_file(<Name> <core sources...>)` when the test needs only a few core files, then add any required libraries or dependencies to that target. Use `add_test_file` when the test needs the whole Orbiter library and Lua.
- Tests of CMake logic are `<Name>.cmake` scripts, registered with `add_test` to run under `cmake -P`.
- Tests run with the build root as working directory and a 30-second timeout.
- Scenario tests (`/Scenarios/Tests` driving `/Script/Tests`) are not run by ctest: they are gated on `BUILD_ORBITER_SERVER`, which nothing sets.
