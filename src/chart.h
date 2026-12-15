// chart.h - onset analysis and automatic chart generation
#pragma once
#include "core.h"
#include <functional>

struct Onset {
    double t = 0;          // seconds
    float strength = 0;    // 0..1 relative to the loudest onset
    float centroid = 0;    // spectral centroid 0..1 (brightness)
    float sustain = 0;     // seconds the energy stays up after the hit
};

struct Analysis {
    double bpm = 120;
    double offset = 0;   // time of the first grid line, seconds
    double duration = 0;
    int sr = 22050;
    std::vector<Onset> onsets;
};

struct Note {
    double t = 0;
    double end = 0;   // > t for hold notes
    int lane = 0;
    float strength = 0;
    bool is_hold() const { return end > t + 0.12; }
};

struct Chart {
    double bpm = 120;
    double offset = 0;
    double duration = 0;
    int difficulty = 1;
    std::vector<Note> player;
    std::vector<Note> opponent;
    int count(int lane) const {
        int n = 0;
        for (auto& x : player)
            if (x.lane == lane) n++;
        return n;
    }
};

typedef std::function<void(float, const char*)> ProgressFn;

// mono samples at any sr; analysis resamples internally to 22050
Analysis analyze_audio(const std::vector<float>& mono, int sr, ProgressFn progress = nullptr);
Chart build_chart(const Analysis& a, int difficulty);
float chart_stars(const Chart& c, int lanes);
const char* difficulty_name(int d);

bool save_analysis(const std::string& path, const Analysis& a);
bool load_analysis(const std::string& path, Analysis& a);
