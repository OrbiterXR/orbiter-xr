# Scenario base integration tests

The Catch2 target Orbiter.ScenarioBasePolicy checks the shared policy functions.
The ScenarioBase tests use the actual Debug simulator and saved scenarios.

## Prerequisites

Prepare a disposable OrbiterXR x64 Debug installation with its stock assets,
SPICE kernels and Orbiter.exe. Build ScenarioBaseLegacySpec and copy its
DLL into the disposable installation's Modules/Plugin directory. Use the project's coordinated Debug build and
XRMCP procedures. The test writes Orbiter.log and creates ScenarioBaseCTest
inside this installation. It requires exclusive use of the installation.
Never point it at a personal or shared installation. The process runs with
graphics disabled and uses a separate configuration and scenario directory.

Set the environment variable to the prepared disposable root before running
CTest from the configured Debug build directory.

```powershell
$env:ORBITERXR_SCENARIO_TEST_ROOT = 'B:\\Disposable OrbiterXR Debug'
ctest -R '^ScenarioBase[.]' --output-on-failure -j 1
Remove-Item Env:ORBITERXR_SCENARIO_TEST_ROOT
```

Without the variable the integration tests report skipped. Each test launches
one simulator process. Run individual cases with, for example,
`ctest -R '^ScenarioBase[.]04$' --output-on-failure`. Run 01 before reload
when selecting those cases separately. CTest schedules 01 before reload when
both are selected. The saved files remain under ScenarioBaseCTest/Scenarios
for inspection. Remove that directory only after the simulator has stopped
and the disposable installation is no longer needed.

## Expected results

01 saves a cross-body attached pod without the lunar BASE and reload checks
that the attachment survives. 02 and 04 load missing bases with coordinates.
03 and 05 are valid controls. 06 defaults to 0, 0. 07 supplies POS before
BASE. 08 supplies explicit 0, 0. 09 retains a valid lunar pad. 10 ignores an
unknown base and preserves the later valid lunar pad. Missing bases warn
when each BASE entry is read, with the vessel, base and body names.
Every case checks the process exit, saved vessel state and Orbiter.log.

11 supplies a partial position and defaults to 0, 0. 12 retains the last
complete position after a partial record. 13 accepts a complete position
after a partial record. 14 retains explicit zero coordinates after a nonfinite
record. The legacy test loads the noninstalled ScenarioBaseLegacySpec plugin
with case 05 and checks six API calls with seeded status, including missing,
partial, before/after, zero, and last-valid positions. The assertions test
checks the shared line patterns against complete and incomplete values.

15 requests an out-of-range lunar pad and checks for one warning and an
off-pad saved position. 16 uses an unsuffixed base as a silent off-pad control.
The legacy API fixture also checks that STATUS preserves seeded coordinates,
and that an invalid BASE clears a previously assigned base and port.
