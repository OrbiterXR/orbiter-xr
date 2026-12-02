# OVP

Graphics clients. Only `D3D9Client` exists; it builds to `Modules/Plugin/D3D9Client.dll` when `ORBITER_BUILD_D3D9CLIENT=ON` (the default).

- `D3D9Client` is LGPL-3.0 (`D3D9Client/LGPL.txt`), unlike the MIT core: don't copy code between it and `/Src`.
- The SDK header `gcCoreAPI.h` is generated from `D3D9Client/gcCore.h` and `gcCore.cpp`; edit those.
- Shaders in `D3D9Client/shaders/` are copied to `Modules/D3D9Client` and compiled at runtime, so shader errors show up only when Orbiter runs.
