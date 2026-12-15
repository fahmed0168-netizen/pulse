# PULSE

A rhythm game in the spirit of Friday Night Funkin', written from scratch in C++17
with its own engine: a software renderer, a waveOut audio path, and a chart
generator that listens to the song and places the notes itself.

No third-party engine, no GPU, no browser. Built for old hardware (Core 2 Duo,
GeForce 210, no AVX2): x86-64 baseline, static runtime, one double-clickable exe.

## Play

Download the zip from [Releases](../../releases), unzip anywhere, run `PULSE.exe`.

```
D F J K            hit the four lanes
LEFT DOWN UP RIGHT  same, arrow keys
ESC                 pause / quit
ENTER               confirm
R                   restart / rescan songs
F11                 fullscreen
```

Drop `.mp3` or `.wav` files into `songs/`, press `R` in the menu, pick a song,
press `ENTER`.

## How the auto-chart works

1. decode to mono at 22.05 kHz
2. STFT (Hann, 1024/256) -> spectral flux plus a low-band term
3. adaptive peak picking with parabolic refinement
4. tempo from autocorrelation of the onset envelope (55-210 BPM), then pick the
   octave whose 1/16 grid explains the onsets best, then the grid phase
5. snap onsets to the grid, assign lanes by spectral brightness, then a
   playability pass: no jacks, no lane collisions, density caps per difficulty
6. difficulty from onset strength and minimum spacing (EASY / NORMAL / HARD)

The chart is cached in `%LOCALAPPDATA%\PULSE\charts`, so the second play of a
song starts instantly.

## Build

Linux cross-build for Windows with llvm-mingw:

```
./build_win.sh /path/to/llvm-mingw
```

Headless test build (renders frames to PPM, simulates input):

```
./build_host.sh && ./pulse_host --frames 600 --shots 300 --autoplay --out /tmp/shots
```

## State

0.1.0: engine, game, auto-charting of local audio, three difficulties, scoring,
health, results, settings. YouTube playback and video-in-window come next.

## Credits

DejaVu Sans Bold (Bitstream Vera licence) for the UI text, baked into a glyph
atlas. minimp3 (CC0) for MP3 decoding. Everything else is original.
