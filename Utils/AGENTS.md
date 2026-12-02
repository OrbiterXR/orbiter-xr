# Utils

Standalone developer tools, installed to `Utils/`.

- `meshc` also runs during the build to generate mesh resource headers (for example `/Src/Vessel/Atlantis`), so a broken `meshc` breaks the build.
- `plsplit` and `tileedit/qt` are separate CMake projects driven by `ExternalProject_Add`; `tileedit` needs Qt5 (`Qt5_x64_DIR`).
