// main.cpp - Windows entry point and frame loop
#include "game.h"
#include "platform.h"

#include <windows.h>

static Frame g_fb;

static void yield_hook(Game& g) {
    g.draw(g_fb);
    plat::present(g_fb);
    plat::pump();
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    if (!plat::init("PULSE  -  auto-charted rhythm game", 1280, 720)) {
        MessageBoxA(nullptr, "Could not create the game window.", "PULSE", MB_ICONERROR);
        return 1;
    }
    Game game;
    plat::attach_game(&game);
    int w = plat::client_width(), h = plat::client_height();
    g_fb.resize(w, h);
    game.init(w, h);
    game.yield_hook = yield_hook;

    double last = plat::now();
    while (!game.quit) {
        if (!plat::pump()) break;
        int cw = plat::client_width(), ch = plat::client_height();
        if (cw != g_fb.w || ch != g_fb.h) {
            if (cw > 0 && ch > 0) {
                g_fb.resize(cw, ch);
                game.resize(cw, ch);
            }
        }
        double t = plat::now();
        double dt = t - last;
        last = t;
        if (dt > 0.10) dt = 0.10;
        game.update(dt);
        game.draw(g_fb);
        plat::present(g_fb);
        double target = t + 1.0 / 60.0;
        while (plat::now() < target) plat::sleep_ms(1);
    }
    plat::audio_stop();
    plat::shutdown();
    return 0;
}
