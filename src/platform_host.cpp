// platform_host.cpp - headless platform for testing the game on Linux
#include "platform.h"
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <ctime>
#include <unistd.h>

static double g_vnow = 0;
static AudioData g_ad;
static double g_play_start = 0;
static bool g_playing = false;
static bool g_paused = false;
static int g_volume = 80;
static std::string g_save = "/tmp/pulse-test";

namespace plat {

void host_advance(double dt) { g_vnow += dt; }
void host_set_save_dir(const std::string& s) { g_save = s; }

void attach_game(Game*) {}
bool init(const char*, int, int) { return true; }
int client_width() { return 1280; }
int client_height() { return 720; }
void shutdown() {}
bool pump() { return true; }
void present(Frame&) {}
double now() { return g_vnow; }
void sleep_ms(int) {}

std::string exe_dir() {
    char buf[1024];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return ".";
    buf[n] = 0;
    std::string p(buf);
    size_t s = p.find_last_of('/');
    return s == std::string::npos ? std::string(".") : p.substr(0, s);
}

std::string save_dir() {
    make_dir(g_save);
    return g_save;
}

bool make_dir(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i < path.size(); i++) {
        cur += path[i];
        if (path[i] == '/' && cur.size() > 1) mkdir(cur.c_str(), 0755);
    }
    mkdir(path.c_str(), 0755);
    return true;
}

std::vector<std::string> list_dir(const std::string& path) {
    std::vector<std::string> out;
    DIR* d = opendir(path.c_str());
    if (!d) return out;
    struct dirent* e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        out.push_back(e->d_name);
    }
    closedir(d);
    return out;
}

bool audio_open(const std::string& path, std::string& err) {
    g_ad = AudioData();
    g_playing = false;
    return load_audio_file(path, g_ad, err);
}
const AudioData& audio_data() { return g_ad; }
void audio_play(double from_sec) {
    g_play_start = g_vnow - from_sec;
    g_playing = true;
    g_paused = false;
}
void audio_stop() { g_playing = false; }
void audio_pause(bool p) { g_paused = p; }
bool audio_playing() { return g_playing && !g_paused; }
double audio_pos() {
    if (!g_playing) return 0;
    return g_vnow - g_play_start;
}
void audio_volume(int pct) { g_volume = pct; }

void set_title(const std::string&) {}
std::string clipboard_text() { return std::string(); }
void* create_child(int, int, int, int) { return nullptr; }
void move_child(void*, int, int, int, int) {}
void destroy_child(void*) {}
void toggle_fullscreen() {}
bool fullscreen() { return false; }

}  // namespace plat
