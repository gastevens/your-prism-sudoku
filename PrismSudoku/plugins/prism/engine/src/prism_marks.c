/* Board markers are hardware sprites. The engine hides every sprite slot
   its actors do not use on each frame, so the board keeps its markers in
   the hidden slots of both shadow OAM buffers: X and attributes as usual,
   with the screen Y parked in the tile byte. After the VBlank DMA copies a
   buffer, this handler restores Y and the tile in OAM itself. It lives in
   bank 0 because interrupt handlers cannot be banked. Prism Ski borrows
   the same slots for its skiers and names each slot's tile in RAM. */
#include <gb/gb.h>
#include "prism_marks.h"

UBYTE prism_marks_on;
const UBYTE *prism_marks_tiles;

void prism_marks_vbl(void) NONBANKED {
    if (!prism_marks_on) return;
    const UBYTE *parked = (const UBYTE *)((UWORD)_shadow_OAM_base << 8) + PRISM_MARK_FIRST * 4u;
    UBYTE *oam = (UBYTE *)0xfe00u + PRISM_MARK_FIRST * 4u;
    for (UBYTE i = 0; i < PRISM_MARK_COUNT; ++i, parked += 4, oam += 4) {
        oam[0] = parked[2];
        oam[2] = prism_marks_tiles ? prism_marks_tiles[i] :
                 i == 0 ? PRISM_MARK_COLUMN_TILE : i == 1 ? PRISM_MARK_ROW_TILE : PRISM_MARK_PIECE_TILE;
    }
}
