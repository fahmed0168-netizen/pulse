// audio.h - decode a song file to mono float samples
#pragma once
#include "core.h"

struct AudioData {
    int sr = 0;
    int ch = 0;
    double duration = 0;
    std::vector<float> mono;  // mono mixdown at sr
};

// WAV (PCM 8/16/24/32 and float) or MP3.
bool load_audio_file(const std::string& path, AudioData& out, std::string& err);
std::vector<float> resample_linear(const std::vector<float>& in, int in_sr, int out_sr);
std::string lower_ext(const std::string& path);
bool file_exists(const std::string& path);
