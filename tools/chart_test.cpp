#include "../src/audio.h"
#include "../src/chart.h"
#include <ctime>
int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: chart_test file\n"); return 2; }
    AudioData ad; std::string err;
    if (!load_audio_file(argv[1], ad, err)) { printf("ERR %s\n", err.c_str()); return 1; }
    printf("decoded sr=%d ch=%d dur=%.2f samples=%zu\n", ad.sr, ad.ch, ad.duration, ad.mono.size());
    clock_t t0 = clock();
    Analysis a = analyze_audio(ad.mono, ad.sr, nullptr);
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("bpm=%.2f offset=%.4f onsets=%zu analyze=%.2fs\n", a.bpm, a.offset, a.onsets.size(), secs);
    double step = 60.0 / a.bpm, sub = step / 4;
    int on = 0; double devsum = 0;
    for (auto& o : a.onsets) { double q = (o.t - a.offset) / sub; double d = fabs(q - round(q)) * sub; devsum += d; if (d < 0.030) on++; }
    printf("on-grid %.0f%% meanDev=%.1fms\n", 100.0 * on / a.onsets.size(), 1000 * devsum / a.onsets.size());
    for (int d = 0; d < 3; d++) {
        Chart c = build_chart(a, d);
        printf("%-6s player=%zu opp=%zu lanes=%d,%d,%d,%d\n", difficulty_name(d), c.player.size(), c.opponent.size(),
               c.count(0), c.count(1), c.count(2), c.count(3));
    }
    Chart c = build_chart(a, 1);
    printf("first 24 notes (t, lane, strength):\n");
    for (size_t i = 0; i < c.player.size() && i < 24; i++) printf("  %.3f L%d %.2f\n", c.player[i].t, c.player[i].lane, c.player[i].strength);
    if (argc > 2) { save_analysis(argv[2], a); printf("saved %s\n", argv[2]); }
    return 0;
}
