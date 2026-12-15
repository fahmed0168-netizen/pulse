// core.h - shared types for PULSE
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

typedef uint32_t u32;
typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t i16;
typedef int32_t i32;

// 0xAARRGGBB
static inline u32 rgb(int r, int g, int b) {
    return 0xFF000000u | ((u32)(r & 255) << 16) | ((u32)(g & 255) << 8) | (u32)(b & 255);
}
static inline u32 rgba(int r, int g, int b, int a) {
    return ((u32)(a & 255) << 24) | ((u32)(r & 255) << 16) | ((u32)(g & 255) << 8) | (u32)(b & 255);
}
static inline int cr(u32 c) { return (c >> 16) & 255; }
static inline int cg(u32 c) { return (c >> 8) & 255; }
static inline int cb(u32 c) { return c & 255; }
static inline int ca(u32 c) { return (c >> 24) & 255; }
static inline u32 with_alpha(u32 c, int a) { return (c & 0x00FFFFFFu) | ((u32)(a & 255) << 24); }
static inline u32 mix(u32 a, u32 b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    int r = (int)(cr(a) + (cr(b) - cr(a)) * t);
    int g = (int)(cg(a) + (cg(b) - cg(a)) * t);
    int bl = (int)(cb(a) + (cb(b) - cb(a)) * t);
    int al = (int)(ca(a) + (ca(b) - ca(a)) * t);
    return rgba(r, g, bl, al);
}
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    Rect() {}
    Rect(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct Frame {
    int w = 0, h = 0;
    std::vector<u32> px;
    Rect clip;  // active clip; full frame when w/h set
    void resize(int nw, int nh) {
        w = nw;
        h = nh;
        px.assign((size_t)w * h, 0);
        clip = Rect(0, 0, w, h);
    }
    u32* row(int y) { return px.data() + (size_t)y * w; }
    const u32* row(int y) const { return px.data() + (size_t)y * w; }
};

struct Rng {
    u32 s = 12345;
    void seed(u32 v) { s = v ? v : 1; }
    u32 next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * unit(); }
};
