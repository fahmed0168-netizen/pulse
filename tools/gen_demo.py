#!/usr/bin/env python3
"""Synthesise the demo track that ships with PULSE.

Everything here is generated from sine/square/noise, so the file is original
and carries no third-party licence. 128 BPM, A minor, 30 bars, with an intro,
two full sections, a break and an outro so the auto-chart has varied density.
"""
import sys
import numpy as np

SR = 44100
BPM = 128
BAR = 4
BARS = 30
STEP = 60.0 / BPM / 4.0  # 16th note

NOTE = {"A2": 110.0, "C3": 130.81, "E3": 164.81, "F2": 87.31, "G2": 98.0, "A3": 220.0,
        "C4": 261.63, "E4": 329.63, "F3": 174.61, "G3": 196.0, "B3": 246.94, "D4": 293.66}


def env_exp(n, rate):
    t = np.arange(n) / SR
    return np.exp(-t * rate)


def kick():
    n = int(0.30 * SR)
    t = np.arange(n) / SR
    f = 52 + 150 * np.exp(-t * 48)
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph) * env_exp(n, 10.5) * 0.95


def snare():
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    noise = np.random.RandomState(7).randn(n)
    body = np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28) * 0.35
    return (noise * np.exp(-t * 26) * 0.55 + body) * 0.8


def hat(open_=False):
    n = int((0.12 if open_ else 0.045) * SR)
    t = np.arange(n) / SR
    noise = np.random.RandomState(11).randn(n)
    noise = np.diff(np.concatenate([[0.0], noise]))  # cheap high pass
    return noise * np.exp(-t * (28 if open_ else 90)) * 0.32


def bass(freq, dur):
    n = int(dur * SR)
    t = np.arange(n) / SR
    saw = 2.0 * ((t * freq) % 1.0) - 1.0
    sq = np.sign(np.sin(2 * np.pi * freq * t))
    sig = 0.6 * saw + 0.4 * sq
    # one-pole low pass
    out = np.zeros(n)
    a = 0.22
    prev = 0.0
    for i in range(n):
        prev += a * (sig[i] - prev)
        out[i] = prev
    return out * np.exp(-t * 6.0) * 0.75


def lead(freq, dur):
    n = int(dur * SR)
    t = np.arange(n) / SR
    sq = np.sign(np.sin(2 * np.pi * freq * t)) * 0.5 + np.sign(np.sin(2 * np.pi * freq * 2.01 * t)) * 0.2
    return sq * np.exp(-t * 9.0) * 0.5


def pad(freqs, dur):
    n = int(dur * SR)
    t = np.arange(n) / SR
    sig = np.zeros(n)
    for f in freqs:
        for det in (-0.4, 0.0, 0.4):
            sig += np.sin(2 * np.pi * (f + det) * t + np.random.rand() * 6.28)
    att = np.minimum(1.0, t / 0.25)
    rel = np.minimum(1.0, (dur - t) / 0.35)
    return sig / (len(freqs) * 3) * att * np.clip(rel, 0, 1) * 0.5


def main(out_wav):
    rng = np.random.RandomState(3)
    np.random.seed(3)
    total = int(BARS * BAR * 4 * STEP * SR) + SR
    buf = np.zeros(total)

    def add(sig, t, gain=1.0, pan=0.0):
        i = int(round(t * SR))
        n = min(len(sig), total - i)
        if n <= 0:
            return
        buf[i:i + n] += sig[:n] * gain

    prog = [["A2", "A3", "C4", "E4"], ["F2", "F3", "A3", "C4"], ["C3", "C4", "E4", "G3"],
            ["G2", "G3", "B3", "D4"]]

    k = kick()
    s = snare()
    h = hat()
    ho = hat(True)

    for bar in range(BARS):
        t0 = bar * BAR * 4 * STEP
        chord = prog[bar % 4]
        root = NOTE[chord[0]]
        intro = bar < 2
        full = (2 <= bar < 16) or (20 <= bar < 28)
        break_ = 16 <= bar < 20
        outro = bar >= 28

        if not intro:
            add(pad([NOTE[c] for c in chord], BAR * 4 * STEP), t0, 0.55)

        if break_:
            for st in (0, 8):
                add(k, t0 + st * STEP, 0.9)
            add(s, t0 + 12 * STEP, 0.5)
            for st in range(0, 16, 4):
                add(h, t0 + st * STEP, 0.7)
            continue

        if intro:
            for st in range(0, 16, 2):
                add(h, t0 + st * STEP, 0.8)
            if bar == 1:
                for st in (0, 8):
                    add(k, t0 + st * STEP, 0.7)
            continue

        # drums
        for st in (0, 3, 8, 11):
            add(k, t0 + st * STEP, 1.0)
        for st in (4, 12):
            add(s, t0 + st * STEP, 0.9)
        for st in range(0, 16, 2):
            add(h, t0 + st * STEP, 0.75)
        if bar % 8 == 7:
            add(ho, t0 + 14 * STEP, 0.9)

        # bass on 8ths
        for st in range(0, 16, 2):
            f = root if st % 8 != 6 else root * 1.5
            add(bass(f, STEP * 1.8), t0 + st * STEP, 0.95)

        # lead
        if 8 <= bar < 16 or 24 <= bar < 28:
            tones = [NOTE[c] for c in chord]
            for st in range(0, 16, 1):
                f = tones[st % 4] * 2.0
                add(lead(f, STEP * 0.9), t0 + st * STEP, 0.32 if st % 2 else 0.45)
        elif full:
            tones = [NOTE[c] for c in chord]
            for st in range(0, 16, 2):
                add(lead(tones[(st // 2) % 4] * 2.0, STEP * 1.7), t0 + st * STEP, 0.3)

        if outro:
            for st in range(0, 16, 4):
                add(h, t0 + st * STEP, 0.5)

    # gentle fade at the very end
    fade = int(1.2 * SR)
    buf[-fade:] *= np.linspace(1, 0, fade)
    peak = np.max(np.abs(buf)) or 1.0
    buf = buf / peak * 0.89

    left = buf.copy()
    right = np.roll(buf, 64) * 0.98
    stereo = np.stack([left, right], axis=1)
    pcm = (stereo * 32767).astype("<i2")
    import wave
    with wave.open(out_wav, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    print("wrote", out_wav, "%.1f s" % (len(buf) / SR))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "demo.wav")
