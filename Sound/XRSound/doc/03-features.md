# XRSound Features

- Automatically adds default sounds for any Orbiter vessel that defines thrusters -- not just XR vessels. You can also manually assign sounds to any vessel class via its `XRSound-<vessel class>.cfg` file; e.g., `XRSound-DeltaGlider.cfg`.

- Add-on developers can play custom sounds from their Orbiter *modules* (e.g., MFDs or other plugins), not just Orbiter vessels.

- XRSound 4.1 supports vessels built against the XRSound 1.x, 2.x, 3.x, and 4.0 APIs.

- Each sound or group of sounds is fully configurable via `XRSound.cfg` and optional Orbiter vessel class-specific config files, or via the included XRSound SDK.

- Includes over 450 default sound files, including all [XR vessel](http://alteaaerospace.com/) voice callouts by actress [Sally Beaumont](http://sallybeaumont.com/) and 141 ATC callouts from STS-114 and STS-121 featuring CAPCOM [Julie Payette](http://www.asc-csa.gc.ca/eng/astronauts/canadian/former/bio-julie-payette.asp). These ATC callouts were recorded live from NASA TV and saved as 48 kHz, 16-bit mono.

- Add-on authors are free to use any of the sounds in their own vessels.

- Includes new *Solar Serenity* ambient music track created by and licensed from Grzegorz Lorens ("[Loru](https://www.orbiter-forum.com/member.php?u=1580)" on Orbiter-Forum) that plays in external views in space by default. This is configurable like any other sound. (For a lossless version of Loru's *Solar Serenity*, see [here](https://loru.bandcamp.com/track/solar-serenity).)

- All default sounds are fully configurable, including:

  - Air conditioning
  - Audio greeting voice callout on simulation start
  - Music in external views in space
  - Wind effects while landed in an atmosphere
  - Main engine sound
  - Hover engine sound
  - Retro engine sound
  - RCS sounds
  - Switch on / Switch off clicks for RCS and AF Ctrl changes
  - RCS mode change voice callouts ("Rotation", "Translation", "Off")
  - AF Ctrl mode voice callouts ("Off", "Pitch", "On")
  - Crash sound
  - Hard landing sound
  - Tire chirp on touchdown for vessels that define landing gear animation ID via their `XRSound-<class name>.cfg` file. [You can set `LogVesselAnimations = 1` in `XRSound.cfg` to log the animation IDs for all vessels as you activate each animation.]
  - Tires rolling sound; volume varies by ship velocity
  - One additional custom engine sound per vessel (e.g., the SCRAM engines in the stock DeltaGlider-S). Configurable via a given vessel class's `XRSound-<vessel class>.cfg` file.
  - Wheel brakes sound
  - Takeoff and landing voice callouts ("100 knots", "Wheels up" / "Liftoff", "You are cleared to land", "Warning: gear is up", "Touchdown", "Wheel stop", etc.)
  - Wind sound and plasma sound in flight; volume varies by dynamic pressure and distance
  - Autopilot on / off tones
  - Ambient sounds configurable by pointing to a folder in `XRSound.cfg`; twelve ambient sounds are included by default, but there is no limit to the number of ambient sounds supported. Minimum and maximum playback interval is configurable.
  - Fully configurable music folder support: music files may be played back sequentially or at random (or be disabled) and may be configured to play internally / externally / in space / while landed, or any combination thereof.
  - Altitude voice callouts
  - Docking distance voice callouts
  - Docking and undocking voice callouts and sounds
  - Docking radar sounds whose beep interval varies by the distance to the docking port
  - Mach voice callouts ("Mach 1", "Mach 2", "Mach 27 Plus", "Subsonic", etc.)
  - ATC sounds played at random at configurable intervals from a specific folder. Like all other sounds and groups, the folder can be changed at runtime via an SDK call and may be configured via `XRSound.cfg` or `XRSound-<vessel class>.cfg` otherwise.

- The new [XR vessel versions](http://alteaaerospace.com/) use XRSound, and therefore no longer need to bundle their sound files with each vessel anymore: all sounds are included with the XRSound download.

- Can add sound events to any existing Orbiter vessel's animations simply by editing that vessel's class's `XRSound-<classname>.cfg` file. Includes `.cfg` files for each of the default Orbiter vessels.

- Includes C++ SDK for add-on authors to use in their own Orbiter vessels or Orbiter modules; XR vessels use it.

- Users can replace or disable any or all of the default sounds via the XRSound SDK or `XRSound.cfg`.

- Orbiter add-ons that link with `XRSound.lib` can still load and run (without sounds, of course) even if the user does not have XRSound installed.

- No limit to the number of sound slots that vessels may use.

- No limit to the number of vessels or modules in the simulation (beyond available physical memory, of course).

- No limit to the number of ATC radio chatter files for a given "radio frequency" (i.e., folder): just configure the ATC folder via your `XRSound.cfg` file, and all sound files in that folder are played at random for ATC chatter.

- No limit to the number of music files in the configured music folder.

- Parameters for minimum and maximum times between ATC chatter playback are configurable via `XRSound.cfg`.

- Uses the [miniaudio](https://miniaud.io/) library, which supports the following sound file formats with no plugin DLLs:

  - RIFF WAVE (`*.wav`)
  - Ogg Vorbis (`*.ogg`)
  - MPEG-1 Audio Layer 3 (`*.mp3`)
  - Free Lossless Audio Codec (`*.flac`)

Refer to the comments in `$ORBITER_ROOT\XRSound\XRSound*.cfg` files for full details about configuring XRSound.

Refer to the comments in `XRSound.h` (used with static library `XRSound.lib`) in `$ORBITER_ROOT\Orbitersdk\XRSound` for more information about the XRSound API.

> **Runtime volume controls**
>
> Master volume per vessel/module: `SetVolume(VolumeType::Main, level)`.\
> For a vessel's built-in radio chatter: `SetVolume(VolumeType::ATC, level)`.\
> For an individual sound: `SetVolume(soundID, volume)`. Levels: 0.0 to 1.0.\
> No Windows mixer call is needed. Full API docs: `XRSound.h` reference above.
