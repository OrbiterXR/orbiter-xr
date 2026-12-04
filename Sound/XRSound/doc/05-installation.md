# Installation

This section explains how to enable XRSound 4.1 in either simulator.

1. Install [OrbiterXR 2027 or 64-bit Orbiter 2024](https://github.com/OrbiterXR/orbiter-xr/releases).
2. Install the x64 [Microsoft Visual C++ Redistributable](https://support.microsoft.com/en-us/topic/the-latest-supported-visual-c-downloads-2647da03-1eea-4433-9aff-95f26a218cc0) files (latest version).
3. OrbiterXR 2027 includes XRSound 4.1. For Orbiter 2024, unzip the compatible x64 XRSound package into your `$ORBITER_ROOT` (e.g., `C:\OrbiterXR`) directory.
4. Start the simulator to open the Launchpad.
5. Click the *Modules* button.
6. Click the checkbox next to *XRSound* in the *Sound module for Orbiter* section to activate XRSound.

*Note: if you previously installed the OrbiterSound module, deactivate it by unchecking it in the same section. Otherwise, its default vessel sounds will conflict with XRSound's default vessel sounds. However, you can install Face's [SoundBridge](https://alteaaerospace.com/ccount/click.php?id=65) module to seamlessly route OrbiterSound calls to XRSound if you have vessels installed that require OrbiterSound.*

Now run Orbiter and load any of the launch scenarios; you should hear an audio greeting voice callout when the simulation starts. If you don't, look at `$ORBITER_ROOT\XRSound.log` for error or warning messages. Sound engine and sound file errors are also written to `$ORBITER_ROOT\Orbiter.log`.
