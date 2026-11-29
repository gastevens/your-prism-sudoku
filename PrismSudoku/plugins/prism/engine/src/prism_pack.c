#pragma bank 255
#include "prism_pack.h"
#include "prism_levels.h"

static UBYTE solution_digit(const UBYTE *packed, UBYTE cell) {
    UBYTE pair = packed[cell >> 1];
    return (cell & 1) ? (pair & 15) : (pair >> 4);
}

void prism_load_givens(UBYTE level, UBYTE *out) BANKED {
    const UBYTE *packed = prism_levels[level];
    const UBYTE *clues = packed + 41;
    for (UBYTE cell = 0; cell < 81; ++cell) {
        UBYTE fixed = clues[cell >> 3] & (0x80u >> (cell & 7));
        out[cell] = fixed ? solution_digit(packed, cell) : 0;
    }
}

UBYTE prism_unready_boxes(UBYTE level, const UBYTE *cells) BANKED {
    const UBYTE *packed = prism_levels[level];
    UBYTE count = 0;
    for (UBYTE box = 0; box < 9; ++box) {
        UBYTE corner = (box / 3) * 27 + (box % 3) * 3;
        for (UBYTE i = 0; i < 9; ++i) {
            UBYTE cell = corner + (i / 3) * 9 + i % 3;
            if (cells[cell] != solution_digit(packed, cell)) {
                ++count;
                break;
            }
        }
    }
    return count;
}
