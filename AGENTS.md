# OrbiterXR

x64-only fork of the Orbiter space flight simulator: C++ (MSVC), CMake, Lua scripting.

## Build and test

Run from an MSVC x64 developer shell; the presets use Ninja and `cl`.

```sh
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
```

- Use only the `windows-x64-*` presets.
- Register new automated tests in the standard CI build. Use `add_scenario_test` for simulator tests. Run the affected tests with the normal CTest configuration and verify each expected test ran and passed without manual setup beyond CI prerequisites. When a PR build is available, check the job log for the exact revision and test names. Report missing, skipped or unverified tests even if the job is green.
- `out/build/<preset>` is a runnable tree: `Orbiter.exe` plus the asset folders copied in.
- The D3D9 client needs the legacy DirectX SDK (`DXSDK_Jun10`): set `DXSDK_DIR` or pass `-DDXSDK_DIR=<path>`.
- Install a release layout with `cmake --install out/build/<preset> --prefix out/install`.
- Only release builds pass `-DORBITER_VERSION=MAJOR.MINOR.PATCH[-prerelease]` (e.g. `2027.1.0-beta1`); without it the build identifies as `OrbiterXR (development)`. The value stays in the CMake cache: pass `-DORBITER_VERSION=` to turn a reused build directory back into a development build.

## Conventions

- Prefix documentation commit and pull request titles with `[DOCS]`, followed by a space and a short summary.
- Follow `.editorconfig`: tabs in C/C++, two spaces in CMake.
- Asset folders (`Config`, `Meshes`, `Textures`, `Scenarios`, `Flights`, `Kernels`, `GravityModels`, `BinAssets`) are copied verbatim into the build tree; edit the source copy, never `out/`.
- Licenses differ by folder: MIT by default, LGPL-3.0 in `OVP/D3D9Client`.

## Folder guides

`Src`, `OVP`, `Orbitersdk`, `Extern`, `Sound`, `Utils`, `Tests`, `Script`, `Doc`, `cmake` and `.github` each have an `AGENTS.md`.
