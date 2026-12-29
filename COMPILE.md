# Building OrbiterXR

OrbiterXR builds on 64-bit Windows with MSVC, CMake and Ninja. The presets in `CMakePresets.json` are the supported way to configure, build and test. This guide covers what to install first, the build options, and what a source build does not include: SPICE kernels, planetary textures and documentation tools.

## Prerequisites

| Tool | Notes |
| --- | --- |
| Visual Studio 2022 or later | CI builds with Visual Studio 2022. We've also built and tested OrbiterXR locally with Visual Studio 2026. Install the **Desktop development with C++** workload. For the Date and Shipedit tools, also select the **C++ MFC** component (`Microsoft.VisualStudio.Component.VC.ATLMFC`) on the **Individual Components** tab; without it those two tools are skipped with a warning. |
| CMake 3.21 or later, and Ninja | The preset file format needs CMake 3.21. Both are included in Visual Studio's **C++ CMake tools for Windows** component; standalone installs also work if they are on `PATH`. |
| Git | Needed to clone the repository and to fetch dependencies during the first configure. |
| DirectX SDK (June 2010) | Required. The D3D9 graphics client needs it, and the build does not work without that client. |

### DirectX SDK

Download the [DirectX SDK (June 2010)](https://www.microsoft.com/en-us/download/details.aspx?id=6812).

If the installer fails with an S1023 error, this is a known bug. The files are usually still extracted to `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`.

`cmake/FindDXSDK.cmake` resolves the SDK root in this order:

1. A `DXSDK_DIR` value already in the CMake cache, for example from `-DDXSDK_DIR=<path>`, is used as given, without a check. Point it at the SDK root.
2. The default install path, `C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)`, if it contains `Include/d3dx9.h`.
3. The `DXSDK_DIR` environment variable, which the SDK installer sets, if it points to a folder that contains `Include/d3dx9.h`.

CMake caches the result, so pass `-DDXSDK_DIR=<path>` to point an existing build directory at a different SDK.

## Getting the source

```bat
git clone https://github.com/OrbiterXR/orbiter-xr.git
cd orbiter-xr
```

The clone is large (about 600 MB). The repository has no Git submodules, so `--recursive` is not needed.

The first configure needs network access. CMake `FetchContent` downloads Lua, zlib, Dear ImGui, ImPlot and Tracy from GitHub, plus Catch2 when `ORBITER_MAKE_TESTS` is `ON`. The sources land in the `_deps` folder of the build directory, so a new build directory downloads them again. The `windows-x64-tracy` preset also downloads the Tracy profiler's own dependencies during the build.

## Configure, build and test

Run the commands from an **x64 Native Tools Command Prompt for Visual Studio**. The presets select Ninja and `cl`, so `cl` must be on `PATH`.

```bat
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
```

Visual Studio can also open the repository folder: it reads `CMakePresets.json` and lists the presets as configurations.

Every `windows-x64-*` preset configures with Ninja and `cl`, builds in `out/build/<preset>`, and sets `ORBITER_MAKE_DOC=OFF`.

| Preset | Configuration | Build and test presets | Use |
| --- | --- | --- | --- |
| `windows-x64-debug` | Debug | yes | Day-to-day development. |
| `windows-x64-release` | Release | yes | Optimized build, the one CI builds by default. |
| `windows-x64-asan` | Debug with `ORBITER_SANITIZER=address` | yes | AddressSanitizer runs. Needs the **C++ AddressSanitizer** component (`Microsoft.VisualStudio.Component.VC.ASAN`). |
| `windows-x64-coredll` | Debug with `ORBITER_CORE_DLL=ON` | yes | The core as `OrbiterCore.dll` instead of part of `Orbiter.exe`. |
| `windows-x64-tracy` | Release with `ORBITER_TRACY_PROFILER=ON` | no, configure only | Profiling with Tracy. Build with `cmake --build out/build/windows-x64-tracy` and test with `ctest --test-dir out/build/windows-x64-tracy`. |

Pass extra options with `-D` on the configure command, for example `cmake --preset windows-x64-release -DORBITER_MAKE_TESTS=OFF`.

## Build tree and install

`out/build/<preset>` is a runnable tree once the [SPICE kernels](#spice-kernels) are in place: it holds `Orbiter.exe`, the modules, and the asset folders copied from the source tree. Edit the source copies, never the copies under `out/`.

To lay out a release tree, install it:

```bat
cmake --install out/build/windows-x64-release --prefix out/install
```

The files go into `out/install/Orbiter`. Without `--prefix`, the install goes to `out/install/<preset>/Orbiter`. The install copies the `Kernels` folder from the source tree, not from the build tree, so SPICE kernels extracted into `out/build/<preset>` do not reach it; extract them into the installed `Kernels` folder as well, as described in [SPICE kernels](#spice-kernels).

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `ORBITER_BUILD_D3D9CLIENT` | `ON` | Builds the D3D9 graphics client; needs the DirectX SDK. Keep it `ON`: with `OFF` the build currently fails, because the Lua interpreter includes `gcCoreAPI.h`, which only the D3D9 client project generates. |
| `ORBITER_BUILD_XRSOUND` | `ON` | Builds the XRSound module, which adds sound. |
| `ORBITER_CORE_DLL` | `OFF` | Builds the core as `OrbiterCore.dll` and `Orbiter.exe` as a thin launcher for it. The SDK's `Orbiter.lib` then imports from `OrbiterCore.dll`. Add-on binaries built against `Orbiter.exe` do not load in such a build. |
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

- Set the `ORBITER_PLANET_TEXTURE_INSTALL_DIR` environment variable before configuring. It takes precedence over `-D`. `setx` does not change the current prompt, so open a new one afterwards.
- Add or edit `PlanetTexDir = <path>` in the build tree's `Orbiter.cfg`. A default build has no such entry.

When the folder differs from the default, configure writes `Orbiter.cfg` with `PlanetTexDir` into the build tree, and `cmake --install` copies that file into the install tree.

## SPICE kernels

Running Orbiter from a source build requires the SPICE kernels. Every body in the solar system uses the `spice` celestial-body module (`spice.dll`), configured by `Src/Celbody/SPICE/Config/*.cfg`, and `Sun.cfg` loads `Kernels\orbiter.bsp`. When a kernel fails to load, `spice.dll` shows an error and Orbiter exits. The build and `ctest` do not need the kernels.

The repository's `Kernels` folder holds only the small kernel files; `orbiter.bsp` is not among them. CI builds that publish artifacts (the release and manual PR build workflows) download the rest and extract both archives into the packaged `Kernels` folder. A local build does not do this.

For a source build, download these 7-zip archives (`Kernels.7z` is over 1 GB) and extract both into the `Kernels` folder next to `Orbiter.exe`:

- https://cdn.openorbiter.space/spice/Kernels.7z
- https://cdn.openorbiter.space/spice/Textures.7z

## Building documentation

Pass `-DORBITER_MAKE_DOC=ON` at configure time. The documentation is built as part of the normal build, so install every tool below first. Configure stops when Doxygen is missing, and, while `ORBITER_BUILD_XRSOUND` is `ON`, when pandoc or `xelatex` is missing.

| Output | Tools |
| --- | --- |
| User Manual, Technical Reference and Developer Manual (PDF) | LaTeX with `pdflatex` and `bibtex`, for example [MiKTeX](https://miktex.org/download). |
| XRSound User Manual (PDF), built only while `ORBITER_BUILD_XRSOUND` is `ON` | [pandoc](https://pandoc.org/installing.html) and `xelatex`. Set `XRSOUND_PDF_ENGINE` to use another XeLaTeX-compatible engine. |
| SDK API reference (CHM and PDF) | [Doxygen](https://www.doxygen.nl/index.html) and HTML Help Workshop for the CHM; LaTeX with `pdflatex` and `makeindex` for the PDF. Without LaTeX the build skips the PDF, but `cmake --install` still expects it. |
| Orbiter help, scenario descriptions, vessel and plugin help, and the Lua script reference (CHM) | HTML Help Workshop (`hhc.exe`), normally in `C:\Program Files (x86)\HTML Help Workshop`. |

CMake finds `pdflatex`, `bibtex` and `makeindex` on `PATH` or in the usual MiKTeX folders, but finds `xelatex` on `PATH` only. With MiKTeX, put its `miktex\bin\x64` folder on `PATH`; CI adds `C:\Program Files\MiKTeX\miktex\bin\x64`. The manuals use the `NotoSansMono-TLF` font family, which CI gets from the MiKTeX `noto` package: let MiKTeX install missing packages on the fly, or install `noto` first.

The CMake files already run LaTeX and HTML Help steps one at a time. If a documentation step still fails, repeat the build with `--jobs 1`.

## Troubleshooting

- **`DirectX SDK not found` at configure time:** see [DirectX SDK](#directx-sdk).
- **`spice.dll: <body> - Couldn't load kernel`, then Orbiter exits:** the SPICE kernels are missing; see [SPICE kernels](#spice-kernels).
