#ifndef PRISM_BOARD_H
#define PRISM_BOARD_H

#include <gb/gb.h>

#define PRISM_BOARD_CURSOR 0x40u

/* Open again when returning from a screen that uses its own tiles/palettes.
   Cells and givens are 81 unpacked values in row-major order (0 = empty).
   The caller keeps the camera at the origin and the engine window hidden. */
void prism_board_open(UBYTE colors_only, UBYTE timed, UBYTE vision) BANKED;
void prism_board_draw(const UINT8 *cells, const UINT8 *givens,
                      UINT8 cursor, UINT8 choice, UINT8 picking, UINT8 conflict) BANKED;
/* Update the Time Attack rail. While picking, the rail shows swatches and
   remembers the time for the next movement frame. */
void prism_board_clock(UWORD seconds) BANKED;
/* Pencil marks: bit d-1 notes digit d in an empty cell. Notes draw as a
   3x3 grid of pips placed like a phone keypad, so they read the same in
   every display. Each non-given cell owns four tiles in VRAM bank 1, and
   the masks live there too, so notes cost almost no work RAM. */
void prism_notes_clear(void) BANKED;
UWORD prism_note_get(UINT8 cell) BANKED;
/* Replace all 81 masks at once from an array of at least 88 words. */
void prism_notes_replace(UWORD *masks) BANKED;
/* Copy store tile 0-10 (cells 8t to 8t+7, two bytes each) into bytes,
   clearing cells without notes. Returns nonzero if any note is set. */
UBYTE prism_notes_tile(UBYTE tile, UBYTE *bytes) BANKED;
/* Store a cell's mask and redraw that cell on the next board draw. */
void prism_note_set(UINT8 cell, UWORD mask) BANKED;
/* Light (on) or restore the finished units of a cell: bit 0 its row,
   bit 1 its column, bit 2 its box. */
void prism_board_glow(const UINT8 *cells, UINT8 cell, UINT8 units, UINT8 on) BANKED;
/* Set the board lighting from full brightness (0) to a gentle low (3). */
void prism_board_shade(UBYTE shade) BANKED;
/* After prism_board_open: the nine given pieces' tile ids (4 each, no
   dividers) and their palettes, for minigames that borrow them. */
void prism_board_piece_faces(UBYTE *ids, UBYTE *palettes) BANKED;

#endif
