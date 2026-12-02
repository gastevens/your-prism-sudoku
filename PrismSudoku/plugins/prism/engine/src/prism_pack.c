#pragma bank 255
#include "prism_pack.h"
#include "prism_levels.h"

/* A remix shows a shipped puzzle with its pieces relabelled, its bands and
   stacks reordered, the rows and columns inside each reordered, and maybe
   transposed. Each step keeps every row, column and box a valid unit, so
   the remix has one solution and needs the same techniques. */
static const UBYTE orders[6][3] = {
    {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}
};
static UBYTE remixed, flip, digit_map[9], row_order[4], col_order[4];

static UBYTE xorshift(UWORD *state, UBYTE range) {
    UWORD x = *state;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    *state = x;
    return (UBYTE)(x % range);
}

void prism_remix(UWORD seed) BANKED {
    remixed = seed != 0;
    if (!remixed) return;
    for (UBYTE i = 0; i < 9u; ++i) digit_map[i] = i + 1u;
    for (UBYTE i = 8; i; --i) {
        UBYTE j = xorshift(&seed, i + 1u), digit = digit_map[i];
        digit_map[i] = digit_map[j];
        digit_map[j] = digit;
    }
    for (UBYTE i = 0; i < 4u; ++i) row_order[i] = xorshift(&seed, 6);
    for (UBYTE i = 0; i < 4u; ++i) col_order[i] = xorshift(&seed, 6);
    flip = xorshift(&seed, 2);
}

/* Days pick a book in turn, Dawn first, and a puzzle and remix from a hash. */
UWORD prism_daily_seed(UWORD day) BANKED {
    UWORD x = day * 0x9e37u + 0x79b9u;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    return x ? x : 1u;
}

UBYTE prism_daily_level(UWORD day) BANKED {
    return (UBYTE)(((day - 1u) & 3u) * 32u + (prism_daily_seed(day) >> 8) % 32u);
}

static UBYTE reorder(const UBYTE *order, UBYTE index) {
    UBYTE band = index / 3u;
    return orders[order[0]][band] * 3u + orders[order[1u + band]][index % 3u];
}

static UBYTE shipped_cell(UBYTE cell) {
    UBYTE row, col;
    if (!remixed) return cell;
    row = reorder(row_order, cell / 9u);
    col = reorder(col_order, cell % 9u);
    return flip ? col * 9u + row : row * 9u + col;
}

static UBYTE solution_digit(const UBYTE *packed, UBYTE cell) {
    UBYTE pair, digit;
    cell = shipped_cell(cell);
    pair = packed[cell >> 1];
    digit = (cell & 1) ? (pair & 15) : (pair >> 4);
    return remixed ? digit_map[digit - 1u] : digit;
}

void prism_load_givens(UBYTE level, UBYTE *out) BANKED {
    const UBYTE *packed = prism_levels[level];
    const UBYTE *clues = packed + 41;
    for (UBYTE cell = 0; cell < 81; ++cell) {
        UBYTE base = shipped_cell(cell);
        UBYTE fixed = clues[base >> 3] & (0x80u >> (base & 7));
        out[cell] = fixed ? solution_digit(packed, cell) : 0;
    }
}

/* The shipped clue flags, never remixed: saves describe shipped puzzles. */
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
