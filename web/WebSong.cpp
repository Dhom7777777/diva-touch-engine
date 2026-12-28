#include <emscripten/emscripten.h>

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
	std::vector<float> g_songPcm;
	int g_songRate = 0;
	int g_songChannels = 0;
	float g_vocalGain = 1.0f;
}

extern "C"
{
	EMSCRIPTEN_KEEPALIVE int dt_song_decode(const char* path, float vocalGain)
	{
		g_songPcm.clear(); g_songPcm.shrink_to_fit();
		g_songRate = g_songChannels = 0;
		g_vocalGain = vocalGain;

		FILE* f = std::fopen(path, "rb");
		if (!f) return -1;
		std::fseek(f, 0, SEEK_END);
		const long size = std::ftell(f);
		std::fseek(f, 0, SEEK_SET);
		if (size <= 0) { std::fclose(f); return -2; }
		std::vector<uint8_t> bytes(static_cast<size_t>(size));
		const size_t got = std::fread(bytes.data(), 1, bytes.size(), f);
		std::fclose(f);
		if (got != bytes.size()) return -3;

		int err = 0;
		stb_vorbis* dec = stb_vorbis_open_memory(bytes.data(), static_cast<int>(bytes.size()), &err, nullptr);
		if (!dec) return -100 - err;
		const stb_vorbis_info info = stb_vorbis_get_info(dec);
		const unsigned frames = stb_vorbis_stream_length_in_samples(dec);
		if (!info.sample_rate || info.channels < 1 || info.channels > 8 ||
			(frames && frames > static_cast<unsigned>(info.sample_rate) * 900u))
		{ stb_vorbis_close(dec); return -4; }

		const bool hasVocals = info.channels >= 4;
		const int readCh = hasVocals ? 4 : std::min(info.channels, 2);
		const float scale = hasVocals ? 0.65f : 0.80f;
		g_songPcm.reserve(static_cast<size_t>(frames ? frames : info.sample_rate * 300u) * 2);

		constexpr int kChunk = 4096;
		std::vector<float> pcm(static_cast<size_t>(kChunk) * readCh);
		for (;;)
		{
			const int n = stb_vorbis_get_samples_float_interleaved(dec, readCh, pcm.data(), kChunk * readCh);
			if (n <= 0) break;
			for (int i = 0; i < n; ++i)
			{
				const float* s = &pcm[static_cast<size_t>(i) * readCh];
				float l = s[0], r = readCh > 1 ? s[1] : s[0];
				if (hasVocals) { l += s[2] * g_vocalGain; r += s[3] * g_vocalGain; }
				g_songPcm.push_back(std::clamp(l * scale, -1.0f, 1.0f));
				g_songPcm.push_back(std::clamp(r * scale, -1.0f, 1.0f));
			}
		}
		stb_vorbis_close(dec);
		g_songRate = info.sample_rate;
		g_songChannels = info.channels;
		return static_cast<int>(g_songPcm.size() / 2);
	}

	EMSCRIPTEN_KEEPALIVE float* dt_song_pcm() { return g_songPcm.empty() ? nullptr : g_songPcm.data(); }
	EMSCRIPTEN_KEEPALIVE int dt_song_rate() { return g_songRate; }
	EMSCRIPTEN_KEEPALIVE int dt_song_channels() { return g_songChannels; }
	EMSCRIPTEN_KEEPALIVE void dt_song_free() { g_songPcm.clear(); g_songPcm.shrink_to_fit(); }
}
