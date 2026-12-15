// game_draw.cpp - stage, lanes, notes, receptors, HUD
#include "game.h"
#include "gfx.h"
#include "platform.h"

static const u32 LANE_COL[4] = {rgb(255, 62, 148), rgb(58, 196, 255), rgb(140, 240, 92), rgb(255, 172, 56)};
static const u32 LANE_DARK[4] = {rgb(96, 18, 54), rgb(14, 66, 92), rgb(44, 86, 24), rgb(96, 60, 14)};

void Game::build_stage() {
    bg.resize(W, H);
    Frame& f = bg;
    gfx::grad_v(f, 0, 0, W, H, rgb(30, 16, 58), rgb(7, 5, 18));
    // floor
    int floorY = (int)(H * 0.70f);
    gfx::grad_v(f, 0, floorY, W, H - floorY, rgb(24, 14, 44), rgb(9, 6, 20));
    for (int i = 0; i < 7; i++) {
        float t = i / 6.0f;
        int y = floorY + (int)((H - floorY) * t * t);
        gfx::rect(f, 0, y, W, 1, rgba(120, 90, 200, 26));
    }
    // spotlights from the top corners
    float beam[8] = {0, 0, (float)W * 0.30f, (float)floorY, (float)W * 0.16f, (float)floorY, 0, 0};
    gfx::poly_alpha(f, beam, 4, 16);
    float beam2[8] = {(float)W, 0, (float)W * 0.70f, (float)floorY, (float)W * 0.84f, (float)floorY, (float)W, 0};
    gfx::poly_alpha(f, beam2, 4, 16);

    // speaker stacks at the outer edges
    for (int side = 0; side < 2; side++) {
        int w = (int)(laneW * 0.62f);
        int x = side == 0 ? (int)(W * 0.018f) : (int)(W * 0.982f - w);
        int y = (int)(H * 0.30f);
        int h = (int)(H * 0.52f);
        gfx::rect_round(f, x, y, w, h, (int)(6 * scale), rgb(22, 18, 34));
        gfx::rect_round(f, x, y, w, h, (int)(6 * scale), rgba(120, 110, 170, 30));
        for (int k = 0; k < 2; k++) {
            float cx = x + w * 0.5f;
            float cy = y + h * (0.30f + 0.42f * k);
            float r = w * (0.30f - 0.06f * k);
            gfx::circle(f, cx, cy, r, rgb(12, 10, 20));
            gfx::ring(f, cx, cy, r, 2.0f * scale, rgba(150, 140, 200, 60));
            gfx::circle(f, cx, cy, r * 0.35f, rgb(26, 22, 40));
        }
    }

    // lane backdrops
    for (int side = 0; side < 2; side++) {
        float cx = side == 0 ? oppCx : playerCx;
        float left = cx - (laneW * 2.0f + laneGap * 1.5f) - laneW * 0.35f;
        float width = (laneW + laneGap) * 4.0f + laneW * 0.6f;
        int x = (int)left, y = (int)(receptorY - H * 0.09f);
        int h = (int)(H - y);
        gfx::rect(f, x, y, (int)width, h, rgba(8, 6, 16, 120));
        gfx::rect(f, x, y, (int)width, 2, rgba(160, 140, 230, 40));
        gfx::rect(f, x, y, 2, h, rgba(160, 140, 230, 22));
        gfx::rect(f, x + (int)width - 2, y, 2, h, rgba(160, 140, 230, 22));
    }

    // centre screen frame
    int px = (int)(W * 0.5f - W * 0.095f);
    int pw = (int)(W * 0.19f);
    int py = (int)(H * 0.16f);
    int ph = (int)(H * 0.44f);
    gfx::rect_round(f, px - 4, py - 4, pw + 8, ph + 8, (int)(10 * scale), rgb(16, 12, 28));
    gfx::rect_round(f, px - 2, py - 2, pw + 4, ph + 4, (int)(9 * scale), rgba(150, 120, 255, 70));
    gfx::rect(f, px, py, pw, ph, rgb(10, 8, 20));

    // lane strips are static; only the flash overlay is redrawn each frame
    for (int side = 0; side < 2; side++) {
        float gcx = side == 0 ? oppCx : playerCx;
        for (int i = 0; i < 4; i++) {
            float x = gcx + (i - 1.5f) * (laneW + laneGap);
            int x0 = (int)(x - laneW * 0.5f);
            int y0 = (int)(receptorY - H * 0.06f);
            int hh = (int)(H - y0);
            gfx::grad_v(f, x0, y0, (int)laneW, hh, rgba(0, 0, 0, 70), rgba(0, 0, 0, 12));
            gfx::rect(f, x0, y0, 1, hh, rgba(255, 255, 255, 14));
            gfx::rect(f, x0 + (int)laneW - 1, y0, 1, hh, rgba(255, 255, 255, 14));
        }
    }

    // baked lane glow (the pulsing part is drawn per frame, small and cheap)
    gfx::glow(f, playerCx, receptorY + H * 0.16f, laneW * 3.4f, rgb(120, 90, 255), 0.16f);
    gfx::glow(f, oppCx, receptorY + H * 0.16f, laneW * 3.0f, rgb(70, 120, 255), 0.10f);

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
    // beat pulse glow, small radius so it stays cheap
    float pulse = beat_pulse;
    gfx::glow(fb, playerCx, receptorY, laneW * 1.7f, rgb(150, 120, 255), 0.10f + 0.22f * pulse);
    gfx::glow(fb, oppCx, receptorY, laneW * 1.5f, rgb(90, 140, 255), 0.06f + 0.14f * pulse);
}

void Game::draw_center_panel(Frame& fb, double st) {
    int px = (int)(W * 0.5f - W * 0.095f);
    int pw = (int)(W * 0.19f);
    int py = (int)(H * 0.16f);
    int ph = (int)(H * 0.44f);
    // energy from the onsets near the play head
    float energy = 0;
    for (auto& o : chart.player) {
        double dt = st - o.t;
        if (dt > -0.05 && dt < 0.35) energy = std::max(energy, o.strength * (float)(1.0 - dt / 0.35));
    }
    for (auto& o : chart.opponent) {
        double dt = st - o.t;
        if (dt > -0.05 && dt < 0.35) energy = std::max(energy, o.strength * (float)(1.0 - dt / 0.35));
    }
    energy = std::max(energy, beat_pulse * 0.6f);
    // spinning record
    float cx = px + pw * 0.5f;
    float cy = py + ph * 0.46f;
    float r = ph * 0.26f;
    gfx::circle(fb, cx, cy, r, rgb(16, 13, 28));
    gfx::ring(fb, cx, cy, r, 3.0f * scale, rgba(180, 160, 255, 90));
    float ang = (float)(anim_time * (1.2 + 0.5 * (chart.bpm / 120.0)));
    for (int i = 0; i < 3; i++) {
        float a2 = ang + i * 2.1f;
        gfx::line(fb, cx, cy, cx + cosf(a2) * r * 0.85f, cy + sinf(a2) * r * 0.85f, 2.0f * scale,
                  rgba(140, 120, 220, 70));
    }
    gfx::circle(fb, cx, cy, r * 0.22f, rgb(70, 50, 130));
    gfx::circle(fb, cx, cy, r * 0.09f, rgb(200, 180, 255));
    // equaliser bars
    int bars = 18;
    float bw = (pw - 24 * scale) / bars;
    for (int i = 0; i < bars; i++) {
        float ph2 = (float)(anim_time * 3.0 + i * 0.7);
        float hgt = (0.18f + 0.62f * (0.5f + 0.5f * sinf(ph2)) * (0.35f + energy)) * ph * 0.28f;
        int bx = (int)(px + 12 * scale + i * bw);
        int by = (int)(py + ph - 12 * scale - hgt);
        gfx::rect(fb, bx, by, (int)(bw * 0.62f), (int)hgt,
                  rgba(cr(LANE_COL[i % 4]), cg(LANE_COL[i % 4]), cb(LANE_COL[i % 4]), 150));
    }
    gfx::text(fb, px + pw / 2, py + (int)(26 * scale), 18 * scale, rgba(230, 225, 255, 170), 1, song_title.c_str());
}

void Game::draw_lanes(Frame& fb, bool player) {
    float cx = player ? playerCx : oppCx;
    for (int i = 0; i < 4; i++) {
        float x = cx + (i - 1.5f) * (laneW + laneGap);
        int x0 = (int)(x - laneW * 0.5f);
        int y0 = (int)(receptorY - H * 0.06f);
        int hh = (int)(H - y0);
        float flash = player ? lane_flash[i] : opp_flash[i];
        if (flash > 0.01f) {
            gfx::grad_v(fb, x0, y0, (int)laneW, hh,
                        rgba(cr(LANE_COL[i]), cg(LANE_COL[i]), cb(LANE_COL[i]), (int)(26 * flash)),
                        rgba(cr(LANE_COL[i]), cg(LANE_COL[i]), cb(LANE_COL[i]), (int)(8 * flash)));
        }
        if (player && lane_held[i]) {
            gfx::grad_v(fb, x0, y0, (int)laneW, hh, rgba(255, 255, 255, 16), rgba(255, 255, 255, 4));
        }
    }
}

void Game::draw_notes(Frame& fb) {
    Rect saved = fb.clip;
    fb.clip = Rect(0, (int)(receptorY - H * 0.055f), W, H);
    float half = laneW * 0.40f;
    for (int side = 0; side < 2; side++) {
        float cx = side == 0 ? oppCx : playerCx;
        std::vector<NoteState>& notes = side == 0 ? opp_notes : player_notes;
        for (size_t i = 0; i < notes.size(); i++) {
            NoteState& n = notes[i];
            double dt = n.t - song_time;
            if (dt < -0.35) continue;
            if (dt > 2.6) break;
            float y = receptorY + (float)dt * pps;
            if (y < receptorY - H * 0.06f) continue;
            float x = cx + (n.lane - 1.5f) * (laneW + laneGap);
            if (side == 1 && n.judge != 0) continue;
            u32 col = LANE_COL[n.lane];
            int alpha = side == 0 ? 190 : 255;
            if (side == 1) {
                // fade in at the bottom edge so notes do not pop
                float edge = (H - y) / (H * 0.12f);
                if (edge < 1.0f) alpha = (int)(255 * clampf(edge, 0.f, 1.f));
            }
            gfx::arrow(fb, x, y, half, n.lane, rgba(cr(col), cg(col), cb(col), alpha), rgba(6, 4, 12, alpha),
                       3.0f * scale);
            gfx::arrow(fb, x, y - half * 0.06f, half * 0.62f, n.lane,
                       rgba(std::min(255, cr(col) + 90), std::min(255, cg(col) + 90), std::min(255, cb(col) + 90),
                            alpha / 2),
                       rgba(0, 0, 0, 0), 0);
        }
    }
    fb.clip = saved;
}

void Game::draw_receptors(Frame& fb) {
    float half = laneW * 0.42f;
    for (int side = 0; side < 2; side++) {
        float cx = side == 0 ? oppCx : playerCx;
        for (int i = 0; i < 4; i++) {
            float x = cx + (i - 1.5f) * (laneW + laneGap);
            float flash = side == 0 ? opp_flash[i] : lane_flash[i];
            bool held = side == 1 && lane_held[i];
            float sc = 1.0f + 0.12f * flash;
            u32 col = LANE_COL[i];
            if (side == 0) {
                gfx::arrow(fb, x, receptorY, half * sc, i, rgba(cr(col) * 45 / 100, cg(col) * 45 / 100, cb(col) * 45 / 100, 210),
                           rgba(6, 4, 12, 200), 3.0f * scale);
            } else {
                if (flash > 0.02f) gfx::glow(fb, x, receptorY, half * 2.2f, col, 0.35f * flash);
                u32 fill = flash > 0.05f ? mix(col, rgb(255, 255, 255), 0.55f * flash)
                                         : (held ? mix(col, rgb(255, 255, 255), 0.25f) : rgba(cr(col) / 2, cg(col) / 2, cb(col) / 2, 230));
                gfx::arrow(fb, x, receptorY, half * sc, i, fill, rgb(8, 5, 14), 3.5f * scale);
                gfx::arrow(fb, x, receptorY, half * sc * 0.60f, i, rgba(255, 255, 255, 40), rgba(0, 0, 0, 0), 0);
            }
        }
    }
}

void Game::draw_hud(Frame& fb) {
    // progress line
    double dur = chart.duration > 0.1 ? chart.duration : 1.0;
    float prog = (float)clampf((float)(song_time / dur), 0.f, 1.f);
    gfx::rect(fb, 0, 0, W, 3, rgba(255, 255, 255, 22));
    gfx::rect(fb, 0, 0, (int)(W * prog), 3, rgb(180, 140, 255));

    gfx::text_out(fb, (int)(16 * scale), (int)(34 * scale), 18 * scale, rgb(225, 220, 255), rgb(0, 0, 0), 2,
                  0, song_title.c_str());
    char buf[128];
    snprintf(buf, sizeof(buf), "%s   %.0f BPM", difficulty_name(chart.difficulty), chart.bpm);
    gfx::text(fb, (int)(16 * scale), (int)(58 * scale), 18 * scale, rgba(170, 160, 220, 220), 0, buf);

    // score, accuracy and combo in the right column
    int rx = W - (int)(30 * scale);
    snprintf(buf, sizeof(buf), "%d", (int)score);
    gfx::text_out(fb, rx, (int)(H * 0.58f), 30 * scale, rgb(255, 255, 255), rgb(0, 0, 0), 2, 2, buf);
    int total = n_perfect + n_good + n_bad + n_miss;
    double acc = total ? (n_perfect * 1.0 + n_good * 0.75 + n_bad * 0.4) / total : 1.0;
    snprintf(buf, sizeof(buf), "%.2f%%", acc * 100.0);
    gfx::text(fb, rx, (int)(H * 0.625f), 18 * scale, rgba(190, 185, 230, 220), 2, buf);
    if (combo > 1) {
        snprintf(buf, sizeof(buf), "%d", combo);
        gfx::text_out(fb, rx, (int)(H * 0.72f), 44 * scale, rgb(255, 250, 210), rgb(0, 0, 0), 3, 2, buf);
        gfx::text(fb, rx, (int)(H * 0.75f), 18 * scale, rgba(255, 240, 190, 200), 2, "COMBO");
    }

    // health bar
    int hw = (int)(W * 0.40f);
    int hx = (W - hw) / 2;
    int hy = (int)(H - 34 * scale);
    int hh = (int)(16 * scale);
    gfx::rect_round(fb, hx - 3, hy - 3, hw + 6, hh + 6, (int)(10 * scale), rgba(0, 0, 0, 140));
    gfx::rect_round(fb, hx, hy, hw, hh, (int)(8 * scale), rgb(30, 22, 40));
    int fillw = (int)(hw * (health / 100.0f));
    u32 hp = health > 60 ? rgb(90, 230, 120) : (health > 30 ? rgb(240, 200, 80) : rgb(240, 80, 80));
    if (fillw > 0) gfx::rect_round(fb, hx, hy, fillw, hh, (int)(8 * scale), hp);
    gfx::text(fb, hx - (int)(14 * scale), hy + (int)(13 * scale), 18 * scale, rgb(255, 255, 255), 2, "YOU");
    gfx::text(fb, hx + hw + (int)(14 * scale), hy + (int)(13 * scale), 18 * scale, rgba(180, 170, 220, 220), 0, "OPP");

    // judgement popups
    for (auto& p : popups) {
        float t = 1.0f - p.life / p.maxlife;
        p.x = W * 0.5f;
        int a = (int)(255 * clampf(1.0f - t * t, 0.f, 1.f));
        gfx::text_out(fb, (int)p.x, (int)p.y, (24 + 8 * (1 - t)) * scale, with_alpha(p.col, a), rgba(0, 0, 0, a), 2, 1,
                      p.text.c_str());
    }
    // particles
    for (auto& p : parts) {
        int a = (int)(255 * clampf(p.life / p.maxlife, 0.f, 1.f));
        gfx::rect(fb, (int)p.x, (int)p.y, (int)(p.size * scale), (int)(p.size * scale), with_alpha(p.col, a));
    }
}

int g_skip_mask = 0;  // debug: bitmask of draw sections to skip

void Game::draw_video_frame(Frame& fb) {
    int px, py, pw, ph;
    panel(px, py, pw, ph);
    gfx::rect(fb, px - 6, py - 6, pw + 12, 6, rgb(24, 18, 40));
    gfx::rect(fb, px - 6, py + ph, pw + 12, 6, rgb(24, 18, 40));
    gfx::rect(fb, px - 6, py - 6, 6, ph + 12, rgb(24, 18, 40));
    gfx::rect(fb, px + pw, py - 6, 6, ph + 12, rgb(24, 18, 40));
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
            draw_lanes(fb, false);
            draw_lanes(fb, true);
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
            draw_lanes(fb, false);
            draw_lanes(fb, true);
            if (!(g_skip_mask & 2)) draw_notes(fb);
            if (!(g_skip_mask & 4)) draw_receptors(fb);
            if (!(g_skip_mask & 8)) draw_hud(fb);
            break;
    }
}
