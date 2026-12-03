#ifndef PRISM_MARKS_H
#define PRISM_MARKS_H

#include <gb/gb.h>

/* Slot 29 marks the cursor's column, slot 30 its row, and slots 31-39
   every copy of the piece in focus. Tiles are 8x16 pairs in VRAM bank 1,
   above the note tiles. */
#define PRISM_MARK_FIRST 29u
#define PRISM_MARK_COUNT 11u
#define PRISM_MARK_PIECE_TILE 224u
#define PRISM_MARK_ROW_TILE 226u
#define PRISM_MARK_COLUMN_TILE 228u

/* Nonzero while the board shows its markers. Screen changes clear it. */
extern UBYTE prism_marks_on;
/* When set, one tile per slot, in RAM. Screen changes clear it. */
extern const UBYTE *prism_marks_tiles;
void prism_marks_vbl(void) NONBANKED;
/* Add the VBlank handler once, before the first slot is shown. */
void prism_marks_install(void) BANKED;

#endif
