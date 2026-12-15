// chart.cpp - spectral-flux onset detection, tempo/phase estimation, chart building
#include "chart.h"
#include "audio.h"

static const int ASR = 22050;
static const int NWIN = 1024;
static const int HOP = 256;
static const int NBIN = NWIN / 2;

static void fft_radix2(float* re, float* im, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        double ang = -2.0 * 3.14159265358979323846 / len;
        float wr = (float)cos(ang), wi = (float)sin(ang);
        for (int i = 0; i < n; i += len) {
            float crr = 1, cii = 0;
            for (int k = 0; k < len / 2; k++) {
                float ur = re[i + k], ui = im[i + k];
                float vr = re[i + k + len / 2] * crr - im[i + k + len / 2] * cii;
                float vi = re[i + k + len / 2] * cii + im[i + k + len / 2] * crr;
                re[i + k] = ur + vr;
                im[i + k] = ui + vi;
                re[i + k + len / 2] = ur - vr;
                im[i + k + len / 2] = ui - vi;
                float ncr = crr * wr - cii * wi;
                cii = crr * wi + cii * wr;
                crr = ncr;
            }
        }
    }
}

const char* difficulty_name(int d) {
    switch (d) {
        case 0: return "EASY";
        case 2: return "HARD";
        default: return "NORMAL";
    }
}

static double median_of(std::vector<double> v) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// Score how well onsets sit on a 1/16 grid for a given tempo and phase.
static double phase_score(const std::vector<Onset>& on, double step, double off, double tol) {
    double sub = step / 4.0;
    double s = 0;
    for (auto& o : on) {
        double q = (o.t - off) / sub;
        double dev = fabs(q - round(q)) * sub;
        s += o.strength * exp(-(dev * dev) / (2 * tol * tol));
    }
    return s;
}

static double best_phase(const std::vector<Onset>& on, double step) {
    double best = 0, bestScore = -1;
    for (int k = 0; k < 64; k++) {
        double off = k * step / 64.0;
        double s = phase_score(on, step, off, 0.030);
        if (s > bestScore) {
            bestScore = s;
            best = off;
        }
    }
    // local refine
    double fine = best, fs = bestScore;
    for (int k = -8; k <= 8; k++) {
        double off = best + k * step / 512.0;
        double s = phase_score(on, step, off, 0.020);
        if (s > fs) {
            fs = s;
            fine = off;
        }
    }
    if (fine < 0) fine += step;
    return fine;
}

static double grid_deviation(const std::vector<Onset>& on, double step, double off) {
    double sub = step / 4.0;
    std::vector<double> devs;
    devs.reserve(on.size());
    for (auto& o : on) {
        double q = (o.t - off) / sub;
        devs.push_back(fabs(q - round(q)) * sub);
    }
    return median_of(devs);
}

Analysis analyze_audio(const std::vector<float>& mono, int sr, ProgressFn progress) {
    Analysis a;
    a.sr = ASR;
    a.duration = sr > 0 ? (double)mono.size() / sr : 0;
    if (progress) progress(0.02f, "resampling");
    std::vector<float> x = resample_linear(mono, sr, ASR);
    if (x.size() < (size_t)NWIN * 4) return a;

    // remove DC
    double mean = 0;
    for (float v : x) mean += v;
    mean /= (double)x.size();
    for (float& v : x) v = (float)(v - mean);

    int nframes = (int)((x.size() - NWIN) / HOP + 1);
    std::vector<float> win(NWIN);
    for (int i = 0; i < NWIN; i++) win[i] = (float)(0.5 - 0.5 * cos(2.0 * 3.14159265358979323846 * i / (NWIN - 1)));

    std::vector<float> re(NWIN), im(NWIN), prev(NBIN, 0.f), mag(NBIN);
    std::vector<float> flux(nframes, 0.f), lowflux(nframes, 0.f), cent(nframes, 0.f);
    std::vector<float> rms(nframes, 0.f);
    int lowBinLimit = (int)(200.0 * NWIN / ASR);  // ~9 bins

    for (int f = 0; f < nframes; f++) {
        const float* src = x.data() + (size_t)f * HOP;
        float e = 0;
        for (int i = 0; i < NWIN; i++) {
            float s = src[i] * win[i];
            re[i] = s;
            im[i] = 0;
            e += s * s;
        }
        rms[f] = sqrtf(e / NWIN);
        fft_radix2(re.data(), im.data(), NWIN);
        float fl = 0, low = 0, num = 0, den = 0;
        for (int k = 1; k < NBIN; k++) {
            float m = sqrtf(re[k] * re[k] + im[k] * im[k]);
            mag[k] = m;
            float lm = logf(1.0f + 40.0f * m);
            float d = lm - prev[k];
            if (d > 0) {
                fl += d;
                if (k < lowBinLimit) low += d;
            }
            prev[k] = lm;
            float freq = (float)k * ASR / NWIN;
            num += freq * m;
            den += m;
        }
        flux[f] = fl / (NBIN - 1);
        lowflux[f] = low / lowBinLimit;
        cent[f] = den > 1e-6f ? (num / den) / (ASR * 0.5f) : 0.f;
        if (progress && (f & 63) == 0) {
            char msg[64];
            snprintf(msg, sizeof(msg), "analysing %.0f%%", 100.0 * f / nframes * 0.7);
            progress((float)(0.05 + 0.70 * f / nframes), msg);
        }
    }

    // combine broadband and low-band flux, then smooth
    float maxF = 1e-6f;
    for (int f = 0; f < nframes; f++) {
        flux[f] = flux[f] + 0.6f * lowflux[f];
        if (flux[f] > maxF) maxF = flux[f];
    }
    for (int f = 0; f < nframes; f++) flux[f] /= maxF;
    std::vector<float> nov(nframes, 0.f);
    for (int f = 0; f < nframes; f++) {
        float a0 = flux[std::max(0, f - 1)], b0 = flux[f], c0 = flux[std::min(nframes - 1, f + 1)];
        nov[f] = 0.25f * a0 + 0.5f * b0 + 0.25f * c0;
    }

    if (progress) progress(0.80f, "finding beats");

    // adaptive peak picking
    const int W = 24;  // ~0.28 s
    double fps = (double)ASR / HOP;
    std::vector<std::pair<double, float>> peaks;  // time, strength
    double lastT = -1;
    for (int f = 2; f < nframes - 2; f++) {
        if (nov[f] < 0.02f) continue;
        if (nov[f] < nov[f - 1] || nov[f] < nov[f + 1]) continue;
        if (nov[f] < nov[f - 2] || nov[f] < nov[f + 2]) continue;
        int lo = std::max(0, f - W), hi = std::min(nframes - 1, f + W);
        double sum = 0, sum2 = 0;
        int cnt = 0;
        for (int i = lo; i <= hi; i++) {
            sum += nov[i];
            sum2 += (double)nov[i] * nov[i];
            cnt++;
        }
        double m = sum / cnt;
        double sd = sqrt(std::max(0.0, sum2 / cnt - m * m));
        if (nov[f] < m + 0.75 * sd) continue;
        // parabolic refine
        float y0 = nov[f - 1], y1 = nov[f], y2 = nov[f + 1];
        float denom = (y0 - 2 * y1 + y2);
        float off = 0;
        if (fabsf(denom) > 1e-9f) off = 0.5f * (y0 - y2) / denom;
        off = clampf(off, -0.5f, 0.5f);
        // A Hann-windowed spectral-flux peak lands about three quarters of a
        // window before the transient it belongs to; measured at 33.5 ms with
        // NWIN=1024 at 22.05 kHz. Compensate so note times sit on the beat the
        // player hears.
        double t = (f + off) / fps + 0.0335;
        if (t < 0.05) continue;
        if (lastT >= 0 && t - lastT < 0.055) {
            if (!peaks.empty() && nov[f] > peaks.back().second) {
                peaks.back() = {t, nov[f]};
                lastT = t;
            }
            continue;
        }
        peaks.push_back({t, nov[f]});
        lastT = t;
    }
    if (peaks.size() < 8) {
        a.onsets.clear();
        return a;
    }

    // strengths relative to the loudest onset
    float peakMax = 1e-6f;
    for (auto& p : peaks) peakMax = std::max(peakMax, p.second);
    a.onsets.reserve(peaks.size());
    for (auto& p : peaks) {
        Onset o;
        o.t = p.first;
        o.strength = clampf(p.second / peakMax, 0.f, 1.f);
        int fr = clampi((int)(p.first * fps), 0, nframes - 1);
        // average brightness around the onset
        float c = 0;
        int n = 0;
        for (int i = std::max(0, fr - 2); i <= std::min(nframes - 1, fr + 2); i++) {
            c += cent[i];
            n++;
        }
        o.centroid = n ? c / n : 0.f;
        a.onsets.push_back(o);
    }

    // how long the energy stays up after each hit -> hold notes later
    {
        std::vector<float> smooth(nframes, 0.f);
        for (int f = 0; f < nframes; f++) {
            float a = rms[std::max(0, f - 1)], b = rms[f], c = rms[std::min(nframes - 1, f + 1)];
            smooth[f] = (a + b + c) / 3.0f;
        }
        for (auto& o : a.onsets) {
            int f0 = clampi((int)(o.t * fps), 0, nframes - 1);
            float ref = 0;
            for (int i = f0; i < std::min(nframes, f0 + 6); i++) ref = std::max(ref, smooth[i]);
            if (ref <= 1e-4f) continue;
            float floorv = ref * 0.45f;
            int f1 = f0 + 4;
            int limit = std::min(nframes, f0 + (int)(2.0 * fps));
            while (f1 < limit && smooth[f1] > floorv) f1++;
            o.sustain = (float)((f1 - f0) / fps);
        }
    }

    if (progress) progress(0.88f, "estimating tempo");

    // tempo from autocorrelation of the onset envelope, with a 120 BPM prior
    std::vector<double> env(nframes);
    double envMean = 0;
    for (int f = 0; f < nframes; f++) {
        env[f] = nov[f];
        envMean += env[f];
    }
    envMean /= nframes;
    for (int f = 0; f < nframes; f++) env[f] -= envMean;

    int lagMin = (int)floor(fps * 60.0 / 210.0);
    int lagMax = (int)ceil(fps * 60.0 / 55.0);
    lagMin = std::max(4, lagMin);
    lagMax = std::min(nframes / 2, lagMax);
    double bestLag = 0, bestR = -1e30;
    std::vector<double> r(lagMax + 2, 0.0);
    for (int lag = lagMin; lag <= lagMax; lag++) {
        double s = 0;
        int cnt = 0;
        for (int f = 0; f + lag < nframes; f++) {
            s += env[f] * env[f + lag];
            cnt++;
        }
        if (cnt < 8) continue;
        s /= cnt;
        r[lag] = s;
        double bpm = 60.0 * fps / lag;
        double w = exp(-0.5 * pow(log(bpm / 120.0) / log(2.0) / 0.85, 2.0));
        double score = s * w;
        if (score > bestR) {
            bestR = score;
            bestLag = lag;
        }
    }
    if (bestLag < 1) {
        a.bpm = 120;
    } else {
        // parabolic refine on the autocorrelation peak
        int L = (int)bestLag;
        double frac = 0;
        if (L > lagMin && L < lagMax) {
            double y0 = r[L - 1], y1 = r[L], y2 = r[L + 1];
            double d = y0 - 2 * y1 + y2;
            if (fabs(d) > 1e-12) frac = 0.5 * (y0 - y2) / d;
            frac = std::max(-0.5, std::min(0.5, frac));
        }
        double lagF = L + frac;
        a.bpm = 60.0 * fps / lagF;
    }

    // pick the tempo octave whose 1/16 grid explains the onsets best
    double bestBpm = a.bpm, bestDev = 1e9, bestOff = 0;
    for (int m = 0; m < 3; m++) {
        double cand = a.bpm * (m == 0 ? 0.5 : (m == 1 ? 1.0 : 2.0));
        if (cand < 55 || cand > 210) continue;
        double step = 60.0 / cand;
        double off = best_phase(a.onsets, step);
        double dev = grid_deviation(a.onsets, step, off);
        double penalty = 0.006 * fabs(log(cand / 120.0) / log(2.0));
        double score = dev + penalty;
        if (score < bestDev) {
            bestDev = score;
            bestBpm = cand;
            bestOff = off;
        }
    }
    a.bpm = bestBpm;
    a.offset = bestOff;
    if (progress) progress(1.0f, "done");
    return a;
}

// ------------------------------------------------------------------ chart

static void assign_lanes(std::vector<Note>& notes, const std::vector<float>& cents, double minGap) {
    if (notes.empty()) return;
    std::vector<float> s = cents;
    std::sort(s.begin(), s.end());
    float q1 = s[s.size() / 4], q2 = s[s.size() / 2], q3 = s[s.size() * 3 / 4];
    for (size_t i = 0; i < notes.size(); i++) {
        float c = cents[i];
        notes[i].lane = c < q1 ? 0 : (c < q2 ? 1 : (c < q3 ? 2 : 3));
    }
    // anti-jack: no repeated lane inside 300 ms, and no lane collision inside minGap
    for (size_t i = 1; i < notes.size(); i++) {
        int lane = notes[i].lane;
        bool clash = false;
        for (size_t j = i; j-- > 0;) {
            if (notes[i].t - notes[j].t > 0.6) break;
            if (notes[j].lane == lane && notes[i].t - notes[j].t < (j + 1 == i ? 0.30 : minGap)) {
                clash = true;
                break;
            }
        }
        if (!clash) continue;
        int dir = (i >= 2 && notes[i - 2].lane < notes[i - 1].lane) ? 1 : -1;
        int order[4] = {lane + dir, lane - dir, lane + 2 * dir, lane - 2 * dir};
        for (int k = 0; k < 4; k++) {
            int cand = order[k];
            if (cand < 0 || cand > 3) continue;
            bool ok = true;
            for (size_t j = i; j-- > 0;) {
                if (notes[i].t - notes[j].t > 0.6) break;
                if (notes[j].lane == cand && notes[i].t - notes[j].t < minGap) {
                    ok = false;
                    break;
                }
            }
            if (ok) {
                lane = cand;
                break;
            }
        }
        notes[i].lane = lane;
    }
}

Chart build_chart(const Analysis& a, int diff) {
    Chart c;
    c.bpm = a.bpm;
    c.offset = a.offset;
    c.duration = a.duration;
    c.difficulty = diff;
    if (a.onsets.empty() || a.bpm < 30) return c;
    double step = 60.0 / a.bpm;
    double grid = step / 4.0;
    double minGap = diff == 0 ? 0.300 : (diff == 1 ? 0.165 : 0.085);
    double pct = diff == 0 ? 0.62 : (diff == 1 ? 0.26 : 0.0);

    std::vector<float> strengths;
    strengths.reserve(a.onsets.size());
    for (auto& o : a.onsets) strengths.push_back(o.strength);
    std::sort(strengths.begin(), strengths.end());
    float thresh = strengths[(size_t)(pct * (strengths.size() - 1))];

    std::vector<Note> kept, dropped;
    std::vector<float> centsKept, centsDropped;
    double lastT = -1;
    for (auto& o : a.onsets) {
        if (o.t < 0.30) continue;
        double q = a.offset + round((o.t - a.offset) / grid) * grid;
        if (q < 0.30) continue;
        Note n;
        n.t = q;
        n.strength = o.strength;
        if (o.sustain > 0.28f) n.end = q + std::min((double)o.sustain, 2.5);
        if (o.strength < thresh || (lastT >= 0 && q - lastT < minGap)) {
            dropped.push_back(n);
            centsDropped.push_back(o.centroid);
            continue;
        }
        kept.push_back(n);
        centsKept.push_back(o.centroid);
        lastT = q;
    }

    // cap density so the chart stays playable
    double maxPerSec = diff == 0 ? 3.0 : (diff == 1 ? 5.0 : 8.0);
    double cap = maxPerSec * std::max(1.0, a.duration);
    if ((double)kept.size() > cap) {
        std::vector<size_t> idx(kept.size());
        for (size_t i = 0; i < idx.size(); i++) idx[i] = i;
        std::sort(idx.begin(), idx.end(), [&](size_t x, size_t y) { return kept[x].strength > kept[y].strength; });
        std::vector<char> keep(kept.size(), 0);
        for (size_t i = 0; i < (size_t)cap && i < idx.size(); i++) keep[idx[i]] = 1;
        std::vector<Note> k2;
        std::vector<float> c2;
        for (size_t i = 0; i < kept.size(); i++) {
            if (keep[i]) {
                k2.push_back(kept[i]);
                c2.push_back(centsKept[i]);
            } else {
                dropped.push_back(kept[i]);
                centsDropped.push_back(centsKept[i]);
            }
        }
        kept.swap(k2);
        centsKept.swap(c2);
    }

    assign_lanes(kept, centsKept, 0.10);
    c.player = kept;

    // opponent sings the onsets the player does not have to hit
    std::sort(dropped.begin(), dropped.end(), [](const Note& x, const Note& y) { return x.t < y.t; });
    std::vector<Note> opp;
    std::vector<float> oppC;
    double lastOpp = -1;
    for (size_t i = 0; i < dropped.size(); i++) {
        if (dropped[i].t - lastOpp < 0.24) continue;
        if (dropped[i].strength < 0.15f) continue;
        opp.push_back(dropped[i]);
        oppC.push_back(centsDropped[i]);
        lastOpp = dropped[i].t;
    }
    if (opp.size() < c.player.size() / 4) {
        // too few leftovers: add one note every two beats
        double t = a.offset + step * 2;
        int lane = 0;
        while (t < a.duration - 0.5) {
            Note n;
            n.t = t;
            n.lane = lane;
            n.strength = 0.4f;
            opp.push_back(n);
            oppC.push_back(0.5f);
            lane = (lane + 1) % 4;
            t += step * 2;
        }
    }
    assign_lanes(opp, oppC, 0.10);
    std::sort(opp.begin(), opp.end(), [](const Note& x, const Note& y) { return x.t < y.t; });
    c.opponent = opp;
    return c;
}

// ------------------------------------------------------------------ cache

bool save_analysis(const std::string& path, const Analysis& a) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    fprintf(f, "PULSEANALYSIS 2\n%.6f %.6f %.6f\n%d\n", a.bpm, a.offset, a.duration, (int)a.onsets.size());
    for (auto& o : a.onsets) fprintf(f, "%.6f %.4f %.4f %.4f\n", o.t, o.strength, o.centroid, o.sustain);
    fclose(f);
    return true;
}

bool load_analysis(const std::string& path, Analysis& a) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[32] = {0};
    if (fscanf(f, "%31s", magic) != 1 || strncmp(magic, "PULSEANALYSIS", 13) != 0) {
        fclose(f);
        return false;
    }
    int ver = 0;
    if (fscanf(f, "%d", &ver) != 1 || ver != 2) {
        fclose(f);
        return false;  // old format: re-analyse rather than guess
    }
    int n = 0;
    if (fscanf(f, "%lf %lf %lf", &a.bpm, &a.offset, &a.duration) != 3) {
        fclose(f);
        return false;
    }
    if (fscanf(f, "%d", &n) != 1 || n < 0) {
        fclose(f);
        return false;
    }
    a.sr = ASR;
    a.onsets.resize((size_t)n);
    for (int i = 0; i < n; i++) {
        a.onsets[i].sustain = 0;
        if (fscanf(f, "%lf %f %f %f", &a.onsets[i].t, &a.onsets[i].strength, &a.onsets[i].centroid,
                   &a.onsets[i].sustain) < 3) {
            a.onsets.resize((size_t)i);
            break;
        }
    }
    fclose(f);
    return !a.onsets.empty();
}

// A rough star rating in the spirit of osu!: density and lane count, capped.
float chart_stars(const Chart& c, int lanes) {
    if (c.duration < 1 || c.player.empty()) return 0;
    double notes = 0;
    for (auto& n : c.player) notes += n.is_hold() ? 1.6 : 1.0;
    double nps = notes / c.duration;
    float stars = (float)(1.2 + nps * 1.55 + (lanes - 4) * 0.35);
    if (stars < 1.0f) stars = 1.0f;
    if (stars > 9.9f) stars = 9.9f;
    return stars;
}
