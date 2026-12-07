#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_blocks.h"
#include "prism_sound.h"
#include "prism_render.h"
#include "prism_face.h"
#include "prism_save.h"
#include "prism_transition.h"

#define blocks prism_render.blocks
#define MINO_AT(x,y) ((y) * 4 + (x))

enum { I_BAR, O_BOX, T_FORK, J_HOOK, L_HOOK, S_BEND, Z_BEND, SHAPES };
enum { BLANK, GRID, GHOST, FIXED, FALLING, LEFT_WALL, RIGHT_WALL, SILL, FLASH, FONT };
enum { LOCKED_ROW_FRAMES = 20, CLEARED_WELL_FRAMES = 55, FLASH_FRAMES = 16,
       LOCK_FRAMES = 30, LOCK_RESETS = 8, OVER_FRAMES = 64 };

static const UBYTE shapes[SHAPES][PRISM_MINOS] = {
    { MINO_AT(0,1), MINO_AT(1,1), MINO_AT(2,1), MINO_AT(3,1) },
    { MINO_AT(1,0), MINO_AT(2,0), MINO_AT(1,1), MINO_AT(2,1) },
    { MINO_AT(1,0), MINO_AT(0,1), MINO_AT(1,1), MINO_AT(2,1) },
    { MINO_AT(0,0), MINO_AT(0,1), MINO_AT(1,1), MINO_AT(2,1) },
    { MINO_AT(2,0), MINO_AT(0,1), MINO_AT(1,1), MINO_AT(2,1) },
    { MINO_AT(1,0), MINO_AT(2,0), MINO_AT(0,1), MINO_AT(1,1) },
    { MINO_AT(0,0), MINO_AT(1,0), MINO_AT(1,1), MINO_AT(2,1) }
};

/* Bevels distinguish the live piece from the locked glass. Open brackets
   mark its projected landing, including on the monochrome display. */
static const UBYTE tile_art[][16] = {
    { 0 },
    { 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 1,0 },
    { 0,0, 0,0x66, 0,0x42, 0,0, 0,0, 0,0x42, 0,0x66, 0,0 },
    { 0,0, 0x78,0x7e, 0x40,0x7c, 0x40,0x7c, 0x40,0x7c, 0x40,0x7c, 0x7e,0, 0,0 },
    { 0,0, 0x7e,0x7e, 0x62,0x7e, 0x42,0x7e, 0x42,0x7e, 0x42,0x7e, 0x7e,0x7e, 0,0 },
    { 3,2, 3,2, 3,2, 3,2, 3,2, 3,2, 3,2, 3,2 },
    { 0xc0,0x40, 0xc0,0x40, 0xc0,0x40, 0xc0,0x40,
      0xc0,0x40, 0xc0,0x40, 0xc0,0x40, 0xc0,0x40 },
    { 0xff,0xff, 0xff,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0 },
    /* A finished row flashes in light before it is taken away. */
    { 0,0, 0x7e,0x7e, 0x7e,0x7e, 0x7e,0x7e, 0x7e,0x7e, 0x7e,0x7e, 0x7e,0x7e, 0,0 }
};

/* Face colors drawn from their respective Sudoku displays. */
static const UWORD glass[PRISM_VISION_COUNT][SHAPES] = {
    { RGB(7,26,27), RGB(31,25,9), RGB(21,15,29), RGB(12,18,30), RGB(31,20,9), RGB(6,24,16), RGB(30,12,12) },
    { RGB(21,29,31), RGB(31,23,1), RGB(19,21,31), RGB(1,15,29), RGB(21,15,5), RGB(19,27,21), RGB(31,29,17) },
    { RGB(19,31,31), RGB(25,19,5), RGB(25,23,31), RGB(7,17,31), RGB(23,13,7), RGB(19,25,19), RGB(31,29,17) },
    { RGB(15,31,31), RGB(31,29,21), RGB(19,13,21), RGB(13,15,19), RGB(29,21,19), RGB(5,21,11), RGB(29,9,9) },
    { RGB(24,24,24), RGB(28,28,28), RGB(20,20,20), RGB(25,25,25), RGB(22,22,22), RGB(27,27,27), RGB(19,19,19) }
};

static void shuffle(UBYTE keep) {
    for (UBYTE i = 0; i < SHAPES; ++i) blocks.bag[i] = i;
    for (UBYTE i = SHAPES - 1; i > keep; --i) {
        blocks.seed = (UBYTE)(blocks.seed * 17u + 33u);
        UBYTE j = keep + blocks.seed % (i - keep + 1u);
        UBYTE tmp = blocks.bag[i];
        blocks.bag[i] = blocks.bag[j];
        blocks.bag[j] = tmp;
    }
    blocks.bag_index = 0;
}

static UBYTE take_piece(void) {
    if (blocks.bag_index == SHAPES) shuffle(0);
    return blocks.bag[blocks.bag_index++];
}

static UBYTE fits(const UBYTE *shape, int8_t x, int8_t y) {
    for (UBYTE i = 0; i < PRISM_MINOS; ++i) {
        UBYTE col = x + (shape[i] & 3u), row = y + (shape[i] >> 2);
        if (col >= PRISM_WELL_W || row >= PRISM_WELL_H || blocks.well[row][col]) return 0;
    }
    return 1;
}

static void mark_rows(int8_t y) {
    for (UBYTE i = 0; i < PRISM_MINOS; ++i) blocks.dirty[y + (blocks.offsets[i] >> 2)] = 1;
}

static void overlay(UBYTE row, UBYTE *tiles, UBYTE *colors, int8_t y, UBYTE tile, UBYTE palette) {
    for (UBYTE i = 0; i < PRISM_MINOS; ++i) {
        if (y + (blocks.offsets[i] >> 2) == row) {
            UBYTE x = blocks.px + (blocks.offsets[i] & 3u);
            tiles[x] = tile;
            colors[x] = palette;
        }
    }
}

static void draw_well(UBYTE live_piece) {
    UBYTE tiles[PRISM_WELL_W], colors[PRISM_WELL_W];
    if (live_piece) {
        blocks.landing = blocks.py;
        while (fits(blocks.offsets, blocks.px, blocks.landing + 1)) ++blocks.landing;
        mark_rows(blocks.py);
        mark_rows(blocks.landing);
    }
    for (UBYTE y = 0; y < PRISM_WELL_H; ++y) {
        if (!blocks.dirty[y]) continue;
        for (UBYTE x = 0; x < PRISM_WELL_W; ++x) {
            colors[x] = blocks.well[y][x];
            tiles[x] = colors[x] ? FIXED : GRID;
        }
        if (live_piece) {
            overlay(y, tiles, colors, blocks.landing, GHOST, 0);
            overlay(y, tiles, colors, blocks.py, FALLING, blocks.piece + 1u);
        }
        VBK_REG = 1;
        set_bkg_tiles(1, y + 1u, PRISM_WELL_W, 1, colors);
        VBK_REG = 0;
        set_bkg_tiles(1, y + 1u, PRISM_WELL_W, 1, tiles);
        blocks.dirty[y] = 0;
    }
}

static UBYTE glyph(char c) {
    if (c >= 'A' && c <= 'Z') return FONT + 11 + c - 'A';
    if (c >= '0' && c <= '9') return FONT + 1 + c - '0';
    if (c == '/') return FONT + 37;
    if (c == '<') return FONT + 38;
    if (c == '>') return FONT + 39;
    return BLANK;
}

static void write_text(UBYTE x, UBYTE y, const char *text) {
    UBYTE ids[10], n = 0;
    while (*text) ids[n++] = glyph(*text++);
    set_bkg_tiles(x, y, n, 1, ids);
}

static void write_number(UBYTE y, UWORD value) {
    UBYTE ids[5], i = 5;
    do {
        ids[--i] = FONT + 1u + value % 10u;
        value /= 10u;
    } while (value);
    set_bkg_tiles(12, y, 5u - i, 1, ids + i);
}

/* LINES shows progress as cleared/goal on one row. */
static void write_progress(void) {
    UBYTE ids[12], n = 0, i;
    UWORD values[2];
    values[0] = blocks.lines;
    values[1] = blocks.line_goal;
    for (UBYTE v = 0; v < 2; ++v) {
        UBYTE digits[5], d = 0;
        UWORD value = values[v];
        do {
            digits[d++] = FONT + 1u + value % 10u;
            value /= 10u;
        } while (value);
        while (d) ids[n++] = digits[--d];
        if (!v) ids[n++] = FONT + 37u;
    }
    for (i = n; i < 8u; ++i) ids[i] = BLANK;
    set_bkg_tiles(12, 4, 8, 1, ids);
}

static void draw_next(void) {
    UBYTE tile[8] = { 0 };
    const UBYTE *shape = shapes[blocks.next_piece];
    for (UBYTE i = 0; i < PRISM_MINOS; ++i) tile[shape[i]] = FALLING;
    VBK_REG = 1;
    fill_bkg_rect(13, 10, 4, 2, blocks.next_piece + 1u);
    VBK_REG = 0;
    set_bkg_tiles(13, 10, 4, 2, tile);
}

static UBYTE spawn(void) {
    blocks.piece = blocks.next_piece;
    blocks.next_piece = take_piece();
    memcpy(blocks.offsets, shapes[blocks.piece], PRISM_MINOS);
    blocks.px = 3;
    blocks.py = 0;
    blocks.fall_ticks = 0;
    return fits(blocks.offsets, blocks.px, blocks.py);
}

/* Rows the last lock finished, as bits from the top. */
static UWORD full_rows(void) {
    UWORD rows = 0;
    for (UBYTE y = 0; y < PRISM_WELL_H; ++y) {
        UBYTE x = 0;
        while (x < PRISM_WELL_W && blocks.well[y][x]) ++x;
        if (x == PRISM_WELL_W) rows |= 1u << y;
    }
    return rows;
}

/* Finished rows blink between light and the empty well. */
static void draw_flash(UBYTE lit) {
    UBYTE tiles[PRISM_WELL_W], colors[PRISM_WELL_W];
    for (UBYTE y = 0; y < PRISM_WELL_H; ++y) {
        if (!(blocks.full & (1u << y))) continue;
        for (UBYTE x = 0; x < PRISM_WELL_W; ++x) {
            colors[x] = 0;
            tiles[x] = lit ? FLASH : GRID;
        }
        VBK_REG = 1;
        set_bkg_tiles(1, y + 1u, PRISM_WELL_W, 1, colors);
        VBK_REG = 0;
        set_bkg_tiles(1, y + 1u, PRISM_WELL_W, 1, tiles);
    }
}

/* Compact toward the floor in one pass so adjacent completed lines all clear. */
static UBYTE clear_lines(void) {
    int8_t dest = PRISM_WELL_H - 1;
    for (int8_t y = PRISM_WELL_H - 1; y >= 0; --y) {
        UBYTE x = 0;
        while (x < PRISM_WELL_W && blocks.well[y][x]) ++x;
        if (x == PRISM_WELL_W) continue;
        if (dest != y) memcpy(blocks.well[dest], blocks.well[y], PRISM_WELL_W);
        --dest;
    }
    UBYTE count = dest + 1;
    while (dest >= 0) memset(blocks.well[dest--], 0, PRISM_WELL_W);
    return count;
}

static UWORD add_saturated(UWORD total, UWORD amount) {
    return amount > 65535u - total ? 65535u : total + amount;
}

UWORD prism_block_line_goal(UWORD cleared, UBYTE unready_boxes) BANKED {
    return add_saturated(cleared, unready_boxes);
}

/* The next piece enters, or the stack has reached the top. */
static UBYTE next_piece(void) {
    if (!spawn()) {
        /* The well greys out from the floor up before the run ends. */
        prism_sfx(PRISM_SFX_CRASH);
        prism_shake(24, BLANK);
        fill_bkg_rect(12, 9, 8, 4, BLANK);
        write_text(12, 9, "TOPPED");
        write_text(12, 10, "OUT");
        blocks.over = OVER_FRAMES;
        return PRISM_BLOCKS_PLAYING;
    }
    draw_next();
    memset(blocks.dirty, 1, sizeof(blocks.dirty));
    draw_well(1);
    return PRISM_BLOCKS_PLAYING;
}

static UBYTE lock_piece(void) {
    static const UWORD bonus[] = { 0, 100, 250, 450, 700 };
    blocks.lock = blocks.lock_moves = 0;
    for (UBYTE i = 0; i < PRISM_MINOS; ++i)
        blocks.well[blocks.py + (blocks.offsets[i] >> 2)][blocks.px + (blocks.offsets[i] & 3u)] = blocks.piece + 1u;
    mark_rows(blocks.py);
    draw_well(0);
    blocks.full = full_rows();
    if (blocks.full) draw_flash(1);
    UBYTE lines = clear_lines();
    blocks.score = add_saturated(blocks.score, 5u + bonus[lines]);
    write_number(7, blocks.score);
    prism_sfx(lines ? PRISM_SFX_SCORE : PRISM_SFX_KNOCK);
    if (lines) {
        blocks.lines = add_saturated(blocks.lines, lines);
        write_progress();
        if (blocks.lines >= blocks.line_goal) {
            blocks.clear_hold = LOCKED_ROW_FRAMES + CLEARED_WELL_FRAMES;
            fill_bkg_rect(12, 9, 8, 8, BLANK);
            write_text(12, 9, "CLEARED");
            return PRISM_BLOCKS_GOAL_MET;
        }
        /* The well in RAM is already compacted; the LCD keeps the flash
           until it ends. */
        blocks.flash = FLASH_FRAMES;
        return PRISM_BLOCKS_PLAYING;
    }
    return next_piece();
}

/* Sideways kicks first; failing those, a piece resting on the stack may
   step up one row to turn. */
static UBYTE turn(UBYTE counterclockwise) {
    static const int8_t kicks[] = { 0, -1, 1, -2, 2 };
    UBYTE rotated[PRISM_MINOS], limit = blocks.piece == I_BAR ? 3 : 2;
    if (blocks.piece == O_BOX) return 0;
    for (UBYTE i = 0; i < PRISM_MINOS; ++i) {
        UBYTE x = blocks.offsets[i] & 3u, y = blocks.offsets[i] >> 2;
        rotated[i] = counterclockwise ? MINO_AT(y, limit - x) : MINO_AT(limit - y, x);
    }
    for (int8_t lift = 0; lift < 2 && lift <= blocks.py; ++lift) {
        for (UBYTE k = 0; k < sizeof(kicks); ++k) {
            int8_t x = blocks.px + kicks[k];
            if (fits(rotated, x, blocks.py - lift)) {
                memcpy(blocks.offsets, rotated, PRISM_MINOS);
                blocks.px = x;
                blocks.py -= lift;
                prism_sfx(PRISM_SFX_NOTE);
                return 1;
            }
        }
    }
    return 0;
}

static void set_palettes(UBYTE vision) {
    UWORD *ramp = (UWORD *)BkgPalette;
    UBYTE gray = vision == PRISM_VISION_GRAYSCALE;
    UWORD ink = gray ? RGB(1,1,1) : RGB(2,3,5);
    for (UBYTE i = 0; i <= SHAPES; ++i, ramp += 4) {
        ramp[0] = ink;
        ramp[1] = gray ? RGB(7,7,7) : RGB(5,7,10);
        ramp[2] = !i ? (gray ? RGB(18,18,18) : RGB(11,17,20)) : glass[vision][i - 1u];
        ramp[3] = gray ? RGB(30,30,30) : RGB(31,30,27);
    }
}

void prism_blocks_open(UWORD cleared, UBYTE vision, UBYTE unready_boxes) BANKED {
    UBYTE tier = cleared >= 9 ? 9 : (UBYTE)cleared;
    blocks.line_goal = prism_block_line_goal(cleared, unready_boxes);
    /* Frames per row: 52 at first, down to 16 after nine clears (it used
       to reach 7, faster than most players can place pieces). */
    blocks.speed = 52u - 4u * tier;
    blocks.score = blocks.lines = 0;
    blocks.clear_hold = blocks.flash = blocks.over = blocks.lock = blocks.lock_moves = 0;
    blocks.full = 0;
    blocks.seed = DIV_REG ^ (UBYTE)cleared;
    shuffle(2); /* Two opening pieces match the teaching rows. */
    blocks.next_piece = take_piece();

    memset(blocks.well, 0, sizeof(blocks.well));
    for (UBYTE x = 0; x < PRISM_WELL_W; ++x) {
        UBYTE color = 1u + (x >> 1);
        if (x < 3 || x > 6) blocks.well[PRISM_WELL_H - 1u - !!cleared][x] = color;
        if (cleared && (x < 4 || x > 5)) blocks.well[PRISM_WELL_H - 1u][x] = color;
    }
    spawn();
    prism_cover();
    set_palettes(vision < PRISM_VISION_COUNT ? vision : PRISM_VISION_ORIGINAL);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, 0);
    VBK_REG = 0;
    set_bkg_data(0, FONT, &tile_art[0][0]);
    set_bkg_data(FONT, sizeof(small_glyphs) / 16, small_glyphs);
    fill_bkg_rect(0, 0, 20, 18, BLANK);
    fill_bkg_rect(0, 1, 1, PRISM_WELL_H, LEFT_WALL);
    fill_bkg_rect(11, 1, 1, PRISM_WELL_H, RIGHT_WALL);
    fill_bkg_rect(0, 17, 12, 1, SILL);
    write_text(1, 0, "BLOCK RUN");
    write_text(12, 0, "ROUND");
    write_text(12, 3, "LINES");
    write_text(12, 6, "SCORE");
    write_text(12, 9, "NEXT");
    write_text(12, 13, "<> MOVE");
    write_text(12, 14, "A/B TURN");
    write_text(12, 15, "DN SOFT");
    write_text(12, 16, "UP DROP");
    write_number(1, cleared == 65535u ? cleared : cleared + 1u);
    write_progress();
    write_number(7, blocks.score);
    draw_next();
    memset(blocks.dirty, 1, sizeof(blocks.dirty));
    draw_well(1);
}

UBYTE prism_blocks_tick(UBYTE held, UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    if (blocks.clear_hold) {
        UBYTE remaining = ticks >= blocks.clear_hold ? 0 : blocks.clear_hold - ticks;
        if (!remaining) return PRISM_BLOCKS_CLEARED;
        /* The LCD still shows the locked row. The well in RAM already holds
           the compacted rows; reveal them while the earned score stays up. */
        if (blocks.clear_hold > CLEARED_WELL_FRAMES && remaining <= CLEARED_WELL_FRAMES) {
            memset(blocks.dirty, 1, sizeof(blocks.dirty));
            draw_well(0);
        }
        else if (remaining > CLEARED_WELL_FRAMES) draw_flash(((remaining >> 2) & 1u) == 0);
        blocks.clear_hold = remaining;
        return PRISM_BLOCKS_PLAYING;
    }
    if (blocks.over) {
        if (ticks >= blocks.over) return PRISM_BLOCKS_TOPPED_OUT;
        blocks.over -= (UBYTE)ticks;
        /* One row a frame or so turns to plain glass, floor first. */
        UBYTE rows = (UBYTE)((OVER_FRAMES - blocks.over) >> 2);
        if (rows > PRISM_WELL_H) rows = PRISM_WELL_H;
        for (UBYTE y = PRISM_WELL_H - rows; y < PRISM_WELL_H; ++y) {
            UBYTE colors[PRISM_WELL_W];
            memset(colors, 0, sizeof(colors));
            VBK_REG = 1;
            set_bkg_tiles(1, y + 1u, PRISM_WELL_W, 1, colors);
            VBK_REG = 0;
        }
        return PRISM_BLOCKS_PLAYING;
    }
    if (blocks.flash) {
        if (ticks < blocks.flash) {
            blocks.flash -= (UBYTE)ticks;
            draw_flash(((blocks.flash >> 2) & 1u) == 0);
            return PRISM_BLOCKS_PLAYING;
        }
        blocks.flash = 0;
        return next_piece();
    }
    UBYTE period = (held & J_DOWN) ? 3u : blocks.speed;
    /* Once the piece touches down this update is consumed. A long frame must
       not fast-forward through multiple unplayed pieces. */
    if (ticks > 1024u) ticks = 1024u;
    blocks.fall_ticks += ticks;
    if (pressed & J_DOWN) blocks.fall_ticks = period;
    if (!(pressed & (J_A | J_B | J_UP)) && !(dir & (J_LEFT | J_RIGHT)) && blocks.fall_ticks < period
        && fits(blocks.offsets, blocks.px, blocks.py + 1))
        return PRISM_BLOCKS_PLAYING;

    mark_rows(blocks.py);
    mark_rows(blocks.landing);
    UBYTE shifted = 0;
    if (pressed & (J_A | J_B)) shifted = turn(pressed & J_B);
    if ((dir & J_LEFT) && fits(blocks.offsets, blocks.px - 1, blocks.py)) { --blocks.px; shifted = 1; }
    else if ((dir & J_RIGHT) && fits(blocks.offsets, blocks.px + 1, blocks.py)) { ++blocks.px; shifted = 1; }

    if (pressed & J_UP) {
        while (fits(blocks.offsets, blocks.px, blocks.py + 1)) ++blocks.py;
        return lock_piece();
    }
    /* A landed piece waits half a second before it locks, so it can still
       slide or turn into place. Each move restarts the wait, a few times. */
    if (!fits(blocks.offsets, blocks.px, blocks.py + 1)) {
        if (shifted && blocks.lock_moves < LOCK_RESETS) { ++blocks.lock_moves; blocks.lock = 0; }
        blocks.lock += (UBYTE)(ticks > LOCK_FRAMES ? LOCK_FRAMES : ticks);
        if (blocks.lock >= LOCK_FRAMES) return lock_piece();
        blocks.fall_ticks = 0;
    } else {
        blocks.lock = 0;
        while (blocks.fall_ticks >= period) {
            blocks.fall_ticks -= period;
            if (!fits(blocks.offsets, blocks.px, blocks.py + 1)) break;
            ++blocks.py;
        }
    }
    draw_well(1);
    return PRISM_BLOCKS_PLAYING;
}
