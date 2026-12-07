#ifndef PRISM_RENDER_H
#define PRISM_RENDER_H

#include <gb/gb.h>

#define PRISM_WELL_W 10
#define PRISM_WELL_H 16
#define PRISM_MINOS 4
#define PRISM_SHAPES 7
#define PRISM_CELLS_COLUMNS 8
#define PRISM_CELLS_DEPTH 12
#define PRISM_MAHJONG_WIDE 6
#define PRISM_MAHJONG_DEEP 4
#define PRISM_SKIERS 3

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
        UBYTE speed, clear_hold, flash, over, lock, lock_moves;
        UWORD full;
    } blocks;
    struct {
        /* One sentinel cell on each side of the 9x9 field. The queue doubles
           as the candidate list during generation, before the first reveal. */
        UBYTE field[11 * 11], queue[9 * 9];
        UBYTE cursor, goal, safe, hold, outcome, shield, boom, note;
    } mines;
    struct {
        UWORD seed, goal, distance;
        /* The passed row, the next row to cross and the one after it. */
        UBYTE trees[3], flags[3], ramps[3];
        UBYTE rows, gate_meters, run, run_gap, streak, spawn;
        UBYTE lane, rider_x, tracks[2], ticks, tucked, hold, outcome;
        /* Air and recovery count course ticks, three to a meter. */
        UBYTE air, air_len, ramp_air, recover;
        UBYTE trick, trick_frames, trick_bonus, message, hint;
        struct { int16_t y; UBYTE x, base, target, speed, kind, phase; } skiers[PRISM_SKIERS];
        UBYTE sprite_tiles[11];
        /* A checksum of each course row's tiles and colors as last drawn. */
        UWORD drawn[13];
    } ski;
    struct {
        /* Each column holds at most eleven cards: four dealt, then 7 to A. */
        UBYTE stack[PRISM_CELLS_COLUMNS][PRISM_CELLS_DEPTH];
        UBYTE height[PRISM_CELLS_COLUMNS], free[4], home[4];
        UBYTE row, col, pick, goal, sent, outcome, hold, shown, auto_wait;
        UWORD frames;
        /* The deal, then one column's tiles or colors while drawing. The
           stack has little room to spare, so the minigames keep work here. */
        UBYTE scratch[32];
    } cells;
    struct {
        /* Faces by layer and place; heights say which layers still stand. */
        UBYTE face[3][PRISM_MAHJONG_WIDE * PRISM_MAHJONG_DEEP];
        UBYTE height[PRISM_MAHJONG_WIDE * PRISM_MAHJONG_DEEP];
        UBYTE ids[9][4], palettes[9];
        UBYTE cursor, pick, goal, pairs, outcome, hold, shown, note;
        UBYTE flash, flash_a, flash_b, hint, hint_a, hint_b;
        UWORD frames, seed;
        /* Layout work: heights built so far and the pairs to lay. */
        UBYTE built[PRISM_MAHJONG_WIDE * PRISM_MAHJONG_DEEP], kinds[18];
    } mahjong;
} prism_render_t;

extern prism_render_t prism_render;
#endif
