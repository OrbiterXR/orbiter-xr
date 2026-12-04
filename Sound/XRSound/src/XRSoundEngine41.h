// ==============================================================
// XRSoundEngine41.h : Defines the XRSoundEngine version 4.1 interface.
//
// Copyright (c) 2026 Douglas Beachy and contributors
// Licensed under the MIT License
// ==============================================================

#pragma once

#include "XRSoundEngine30.h"

class XRSoundEngine;

typedef bool (__cdecl *GetXRSoundEffectiveVolumeFuncPtr)(XRSoundEngine *, int, float *);

// Keep these uniquely named virtuals in order: the static client library resolves them by vtable slot.

class XRSoundEngine41 : public XRSoundEngine30
{
public:
    virtual bool SetVolumeByType(const XRSound::VolumeType type, const float level) = 0;
    virtual bool GetVolumeByType(const XRSound::VolumeType type, float &level) = 0;   // can't be const

    virtual bool SetSoundVolume(const int soundID, const float volume) = 0;
    virtual bool GetSoundVolume(const int soundID, float &volume) = 0;   // can't be const

    virtual bool SetSoundPlaybackType(const int soundID, const XRSound::PlaybackType playbackType) = 0;
    virtual bool GetSoundPlaybackType(const int soundID, XRSound::PlaybackType &playbackType) = 0;   // can't be const

    virtual bool GetSoundDuration(const int soundID, unsigned int &durationMillis) = 0;

    virtual bool SetSettingNumber(const XRSound::Setting setting, const double value) = 0;
    virtual bool GetSettingNumber(const XRSound::Setting setting, double &value) = 0;   // can't be const
    virtual bool SetSettingString(const XRSound::Setting setting, const char *pValue) = 0;
    virtual bool GetSettingString(const XRSound::Setting setting, char *pBuffer, const int bufferLength) = 0;   // can't be const

    // These return configured starting values and are appended after the existing slots.
    virtual bool GetDefaultVolumeByType(const XRSound::VolumeType type, float &level) = 0;   // can't be const
    virtual bool GetDefaultSettingNumber(const XRSound::Setting setting, double &value) = 0;   // can't be const
    virtual bool GetDefaultSettingString(const XRSound::Setting setting, char *pBuffer, const int bufferLength) = 0;   // can't be const
};
