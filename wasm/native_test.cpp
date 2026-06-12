//
//  native_test.cpp
//  Blackbird wasm spike
//
//  Native smoke test for engine_api.cpp -- the exact wrapper the wasm build
//  exports. Build and run with ./test.sh. Verifying the wrapper natively
//  exercises the same portable code path Emscripten compiles.
//

#include <cstdio>
#include <cstring>
#include <ctime>

extern "C" {
void bb_init();
void bb_new_game();
int bb_set_fen(const char *fen);
const char *bb_fen();
int bb_white_to_move();
const char *bb_legal_moves();
int bb_legal_count();
int bb_apply_move(int from, int to, const char *promo);
int bb_in_check();
int bb_is_mate();
const char *bb_best_move(int depth);
}

static int failures = 0;

static void check(bool ok, const char *what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        failures++;
    }
}

int main() {
    bb_init();

    // --- start position ---
    check(bb_legal_count() == 20, "20 legal moves in the start position");
    check(bb_white_to_move() == 1, "white to move");
    check(bb_in_check() == 0, "white not in check");
    printf("      start fen: %s\n", bb_fen());

    // --- applying moves (square index: a1=0 .. h8=63) ---
    check(bb_apply_move(12, 28, "") == 1, "e2-e4 is accepted");
    check(bb_apply_move(57, 42, "") == 1, "Nb8-c6 is accepted");
    check(bb_apply_move(0, 63, "") == 0, "a1-h8 is rejected");
    printf("      fen after e4, Nc6: %s\n", bb_fen());

    // --- search ---
    clock_t t0 = clock();
    const char *best = bb_best_move(3);
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("      best move depth 3: %s  (%.2fs)\n", best, secs);
    check(strcmp(best, "null") != 0, "search finds a move at depth 3");

    // --- check / mate detection ---
    // After 1.e4 e5 2.Qh5 Nc6 3.Bc4 Nf6 4.Qxf7# (scholar's mate, black to move)
    check(bb_set_fen("r1bqkb1r/pppp1Qpp/2n2n2/4p3/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 0 4") == 1,
          "scholar's mate fen parses");
    check(bb_white_to_move() == 0, "black to move");
    check(bb_in_check() == 1, "black is in check");
    check(bb_is_mate() == 1, "black is mated");

    // --- new game resets ---
    bb_new_game();
    check(bb_legal_count() == 20, "new game returns to the start position");

    printf("\n%s (%d failure%s)\n", failures == 0 ? "PASS" : "FAIL", failures,
           failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
