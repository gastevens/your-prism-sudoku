#ifndef PRISM_RENDER_H
#define PRISM_RENDER_H

#include <gb/gb.h>

#define PRISM_WELL_W 10
#define PRISM_WELL_H 16
#define PRISM_MINOS 4
#define PRISM_SHAPES 7

/* Only one game owns the LCD. Its open routine fully initializes this memory
   before any tick or draw. Sharing it leaves room below the GBC IRQ stack. */
typedef union {
    struct {
        const UBYTE (*active_tiles)[16];
        const UBYTE (*active_faces)[4][4];
        const UBYTE (*active_rail)[4];
        UBYTE drawn[90], clock_map[36], prepared_ids[4];
        UBYTE fresh, prepared_palette, timed_mode, clock_visible, current_shade;
        UWORD elapsed;
        union {
            struct {
                UBYTE cursor_tile[16], row_ids[40], row_palettes[20];
            } draw;
            UWORD shaded_palettes[7 * 4];
        } work;
    } board;
    struct {
        UBYTE well[PRISM_WELL_H][PRISM_WELL_W], dirty[PRISM_WELL_H];
        UBYTE piece, next_piece, offsets[PRISM_MINOS], bag[PRISM_SHAPES], bag_index, seed;
        int8_t px, py, landing;
        UWORD score, lines, line_goal, fall_ticks;
        UBYTE speed, clear_hold;
    } blocks;
    struct {
        /* One sentinel cell on each side of the 9x9 field. The queue doubles
           as the candidate list during generation, before the first reveal. */
        UBYTE field[11 * 11], queue[9 * 9];
        UBYTE cursor, goal, safe, hold, outcome;
    } mines;
    struct {
        UWORD seed, goal, distance;
        UBYTE last_gate, gate, next_gate, gate_meters;
        UBYTE lane, tracks[2], ticks, tucked, hold, outcome;
        UBYTE drawn[13][14];
    } ski;
} prism_render_t;

extern prism_render_t prism_render;
#endif
