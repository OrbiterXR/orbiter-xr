# Tests

Catch2 unit tests, run by `ctest --preset windows-x64-debug`. Naming and the scenario-test contract are in [README.md](README.md).

- Register with `add_core_test_file(<Name> <core sources...>)` when the test needs only a few core files, then add any required libraries or dependencies to that target. Use `add_test_file` when the test needs the whole Orbiter library and Lua.
- Tests of CMake logic are `<Name>.cmake` scripts, registered with `add_test` to run under `cmake -P`.
- Tests run with the build root as working directory. Unit tests have a 30-second timeout.
- Scenario tests (`/Scenarios/Tests` driving `/Script/Tests`) start Orbiter without graphics via `Scenario.Run.cmake` and have a 60-second timeout. They carry the ctest label `scenario` (`-L scenario`, `-LE scenario`), are skipped without `Kernels/orbiter.bsp` in the build tree, and are never run concurrently. A new `Scenarios/Tests/*.scn` is registered automatically; a script test must not use `--maxframes` or the other session limits. Details are in [README.md](README.md).
