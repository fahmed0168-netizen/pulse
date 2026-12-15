// platform.h - the small surface the game needs from the host system
#pragma once
#include "core.h"
#include "audio.h"
#include <string>

class Game;

namespace plat {

void attach_game(Game* g);

bool init(const char* title, int w, int h);
int client_width();
int client_height();
void shutdown();
bool pump();               // message loop; false when the window closes
void present(Frame& fb);   // show the frame
double now();              // seconds, monotonic
void sleep_ms(int ms);
std::string exe_dir();
std::string save_dir();    // where settings and charts live
bool make_dir(const std::string& path);
std::vector<std::string> list_dir(const std::string& path);

// audio
bool audio_open(const std::string& path, std::string& err);  // decode, keep samples
const AudioData& audio_data();
void audio_play(double from_sec);
void audio_stop();
void audio_pause(bool paused);
bool audio_playing();
double audio_pos();  // seconds since the song started
void audio_volume(int pct);

// window
void set_title(const std::string& t);
std::string clipboard_text();
void* create_child(int x, int y, int w, int h);
void move_child(void* win, int x, int y, int w, int h);
void destroy_child(void* h);
void toggle_fullscreen();
bool fullscreen();

}  // namespace plat
