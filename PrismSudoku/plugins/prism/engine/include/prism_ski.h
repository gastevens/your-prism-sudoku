#ifndef PRISM_SKI_H
#define PRISM_SKI_H

#include <gb/gb.h>

enum { PRISM_SKI_PLAYING, PRISM_SKI_GOAL_MET, PRISM_SKI_CLEARED, PRISM_SKI_LOST };

UWORD prism_ski_goal(UBYTE boxes, UWORD cleared) BANKED;
void prism_ski_open(UWORD goal, UBYTE vision, UWORD seed) BANKED;
UBYTE prism_ski_tick(UBYTE held, UBYTE pressed, UBYTE dir, UWORD ticks) BANKED;

#endif
