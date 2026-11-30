#pragma bank 255

#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_board.h"
#include "prism_effects.h"
#include "prism_match.h"
#include "prism_render.h"

/* Bank 1 holds the box highlights (0–35), cached scorched corners
   (36–135), scorched cursor corners (136–137) and the icons (160–179). */
enum { FUSE_A = 2, FUSE_B, FLAME_H, FLAME_V, FLARE, SWEEP = 8, LOCKED = 16 };
enum { SCORCH_TILE = 36, SCORCH_CURSOR = SCORCH_TILE + 20 * 5, ICON_TILE = 160, ASH_PALETTE = 7 };
static const UBYTE icons[] = {
    /* Lit fuse */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x07, 0x07, 0x08, 0x0f, 0x16,
    0x00, 0x00, 0x08, 0x48, 0x30, 0x30, 0x10, 0x94, 0x00, 0x80, 0x00, 0xc0, 0xc0, 0x20, 0xe0, 0x10,
    0x0f, 0x14, 0x1f, 0x20, 0x1f, 0x20, 0x0f, 0x10, 0x0f, 0x10, 0x00, 0x0f, 0x00, 0x07, 0x00, 0x00,
    0xe0, 0x10, 0xf0, 0x08, 0xf0, 0x08, 0xe0, 0x10, 0xc0, 0x30, 0x00, 0xe0, 0x00, 0x80, 0x00, 0x00,
    /* Spark */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x07, 0x07, 0x08, 0x0f, 0x16,
    0x00, 0x08, 0x08, 0x49, 0x3c, 0x3c, 0x10, 0x94, 0x00, 0x90, 0x00, 0xc0, 0xc0, 0x20, 0xe0, 0x10,
    0x0f, 0x14, 0x1f, 0x20, 0x1f, 0x20, 0x0f, 0x10, 0x0f, 0x10, 0x00, 0x0f, 0x00, 0x07, 0x00, 0x00,
    0xe0, 0x10, 0xf0, 0x08, 0xf0, 0x08, 0xe0, 0x10, 0xc0, 0x30, 0x00, 0xe0, 0x00, 0x80, 0x00, 0x00,
    /* Horizontal blast */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x30, 0x10, 0x69, 0x30, 0xcf, 0xff, 0x70,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0xc2, 0xc0, 0x26, 0xe2, 0x1d, 0xff, 0xf0,
    0xff, 0xef, 0xc3, 0x3c, 0x00, 0xc3, 0x00, 0x81, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xff, 0x0f, 0x8f, 0x70, 0x80, 0x4f, 0x00, 0x86, 0x00, 0x82, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    /* Vertical blast */
    0x01, 0x02, 0x01, 0x07, 0x03, 0x0d, 0x07, 0x19, 0x01, 0x06, 0x01, 0x02, 0x01, 0x02, 0x01, 0x06,
    0xc0, 0xb0, 0xc0, 0xa0, 0x80, 0xc0, 0x80, 0x40, 0x80, 0xc0, 0x80, 0xc0, 0xc0, 0xa0, 0xc0, 0xb0,
    0x07, 0x09, 0x07, 0x19, 0x03, 0x05, 0x01, 0x03, 0x01, 0x02, 0x01, 0x06, 0x03, 0x0c, 0x01, 0x02,
    0xe0, 0x18, 0x80, 0x60, 0x80, 0x40, 0x80, 0x40, 0xc0, 0xa0, 0xc0, 0xb0, 0xc0, 0xb8, 0xc0, 0xa0,
    /* Blast center */
    0x01, 0x02, 0x01, 0x07, 0x03, 0x0d, 0x07, 0x19, 0x01, 0x36, 0x10, 0x6b, 0x30, 0xcf, 0xff, 0x70,
    0xc0, 0xb0, 0xc0, 0xa0, 0x80, 0xc0, 0x80, 0x40, 0x00, 0xc2, 0xc0, 0x26, 0xe2, 0x1d, 0xff, 0xf0,
    0xff, 0xef, 0xc3, 0x3c, 0x00, 0xc7, 0x00, 0x83, 0x01, 0x02, 0x01, 0x06, 0x03, 0x0c, 0x01, 0x02,
    0xff, 0x0f, 0x8f, 0x70, 0x80, 0x4f, 0x00, 0xc6, 0x40, 0xa2, 0xc0, 0xb0, 0xc0, 0xb8, 0xc0, 0xa0,
};

void prism_effects_open(void) BANKED {
    static const UWORD ash[4] = { RGB(3,3,3), RGB(14,14,14), RGB(18,18,18), RGB(28,28,28) };
    memcpy(&((UWORD *)BkgPalette)[4 * ASH_PALETTE], ash, sizeof(ash));
    VBK_REG = 1;
    set_bkg_data(ICON_TILE, sizeof(icons) / 16, icons);
    VBK_REG = 0;
}

static void wave_cell(UBYTE cell, UBYTE direction) {
    UBYTE previous = prism_match_desired[cell];
    if (previous == FLARE || (previous == FLAME_H && direction == FLAME_V) ||
        (previous == FLAME_V && direction == FLAME_H)) direction = FLARE;
    prism_match_desired[cell] = direction;
}

static void blast(UBYTE cell, UBYTE phase) {
    UBYTE x = cell % 9, y = cell / 9;
    /* Leave the previous two cells alight behind each advancing front. */
    for (UBYTE age = 0; age < 3 && age <= phase; ++age) {
        UBYTE d = phase - age;
        if (!d) wave_cell(cell, FLARE);
        else {
            if (d <= x) wave_cell(cell - d, FLAME_H);
            if (x + d < 9) wave_cell(cell + d, FLAME_H);
            if (d <= y) wave_cell(cell - 9 * d, FLAME_V);
            if (y + d < 9) wave_cell(cell + 9 * d, FLAME_V);
        }
    }
}

UBYTE prism_effects_plan(void) BANKED {
    static const UBYTE perimeter[] = {0,1,2,11,20,19,18,9};
    UBYTE any = 0;
    memset(prism_match_desired, 0, 81);
    for (UBYTE i = 0; i < 9; ++i) {
        if (prism_match_rows[i]) { memset(prism_match_desired + i * 9, LOCKED, 9); any = 1; }
        if (prism_match_cols[i]) {
            for (UBYTE j = i; j < 81; j += 9) prism_match_desired[j] = LOCKED;
            any = 1;
        }
    }
    for (UBYTE box = 0; box < 9; ++box) {
        UBYTE ticks = prism_match_sweep[box];
        if (!ticks) continue;
        UBYTE step = ((PRISM_MATCH_SWEEP - ticks) / PRISM_SWEEP_STEP_FRAMES) % PRISM_SWEEP_STEPS;
        UBYTE cell = (box / 3) * 27 + (box % 3) * 3 + perimeter[step];
        prism_match_desired[cell] |= SWEEP + step;
        any = 1;
    }
    for (UBYTE i = 0; i < PRISM_MATCH_BOMBS; ++i) {
        prism_match_bomb_t *bomb = &prism_match_bombs[i];
        if (!bomb->ticks) continue;
        any = 1;
        if (bomb->ticks <= PRISM_MATCH_WAVE) {
            UBYTE elapsed = PRISM_MATCH_WAVE - bomb->ticks;
            blast(bomb->cell, elapsed >> 1);
        }
    }
    /* A second fuse at the same coordinate stays visible through an older
       blast. Both timers still run independently. */
    for (UBYTE i = 0; i < PRISM_MATCH_BOMBS; ++i) {
        prism_match_bomb_t *bomb = &prism_match_bombs[i];
        if (bomb->ticks > PRISM_MATCH_WAVE)
            prism_match_desired[bomb->cell] = FUSE_A + ((bomb->ticks >> 3) & 1);
    }
    return any;
}

#define board prism_render.board

/* Hairline cracks branch in from the upper left and expose a chipped rim
   at the lower right. Keep black lettering, box dividers and white cursor
   brackets untouched. Word tiles reserve more space for their lettering. */
static void scorch_corner(UBYTE source, UBYTE destination, UBYTE corner) {
    static const UBYTE cracks[2][8] = {
        {0x30,0x18,0x2c,0x60,0x40,0x80,0x00,0x00},
        {0x00,0x00,0x04,0x02,0x12,0x0d,0x06,0x00}
    };
    static const UBYTE chips[2][8] = {
        {0x00,0x20,0x10,0x80,0x20,0x40,0x00,0x00},
        {0x00,0x00,0x00,0x04,0x01,0x10,0x08,0x00}
    };
    UBYTE *pixels = board.work.draw.cursor_tile;
    get_bkg_data(source, 1, pixels);
    for (UBYTE y = 0; y < 8; ++y) {
        UBYTE *row = pixels + y * 2;
        UBYTE surface = row[0] ^ row[1];
        if (!board.active_tiles) {
            if (!corner && y >= 2) surface &= 0x80;
            if (corner && y < 5) surface &= 0x07;
        }
        UBYTE ink = surface & cracks[corner][y];
        UBYTE light = surface & chips[corner][y];
        row[0] = (row[0] & ~ink) | light;
        row[1] = (row[1] & ~ink) | light;
    }
    VBK_REG = 1;
    set_bkg_data(destination, 1, pixels);
    VBK_REG = 0;
}

/* The first wave has only a few frames to cross the board. Precompute the
   damaged faces once, so detonation only updates the visible tilemap. */
void prism_effects_cache_face(UBYTE face, const UBYTE *corners) BANKED {
    UBYTE first = SCORCH_TILE + face * 5;
    scorch_corner(corners[0], first, 0);
    for (UBYTE i = 1; i < 5; ++i) scorch_corner(corners[i], first + i, 1);
}

static void highlight(UBYTE x, UBYTE y, UBYTE step, const UBYTE *attrs) {
    UBYTE first = ((y / 3) * 3 + x / 3) * 4;
    UBYTE *pixels = board.work.draw.cursor_tile;
    for (UBYTE tile = 0; tile < 4; ++tile) {
        VBK_REG = (attrs[tile] & 8) != 0;
        get_bkg_data(board.prepared_ids[tile], 1, pixels);
        UBYTE left = (step == 0 || step >= 6) && !(tile & 1);
        UBYTE right = step >= 2 && step <= 4 && (tile & 1);
        for (UBYTE line = 0; line < 8; ++line) {
            UBYTE top = step <= 2 && tile < 2 && line < 3;
            UBYTE bottom = step >= 4 && step <= 6 && tile >= 2 && line >= 5;
            UBYTE bright = (left ? 0xc0 : 0) | (right ? 0x03 : 0);
            UBYTE mask = (left ? 0xe0 : 0) | (right ? 0x07 : 0);
            if (top || bottom) {
                mask = 0xff;
                if ((top && line < 2) || (bottom && line > 5)) bright = 0xff;
            }
            pixels[line * 2] = (pixels[line * 2] & ~mask) | bright;
            pixels[line * 2 + 1] = (pixels[line * 2 + 1] & ~mask) | bright;
        }
        VBK_REG = 1;
        board.prepared_ids[tile] = first + tile;
        set_bkg_data(first + tile, 1, pixels);
        VBK_REG = 0;
    }
}

void prism_effects_write(UBYTE x, UBYTE y, UBYTE state, UBYTE gutters, UBYTE effect) BANKED {
    UBYTE attrs[4];
    if (effect & LOCKED) {
        if (state & PRISM_BOARD_CURSOR) {
            scorch_corner(board.prepared_ids[0], SCORCH_CURSOR, 0);
            scorch_corner(board.prepared_ids[3], SCORCH_CURSOR + 1u, 1);
            board.prepared_ids[0] = SCORCH_CURSOR;
            board.prepared_ids[3] = SCORCH_CURSOR + 1u;
        } else {
            UBYTE first = SCORCH_TILE + state * 5;
            board.prepared_ids[0] = first;
            board.prepared_ids[3] = first + 1 + gutters;
        }
        memset(attrs, ASH_PALETTE, 4);
        attrs[0] = attrs[3] = ASH_PALETTE | 8;
        effect &= ~LOCKED;
    } else memset(attrs, board.prepared_palette, 4);
    if (effect >= SWEEP) {
        highlight(x, y, effect - SWEEP, attrs);
        memset(attrs, attrs[0] | 8, 4);
    } else if (effect) {
        UBYTE start = ICON_TILE + (effect - FUSE_A) * 4;
        for (UBYTE i = 0; i < 4; ++i) board.prepared_ids[i] = start + i;
        /* Use the warm swatch from the player's chosen board palette. */
        memset(attrs, 1 | 8, 4);
    }
    VBK_REG = 1;
    set_bkg_tiles(x * 2, y * 2, 2, 2, attrs);
    VBK_REG = 0;
    set_bkg_tiles(x * 2, y * 2, 2, 2, board.prepared_ids);
}
