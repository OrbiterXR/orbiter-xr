# Scenario base integration tests

The Catch2 target Orbiter.ScenarioBasePolicy checks the shared ReadPosition helper.
The ScenarioBase tests use the simulator and saved scenarios.

## Prerequisites

Build the normal x64 tree, including the noninstalled
ScenarioBaseLegacySpec plugin, and install the SPICE kernels in the build tree
as described in COMPILE.md. The tests use the shared scenario launcher and
its isolated configuration. No environment variable or separate installation
is required.

For example, run from the configured Debug build directory. CI also runs these tests in Release.

```powershell
ctest -R '^ScenarioBase[.]' --output-on-failure
ctest -R '^ScenarioBase[.]reload$' --output-on-failure
```

CTest runs 01 automatically when reload is selected. The producer writes its
verified saved scenario to Testing/ScenarioBase/saved-01.scn. Each run
recreates Testing/Scenarios and leaves the latest saved scenario there.
Simulator tests skip when the kernels are missing and share the scenario
session lock. The legacy and pad cases load ScenarioBaseLegacySpec.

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
