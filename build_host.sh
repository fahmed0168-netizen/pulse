#!/bin/bash
# Headless Linux build used for testing the game logic and rendering.
set -euo pipefail
cd "$(dirname "$0")"
g++ -O2 -std=c++17 -I src -o pulse_host \
  src/main_host.cpp src/game_core.cpp src/game_draw.cpp src/game_ui.cpp src/gfx.cpp \
  src/chart.cpp src/audio.cpp src/platform_host.cpp
ls -l pulse_host
