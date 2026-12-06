# Quicksave hook executable specifications

These fixtures exercise `Orbiter::Quicksave()` through loaded plugin DLLs and inspect the `.scn` files produced by Orbiter. They are built with the Debug test targets and are not installed in release packages.

## Prepare a Debug test installation

Build the test targets, then copy these files from the build tree into the Debug Orbiter test installation:

- `Modules\Plugin\QuicksaveSpecA.dll`
- `Modules\Plugin\QuicksaveSpecB.dll`
- `Modules\Plugin\QuicksaveSpecObserver.dll`
- `Modules\Plugin\QuicksaveSpecCopy.dll`
- `Modules\Plugin\QuicksaveSpecSequence.dll`
- `Quicksave.SpecCheck.exe`
- `Tests\Fixtures\QuicksaveSpec\Issue36.scn` (stage it to `Scenarios\QuicksaveSpec\Issue36.scn` in the test installation)

Create `Scenarios\QuicksaveSpec` and ensure `Scenarios\Quicksave` exists. Keep both directories empty at the start of each case; `callbacks.csv` is appended to and saved scenarios are never removed by the checker. Start Orbiter with its working directory set to the test installation root, load the listed plugins in the stated order, and open `Scenarios\QuicksaveSpec\Issue36.scn`.

## Drive and check each case

Use the InfoBar Save toolbar control for the mixed case with the observer loaded first. Repeat in a fresh session with it loaded last. The sequence case uses the mapped Quicksave command while paused; map it to a non-default key before the run and send that physical key through the normal keymap. The copy case uses the same mapped input. The input driver must not invoke `opcQuicksave` or reproduce its dispatch.

From the Orbiter root, run:

```powershell
.\Quicksave.SpecCheck.exe mixed Scenarios Scenarios\QuicksaveSpec\callbacks.csv first
.\Quicksave.SpecCheck.exe mixed Scenarios Scenarios\QuicksaveSpec\callbacks.csv last
.\Quicksave.SpecCheck.exe copy Scenarios Scenarios\QuicksaveSpec\callbacks.csv
.\Quicksave.SpecCheck.exe sequence Scenarios Scenarios\QuicksaveSpec\callbacks.csv
```

Run each checker only after its corresponding session has finished, and supply the expected observer order for mixed runs. Each checker validates the callback order, exact proposed names and return decisions, custom saves, request markers inside actual Orbiter scenario files, and whether default files were created or skipped. The mixed case also verifies that callbacks returning `false` are still reached after an earlier plugin requested suppression. Check the visible Orbiter notification during the live run: there should be none when all callbacks return `true`, and the default success notification should appear when the default save is allowed.

## Expected plugin load order

| Case | `--plugin` arguments, in order | Input requests |
| --- | --- | --- |
| Mixed, observer first | `QuicksaveSpecObserver`, `QuicksaveSpecA`, `QuicksaveSpecB` | One toolbar Save request |
| Mixed, observer last | `QuicksaveSpecA`, `QuicksaveSpecB`, `QuicksaveSpecObserver` | One toolbar Save request |
| Copy plus default | `QuicksaveSpecCopy`, `QuicksaveSpecObserver` | One mapped key request |
| Request counter | `QuicksaveSpecSequence` | Five mapped key requests |

The sequence plugin writes requests 1 and 2 to Orbiter's proposed paths and suppresses the default save, allows request 3 to use the default save, writes request 4 under `QuicksaveSpec` and suppresses the default save, then allows request 5 to use the default save. `opcSaveState` records each plugin's request number inside real scenario files, so the checker distinguishes the saved request state from a filename-only assertion.
