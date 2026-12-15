// main_host.cpp - headless test driver: renders frames to PPM and simulates input
#include "game.h"
#include "keys.h"
#include "platform.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace plat {
void host_advance(double dt);
void host_set_save_dir(const std::string& s);
}  // namespace plat

static void write_ppm(const Frame& f, const std::string& path) {
    FILE* fp = fopen(path.c_str(), "wb");
    if (!fp) return;
    fprintf(fp, "P6\n%d %d\n255\n", f.w, f.h);
    std::vector<unsigned char> row((size_t)f.w * 3);
    for (int y = 0; y < f.h; y++) {
        const u32* src = f.row(y);
        for (int x = 0; x < f.w; x++) {
            row[x * 3 + 0] = (unsigned char)cr(src[x]);
            row[x * 3 + 1] = (unsigned char)cg(src[x]);
            row[x * 3 + 2] = (unsigned char)cb(src[x]);
        }
        fwrite(row.data(), 1, row.size(), fp);
    }
    fclose(fp);
}

int main(int argc, char** argv) {
    int frames = 600, diff = 1, w = 1280, h = 720;
    bool autoplay = false, menu_only = false;
    std::string outdir = "/tmp/shots";
    std::vector<int> shots;
    std::vector<std::pair<int, int>> script;  // frame, key
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() { return std::string(argv[++i]); };
        if (a == "--frames") frames = atoi(next().c_str());
        else if (a == "--difficulty") diff = atoi(next().c_str());
        else if (a == "--out") outdir = next();
        else if (a == "--shots") {
            std::string s = next();
            size_t p = 0;
            while (p < s.size()) {
                size_t c = s.find(',', p);
                if (c == std::string::npos) c = s.size();
                shots.push_back(atoi(s.substr(p, c - p).c_str()));
                p = c + 1;
            }
        } else if (a == "--autoplay") autoplay = true;
        else if (a == "--menu-only") menu_only = true;
        else if (a == "--w") w = atoi(next().c_str());
        else if (a == "--h") h = atoi(next().c_str());
        else if (a == "--press") {
            std::string s = next();
            size_t c = s.find(':');
            script.push_back({atoi(s.substr(0, c).c_str()), atoi(s.substr(c + 1).c_str())});
        }
    }
    plat::host_set_save_dir("/tmp/pulse-test");
    Game g;
    g.init(w, h);
    g.set_difficulty(diff);
    g.set_autoplay(autoplay);
    Frame fb;
    fb.resize(w, h);

    if (!menu_only) {
        g.key_down(KEY_ENTER);  // start the first song
        g.key_up(KEY_ENTER);
    }
    size_t shot_i = 0;
    for (int f = 0; f < frames; f++) {
        for (auto& s : script)
            if (s.first == f) g.key_down(s.second);
        plat::host_advance(1.0 / 60.0);
        g.update(1.0 / 60.0);
        g.draw(fb);
        while (shot_i < shots.size() && shots[shot_i] == f) {
            char name[512];
            snprintf(name, sizeof(name), "%s/frame_%04d.ppm", outdir.c_str(), f);
            write_ppm(fb, name);
            printf("wrote %s\n", name);
            shot_i++;
        }
        if (g.quit) break;
    }
    printf("%s\n", g.stats_line().c_str());
    return 0;
}
