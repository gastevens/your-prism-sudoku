#ifndef PRISM_CELLS_H
#define PRISM_CELLS_H

#include <gb/gb.h>

/* GOAL_MET credits the win as the goal card goes home. CLEARED and LOST
   follow once the player has seen the result. */
enum { PRISM_CELLS_PLAYING, PRISM_CELLS_GOAL_MET, PRISM_CELLS_CLEARED, PRISM_CELLS_LOST };

UBYTE prism_cell_goal(UBYTE boxes, UWORD cleared) BANKED;
void prism_cells_open(UBYTE goal, UBYTE vision, UWORD seed) BANKED;
UBYTE prism_cells_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED;

#endif
