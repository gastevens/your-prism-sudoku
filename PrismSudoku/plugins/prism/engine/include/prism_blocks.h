#ifndef PRISM_BLOCKS_H
#define PRISM_BLOCKS_H

#include <gb/gb.h>

/* GOAL_MET credits the profile on the winning lock. CLEARED returns to Sudoku
   after the player has seen the final score. */
enum { PRISM_BLOCKS_PLAYING, PRISM_BLOCKS_CLEARED, PRISM_BLOCKS_TOPPED_OUT,
       PRISM_BLOCKS_GOAL_MET };

/* cleared counts both kinds of challenge won in this Sudoku attempt.
   ticks counts hardware VBlanks since the last active gameplay update. */
UWORD prism_block_line_goal(UWORD cleared, UBYTE unready_boxes) BANKED;
void prism_blocks_open(UWORD cleared, UBYTE vision, UBYTE unready_boxes) BANKED;
UBYTE prism_blocks_tick(UBYTE held, UBYTE pressed, UBYTE dir, UWORD ticks) BANKED;

#endif
