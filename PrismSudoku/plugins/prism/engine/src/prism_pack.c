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

void prism_load_clues(UBYTE level, UBYTE *out) BANKED {
    const UBYTE *clues = prism_levels[level] + 41;
    for (UBYTE i = 0; i < 11u; ++i) out[i] = clues[i];
}

static UBYTE box_ready(const UBYTE *packed, const UBYTE *cells, UBYTE box) {
    UBYTE corner = (box / 3) * 27 + (box % 3) * 3;
    for (UBYTE i = 0; i < 9; ++i) {
        UBYTE cell = corner + (i / 3) * 9 + i % 3;
        if (cells[cell] != solution_digit(packed, cell)) return 0;
    }
    return 1;
}

UBYTE prism_box_ready(UBYTE level, const UBYTE *cells, UBYTE box) BANKED {
    return box_ready(prism_levels[level], cells, box);
}

UBYTE prism_solution(UBYTE level, UBYTE cell) BANKED {
    return solution_digit(prism_levels[level], cell);
}

UBYTE prism_unready_boxes(UBYTE level, const UBYTE *cells) BANKED {
    const UBYTE *packed = prism_levels[level];
    UBYTE count = 0;
    for (UBYTE box = 0; box < 9; ++box)
        if (!box_ready(packed, cells, box)) ++count;
    return count;
}
