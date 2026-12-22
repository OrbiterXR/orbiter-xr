// ==============================================================
// miniaudio implementation of the ISound API
// 
// Copyright (c) 2025 Gondos
// Licensed under the MIT License
// ==============================================================
#include "stb_vorbis.c"
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "ISound.h"

#include "OrbiterAPI.h"

#ifdef XRSOUND_DEBUG_GUI
#include <imgui.h>
static std::list<ISound *> g_soundList;

class ISoundDialog: public ImGuiDialog
{
public:
    ISoundDialog():ImGuiDialog("Audio debug") {}
    void OnDraw() override {
        if (ImGui::BeginTable("table", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Resizable)) {
            ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 70.0f);
            ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 70.0f);
            ImGui::TableSetupColumn("Filename", ImGuiTableColumnFlags_WidthStretch);
            for (const auto &sound: g_soundList) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                switch (sound->m_state) {
                    case ISound::State::PLAYING: ImGui::TextUnformatted("PLAYING"); break;
                    case ISound::State::PAUSED:  ImGui::TextUnformatted("PAUSED"); break;
                    case ISound::State::STOPPED: ImGui::TextUnformatted("STOPPED"); break;
                }

                ImGui::TableNextColumn();
                if (ma_sound_is_looping(&sound->m_sound)) {
                    ImGui::TextUnformatted("Looping");
                } else {
                    ImGui::TextUnformatted("One shot");
                }

                ImGui::TableNextColumn();
                ImGui::TextUnformatted(sound->m_filename.c_str());
            }
            ImGui::EndTable();
        }
    }
};


static void OpenSoundDlgClbk(void *context)
{
    ISoundDialog *dbg = (ISoundDialog *)context;
    oapiOpenDialog(dbg);
}
#endif

ISoundEngine::ISoundEngine()
{
#ifdef XRSOUND_DEBUG_GUI
    m_dbgWin = new ISoundDialog();
    m_dwdbgWin = oapiRegisterCustomCmd((char*)"Audio debug", (char*)"This dialog allows to visualize active sound instances", OpenSoundDlgClbk, m_dbgWin);
#endif
    ma_engine_config engineConfig = ma_engine_config_init();
    engineConfig.defaultVolumeSmoothTimeInPCMFrames = 4096;

    if (ma_engine_init(&engineConfig, &m_engine) != MA_SUCCESS) {
        oapiWriteLog("XRSound: Error initialising miniaudio engine");
        return;
    }
    m_initialized = true;
}

ISoundEngine::~ISoundEngine()
{
#ifdef XRSOUND_DEBUG_GUI
    if (m_dwdbgWin) oapiUnregisterCustomCmd(m_dwdbgWin);
    delete m_dbgWin;
#endif

    if (!m_initialized) return;

    for (auto &snd: releasedSounds) {
        delete snd;
    }
    ma_engine_uninit(&m_engine);

}

void ISoundEngine::LogFileErrorOnce(const char *pMessage, const char *soundFileName) const
{
    if (!m_loggedFileErrors.insert(std::string(pMessage) + soundFileName).second)
        return;     // already logged this session

    // Route filenames as data for compatibility with Orbiter 2024 logging.
    oapiWriteLogV("%s%s (logged once per session)", pMessage, soundFileName);
}

ISound *ISoundEngine::play2D(const char *soundFileName, const bool playLooped, const bool startPaused, const bool track)
{
    if (!m_initialized) return nullptr;

    CheckReleased();
    ISound *snd = nullptr;
    try {
        snd = new ISound(&m_engine, soundFileName, playLooped, startPaused);
    }
    catch (...) {
        // Keep the filename as data; passing it as a format string can crash Orbiter 2024.
        LogFileErrorOnce("XRSound: Error loading sound file: ", soundFileName);
        return nullptr;
    }

    if (startPaused || track)
        return snd;

    Release(snd);
    return nullptr;
}

bool ISoundEngine::getSoundLengthMillis(const char *soundFileName, unsigned int &lengthMillis) const
{
    if (!soundFileName || !*soundFileName) return false;

    // zero format/channels/sample rate in the default config means "use the file's native values", so outputSampleRate below
    // is the rate that the length in PCM frames is expressed in.
    ma_decoder_config config = ma_decoder_config_init_default();
    ma_decoder decoder;
    if (ma_decoder_init_file(soundFileName, &config, &decoder) != MA_SUCCESS) {
        LogFileErrorOnce("XRSound: could not open sound file to get its length: ", soundFileName);
        return false;
    }

    ma_uint64 lengthInFrames = 0;
    const ma_result result = ma_decoder_get_length_in_pcm_frames(&decoder, &lengthInFrames);
    const ma_uint32 sampleRate = decoder.outputSampleRate;
    ma_decoder_uninit(&decoder);

    if (result != MA_SUCCESS || lengthInFrames == 0 || sampleRate == 0) {
        return false;   // length is unknown (e.g., a format that cannot report it) or zero
    }

    const ma_uint64 millis = (lengthInFrames * 1000) / sampleRate;
    lengthMillis = (millis > 0xFFFFFFFFull) ? 0xFFFFFFFFu : static_cast<unsigned int>(millis);
    return true;
}

void ISoundEngine::Release(ISound *snd)
{
    if (!m_initialized) return;
    if (!snd) return;

    CheckReleased();
    if (snd->isFinished())
        delete snd;
    else
        releasedSounds.push_back(snd);
}

void ISoundEngine::CheckReleased()
{
    for (auto it = releasedSounds.begin(); it != releasedSounds.end();) {
        if ((*it)->isFinished()) {
            delete *it;
            it = releasedSounds.erase(it);
        } else {
            ++it;
        }
    }
}


ISound::ISound(ma_engine* engine,
               const char* filename,
               const bool looped,
               const bool paused)
{
    if (ma_result r = ma_sound_init_from_file(
            engine,
            filename,
            MA_SOUND_FLAG_STREAM,
            nullptr,
            nullptr,
            &m_sound); r != MA_SUCCESS) {
        throw "Failed to load sound";
    }

    if (looped) {
        ma_uint64 length = 0;
        ma_uint32 sampleRate = 0;
        if (ma_sound_get_length_in_pcm_frames(&m_sound, &length) == MA_SUCCESS &&
            ma_sound_get_data_format(&m_sound, nullptr, nullptr, &sampleRate, nullptr, 0) == MA_SUCCESS &&
            sampleRate != 0 && length != 0 && length < static_cast<ma_uint64>(sampleRate) * 2) {
            // Short streams can reach EOF during prefill. Even with MA_SOUND_FLAG_LOOPING
            // set up front, playback can skip a buffer or repeat after looping is turned off.
            // Decode short loops to avoid both problems.
            ma_sound_uninit(&m_sound);
            if (ma_sound_init_from_file(engine, filename, MA_SOUND_FLAG_DECODE, nullptr, nullptr, &m_sound) != MA_SUCCESS) {
                throw "Failed to load sound";
            }
        }
    }

    ma_sound_set_looping(&m_sound, looped);
    ma_sound_set_pan(&m_sound, 0.0f);

    m_state = State::PAUSED;

    if (!paused) {
        m_state = State::PLAYING;
        ma_sound_start(&m_sound);
    }
#ifdef XRSOUND_DEBUG_GUI
    m_filename = filename;
    g_soundList.push_back(this);
#endif
}

ISound::~ISound()
{
    ma_sound_uninit(&m_sound);
#ifdef XRSOUND_DEBUG_GUI
    g_soundList.remove(this);
#endif
}

void ISound::setIsLooped(const bool looped)
{
    ma_sound_set_looping(&m_sound, looped);	
}

void ISound::setIsPaused(const bool paused)
{
    switch(m_state) {
    case State::PAUSED:
        if (!paused) {
            // Cancel the stop scheduled by the pause fade.
            // MA_UINT64_MAX restores the default of no scheduled stop.
			ma_sound_set_stop_time_in_pcm_frames(&m_sound, MA_UINT64_MAX);
            // Reset fader if the sound was previously paused
            ma_sound_set_fade_in_pcm_frames(&m_sound, -1.0f, 1.0f, 0);
            ma_sound_start(&m_sound);
            m_state = State::PLAYING;
        }
        break;
    case State::PLAYING:
        if (paused) {
            ma_sound_stop_with_fade_in_milliseconds(&m_sound, FADEOUT);
            m_state = State::PAUSED;
        }
        break;
    case State::STOPPED:
        oapiWriteLog("XRSound: trying to [un]pause a stopped sound");
        break;
    }
}

void ISound::setPan(const float pan)
{
    // -1.0 = left, 0 = center, +1.0 = right
    ma_sound_set_pan(&m_sound, pan);
}

bool ISound::setPlayPosition(const unsigned int pos)
{
    ma_uint32 sampleRate = 0;
    if (ma_sound_get_data_format(&m_sound, nullptr, nullptr, &sampleRate, nullptr, 0) != MA_SUCCESS || sampleRate == 0)
        return false;

    const ma_uint64 frame = (static_cast<ma_uint64>(sampleRate) * pos) / 1000;
    ma_uint64 length = 0;
    if ((ma_sound_get_length_in_pcm_frames(&m_sound, &length) == MA_SUCCESS) && (length > 0) && (frame > length))
        return false;

    return ma_sound_seek_to_pcm_frame(&m_sound, frame) == MA_SUCCESS;
}

bool ISound::getPlayPosition(unsigned int &pos) const
{
    ma_uint64 frame = 0;
    ma_uint32 sampleRate = 0;
    if (ma_sound_get_cursor_in_pcm_frames(&m_sound, &frame) != MA_SUCCESS ||
        ma_sound_get_data_format(&m_sound, nullptr, nullptr, &sampleRate, nullptr, 0) != MA_SUCCESS || sampleRate == 0)
        return false;

    pos = static_cast<unsigned int>((frame * 1000) / sampleRate);
    return true;
}
