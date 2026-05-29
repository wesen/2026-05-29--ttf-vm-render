// 11-test-merge-logic.cpp — Test the near-coincident crossing merge logic
// Compile: g++ -std=c++17 -O2 -Isrc -o test_merge 11-test-merge-logic.cpp
// Usage: ./test_merge
#include "render.h"
#include <cstdio>

using namespace ttfvm;

int main() {
    // Simulate the crossing data from row 4, sub 3 of glyph '8'
    // x=21.50 = 21.50 * 64 = 1376 in 26.6
    // x=21.59 = 21.59 * 64 = 1381.76 ≈ 1382 in 26.6
    Crossing crossings[8];
    crossings[0].x = 237;   // 3.70 * 64
    crossings[0].winding = -1;
    crossings[1].x = 556;   // 8.69 * 64
    crossings[1].winding = 1;
    crossings[2].x = 1007;  // 15.73 * 64
    crossings[2].winding = -1;
    crossings[3].x = 1376;  // 21.50 * 64
    crossings[3].winding = 1;  // w=+1→0
    crossings[4].x = 1382;  // 21.59 * 64
    crossings[4].winding = 1;  // w=+1→1

    size_t n_cross = 5;
    fixed_t merge_threshold = FIXED_ONE >> 3;  // 8

    printf("Before merge: %zu crossings, threshold=%d\n", n_cross, merge_threshold);
    for (size_t i = 0; i < n_cross; i++)
        printf("  [%zu] x=%d (%.2fpx) w=%+d\n", i, crossings[i].x, crossings[i].x/64.0, crossings[i].winding);

    // Merge
    size_t merged = 0;
    for (size_t ci = 1; ci < n_cross; ci++) {
        int32_t diff = crossings[ci].x - crossings[merged].x;
        printf("  compare ci=%zu (x=%d) vs merged=%zu (x=%d), diff=%d %s threshold\n",
               ci, crossings[ci].x, merged, crossings[merged].x, diff,
               diff < merge_threshold ? "<" : ">=");
        if (diff < merge_threshold) {
            crossings[merged].winding += crossings[ci].winding;
            printf("    MERGED: w becomes %d\n", crossings[merged].winding);
        } else {
            merged++;
            if (merged != ci) crossings[merged] = crossings[ci];
            printf("    KEPT: merged now %zu\n", merged);
        }
    }
    n_cross = merged + 1;

    printf("\nAfter merge: %zu crossings\n", n_cross);
    for (size_t i = 0; i < n_cross; i++)
        printf("  [%zu] x=%d (%.2fpx) w=%+d\n", i, crossings[i].x, crossings[i].x/64.0, crossings[i].winding);

    // Walk
    int winding = 0;
    for (size_t ci = 0; ci < n_cross; ci++) {
        winding += crossings[ci].winding;
        printf("  after [%zu]: winding=%d %s\n", ci, winding, winding != 0 ? "FILL" : "HOLE");
    }
    return 0;
}
