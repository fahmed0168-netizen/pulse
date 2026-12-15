// gfx.h - software drawing on a 32-bit framebuffer
#pragma once
#include "core.h"

namespace gfx {

void fill(Frame& f, u32 col);
void rect(Frame& f, int x, int y, int w, int h, u32 col);
void rect_alpha(Frame& f, int x, int y, int w, int h, int alpha);  // alpha over existing
void grad_v(Frame& f, int x, int y, int w, int h, u32 top, u32 bot);
void grad_h(Frame& f, int x, int y, int w, int h, u32 left, u32 right);
void rect_round(Frame& f, int x, int y, int w, int h, int r, u32 col);
void rect_round_alpha(Frame& f, int x, int y, int w, int h, int r, int alpha);
void line(Frame& f, float x0, float y0, float x1, float y1, float thick, u32 col);
void poly(Frame& f, const float* pts, int n, u32 col);
void poly_alpha(Frame& f, const float* pts, int n, int alpha);
void circle(Frame& f, float cx, float cy, float r, u32 col);
void ring(Frame& f, float cx, float cy, float r, float thick, u32 col);
void glow(Frame& f, float cx, float cy, float radius, u32 col, float strength);
void blend_px(Frame& f, int x, int y, u32 col);

// text
float text_width(float size, const char* s);
void text(Frame& f, int x, int baseline, float size, u32 col, int align, const char* s);
void text_out(Frame& f, int x, int baseline, float size, u32 col, u32 outline, float ow, int align,
              const char* s);
void textf(Frame& f, int x, int baseline, float size, u32 col, int align, const char* fmt, ...);

// chunky FNF-style arrow. dir: 0 left, 1 down, 2 up, 3 right
void arrow(Frame& f, float cx, float cy, float half, int dir, u32 fill, u32 outline, float outline_w);

}  // namespace gfx
