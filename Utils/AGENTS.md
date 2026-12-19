# Utils

Standalone developer tools, installed to `Utils/` (`meshc` and `Shipedit` to `Orbitersdk/Utils/`).

- `meshc` also runs during the build to generate mesh resource headers (for example `/Src/Vessel/Atlantis`), so a broken `meshc` breaks the build.
- `tileedit/qt` is built only when Qt5 is found; put a Qt5 installation on `CMAKE_PREFIX_PATH` (or set `Qt5_DIR`) to enable it. CI does not install Qt5, so CI never builds it.
