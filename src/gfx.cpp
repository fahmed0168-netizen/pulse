// gfx.cpp - software drawing
#include "gfx.h"
#include "font_data.h"
#include <cstdarg>

namespace gfx {

static inline void span(Frame& f, int y, int x, int w, u32 col) {
    if (y < 0 || y >= f.h) return;
    int cy0 = f.clip.y < 0 ? 0 : f.clip.y;
    int cy1 = f.clip.y + f.clip.h;
    if (cy1 > f.h) cy1 = f.h;
    if (y < cy0 || y >= cy1) return;
    int cx0 = f.clip.x < 0 ? 0 : f.clip.x;
    int cx1 = f.clip.x + f.clip.w;
    if (cx1 > f.w) cx1 = f.w;
    int x0 = x < cx0 ? cx0 : x;
    int x1 = x + w;
    if (x1 > cx1) x1 = cx1;
    if (x1 <= x0) return;
    u32* p = f.row(y) + x0;
    int n = x1 - x0;
    int a = ca(col);
    if (a >= 255) {
        for (int i = 0; i < n; i++) p[i] = col | 0xFF000000u;
        return;
    }
    if (a <= 0) return;
    int sr = cr(col), sg = cg(col), sb = cb(col);
    for (int i = 0; i < n; i++) {
        u32 d = p[i];
        int dr = cr(d), dg = cg(d), db = cb(d);
        int r = dr + ((sr - dr) * a >> 8);
        int g = dg + ((sg - dg) * a >> 8);
        int b = db + ((sb - db) * a >> 8);
        p[i] = 0xFF000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
    }
}

void blend_px(Frame& f, int x, int y, u32 col) {
    if (x < 0 || y < 0 || x >= f.w || y >= f.h) return;
    if (!f.clip.contains(x, y)) return;
    int a = ca(col);
    if (a <= 0) return;
    u32 d = f.row(y)[x];
    if (a >= 255) {
        f.row(y)[x] = col | 0xFF000000u;
        return;
    }
    int r = cr(d) + ((cr(col) - cr(d)) * a >> 8);
    int g = cg(d) + ((cg(col) - cg(d)) * a >> 8);
    int b = cb(d) + ((cb(col) - cb(d)) * a >> 8);
    f.row(y)[x] = 0xFF000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
}

void fill(Frame& f, u32 col) { rect(f, 0, 0, f.w, f.h, col); }

void rect(Frame& f, int x, int y, int w, int h, u32 col) {
    if (w <= 0 || h <= 0) return;
    int y0 = y, y1 = y + h;
    if (y0 < f.clip.y) y0 = f.clip.y;
    if (y1 > f.clip.y + f.clip.h) y1 = f.clip.y + f.clip.h;
    for (int yy = y0; yy < y1; yy++) span(f, yy, x, w, col);
}

void rect_alpha(Frame& f, int x, int y, int w, int h, int alpha) { rect(f, x, y, w, h, rgba(0, 0, 0, alpha)); }

void grad_v(Frame& f, int x, int y, int w, int h, u32 top, u32 bot) {
    if (h <= 0 || w <= 0) return;
    for (int i = 0; i < h; i++) {
        float t = h > 1 ? (float)i / (h - 1) : 0.f;
        span(f, y + i, x, w, mix(top, bot, t));
    }
}

void grad_h(Frame& f, int x, int y, int w, int h, u32 left, u32 right) {
    if (h <= 0 || w <= 0) return;
    for (int i = 0; i < w; i++) {
        float t = w > 1 ? (float)i / (w - 1) : 0.f;
        u32 c = mix(left, right, t);
        span(f, y, x + i, 1, c);
        for (int yy = 1; yy < h; yy++) span(f, y + yy, x + i, 1, c);
    }
}

void circle(Frame& f, float cx, float cy, float r, u32 col) {
    if (r <= 0) return;
    int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    for (int y = y0; y <= y1; y++) {
        float dy = y + 0.5f - cy;
        float d2 = r * r - dy * dy;
        if (d2 <= 0) continue;
        float dx = sqrtf(d2);
        int xa = (int)floorf(cx - dx), xb = (int)ceilf(cx + dx);
        span(f, y, xa, xb - xa, col);
    }
}

void ring(Frame& f, float cx, float cy, float r, float thick, u32 col) {
    float ri = r - thick;
    if (ri < 0) ri = 0;
    int y0 = (int)floorf(cy - r), y1 = (int)ceilf(cy + r);
    for (int y = y0; y <= y1; y++) {
        float dy = y + 0.5f - cy;
        float do2 = r * r - dy * dy;
        if (do2 <= 0) continue;
        float dxo = sqrtf(do2);
        float di2 = ri * ri - dy * dy;
        if (di2 <= 0) {
            span(f, y, (int)floorf(cx - dxo), (int)(2 * dxo), col);
        } else {
            float dxi = sqrtf(di2);
            span(f, y, (int)floorf(cx - dxo), (int)(dxo - dxi), col);
            span(f, y, (int)ceilf(cx + dxi), (int)(dxo - dxi), col);
        }
    }
}

void rect_round(Frame& f, int x, int y, int w, int h, int r, u32 col) {
    if (w <= 0 || h <= 0) return;
    if (r <= 0) {
        rect(f, x, y, w, h, col);
        return;
    }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int i = 0; i < h; i++) {
        int inset = 0;
        if (i < r) {
            float dy = r - i - 0.5f;
            inset = r - (int)sqrtf(r * r - dy * dy);
        } else if (i >= h - r) {
            float dy = i - (h - r) + 0.5f;
            inset = r - (int)sqrtf(r * r - dy * dy);
        }
        span(f, y + i, x + inset, w - 2 * inset, col);
    }
}

void rect_round_alpha(Frame& f, int x, int y, int w, int h, int r, int alpha) {
    rect_round(f, x, y, w, h, r, rgba(0, 0, 0, alpha));
}

void poly(Frame& f, const float* pts, int n, u32 col) {
    if (n < 3) return;
    float miny = pts[1], maxy = pts[1];
    for (int i = 1; i < n; i++) {
        float y = pts[i * 2 + 1];
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
    }
    int y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
    float xs[64];
    for (int y = y0; y <= y1; y++) {
        float sy = y + 0.5f;
        int cnt = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float ay = pts[i * 2 + 1], by = pts[j * 2 + 1];
            if ((ay <= sy && by > sy) || (by <= sy && ay > sy)) {
                float t = (sy - ay) / (by - ay);
                xs[cnt++] = pts[i * 2] + (pts[j * 2] - pts[i * 2]) * t;
                if (cnt >= 64) break;
            }
        }
        std::sort(xs, xs + cnt);
        for (int i = 0; i + 1 < cnt; i += 2) {
            int xa = (int)floorf(xs[i] + 0.5f), xb = (int)floorf(xs[i + 1] + 0.5f);
            span(f, y, xa, xb - xa, col);
        }
    }
}

void poly_alpha(Frame& f, const float* pts, int n, int alpha) { poly(f, pts, n, rgba(0, 0, 0, alpha)); }

void line(Frame& f, float x0, float y0, float x1, float y1, float thick, u32 col) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * thick * 0.5f, ny = dx / len * thick * 0.5f;
    float p[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    poly(f, p, 4, col);
}

static float glow_lut[129];
static bool glow_ready = false;

void glow(Frame& f, float cx, float cy, float radius, u32 col, float strength) {
    if (!glow_ready) {
        for (int i = 0; i <= 128; i++) {
            float t = i / 128.0f;
            float v = (1.0f - t);
            glow_lut[i] = v * v * v;
        }
        glow_ready = true;
    }
    if (radius <= 1) return;
    int a0 = (int)(strength * 255.0f);
    if (a0 > 255) a0 = 255;
    if (a0 <= 0) return;
    const int STEP = 2;  // draw in 2x2 blocks: four times cheaper, looks the same
    int y0 = (int)(cy - radius), y1 = (int)(cy + radius);
    int x0 = (int)(cx - radius), x1 = (int)(cx + radius);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > f.w) x1 = f.w;
    if (y1 > f.h) y1 = f.h;
    int cy0 = f.clip.y < 0 ? 0 : f.clip.y;
    int cy1 = std::min(f.h, f.clip.y + f.clip.h);
    int cx0 = f.clip.x < 0 ? 0 : f.clip.x;
    int cx1 = std::min(f.w, f.clip.x + f.clip.w);
    float inv = 1.0f / radius;
    for (int y = y0; y < y1; y += STEP) {
        if (y < cy0 || y >= cy1) continue;
        float dy = (y + 0.5f - cy) * inv;
        u32* row = f.row(y);
        u32* row2 = (y + 1 < f.h) ? f.row(y + 1) : nullptr;
        for (int x = x0; x < x1; x += STEP) {
            if (x < cx0 || x >= cx1) continue;
            float dx = (x + 0.5f - cx) * inv;
            float d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f) continue;
            int idx = (int)(sqrtf(d2) * 128.0f);
            int a = (int)(glow_lut[idx] * a0);
            if (a <= 0) continue;
            int w2 = (x + 1 < x1 && x + 1 < cx1) ? 2 : 1;
            int h2 = (row2 && y + 1 < cy1) ? 2 : 1;
            int sr = cr(col), sg = cg(col), sb = cb(col);
            for (int yy = 0; yy < h2; yy++) {
                u32* r2 = yy ? row2 : row;
                for (int xx = 0; xx < w2; xx++) {
                    u32 dpx = r2[x + xx];
                    int r = cr(dpx) + ((sr - cr(dpx)) * a >> 8);
                    int g = cg(dpx) + ((sg - cg(dpx)) * a >> 8);
                    int b = cb(dpx) + ((sb - cb(dpx)) * a >> 8);
                    r2[x + xx] = 0xFF000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
                }
            }
        }
    }
}

// ---------------------------------------------------------------- text

struct Atlas {
    const unsigned char* px;
    int w, h, ascent;
    const short (*meta)[6];
};

static Atlas pick_atlas(float size, float& scale) {
    if (size <= 26.0f) {
        scale = size / 18.0f;
        return Atlas{font18_px, font18_w, font18_h, font18_ascent, font18_meta};
    }
    scale = size / 44.0f;
    return Atlas{font44_px, font44_w, font44_h, font44_ascent, font44_meta};
}

static float glyph_adv(const Atlas& a, char c) {
    if (c < 32 || c > 126) c = '?';
    return a.meta[c - 32][4] / 16.0f;
}

float text_width(float size, const char* s) {
    float scale;
    Atlas a = pick_atlas(size, scale);
    float w = 0;
    for (const char* p = s; *p; p++) w += glyph_adv(a, *p) * scale;
    return w;
}

static void blit_glyph(Frame& f, const Atlas& a, int gi, float scale, int dx, int dy, u32 col) {
    const short* m = a.meta[gi];
    int mx = m[0], my = m[1], gw = m[2], gh = m[3];
    int dw = (int)(gw * scale + 0.5f), dh = (int)(gh * scale + 0.5f);
    if (dw <= 0 || dh <= 0) return;
    int alpha = ca(col);
    int sr = cr(col), sg = cg(col), sb = cb(col);
    bool one = (fabsf(scale - 1.0f) < 0.01f);
    for (int y = 0; y < dh; y++) {
        int fy = dy + y;
        if (fy < f.clip.y || fy >= f.clip.y + f.clip.h) continue;
        u32* row = f.row(fy);
        float sy = one ? (float)y : ((y + 0.5f) / scale - 0.5f);
        int iy = (int)floorf(sy);
        float fy2 = sy - iy;
        int iy2 = iy + 1;
        if (iy < 0) iy = 0;
        if (iy > gh - 1) iy = gh - 1;
        if (iy2 < 0) iy2 = 0;
        if (iy2 > gh - 1) iy2 = gh - 1;
        const unsigned char* r0 = a.px + (size_t)(my + iy) * a.w + mx;
        const unsigned char* r1 = a.px + (size_t)(my + iy2) * a.w + mx;
        for (int x = 0; x < dw; x++) {
            int fx = dx + x;
            if (fx < f.clip.x || fx >= f.clip.x + f.clip.w) continue;
            int av;
            if (one) {
                av = r0[x];
            } else {
                float sx = (x + 0.5f) / scale - 0.5f;
                int ix = (int)floorf(sx);
                float fx2 = sx - ix;
                int ix2 = ix + 1;
                if (ix < 0) ix = 0;
                if (ix > gw - 1) ix = gw - 1;
                if (ix2 < 0) ix2 = 0;
                if (ix2 > gw - 1) ix2 = gw - 1;
                float v = r0[ix] * (1 - fx2) * (1 - fy2) + r0[ix2] * fx2 * (1 - fy2) +
                          r1[ix] * (1 - fx2) * fy2 + r1[ix2] * fx2 * fy2;
                av = (int)v;
            }
            if (av == 0) continue;
            int aa = av * alpha / 255;
            if (aa == 0) continue;
            u32 d = row[fx];
            int r = cr(d) + ((sr - cr(d)) * aa >> 8);
            int g = cg(d) + ((sg - cg(d)) * aa >> 8);
            int b = cb(d) + ((sb - cb(d)) * aa >> 8);
            row[fx] = 0xFF000000u | ((u32)r << 16) | ((u32)g << 8) | (u32)b;
        }
    }
}

void text(Frame& f, int x, int baseline, float size, u32 col, int align, const char* s) {
    float scale;
    Atlas a = pick_atlas(size, scale);
    float w = text_width(size, s);
    float pen = (float)x;
    if (align == 1) pen -= w * 0.5f;
    else if (align == 2) pen -= w;
    for (const char* p = s; *p; p++) {
        char c = *p;
        if (c < 32 || c > 126) c = '?';
        const short* m = a.meta[c - 32];
        int dx = (int)(pen + 0.5f);
        int dy = (int)(baseline + m[5] * scale + 0.5f);
        blit_glyph(f, a, c - 32, scale, dx, dy, col);
        pen += glyph_adv(a, c) * scale;
    }
}

void text_out(Frame& f, int x, int baseline, float size, u32 col, u32 outline, float ow, int align,
              const char* s) {
    if (ow <= 0) {
        text(f, x, baseline, size, col, align, s);
        return;
    }
    static const float dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f},
                                     {0.7f, -0.7f}, {-0.7f, -0.7f}};
    for (int i = 0; i < 8; i++) {
        text(f, x + (int)(dirs[i][0] * ow + (dirs[i][0] > 0 ? 0.5f : -0.5f)),
             baseline + (int)(dirs[i][1] * ow + (dirs[i][1] > 0 ? 0.5f : -0.5f)), size, outline, align, s);
    }
    text(f, x, baseline, size, col, align, s);
}

void textf(Frame& f, int x, int baseline, float size, u32 col, int align, const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    text(f, x, baseline, size, col, align, buf);
}

// ---------------------------------------------------------------- arrow

void arrow(Frame& f, float cx, float cy, float half, int dir, u32 fill, u32 outline, float ow) {
    static const float base[7][2] = {{0.0f, -1.0f},  {0.95f, -0.12f}, {0.42f, -0.12f}, {0.42f, 0.92f},
                                     {-0.42f, 0.92f}, {-0.42f, -0.12f}, {-0.95f, -0.12f}};
    float ang = 0;
    switch (dir) {
        case 0: ang = -1.5707963f; break;  // left
        case 1: ang = 3.14159265f; break;  // down
        case 2: ang = 0.0f; break;         // up
        default: ang = 1.5707963f; break;  // right
    }
    float ca_ = cosf(ang), sa_ = sinf(ang);
    float p[14];
    for (int i = 0; i < 7; i++) {
        float bx = base[i][0], by = base[i][1];
        p[i * 2] = cx + (bx * ca_ - by * sa_) * half;
        p[i * 2 + 1] = cy + (bx * sa_ + by * ca_) * half;
    }
    if (ow > 0) {
        float po[14];
        float k = (half + ow) / half;
        for (int i = 0; i < 7; i++) {
            po[i * 2] = cx + (p[i * 2] - cx) * k;
            po[i * 2 + 1] = cy + (p[i * 2 + 1] - cy) * k;
        }
        poly(f, po, 7, outline);
    }
    poly(f, p, 7, fill);
}

}  // namespace gfx
