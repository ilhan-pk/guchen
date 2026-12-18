#!/usr/bin/env bash
# Compiles and runs GUCHEN's platform-independent game logic tests on the host.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CPP="$ROOT/app/src/main/cpp"
OUT="${TMPDIR:-/tmp}/guchen-host-tests"
mkdir -p "$OUT"
${CXX:-clang++} -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -I"$CPP" \
    "$ROOT/tests/host_logic_test.cpp" \
    "$CPP/game.cpp" "$CPP/game_ui.cpp" "$CPP/game_ui_screens.cpp" "$CPP/game_visuals.cpp" \
    "$CPP/world.cpp" "$CPP/world_landmarks.cpp" "$CPP/world_scenery.cpp" "$CPP/ui.cpp" \
    -o "$OUT/host_logic_test"
"$OUT/host_logic_test"
