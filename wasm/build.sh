#!/usr/bin/env bash
#
# Emscripten build: Blackbird engine core -> web/engine/blackbird.{js,wasm}
#
# Needs the Emscripten SDK (https://emscripten.org/docs/getting_started/).
# Override the compiler with EMXX=/path/to/em++ if it is not on PATH.
#
set -euo pipefail
cd "$(dirname "$0")"

EMXX="${EMXX:-em++}"
ENGINE=../Blackbird/Blackbird/engine

mkdir -p web/engine

"$EMXX" -O2 -std=c++17 \
  engine_api.cpp \
  "$ENGINE/m42.cpp" \
  "$ENGINE/Global.cpp" \
  -s WASM=1 \
  -s MODULARIZE=1 \
  -s EXPORT_NAME=createBlackbird \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s ENVIRONMENT=web,worker \
  -s EXPORTED_FUNCTIONS=_bb_init,_bb_new_game,_bb_set_fen,_bb_fen,_bb_white_to_move,_bb_legal_moves,_bb_legal_count,_bb_apply_move,_bb_in_check,_bb_is_mate,_bb_best_move \
  -s EXPORTED_RUNTIME_METHODS=ccall,cwrap \
  -o web/engine/blackbird.js

echo "built web/engine/blackbird.js + blackbird.wasm"
