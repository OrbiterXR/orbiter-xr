# Orbiter integration and unit tests

## Unit tests

Unit tests are written as .cpp files in this directory and registered using `add_test_file` CMake function. Naming convention is "Module.Test.cpp"

Unit tests have a default timeout of 30 seconds for whole suite

## Export baseline

`Orbiter.Exports` fails when the set of names exported by the core (`Orbiter.exe`, or `OrbiterCore.dll` with `ORBITER_CORE_DLL=ON`) differs from `Orbiter.Exports.txt`, because add-ons import them by name. To accept an intended change, regenerate the file:

```
cmake --build --preset windows-x64-debug --target UpdateExportBaseline
```

## Integration tests

Integration tests are implemented by

1. Adding a Lua script to Script\Tests directory
1. Adding a corresponding scenario referencing this script to Scenarios\Tests directory

Lua script must:

1. Ensure test runs for limited time: the test is failed 50 seconds after Orbiter starts, so the script has to be done well before that
1. Call oapi.exit(code) when test is finished, pass non-zero return code in case of failed test, and 0 - if all tests are successful
1. Print information about execution using oapi.write_log, ending with the success line (see "Success line" below) right before `oapi.exit(0)`

### Running them

`ctest` runs every scenario in `Scenarios\Tests` as `Scenario.<name>`, plus `Scenario.SanityCheck`, which starts a stock scenario for 60 frames. All of them carry the ctest label `scenario`:

```
ctest --preset windows-x64-debug -L scenario     # only the scenario tests
ctest --preset windows-x64-debug -LE scenario    # everything else
```

Each test starts the build tree's `Orbiter.exe` with `--nographics --unpaused --cfgname=<build root\Testing\Scenario.cfg> --cfgreadonly --scenariox=<scenario>`, through `Scenario.Run.cmake`. The test passes when Orbiter exits with code 0, which `oapi.exit(0)` does, and a script test also leaves its success line in `Orbiter.log`.

- **No graphics:** `--nographics` runs Orbiter in console mode, so the tests need no GPU and no D3D9 device, whatever the configuration activates. A scenario that needs a plugin loads it on request: `Scenario.XRSoundApiTest` passes `--plugin=XRSound`.
- **Configuration:** the tests do not read the `Orbiter.cfg` of the build tree. `--cfgname` points them at a fresh build-tree copy of `Tests\Scenario.cfg`, so a developer's settings (a paused start, active plugins, demo mode) cannot change a result and the tests behave the same on every machine. Orbiter uses its built-in defaults for settings absent from the generated configuration. Add a setting to the shared file only if a test depends on it. Orbiter can rewrite the copy even with `--cfgreadonly`, so the launcher replaces it on every run. The flag remains enabled. `--unpaused` makes the session start running whatever a configuration says, because a script that waits for simulation time never finishes in a paused session. `Scenario.cfg` does not isolate settings kept elsewhere: `Scenario.GeneralApiTest` assumes Earth's default atmospheric model, Jacchia71-Gill, which `Config\Earth\Atmosphere.cfg` selects (`MODULE_ATM = EarthAtmJ71G`; the Launchpad's atmosphere page rewrites that file), not `Orbiter.cfg`.
- **Windows:** `--nographics` drops the render window only. For a scenario given on the command line Orbiter does not show its Launchpad, and it shows its console window only when it owns that window, without activating it, so a run does not take focus from the window you are working in. A critical error (a scenario that cannot be loaded, for instance) still opens a message box that waits for a click: `Scenario.Run.cmake` ends the run after 50 seconds and fails it.
- **SPICE kernels:** Orbiter cannot load any scenario without `Kernels\orbiter.bsp`, which is not in the repository (see "SPICE KERNEL MODULES AND ASSETS" in `COMPILE.md`). Without it the scenario tests are reported as skipped, not failed.
- **Planet textures:** Ordinary headless tests need no installed planet texture packs. For deterministic terrain, pass `PLANET_TEXTURE_FIXTURE <directory>` to `add_scenario_test` as `Scenario.SurfaceElevationTest` does. The launcher copies the directory contents to `Testing\PlanetTextureFixture` and prepends three settings to the build-tree copy of `Scenario.cfg`. `PlanetTexDir` points every body in the session at that directory, `ElevationMode = 1` selects linear interpolation, and `TileLoadFlags = 1` reads individual tile files only. Include the tiles the test depends on for every relevant body.
- **Audio:** `Scenario.XRSoundApiTest` plays a short sound through XRSound, which is audible on a machine with an audio device. It does not require one: miniaudio's last-resort null backend is enabled, and the test passes on CI runners. It checks the Lua bindings only; the manual in-Orbiter suite is described in `Sound\XRSound\tests\README.md`.
- **Failures:** when a test fails, the end of `Orbiter.log` from the build tree is printed with the ctest output.
- **Failure path:** `Scenario.ExitCodeIsPropagated` runs `Scenarios\Tests\Harness\ExitCodeTest`, whose script only calls `oapi.exit(1)`. It passes only when ctest sees that failing exit code, so it guards the mechanism all the other scenario tests rely on. Scenarios under `Harness` are not registered automatically.
- **Saved flight:** when a session is closed normally (not by `oapi.exit`), Orbiter writes the `(Current state)` scenario into its scenario folder, as `Scenario.SanityCheck` does at `--maxframes`. `Scenario.cfg` sets `ScenarioDir` to `Testing\Scenarios` in the build tree, which `Scenario.Run.cmake` recreates before every run as a copy of the repository's `Scenarios` folder, so the tests never write to `Scenarios\(Current state).scn`, where your own saved flight lives. The script fails a test if that file is different after the run.
- **One at a time:** every Orbiter instance writes `Orbiter.log` in the build root, and each run recreates `Testing\Scenarios`, so the tests never run concurrently.
- **Success line:** exit code 0 alone does not show that the script ran, because Orbiter can also return 0 without starting a session (`OrbiterMain` returns 0 after a failed `Orbiter::Create`). A script test therefore passes only if `Orbiter.log` also contains the line the script logs before `oapi.exit(0)`: `=== All tests passed ===`, unless `Tests\CMakeLists.txt` declares another with `SUCCESS_LOG` (`Scenario.XRSoundApiTest` does). `add_scenario_test` requires either `SUCCESS_LOG` or `NO_SUCCESS_LOG` (`Scenario.SanityCheck` has no script), so a new test cannot skip the check by accident.
- **Hung scripts:** do not add `--maxframes`, `--maxsystime` or `--maxsimtime` to a script test. Reaching one of those limits ends the session with code 0, so a script that died without calling `oapi.exit()` would pass. `Scenario.Run.cmake` stops Orbiter and fails the test after 50 seconds instead; the 60-second ctest timeout is only a backstop for a hang outside Orbiter.

### Scenario base cases

ScenarioBase.01 through .16, .reload and .legacy use the same launcher and
scenario lock. Their inputs live in ScenarioBasePolicyFixtures. The launcher
checks saved state and log warnings after a bounded frame run. Selecting
.reload automatically runs .01 first through a CTest fixture. See
[ScenarioBasePolicy.md](ScenarioBasePolicy.md) for expected results.
