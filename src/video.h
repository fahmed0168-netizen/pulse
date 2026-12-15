// video.h - YouTube fetch and embedded video playback
#pragma once
#include "core.h"
#include <functional>
#include <string>

struct VideoJob {
    std::string url;
    std::string id;
    std::string title;
    std::string mp4;    // downloaded video
    std::string wav;    // PCM dump used for charting
    std::string err;
};

namespace vid {

// Are the helper programs (yt-dlp.exe, mpv.exe) next to the game?
bool tools_present(std::string& detail);
// Download the video (<=360p mp4, no ffmpeg needed) and dump its audio to WAV.
bool fetch(const std::string& url, const std::string& cacheDir, VideoJob& job,
           std::function<void(const std::string&, float)> progress);

// Embedded player in a child window.
bool player_start(void* child_hwnd, const std::string& file, int volume);
double player_pos();
bool player_playing();
void player_pause(bool paused);
void player_set_volume(int pct);
void player_stop();
const char* player_last_error();

}  // namespace vid
