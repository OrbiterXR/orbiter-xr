# Using the XRSound C++ APIs to Add Sounds to a Vessel

XRSound includes a simple, easy-to-use API to play and manipulate sounds from a vessel. These SDK files are installed to `$ORBITER_ROOT\Orbitersdk\XRSound`:

| File          | Contents                              |
| ------------- | ------------------------------------- |
| `XRSound.h`   | Defines and documents the API methods |
| `XRSound.lib` | C++ static library                    |

Link with `XRSound.lib`. Orbiter's build creates `XRSound.lib` under that one name for both Debug and Release builds, so link with the copy from an Orbiter SDK built in the same configuration (Debug or Release) as your add-on, using the Visual Studio version that built that SDK or a newer one. This library is lightweight and at runtime simply dynamically invokes the corresponding methods in `XRSound.dll`, if present.

For full details about the XRSound C++ API methods, refer to the detailed comments in `$ORBITER_ROOT\Orbitersdk\XRSound\XRSound.h`. Here are some simple examples of how to use the XRSound API in your custom vessel:

```cpp
#include "XRSound.h"

// could use #define for your custom sound IDs instead since sound IDs are just
// signed integers, but an enum is cleaner
enum MySounds
{
    SystemReset, // value 0
    SomeOtherSound,
    ...
};

class MyVessel : public VESSEL4
{
    ...
    XRSound *m_pXRSound;
    bool m_bResettingTheSystem;
};

void MyVessel::clbkPostCreation()
{
    // create sound engine instance for this vessel
    m_pXRSound = XRSound::CreateInstance(this);

    // load a custom sound for this vessel; returns false if file not found
    m_pXRSound->LoadWav(SystemReset, "XRSound\\Default\\System Reset.wav",
                        XRSound::PlaybackType::Radio);

    // disable the default "100 knots" voice callout
    m_pXRSound->SetDefaultSoundEnabled(XRSound::OneHundredKnots, false);

    // replace the default docking voice callout with a custom one that resides in
    // $ORBITER_ROOT\MySoundsFolder
    m_pXRSound->LoadWav(XRSound::DockingCallout,
                        "MySoundsFolder\\My custom docking callout.mp3",
                        XRSound::PlaybackType::Radio);
}

void MyVessel::clbkPreStep(double simt, double simdt, double mjd)
{
    if (m_bResettingTheSystem)
    {
        // play our custom sound: don't loop it, and use max volume
        m_pXRSound->PlayWav(SystemReset, false, 1.0);   // returns false if play fails

        // so we don't keep looping it (although calling PlayWav if the sound is
        // *already* playing can only change its volume or loop settings: it will
        // not stop and restart it)
        m_bResettingTheSystem = false;
    }
}

MyVessel::~MyVessel()
{
    // as with any other allocated member variables, always remember to clean up
    // the XRSound engine instance in your vessel's destructor! :)
    delete m_pXRSound;
}
```

Of course, you can also load a new sound into the same sound slot at any time; if a sound is already playing in that slot, it will automatically be stopped when `LoadWav` replaces it:

```cpp
// does sound file exist?
if (m_pXRSound->LoadWav(SystemReset, "My new sound.ogg",
                        XRSound::PlaybackType::Radio))
    m_pXRSound->PlayWav(SystemReset);  // play the sound once at its stored volume
```

One important thing to note regarding performance is that `LoadWav` is lightweight and does not actually *load* the sound data into memory: it simply

1. verifies that the sound file exists and is readable, and
2. saves the file path and playback type in the master sound map in memory for this vessel.

Sound data is only loaded when it is played: XRSound streams each sound from its file rather than loading the whole file into memory, and releases it automatically when it is no longer needed. This is managed by the [miniaudio](https://miniaud.io/) library.

Note that XRSound does not write any data to or read any data from Orbiter scenario files.
