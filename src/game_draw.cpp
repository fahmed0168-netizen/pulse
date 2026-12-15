// game_draw.cpp - stage, lanes, notes, receptors, HUD
#include "game.h"
#include "gfx.h"
#include "platform.h"

static const u32 LANE_COL[7] = {rgb(255, 255, 255), rgb(120, 210, 255), rgb(255, 120, 200), rgb(255, 210, 110),
                                rgb(150, 255, 160), rgb(190, 150, 255), rgb(255, 160, 120)};

int g_skip_mask = 0;  // debug: bitmask of draw sections to skip

void Game::build_stage() {
    bg.resize(W, H);
    Frame& f = bg;
    gfx::grad_v(f, 0, 0, W, H, rgb(22, 18, 40), rgb(6, 5, 14));
    // field backdrop
    float total = settings.lanes * laneW + (settings.lanes - 1) * laneGap;
    int fx = (int)(playerCx - total * 0.5f) - (int)(12 * scale);
    int fw = (int)total + (int)(24 * scale);
    gfx::rect(f, fx, 0, fw, H, rgba(8, 6, 18, 200));
    gfx::rect(f, fx, 0, 2, H, rgba(150, 140, 220, 40));
    gfx::rect(f, fx + fw - 2, 0, 2, H, rgba(150, 140, 220, 40));
    for (int i = 0; i <= settings.lanes; i++) {
        int x = (int)(fx + (12 * scale) + i * (laneW + laneGap)) - (i < settings.lanes ? 0 : (int)laneGap);
        gfx::rect(f, x, 0, 1, H, rgba(255, 255, 255, 16));
    }
    // judgement line
    gfx::rect(f, fx, (int)receptorY - 2, fw, 4, rgba(255, 255, 255, 60));
    gfx::glow(f, playerCx, receptorY, total * 0.62f, rgb(120, 90, 255), 0.14f);
    // centre panel frame (video sits here when a link is playing)
    int px, py, pw, ph;
    panel(px, py, pw, ph);
    gfx::rect_round(f, px - 4, py - 4, pw + 8, ph + 8, (int)(10 * scale), rgb(16, 12, 28));
    gfx::rect_round(f, px - 2, py - 2, pw + 4, ph + 4, (int)(9 * scale), rgba(150, 120, 255, 70));
    gfx::rect(f, px, py, pw, ph, rgb(10, 8, 20));
    // vignette
    for (int i = 0; i < 40; i++) {
        int a = (int)(90 * (1.0f - i / 40.0f));
        gfx::rect(f, 0, 0, W, 2, rgba(0, 0, 0, a));
        gfx::rect(f, 0, H - 2 - i, W, 2, rgba(0, 0, 0, a));
    }
}

void Game::draw_stage(Frame& fb) {
    if (bg.w != fb.w || bg.h != fb.h) build_stage();
    memcpy(fb.px.data(), bg.px.data(), (size_t)fb.w * fb.h * 4);
    fb.clip = Rect(0, 0, fb.w, fb.h);
    gfx::glow(fb, playerCx, receptorY, laneW * 2.2f, rgb(150, 120, 255), 0.06f + 0.10f * beat_pulse);
}

void Game::draw_center_panel(Frame& fb, double st) {
    int px, py, pw, ph;
    panel(px, py, pw, ph);
    float energy = beat_pulse * 0.6f;
    for (auto& o : chart.player) {
        double dt = st - o.t;
        if (dt > -0.05 && dt < 0.35) energy = std::max(energy, o.strength * (float)(1.0 - dt / 0.35));
    }
    float cx = px + pw * 0.5f;
    float cy = py + ph * 0.46f;
    float r = ph * 0.24f;
    gfx::circle(fb, cx, cy, r, rgb(16, 13, 28));
    gfx::ring(fb, cx, cy, r, 3.0f * scale, rgba(180, 160, 255, 90));
    float ang = (float)(anim_time * (1.2 + 0.5 * (chart.bpm / 120.0)));
    for (int i = 0; i < 3; i++) {
        float a2 = ang + i * 2.1f;
        gfx::line(fb, cx, cy, cx + cosf(a2) * r * 0.85f, cy + sinf(a2) * r * 0.85f, 2.0f * scale,
                  rgba(140, 120, 220, 70));
    }
    gfx::circle(fb, cx, cy, r * 0.22f, rgb(70, 50, 130));
    int bars = 18;
    float bw = (pw - 24 * scale) / bars;
    for (int i = 0; i < bars; i++) {
        float ph2 = (float)(anim_time * 3.0 + i * 0.7);
        float hgt = (0.18f + 0.62f * (0.5f + 0.5f * sinf(ph2)) * (0.35f + energy)) * ph * 0.24f;
        int bx = (int)(px + 12 * scale + i * bw);
        int by = (int)(py + ph - 12 * scale - hgt);
        u32 c = LANE_COL[i % 7];
        gfx::rect(fb, bx, by, (int)(bw * 0.62f), (int)hgt, rgba(cr(c), cg(c), cb(c), 150));
    }
    gfx::text(fb, px + pw / 2, py + (int)(26 * scale), 18 * scale, rgba(230, 225, 255, 170), 1, song_title.c_str());
}

void Game::draw_video_frame(Frame& fb) {
    int px, py, pw, ph;
    panel(px, py, pw, ph);
    gfx::rect(fb, px - 6, py - 6, pw + 12, 6, rgb(24, 18, 40));
    gfx::rect(fb, px - 6, py + ph, pw + 12, 6, rgb(24, 18, 40));
    gfx::rect(fb, px - 6, py - 6, 6, ph + 12, rgb(24, 18, 40));
    gfx::rect(fb, px + pw, py - 6, 6, ph + 12, rgb(24, 18, 40));
}

void Game::draw_lanes(Frame& fb) {
    for (int i = 0; i < settings.lanes; i++) {
        float x = lane_x(i);
        int x0 = (int)(x - laneW * 0.5f);
        float flash = lane_flash[i];
        if (flash > 0.01f) {
            u32 c = LANE_COL[i % 7];
            gfx::rect(fb, x0, 0, (int)laneW, H, rgba(cr(c), cg(c), cb(c), (int)(26 * flash)));
        }
        if (lane_held[i]) gfx::rect(fb, x0, 0, (int)laneW, H, rgba(255, 255, 255, 12));
    }
}

void Game::draw_notes(Frame& fb) {
    float half = laneW * 0.40f;
    for (size_t i = 0; i < player_notes.size(); i++) {
        NoteState& n = player_notes[i];
        double dt = n.t - song_time;
        if (dt < -0.5 && !n.is_hold()) continue;
        if (dt > 2.2) break;
        float x = lane_x(n.lane);
        float y = settings.downscroll ? receptorY - (float)dt * pps : receptorY + (float)dt * pps;
        u32 c = LANE_COL[n.lane % 7];
        if (n.is_hold()) {
            double dte = n.end - song_time;
            float ye = settings.downscroll ? receptorY - (float)dte * pps : receptorY + (float)dte * pps;
            float top = std::min(y, ye), bot = std::max(y, ye);
            if (n.judge == 0 || n.holding) {
                gfx::rect_round(fb, (int)(x - half * 0.55f), (int)top, (int)(half * 1.1f), (int)(bot - top),
                                (int)(half * 0.3f), rgba(cr(c), cg(c), cb(c), 120));
                gfx::rect_round(fb, (int)(x - half * 0.22f), (int)top, (int)(half * 0.44f), (int)(bot - top),
                                (int)(half * 0.2f), rgba(255, 255, 255, 70));
            }
        }
        if (n.judge != 0) continue;
        gfx::arrow(fb, x, y, half, n.lane == 0 ? 0 : (n.lane == 1 ? 1 : (n.lane == settings.lanes - 1 ? 3 : 2)), c,
                   rgb(8, 5, 14), 3.0f * scale);
    }
}

void Game::draw_receptors(Frame& fb) {
    float half = laneW * 0.44f;
    for (int i = 0; i < settings.lanes; i++) {
        float x = lane_x(i);
        float flash = lane_flash[i];
        u32 c = LANE_COL[i % 7];
        if (flash > 0.02f) gfx::glow(fb, x, receptorY, half * 2.2f, c, 0.35f * flash);
        u32 fill = flash > 0.05f ? mix(c, rgb(255, 255, 255), 0.6f * flash)
                                 : (lane_held[i] ? mix(c, rgb(255, 255, 255), 0.3f) : rgba(cr(c) / 2, cg(c) / 2, cb(c) / 2, 220));
        gfx::arrow(fb, x, receptorY, half, i == 0 ? 0 : (i == 1 ? 1 : (i == settings.lanes - 1 ? 3 : 2)), fill,
                   rgb(8, 5, 14), 3.5f * scale);
        char k[8];
        snprintf(k, sizeof(k), "%c", settings.key[i] >= 0x41 && settings.key[i] <= 0x5A ? (char)settings.key[i] : ' ');
        gfx::text(fb, (int)x, (int)(receptorY + (settings.downscroll ? 30 : -30) * scale), 18 * scale,
                  rgba(190, 185, 230, 170), 1, k);
    }
}

void Game::draw_hud(Frame& fb) {
    double dur = chart.duration > 0.1 ? chart.duration : 1.0;
    float prog = (float)clampf((float)(song_time / dur), 0.f, 1.f);
    gfx::rect(fb, 0, 0, W, 3, rgba(255, 255, 255, 22));
    gfx::rect(fb, 0, 0, (int)(W * prog), 3, rgb(180, 140, 255));

    gfx::text_out(fb, (int)(16 * scale), (int)(34 * scale), 18 * scale, rgb(225, 220, 255), rgb(0, 0, 0), 2, 0,
                  song_title.c_str());
    char buf[128];
    snprintf(buf, sizeof(buf), "%s   %.0f BPM   %dK", difficulty_name(chart.difficulty), chart.bpm, settings.lanes);
    gfx::text(fb, (int)(16 * scale), (int)(58 * scale), 18 * scale, rgba(170, 160, 220, 220), 0, buf);

    double judged = n300 + n100 + n50 + n_miss2;
    double got = n300 * 1.0 + n100 * (100.0 / 300.0) + n50 * (50.0 / 300.0);
    double acc = judged > 0 ? got / judged : 1.0;

    int rx = W - (int)(30 * scale);
    snprintf(buf, sizeof(buf), "%d", (int)score);
    gfx::text_out(fb, rx, (int)(H * 0.56f), 30 * scale, rgb(255, 255, 255), rgb(0, 0, 0), 2, 2, buf);
    snprintf(buf, sizeof(buf), "%.2f%%", acc * 100.0);
    gfx::text(fb, rx, (int)(H * 0.60f), 18 * scale, rgba(190, 185, 230, 220), 2, buf);
    snprintf(buf, sizeof(buf), "%dx", combo);
    gfx::text_out(fb, rx, (int)(H * 0.69f), 34 * scale, rgb(255, 250, 210), rgb(0, 0, 0), 2, 2, buf);
    snprintf(buf, sizeof(buf), "%d / %d / %d / %d", n300, n100, n50, n_miss2);
    gfx::text(fb, rx, (int)(H * 0.74f), 18 * scale, rgba(190, 185, 230, 200), 2, buf);

    // hit error bar: where recent hits landed, plus the running average
    int bw = (int)(W * 0.30f), bx = (W - bw) / 2;
    int by = (int)(settings.downscroll ? H * 0.925f : H * 0.075f);
    int bh = (int)(10 * scale);
    gfx::rect_round(fb, bx, by, bw, bh, (int)(5 * scale), rgba(255, 255, 255, 26));
    gfx::rect(fb, bx + bw / 2, by - (int)(4 * scale), 2, bh + (int)(8 * scale), rgba(255, 255, 255, 140));
    float span = 140.0f;  // +-140 ms across the bar
    for (size_t i = 0; i < hit_errors.size(); i++) {
        float e = clampf(hit_errors[i], -span, span);
        int x = bx + (int)((e + span) / (2 * span) * bw);
        int a = (int)(60 + 195 * (float)i / hit_errors.size());
        gfx::rect(fb, x, by, 2, bh, rgba(150, 230, 255, a));
    }
    if (err_count > 0) {
        float avg = (float)(err_sum / err_count);
        int x = bx + (int)((clampf(avg, -span, span) + span) / (2 * span) * bw);
        gfx::rect(fb, x - 1, by - (int)(3 * scale), 4, bh + (int)(6 * scale), rgb(255, 220, 120));
    }
    snprintf(buf, sizeof(buf), "%+.0f ms", err_count ? err_sum / err_count : 0.0);
    gfx::text(fb, bx + bw + (int)(10 * scale), by + (int)(9 * scale), 18 * scale, rgba(200, 195, 235, 200), 0, buf);

    int hw = (int)(W * 0.22f), hx = (W - hw) / 2, hy = (int)(settings.downscroll ? H - 26 * scale : 26 * scale);
    gfx::rect_round(fb, hx, hy, hw, (int)(10 * scale), (int)(5 * scale), rgba(0, 0, 0, 140));
    u32 hp = health > 60 ? rgb(90, 230, 120) : (health > 30 ? rgb(240, 200, 80) : rgb(240, 80, 80));
    int fw2 = (int)(hw * (health / 100.0f));
    if (fw2 > 0) gfx::rect_round(fb, hx, hy, fw2, (int)(10 * scale), (int)(5 * scale), hp);

    for (auto& p : popups) {
        float t = 1.0f - p.life / p.maxlife;
        int a = (int)(255 * clampf(1.0f - t * t, 0.f, 1.f));
        p.x = W * 0.5f;
        gfx::text_out(fb, (int)p.x, (int)p.y, (24 + 8 * (1 - t)) * scale, with_alpha(p.col, a), rgba(0, 0, 0, a), 2, 1,
                      p.text.c_str());
    }
    for (auto& p : parts) {
        int a = (int)(255 * clampf(p.life / p.maxlife, 0.f, 1.f));
        gfx::rect(fb, (int)p.x, (int)p.y, (int)(p.size * scale), (int)(p.size * scale), with_alpha(p.col, a));
    }
}

void Game::draw(Frame& fb) {
    switch (state) {
        case ST_MENU: draw_menu(fb); break;
        case ST_LOADING: draw_loading(fb); break;
        case ST_SETTINGS: draw_settings(fb); break;
        case ST_HELP: draw_help(fb); break;
        case ST_URL: draw_url(fb); break;
        case ST_RESULTS: draw_results(fb); break;
        case ST_PAUSE:
            draw_stage(fb);
            if (video_active) draw_video_frame(fb);
            draw_lanes(fb);
            draw_notes(fb);
            draw_receptors(fb);
            draw_hud(fb);
            draw_pause(fb);
            break;
        case ST_PLAY:
        default:
            draw_stage(fb);
            if (video_active) draw_video_frame(fb);
            else if (!(g_skip_mask & 1)) draw_center_panel(fb, song_time);
            draw_lanes(fb);
            if (!(g_skip_mask & 2)) draw_notes(fb);
            if (!(g_skip_mask & 4)) draw_receptors(fb);
            if (!(g_skip_mask & 8)) draw_hud(fb);
            break;
    }
}
