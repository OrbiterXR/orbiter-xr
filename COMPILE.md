# Building OrbiterXR

OrbiterXR builds on 64-bit Windows with MSVC, CMake and Ninja. The presets in `CMakePresets.json` are the supported way to configure, build and test. This guide covers what to install first, the build options, and the optional pieces: planetary textures, SPICE kernels and documentation.

## Prerequisites

| Tool | Notes |
| --- | --- |
| Visual Studio 2022 or later | CI builds with Visual Studio 2022. Install the **Desktop development with C++** workload and, on the **Individual Components** tab, the **C++ MFC** component (`Microsoft.VisualStudio.Component.VC.ATLMFC`). |
| CMake 3.21 or later, and Ninja | The preset file format needs CMake 3.21. Both are included in Visual Studio's **C++ CMake tools for Windows** component; standalone installs also work if they are on `PATH`. |
| Git | Needed to clone the repository and to fetch dependencies during the first configure. |
| DirectX SDK (June 2010) | Needed only for the D3D9 graphics client, which is built by default. |

### DirectX SDK

Download the [DirectX SDK (June 2010)](https://www.microsoft.com/en-us/download/details.aspx?id=6812).

If the installer fails with an S1023 error, this is a known bug. The files are usually still extracted to `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`.

`cmake/FindDXSDK.cmake` looks for `Include/d3dx9.h` under the SDK root, in this order:

1. The `DXSDK_DIR` CMake cache entry, set with `-DDXSDK_DIR=<path>`.
2. The default install path, `C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)`.
3. The `DXSDK_DIR` environment variable, which the SDK installer sets.

CMake caches the result, so pass `-DDXSDK_DIR=<path>` to point an existing build directory at a different SDK.

To build without the SDK, pass `-DORBITER_BUILD_D3D9CLIENT=OFF`. That skips the D3D9 client, the only graphics client in the repository.

## Getting the source

```bat
git clone https://github.com/OrbiterXR/orbiter-xr.git
cd orbiter-xr
```

The clone is large (about 600 MB). The repository has no Git submodules, so do not use `--recursive`.

The first configure needs network access. CMake `FetchContent` downloads Lua, zlib, Dear ImGui, ImPlot and Tracy from GitHub, plus Catch2 when `ORBITER_MAKE_TESTS` is `ON`. The sources land in the `_deps` folder of the build directory, so a new build directory downloads them again.

## Configure, build and test

Run the commands from an **x64 Native Tools Command Prompt for Visual Studio**. The presets select Ninja and `cl`, so `cl` must be on `PATH`.

```bat
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
```

Visual Studio can also open the repository folder: it reads `CMakePresets.json` and lists the presets as configurations.

Every preset configures with Ninja and `cl`, builds in `out/build/<preset>`, and sets `ORBITER_MAKE_DOC=OFF`.

| Preset | Configuration | Build and test presets | Use |
| --- | --- | --- | --- |
| `windows-x64-debug` | Debug | yes | Day-to-day development. |
| `windows-x64-release` | Release | yes | Optimized build, the one CI builds by default. |
| `windows-x64-asan` | Debug with `ORBITER_SANITIZER=address` | yes | AddressSanitizer runs. Needs the **C++ AddressSanitizer** component (`Microsoft.VisualStudio.Component.VC.ASAN`). |
| `windows-x64-tracy` | Release with `ORBITER_TRACY_PROFILER=ON` | no, configure only | Profiling with Tracy. Build with `cmake --build out/build/windows-x64-tracy` and test with `ctest --test-dir out/build/windows-x64-tracy`. |

Pass extra options with `-D` on the configure command, for example `cmake --preset windows-x64-release -DORBITER_BUILD_D3D9CLIENT=OFF`.

## Build tree and install

`out/build/<preset>` is a runnable tree: it holds `Orbiter.exe`, the modules, and the asset folders copied from the source tree. Edit the source copies, never the copies under `out/`.

To lay out a release tree, install it:

```bat
cmake --install out/build/windows-x64-release --prefix out/install
```

The files go into `out/install/Orbiter`. Without `--prefix`, the install goes to `out/install/<preset>/Orbiter`.

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `ORBITER_BUILD_D3D9CLIENT` | `ON` | Builds the D3D9 graphics client. Needs the DirectX SDK. |
| `ORBITER_BUILD_XRSOUND` | `ON` | Builds the XRSound module, which adds sound. |
| `ORBITER_MAKE_DOC` | `OFF` | Builds the documentation; see [Building documentation](#building-documentation). |
| `ORBITER_MAKE_TESTS` | `ON` | Builds the unit tests that `ctest` runs. Fetches Catch2. |
| `ORBITER_SANITIZER` | `OFF` | Sanitizer to build with: `address` (AddressSanitizer) or `leak` (MSVC CRT debug heap). |
| `ORBITER_TRACY_PROFILER` | `OFF` | Builds with Tracy profiler support. |
| `ORBITER_PLANET_TEXTURE_INSTALL_DIR` | `<build dir>/Textures` | Folder with the planetary textures; see [Planetary textures](#planetary-textures). |
| `ORBITER_VERSION` | empty | Release version, `MAJOR.MINOR.PATCH[-prerelease]`, for example `2027.1.0-beta1`. Empty gives a development build named `OrbiterXR (development)`. The value stays in the CMake cache, so pass `-DORBITER_VERSION=` to turn a reused build directory back into a development build. |
| `DXSDK_DIR` | detected | Root of the DirectX SDK; see [DirectX SDK](#directx-sdk). |
| `Qt5_x64_DIR` | not set | Root of a 64-bit Qt 5 installation. The tile editor (`tileedit`) is built only when Qt 5 is found. |

## Planetary textures

The repository does not include the planetary textures for most celestial bodies. A source build uses the `Textures` folder of its own build tree unless it is pointed elsewhere, so install the textures once with the steps in the [README installation section](README.md#installation) and point the build at that folder. Keep the simulator installation and the Git checkout in separate directories.

For an installation in `C:\OrbiterXR`:

```bat
cmake --preset windows-x64-debug -DORBITER_PLANET_TEXTURE_INSTALL_DIR=C:/OrbiterXR/Textures
```

Other ways to set the folder:

- Set the `ORBITER_PLANET_TEXTURE_INSTALL_DIR` environment variable before configuring, for example with `setx`. It takes precedence over `-D`.
- Edit the `PlanetTexDir` entry in `Orbiter.cfg` after building.

When the folder differs from the default, configure writes `Orbiter.cfg` with `PlanetTexDir` into the build tree, and `cmake --install` copies that file into the install tree.

## SPICE kernels

The SPICE celestial-body modules load kernels from the `Kernels` folder at runtime, for example `Kernels\orbiter.bsp`. The repository's `Kernels` folder holds only the small kernel files. The release workflow downloads the rest and extracts both archives into the packaged `Kernels` folder. A local build does not do this.

To run a source build with the SPICE bodies, download these 7-zip archives (`Kernels.7z` is over 1 GB) and extract both into the `Kernels` folder next to `Orbiter.exe`:

- https://cdn.openorbiter.space/spice/Kernels.7z
- https://cdn.openorbiter.space/spice/Textures.7z

## Building documentation

Pass `-DORBITER_MAKE_DOC=ON` at configure time. The documentation is built as part of the normal build, so install every tool below first. Configure stops when Doxygen, pandoc or `xelatex` is missing.

| Output | Tools |
| --- | --- |
| User Manual, Technical Reference and Developer Manual (PDF) | LaTeX with `pdflatex` and `bibtex`, for example [MiKTeX](https://miktex.org/download). |
| XRSound User Manual (PDF) | [pandoc](https://pandoc.org/installing.html) and `xelatex`. Set `XRSOUND_PDF_ENGINE` to use another XeLaTeX-compatible engine. |
| SDK API reference (CHM, and PDF when LaTeX is found) | [Doxygen](https://www.doxygen.nl/index.html) and HTML Help Workshop for the CHM; the PDF also needs LaTeX with `pdflatex` and `makeindex`. |
| Orbiter help and scenario descriptions (CHM) | HTML Help Workshop (`hhc.exe`), normally in `C:\Program Files (x86)\HTML Help Workshop`. |

CMake finds `pdflatex`, `bibtex` and `makeindex` on `PATH` or in the usual MiKTeX folders, but finds `xelatex` on `PATH` only. With MiKTeX, make sure its `miktex\bin\x64` folder is on `PATH`; CI adds `C:\Program Files\MiKTeX\miktex\bin\x64`.

The CMake files already run LaTeX and HTML Help steps one at a time. If a documentation step still fails, repeat the build with `--jobs 1`.

## Troubleshooting

- **`cl` or Ninja not found at configure time:** start from an x64 Native Tools Command Prompt for Visual Studio, not a plain shell.
- **`DirectX SDK not found`:** set `DXSDK_DIR` or pass `-DDXSDK_DIR=<path>`, or pass `-DORBITER_BUILD_D3D9CLIENT=OFF`.
- **Dependency download fails during configure:** check network access and that `git` is on `PATH`, then configure again.
