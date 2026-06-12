//
//  engine_api.cpp
//  Blackbird wasm spike
//
//  C API over the Blackbird engine core (Analyzer / MoveGen / Fen) for the
//  Emscripten build. Stateful: holds one game board; the search runs from
//  the current position. No UCI loop, no boost, no child processes -- in
//  the web build this module *is* the engine.
//
//  Deliberately does not touch Engine.hpp / EngineWrapper.hpp / Uci.hpp:
//  those exist to host external engine binaries over pipes, which has no
//  equivalent in wasm.
//

#include <climits>
#include <iostream>
#include <string>
#include <vector>

#include "../Blackbird/Blackbird/engine/Global.hpp"
#include "../Blackbird/Blackbird/engine/Board.hpp"
#include "../Blackbird/Blackbird/engine/Fen.hpp"
#include "../Blackbird/Blackbird/engine/MoveGen.hpp"
#include "../Blackbird/Blackbird/engine/Analyzer.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define BB_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define BB_EXPORT
#endif

using namespace std;

static Fen *fenParser = nullptr;
static MoveGen *moveGen = nullptr; // constructor runs M42::init()
static Board *game = nullptr;
static string out; // returned strings stay valid until the next API call

static const char *ret(const string &s) {
    out = s;
    return out.c_str();
}

static string promoLetter(int piece) {
    switch (piece) {
        case W_QUEEN:
        case B_QUEEN:
            return "q";
        case W_ROOK:
        case B_ROOK:
            return "r";
        case W_BISHOP:
        case B_BISHOP:
            return "b";
        case W_KNIGHT:
        case B_KNIGHT:
            return "n";
    }
    return "";
}

static string plyJson(const Ply &p) {
    string s = "{\"from\":" + to_string(p.from) + ",\"to\":" + to_string(p.to);
    if (p.isPromotion) {
        s += ",\"promotion\":\"" + promoLetter(p.promotion) + "\"";
    }
    s += "}";
    return s;
}

extern "C" {

BB_EXPORT void bb_init() {
    if (fenParser) {
        return;
    }
    // The engine logs straight to cout from inside the search (it was
    // written against a desktop GUI). Silence the stream once: the wrapper
    // communicates through return values only.
    cout.setstate(ios_base::failbit);
    fenParser = new Fen();
    moveGen = new MoveGen();
    game = new Board();
    game->startPos();
}

BB_EXPORT void bb_new_game() {
    delete game;
    game = new Board();
    game->startPos();
}

BB_EXPORT int bb_set_fen(const char *fen) {
    Board *b = fenParser->parse(string(fen));
    if (b == nullptr) {
        return 0;
    }
    delete game;
    game = b;
    return 1;
}

BB_EXPORT const char *bb_fen() {
    return ret(fenParser->parse(game));
}

BB_EXPORT int bb_white_to_move() {
    return game->whiteToMove ? 1 : 0;
}

// JSON array of legal moves in the current position.
BB_EXPORT const char *bb_legal_moves() {
    vector<Ply> moves = moveGen->generateAll(game);
    string s = "[";
    for (size_t i = 0; i < moves.size(); i++) {
        if (i > 0) {
            s += ",";
        }
        s += plyJson(moves[i]);
    }
    s += "]";
    return ret(s);
}

BB_EXPORT int bb_legal_count() {
    return (int)moveGen->generateAll(game).size();
}

// Applies from->to if legal. promo is "", "q", "r", "b" or "n".
// Returns 1 when the move was applied, 0 when it is illegal.
BB_EXPORT int bb_apply_move(int from, int to, const char *promo) {
    vector<Ply> moves = moveGen->generateAll(game);
    string p(promo ? promo : "");
    for (size_t i = 0; i < moves.size(); i++) {
        Ply &m = moves[i];
        if (m.from != from || m.to != to) {
            continue;
        }
        if (m.isPromotion != !p.empty()) {
            continue;
        }
        if (m.isPromotion && promoLetter(m.promotion) != p) {
            continue;
        }
        game->move(m);
        return 1;
    }
    return 0;
}

// Both report on the side to move (mirrors how Engine.hpp calls MoveGen).
BB_EXPORT int bb_in_check() {
    return moveGen->inCheck(game, game->whiteToMove) ? 1 : 0;
}

BB_EXPORT int bb_is_mate() {
    return moveGen->isMate(game, game->whiteToMove) ? 1 : 0;
}

// Searches the current position. Returns the best move as JSON, or "null"
// when the side to move has no legal move. Does not apply the move.
BB_EXPORT const char *bb_best_move(int depth) {
    if (depth < 1) {
        depth = 1;
    }
    // The search only records a move at odd depths (the leaf must be a
    // position the root side just moved into -- see Analyzer::quiesce, and
    // the "needs odd numbers?" note in Uci.hpp). Round even depths up.
    if (depth % 2 == 0) {
        depth++;
    }
    Analyzer *analyzer = new Analyzer(); // fresh search state per call
    analyzer->isEmbedded = false;        // search only, no Observer callback
    analyzer->moveFound = false;
    analyzer->analyze(depth, 0, fenParser->parse(game));

    string result = "null";
    if (analyzer->moveFound) {
        Board *sel = analyzer->boardSel;
        // The selected leaf's history holds the line from the root; entry 1
        // carries the first move of that line (see Analyzer::analyze, which
        // reads boardSel->history.at(1)->ply for the same purpose).
        Ply best = sel->history.size() >= 2 ? sel->history.at(1)->ply
                                            : sel->ply;
        result = plyJson(best);
    }
    delete analyzer;
    return ret(result);
}

} // extern "C"
