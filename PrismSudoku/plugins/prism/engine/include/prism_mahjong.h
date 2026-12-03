#ifndef PRISM_MAHJONG_H
#define PRISM_MAHJONG_H

#include <gb/gb.h>

/* GOAL_MET credits the win as the goal pair is taken. CLEARED and LOST
   follow once the player has seen the result. */
enum { PRISM_MAHJONG_PLAYING, PRISM_MAHJONG_GOAL_MET, PRISM_MAHJONG_CLEARED,
       PRISM_MAHJONG_LOST };

UBYTE prism_pair_goal(UBYTE boxes, UWORD cleared) BANKED;
/* Tiles are the player's own Sudoku pieces, so colors_only and vision
   follow the board's display settings. */
void prism_mahjong_open(UBYTE goal, UBYTE colors_only, UBYTE vision, UWORD seed) BANKED;
UBYTE prism_mahjong_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED;

#endif
