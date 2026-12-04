# Using the XRSound C++ APIs to Add Sounds to a Module

As of XRSound version 2.0, you can also play sounds from an Orbiter *module*, such as an MFD or other type of Orbiter plugin. Adding sounds to a module is exactly the same as adding sounds to a vessel except for the following differences:

- You create an instance of an XRSound object that is tied to an arbitrary ID, rather than an Orbiter `VESSEL` object, by calling the `XRSound::CreateInstance(const char *pUniqueModuleName)` method from your module's `clbkSimulationStart` method.

  Your module should *always* call `XRSound::CreateInstance` from your module's `clbkSimulationStart` method, and it should also delete the returned `XRSound` object in your module's `clbkSimulationEnd` method. **Note that XRSoundEngine objects are only valid until `clbkSimulationEnd` finishes.**

  **Note:** Since XRSound uses the `pUniqueModuleName` value to uniquely identify which Orbiter module is calling it, it is best to pass the name of your Orbiter module's DLL here; e.g., if your custom MP3 Orbiter module is installed as `MyCoolMp3Player.dll`, it's best to pass `"MyCoolMp3Player"` as the `pUniqueModuleName` above. Technically, `pUniqueModuleName` values are arbitrary, but they must be unique within a given Orbiter installation.

- When calling `LoadWav(const int soundID, const char *pSoundFilename, const PlaybackType playbackType)`, you should pass `XRSound::PlaybackType::Global` for `playbackType`, since other values have no effect when playing sounds from an Orbiter module (as opposed to an Orbiter vessel).

- Unlike Orbiter vessels, Orbiter modules do not have the concept of default sounds or default sound groups. Therefore, for XRSound objects created via `XRSound::CreateInstance(const char *pUniqueModuleName)`:

  - `SetDefaultSoundEnabled` has no effect and always returns `false`.
  - `GetDefaultSoundEnabled` always returns `false`.
  - `SetDefaultSoundGroupFolder` has no effect and always returns `false`.
  - `GetDefaultSoundGroupFolder` always returns `nullptr`.

- There is no way to add sounds to an Orbiter module via a config file: you must use the XRSound C++ API from the module's source code.

Refer to `$ORBITER_ROOT\Orbitersdk\XRSound\XRSound.h` for more information about the XRSound SDK. For questions or support regarding XRSound, visit <http://www.orbiter-forum.com>.

## Audio debug window (developers)

OrbiterXR Debug builds with `XRSOUND_DEBUG_GUI` enabled include an Audio debug window that lists each active sound, whether it is playing, paused, or stopped, whether it loops, and its file name. The Orbiter 2024 build omits this window. Open it from Orbiter's Custom Functions list (Ctrl+F4) by selecting Audio debug.

The window uses OrbiterXR's ImGui dialogs. To build `XRSound.dll` without the window, configure CMake with `-DXRSOUND_DEBUG_GUI=OFF`. Release builds omit the window.
