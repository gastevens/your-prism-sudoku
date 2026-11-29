#ifndef PRISM_MINES_H
#define PRISM_MINES_H

#include <gb/gb.h>

enum { PRISM_MINES_PLAYING, PRISM_MINES_GOAL_MET, PRISM_MINES_CLEARED, PRISM_MINES_LOST };

UBYTE prism_mine_goal(UBYTE boxes, UWORD cleared) BANKED;
void prism_mines_open(UBYTE goal, UBYTE vision, UWORD seed) BANKED;
UBYTE prism_mines_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED;

#endif
