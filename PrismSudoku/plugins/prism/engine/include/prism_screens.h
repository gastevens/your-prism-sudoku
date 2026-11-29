#ifndef PRISM_SCREENS_H
#define PRISM_SCREENS_H

#include <gbdk/platform.h>

void prism_title(void) BANKED;
void prism_profiles(UBYTE slot) BANKED;
void prism_editor(const char *name, UBYTE icon, UBYTE field) BANKED;
void prism_setup(UBYTE row, UBYTE unnumbered, UBYTE timed) BANKED;
void prism_block_records(void) BANKED;
enum { PRISM_BLOCK_GRID_ERROR, PRISM_BLOCK_TIMEOUT, PRISM_BLOCK_TOP_OUT };
void prism_block_notice(UBYTE reason, UWORD clears, UBYTE unready_boxes) BANKED;
void prism_library(UBYTE level, UBYTE cleared, UBYTE progress, UBYTE total,
                   UBYTE unnumbered, UBYTE timed, UWORD best) BANKED;
void prism_guide(UBYTE unnumbered, UBYTE timed) BANKED;
void prism_pause(UBYTE level, UBYTE item, UBYTE timed, UWORD elapsed, UWORD best) BANKED;
void prism_win(UBYTE level, UBYTE total, UBYTE timed, UWORD elapsed,
               UWORD best, UBYTE record) BANKED;
/* The board uses its own tiles. Invalidate the menu art cache before entering it. */
void prism_screens_leave(void) BANKED;

#endif
