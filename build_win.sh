#!/bin/bash
# Cross-build PULSE.exe with llvm-mingw (x86-64 baseline, static runtime).
set -euo pipefail
TC="${1:-/home/sandbox/toolchain/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64}"
export PATH="$TC/bin:$PATH"
OUT="${2:-PULSE.exe}"
cd "$(dirname "$0")"
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  -march=x86-64 -mtune=generic -o "$OUT" \
  src/main.cpp src/game_core.cpp src/game_draw.cpp src/game_ui.cpp src/gfx.cpp \
  src/chart.cpp src/audio.cpp src/platform_win.cpp src/platform_win_audio.cpp \
  -lgdi32 -lwinmm -luser32 -lshell32 -lole32 -luuid -static-libgcc -static-libstdc++
ls -l "$OUT"
