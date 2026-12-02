#ifndef PRISM_PACK_H
#define PRISM_PACK_H
#include <gbdk/platform.h>

void prism_load_givens(UBYTE level, UBYTE *out) BANKED;
/* The 11 bytes of clue flags, one bit per cell, high bit first. */
void prism_load_clues(UBYTE level, UBYTE *out) BANKED;
UBYTE prism_box_ready(UBYTE level, const UBYTE *cells, UBYTE box) BANKED;
UBYTE prism_unready_boxes(UBYTE level, const UBYTE *cells) BANKED;
/* The answer digit (1-9) for one cell. */
UBYTE prism_solution(UBYTE level, UBYTE cell) BANKED;

/* Seed 0 turns the remix off. Givens, solutions and box checks follow the
   remix; prism_load_clues always reads the shipped puzzle. */
void prism_remix(UWORD seed) BANKED;
UWORD prism_daily_seed(UWORD day) BANKED;
UBYTE prism_daily_level(UWORD day) BANKED;

#endif
