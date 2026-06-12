# Blackbird → WebAssembly

A spike that compiles the Blackbird engine core to WebAssembly and plays it
on a web page. The macOS app's GUI and its external-engine hosting
(`Engine.hpp`, `EngineWrapper.hpp`, `Uci.hpp` — fork/pipes/boost::process)
are out of scope by design: in the browser, Blackbird's own search *is* the
engine.

## Layout

```
wasm/
  engine_api.cpp   C API over the engine core (Analyzer / MoveGen / Fen).
                   Stateful: one game board; search runs from the current
                   position. This is the wasm module's entire surface.
  native_test.cpp  Smoke test for the same wrapper, compiled natively.
  build.sh         Emscripten build → web/engine/blackbird.{js,wasm}
  test.sh          Native build + run of the smoke test (g++, no emsdk).
  web/             The page: board UI (app.js), engine Web Worker
                   (worker.js), piece images copied from the macOS app.
```

The built `web/engine/blackbird.{js,wasm}` (~230 KB together) is committed
so the page runs from a plain checkout.

## Run it

The page needs an HTTP server (wasm cannot be fetched from `file://`):

```
python3 -m http.server -d wasm/web 8080
# open http://localhost:8080
```

You play white; the engine answers automatically. "Engine move" makes the
engine move for whichever side is to play, so you can also play black or
let it play itself.

## Build / test

```
./wasm/test.sh    # native smoke test, needs only g++
./wasm/build.sh   # wasm build, needs the Emscripten SDK (em++ on PATH)
```

## Architecture

The desktop app's UCI boundary becomes a `postMessage` protocol:

```
index.html / app.js  ──postMessage──►  worker.js  ──cwrap──►  blackbird.wasm
   (render + clicks)                  (owns state)            (rules + search)
```

The engine is the single source of truth for rules. After every operation
the worker replies with the full state (FEN, legal moves, check/mate), so
the UI never re-implements chess. The search runs in the worker, off the
main thread — depth 5 answers in roughly 200 ms.

## Engine fixes made for (and found by) this spike

- `Type.hpp`: added missing `#include <cstdint>` (Apple's headers provided
  it transitively; GCC and Emscripten do not).
- `Board.hpp`: `calcBitboards()` set `empty = ~w_all` instead of `~all`,
  so black move generation treated black-occupied squares as empty — the
  smoke test caught black "escaping" mate by capturing its own king. For
  white the two definitions coincide (`empty | b_all == ~w_all`), which is
  why the bug only showed on black's moves.

## Known limitations (pre-existing engine behavior, unchanged)

- The search records a best move only at **odd** depths (`Uci.hpp` hints at
  this: "needs odd numbers?"); the wrapper rounds even depths up.
- En passant state does not survive the engine's own FEN round-trip
  (`Fen` writes/reads the field inconsistently with how `Board` stores it).
  Play through the wrapper keeps a live board, so casual play is fine, but
  the search re-parses FEN and can mis-see en passant.
- The search tree leaks memory per search (`ALLOW_MEMORY_GROWTH` absorbs
  it; a long session can be reset with New game + reload).
- Eval is material plus small pawn nudges — it plays like an eager
  beginner. That is fine: the spike is about the pipeline, not Elo.
- The Polyglot opening book is not wired up (it reads from the filesystem;
  a follow-up could fetch the `.bin` into MEMFS).

## Why this exists

Pathfinding for q64/qubepods: prove a native C++ core compiles to wasm and
runs in a page, as groundwork for wrapping such modules as qubes (WIT
interface like `set-position` / `best-move`) and as a candidate Quest test
case with machine-checkable acceptance criteria (legal moves only, engine
replies under a time budget, mate detection).
