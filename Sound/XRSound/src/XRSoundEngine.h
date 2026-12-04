// ==============================================================
// Base class for the XRSound API engine implementation; this file is not distributed with XRSound.
// The code for this exists in XRSound.dll.
// 
// Copyright (c) 2018-2026 Douglas Beachy and contributors
// Licensed under the MIT License
// ==============================================================

#pragma once

#include <unordered_map>

#include "OrbiterSDK.h"
#include "XRSoundEngine41.h"   // latest interface version

using namespace std;

class XRSoundConfigFileParser;
class VesselXRSoundEngine;
class ModuleXRSoundEngine;

// Redefine oapiGetSimTime as a compile-time error to prevent XRSound code from accidentally invoking it
// Note: ideally I would like to have this invoke '#error foo' to generate an elegant message, but there's no way to declare that
#define oapiGetSimTime ERROR! "Do not invoke oapiGetSimTime: see comment block in XRSoundDLL::clbkPreStep for details"

class ISound;
class ISoundEngine;
#ifdef XRSOUND_DLL_BUILD
#include "XRSoundConfigFileParser.h"
#include "Utils/FormatString.h"     // for VERBOSE_LOG
#else
// we're compiling XRSoundLib, so all we need is a forward reference (and we don't want to include the full class definition on the .lib side!)
class XRSoundConfigFileParser;
#endif

// Data object that contains all the state necessary to play back a single sound file (sound effect).
// This maintains state for a given sound across multiple frames. It persists until the vessel is destroyed
// or the vessel loads another wav file using the same sound ID (i.e., "sound slot") as this context uses.
struct WavContext
{
    // Normal constructor
    WavContext(const int soundID, const char *pSoundFilename, const XRSound::PlaybackType playbackType, const bool bEnabled) :
        soundID(soundID), csSoundFilename(pSoundFilename), playbackType(playbackType),
        bEnabled(bEnabled)
    {
        ResetPlaybackFields();  // initializes any playback fields not already initialized by their default member initializers below
    }

    // Copy constructor: the contexts are stored in a map by copy, so it must copy *every* field.  Defaulting it guarantees that
    // (a hand-written field list would silently drop any field added later); every field has a default member initializer.
    WavContext(const WavContext &that) = default;

    // Clears playback state and keeps the requested volume and pending start values.
    void ResetPlaybackFields()
    {
        bLoop = false;
        pISound = nullptr;  // we will allocate a new ISound interface when (and if) the sound is played again
    }

    // Returns the playback type in effect: the SetPlaybackType override if one is set, otherwise the type supplied by the latest LoadWav.
    XRSound::PlaybackType EffectivePlaybackType() const
    {
        return (bHasPlaybackTypeOverride ? playbackTypeOverride : playbackType);
    }

    // Used for engine log messages; defined in the DLL so XRSound.lib does not include the dynamic formatter.
    std::string ToStr(const bool bShowLoopAndVolume = true) const;

    // Used for logging
    static const char* PlaybackTypeToStr(const XRSound::PlaybackType state)
    {
        switch (state) {
        case XRSound::PlaybackType::InternalOnly:
            return "InternalOnly";
        case XRSound::PlaybackType::BothViewFar:
            return "BothViewFar";
        case XRSound::PlaybackType::BothViewMedium:
            return "BothViewMedium";
        case XRSound::PlaybackType::BothViewClose:
            return "BothViewClose";
        case XRSound::PlaybackType::Radio:
            return "Radio";
        case XRSound::PlaybackType::Wind:
            return "Wind";
        case XRSound::PlaybackType::Global:
            return "Global";
        default:
            return "ERROR (unknown type)";
        }
    }

    // data added via LoadWav
    int soundID;
    std::string csSoundFilename;
    XRSound::PlaybackType playbackType;   // InternalOnly, BothViewFar, Radio, etc.; the type most recently supplied by LoadWav (see EffectivePlaybackType)

    // data added via PlayWav and SetPaused
    bool bLoop = false;
    float requestedVolume = 1.0f;   // 0..1.0 (client values above 1.0 are permitted); this is the volume requested via PlayWav / SetVolume (or XRSound's automatic volume for default sounds),
                                    // NOT adjusted for the item level, the category level, the engine's main volume, or distance.  It survives StopWav; see XRSoundEngine::ComputeMixVolume.
    bool bPaused = false;
    bool bEnabled = true;           // NOTE this is *only* used to enable or disable default sounds, NEVER for other sounds
    bool bHasEnabledOverride = false; // true after SetDefaultSoundEnabled explicitly sets this slot's flag
    ISound *pISound = nullptr;      // used to control and retrieve the state of the sound effect

    // Slot-level values (itemLevel, category, the playback type override, and bEnabled) survive LoadWav replacing the file in this slot; all the
    // other values below this line belong to the file that is loaded and are reset when a different file is loaded into the slot (LoadWav builds a new WavContext).
    float itemLevel = 1.0f;         // default sounds, default groups, and animation sounds only: multiplier on XRSound's automatic volume (set via XRSound::SetVolume(soundID, volume)); always 1.0 for client sounds
                                    // (the global music slot ignores this field: each engine keeps its own item level for MusicFolder in ActiveValues::musicItemLevel, since music is
                                    // played by whichever vessel has focus and a vessel may change only its own levels)
    XRSound::VolumeType category = XRSound::VolumeType::Custom;     // Engines..Custom; set when the context is created (see XRSoundEngine::CategoryForSoundID)
    bool bHasPlaybackTypeOverride = false;                          // true if SetPlaybackType set an override (never set on the global music slot: see ActiveValues::bHasMusicPlaybackTypeOverride)
    XRSound::PlaybackType playbackTypeOverride = XRSound::PlaybackType::Global;   // only valid if bHasPlaybackTypeOverride

    // duration cache for XRSound::GetDuration; computed only when called
    bool bDurationCached = false;
    unsigned int cachedDurationMillis = 0;
    ULONGLONG durationRetryAfterTick = 0;

    // One-shot values from SetPan / SetPlaybackSpeed / SetPlayPosition on a sound that is not playing; PlayWav applies them (and clears them) when it creates the ISound.
    bool bHasPendingPan = false;
    float pendingPan = 0.0f;
    bool bHasPendingSpeed = false;
    float pendingSpeed = 1.0f;
    bool bHasPendingPosition = false;
    unsigned int pendingPositionMillis = 0;
};

// Abstract base class for all XRSoundEngine objects; Implements the XRSoundEngine 2.0/3.0/4.1 interface.
//
// WARNING: if using static linking, do not allocate or free any memory in any inline methods here: XRSound.dll uses its own heap, so any
// code that allocates or frees memory must reside in XRSound.dll, NOT in the calling DLL via non-virtual inline code
// in this header file.

// NOTE: these methods must all be *virtual* so that they can be located via the object pointer from inside 
// the caller's DLL: by design, there is no import library for XRSound.dll.
// Do NOT use any inline code for any methods invoked by XRSoundImpl, or it will reside in the caller's DLL instead of XRSound.dll.
//
// NOTE: this class is not thread-safe!  However, Orbiter is not multi-threaded, so that should not be an issue.
class XRSoundEngine : public XRSoundEngine41
{
public:
    // Note: constructor and destructor are private by design; callers should always use CreateInstance (defined in each subclass) 
    // and DestroyInstance to create and destroy instances of XRSoundEngine.
    static void DestroyInstance(XRSoundEngine *pInst);

    //============================================================================================
    // Public abstract methods: these implement the XRSoundEngine interfaces
    //============================================================================================
    // XRSound version 1.x 
    virtual float GetVersion() const override;
    virtual bool LoadWav(const int soundID, const char *pSoundFilename, const XRSound::PlaybackType playbackType) override;
    virtual bool PlayWav(const int soundID, const bool bLoop = false, const float volume = 1.0) override;
    virtual bool StopWav(const int soundID) override;
    virtual bool IsWavPlaying(const int soundID) override;
    virtual bool SetPaused(const int soundID, const bool bPause) override;
    virtual bool IsPaused(const int soundID) override;

    virtual bool SetDefaultSoundEnabled(const XRSound::DefaultSoundID soundID, const bool bEnabled) override = 0;
    virtual bool GetDefaultSoundEnabled(const XRSound::DefaultSoundID soundID) override = 0;
    
    virtual bool SetDefaultSoundGroupFolder(const XRSound::DefaultSoundID groupSoundID, const char *pSubfolderPath) override = 0;
    virtual const char *GetDefaultSoundGroupFolder(const XRSound::DefaultSoundID groupSoundID) const override = 0;

    // these are not part of the public XRSound API, but are exposed via the XRSoundEngine interface so the XRSoundImpl side can call them
    virtual bool IsDefaultSound(const int soundID) const override;
    virtual bool IsDefaultSoundGroup(const int soundID) const override;
    virtual bool IsDefaultSoundOrGroup(const int soundID) const override;

protected:
    // these are protected to prevent incorrect creation or deletion outside of our subclasses' static CreateInstance methods and our DestroyInstance method
    XRSoundEngine();
    virtual ~XRSoundEngine();

public:
    // XRSound version 2.x 
    virtual EngineType GetEngineType() override = 0;
    virtual const char *GetLogID() override = 0;  // e.g., vessel or module name

    // XRSound version 3.x
    virtual bool  SetPan(const int soundID, const float pan);
    virtual float GetPan(const int soundID);

    virtual bool  SetPlaybackSpeed(const int soundID, const float speed = 1.0);
    virtual float GetPlaybackSpeed(const int soundID);

    virtual bool  SetPlayPosition(const int soundID, const unsigned int positionMillis);
    virtual int   GetPlayPosition(const int soundID);

    // XRSound version 4.1
    // The volume, playback type, and duration methods are implemented in the base class; the settings methods are in XRSoundEngine41.cpp.
    virtual bool SetVolumeByType(const XRSound::VolumeType type, const float level) override;
    virtual bool GetVolumeByType(const XRSound::VolumeType type, float &level) override;
    virtual bool SetSoundVolume(const int soundID, const float volume) override;
    virtual bool GetSoundVolume(const int soundID, float &volume) override;
    virtual bool SetSoundPlaybackType(const int soundID, const XRSound::PlaybackType playbackType) override;
    virtual bool GetSoundPlaybackType(const int soundID, XRSound::PlaybackType &playbackType) override;
    virtual bool GetSoundDuration(const int soundID, unsigned int &durationMillis) override;
    virtual bool SetSettingNumber(const XRSound::Setting setting, const double value) override;
    virtual bool GetSettingNumber(const XRSound::Setting setting, double &value) override;
    virtual bool SetSettingString(const XRSound::Setting setting, const char *pValue) override;
    virtual bool GetSettingString(const XRSound::Setting setting, char *pBuffer, const int bufferLength) override;
    // Configured starting values for this engine.
    virtual bool GetDefaultVolumeByType(const XRSound::VolumeType type, float &level) override;
    virtual bool GetDefaultSettingNumber(const XRSound::Setting setting, double &value) override;
    virtual bool GetDefaultSettingString(const XRSound::Setting setting, char *pBuffer, const int bufferLength) override;

    // --------------------------------------------------------------------

    // Methods only invoked by XRSoundDLL (our Orbiter module class).  Because these are non-virtual, it is impossible for XRSoundLib to invoke them
    // because it cannot link with them when the Orbiter vessel using XRSoundLib tries to link.
    static void DestroySoundEngine();     // performs one-time destruction of our sound engine
    static bool IsSoundEngineInitialized();
    static const char *GetSoundDriverName();
    static const char *GetVersionStr();
    static void ResetStaticSimulationData();
    static float ComputeVariableVolume(const double minVolume, const double maxVolume, double level);
    static double ComputeVariableLevel(const double min, const double max, double level);

    // Returns the global configured defaults. Only the parser writes this object; engines use their own active values at runtime.
    // Out of line because XRSoundConfigFileParser is forward-declared on the XRSound.lib side.
    static XRSoundConfigFileParser &GetGlobalConfig();

    // Parses XRSound.cfg into s_globalConfig and logs failures.
    static void ParseGlobalConfigFile();

    // Each engine initializes these values from its parsed configuration. API changes stay local and do not modify config; a new session starts from config again.
    // Keep this plain data and public enums so the header also compiles on the XRSound.lib side.
    struct ActiveValues
    {
        // Volume levels indexed by XRSound::VolumeType (index 0 is unused).  These are absolute levels (0..1.0), not multipliers on the configured levels:
        // Main starts at the configured MasterVolume, ATC at the configured ATC Volume, Music at the configured MusicVolume, and all the others at 1.0.
        float volumeLevels[static_cast<int>(XRSound::VolumeType::Custom) + 1] = { };

        // Per-engine values for the shared MusicFolder slot; the focus vessel's prestep applies them.
        float musicItemLevel = 1.0f;
        bool bHasMusicPlaybackTypeOverride = false;
        XRSound::PlaybackType musicPlaybackTypeOverride = XRSound::PlaybackType::Global;

        // Per-engine MusicFolder enablement; the focus vessel's prestep stops the track when this is false.
        bool bMusicEnabled = true;

        // Settings initialized from XRSound.cfg's [SYSTEM] section; each engine keeps and updates its own active values.
        bool SilenceOfSpace = true;
        XRSound::MusicOrder MusicOrder = XRSound::MusicOrder::Random;
        double UpdateInterval = 0.05;
        bool EnableVerboseLogging = false;
        bool LogVesselAnimations = false;
        bool LogThrusterData = false;
        double DisableAutopilotsTimeAccThreshold = 100;
        double MinThrusterLevelForRCSSoundEffects = 0.05;

        // Vessel settings are stored for module proxies but have no effect there.
        int ATCMinDelay = 15;
        int ATCMaxDelay = 120;
        bool ATCAllowWhileLanded = true;
        bool ATCAllowInAtmosphere = true;
        bool ATCAllowDuringReentry = false;
        double ATCDelayPlanetDistance = 400;
        double ATCDelayPlanetMultiplier = 5;
        int CabinAmbienceMin = 7;
        int CabinAmbienceMax = 35;
        XRSound::MusicPlay MusicPlayInternal = XRSound::MusicPlay::Off;
        XRSound::MusicPlay MusicPlayExternal = XRSound::MusicPlay::Space;
        double WarningGearIsUpAltitude = 275;
        std::string CustomEnginesThrusterIndexes;
        int LandingGearAnimationID = -1;
    };

    ActiveValues &GetActive() { return m_active; }
    const ActiveValues &GetActive() const { return m_active; }

    float GetActiveVolumeLevel(const XRSound::VolumeType type) const { return m_active.volumeLevels[static_cast<int>(type)]; }

    //=====================================================================
    // non-static methods (which are therefore not callable by XRSoundLib)
    //=====================================================================
    void WriteLog(const char *pMsg);   // can't be const b/c we need to call oapiGetVesselInterface
    void StopAllWav();     
    void SetAllWavPaused(const bool bPaused);     
    
    XRSoundConfigFileParser &GetConfig() { _ASSERTE(m_pConfig);  return *m_pConfig; }
    vector<std::string> GetValidSoundFileExtensions();    // e.g., ".flac", ".wav", ".mp3", etc.
    const char *GetWavFilename(const int soundID);

    // Added in XRSound 4.1 (non-virtual unless noted; these are never called by XRSound.lib)

    // Returns the cached gain for soundID without changing playback; leaves volume unchanged on failure.
    bool GetEffectiveVolume(const int soundID, float &volume);
    // Maps built-in and animation IDs to their category; other IDs are Custom.
    XRSound::VolumeType CategoryForSoundID(const int soundID) const;

    // Returns true if soundID is one of this engine's animation ("door") sound IDs; the base class (modules) has no animations.  VesselXRSoundEngine overrides this.
    virtual bool IsAnimationSoundID(const int soundID) const;

    // Returns requested volume x item level x category level x Main, before playback type fades.
    float ComputeMixVolume(const WavContext &context) const;

    // Returns the volume to set on the sound's ISound: by default (modules) the mix volume; VesselXRSoundEngine overrides this to also apply its playback type fades
    // (distance, pressure, view, and focus).
    virtual float ComputeFinalVolume(const WavContext &context);

    // Returns the effective type, using this engine's override for the shared music slot.
    XRSound::PlaybackType EffectivePlaybackTypeFor(const WavContext &context) const;

    // Applies the final level, tracks shared music ownership, and logs starts plus explicit runtime changes when verbose logging is enabled. Per-frame fades are not logged.
    void ApplyFinalVolume(const WavContext &context, ISound *pISound, const bool bLogChange, const bool bExplicitPlay = false);

    // Reapplies the final level to an active sound without changing its other playback state.
    void ReapplyVolume(WavContext &context);

    void ReapplyAllVolumes();

    // Reapplies the current focus vessel's levels to the shared music slot.
    void ReapplyMusicVolume(const bool bLogChange);

    // Returns true if this engine is the one that plays the shared (global) music slot right now: a vessel engine whose vessel has focus.  Module engines never play music.
    virtual bool PlaysMusicSlot() const;

    bool VerboseLogging() const;

    // returns Orbiter's camera's global coordinates
    static VECTOR3 GetCameraCoordinates()
    {
        VECTOR3 cameraGlobalCoords;
        oapiCameraGlobalPos(&cameraGlobalCoords);
        return cameraGlobalCoords;
    }

    static bool PauseOrReumseMusic(const bool bPause);

    // static data
    // Parsed defaults; runtime values live in each engine's ActiveValues.
    static XRSoundConfigFileParser s_globalConfig;

protected:
    static bool InitializeSoundEngine();  // performs one-time static initialization of our sound singleton; also where the global configuration is re-parsed for the new session

    // Initializes active values from this engine's parsed config.
    void InitializeActiveValues();

    // Copies configured levels and settings into values.
    static void FillConfiguredValues(const XRSoundConfigFileParser &config, ActiveValues &values);

    static bool IsValidVolumeType(const XRSound::VolumeType type);

    // Invoked after a setting changes in this engine's active values, so a subclass can apply side effects such as rescheduling a sound. The base class does nothing.
    virtual void OnSettingChanged(const XRSound::Setting setting);

    //=====================================================================================
    // Protected abstract methods -- these are not exposed via the XRSoundEngine interface.
    //=====================================================================================
    virtual void FreeResources() = 0;  // NOTE: *always* use this method to release XRSoundEngine resources before deleting it; invoked from our static DestroyInstance method.
    virtual void UpdateSoundState(WavContext &context, const bool bExplicitPlay = false) = 0;

    WavContext *FindWavContext(const int soundID);
    static bool StopWavImpl(WavContext *pContext, XRSoundEngine *pEngine);

    // Returns or creates a placeholder so slot-level values can be set before loading. MusicFolder uses its shared context.
    WavContext *FindOrCreateSlotContext(const int soundID);

    // Identifies slots with an item level and persistent playback type override.
    bool IsItemLevelSoundID(const int soundID) const;

    static ISound *GetActiveISound(const WavContext &context);

    // Applies (and clears) the pending pan, speed, and position values to a newly created, not yet started ISound.
    void ApplyPendingStartValues(WavContext &context);

    // Returns the active shared music sound only for its focus vessel; pCaller appears in refusal logs.
    ISound *GetControllableMusicISound(const char *pCaller);

    static bool IsMusicSlotContext(const WavContext &context);

    // data
    static ISoundEngine *s_SoundEngine;        // initialized by InitializeSoundEngine
    static bool s_bSoundEngineNeedsInitialization; // used to handle one-time startup items

    // Parsed defaults for this engine; runtime API changes are stored in m_active.
    XRSoundConfigFileParser *m_pConfig;

    // This engine's active volume levels and settings; the only values the XRSound API changes. See ActiveValues.
    ActiveValues m_active;

    // Defines the master map of all sounds known by this engine instance (i.e., known to this vessel or module).
    // key = soundID, value = WavContext for that soundID
    typedef unordered_map<int, WavContext> HASHMAP_SOUNDID_WAVCONTEXT;
    typedef pair<int, WavContext &> soundID_WavContext_Pair;

    // map of all sound ID -> wav context pairs known by this vessel
    HASHMAP_SOUNDID_WAVCONTEXT m_allWavsMap;

private:
    static WavContext *s_pMusicFolderWavContext;  // our special, global MusicFolder sound
    static const XRSoundEngine *s_pMusicVolumeEngine;   // the engine that applied the music slot's volume last (see ApplyFinalVolume); only compared, never dereferenced
    static std::string s_csVersion;
    std::string m_lastLogLine;  // last log message written to XRSound.log
    double m_nextDuplicateLogLineSimt;
};

// this macro is designed to be use with an XRSoundEngine instance (reference)
// The format string is part of the variadic arguments so that a message with no arguments forwards cleanly to FormatString.
#define VERBOSE_LOG(pEngine, ...)                   \
{                                                   \
    if (pEngine->VerboseLogging())  /* this engine's active EnableVerboseLogging value */ \
    {                                               \
        /* FormatString sizes the result to fit, so long file paths / sound descriptions are never truncated */ \
        const std::string verboseLogMsg = XRSOUND_FORMAT(__VA_ARGS__); \
        pEngine->WriteLog(verboseLogMsg.c_str());   \
    }                                               \
}

// utility macros
#define MPS_TO_KNOTS(mps)   (mps / 0.5148)    /* meters-per-second to knots */
#define KNOTS_TO_MPS(knots) (knots * 0.5148)  /* knots to meters-per-second */

// These are used to dynamically bind to DLL-exported methods.  Note that DLLCLBK specifies 'extern "C"', which uses the __cdecl
// calling convention, NOT the normal __stdcall that C++ uses.
extern "C" typedef XRSoundEngine* (__cdecl* VesselXRSoundEngineInstanceFuncPtr)(OBJHANDLE hVessel);
extern "C" typedef XRSoundEngine* (__cdecl* ModuleXRSoundEngineInstanceFuncPtr)(const char* pUniqueModuleName);

