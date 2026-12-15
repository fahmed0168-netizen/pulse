// video_host.cpp - non-Windows stand-in so the game still builds and runs headless
#include "video.h"
#include "platform.h"
#include <cstdio>

namespace vid {

bool tools_present(std::string& detail) {
    detail = "YouTube playback needs the Windows build (yt-dlp.exe + mpv.exe)";
    return false;
}

bool fetch(const std::string& url, const std::string& cacheDir, VideoJob& job,
           std::function<void(const std::string&, float)> progress) {
    job.url = url;
    job.err = "YouTube playback needs the Windows build";
    if (progress) progress("not available on this build", 1.0f);
    return false;
}

bool player_start(void*, const std::string&, int) { return false; }
double player_pos() { return -1; }
bool player_playing() { return false; }
void player_pause(bool) {}
void player_set_volume(int) {}
void player_stop() {}
const char* player_last_error() { return "no video player on this build"; }

}  // namespace vid
