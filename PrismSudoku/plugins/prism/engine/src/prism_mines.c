#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_face.h"
#include "prism_mines.h"
#include "prism_sound.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_transition.h"

#define mines prism_render.mines

enum { SIDE = 9, STRIDE = 11, TOTAL_MINES = 10, RESULT_FRAMES = 75, NOTE_FRAMES = 100,
       NO_CELL = 0 };
enum { ADJACENT = 0x0f, BOMB = 0x10, OPEN = 0x20, FLAG = 0x40, WALL = 0x80 };
enum { COVER_FACE, FLAG_FACE, BOMB_FACE, WRONG_FACE, OPEN_FACE, FACE_COUNT = OPEN_FACE + 9 };
enum { BLANK_TILE, FIRST_FACE, RULE_TILE = FIRST_FACE + 2 * FACE_COUNT, FONT };
enum { FIELD_X = 2, FIELD_Y = 4 };

static const int8_t neighbors[8] = {
    -STRIDE - 1, -STRIDE, -STRIDE + 1, -1, 1, STRIDE - 1, STRIDE, STRIDE + 1
};

UBYTE prism_mine_goal(UBYTE boxes, UWORD cleared) BANKED {
    if (cleared >= 18) return 36;
    UBYTE goal = boxes * 3u + (UBYTE)cleared * 2u;
    return goal > 36 ? 36 : goal;
}

static UWORD next_random(UWORD *state) {
    UWORD x = *state;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    return *state = x;
}

static UBYTE corner_cell(UBYTE x, UBYTE y, UBYTE corner) {
    if (corner & 1) x = SIDE - 1 - x;
    if (corner & 2) y = SIDE - 1 - y;
    return (y + 1u) * STRIDE + x + 1u;
}

static void plant(UBYTE pos) {
    mines.field[pos] |= BOMB;
    for (UBYTE i = 0; i < 8; ++i) ++mines.field[pos + neighbors[i]];
}

/* Mark each square before enqueueing it, so each new safe square counts
   once, even where multiple blank regions touch the same numbered clue. */
static UBYTE reveal(UBYTE start) {
    UBYTE head = 0, tail = 1;
    mines.field[start] |= OPEN;
    mines.queue[0] = start;
    while (head < tail) {
        UBYTE pos = mines.queue[head++];
        if (mines.field[pos] & ADJACENT) continue;
        for (UBYTE i = 0; i < 8; ++i) {
            UBYTE near = pos + neighbors[i];
            if (mines.field[near] & (WALL | BOMB | OPEN | FLAG)) continue;
            mines.field[near] |= OPEN;
            mines.queue[tail++] = near;
        }
    }
    return tail;
}

static void make_field(UWORD seed) {
    if (!seed) seed = 0x9e37u;
    UBYTE corner = next_random(&seed) & 3u;
    UBYTE available = 0;
    memset(mines.field, WALL, sizeof(mines.field));
    for (UBYTE y = 0; y < SIDE; ++y) {
        for (UBYTE x = 0; x < SIDE; ++x) {
            UBYTE pos = corner_cell(x, y, corner);
            mines.field[pos] = 0;
            if (x >= 3 || y >= 3) mines.queue[available++] = pos;
        }
    }
    /* The two opening 1s each account for one mine, and the diagonal 2
       sees both. This proves the next diagonal square safe. The corner's
       natural cascade opens exactly four squares; it consumes no quota. */
    plant(corner_cell(2, next_random(&seed) & 1u, corner));
    plant(corner_cell(next_random(&seed) & 1u, 2, corner));
    for (UBYTE i = 2; i < TOTAL_MINES; ++i) {
        UBYTE pick = next_random(&seed) % available;
        plant(mines.queue[pick]);
        mines.queue[pick] = mines.queue[--available];
    }
    reveal(corner_cell(0, 0, corner));
    mines.cursor = corner_cell(2, 2, corner);
}

static const UBYTE icons[][16] = {
    {0x01,0xfe,0x7e,0x80,0x7e,0x80,0x7e,0x80,0x76,0x88,0x7e,0x80,0x7e,0x80,0x80,0x00},
    {0x01,0x00,0x01,0x1c,0x01,0x3c,0x01,0x3c,0x01,0x20,0x01,0x20,0x71,0x70,0xff,0x00},
    {0x11,0x10,0x55,0x54,0x01,0x38,0xd7,0xfe,0x01,0x38,0x55,0x54,0x11,0x10,0xff,0x00},
    /* A flag that was wrong, crossed out when the round is lost. */
    {0x01,0x00,0x45,0x44,0x29,0x28,0x11,0x10,0x29,0x28,0x45,0x44,0x01,0x00,0xff,0x00},
    {0x01,0x00,0x01,0x00,0x01,0x00,0x01,0x00,0x01,0x00,0x01,0x00,0x01,0x00,0xff,0x00}
};

static void load_tiles(void) {
    UBYTE tile[16] = {0};
    set_bkg_data(BLANK_TILE, 1, tile);
    tile[15] = 0xff;
    set_bkg_data(RULE_TILE, 1, tile);
    set_bkg_data(FONT, sizeof(small_glyphs) / 16u, small_glyphs);
    for (UBYTE face = 0; face < FACE_COUNT; ++face) {
        if (face <= OPEN_FACE) memcpy(tile, icons[face], 16);
        else {
            const UBYTE *digit = small_glyphs + 16u * (1u + face - OPEN_FACE);
            memcpy(tile, icons[OPEN_FACE], 16);
            for (UBYTE y = 0; y < 8; ++y) tile[2u * y + 1u] |= digit[2u * y];
        }
        set_bkg_data(FIRST_FACE + face, 1, tile);
        /* Four bright brackets, outside the glyph and bevel center. */
        tile[0] |= 0xc3; tile[1] |= 0xc3;
        tile[2] |= 0x81; tile[3] |= 0x81;
        tile[12] |= 0x81; tile[13] |= 0x81;
        tile[14] |= 0xc3; tile[15] |= 0xc3;
        set_bkg_data(FIRST_FACE + FACE_COUNT + face, 1, tile);
    }
}

/* Covered glass, flags/mines and numbered clues use independent silhouettes
   and contrast as well as color. The last preset is fully achromatic. */
static const UWORD accents[PRISM_VISION_COUNT][3] = {
    {RGB(10,23,25), RGB(30,19,8),  RGB(23,29,27)},
    {RGB(9,20,30),  RGB(31,25,7),  RGB(25,29,31)},
    {RGB(9,22,30),  RGB(31,27,10), RGB(27,29,31)},
    {RGB(8,23,20),  RGB(31,17,17), RGB(25,30,28)},
    {RGB(20,20,20), RGB(26,26,26), RGB(29,29,29)}
};

static void load_palettes(UBYTE vision) {
    UWORD *ramp = (UWORD *)BkgPalette;
    if (vision >= PRISM_VISION_COUNT) vision = PRISM_VISION_ORIGINAL;
    UBYTE gray = vision == PRISM_VISION_GRAYSCALE;
    for (UBYTE i = 0; i < 4; ++i, ramp += 4) {
        ramp[0] = gray ? RGB(2,2,2) : RGB(2,3,5);
        ramp[1] = gray ? RGB(11,11,11) : RGB(7,11,14);
        ramp[2] = accents[vision][i == 2 ? 1 : i == 3 ? 2 : 0];
        ramp[3] = gray ? RGB(31,31,31) : RGB(31,31,29);
    }
    /* The mine that ended the round burns on a light ground. */
    ramp[0] = gray ? RGB(31,31,31) : RGB(31,13,9);
    ramp[1] = gray ? RGB(16,16,16) : RGB(20,4,4);
    ramp[2] = gray ? RGB(8,8,8) : RGB(31,27,10);
    ramp[3] = RGB(2,3,5);
}

static UBYTE glyph(char c) {
    if (c >= 'A' && c <= 'Z') return FONT + 11 + c - 'A';
    if (c >= '0' && c <= '9') return FONT + 1 + c - '0';
    if (c == '/') return FONT + 37;
    if (c == '-') return FONT + 40;
    return BLANK_TILE;
}

static void text_at(UBYTE x, UBYTE y, const char *text) {
    UBYTE length = 0, tiles[18];
    while (*text) tiles[length++] = glyph(*text++);
    set_bkg_tiles(x, y, length, 1, tiles);
}

/* Mines not yet accounted for: ten, less the flags and any mine the
   shield showed. It never goes below zero. */
static void draw_left(void) {
    UBYTE known = 0;
    char count[3];
    for (UBYTE pos = STRIDE + 1u; pos < STRIDE * (SIDE + 1u); ++pos) {
        UBYTE cell = mines.field[pos];
        if ((cell & FLAG) || ((cell & (BOMB | OPEN)) == (BOMB | OPEN))) ++known;
    }
    known = known >= TOTAL_MINES ? 0 : TOTAL_MINES - known;
    count[0] = known >= 10 ? '1' : '0' + known;
    count[1] = known >= 10 ? '0' : ' ';
    count[2] = 0;
    text_at(13, 10, count);
}

static void controls(void) {
    fill_bkg_rect(2, 15, 17, 2, BLANK_TILE);
    text_at(2, 15, "A DIG   B FLAG");
    text_at(2, 16, "D-PAD MOVE");
}

static void note(const char *text) {
    fill_bkg_rect(2, 15, 17, 2, BLANK_TILE);
    text_at(2, 15, text);
    mines.note = NOTE_FRAMES;
}

static void draw_counter(void) {
    UBYTE n = 0;
    char count[6];
    if (mines.safe >= 10) count[n++] = '0' + mines.safe / 10u;
    count[n++] = '0' + mines.safe % 10u;
    count[n++] = '/';
    if (mines.goal >= 10) count[n++] = '0' + mines.goal / 10u;
    count[n++] = '0' + mines.goal % 10u;
    count[n] = 0;
    text_at(13, 6, count);
}

static UBYTE face_at(UBYTE pos) {
    UBYTE value = mines.field[pos];
    UBYTE lost = mines.outcome == PRISM_MINES_LOST;
    if ((value & FLAG) && !(value & BOMB) && lost) return WRONG_FACE;
    if (value & FLAG) return FLAG_FACE;
    if ((value & BOMB) && (lost || (value & OPEN))) return BOMB_FACE;
    return value & OPEN ? OPEN_FACE + (value & ADJACENT) : COVER_FACE;
}

static UBYTE tile_id(UBYTE pos, UBYTE face) {
    return FIRST_FACE + face + (pos == mines.cursor ? FACE_COUNT : 0);
}

static UBYTE face_palette(UBYTE pos, UBYTE face) {
    if (pos == mines.boom) return 4;
    if (face == COVER_FACE) return 1;
    if (face <= WRONG_FACE) return 2;
    return 3;
}

static void draw_field(void) {
    UBYTE tiles[SIDE], colors[SIDE];
    for (UBYTE y = 0; y < SIDE; ++y) {
        UBYTE pos = STRIDE * (y + 1u) + 1u;
        for (UBYTE x = 0; x < SIDE; ++x, ++pos) {
            UBYTE face = face_at(pos);
            tiles[x] = tile_id(pos, face);
            colors[x] = face_palette(pos, face);
        }
        VBK_REG = 1;
        set_bkg_tiles(FIELD_X, FIELD_Y + y, SIDE, 1, colors);
        VBK_REG = 0;
        set_bkg_tiles(FIELD_X, FIELD_Y + y, SIDE, 1, tiles);
    }
}

static void draw_cell(UBYTE pos) {
    UBYTE face = face_at(pos);
    UBYTE x = FIELD_X + pos % STRIDE - 1u, y = FIELD_Y + pos / STRIDE - 1u;
    UBYTE tile = tile_id(pos, face), color = face_palette(pos, face);
    VBK_REG = 1;
    set_bkg_tiles(x, y, 1, 1, &color);
    VBK_REG = 0;
    set_bkg_tiles(x, y, 1, 1, &tile);
}

void prism_mines_open(UBYTE goal, UBYTE vision, UWORD seed) BANKED {
    mines.safe = mines.hold = mines.note = 0;
    mines.boom = NO_CELL;
    mines.shield = 1;
    mines.goal = goal;
    mines.outcome = PRISM_MINES_PLAYING;
    make_field(seed);
    prism_cover();
    load_palettes(vision);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, 0);
    VBK_REG = 0;
    load_tiles();
    fill_bkg_rect(0, 0, 20, 18, BLANK_TILE);
    text_at(2, 1, "MINESWEEPER");
    fill_bkg_rect(1, 2, 18, 1, RULE_TILE);
    text_at(13, 4, "SAFE");
    draw_counter();
    text_at(13, 9, "MINES");
    draw_left();
    text_at(13, 12, "SHIELD");
    draw_field();
    fill_bkg_rect(1, 13, 18, 1, RULE_TILE);
    controls();
}

/* Dig one covered square. Returns 0 when it ended the round on a mine. */
static UBYTE dig_at(UBYTE pos) {
    UBYTE cell = mines.field[pos];
    if (cell & (OPEN | FLAG | WALL)) return 1;
    if ((cell & BOMB) && mines.shield) {
        /* Most fields need a guess after the opening, and even the best
           guess finds a mine about one time in nine. The first mine of a
           round is shown instead of ending it. */
        mines.shield = 0;
        mines.field[pos] = cell | OPEN;
        fill_bkg_rect(13, 12, 6, 1, BLANK_TILE);
        prism_sfx(PRISM_SFX_REJECT);
        prism_shake(12, BLANK_TILE);
        note("SHIELD SAVED YOU");
        draw_left();
        return 1;
    }
    if (cell & BOMB) {
        mines.outcome = PRISM_MINES_LOST;
        mines.boom = pos;
        mines.field[pos] = cell | OPEN;
        prism_sfx(PRISM_SFX_CRASH);
        prism_shake(30, BLANK_TILE);
        return 0;
    }
    mines.safe += reveal(pos);
    return 1;
}

/* A dig on a clue whose mines are all flagged (or shown) digs the rest of
   its neighbors at once, as in most Minesweepers. */
static UBYTE chord_ready(UBYTE pos) {
    UBYTE cell = mines.field[pos], marked = 0, covered = 0;
    if (!(cell & OPEN) || (cell & BOMB) || !(cell & ADJACENT)) return 0;
    for (UBYTE i = 0; i < 8; ++i) {
        UBYTE near = mines.field[pos + neighbors[i]];
        if (near & WALL) continue;
        if ((near & FLAG) || ((near & (BOMB | OPEN)) == (BOMB | OPEN))) ++marked;
        else if (!(near & OPEN)) ++covered;
    }
    return covered && marked == (cell & ADJACENT);
}

static UBYTE dig(void) {
    UBYTE pos = mines.cursor, before = mines.safe;
    if (chord_ready(pos)) {
        for (UBYTE i = 0; i < 8 && mines.outcome == PRISM_MINES_PLAYING; ++i)
            dig_at(pos + neighbors[i]);
    } else {
        if (mines.field[pos] & (OPEN | FLAG)) return PRISM_MINES_PLAYING;
        dig_at(pos);
    }
    if (mines.safe != before) {
        UBYTE opened = mines.safe - before;
        draw_counter();
        if (mines.safe >= mines.goal && mines.outcome == PRISM_MINES_PLAYING)
            mines.outcome = PRISM_MINES_CLEARED;
        /* A cascade sounds brighter than a single square. */
        if (mines.outcome != PRISM_MINES_LOST)
            prism_sfx(mines.outcome == PRISM_MINES_CLEARED ? PRISM_SFX_GOAL
                      : opened > 1 ? PRISM_SFX_SCORE : PRISM_SFX_DROP);
    }
    draw_field();
    if (mines.outcome == PRISM_MINES_PLAYING) return PRISM_MINES_PLAYING;
    mines.note = 0;
    fill_bkg_rect(2, 15, 17, 2, BLANK_TILE);
    text_at(2, 15, mines.outcome == PRISM_MINES_LOST ? "MINE HIT" : "CLEARED");
    mines.hold = RESULT_FRAMES;
    return mines.outcome == PRISM_MINES_CLEARED ? PRISM_MINES_GOAL_MET : PRISM_MINES_PLAYING;
}

UBYTE prism_mines_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    if (mines.outcome != PRISM_MINES_PLAYING) {
        if (ticks >= mines.hold) return mines.outcome;
        mines.hold -= (UBYTE)ticks;
        return PRISM_MINES_PLAYING;
    }
    if (mines.note) {
        if (ticks >= mines.note) { mines.note = 0; controls(); }
        else mines.note -= (UBYTE)ticks;
    }
    UBYTE old = mines.cursor;
    UBYTE next = old;
    /* The cursor wraps around the field's edges. */
    if (dir & J_LEFT) next = mines.field[old - 1u] & WALL ? old + SIDE - 1u : old - 1u;
    else if (dir & J_RIGHT) next = mines.field[old + 1u] & WALL ? old - SIDE + 1u : old + 1u;
    else if (dir & J_UP) next = mines.field[old - STRIDE] & WALL ? old + STRIDE * (SIDE - 1u) : old - STRIDE;
    else if (dir & J_DOWN) next = mines.field[old + STRIDE] & WALL ? old - STRIDE * (SIDE - 1u) : old + STRIDE;
    if (old != next) {
        mines.cursor = next;
        draw_cell(old);
        draw_cell(next);
    }
    if (pressed & J_A) return dig();
    if ((pressed & J_B) && !(mines.field[mines.cursor] & OPEN)) {
        mines.field[mines.cursor] ^= FLAG;
        prism_sfx(mines.field[mines.cursor] & FLAG ? PRISM_SFX_PICK : PRISM_SFX_ERASE);
        draw_cell(mines.cursor);
        draw_left();
    }
    return PRISM_MINES_PLAYING;
}
