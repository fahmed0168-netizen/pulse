// game_ui.cpp - menu, loading, pause, results, settings, help
#include "game.h"
#include "gfx.h"
#include "platform.h"
#include "video.h"

static u32 dim(u32 c, float t) { return mix(c, rgb(10, 8, 18), t); }

void Game::draw_menu(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(30, 16, 58), rgb(7, 5, 18));
    gfx::glow(fb, W * 0.22f, H * 0.30f, H * 0.75f, rgb(110, 60, 240), 0.20f);
    gfx::glow(fb, W * 0.82f, H * 0.62f, H * 0.60f, rgb(0, 160, 255), 0.14f);

    // title
    float titleSize = 64 * scale;
    gfx::text_out(fb, (int)(60 * scale), (int)(96 * scale), titleSize, rgb(255, 255, 255), rgb(80, 30, 160), 4, 0,
                  "PULSE");
    gfx::text(fb, (int)(62 * scale), (int)(126 * scale), 18 * scale, rgba(190, 180, 235, 230), 0,
              "auto-charted rhythm game   -   press ENTER on a song");

    // song list
    int listX = (int)(60 * scale);
    int listY = (int)(160 * scale);
    int listW = (int)(W * 0.40f);
    int rowH = (int)(52 * scale);
    song_rect_count = 0;
    gfx::rect_round(fb, listX - 10, listY - 12, listW + 20, (int)(H * 0.62f), (int)(14 * scale), rgba(255, 255, 255, 14));
    if (songs.empty()) {
        gfx::text(fb, listX, listY + (int)(30 * scale), 18 * scale, rgb(255, 210, 120), 0, "No songs yet.");
        gfx::text(fb, listX, listY + (int)(58 * scale), 18 * scale, rgba(200, 195, 230, 220), 0,
                  "Drop .mp3 or .wav files into the songs folder");
        gfx::text(fb, listX, listY + (int)(82 * scale), 18 * scale, rgba(200, 195, 230, 220), 0,
                  "next to PULSE.exe, then press R to rescan.");
        gfx::text(fb, listX, listY + (int)(118 * scale), 18 * scale, rgba(170, 165, 210, 200), 0,
                  "songs folder:");
        gfx::text(fb, listX, listY + (int)(140 * scale), 18 * scale, rgba(170, 165, 210, 200), 0,
                  (base_dir + "/songs").c_str());
    } else {
        for (int i = 0; i < (int)songs.size() && i < 32; i++) {
            int y = listY + i * rowH;
            Rect r(listX - 6, y - (int)(26 * scale), listW + 12, rowH - (int)(6 * scale));
            song_rects[i] = r;
            song_rect_count++;
            bool hot = (i == sel);
            if (hot) {
                gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(10 * scale), rgba(140, 100, 255, 70));
                gfx::rect(fb, r.x, r.y, 3, r.h, rgb(180, 150, 255));
            } else if (r.contains(mouseX, mouseY)) {
                gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(10 * scale), rgba(255, 255, 255, 12));
            }
            gfx::text(fb, listX + (int)(12 * scale), y, 18 * scale, hot ? rgb(255, 255, 255) : rgba(220, 215, 245, 220),
                      0, songs[i].name.c_str());
            char buf[64];
            if (songs[i].bpm > 0) snprintf(buf, sizeof(buf), "%.0f BPM", songs[i].bpm);
            else snprintf(buf, sizeof(buf), "%s", "not analysed");
            gfx::text(fb, listX + listW - (int)(10 * scale), y, 18 * scale, rgba(170, 165, 210, 190), 2, buf);
        }
    }

    // right panel: selected song + difficulty
    int px = (int)(W * 0.53f);
    int py = (int)(160 * scale);
    int pw = (int)(W * 0.40f);
    gfx::rect_round(fb, px, py - 12, pw, (int)(H * 0.50f), (int)(16 * scale), rgba(255, 255, 255, 14));
    if (!songs.empty()) {
        gfx::text_out(fb, px + (int)(22 * scale), py + (int)(36 * scale), 30 * scale, rgb(255, 255, 255),
                      rgb(40, 20, 70), 3, 0, songs[sel].name.c_str());
        char buf[128];
        if (songs[sel].bpm > 0) snprintf(buf, sizeof(buf), "%.1f BPM", songs[sel].bpm);
        else snprintf(buf, sizeof(buf), "will be analysed on first play");
        gfx::text(fb, px + (int)(22 * scale), py + (int)(64 * scale), 18 * scale, rgba(180, 175, 220, 220), 0, buf);
    }
    gfx::text(fb, px + (int)(22 * scale), py + (int)(110 * scale), 18 * scale, rgba(200, 195, 235, 220), 0,
              "DIFFICULTY  (left / right)");
    int bw = (int)(pw * 0.28f);
    for (int i = 0; i < 3; i++) {
        int bx = px + (int)(22 * scale) + i * (bw + (int)(8 * scale));
        Rect r(bx, py + (int)(122 * scale), bw, (int)(40 * scale));
        diff_rects[i] = r;
        bool on = settings.difficulty == i;
        gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(10 * scale),
                        on ? rgba(150, 110, 255, 200) : rgba(255, 255, 255, 22));
        gfx::text(fb, r.x + r.w / 2, r.y + (int)(27 * scale), 18 * scale,
                  on ? rgb(255, 255, 255) : rgba(210, 205, 240, 200), 1, difficulty_name(i));
    }
    btn_play = Rect(px + (int)(22 * scale), py + (int)(186 * scale), pw - (int)(44 * scale), (int)(54 * scale));
    gfx::rect_round(fb, btn_play.x, btn_play.y, btn_play.w, btn_play.h, (int)(12 * scale),
                    songs.empty() ? rgba(120, 120, 140, 60) : rgb(150, 110, 255));
    gfx::text(fb, btn_play.x + btn_play.w / 2, btn_play.y + (int)(36 * scale), 24 * scale, rgb(255, 255, 255), 1,
              "PLAY   (ENTER)");

    int hw2 = (pw - (int)(54 * scale)) / 2;
    btn_settings = Rect(px + (int)(22 * scale), py + (int)(254 * scale), hw2, (int)(42 * scale));
    btn_help = Rect(btn_settings.x + hw2 + (int)(10 * scale), btn_settings.y, hw2, (int)(42 * scale));
    for (int i = 0; i < 2; i++) {
        Rect r = i == 0 ? btn_settings : btn_help;
        bool hov = r.contains(mouseX, mouseY);
        gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(10 * scale), hov ? rgba(255, 255, 255, 40) : rgba(255, 255, 255, 20));
        gfx::text(fb, r.x + r.w / 2, r.y + (int)(28 * scale), 18 * scale, rgba(235, 230, 255, 230), 1,
                  i == 0 ? "SETTINGS (S)" : "HOW IT WORKS (H)");
    }
    gfx::text(fb, px + (int)(22 * scale), py + (int)(330 * scale), 18 * scale, rgba(170, 165, 210, 200), 0,
              "offset and scroll speed live in SETTINGS");

    // footer hints
    gfx::text(fb, (int)(60 * scale), (int)(H - 26 * scale), 18 * scale, rgba(150, 145, 190, 200), 0,
              "arrows / D F J K hit   -   Y YouTube link   -   ESC quit   -   R rescan songs   -   mouse works too");
    if (!status_msg.empty() && plat::now() < status_until) {
        gfx::text(fb, W / 2, (int)(H - 58 * scale), 18 * scale, rgb(255, 200, 120), 1, status_msg.c_str());
    }
}

void Game::draw_url(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(26, 15, 50), rgb(6, 5, 16));
    gfx::glow(fb, W * 0.5f, H * 0.30f, H * 0.6f, rgb(200, 40, 60), 0.14f);
    gfx::text_out(fb, (int)(60 * scale), (int)(90 * scale), 44 * scale, rgb(255, 255, 255), rgb(60, 20, 30), 3, 0,
                  "YOUTUBE");
    int x = (int)(60 * scale);
    int y = (int)(180 * scale);
    gfx::text(fb, x, y, 18 * scale, rgba(210, 205, 245, 230), 0,
              "1. Copy a YouTube link (any video with music in it).");
    gfx::text(fb, x, y + (int)(28 * scale), 18 * scale, rgba(210, 205, 245, 230), 0,
              "2. Press V here, or Y in the menu, to paste it.");
    gfx::text(fb, x, y + (int)(56 * scale), 18 * scale, rgba(210, 205, 245, 230), 0,
              "3. ENTER downloads it, reads the audio, charts it and plays it with the video.");
    int bx = x, by = y + (int)(90 * scale), bw = (int)(W * 0.72f);
    gfx::rect_round(fb, bx - 10, by - (int)(30 * scale), bw + 20, (int)(62 * scale), (int)(10 * scale),
                    rgba(255, 255, 255, 18));
    if (url_text.empty())
        gfx::text(fb, bx, by, 18 * scale, rgba(160, 155, 200, 220), 0, "(clipboard is empty - copy a link first)");
    else
        gfx::text(fb, bx, by, 18 * scale, rgb(255, 255, 255), 0, url_text.c_str());
    if (!url_status.empty())
        gfx::text(fb, x, by + (int)(60 * scale), 18 * scale, rgb(255, 190, 120), 0, url_status.c_str());
    gfx::text(fb, x, (int)(H * 0.62f), 18 * scale, rgba(180, 175, 220, 220), 0,
              "Needs yt-dlp.exe and mpv.exe next to PULSE.exe (or in a bin folder).");
    gfx::text(fb, x, (int)(H * 0.66f), 18 * scale, rgba(180, 175, 220, 220), 0,
              "Downloads are cached, so the same link plays instantly next time.");
    gfx::text(fb, x, (int)(H - 40 * scale), 18 * scale, rgba(160, 155, 200, 200), 0,
              "ENTER  download and play     V  paste     ESC  back");
}

void Game::draw_loading(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(24, 14, 48), rgb(6, 5, 16));
    gfx::glow(fb, W * 0.5f, H * 0.45f, H * 0.6f, rgb(120, 80, 255), 0.18f);
    gfx::text_out(fb, W / 2, (int)(H * 0.42f), 44 * scale, rgb(255, 255, 255), rgb(60, 30, 120), 3, 1, "PULSE");
    gfx::text(fb, W / 2, (int)(H * 0.50f), 18 * scale, rgba(210, 205, 245, 230), 1, load_msg.c_str());
    int bw = (int)(W * 0.36f);
    int bx = (W - bw) / 2, by = (int)(H * 0.56f);
    gfx::rect_round(fb, bx, by, bw, (int)(12 * scale), (int)(6 * scale), rgba(255, 255, 255, 26));
    int fillw = (int)(bw * clampf(load_progress, 0.f, 1.f));
    if (fillw > 4) gfx::rect_round(fb, bx, by, fillw, (int)(12 * scale), (int)(6 * scale), rgb(160, 120, 255));
    gfx::text(fb, W / 2, (int)(H * 0.66f), 18 * scale, rgba(160, 155, 200, 200), 1,
              "first play of a song analyses it - later plays use the saved chart");
}

void Game::draw_pause(Frame& fb) {
    gfx::rect(fb, 0, 0, W, H, rgba(4, 3, 10, 190));
    gfx::text_out(fb, W / 2, (int)(H * 0.40f), 44 * scale, rgb(255, 255, 255), rgb(50, 25, 100), 3, 1, "PAUSED");
    gfx::text(fb, W / 2, (int)(H * 0.48f), 18 * scale, rgba(220, 215, 250, 230), 1, "ESC / ENTER  resume");
    gfx::text(fb, W / 2, (int)(H * 0.52f), 18 * scale, rgba(220, 215, 250, 230), 1, "R  restart      Q  quit to menu");
    gfx::text(fb, W / 2, (int)(H * 0.62f), 18 * scale, rgba(160, 155, 200, 200), 1, "(click here to quit)");
}

void Game::draw_results(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(26, 15, 50), rgb(6, 5, 16));
    gfx::glow(fb, W * 0.5f, H * 0.35f, H * 0.7f, failed ? rgb(200, 60, 60) : rgb(120, 90, 255), 0.20f);
    int total = n_perfect + n_good + n_bad + n_miss;
    double acc = total ? (n_perfect * 1.0 + n_good * 0.75 + n_bad * 0.4) / total : 0.0;
    const char* rank = acc >= 0.96 ? "S" : acc >= 0.90 ? "A" : acc >= 0.80 ? "B" : acc >= 0.70 ? "C" : acc >= 0.60 ? "D" : "F";
    if (failed) rank = "F";

    gfx::text_out(fb, W / 2, (int)(H * 0.20f), 44 * scale, rgb(255, 255, 255), rgb(50, 25, 100), 3, 1,
                  failed ? "FAILED" : "CLEARED");
    gfx::text(fb, W / 2, (int)(H * 0.25f), 18 * scale, rgba(200, 195, 240, 220), 1, song_title.c_str());
    gfx::text_out(fb, W / 2, (int)(H * 0.44f), 90 * scale, failed ? rgb(255, 90, 90) : rgb(255, 230, 130),
                  rgb(30, 15, 60), 4, 1, rank);

    int lx = (int)(W * 0.30f);
    int rx = (int)(W * 0.70f);
    int y = (int)(H * 0.52f);
    char buf[128];
    snprintf(buf, sizeof(buf), "%d", (int)score);
    gfx::text(fb, lx, y, 18 * scale, rgba(180, 175, 220, 220), 2, "SCORE");
    gfx::text(fb, lx, y + (int)(30 * scale), 30 * scale, rgb(255, 255, 255), 2, buf);
    snprintf(buf, sizeof(buf), "%.2f%%", acc * 100.0);
    gfx::text(fb, rx, y, 18 * scale, rgba(180, 175, 220, 220), 0, "ACCURACY");
    gfx::text(fb, rx, y + (int)(30 * scale), 30 * scale, rgb(255, 255, 255), 0, buf);
    snprintf(buf, sizeof(buf), "%d", max_combo);
    gfx::text(fb, lx, y + (int)(72 * scale), 18 * scale, rgba(180, 175, 220, 220), 2, "BEST COMBO");
    gfx::text(fb, lx, y + (int)(102 * scale), 30 * scale, rgb(255, 255, 255), 2, buf);
    snprintf(buf, sizeof(buf), "%d / %d / %d / %d", n_perfect, n_good, n_bad, n_miss);
    gfx::text(fb, rx, y + (int)(72 * scale), 18 * scale, rgba(180, 175, 220, 220), 0, "PERFECT / GOOD / BAD / MISS");
    gfx::text(fb, rx, y + (int)(102 * scale), 24 * scale, rgb(255, 255, 255), 0, buf);

    result_rects[0] = Rect((int)(W * 0.28f), (int)(H * 0.80f), (int)(W * 0.20f), (int)(48 * scale));
    result_rects[1] = Rect((int)(W * 0.52f), (int)(H * 0.80f), (int)(W * 0.20f), (int)(48 * scale));
    const char* labels[2] = {"RETRY  (R)", "MENU  (ENTER)"};
    for (int i = 0; i < 2; i++) {
        Rect r = result_rects[i];
        bool hov = r.contains(mouseX, mouseY);
        gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(12 * scale), hov ? rgba(255, 255, 255, 45) : rgba(255, 255, 255, 20));
        gfx::text(fb, r.x + r.w / 2, r.y + (int)(31 * scale), 18 * scale, rgb(240, 238, 255), 1, labels[i]);
    }
}

void Game::draw_settings(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(26, 15, 50), rgb(6, 5, 16));
    gfx::text_out(fb, (int)(60 * scale), (int)(80 * scale), 44 * scale, rgb(255, 255, 255), rgb(50, 25, 100), 3, 0,
                  "SETTINGS");
    int x = (int)(W * 0.18f);
    int y0 = (int)(H * 0.26f);
    int rowH = (int)(62 * scale);
    int w = (int)(W * 0.64f);
    settings_rect_count = 5;
    char val[6][64];
    snprintf(val[0], sizeof(val[0]), "%+.0f ms", settings.offset_ms);
    snprintf(val[1], sizeof(val[1]), "%.2fx", settings.scroll_speed);
    snprintf(val[2], sizeof(val[2]), "%d%%", settings.volume);
    snprintf(val[3], sizeof(val[3]), "%s", difficulty_name(settings.difficulty));
    snprintf(val[4], sizeof(val[4]), "%s", settings.fullscreen ? "ON" : "OFF");
    const char* names[5] = {"Audio offset", "Scroll speed", "Volume", "Default difficulty", "Fullscreen"};
    for (int i = 0; i < 5; i++) {
        Rect r(x, y0 + i * rowH - (int)(26 * scale), w, (int)(48 * scale));
        settings_rects[i] = r;
        bool on = settings_row == i;
        gfx::rect_round(fb, r.x, r.y, r.w, r.h, (int)(10 * scale),
                        on ? rgba(150, 110, 255, 80) : rgba(255, 255, 255, 16));
        gfx::text(fb, x + (int)(16 * scale), y0 + i * rowH, 18 * scale, rgb(235, 232, 255), 0, names[i]);
        gfx::text(fb, x + w - (int)(16 * scale), y0 + i * rowH, 18 * scale, rgb(255, 235, 170), 2, val[i]);
    }
    gfx::text(fb, x, (int)(H * 0.70f), 18 * scale, rgba(190, 185, 230, 220), 0,
              "Audio offset: raise it if your hits read late, lower it if they read early.");
    gfx::text(fb, x, (int)(H * 0.74f), 18 * scale, rgba(190, 185, 230, 220), 0,
              "Aim for notes to land on the beat you hear. 5 ms steps, +/-300 ms.");
    gfx::text(fb, x, (int)(H * 0.82f), 18 * scale, rgba(160, 155, 200, 200), 0, "ESC / S  back to menu");
}

void Game::draw_help(Frame& fb) {
    gfx::grad_v(fb, 0, 0, W, H, rgb(26, 15, 50), rgb(6, 5, 16));
    gfx::text_out(fb, (int)(60 * scale), (int)(80 * scale), 44 * scale, rgb(255, 255, 255), rgb(50, 25, 100), 3, 0,
                  "HOW IT WORKS");
    int x = (int)(60 * scale);
    int y = (int)(150 * scale);
    int lh = (int)(30 * scale);
    const char* lines[] = {
        "1. Put .mp3 or .wav files in the songs folder next to PULSE.exe.",
        "2. Pick a song and press ENTER. The first play analyses the audio:",
        "   it finds every hit, works out the tempo and lays the notes on the beat grid.",
        "3. The chart is saved next to your settings, so later plays start instantly.",
        "",
        "HIT THE ARROWS as they reach the receptors at the top.",
        "   lanes:  D F J K      or      LEFT DOWN UP RIGHT",
        "   PERFECT within 45 ms, GOOD within 90 ms, BAD within 150 ms.",
        "   Missing notes drains the health bar on the bottom; run it dry and the song fails.",
        "",
        "ESC pauses, R restarts, ENTER confirms. The mouse works in the menus.",
        "",
        "Everything you hear is synthesised or your own file. No internet needed.",
    };
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
        gfx::text(fb, x, y + i * lh, 18 * scale, i == 0 ? rgb(255, 240, 180) : rgba(225, 220, 250, 225), 0, lines[i]);
    }
    gfx::text(fb, x, (int)(H - 40 * scale), 18 * scale, rgba(160, 155, 200, 200), 0, "ESC / ENTER  back");
}
