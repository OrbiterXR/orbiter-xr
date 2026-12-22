<!--
Copyright (c) 2018-2026 Douglas Beachy and contributors
SPDX-License-Identifier: MIT
-->

# XRSound 4.12

XRSound adds configurable sound effects and voice callouts to Orbiter vessels that define thrusters. It includes more than 450 sounds, including those used by the DeltaGlider-XR1, XR2 Ravenstar, and XR5 Vanguard.

## What's new in XRSound 4.12

- Updated miniaudio from 0.11.23 to 0.11.26 to fix crackling during volume changes, such as when engine sounds fade as you switch between cockpit and external views.
- The update also fixes a bug that could cut off the ends of sounds and a race condition when adjusting the volume of a sound or group of sounds during playback.

## What's new in XRSound 4.11

- XRSound recreates `XRSound.log` when Orbiter starts with XRSound enabled or when you reload XRSound. This keeps the log from growing across runs. Scenario changes keep the current log.

## What's new in XRSound 4.1

### Why it matters for the XR fleet

The DeltaGlider-XR1, XR2 Ravenstar, and XR5 Vanguard can wire their existing controls to the same API available to any vessel add-on.

1. **A Master volume control in the ship.** The vessel passes its setting to XRSound and XRSound adjusts the whole ship's mix, including its music while it has focus. The API calls this level `Main`, and it starts at `MasterVolume` in `XRSound.cfg`. The old XR Master slider depended on Windows Volume Mixer, which left the slider without a working XRSound Master control under Wine. With 4.1, the slider can set `Main` directly and work under Wine on Linux.
2. **An independent ATC slider.** Set the ATC level with one API call and let XRSound adjust its built-in radio chatter, even a clip that is already playing. The ship supplies the slider value. XRSound does the mixing.
3. **Control over individual sounds.** Turn down a particular callout, switch click, or effect while leaving the rest of the ship's mix alone. Changes apply immediately, including to sounds that are already playing.

Each vessel or module has its own levels. The same C++ and Lua controls are available to other add-ons.

For C++ add-ons, check `sound->GetVersion() >= 4.1f` before using API calls introduced in XRSound 4.1.

### Other additions

- Adjust supported XRSound settings at runtime, query configured defaults, and override a loaded sound's playback type.
- Check the effective gain after the mix and playback fades, or query the duration of a loaded sound. Set pan, playback speed, or start position before playback begins. If a queued start position is beyond the end when XRSound opens the sound, playback starts at the beginning. Seeking past the known end of an active sound returns false and leaves its position intact.
- Set the `Volume` key in an `[animation_N]` section to scale that animation’s sound. The Shuttle-A auxiliary thruster pods now play a looping hydraulics sound at 30%.

### Broader XRSound testing

4.1 adds automated coverage for configuration and logging and an in-Orbiter test suite for playback, runtime settings, live volume changes, built-in sounds, pause and resume, shared music, and compatibility with older XRSound versions. The tests helped uncover additional bugs, including music continuing when focus moved to a vessel with no music folder and incorrect music gain when switching vessels while paused.

### Fixes in 4.1

- Launchpad edits to `XRSound.cfg` take effect when the next session's first sound engine is created. Removed `[SYSTEM]` settings revert to their defaults, and a successful reload clears earlier parse failures.
- Wheel chirps, rolling tire sounds, and wheel-stop callouts work when a vessel sets its landing-gear animation ID at runtime. Moving-only animations can play their configured sounds without an opening or closing sound ID.
- Custom-engine audio uses the configured thruster indices and skips indices that do not name a thruster on the vessel. An RCS sound threshold below `0` or above `1` in the config falls back to `0.05`.
- Built-in callouts keep sound files supplied by add-ons. XRSound reports a failed default-file load and keeps the slot available for a replacement. Default sounds and groups disabled in the config can also be supplied at runtime. RCS attack and closing sounds stay silent if the sustain sound is unavailable.
- `SetDefaultSoundEnabled` now returns `true` when it successfully enables or disables a default sound or group.
- `GetDefaultSoundGroupFolder` and `SetDefaultSoundGroupFolder` now find configured groups. A failed folder change leaves the previous folder and sounds active. Missing, unreadable, or empty folders produce a diagnostic. Sequential playback starts at the first file after a folder change or if a rescan invalidates the old index.
- Reloading the same file into the same vessel sound slot with a different playback type updates its fades without restarting it. Built-in and animation slots keep explicit playback-type overrides. In release builds, a vessel sound with an unsupported effective playback type stops and releases its audio resources on update.
- Calling `PlayWav` again on an active module sound applies volume and loop changes immediately. It also resumes an add-on-paused sound when the simulation is running.
- `PlayWav` treats non-finite volumes and negative values other than `UseStoredVolume` as silence. Volume setters reject invalid levels. After a sound finishes, pan, speed, and position queries return their inactive values.
- A sound paused by an add-on stays paused when the simulation resumes. Updating an already-playing sound during a simulation pause keeps it paused. Simulation pause and resume skip vessel and module sounds that have already finished.
- Shared music follows the focused vessel's volume and playback settings, including during a paused focus change. A vessel with no music folder pauses the track, which can resume at the same point on returning. Only the focused vessel can change the shared track's pan, speed, or position. MusicFolder enablement is now per vessel: earlier versions treated turning it off as a session-wide mute, while XRSound 4.1 changes only the calling vessel's setting, and another music-enabled vessel may restart the shared track when it takes focus. Destroying a vessel's sound engine no longer interrupts music for other vessels.
- Audio updates skip deleted vessels until the vessel list refreshes. XRSound frees shared music state at session end and cleans up handlers for default sounds disabled in the config.
- Earlier XRSound versions used fixed 256-byte buffers for many log messages, which could cut off long sound-file paths or other diagnostic details. XRSound 4.1 formats those messages in buffers sized to fit, so the full message reaches the log. A sound file that fails to load is reported once per session for that error instead of every time playback retries. A module sound-engine creation failure reports the affected module and the actual failure.

## Installation and configuration

OrbiterXR 2027 includes XRSound 4.12. If you have a separate XRSound ZIP, extract it into your Orbiter folder. In the Orbiter Launchpad, open **Modules** and enable **XRSound**. Start a scenario with a vessel that defines thrusters to hear the default sounds.

Edit `XRSound/XRSound.cfg` to customize or disable default sounds. Use `XRSound/XRSound-<vessel class>.cfg` for class-specific settings. For troubleshooting, copy `XRSound.log` from the Orbiter folder before restarting Orbiter or turning XRSound off and back on.

For detailed setup and configuration, see the [XRSound User Manual](../Doc/XRSound%20User%20Manual.pdf).

## Adjusting volume from an add-on

Volume levels range from `0.0` (muted) to `1.0` (full). Main starts at `MasterVolume` in the `[SYSTEM]` section of the configuration. ATC starts at `Volume` in the `[ATC]` section. Each vessel or module has its own active levels, and a new session starts from the configured values.

Use `SetVolume(VolumeType, level)` and `GetVolume(VolumeType, level)` for the master level (`Main`) and the eight category levels, `ATC`, `Engines`, `RCS`, `Effects`, `Callouts`, `CabinAmbience`, `Music`, and `Custom`. Use the `SetVolume(soundID, volume)` and `GetVolume(soundID, volume)` overloads for an individual sound. For a sound you loaded, the volume is the stored level used by `PlayWav` when you omit its volume argument. For a built-in sound, it scales the level XRSound calculates for that sound. The sound's own level, its category level, and Main all contribute to the XRSound mix.

```cpp
using VolumeType = XRSound::VolumeType;

sound->SetVolume(VolumeType::Main, 0.65f);
sound->SetVolume(VolumeType::ATC, 0.35f);
sound->SetVolume(soundID, 0.80f);
```

Here `sound` is the add-on's XRSound instance and `soundID` identifies a sound it loaded or a built-in sound. The setters return `false` if a value is invalid or the installed XRSound DLL does not support the call. To reset a level, read its configured value with `GetDefaultVolume` and pass that value to `SetVolume`. Proxies attached to the same vessel share these changes for the session. The configuration files retain their stored defaults.

In Lua, use `set_volume` and `get_volume` with `VolumeType.Main` or `VolumeType.ATC`. Use `set_soundvolume` and `get_soundvolume` with a sound ID, and `get_defaultvolume` to read the configured starting level.

### Checking the volume XRSound actually applied

`GetEffectiveVolume(soundID, volume)` reports the last linear gain applied by XRSound after the sound, category, and Main levels and any playback fades. It includes the effect of focus, view, distance, and pressure when the sound's playback type uses them. A paused sound reports its last gain. A result of `0.0` is a valid gain. An explicit playback volume above 1.0 can produce a gain above 1.0. The operating system and audio hardware can apply additional volume controls.

```cpp
float appliedGain;
if (sound->GetEffectiveVolume(soundID, appliedGain)) {
    // Read appliedGain here.
}
```

The C++ call returns `false` and leaves `appliedGain` unchanged when the sound is inactive, before XRSound has applied its first gain, or when the installed DLL lacks the query. For the shared music track, call it from the focused vessel that owns the track.

```lua
sound:set_volume(VolumeType.Main, 0.65)
sound:set_volume(VolumeType.ATC, 0.35)
sound:set_soundvolume(soundID, 0.80)
local applied_gain = sound:get_effectivevolume(soundID)
```

Lua returns `nil` when the query is unavailable.

For the full C++ API, see `Orbitersdk/XRSound/XRSound.h` in the installed Orbiter SDK. Link with the SDK's `XRSound.lib` from the same build configuration as your add-on and use the Visual Studio version that built the SDK or a newer one.

## Music credit

XRSound includes **Solar Serenity**, which plays in external views in space by default. Grzegorz Lorens (Loru on Orbiter-Forum) created and licensed the track. [Solar Serenity on Bandcamp](https://loru.bandcamp.com/track/solar-serenity)

## License

MIT License

Copyright (c) 2018-2026 Douglas Beachy and contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

[Altea Aerospace](https://www.alteaaerospace.com) · [Douglas Beachy](mailto:doug@alteaaerospace.com)
