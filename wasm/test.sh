#!/usr/bin/env bash
#
# Native smoke test for the wasm wrapper (no Emscripten needed).
#
set -euo pipefail
cd "$(dirname "$0")"

ENGINE=../Blackbird/Blackbird/engine
OUT="$(mktemp -d)/bb_native_test"

g++ -O2 -std=c++17 \
  engine_api.cpp \
  native_test.cpp \
  "$ENGINE/m42.cpp" \
  "$ENGINE/Global.cpp" \
  -o "$OUT"

"$OUT"
