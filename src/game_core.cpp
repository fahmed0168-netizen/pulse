// game_core.cpp - state machine, song loading, input, scoring
#include "game.h"
#include "gfx.h"
#include "keys.h"
#include "platform.h"
#include "video.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

// small log next to the settings, so a failure on a machine I cannot test is
// at least diagnosable afterwards
static void plog(const char* fmt, ...) {
    static std::string path;
    if (path.empty()) path = plat::save_dir() + "/pulse.log";
    FILE* f = fopen(path.c_str(), "ab");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static const u32 LANE_COL[4] = {rgb(255, 62, 148), rgb(58, 196, 255), rgb(140, 240, 92), rgb(255, 172, 56)};

static int lane_for_key(int vk) {
    switch (vk) {
        case KEY_LEFT:
        case KEY_D: return 0;
        case KEY_DOWN:
        case KEY_F: return 1;
        case KEY_UP:
        case KEY_J: return 2;
        case KEY_RIGHT:
        case KEY_K: return 3;
        default: return -1;
    }
}

static std::string strip_ext(const std::string& p) {
    size_t s = p.find_last_of("/\\");
    std::string base = s == std::string::npos ? p : p.substr(s + 1);
    size_t d = base.find_last_of('.');
    if (d != std::string::npos) base = base.substr(0, d);
    return base;
}

void Game::init(int w, int h) {
    W = w;
    H = h;
    base_dir = plat::exe_dir();
    load_settings();
    scan_songs();
    state = ST_MENU;
    layout(nullptr);
}

void Game::resize(int w, int h) {
    W = w;
    H = h;
    layout(nullptr);
    build_stage();
    if (video_child) {
        int px, py, pw, ph;
        panel(px, py, pw, ph);
        plat::move_child(video_child, px, py, pw, ph);
    }
}

void Game::layout(Frame* fb) {
    scale = H / 720.0f;
    if (scale < 0.55f) scale = 0.55f;
    laneW = 92.0f * scale;
    laneGap = 10.0f * scale;
    playerCx = W * 0.755f;
    oppCx = W * 0.245f;
    receptorY = H * 0.135f;
    pps = (float)H * 0.60f * (float)settings.scroll_speed;
}

void Game::panel(int& px, int& py, int& pw, int& ph) const {
    px = (int)(W * 0.5f - W * 0.095f);
    pw = (int)(W * 0.19f);
    py = (int)(H * 0.16f);
    ph = (int)(H * 0.44f);
}

// ---------------------------------------------------------------- songs

void Game::scan_songs() {
    songs.clear();
    std::string dir = base_dir + "/songs";
    plat::make_dir(dir);
    std::vector<std::string> files = plat::list_dir(dir);
    std::sort(files.begin(), files.end());
    for (auto& f : files) {
        std::string ext = lower_ext(f);
        if (ext != "mp3" && ext != "wav") continue;
        SongEntry s;
        s.path = dir + "/" + f;
        s.name = strip_ext(f);
        songs.push_back(s);
    }
    if (sel >= (int)songs.size()) sel = songs.empty() ? 0 : (int)songs.size() - 1;
}

static std::string analysis_path(const SongEntry& s) {
    std::string dir = plat::save_dir() + "/charts";
    plat::make_dir(dir);
    std::string name = s.name;
    for (auto& c : name)
        if (c == '/' || c == '\\' || c == ':') c = '_';
    return dir + "/" + name + ".panalysis";
}

void Game::start_song(int index) {
    if (index < 0 || index >= (int)songs.size()) return;
    pending_song = index;
    state = ST_LOADING;
    load_progress = 0.02f;
    load_msg = "opening " + songs[index].name;
    if (yield_hook) yield_hook(*this);

    std::string err;
    if (!plat::audio_open(songs[index].path, err)) {
        status_msg = "cannot open song: " + err;
        status_until = plat::now() + 4.0;
        state = ST_MENU;
        return;
    }
    load_progress = 0.10f;
    load_msg = "decoding audio";
    if (yield_hook) yield_hook(*this);

    const AudioData& ad = plat::audio_data();
    std::string apath = analysis_path(songs[index]);
    Analysis a;
    bool ok = load_analysis(apath, a);
    if (!ok || fabs(a.duration - ad.duration) > 1.0) {
        load_progress = 0.15f;
        load_msg = "analysing audio";
        if (yield_hook) yield_hook(*this);
        Analysis fresh = analyze_audio(ad.mono, ad.sr, [this](float p, const char* msg) {
            load_progress = 0.15f + 0.80f * p;
            if (msg) load_msg = msg;
            if (yield_hook) yield_hook(*this);
        });
        if (fresh.onsets.empty()) {
            status_msg = "could not find any beats in this song";
            status_until = plat::now() + 4.0;
            state = ST_MENU;
            return;
        }
        save_analysis(apath, fresh);
        a = fresh;
    }
    songs[index].analysis = a;
    songs[index].have_analysis = true;
    songs[index].bpm = a.bpm;

    load_progress = 0.98f;
    load_msg = "building chart";
    if (yield_hook) yield_hook(*this);

    chart = build_chart(a, settings.difficulty);
    song_title = songs[index].name;
    if (chart.player.size() < 8) {
        status_msg = "that chart came out too sparse to play";
        status_until = plat::now() + 4.0;
        state = ST_MENU;
        return;
    }
    build_stage();
    begin_play();
}

void Game::begin_play() {
    player_notes.clear();
    opp_notes.clear();
    for (auto& n : chart.player) {
        NoteState s;
        s.t = n.t;
        s.lane = n.lane;
        s.strength = n.strength;
        player_notes.push_back(s);
    }
    for (auto& n : chart.opponent) {
        NoteState s;
        s.t = n.t;
        s.lane = n.lane;
        s.strength = n.strength;
        opp_notes.push_back(s);
    }
    player_cursor = 0;
    opp_cursor = 0;
    score = 0;
    combo = 0;
    max_combo = 0;
    n_perfect = n_good = n_bad = n_miss = 0;
    health = 50;
    failed = false;
    parts.clear();
    popups.clear();
    for (int i = 0; i < 4; i++) lane_flash[i] = opp_flash[i] = 0;
    song_time = 0;
    playing = true;
    if (!video_active) {
        plat::audio_volume(settings.volume);
        plat::audio_play(0.0);
    }
    state = ST_PLAY;
}

void Game::restart() {
    plat::audio_stop();
    if (video_active) {
        stop_video();
        video_active = true;
        int px, py, pw, ph;
        panel(px, py, pw, ph);
        video_child = plat::create_child(px, py, pw, ph);
        if (video_child) vid::player_start(video_child, job.mp4, settings.volume);
        last_video_pos = 0;
    }
    begin_play();
}

void Game::finish_song(bool fail) {
    playing = false;
    failed = fail;
    if (video_active) vid::player_pause(true);
    else plat::audio_stop();
    state = ST_RESULTS;
}

// ---------------------------------------------------------------- settings

void Game::save_settings() {
    std::string p = plat::save_dir() + "/pulse.ini";
    FILE* f = fopen(p.c_str(), "wb");
    if (!f) return;
    fprintf(f, "difficulty %d\n", settings.difficulty);
    fprintf(f, "offset_ms %.2f\n", settings.offset_ms);
    fprintf(f, "scroll_speed %.2f\n", settings.scroll_speed);
    fprintf(f, "volume %d\n", settings.volume);
    fprintf(f, "width %d\n", settings.width);
    fprintf(f, "height %d\n", settings.height);
    fprintf(f, "fullscreen %d\n", settings.fullscreen ? 1 : 0);
    fclose(f);
}

void Game::load_settings() {
    std::string p = plat::save_dir() + "/pulse.ini";
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return;
    char key[64];
    double val = 0;
    while (fscanf(f, "%63s %lf", key, &val) == 2) {
        if (!strcmp(key, "difficulty")) settings.difficulty = clampi((int)val, 0, 2);
        else if (!strcmp(key, "offset_ms")) settings.offset_ms = val;
        else if (!strcmp(key, "scroll_speed")) settings.scroll_speed = clampf((float)val, 0.5f, 2.5f);
        else if (!strcmp(key, "volume")) settings.volume = clampi((int)val, 0, 100);
        else if (!strcmp(key, "fullscreen")) settings.fullscreen = val != 0;
    }
    fclose(f);
}

// ---------------------------------------------------------------- update

void Game::update(double dt) {
    anim_time += dt;
    if (state == ST_PLAY) {
        update_play(dt);
    }
    // decay effects in every state so the menu stays calm
    for (int i = 0; i < 4; i++) {
        lane_flash[i] = std::max(0.f, lane_flash[i] - (float)dt * 5.0f);
        opp_flash[i] = std::max(0.f, opp_flash[i] - (float)dt * 5.0f);
    }
    for (size_t i = 0; i < parts.size();) {
        Particle& p = parts[i];
        p.life -= (float)dt;
        if (p.life <= 0) {
            parts[i] = parts.back();
            parts.pop_back();
            continue;
        }
        p.x += p.vx * (float)dt;
        p.y += p.vy * (float)dt;
        p.vy += 620.0f * (float)dt;
        p.vx *= (1.0f - 2.2f * (float)dt);
        i++;
    }
    for (size_t i = 0; i < popups.size();) {
        popups[i].life -= (float)dt;
        popups[i].y -= 46.0f * (float)dt;
        if (popups[i].life <= 0) {
            popups[i] = popups.back();
            popups.pop_back();
            continue;
        }
        i++;
    }
}

void Game::update_play(double dt) {
    double t;
    if (video_active) {
        double vp = vid::player_pos();
        if (vp >= 0) last_video_pos = vp;
        t = last_video_pos - settings.offset_ms / 1000.0;
    } else {
        t = plat::audio_pos() - settings.offset_ms / 1000.0;
    }
    if (t < 0) t = 0;
    song_time = t;
    beat_pulse = std::max(0.f, beat_pulse - (float)dt * 4.5f);

    // opponent notes fire on their own
    while (opp_cursor < opp_notes.size() && opp_notes[opp_cursor].t <= song_time) {
        int lane = opp_notes[opp_cursor].lane;
        opp_flash[lane] = 1.0f;
        opp_notes[opp_cursor].judge = 1;
        opp_cursor++;
    }
    if (settings.autoplay) {
        for (size_t i = 0; i < player_notes.size(); i++) {
            NoteState& n = player_notes[i];
            if (n.judge == 0 && song_time >= n.t - 0.001) hit_lane(n.lane, song_time);
            if (n.t > song_time + 1.0) break;
        }
    }
    // misses
    for (size_t i = 0; i < player_notes.size(); i++) {
        NoteState& n = player_notes[i];
        if (n.judge != 0) continue;
        if (n.t < song_time - 0.150) {
            n.judge = 4;
            n_miss++;
            combo = 0;
            health -= 6.0f;
            add_popup("MISS", rgb(255, 90, 90));
        }
        if (n.t > song_time + 1.0) break;
    }
    if (health <= 0) {
        health = 0;
        finish_song(true);
        return;
    }
    if (song_time > chart.duration - 0.05 || (player_cursor >= player_notes.size() && song_time > 1.0)) {
        finish_song(false);
        return;
    }
}

// ---------------------------------------------------------------- input

void Game::key_down(int vk) {
    if (state == ST_PLAY) {
        if (vk == KEY_ESC) {
            playing = false;
            if (video_active) vid::player_pause(true);
            else plat::audio_pause(true);
            state = ST_PAUSE;
            return;
        }
        int lane = lane_for_key(vk);
        if (lane >= 0) {
            lane_held[lane] = true;
            hit_lane(lane, song_time);
        }
        return;
    }
    if (state == ST_PAUSE) {
        if (vk == KEY_ESC || vk == KEY_ENTER || vk == KEY_SPACE) {
            state = ST_PLAY;
            playing = true;
            if (video_active) vid::player_pause(false);
            else plat::audio_pause(false);
        } else if (vk == KEY_R) {
            restart();
        } else if (vk == KEY_Q) {
            plat::audio_stop();
            stop_video();
            state = ST_MENU;
        }
        return;
    }
    if (state == ST_RESULTS) {
        if (vk == KEY_ENTER) {
            stop_video();
            state = ST_MENU;
        } else if (vk == KEY_R) {
            restart();
        }
        return;
    }
    if (state == ST_SETTINGS) {
        if (vk == KEY_ESC || vk == KEY_S) {
            save_settings();
            layout(nullptr);
            build_stage();
            state = ST_MENU;
            return;
        }
        if (vk == KEY_UP) settings_row = (settings_row + 5) % 6;
        if (vk == KEY_DOWN) settings_row = (settings_row + 1) % 6;
        int d = (vk == KEY_RIGHT) ? 1 : (vk == KEY_LEFT ? -1 : 0);
        if (d) {
            if (settings_row == 0) settings.offset_ms = clampf((float)(settings.offset_ms + d * 5.0), -300, 300);
            if (settings_row == 1) settings.scroll_speed = clampf((float)(settings.scroll_speed + d * 0.05f), 0.5f, 2.5f);
            if (settings_row == 2) settings.volume = clampi(settings.volume + d * 5, 0, 100);
            if (settings_row == 3) settings.difficulty = clampi(settings.difficulty + d, 0, 2);
            layout(nullptr);
            save_settings();
        }
        return;
    }
    if (state == ST_URL) {
        if (vk == KEY_ENTER) start_youtube();
        else if (vk == KEY_ESC) {
            url_status.clear();
            state = ST_MENU;
        } else if (vk == KEY_V) {
            url_text = plat::clipboard_text();
        }
        return;
    }
    if (state == ST_HELP) {
        if (vk == KEY_ESC || vk == KEY_H || vk == KEY_ENTER) state = ST_MENU;
        return;
    }
    if (state == ST_MENU) {
        if (vk == KEY_UP && !songs.empty()) sel = (sel + (int)songs.size() - 1) % (int)songs.size();
        if (vk == KEY_DOWN && !songs.empty()) sel = (sel + 1) % (int)songs.size();
        if (vk == KEY_LEFT) settings.difficulty = clampi(settings.difficulty - 1, 0, 2);
        if (vk == KEY_RIGHT) settings.difficulty = clampi(settings.difficulty + 1, 0, 2);
        if (vk == KEY_ENTER || vk == KEY_SPACE) {
            if (!songs.empty()) start_song(sel);
        }
        if (vk == KEY_S) state = ST_SETTINGS;
        if (vk == KEY_H) state = ST_HELP;
        if (vk == KEY_Y) {
            url_text = plat::clipboard_text();
            url_status.clear();
            state = ST_URL;
        }
        if (vk == KEY_R) scan_songs();
        if (vk == KEY_ESC) quit = true;
    }
}

void Game::key_up(int vk) {
    int lane = lane_for_key(vk);
    if (lane >= 0) lane_held[lane] = false;
}

void Game::mouse_move(int x, int y) {
    mouseX = x;
    mouseY = y;
}

void Game::mouse_down(int x, int y) {
    mouseX = x;
    mouseY = y;
    if (state == ST_MENU) {
        for (int i = 0; i < song_rect_count; i++) {
            if (song_rects[i].contains(x, y)) {
                sel = i;
                return;
            }
        }
        for (int i = 0; i < 3; i++) {
            if (diff_rects[i].contains(x, y)) {
                settings.difficulty = i;
                return;
            }
        }
        if (btn_play.contains(x, y) && !songs.empty()) {
            start_song(sel);
            return;
        }
        if (btn_settings.contains(x, y)) {
            state = ST_SETTINGS;
            return;
        }
        if (btn_help.contains(x, y)) {
            state = ST_HELP;
            return;
        }
    } else if (state == ST_RESULTS) {
        if (result_rects[0].contains(x, y)) restart();
        else if (result_rects[1].contains(x, y)) state = ST_MENU;
    } else if (state == ST_SETTINGS) {
        for (int i = 0; i < settings_rect_count; i++) {
            if (!settings_rects[i].contains(x, y)) continue;
            settings_row = i;
            // right half increases, left half decreases
            int d = (x > settings_rects[i].x + settings_rects[i].w / 2) ? 1 : -1;
            if (i == 0) settings.offset_ms = clampf((float)(settings.offset_ms + d * 5.0), -300, 300);
            if (i == 1) settings.scroll_speed = clampf((float)(settings.scroll_speed + d * 0.05f), 0.5f, 2.5f);
            if (i == 2) settings.volume = clampi(settings.volume + d * 5, 0, 100);
            if (i == 3) settings.difficulty = clampi(settings.difficulty + d, 0, 2);
            if (i == 4) {
                settings.fullscreen = !settings.fullscreen;
                plat::toggle_fullscreen();
            }
            layout(nullptr);
            save_settings();
            return;
        }
    } else if (state == ST_HELP) {
        state = ST_MENU;
    } else if (state == ST_PAUSE) {
        if (y > H * 0.62f) {
            plat::audio_stop();
            state = ST_MENU;
        }
    }
}

// ---------------------------------------------------------------- scoring

void Game::hit_lane(int lane, double st) {
    if (state != ST_PLAY || !playing) return;
    NoteState* best = nullptr;
    double bestDt = 1e9;
    for (size_t i = 0; i < player_notes.size(); i++) {
        NoteState& n = player_notes[i];
        if (n.judge != 0 || n.lane != lane) continue;
        double dt = st - n.t;
        if (dt > 0.16) continue;
        if (dt < -0.16) break;
        if (fabs(dt) < fabs(bestDt)) {
            bestDt = dt;
            best = &n;
        }
    }
    if (!best) return;
    double ad = fabs(bestDt);
    int judge = ad <= 0.045 ? 1 : (ad <= 0.090 ? 2 : 3);
    best->judge = judge;
    lane_flash[lane] = 1.0f;
    float x = playerCx + (lane - 1.5f) * laneW;
    if (judge == 1) {
        score += 350;
        n_perfect++;
        combo++;
        health = std::min(100.f, health + 2.2f);
        add_popup("PERFECT", rgb(120, 255, 220));
        spawn_hit(lane, LANE_COL[lane], x, receptorY, true);
    } else if (judge == 2) {
        score += 200;
        n_good++;
        combo++;
        health = std::min(100.f, health + 1.0f);
        add_popup("GOOD", rgb(150, 220, 255));
        spawn_hit(lane, LANE_COL[lane], x, receptorY, false);
    } else {
        score += 100;
        n_bad++;
        combo = 0;
        health = std::max(0.f, health - 1.5f);
        add_popup("BAD", rgb(255, 190, 110));
        spawn_hit(lane, LANE_COL[lane], x, receptorY, false);
    }
    if (combo > max_combo) max_combo = combo;
}

void Game::spawn_hit(int lane, u32 col, float x, float y, bool strong) {
    int n = strong ? 14 : 8;
    for (int i = 0; i < n; i++) {
        Particle p;
        float ang = (float)((rand() % 360) * 3.14159265 / 180.0);
        float sp = (strong ? 200.f : 120.f) * (0.4f + (rand() % 100) / 100.0f);
        p.x = x + (float)(rand() % 40 - 20);
        p.y = y + (float)(rand() % 20 - 10);
        p.vx = cosf(ang) * sp;
        p.vy = sinf(ang) * sp - 60.0f;
        p.maxlife = p.life = strong ? 0.55f : 0.38f;
        p.size = strong ? 4.0f : 3.0f;
        p.col = col;
        parts.push_back(p);
    }
}

void Game::add_popup(const char* text, u32 col) {
    Popup p;
    p.text = text;
    p.x = W * 0.5f;
    p.y = H * 0.665f;
    p.maxlife = p.life = 0.55f;
    p.col = col;
    popups.push_back(p);
}

void Game::stop_video() {
    if (video_child) {
        vid::player_stop();
        plat::destroy_child(video_child);
        video_child = nullptr;
    }
    video_active = false;
    last_video_pos = 0;
}

void Game::start_youtube() {
    if (url_text.empty()) {
        url_status = "paste a YouTube link first (Ctrl+V in the menu)";
        return;
    }
    std::string detail;
    if (!vid::tools_present(detail)) {
        url_status = detail;
        return;
    }
    state = ST_LOADING;
    load_progress = 0.02f;
    load_msg = "contacting YouTube";
    if (yield_hook) yield_hook(*this);
    std::string cache = plat::save_dir() + "/videos";
    VideoJob j;
    bool ok = vid::fetch(url_text, cache, j, [this](const std::string& msg, float p) {
        load_msg = msg;
        load_progress = 0.02f + 0.60f * p;
        if (yield_hook) yield_hook(*this);
    });
    if (!ok) {
        url_status = j.err.empty() ? std::string("download failed") : j.err;
        state = ST_URL;
        return;
    }
    job = j;
    load_msg = "opening the audio track";
    load_progress = 0.68f;
    if (yield_hook) yield_hook(*this);
    std::string err;
    if (!plat::audio_open(job.wav, err)) {
        url_status = "could not read the downloaded audio: " + err;
        state = ST_URL;
        return;
    }
    const AudioData& ad = plat::audio_data();
    std::string apath = plat::save_dir() + "/charts/" + (job.id.empty() ? std::string("video") : job.id) + ".panalysis";
    plat::make_dir(plat::save_dir() + "/charts");
    Analysis a;
    if (!load_analysis(apath, a) || fabs(a.duration - ad.duration) > 1.0) {
        a = analyze_audio(ad.mono, ad.sr, [this](float p, const char* msg) {
            load_progress = 0.68f + 0.30f * p;
            if (msg) load_msg = msg;
            if (yield_hook) yield_hook(*this);
        });
        if (a.onsets.empty()) {
            url_status = "could not find beats in that video";
            state = ST_URL;
            return;
        }
        save_analysis(apath, a);
    }
    chart = build_chart(a, settings.difficulty);
    if (chart.player.size() < 8) {
        url_status = "that chart came out too sparse to play";
        state = ST_URL;
        return;
    }
    song_title = job.title;
    build_stage();
    video_active = true;
    int px, py, pw, ph;
    panel(px, py, pw, ph);
    video_child = plat::create_child(px, py, pw, ph);
    if (!video_child || !vid::player_start(video_child, job.mp4, settings.volume)) {
        std::string why = vid::player_last_error();
        plog("video failed: %s", why.c_str());
        stop_video();
        // still playable: the WAV is already open, so run it audio-only
        url_status = "video failed (" + why + "), playing the audio only";
        video_active = false;
        begin_play();
        return;
    }
    plog("video ok: %s", job.mp4.c_str());
    begin_play();
}

std::string Game::stats_line() const {
    int total = n_perfect + n_good + n_bad + n_miss;
    double acc = total ? (n_perfect * 1.0 + n_good * 0.75 + n_bad * 0.4) / total : 0.0;
    char buf[256];
    snprintf(buf, sizeof(buf), "state=%d score=%d acc=%.3f combo=%d maxcombo=%d p=%d g=%d b=%d m=%d health=%.1f notes=%zu",
             (int)state, (int)score, acc, combo, max_combo, n_perfect, n_good, n_bad, n_miss, health,
             player_notes.size());
    return std::string(buf);
}
