// game.h - PULSE game states
#pragma once
#include "chart.h"
#include "core.h"
#include "video.h"
#include <string>
#include <vector>

struct SongEntry {
    std::string path;
    std::string name;
    double bpm = 0;
    float stars = 0;
    bool have_analysis = false;
    Analysis analysis;
};

struct Settings {
    int difficulty = 1;
    int lanes = 4;              // 4K or 7K
    bool downscroll = true;     // notes fall onto the line
    int key[7] = {0x44, 0x46, 0x4A, 0x4B, 0x20, 0x53, 0x4C};  // D F J K / S D F SPACE J K L
    double offset_ms = 0;     // positive = notes later
    double scroll_speed = 1.0;
    int volume = 80;
    int width = 1280, height = 720;
    bool fullscreen = false;
    bool autoplay = false;
};

struct NoteState {
    double t = 0;
    double end = 0;      // hold end, 0 for taps
    int lane = 0;
    float strength = 0;
    int judge = 0;       // 0 pending, 1=300, 2=100, 3=50, 4=miss
    int tail_judge = 0;  // holds only
    bool holding = false;
    bool is_hold() const { return end > t + 0.12; }
};

struct Particle {
    float x, y, vx, vy, life, maxlife, size;
    u32 col;
};

struct Popup {
    float x, y, life, maxlife;
    u32 col;
    std::string text;
};

enum GameState {
    ST_MENU = 0,
    ST_URL,
    ST_LOADING,
    ST_PLAY,
    ST_PAUSE,
    ST_RESULTS,
    ST_SETTINGS,
    ST_HELP,
    ST_BIND,
};

class Game {
public:
    void init(int w, int h);
    void resize(int w, int h);
    void update(double dt);
    void draw(Frame& fb);
    void key_down(int vk);
    void key_up(int vk);
    void mouse_move(int x, int y);
    void mouse_down(int x, int y);
    bool quit = false;
    void save_settings();
    void load_settings();

    // set by the host so the loading screen can be presented while analysing
    void (*yield_hook)(Game&) = nullptr;

    void panel(int& px, int& py, int& pw, int& ph) const;
    int lane_for_key(int vk) const;
    float lane_x(int lane) const;
    void set_autoplay(bool v) { settings.autoplay = v; }
    void set_difficulty(int d) { settings.difficulty = clampi(d, 0, 2); }
    int state_id() const { return (int)state; }
    void set_lanes(int n) { settings.lanes = n; layout(nullptr); }
    std::string stats_line() const;

private:
    void scan_songs();
    void start_song(int index);
    void build_stage();
    void begin_play();
    void restart();
    void finish_song(bool failed);
    void hit_lane(int lane, double song_time);
    void update_play(double dt);
    void spawn_hit(int lane, u32 col, float x, float y, bool strong);
    void add_popup(const char* text, u32 col);
    void draw_stage(Frame& fb);
    void draw_lanes(Frame& fb);
    void draw_notes(Frame& fb);
    void draw_receptors(Frame& fb);
    void draw_hud(Frame& fb);
    void draw_menu(Frame& fb);
    void draw_loading(Frame& fb);
    void draw_pause(Frame& fb);
    void draw_results(Frame& fb);
    void draw_settings(Frame& fb);
    void draw_help(Frame& fb);
    void draw_url(Frame& fb);
    void draw_bind(Frame& fb);
    void draw_video_frame(Frame& fb);
    void start_youtube();
    void stop_video();
    void draw_center_panel(Frame& fb, double song_time);
    void layout(Frame* fb);

    // layout
    int W = 1280, H = 720;
    float scale = 1.0f;
    float laneW = 96, laneGap = 8, playerCx = 900, oppCx = 380, receptorY = 100, pps = 440;

    Frame bg;  // cached stage

    GameState state = ST_MENU;
    GameState prev_state = ST_MENU;
    std::vector<SongEntry> songs;
    int sel = 0;
    int sel_diff = 1;
    int settings_row = 0;
    Settings settings;
    std::string base_dir;
    std::string status_msg;
    double status_until = 0;

    // youtube
    std::string url_text;
    std::string url_status;
    VideoJob job;
    bool video_active = false;
    void* video_child = nullptr;
    double last_video_pos = 0;

    // loading
    float load_progress = 0;
    std::string load_msg;
    int pending_song = -1;

    // play (osu!mania style: one field)
    int bind_lane = 0;
    std::vector<float> hit_errors;   // ms, most recent last
    double err_sum = 0;
    int err_count = 0;
    int n300 = 0, n100 = 0, n50 = 0, n_miss2 = 0, tail_total = 0;
    Chart chart;
    std::vector<NoteState> player_notes;
    std::vector<NoteState> opp_notes;
    size_t player_cursor = 0, opp_cursor = 0;
    double song_time = 0;
    double song_start = 0;
    bool playing = false;
    double score = 0;
    int combo = 0, max_combo = 0;
    int n_perfect = 0, n_good = 0, n_bad = 0, n_miss = 0;
    float health = 50;
    bool failed = false;
    double anim_time = 0;
    float beat_pulse = 0;
    float lane_flash[7] = {0, 0, 0, 0, 0, 0, 0};
    float opp_flash[7] = {0, 0, 0, 0, 0, 0, 0};
    bool lane_held[7] = {false, false, false, false, false, false, false};
    std::vector<Particle> parts;
    std::vector<Popup> popups;
    std::string song_title;
    double last_frame_time = 0;
    int mouseX = 0, mouseY = 0;

    // menu item rects for mouse clicks
    Rect song_rects[32];
    int song_rect_count = 0;
    Rect diff_rects[3];
    Rect btn_settings, btn_help, btn_play;
    Rect settings_rects[6];
    int settings_rect_count = 0;
    Rect result_rects[2];
};
