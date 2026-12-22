// Copyright (c) 2026 Douglas Beachy and contributors
// SPDX-License-Identifier: MIT

#include <cmath>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "ISound.h"
#include "catch2/catch_all.hpp"

namespace {

namespace fs = std::filesystem;
constexpr unsigned sampleRate = 48000;
constexpr unsigned channels = 2;

class WaveFile
{
public:
	WaveFile()
	{
		std::random_device random;
		for (int attempt = 0; attempt < 32; ++attempt) {
			auto candidate = fs::temp_directory_path() / ("XRSoundLoop-" + std::to_string(random()));
			if (fs::create_directory(candidate)) {
				directory = candidate;
				return;
			}
		}
		throw std::runtime_error("Could not create temporary sound directory");
	}

	~WaveFile()
	{
		std::error_code error;
		fs::remove(directory / "wave.wav", error);
		fs::remove(directory, error);
	}

	void write(unsigned frames)
	{
		samples.resize(frames * channels);
		for (unsigned i = 0; i < frames; ++i) {
			for (unsigned ch = 0; ch < channels; ++ch)
				samples[i * channels + ch] = static_cast<ma_int16>(8000 + (i * 137 + ch * 101) % 16001);
		}

		ma_encoder encoder;
		auto config = ma_encoder_config_init(ma_encoding_format_wav, ma_format_s16, channels, sampleRate);
		REQUIRE(ma_encoder_init_file(path().c_str(), &config, &encoder) == MA_SUCCESS);
		auto result = ma_encoder_write_pcm_frames(&encoder, samples.data(), frames, nullptr);
		ma_encoder_uninit(&encoder);
		REQUIRE(result == MA_SUCCESS);
	}

	std::string path() const { return (directory / "wave.wav").string(); }
	std::vector<ma_int16> samples;

private:
	fs::path directory;
};

class OfflineEngine
{
public:
	explicit OfflineEngine(unsigned period)
	{
		auto config = ma_engine_config_init();
		config.noDevice = MA_TRUE;
		config.periodSizeInFrames = period;
		config.channels = channels;
		config.sampleRate = sampleRate;
		config.defaultVolumeSmoothTimeInPCMFrames = 4096;
		REQUIRE(ma_engine_init(&config, &engine) == MA_SUCCESS);
	}

	~OfflineEngine() { ma_engine_uninit(&engine); }
	ma_engine engine;
};

void checkPlayback(unsigned frames, unsigned period, bool initialLoop, bool finalLoop)
{
	CAPTURE(frames, period, initialLoop, finalLoop);
	WaveFile wave;
	wave.write(frames);
	OfflineEngine engine(period);
	ISound sound(&engine.engine, wave.path().c_str(), initialLoop, true);
	sound.setVolume(1.0f);
	sound.setIsLooped(initialLoop);
	sound.setIsPaused(false);

	std::vector<float> output(period * channels);
	unsigned total = finalLoop ? 3 * frames + period : frames + 3 * period;
	for (unsigned start = 0; start < total; start += period) {
		if (initialLoop != finalLoop && start == 10 * period)
			sound.setIsLooped(finalLoop);
		ma_uint64 read = 0;
		REQUIRE(ma_engine_read_pcm_frames(&engine.engine, output.data(), period, &read) == MA_SUCCESS);
		REQUIRE(read == period);
		for (unsigned i = 0; i < period; ++i) {
			const unsigned frame = start + i;
			// The first output frame precedes the first source frame.
			if (frame == 0)
				continue;
			for (unsigned ch = 0; ch < channels; ++ch) {
				float expected = 0.0f;
				if (finalLoop || frame <= frames)
					expected = wave.samples[((frame - 1) % frames) * channels + ch] / 32768.0f;
				const float sample = output[i * channels + ch];
				// Miniaudio can drop the final frame on stop. Loops must retain it.
				const bool lastFrameMayBeSilent = !finalLoop && frame == frames
					&& std::abs(sample) <= 0.00001f;
				if (!(std::abs(sample - expected) <= 0.00001f) && !lastFrameMayBeSilent) {
					CAPTURE(frame, ch, sample, expected);
					FAIL("Unexpected audio sample");
				}
			}
		}
	}
	CHECK(sound.isFinished() == (!finalLoop));
}

} // namespace

TEST_CASE("XRSound loops reproduce the entire waveform", "[xrsound][looping]")
{
	const unsigned period = GENERATE(480u, 512u);
	const unsigned frames = GENERATE(12000u, 72000u);
	checkPlayback(frames, period, true, true);
}

TEST_CASE("XRSound stops at the end when looping is disabled", "[xrsound][looping]")
{
	const unsigned period = GENERATE(480u, 512u);
	SECTION("One shot") { checkPlayback(12000, period, false, false); }
	SECTION("Disable during playback") { checkPlayback(12000, period, true, false); }
}

TEST_CASE("XRSound can enable looping during playback", "[xrsound][looping]")
{
	const unsigned period = GENERATE(480u, 512u);
	SECTION("Short clip") { checkPlayback(12000, period, false, true); }
	SECTION("Longer clip") { checkPlayback(72000, period, false, true); }
}
