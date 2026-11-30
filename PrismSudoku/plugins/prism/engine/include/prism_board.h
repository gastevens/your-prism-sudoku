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
/* Set the board lighting from full brightness (0) to a gentle low (3). */
void prism_board_shade(UBYTE shade) BANKED;

#endif
