# Summary

XRSound provides over 450 fully configurable, default sounds and voice callouts for all Orbiter vessels. In addition, it provides a C++ API for add-on Orbiter vessel and plugin authors to use via the `XRSound.dll` Orbiter plugin module.

XRSound is fully configurable, and in addition to the global `XRSound.cfg` file that configures default sounds for all vessels, you can also edit or create Orbiter vessel class-specific config files, such as the included `XRSound-DeltaGlider.cfg`, etc., that assign default sounds to vessel-specific animations and events without requiring recompiling the vessel or doing any coding.

Special thanks to Grzegorz Lorens ([Loru](https://www.orbiter-forum.com/member.php?u=1580) on Orbiter-Forum) for creating the XRSound logo and a brand-new ambient music track that by default plays in external views in space (details below).

XRSound 4.0 replaces the irrKlang sound engine with the open-source miniaudio library; thanks to Gondos for this work. XRSound no longer needs `irrKlang.dll` or the `ikpMP3.dll` and `ikpFlac.dll` plugins.
