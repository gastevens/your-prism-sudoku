#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_board.h"
#include "prism_face.h"
#include "prism_mahjong.h"
#include "prism_sound.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_transition.h"

#define mahjong prism_render.mahjong

/* Thirty-six tiles, four of each Sudoku piece, on a six by four floor with
   a raised four by two middle and a two by two peak. Every place on the
   grid shows only its top tile. */
enum { WIDE = PRISM_MAHJONG_WIDE, DEEP = PRISM_MAHJONG_DEEP, PLACES = WIDE * DEEP,
       TILES = 36, PAIRS = TILES / 2, FACES = 9, RESULT_FRAMES = 75,
       NONE = 0xff, GRID_X = 1, GRID_Y = 3, NOTE_FRAMES = 90, TRIES = 24,
       FLASH_FRAMES = 18, HINT_FRAMES = 150, HINT_COST = 5 * 60, WARN_SECONDS = 10 };
/* The board's pieces use tiles 0-193 and its cursor copies 248-255. */
enum { FONT = 194, BLANK = FONT + 44, PIP = BLANK + 1, DIM_PIP = PIP + 3,
       LEFT_MARK = DIM_PIP + 3, RIGHT_MARK, PICK_MARK };

static const UBYTE floor_height[PLACES] = {
    1, 1, 1, 1, 1, 1,
    1, 2, 3, 3, 2, 1,
    1, 2, 3, 3, 2, 1,
    1, 1, 1, 1, 1, 1
};

UBYTE prism_pair_goal(UBYTE boxes, UWORD cleared) BANKED {
    if (cleared >= PAIRS) return PAIRS;
    UBYTE goal = boxes * 2u + (UBYTE)cleared;
    return goal > PAIRS ? PAIRS : goal;
}

static UWORD next_random(void) {
    UWORD x = mahjong.seed;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    return mahjong.seed = x;
}

/* A tile at layer `layer` of `place` among `stack` heights: does a tile
   sit beside it on that layer, to the left and to the right? */
static UBYTE beside(const UBYTE *stack, UBYTE place, UBYTE layer, int8_t step) {
    UBYTE x = place % WIDE;
    if (step < 0 ? !x : x + 1u == WIDE) return 0;
    return stack[place + step] > layer;
}

static UBYTE free_in(const UBYTE *stack, UBYTE place) {
    UBYTE layer = stack[place] - 1u;
    return !(beside(stack, place, layer, -1) && beside(stack, place, layer, 1));
}

/* Deals are built in reverse: tiles placed later are taken earlier. On
   each layer of a row, the tiles placed so far in an unbroken run of
   places form one unbroken segment, and a new tile extends it. Then every
   tile has an open side when its turn comes, and no empty place is ever
   hemmed in for good. */
static UBYTE open_to(const UBYTE *built, const UBYTE *target, UBYTE place) {
    UBYTE layer = built[place];
    if (layer >= target[place]) return 0;
    if (beside(built, place, layer, -1) || beside(built, place, layer, 1)) return 1;
    /* Otherwise this run must have nothing placed yet. */
    UBYTE row = place - place % WIDE;
    for (UBYTE x = place; x > row && target[x - 1u] > layer; --x)
        if (built[x - 1u] > layer) return 0;
    for (UBYTE x = place + 1u; x < row + WIDE && target[x] > layer; ++x)
        if (built[x] > layer) return 0;
    return 1;
}

/* Visit all 24 places in a shuffled order: a random start and a random
   step that shares no factor with 24. Cheaper than keeping a list on a
   nearly full stack, and far less biased than a plain scan. */
static const UBYTE steps[8] = {1, 5, 7, 11, 13, 17, 19, 23};

/* Lay `pairs` pairs from `mahjong.kinds` onto the `target` heights so that
   they can all be cleared. Returns 0 if this attempt paints itself into a
   corner. */
static UBYTE build(const UBYTE *target, UBYTE pairs) {
    UBYTE *built = mahjong.built;
    memset(built, 0, PLACES);
    for (UBYTE pair = 0; pair < pairs; ++pair) {
        UBYTE placed = 0;
        UWORD r = next_random();
        UBYTE p = (UBYTE)r % PLACES, step = steps[(r >> 8) & 7u];
        for (UBYTE i = 0; i < PLACES && !placed; ++i, p = (p + step) % PLACES) {
            if (!open_to(built, target, p)) continue;
            ++built[p];
            r = next_random();
            UBYTE q = (UBYTE)r % PLACES, hop = steps[(r >> 8) & 7u];
            for (UBYTE j = 0; j < PLACES; ++j, q = (q + hop) % PLACES) {
                if (q == p || !open_to(built, target, q)) continue;
                ++built[q];
                if (free_in(built, p) && free_in(built, q)) {
                    mahjong.face[built[p] - 1u][p] = mahjong.kinds[pair];
                    mahjong.face[built[q] - 1u][q] = mahjong.kinds[pair];
                    placed = 1;
                    break;
                }
                --built[q];
            }
            if (!placed) --built[p];
        }
        if (!placed) return 0;
    }
    return 1;
}

/* Lay out (or re-lay) the tiles still standing. Pairs keep their faces;
   only where they sit changes. Some leftovers cannot be cleared however
   their faces fall, such as a stack of three beside one lone tile. If no
   try works, the pairs go back on the floor, middle rows first, each
   row's pairs mirrored out from its center so the outer ones come first. */
static void arrange(UBYTE *heights) {
    UBYTE *kinds = mahjong.kinds, count[FACES], pairs = 0;
    memset(count, 0, sizeof(count));
    for (UBYTE place = 0; place < PLACES; ++place)
        for (UBYTE layer = 0; layer < heights[place]; ++layer) {
            UBYTE face = mahjong.face[layer][place];
            if (++count[face] == 2u) {
                count[face] = 0;
                kinds[pairs++] = face;
            }
        }
    for (UBYTE tries = 0; tries < TRIES || pairs > 12u; ++tries) {
        for (UBYTE i = pairs; i > 1u; --i) {
            UBYTE j = next_random() % i, swap = kinds[i - 1u];
            kinds[i - 1u] = kinds[j];
            kinds[j] = swap;
        }
        if (build(heights, pairs)) return;
    }
    static const UBYTE rows[4] = {1, 2, 0, 3};
    memset(heights, 0, PLACES);
    for (UBYTE pair = 0; pair < pairs; ++pair) {
        UBYTE row = WIDE * rows[pair % 4u], step = pair / 4u;
        UBYTE left = row + WIDE / 2u - 1u - step, right = row + WIDE / 2u + step;
        heights[left] = heights[right] = 1;
        mahjong.face[0][left] = mahjong.face[0][right] = kinds[pair];
    }
}

static UBYTE top_face(UBYTE place) {
    return mahjong.face[mahjong.height[place] - 1u][place];
}

/* Find two free tiles that match. The first is kept in hint_a and the
   second in hint_b. */
static UBYTE any_pair(void) {
    UBYTE seen[FACES];
    memset(seen, NONE, sizeof(seen));
    for (UBYTE place = 0; place < PLACES; ++place) {
        if (!mahjong.height[place] || !free_in(mahjong.height, place)) continue;
        UBYTE face = top_face(place);
        if (seen[face] != NONE) {
            mahjong.hint_a = seen[face];
            mahjong.hint_b = place;
            return 1;
        }
        seen[face] = place;
    }
    return 0;
}

static void load_tiles(void) {
    UBYTE tile[16];
    set_bkg_data(FONT, sizeof(small_glyphs) / 16u, small_glyphs);
    memset(tile, 0, 16);
    set_bkg_data(BLANK, 1, tile);
    /* One to three pips show how tall a stack is: bright when its top tile
       is free, dim when it is held in. */
    for (UBYTE bright = 0; bright < 2; ++bright)
        for (UBYTE n = 1; n <= 3u; ++n) {
            static const UBYTE rows[4] = {0, 0x10, 0x44, 0x92};
            memset(tile, 0, 16);
            tile[2] = tile[4] = bright ? rows[n] : 0;
            tile[3] = tile[5] = rows[n];
            set_bkg_data((bright ? PIP : DIM_PIP) + n - 1u, 1, tile);
        }
    static const UBYTE marks[3][8] = {
        {0x00, 0xc0, 0x80, 0x80, 0x80, 0x80, 0xc0, 0x00},   /* left of a tile */
        {0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x03, 0x00},   /* right of a tile */
        {0x18, 0x3c, 0x7e, 0x00, 0x00, 0x00, 0x00, 0x00}    /* under the pick */
    };
    for (UBYTE m = 0; m < 3; ++m) {
        for (UBYTE y = 0; y < 8; ++y) tile[2u * y] = tile[2u * y + 1u] = marks[m][y];
        set_bkg_data(LEFT_MARK + m, 1, tile);
    }
}

static UBYTE glyph(char c) {
    if (c >= 'A' && c <= 'Z') return FONT + 11 + c - 'A';
    if (c >= '0' && c <= '9') return FONT + 1 + c - '0';
    if (c == '/') return FONT + 37;
    if (c == ':') return FONT + 42;
    if (c == '-') return FONT + 40;
    return BLANK;
}

static void text_at(UBYTE x, UBYTE y, const char *text) {
    UBYTE length = 0, tiles[18];
    while (*text) tiles[length++] = glyph(*text++);
    set_bkg_tiles(x, y, length, 1, tiles);
}

static void two_digits(char *out, UBYTE value) {
    out[0] = '0' + value / 10u;
    out[1] = '0' + value % 10u;
}

static void draw_counter(void) {
    char count[6];
    two_digits(count, mahjong.pairs);
    count[2] = '/';
    two_digits(count + 3, mahjong.goal);
    count[5] = 0;
    text_at(15, 1, count);
}

static void draw_clock(void) {
    UBYTE seconds = (UBYTE)((mahjong.frames + 59u) / 60u);
    if (seconds == mahjong.shown) return;
    mahjong.shown = seconds;
    char clock[5];
    clock[0] = '0' + seconds / 60u;
    clock[1] = ':';
    two_digits(clock + 2, seconds % 60u);
    clock[4] = 0;
    /* The last ten seconds tick, and the clock blinks. */
    if (seconds && seconds <= WARN_SECONDS && mahjong.outcome == PRISM_MAHJONG_PLAYING) {
        prism_sfx(PRISM_SFX_NOTE);
        if (!(seconds & 1u)) {
            fill_bkg_rect(15, 0, 4, 1, BLANK);
            return;
        }
    }
    text_at(15, 0, clock);
}

static void hint(const char *text) {
    fill_bkg_rect(1, 16, 18, 1, BLANK);
    if (*text) text_at(1, 16, text);
}

/* Each place is a 2x2 piece with a column of marks to its left and right
   and a row of pips below. Neighbors share the columns between them. */
static void draw_place(UBYTE place) {
    UBYTE x = GRID_X + 3u * (place % WIDE), y = GRID_Y + 3u * (place / WIDE);
    UBYTE tiles[4], colors[4], below[2] = {BLANK, BLANK};
    UBYTE height = mahjong.height[place];
    if (height) {
        UBYTE face = top_face(place);
        memcpy(tiles, mahjong.ids[face], 4);
        memset(colors, mahjong.palettes[face], 4);
        /* A hinted tile blinks the pick mark under it. */
        UBYTE marked = place == mahjong.pick ||
            (mahjong.hint && (mahjong.hint & 8u) && (place == mahjong.hint_a || place == mahjong.hint_b));
        below[0] = marked ? PICK_MARK
                 : (free_in(mahjong.height, place) ? PIP : DIM_PIP) + height - 1u;
        if (marked) below[1] = PICK_MARK;
        /* A matched pair flickers out. */
        if (mahjong.flash && (mahjong.flash & 2u) && (place == mahjong.flash_a || place == mahjong.flash_b))
            memset(tiles, BLANK, 4);
    } else {
        memset(tiles, BLANK, 4);
        memset(colors, 0, 4);
    }
    VBK_REG = 1;
    set_bkg_tiles(x, y, 2, 2, colors);
    VBK_REG = 0;
    set_bkg_tiles(x, y, 2, 2, tiles);
    set_bkg_tiles(x, y + 2u, 2, 1, below);
}

static void draw_cursor(UBYTE place, UBYTE on) {
    UBYTE x = GRID_X + 3u * (place % WIDE), y = GRID_Y + 3u * (place / WIDE);
    fill_bkg_rect(x - 1u, y, 1, 2, on ? LEFT_MARK : BLANK);
    fill_bkg_rect(x + 2u, y, 1, 2, on ? RIGHT_MARK : BLANK);
}

static void draw_all(void) {
    for (UBYTE place = 0; place < PLACES; ++place) draw_place(place);
    draw_cursor(mahjong.cursor, 1);
}

void prism_mahjong_open(UBYTE goal, UBYTE colors_only, UBYTE vision, UWORD seed) BANKED {
    if (vision >= PRISM_VISION_COUNT) vision = PRISM_VISION_ORIGINAL;
    /* Borrow the player's own pieces, then claim the shared memory. The
       piece ids land clear of the board's pointers at the union's start. */
    prism_board_open(colors_only, 0, vision);
    prism_board_piece_faces(mahjong.ids[0], mahjong.palettes);
    UBYTE *start = (UBYTE *)&mahjong;
    memset(start, 0, (UBYTE *)mahjong.ids - start);
    memset(&mahjong.cursor, 0, start + sizeof(mahjong) - &mahjong.cursor);
    mahjong.seed = seed ? seed : 0x9e37u;
    mahjong.goal = goal;
    mahjong.pick = NONE;
    mahjong.cursor = WIDE + 2u;
    mahjong.shown = 0xff;
    /* Thirty seconds, then six more for each pair the goal asks for. At
       eight, a steady player used well under half of the clock. */
    mahjong.frames = (30u + 6u * goal) * 60u;
    memcpy(mahjong.height, floor_height, PLACES);
    for (UBYTE layer = 0, n = 0; layer < 3u; ++layer)
        for (UBYTE place = 0; place < PLACES; ++place)
            if (layer < floor_height[place]) mahjong.face[layer][place] = n++ % FACES;
    arrange(mahjong.height);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, 0);
    VBK_REG = 0;
    load_tiles();
    fill_bkg_rect(0, 0, 20, 18, BLANK);
    text_at(1, 0, "MAHJONG");
    text_at(9, 1, "PAIRS");
    draw_counter();
    draw_clock();
    hint("A MATCH   B DROP");
    text_at(1, 17, "SELECT HINT -0:05");
    draw_all();
}

static UBYTE finish(UBYTE outcome) {
    mahjong.outcome = outcome;
    mahjong.hold = RESULT_FRAMES;
    UBYTE old = mahjong.pick;
    mahjong.pick = NONE;
    if (old != NONE) draw_place(old);
    fill_bkg_rect(1, 0, 13, 1, BLANK);
    text_at(1, 0, outcome == PRISM_MAHJONG_CLEARED ? "CLEARED" : "TIME UP");
    hint("");
    fill_bkg_rect(1, 17, 18, 1, BLANK);
    if (outcome == PRISM_MAHJONG_CLEARED) prism_sfx(PRISM_SFX_GOAL);
    return outcome == PRISM_MAHJONG_CLEARED ? PRISM_MAHJONG_GOAL_MET : PRISM_MAHJONG_PLAYING;
}

static void end_hint(void) {
    mahjong.hint = 0;
    draw_place(mahjong.hint_a);
    draw_place(mahjong.hint_b);
}

/* A matched pair flickers for a moment before it is taken. */
static void match(UBYTE first, UBYTE second) {
    if (mahjong.hint) end_hint();
    mahjong.pick = NONE;
    mahjong.flash = FLASH_FRAMES;
    mahjong.flash_a = first;
    mahjong.flash_b = second;
    prism_sfx(PRISM_SFX_SCORE);
}

/* Take a matched pair, then make sure a match is still on the board. */
static UBYTE take(UBYTE first, UBYTE second) {
    --mahjong.height[first];
    --mahjong.height[second];
    ++mahjong.pairs;
    draw_counter();
    if (mahjong.pairs >= mahjong.goal) {
        draw_all();
        return finish(PRISM_MAHJONG_CLEARED);
    }
    if (mahjong.pairs < PAIRS && !any_pair()) {
        arrange(mahjong.height);
        hint("NO PAIRS  SHUFFLED");
        mahjong.note = NOTE_FRAMES;
    }
    draw_all();
    return PRISM_MAHJONG_PLAYING;
}

UBYTE prism_mahjong_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    if (mahjong.outcome != PRISM_MAHJONG_PLAYING) {
        if (ticks >= mahjong.hold) return mahjong.outcome;
        mahjong.hold -= (UBYTE)ticks;
        return PRISM_MAHJONG_PLAYING;
    }
    if (ticks >= mahjong.frames) {
        mahjong.frames = 0;
        draw_clock();
        return finish(PRISM_MAHJONG_LOST);
    }
    mahjong.frames -= ticks;
    draw_clock();
    if (mahjong.note) {
        if (ticks >= mahjong.note) {
            mahjong.note = 0;
            hint("A MATCH   B DROP");
        } else mahjong.note -= (UBYTE)ticks;
    }
    if (mahjong.flash) {
        if (ticks < mahjong.flash) {
            UBYTE was = mahjong.flash & 2u;
            mahjong.flash -= (UBYTE)ticks;
            if (was != (mahjong.flash & 2u)) {
                draw_place(mahjong.flash_a);
                draw_place(mahjong.flash_b);
            }
            return PRISM_MAHJONG_PLAYING;
        }
        mahjong.flash = 0;
        return take(mahjong.flash_a, mahjong.flash_b);
    }
    if (mahjong.hint) {
        UBYTE was = mahjong.hint & 8u;
        if (ticks >= mahjong.hint) end_hint();
        else {
            mahjong.hint -= (UBYTE)ticks;
            if (was != (mahjong.hint & 8u)) {
                draw_place(mahjong.hint_a);
                draw_place(mahjong.hint_b);
            }
        }
    }
    UBYTE old = mahjong.cursor, x = old % WIDE, y = old / WIDE;
    if (dir & J_LEFT) x = x ? x - 1u : WIDE - 1u;
    else if (dir & J_RIGHT) x = x + 1u == WIDE ? 0 : x + 1u;
    else if (dir & J_UP) y = y ? y - 1u : DEEP - 1u;
    else if (dir & J_DOWN) y = y + 1u == DEEP ? 0 : y + 1u;
    UBYTE next = y * WIDE + x;
    if (next != old) {
        mahjong.cursor = next;
        draw_cursor(old, 0);
        draw_cursor(next, 1);
    }
    if ((pressed & J_SELECT) && !mahjong.hint) {
        /* A hint costs five seconds of clock, never the last one. */
        if (any_pair()) {
            UWORD cost = mahjong.frames > HINT_COST + 60u ? HINT_COST : mahjong.frames - 60u;
            if (mahjong.frames <= 60u) cost = 0;
            mahjong.frames -= cost;
            mahjong.hint = HINT_FRAMES;
            prism_sfx(PRISM_SFX_MENU);
            draw_clock();
        }
    } else if (pressed & J_B) {
        UBYTE pick = mahjong.pick;
        mahjong.pick = NONE;
        if (pick != NONE) draw_place(pick);
    } else if (pressed & J_A) {
        UBYTE here = mahjong.cursor, pick = mahjong.pick;
        if (!mahjong.height[here] || !free_in(mahjong.height, here)) {
            prism_sfx(PRISM_SFX_REJECT);
            return PRISM_MAHJONG_PLAYING;
        }
        if (pick == here) {
            mahjong.pick = NONE;
        } else if (pick != NONE && top_face(pick) == top_face(here)) {
            match(pick, here);
            draw_place(pick);
            draw_place(here);
            return PRISM_MAHJONG_PLAYING;
        } else {
            mahjong.pick = here;
            prism_sfx(PRISM_SFX_PICK);
            if (pick != NONE) draw_place(pick);
        }
        draw_place(here);
    }
    return PRISM_MAHJONG_PLAYING;
}
