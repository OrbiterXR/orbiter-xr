# Sound

XRSound, the sound module: sources in `XRSound/src`, runtime assets in `XRSound/assets`. Built when `ORBITER_BUILD_XRSOUND=ON` (the default) to `Modules/Plugin/XRSound.dll`.

- The config parser and `XRSoundConfigFileParser.cpp` are unit-tested by `/Tests/XRSound.Config.cpp`; extend it when changing either parser.
- The manually run in-Orbiter API suite is in `/Sound/XRSound/tests`; see its `README.md` for its opt-in scenario and run instructions. CI builds the plugin but does not run the scenario.
- The user manual is Markdown in `XRSound/doc`, built by pandoc and XeLaTeX into `Doc/XRSound User Manual.pdf` only with `-DORBITER_MAKE_DOC=ON`. Set `XRSOUND_PDF_ENGINE` to another XeLaTeX-compatible engine for a local preview. The two-digit filename prefix sets chapter order; PDF-only layout is in `doc/manual.lua`.
