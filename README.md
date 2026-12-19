![OrbiterXR logo](./Src/Orbiter/Bitmaps/bannerxr.png)

# OrbiterXR

OrbiterXR is a 64-bit-only fork of [Orbiter Space Flight Simulator](https://github.com/orbitersim/orbiter). It builds on Orbiter 2024 and the work of Dr. Martin Schweiger and the Orbiter community. **Oleg V. Kozlyuk** ([@DarkWanderer](https://github.com/DarkWanderer)) and **Douglas Beachy** ([@dbeachy1](https://github.com/dbeachy1)) maintain the fork.

Orbiter is a free spaceflight simulator based on Newtonian mechanics. Its playground is our solar system, and you choose what to fly and where to go. Take a historic spacecraft into Earth orbit, rendezvous with a space station, or plan a flight to another planet. Getting off the ground is the easy part. Getting where you meant to go takes practice.

## Installation

OrbiterXR requires 64-bit Windows and an x64 processor.

1. Download the Windows simulator ZIP from [OrbiterXR Releases](https://github.com/OrbiterXR/orbiter-xr/releases) and extract it to a writable folder such as `C:\OrbiterXR`.
2. Install the [standard planetary textures](https://downloads.alteaaerospace.com/Orbiter-standard-textures.zip). Extract the ZIP into the folder containing `Orbiter.exe` so its `Textures` folder merges with the existing one.
3. **Optional:** For more surface detail, download the [high-resolution textures (77.9 GB)](https://downloads.alteaaerospace.com/Orbiter-hires-textures-all.zip). Always install the standard textures first, even if you use the high-resolution pack. Only some textures have high-resolution versions. Extract the high-resolution ZIP into the same folder and allow it to replace matching files.

For more spacecraft, scenery, and scenarios, browse the [Orbiter Forum add-on directory](https://www.orbiter-forum.com/resources/).

## Building from source

Clone the OrbiterXR repository with its submodules:

```bash
git clone --recursive https://github.com/OrbiterXR/orbiter-xr.git
```

Or, using SSH:

```bash
git clone --recursive git@github.com:OrbiterXR/orbiter-xr.git
```

We build OrbiterXR with Visual Studio 2026 (MSVC), CMake, and Ninja. In the Visual Studio Installer, select **Desktop development with C++** and the **C++ MFC** component. You'll also need the **DirectX SDK (June 2010)**. See [COMPILE.md](./COMPILE.md) for setup details and the optional tools used to build the documentation.

From an **x64 Native Tools Command Prompt for Visual Studio**, configure and build with an x64 preset:

```bat
cd orbiter-xr
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
```

For a release build, use `windows-x64-release` in both commands.

### Using planetary textures with a source build

Your source build can use the `Textures` folder from an existing installation. If this is your first install, follow the [installation steps above](#installation) to get the planetary textures. Keep the simulator installation and your Git checkout in separate directories.

For example, if you installed OrbiterXR in `C:\OrbiterXR`, configure your build with:

```bat
cmake --preset windows-x64-debug -DORBITER_PLANET_TEXTURE_INSTALL_DIR=C:/OrbiterXR/Textures
```

You can also set the `ORBITER_PLANET_TEXTURE_INSTALL_DIR` environment variable before configuring CMake, or set `PlanetTexDir` in `Orbiter.cfg` after building.

## Help and discussions

Start with the **Orbiter User Manual** in `Doc/Orbiter User Manual.pdf`. Open in-game help from the **Help** button in the Orbiter Launchpad or press **Alt+F1** while flying.

For questions about installing, building, or flying OrbiterXR, visit [OrbiterXR Discussions](https://github.com/OrbiterXR/orbiter-xr/discussions).

## Contributing

See [CONTRIBUTING.md](./CONTRIBUTING.md) before opening a pull request.

## License

Orbiter is open source software distributed under the [MIT License](./LICENSE).

The D3D9Client graphics engine is licensed under the [GNU Lesser General Public License (LGPL)](./OVP/D3D9Client/LGPL.txt).
