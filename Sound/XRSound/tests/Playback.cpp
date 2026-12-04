// Copyright (c) 2026 Douglas Beachy
// ==============================================================
// Playback.cpp : XRSoundApiTest checks of per-sound volume, pan, speed, and position, durations, playback type fades, the module sound, and simulation pause
// ==============================================================

#include <algorithm>
#include "XRSoundApiTest.h"

static int WrapPosition(const int position, const int duration)
{
    const int wrapped = position % duration;
    return (wrapped < 0) ? wrapped + duration : wrapped;
}

static int RelativePosition(const int position, const int reference, const int duration)
{
    return WrapPosition(position - reference, duration);
}

static int CircularDistance(const int first, const int second, const int duration)
{
    const int difference = WrapPosition(first - second, duration);
    return std::min(difference, duration - difference);
}

// =====================================================================================================
// Per-sound volume, loop position, and playback type
// =====================================================================================================
void TestModule::StartVolumeStage()
{
    const bool ld = m_ves->LoadWav(SND_VOL, FILE_WAV, PT::Global);
    Report(ld, "sound.load", Fmt("LoadWav(%d,%s)=%d", SND_VOL, FILE_WAV, ld));
    float v = -1;
    bool g = m_ves->GetVolume(SND_VOL, v);
    Report(g && Near(v, 1.0, 1e-5), "soundvolume.new_sound_is_1", Fmt("get=%d v=%g", g, v));
    const bool s = m_ves->SetVolume(SND_VOL, 0.4f);
    g = m_ves->GetVolume(SND_VOL, v);
    Report(s && g && Near(v, 0.4, 1e-5), "soundvolume.set_stored", Fmt("set=%d get=%d v=%g", s, g, v));
    // invalid values leave it unchanged
    const bool b1 = m_ves->SetVolume(SND_VOL, -0.1f), b2 = m_ves->SetVolume(SND_VOL, 1.1f), b3 = m_ves->SetVolume(SND_VOL, NaNf);
    m_ves->GetVolume(SND_VOL, v);
    Report(!b1 && !b2 && !b3 && Near(v, 0.4, 1e-5), "soundvolume.invalid_rejected", Fmt("-0.1=%d 1.1=%d NaN=%d v=%g", b1, b2, b3, v));
    // PlayWav with no volume plays at the stored volume: the volume given to the audio library is 0.4 * the Custom level * the Main level
    const bool p = m_ves->PlayWav(SND_VOL, true);
    m_ves->GetVolume(SND_VOL, v);
    Report(p && Near(v, 0.4, 1e-5) && m_ves->IsWavPlaying(SND_VOL), "soundvolume.playwav_default_uses_stored", Fmt("play=%d storedAfter=%g playing=%d", p, v, m_ves->IsWavPlaying(SND_VOL)));
    float custom = -1, mainLevel = -1;
    m_ves->GetVolume(VT::Custom, custom);
    m_ves->GetVolume(VT::Main, mainLevel);
    float effective = -1.0f;
    const bool effectiveRead = m_ves->GetEffectiveVolume(SND_VOL, effective);
    Report(effectiveRead && Near(effective, 0.4 * custom * mainLevel, 0.003), "effective_volume.active_last_applied", Fmt("actual=%g expected=0.4 x Custom %g x Main %g", effective, custom, mainLevel));
    // Compare against a silent looping sound so cursor phase remains meaningful across frame delays and loop boundaries.
    const bool referenceLoaded = m_ves->LoadWav(SND_VOL_REFERENCE, FILE_WAV, PT::Global);
    const bool referenceVolumeSet = referenceLoaded && m_ves->SetVolume(SND_VOL_REFERENCE, 0.0f);
    const bool referenceStarted = referenceVolumeSet && m_ves->PlayWav(SND_VOL_REFERENCE, true);
    const bool targetPositioned = m_ves->SetPlayPosition(SND_VOL, 6000);
    const bool referencePositioned = referenceStarted && m_ves->SetPlayPosition(SND_VOL_REFERENCE, 0);
    m_volDurationMillis = WavHeaderMillis(FILE_WAV);
    if (m_volDurationMillis <= 0) m_volDurationMillis = 12000;
    m_pVol1 = m_ves->GetPlayPosition(SND_VOL);
    m_pVolReference1 = m_ves->GetPlayPosition(SND_VOL_REFERENCE);
    m_volOffsetBefore = RelativePosition(m_pVol1, m_pVolReference1, m_volDurationMillis);
    const bool s2 = m_ves->SetVolume(SND_VOL, 0.2f);
    m_pVol2 = m_ves->GetPlayPosition(SND_VOL);
    m_pVolReference2 = m_ves->GetPlayPosition(SND_VOL_REFERENCE);
    const int volumeChangeOffset = RelativePosition(m_pVol2, m_pVolReference2, m_volDurationMillis);
    m_ves->GetVolume(SND_VOL, v);
    const bool playing = m_ves->IsWavPlaying(SND_VOL);
    Report(s2 && referenceStarted && targetPositioned && referencePositioned && Near(v, 0.2, 1e-5) && playing &&
               m_ves->IsWavPlaying(SND_VOL_REFERENCE) && (m_volOffsetBefore >= (m_volDurationMillis / 3)) &&
               (CircularDistance(volumeChangeOffset, m_volOffsetBefore, m_volDurationMillis) <= 500),
           "soundvolume.setvolume_while_playing_immediate",
           Fmt("set=%d stored=%g playing=%d reference=%d offsetBefore=%d offsetAfter=%d duration=%d ms", s2, v, playing,
               m_ves->IsWavPlaying(SND_VOL_REFERENCE), m_volOffsetBefore, volumeChangeOffset, m_volDurationMillis));
    // an explicit volume updates the stored value, even while playing
    const bool p2 = m_ves->PlayWav(SND_VOL, true, 0.7f);
    m_ves->GetVolume(SND_VOL, v);
    Report(p2 && Near(v, 0.7, 1e-5), "soundvolume.explicit_updates_stored", Fmt("play=%d stored=%g", p2, v));
    const bool p3 = m_ves->PlayWav(SND_VOL, true);
    m_ves->GetVolume(SND_VOL, v);
    Report(p3 && Near(v, 0.7, 1e-5), "soundvolume.default_keeps_explicit", Fmt("play=%d stored=%g", p3, v));
    // a negative volume other than UseStoredVolume is treated as 0
    const bool p4 = m_ves->PlayWav(SND_VOL, true, -0.5f);
    m_ves->GetVolume(SND_VOL, v);
    Report(p4 && Near(v, 0.0, 1e-5), "soundvolume.negative_treated_as_zero", Fmt("play=%d stored=%g", p4, v));
    float zeroVolume = -1.0f;
    const bool zeroRead = m_ves->GetEffectiveVolume(SND_VOL, zeroVolume);
    Report(zeroRead && Near(zeroVolume, 0.0, 0.003), "effective_volume.active_zero", Fmt("actual=%g", zeroVolume));
    const bool highVolumePlay = m_ves->PlayWav(SND_VOL, true, 1.25f);
    float highVolumeStored = -1.0f;
    const bool highVolumeRead = m_ves->GetVolume(SND_VOL, highVolumeStored);
    const bool highVolumeSetRejected = !m_ves->SetVolume(SND_VOL, 1.1f);
    float highVolumeAfter = -1.0f;
    const bool highVolumeAfterRead = m_ves->GetVolume(SND_VOL, highVolumeAfter);
    Report(highVolumePlay && highVolumeRead && Near(highVolumeStored, 1.25, 1e-5) && highVolumeSetRejected && highVolumeAfterRead && Near(highVolumeAfter, 1.25, 1e-5),
           "soundvolume.playwav_above_one_survives_rejected_setvolume",
           Fmt("play=%d storedRead=%d stored=%g set1.1Rejected=%d afterRead=%d after=%g", highVolumePlay, highVolumeRead, highVolumeStored, highVolumeSetRejected, highVolumeAfterRead, highVolumeAfter));
    m_ves->SetVolume(SND_VOL, 0.5f);

    // ---- playback types
    PT pt = PT::InternalOnly;
    const bool g5 = m_ves->GetPlaybackType(SND_VOL, pt);
    Report(g5 && (pt == PT::Global), "playbacktype.initial_is_load_type", Fmt("get=%d type=%d", g5, static_cast<int>(pt)));
    bool allOk = true;
    std::string detail;
    for (int t = 1; t <= 7; ++t)
    {
        PT got = PT::InternalOnly;
        const bool s5 = m_ves->SetPlaybackType(SND_VOL, static_cast<PT>(t));
        const bool g6 = m_ves->GetPlaybackType(SND_VOL, got);
        if (!(s5 && g6 && (got == static_cast<PT>(t)))) { allOk = false; detail += Fmt("[%d: set=%d get=%d got=%d]", t, s5, g6, static_cast<int>(got)); }
    }
    Report(allOk, "playbacktype.roundtrip_all_7", detail);
    m_ves->SetPlaybackType(SND_VOL, PT::Radio);
    PT keep = PT::Wind;
    const bool i1 = m_ves->SetPlaybackType(SND_VOL, static_cast<PT>(0)), i2 = m_ves->SetPlaybackType(SND_VOL, static_cast<PT>(8)), i3 = m_ves->SetPlaybackType(SND_VOL, static_cast<PT>(-1));
    m_ves->GetPlaybackType(SND_VOL, keep);
    Report(!i1 && !i2 && !i3 && (keep == PT::Radio), "playbacktype.invalid_rejected", Fmt("0=%d 8=%d -1=%d current=%d", i1, i2, i3, static_cast<int>(keep)));
    PT sent = PT::Wind;
    const bool unk = m_ves->SetPlaybackType(7777, PT::Radio) || m_ves->GetPlaybackType(7777, sent);
    Report(!unk && (sent == PT::Wind), "playbacktype.unknown_id_rejected", Fmt("sent=%d", static_cast<int>(sent)));
    // LoadWav of the same file (already loaded) applies the new type and replaces the SetPlaybackType override
    const bool ld2 = m_ves->LoadWav(SND_VOL, FILE_WAV, PT::BothViewClose);
    PT after = PT::Wind;
    m_ves->GetPlaybackType(SND_VOL, after);
    Report(ld2 && (after == PT::BothViewClose), "playbacktype.loadwav_replaces_override", Fmt("load=%d type=%d (expected %d)", ld2, static_cast<int>(after), static_cast<int>(PT::BothViewClose)));
    Report(m_ves->IsWavPlaying(SND_VOL), "playbacktype.loadwav_same_file_keeps_playing");
    // a default sound keeps its override
    PT dorig = PT::InternalOnly;
    const bool dg0 = m_ves->GetPlaybackType(XRSound::SwitchOn, dorig);
    const bool ds = m_ves->SetPlaybackType(XRSound::SwitchOn, PT::Radio);
    PT dgot = PT::Wind;
    const bool dg = m_ves->GetPlaybackType(XRSound::SwitchOn, dgot);
    Report(ds && dg && (dgot == PT::Radio), "playbacktype.default_sound_override", Fmt("initialGet=%d initial=%d set=%d get=%d got=%d", dg0, static_cast<int>(dorig), ds, dg, static_cast<int>(dgot)));
    if (dg0) m_ves->SetPlaybackType(XRSound::SwitchOn, dorig);
    // a module stores the type (module sounds always play as global sounds)
    const bool ml = m_mod->LoadWav(SND_MOD, FILE_WAV, PT::Global);
    const bool ms = m_mod->SetPlaybackType(SND_MOD, PT::Wind);
    PT mg = PT::Global;
    const bool mgg = m_mod->GetPlaybackType(SND_MOD, mg);
    Report(ml && ms && mgg && (mg == PT::Wind), "playbacktype.module_stored", Fmt("load=%d set=%d get=%d got=%d", ml, ms, mgg, static_cast<int>(mg)));
    m_mod->SetPlaybackType(SND_MOD, PT::Global);
}

void TestModule::FinishVolumeStage(const ULONGLONG)
{
    const int p3 = m_ves->GetPlayPosition(SND_VOL);
    const int referencePosition = m_ves->GetPlayPosition(SND_VOL_REFERENCE);
    const int offsetAfterWait = RelativePosition(p3, referencePosition, m_volDurationMillis);
    Report(m_ves->IsWavPlaying(SND_VOL) && m_ves->IsWavPlaying(SND_VOL_REFERENCE) && (referencePosition > m_pVolReference2) &&
               (CircularDistance(offsetAfterWait, m_volOffsetBefore, m_volDurationMillis) <= 500),
           "soundvolume.setvolume_does_not_restart",
           Fmt("target=%d reference=%d referenceBefore=%d offsetBefore=%d offsetAfter=%d duration=%d ms", p3, referencePosition,
               m_pVolReference2, m_volOffsetBefore, offsetAfterWait, m_volDurationMillis));
    m_ves->StopWav(SND_VOL);
    m_ves->StopWav(SND_VOL_REFERENCE);
    Report(!m_ves->IsWavPlaying(SND_VOL), "sound.stop");
    float stoppedVolume = -7.0f;
    const bool stoppedRead = m_ves->GetEffectiveVolume(SND_VOL, stoppedVolume);
    Report(!stoppedRead && stoppedVolume == -7.0f, "effective_volume.stopped_preserves_output");
    // the stored volume survives StopWav
    float v = -1;
    m_ves->GetVolume(SND_VOL, v);
    Report(Near(v, 0.5, 1e-5), "soundvolume.survives_stop", Fmt("v=%g", v));
    // loading a DIFFERENT file into the ID resets its volume to 1.0
    const bool ld = m_ves->LoadWav(SND_VOL, FILE_OGG, PT::Global);
    m_ves->GetVolume(SND_VOL, v);
    Report(ld && Near(v, 1.0, 1e-5), "soundvolume.different_file_resets_to_1", Fmt("load=%d v=%g", ld, v));
}

// =====================================================================================================
// Pan, speed, and position set before a sound starts
// =====================================================================================================
void TestModule::RunPreStart()
{
    const bool ld = m_ves->LoadWav(SND_PRE, FILE_WAV, PT::Global);
    float idleVolume = -7.0f;
    const bool idleRead = m_ves->GetEffectiveVolume(SND_PRE, idleVolume);
    Report(ld && !idleRead && idleVolume == -7.0f, "effective_volume.loaded_inactive_preserves_output");
    Report(ld, "prestart.load");
    // the "not playing" values while stopped, with nothing pending
    Report((m_ves->GetPan(SND_PRE) == -100.0f) && (m_ves->GetPlaybackSpeed(SND_PRE) == 0.0f) && (m_ves->GetPlayPosition(SND_PRE) < 0), "prestart.sentinels_before",
           Fmt("pan=%g speed=%g pos=%d", m_ves->GetPan(SND_PRE), m_ves->GetPlaybackSpeed(SND_PRE), m_ves->GetPlayPosition(SND_PRE)));
    const bool sp = m_ves->SetPan(SND_PRE, -0.5f);
    const bool ss = m_ves->SetPlaybackSpeed(SND_PRE, 1.5f);
    const bool spos = m_ves->SetPlayPosition(SND_PRE, 4000);
    Report(sp && ss && spos, "prestart.setters_return_true_while_stopped", Fmt("pan=%d speed=%d pos=%d", sp, ss, spos));
    const float gp = m_ves->GetPan(SND_PRE), gs = m_ves->GetPlaybackSpeed(SND_PRE);
    const int gpos = m_ves->GetPlayPosition(SND_PRE);
    Report((gp == -100.0f) && (gs == 0.0f) && (gpos < 0), "prestart.getters_keep_sentinels_while_stopped", Fmt("pan=%g speed=%g pos=%d", gp, gs, gpos));
    const bool bp = m_ves->SetPan(SND_PRE, 1.5f), bs = m_ves->SetPlaybackSpeed(SND_PRE, 0.0f), bs2 = m_ves->SetPlaybackSpeed(SND_PRE, -1.0f);
    const bool bunk = m_ves->SetPan(7777, 0.0f) || m_ves->SetPlaybackSpeed(7777, 1.0f) || m_ves->SetPlayPosition(7777, 0);
    Report(!bp && !bs && !bs2 && !bunk, "prestart.invalid_values_rejected", Fmt("pan1.5=%d speed0=%d speed-1=%d unknownId=%d", bp, bs, bs2, bunk));
    const bool pl = m_ves->PlayWav(SND_PRE, true);
    const int pos = m_ves->GetPlayPosition(SND_PRE);
    const float pan = m_ves->GetPan(SND_PRE), spd = m_ves->GetPlaybackSpeed(SND_PRE);
    Report(pl && (pos >= 3900) && (pos <= 5500), "prestart.position_applied_at_play", Fmt("play=%d pos=%d (expected ~4000)", pl, pos));
    Report(Near(pan, -0.5, 0.02), "prestart.pan_applied_at_play", Fmt("pan=%g (expected -0.5)", pan));
    Report(Near(spd, 1.5, 0.02), "prestart.speed_applied_at_play", Fmt("speed=%g (expected 1.5)", spd));
    // the pending values apply to one start only: stop and play again, and it is centered, at speed 1.0, from the start
    m_ves->StopWav(SND_PRE);
    Report((m_ves->GetPan(SND_PRE) == -100.0f) && !m_ves->IsWavPlaying(SND_PRE), "prestart.sentinels_after_stop", Fmt("pan=%g", m_ves->GetPan(SND_PRE)));
    m_ves->PlayWav(SND_PRE, true);
    const int pos2 = m_ves->GetPlayPosition(SND_PRE);
    const float pan2 = m_ves->GetPan(SND_PRE), spd2 = m_ves->GetPlaybackSpeed(SND_PRE);
    Report((pos2 >= 0) && (pos2 < 800) && Near(pan2, 0.0, 0.02) && Near(spd2, 1.0, 0.02), "prestart.pending_values_are_one_shot", Fmt("pos=%d pan=%g speed=%g", pos2, pan2, spd2));
    // the setters still work while playing
    const bool wp = m_ves->SetPan(SND_PRE, 0.5f);
    const bool ws = m_ves->SetPlaybackSpeed(SND_PRE, 0.5f);
    const bool wpos = m_ves->SetPlayPosition(SND_PRE, 8000);
    const int pos3 = m_ves->GetPlayPosition(SND_PRE);
    Report(wp && ws && wpos && Near(m_ves->GetPan(SND_PRE), 0.5, 0.02) && Near(m_ves->GetPlaybackSpeed(SND_PRE), 0.5, 0.02) && (pos3 >= 7900) && (pos3 <= 9000), "prestart.setters_while_playing",
           Fmt("pan=%d speed=%d pos=%d -> pan=%g speed=%g pos=%d", wp, ws, wpos, m_ves->GetPan(SND_PRE), m_ves->GetPlaybackSpeed(SND_PRE), pos3));
    const bool pastEndRejected = !m_ves->SetPlayPosition(SND_PRE, 23999);
    const int posAfterRejectedSeek = m_ves->GetPlayPosition(SND_PRE);
    Report(pastEndRejected && (posAfterRejectedSeek >= pos3) && (posAfterRejectedSeek <= pos3 + 2500), "prestart.active_past_end_seek_rejected_without_moving_cursor",
           Fmt("before=%d after=%d rejected=%d", pos3, posAfterRejectedSeek, pastEndRejected));
    m_ves->StopWav(SND_PRE);
    // a pending position is checked against the duration (the tone is 12 s long)
    unsigned dur = 0;
    const bool gd = m_ves->GetDuration(SND_PRE, dur);
    const bool over = m_ves->SetPlayPosition(SND_PRE, 13000);
    const bool within = m_ves->SetPlayPosition(SND_PRE, 11000);
    m_ves->SetPlayPosition(SND_PRE, 0);
    Report(gd && !over && within, "prestart.position_checked_against_cached_duration", Fmt("duration=%u(%d) beyond=%d within=%d", dur, gd, over, within));
}

void TestModule::StartPendingStartSeekStep(const ULONGLONG now)
{
    const bool validLoaded = m_ves->LoadWav(SND_PENDING_SEEK_VALID, FILE_WAV, PT::Global);
    const bool pastEndLoaded = m_ves->LoadWav(SND_PENDING_SEEK_PAST_END, FILE_WAV, PT::Global);
    const bool validQueued = validLoaded && m_ves->SetPlayPosition(SND_PENDING_SEEK_VALID, 4000);
    const bool pastEndQueued = pastEndLoaded && m_ves->SetPlayPosition(SND_PENDING_SEEK_PAST_END, 23999);
    const bool validStarted = validQueued && m_ves->PlayWav(SND_PENDING_SEEK_VALID, false);
    const bool pastEndStarted = pastEndQueued && m_ves->PlayWav(SND_PENDING_SEEK_PAST_END, false);
    m_pendingSeekSetup = validLoaded && pastEndLoaded && validQueued && pastEndQueued && validStarted && pastEndStarted;
    m_tPendingSeek = now;
    Report(m_pendingSeekSetup, "pending_start_seek.setup", Fmt("validLoad=%d pastEndLoad=%d validQueued=%d pastEndQueued=%d validStart=%d pastEndStart=%d",
        validLoaded, pastEndLoaded, validQueued, pastEndQueued, validStarted, pastEndStarted));
}

bool TestModule::PendingStartSeekTick(const ULONGLONG now)
{
    // miniaudio reports its queued seek target until the mixer applies it; wait for playback to advance before checking the fallback cursor.
    if (now - m_tPendingSeek < 500)
        return false;

    const bool validPlaying = m_ves->IsWavPlaying(SND_PENDING_SEEK_VALID);
    const int validPosition = m_ves->GetPlayPosition(SND_PENDING_SEEK_VALID);
    Report(m_pendingSeekSetup && validPlaying && (validPosition >= 4200), "pending_start_seek.valid_position_after_mixer",
           Fmt("setup=%d playing=%d position=%d ms (requested 4000 ms)", m_pendingSeekSetup, validPlaying, validPosition));

    const bool pastEndPlaying = m_ves->IsWavPlaying(SND_PENDING_SEEK_PAST_END);
    const int pastEndPosition = m_ves->GetPlayPosition(SND_PENDING_SEEK_PAST_END);
    const int positionOffset = validPosition - pastEndPosition;
    Report(m_pendingSeekSetup && validPlaying && pastEndPlaying && (pastEndPosition > 0) &&
               (positionOffset >= 3500) && (positionOffset <= 4500),
           "pending_start_seek.past_end_falls_back_from_wrapped_seek",
           Fmt("setup=%d validPlaying=%d validPosition=%d pastEndPlaying=%d pastEndPosition=%d offset=%d ms (expected about 4000 ms; request 23999 ms on a 12000 ms WAV)",
               m_pendingSeekSetup, validPlaying, validPosition, pastEndPlaying, pastEndPosition, positionOffset));
    m_ves->StopWav(SND_PENDING_SEEK_VALID);
    m_ves->StopWav(SND_PENDING_SEEK_PAST_END);
    return true;
}

// =====================================================================================================
// GetDuration for every supported file type
// =====================================================================================================
void TestModule::RunDuration()
{
    struct F { int id; const char *file; const char *label; double expect; double tol; };
    const int wavHeader = WavHeaderMillis(FILE_WAV);
    // lossy encoders pad the start and end of the tone a little (the MP3 is 12.07 s long by ffprobe), so OGG and MP3 get a wider tolerance
    const F files[] = { { SND_DUR_WAV, FILE_WAV, "wav", (wavHeader > 0) ? wavHeader : 12000.0, 3 }, { SND_DUR_OGG, FILE_OGG, "ogg", 12000, 120 },
                        { SND_DUR_MP3, FILE_MP3, "mp3", 12000, 120 }, { SND_DUR_FLAC, FILE_FLAC, "flac", 12000, 3 } };
    for (const F &f : files)
    {
        const bool ld = m_ves->LoadWav(f.id, f.file, PT::Global);
        unsigned ms = 0xDEADBEEF;
        const ULONGLONG t0 = GetTickCount64();
        const bool g = m_ves->GetDuration(f.id, ms);
        const ULONGLONG t1 = GetTickCount64();
        unsigned ms2 = 0;
        const bool g2 = m_ves->GetDuration(f.id, ms2);
        Report(ld && g && g2 && Near(ms, f.expect, f.tol) && (ms == ms2), Fmt("duration.%s", f.label),
               Fmt("load=%d get=%d ms=%u second=%u expected=%g(+/-%g) wavHeaderMs=%d firstCallWallMs=%llu", ld, g, ms, ms2, f.expect, f.tol, wavHeader, static_cast<unsigned long long>(t1 - t0)));
    }
    unsigned sentinel = 0xDEADBEEF;
    const bool unk = m_ves->GetDuration(7777, sentinel);
    Report(!unk && (sentinel == 0xDEADBEEF), "duration.unknown_id_false", Fmt("get=%d value=0x%X", unk, sentinel));
    // a file that does not exist: LoadWav fails, and so does GetDuration
    const bool ldBad = m_ves->LoadWav(SND_MISSING, "XRSound\\ApiTest\\no_such_file.wav", PT::Global);
    unsigned s2 = 0xDEADBEEF;
    const bool gBad = m_ves->GetDuration(SND_MISSING, s2);
    Report(!ldBad && !gBad && (s2 == 0xDEADBEEF), "duration.missing_file_false", Fmt("load=%d get=%d", ldBad, gBad));
    unsigned dms = 0xDEADBEEF;
    const bool dg = m_ves->GetDuration(XRSound::SwitchOn, dms);
    Log(Fmt("XRSOUNDTEST INFO GetDuration(default SwitchOn)=%d ms=%u", dg, dg ? dms : 0));
    m_mod->LoadWav(SND_MOD, FILE_WAV, PT::Global);
    unsigned mms = 0;
    const bool mg = m_mod->GetDuration(SND_MOD, mms);
    Report(mg && Near(mms, (wavHeader > 0) ? wavHeader : 12000, 3), "duration.module_proxy", Fmt("get=%d ms=%u", mg, mms));
}

void TestModule::StartDurationRetryStep()
{
    m_durationRetrySetup = false;
    m_durationRetryFile = Fmt("XRSound\\ApiTest\\duration-retry-%lu-%llu.wav", GetCurrentProcessId(), static_cast<unsigned long long>(GetTickCount64()));
    if (!CopyFileA(FILE_WAV, m_durationRetryFile.c_str(), TRUE))
    {
        Skip("duration.retry.file_copy", Fmt("could not create temporary test file '%s' (error %lu)", m_durationRetryFile.c_str(), GetLastError()).c_str());
        m_durationRetryFile.clear();
        return;
    }

    const bool loaded = m_ves->LoadWav(SND_DUR_RETRY, m_durationRetryFile.c_str(), PT::Global);
    if (!loaded)
    {
        Report(false, "duration.retry.load", "LoadWav failed");
        CleanupDurationRetryFile();
        return;
    }

    m_durationRetryLock = CreateFileA(m_durationRetryFile.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (m_durationRetryLock == INVALID_HANDLE_VALUE)
    {
        Skip("duration.retry.file_lock", Fmt("temporary WAV '%s' could not be opened with exclusive sharing after LoadWav", m_durationRetryFile.c_str()).c_str());
        CleanupDurationRetryFile();
        return;
    }

    unsigned int duration1 = 0xDEADBEEF, duration2 = 0xDEADBEEF;
    const bool measured1 = m_ves->GetDuration(SND_DUR_RETRY, duration1);
    const bool measured2 = m_ves->GetDuration(SND_DUR_RETRY, duration2);
    CloseHandle(m_durationRetryLock);
    m_durationRetryLock = INVALID_HANDLE_VALUE;

    unsigned int cooldownDuration = 0xDEADBEEF;
    const bool cooldownMeasured = m_ves->GetDuration(SND_DUR_RETRY, cooldownDuration);
    const bool blockedAsExpected = !measured1 && !measured2 && !cooldownMeasured && (duration1 == 0xDEADBEEF) &&
                                   (duration2 == 0xDEADBEEF) && (cooldownDuration == 0xDEADBEEF);
    Report(blockedAsExpected, "duration.retry.cooldown_blocks_immediate_retry",
           Fmt("lockedGets=%d/%d values=0x%X/0x%X releasedGet=%d value=0x%X", measured1, measured2, duration1, duration2, cooldownMeasured, cooldownDuration));
    if (!blockedAsExpected)
    {
        CleanupDurationRetryFile();
        return;
    }

    m_tDurationRetry = GetTickCount64();
    m_durationRetrySetup = true;
}

bool TestModule::DurationRetryTick(const ULONGLONG now)
{
    if (!m_durationRetrySetup)
        return true;

    if ((now < m_tDurationRetry) || (now - m_tDurationRetry < 1200))
        return false;

    unsigned int duration = 0xDEADBEEF;
    const bool measured = m_ves->GetDuration(SND_DUR_RETRY, duration);
    const int wavHeader = WavHeaderMillis(m_durationRetryFile.c_str());
    Report(measured && Near(duration, (wavHeader > 0) ? wavHeader : 12000, 3), "duration.retry.recovers_after_unlock",
           Fmt("get=%d duration=%u wavHeaderMs=%d elapsedMs=%llu", measured, duration, wavHeader, static_cast<unsigned long long>(now - m_tDurationRetry)));
    CleanupDurationRetryFile();
    m_durationRetrySetup = false;
    return true;
}

void TestModule::CleanupDurationRetryFile()
{
    if (m_durationRetryFile.empty())
        return;
    if (DeleteFileA(m_durationRetryFile.c_str()) || (GetLastError() == ERROR_FILE_NOT_FOUND))
        m_durationRetryFile.clear();
    else
        Log(Fmt("XRSOUNDTEST WARNING could not remove temporary duration test file '%s' (error %lu)", m_durationRetryFile.c_str(), GetLastError()));
}

// =====================================================================================================
// Playback type fades and SilenceOfSpace, in the external view in space: each playback type is set on a sound that is then started,
// and its effective gain is checked against the public fade contract.
// =====================================================================================================
double TestModule::CameraDistance(VESSEL *pVessel) const
{
    VECTOR3 vesselPos, cameraPos;
    pVessel->Local2Global(_V(0, 0, 0), vesselPos);
    oapiCameraGlobalPos(&cameraPos);
    return length(vesselPos - cameraPos);
}

// Starts the sound afresh at volume 1.0 and returns its effective gain.
double TestModule::StartedVolume(XRSound *p, const int soundID)
{
    p->StopWav(soundID);
    p->PlayWav(soundID, true, 1.0f);
    return EffectiveVolume(p, soundID);
}

// Checks every playback type, with SilenceOfSpace on and then off, on a sound of the focus vessel p (in the external view); situation names the checks
void TestModule::CheckFades(XRSound *p, VESSEL *pVessel, const char *situation)
{
    const double d = CameraDistance(pVessel);
    const double pressure = pVessel->GetAtmPressure();
    Log(Fmt("XRSOUNDTEST INFO fades %s: camera %.1f m from '%s', static pressure %g Pa", situation, d, pVessel->GetName(), pressure));
    p->LoadWav(SND_FADE, FILE_WAV, PT::Global);
    double gains[2][8] = {};
    for (const bool silence : { true, false })
    {
        p->SetSetting(SS::SilenceOfSpace, silence ? 1 : 0);
        for (int t = static_cast<int>(PT::InternalOnly); t <= static_cast<int>(PT::Global); ++t)
        {
            const PT type = static_cast<PT>(t);
            p->SetPlaybackType(SND_FADE, type);
            gains[silence ? 0 : 1][t] = StartedVolume(p, SND_FADE);
        }
    }
    const int internal = static_cast<int>(PT::InternalOnly);
    const int farType = static_cast<int>(PT::BothViewFar);
    const int medium = static_cast<int>(PT::BothViewMedium);
    const int close = static_cast<int>(PT::BothViewClose);
    const int radio = static_cast<int>(PT::Radio);
    const int wind = static_cast<int>(PT::Wind);
    const int global = static_cast<int>(PT::Global);
    const double pressureForFullWindGain = 10132.5;
    const double silenceWindGain = gains[0][wind];
    const bool vacuum = (pressure <= 0.1);
    const bool windMatchesPressure =
        (!vacuum && pressure < pressureForFullWindGain) ? (silenceWindGain > 0.0 && silenceWindGain < 1.0) :
        vacuum ? VolumeNear(silenceWindGain, 0.0) : VolumeNear(silenceWindGain, 1.0);
    const bool windWithoutSilenceIsFull = VolumeNear(gains[1][wind], 1.0);
    const bool fixtureDistance = Near(d, 40.0, 0.5);
    const bool noSilenceDistancesMatch = VolumeNear(gains[1][farType], 1.0) && VolumeNear(gains[1][medium], 1.0) &&
        VolumeNear(gains[1][close], 0.25);
    const bool silenceDistancesMatch = VolumeNear(gains[0][farType], silenceWindGain) &&
        VolumeNear(gains[0][medium], silenceWindGain) && VolumeNear(gains[0][close], silenceWindGain * 0.25);
    const bool ok = VolumeNear(gains[0][internal], 0.0) && VolumeNear(gains[1][internal], 0.0) &&
        VolumeNear(gains[0][radio], 1.0) && VolumeNear(gains[1][radio], 1.0) &&
        VolumeNear(gains[0][global], 1.0) && VolumeNear(gains[1][global], 1.0) && windMatchesPressure &&
        windWithoutSilenceIsFull && fixtureDistance && noSilenceDistancesMatch && silenceDistancesMatch;
    Report(ok, Fmt("playbacktype.fades.%s", situation),
        Fmt("external gains: cockpit %.4f; radio %.4f; global %.4f; wind with SilenceOfSpace %.4f / without %.4f; far/medium/close %.4f / %.4f / %.4f at %.1f m and %.0f Pa",
            gains[0][internal], gains[0][radio], gains[0][global], silenceWindGain, gains[1][wind],
            gains[0][farType], gains[0][medium], gains[0][close], d, pressure));
    p->StopWav(SND_FADE);
    RestoreSetting(p, SS::SilenceOfSpace);
}

void TestModule::RunFadeChecks()
{
    PrepareLevels();
    CheckFades(m_ves, m_vessel, "in_space");
    // SetPlaybackType on a sound that is playing takes effect at once, without restarting it: Global (1.0) to InternalOnly (0 in the external view) and back
    {
        m_ves->SetPlaybackType(SND_FADE, PT::Global);
        const double started = StartedVolume(m_ves, SND_FADE);
        m_ves->SetPlayPosition(SND_FADE, 3000);     // so that a restart would show as a position back near 0
        const int pos0 = m_ves->GetPlayPosition(SND_FADE);
        const bool s1 = m_ves->SetPlaybackType(SND_FADE, PT::InternalOnly);
        const double internalOnly = EffectiveVolume(m_ves, SND_FADE);
        const bool s2 = m_ves->SetPlaybackType(SND_FADE, PT::Global);
        const double global = EffectiveVolume(m_ves, SND_FADE);
        const int pos1 = m_ves->GetPlayPosition(SND_FADE);
        const bool playing = m_ves->IsWavPlaying(SND_FADE);
        Report(s1 && s2 && VolumeNear(started, 1) && VolumeNear(internalOnly, 0) && VolumeNear(global, 1) && playing && (pos0 >= 2900) && (pos1 >= pos0),"playbacktype.change_while_playing_takes_effect_at_once",
               Fmt("started Global at %s; set InternalOnly=%d: effective %s (expected 0); set Global=%d: effective %s (expected 1); still playing=%d, position %d -> %d (expected no restart)",
                   VolStr(started).c_str(), s1, VolStr(internalOnly).c_str(), s2, VolStr(global).c_str(), playing, pos0, pos1));
        m_ves->StopWav(SND_FADE);
    }
    // a radio sound plays only for the vessel that has focus
    if (g_proxies[2])
    {
        g_proxies[2]->LoadWav(SND_FADE, FILE_WAV, PT::Radio);
        const double radio = StartedVolume(g_proxies[2], SND_FADE);
        g_proxies[2]->SetPlaybackType(SND_FADE, PT::Global);
        const double global = StartedVolume(g_proxies[2], SND_FADE);
        g_proxies[2]->StopWav(SND_FADE);
        Report(VolumeNear(radio, 0) && VolumeNear(global, 1), "playbacktype.radio_needs_focus", Fmt("second vessel (no focus): Radio %s (expected 0), Global %s (expected 1)", VolStr(radio).c_str(), VolStr(global).c_str()));
    }
    RestoreDefaultLevels();
}

// =====================================================================================================
// Playback type fades in the atmosphere, with the third vessel in focus, held 25 km up: the air pressure there (a few kPa) is below the
// tenth of an atmosphere at which XRSound plays at full volume, so the pressure fade is partial.
// =====================================================================================================
void TestModule::StartAtmosphereFadeStep()
{
    if (!m_ves3)
    {
        Skip("playbacktype.fades.in_atmosphere", "no third XRSound vessel in the scenario");
        return;
    }
    m_holdStatus = AirborneStatus(25000, 150, 0);
    m_holdThird = true;
    m_vessel3->DefSetStateEx(&m_holdStatus);
    m_ves3->SetSetting(SS::EnableVerboseLogging, 1);
    for (const VT t : ALL_VOLUME_TYPES)
        m_ves3->SetVolume(t, 1.0f);
}

bool TestModule::AtmosphereFadeTick(const ULONGLONG now)
{
    if (!m_ves3) return true;
    if (now - m_tStep < 1500) return false;     // let the vessel settle into its held state
    const double fraction = m_vessel3->GetAtmPressure() / (101325.0 / 10);
    Report((fraction > 0.05) && (fraction < 0.95), "playbacktype.fades.in_atmosphere.partial_pressure",
           Fmt("static pressure %.0f Pa at %.0f m: %.3f of the pressure for full volume (expected between 0.05 and 0.95)", m_vessel3->GetAtmPressure(), m_vessel3->GetAltitude(), fraction));
    CheckFades(m_ves3, m_vessel3, "in_atmosphere");
    for (const VT t : ALL_VOLUME_TYPES)
    {
        float def = 1.0f;
        if (m_ves3->GetDefaultVolume(t, def))
            m_ves3->SetVolume(t, def);
    }
    RestoreSetting(m_ves3, SS::EnableVerboseLogging);
    PlaceThirdVessel(Situation::Landed, true);      // park it
    oapiSetFocusObject(m_vessel->GetHandle());
    oapiCameraAttach(m_vessel->GetHandle(), 1);
    return true;
}

// =====================================================================================================
// Module sound: it plays, and changing its volume while it plays does not restart it
// =====================================================================================================
void TestModule::StartModuleSound()
{
    float v = -1;
    const bool g = m_mod->GetVolume(SND_MOD, v);
    Report(g && Near(v, 1.0, 1e-5), "module.sound_volume_default_1", Fmt("get=%d v=%g", g, v));
    const bool s = m_mod->SetVolume(SND_MOD, 0.6f);
    const bool p = m_mod->PlayWav(SND_MOD, true);
    m_pMod0 = m_mod->GetPlayPosition(SND_MOD);
    m_mod->GetVolume(SND_MOD, v);
    Report(s && p && Near(v, 0.6, 1e-5) && m_mod->IsWavPlaying(SND_MOD), "module.sound_plays_with_stored_volume", Fmt("set=%d play=%d stored=%g", s, p, v));
    m_mod->SetVolume(VT::Custom, 0.5f);
    m_mod->SetVolume(SND_MOD, 0.3f);
}

void TestModule::FinishModuleSound()
{
    const int p = m_mod->GetPlayPosition(SND_MOD);
    Report(m_mod->IsWavPlaying(SND_MOD) && (p - m_pMod0 >= 300), "module.setvolume_while_playing_does_not_restart", Fmt("pos0=%d pos1=%d", m_pMod0, p));
    float def = 1.0f;
    m_mod->GetDefaultVolume(VT::Custom, def);
    m_mod->SetVolume(VT::Custom, def);
    m_mod->SetVolume(SND_MOD, 1.0f);
    m_mod->StopWav(SND_MOD);
}

// =====================================================================================================
// Simulation pause: sounds hold their position while paused, calls still work, and they continue from there on resume
// =====================================================================================================
void TestModule::StartPauseStage()
{
    const bool ld = m_ves->LoadWav(SND_PAUSE, FILE_WAV, PT::Global);
    m_ves->SetVolume(SND_PAUSE, 1.0f);
    const bool p = m_ves->PlayWav(SND_PAUSE, true);
    Report(ld && p && m_ves->IsWavPlaying(SND_PAUSE), "pause.setup", Fmt("load=%d play=%d", ld, p));
}

bool TestModule::RequestPause(const ULONGLONG now)
{
    if (!StartPauseTimer(this))
    {
        Report(false, "pause.timer_started", "SetTimer failed; simulation was not paused");
        m_ves->StopWav(SND_PAUSE);
        return false;
    }
    m_p0 = m_ves->GetPlayPosition(SND_PAUSE);
    m_ves->GetEffectiveVolume(SND_PAUSE, m_pauseEffectiveBefore);
    m_tPauseReq = now;
    Log(Fmt("XRSOUNDTEST INFO requesting sim pause: sound %d position %d ms, tick %llu", SND_PAUSE, m_p0, static_cast<unsigned long long>(now)));
    oapiSetPause(true);
    return true;
}

void TestModule::PauseTick(const ULONGLONG now)
{
    if (!m_pauseHookStarted)
    {
        m_pauseHookStarted = true;
        m_tPauseHook = now;
        m_pA = m_ves->GetPlayPosition(SND_PAUSE);
        float effective = -1.0f;
        const bool effectiveRead = m_ves->GetEffectiveVolume(SND_PAUSE, effective);
        Report(effectiveRead && Near(effective, m_pauseEffectiveBefore, 0.003), "effective_volume.paused_retains_gain", Fmt("before=%g paused=%g", m_pauseEffectiveBefore, effective));
        Log(Fmt("XRSOUNDTEST INFO paused: first timer call %llu ms after the pause request; position %d (was %d at request)", static_cast<unsigned long long>(now - m_tPauseReq), m_pA, m_p0));
        return;
    }
    const ULONGLONG elapsed = now - m_tPauseHook;
    if (!m_pauseActionsDone && (elapsed >= 500))
    {
        m_pauseActionsDone = true;
        const bool a1 = m_ves->SetVolume(SND_PAUSE, 0.3f);
        float vv = -1;
        m_ves->GetVolume(SND_PAUSE, vv);
        const bool airConditioning = m_ves->GetDefaultSoundEnabled(XRSound::AirConditioning);
        const bool a2 = m_ves->SetDefaultSoundEnabled(XRSound::AirConditioning, false);
        const bool a3 = m_ves->SetDefaultSoundEnabled(XRSound::AirConditioning, true);
        m_ves->SetDefaultSoundEnabled(XRSound::AirConditioning, airConditioning);
        float custom = 1.0f;
        m_ves->GetVolume(VT::Custom, custom);
        const bool a4 = m_ves->PlayWav(SND_PAUSE, true);                // already playing: only its loop and volume change
        const bool a5 = m_ves->SetVolume(VT::Custom, 0.8f);
        const bool a6 = m_ves->SetPlaybackType(SND_PAUSE, PT::Radio);
        const bool a7 = m_ves->SetPaused(SND_PAUSE, false);             // an explicit un-pause while the sim itself is paused
        m_ves->SetVolume(VT::Custom, custom);
        m_pB = m_ves->GetPlayPosition(SND_PAUSE);
        Report(a1 && a2 && a3 && a4 && a5 && a6 && a7 && Near(vv, 0.3, 1e-5), "pause.calls_succeed_while_paused",
               Fmt("SetVolume=%d(v=%g) SetDefaultSoundEnabled(false)=%d (true)=%d PlayWav=%d SetVolume(Custom)=%d SetPlaybackType=%d SetPaused(false)=%d posAfterCalls=%d", a1, vv, a2, a3, a4, a5, a6, a7, m_pB));
    }
    if (!m_pauseMidDone && (elapsed >= 2500))
    {
        m_pauseMidDone = true;
        m_pMid = m_ves->GetPlayPosition(SND_PAUSE);
    }
    if (elapsed >= 4000)
    {
        m_pC = m_ves->GetPlayPosition(SND_PAUSE);
        const bool playing = m_ves->IsWavPlaying(SND_PAUSE);
        // the sim was paused for 'elapsed' ms of real time; the position must not have advanced by anything like that
        Report(playing && (m_pC - m_pA <= 400) && (m_pC >= m_pA), "pause.position_frozen_during_sim_pause",
               Fmt("wallPausedMs=%llu posAtPause=%d posAfterCalls=%d posMid(2500)=%d posEnd=%d deltaDuringPause=%d playing=%d hookCallsWhilePaused=%d",
                   static_cast<unsigned long long>(elapsed), m_pA, m_pB, m_pMid, m_pC, m_pC - m_pA, playing, m_pauseTimerCalls));
        Report((m_pB - m_pA <= 300) && (m_pMid - m_pB <= 300), "pause.position_frozen_after_calls", Fmt("A=%d B=%d mid=%d end=%d", m_pA, m_pB, m_pMid, m_pC));
        m_tResumeReq = now;
        m_stage = ST_RESUME_FIRST;
        oapiSetPause(false);
    }
}
