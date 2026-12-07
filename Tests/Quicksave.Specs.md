# Quicksave hook executable specifications

These fixtures exercise `Orbiter::Quicksave()` through loaded plugin DLLs and inspect the `.scn` files produced by Orbiter. They are built with the Debug test targets and are not installed in release packages.

## Prepare a Debug test installation

Use a dedicated x64 Debug test installation with the candidate Orbiter executable. Build the test targets and copy these binaries from the build tree to the same relative paths in the test installation.

- `Modules\Plugin\QuicksaveSpecA.dll`
- `Modules\Plugin\QuicksaveSpecB.dll`
- `Modules\Plugin\QuicksaveSpecObserver.dll`
- `Modules\Plugin\QuicksaveSpecCopy.dll`
- `Modules\Plugin\QuicksaveSpecSequence.dll`
- `Quicksave.SpecCheck.exe`

Create `Scenarios\QuicksaveSpec` and `Scenarios\Quicksave` in the test installation. Copy `Tests\Fixtures\QuicksaveSpec\Issue36.scn` from the source checkout to `Scenarios\QuicksaveSpec\Issue36.scn` and keep it there for all cases.

Start each case in a fresh Orbiter process. Before reusing the installation, move the previous case's `callbacks.csv` and generated `Issue36` saves out of the two directories. The fixtures append to the log, and the checker uses file existence to test suppression. Preserve unrelated saves and use a fresh test installation if an existing file of uncertain origin occupies an expected output path.

Launch from the test installation root with `--scenario=QuicksaveSpec\Issue36 --paused` and one `--plugin=<name>` argument per fixture in the order shown below.

## Drive and check each case

Click the InfoBar Save control for each mixed case. Use the default Ctrl+S binding for the copy case. For the sequence case, set `Quicksave = F12` in the test installation's `keymap.cfg` before launching, then press F12 five times while paused. Restore the original binding after the case.

After each session, run the matching command from the test installation root.

```powershell
.\Quicksave.SpecCheck.exe mixed Scenarios Scenarios\QuicksaveSpec\callbacks.csv first
.\Quicksave.SpecCheck.exe mixed Scenarios Scenarios\QuicksaveSpec\callbacks.csv last
.\Quicksave.SpecCheck.exe copy Scenarios Scenarios\QuicksaveSpec\callbacks.csv
.\Quicksave.SpecCheck.exe sequence Scenarios Scenarios\QuicksaveSpec\callbacks.csv
```

The checker reads the callback log and the request markers in the saved scenarios. It checks plugin order in the mixed cases, the proposed names and save decisions, and which expected files exist. During each live run, also check Orbiter's notification. Both mixed cases suppress the default save, even when the last plugin returns `false`. The copy case shows the usual success notification. In the sequence case, only requests 3 and 5 produce a new default notification.

## Expected plugin load order

| Case | `--plugin` arguments, in order | Input requests |
| --- | --- | --- |
| Mixed, observer first | `QuicksaveSpecObserver`, `QuicksaveSpecA`, `QuicksaveSpecB` | One toolbar Save request |
| Mixed, observer last | `QuicksaveSpecA`, `QuicksaveSpecB`, `QuicksaveSpecObserver` | One toolbar Save request |
| Copy plus default | `QuicksaveSpecCopy`, `QuicksaveSpecObserver` | One mapped key request |
| Request counter | `QuicksaveSpecSequence` | Five mapped key requests |

The sequence plugin writes requests 1 and 2 to Orbiter's proposed paths and suppresses the default save, allows request 3 to use the default save, writes request 4 under `QuicksaveSpec` and suppresses the default save, then allows request 5 to use the default save. `opcSaveState` records each plugin's request number inside real scenario files, so the checker distinguishes the saved request state from a filename-only assertion.
