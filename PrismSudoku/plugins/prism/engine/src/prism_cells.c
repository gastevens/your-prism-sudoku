#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_face.h"
#include "prism_cells.h"
#include "prism_sound.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_transition.h"

#define cells prism_render.cells

/* A short deck, Ace to 8 in four suits, dealt four cards to each of eight
   columns. Cards are rank (1-8) in the low nibble and suit in bits 4-5.
   Spades and clubs are black; hearts and diamonds (odd suits) are red. */
enum { COLUMNS = PRISM_CELLS_COLUMNS, FREE_CELLS = 4, SUITS = 4, RANKS = 8,
       DECK = SUITS * RANKS, DEAL = DECK / COLUMNS, RESULT_FRAMES = 75,
       NONE = 0xff, TOP_Y = 2, STACK_Y = 5, STACK_ROWS = 13, LEFT_X = 2,
       AUTO_FRAMES = 10, OPEN_FRAMES = 45, WARN_SECONDS = 10 };
enum { TABLE, RANK_TILE, SUIT_TILE = RANK_TILE + RANKS, BODY_LEFT = SUIT_TILE + SUITS,
       BODY_RIGHT, SLOT_TL, SLOT_TR, SLOT_BL, SLOT_BR, FONT };
enum { TEXT_PAL, BLACK_PAL, RED_PAL, BLACK_CURSOR, RED_CURSOR, BLACK_PICKED, RED_PICKED };

#define RANK(card) ((card) & 0x0fu)
#define SUIT(card) ((card) >> 4)
#define RED(card) ((card) & 0x10u)

UBYTE prism_cell_goal(UBYTE boxes, UWORD cleared) BANKED {
    if (cleared >= 16) return DECK;
    UBYTE goal = boxes * 3u + (UBYTE)cleared * 2u;
    return goal > DECK ? DECK : goal;
}

static UWORD next_random(UWORD *state) {
    UWORD x = *state;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    return *state = x;
}

/* Rows are five pixels wide with bit 4 at the left, like the menu font. */
static const UBYTE suit_rows[SUITS][7] = {
    {4, 14, 31, 31, 31, 4, 14},     /* spade */
    {10, 31, 31, 31, 14, 4, 0},     /* heart */
    {14, 14, 31, 31, 21, 4, 14},    /* club */
    {4, 14, 14, 31, 14, 14, 4}      /* diamond */
};

/* Card pixels: 0 table, 1 edge, 2 face, 3 ink. Each card is fifteen pixels
   wide, so a column of table shows between neighbors. */
static void load_tiles(void) {
    UBYTE tile[16];
    memset(tile, 0, 16);
    set_bkg_data(TABLE, 1, tile);
    for (UBYTE n = 0; n < RANKS + SUITS; ++n) {
        UBYTE left = n < RANKS;
        tile[0] = left ? 0xff : 0xfe;
        tile[1] = 0;
        for (UBYTE y = 1; y < 8; ++y) {
            UBYTE ink;
            if (left) {
                /* Ranks reuse the small font: A, then the digits 2 to 8. */
                UBYTE glyph = n ? 2u + n : 11u;
                ink = small_glyphs[glyph * 16u + 2u * (y - 1u)] >> 1;
                tile[2u * y] = 0x80 | ink;
                tile[2u * y + 1u] = 0x7f;
            } else {
                ink = suit_rows[n - RANKS][y - 1u] << 2;
                tile[2u * y] = 0x02 | ink;
                tile[2u * y + 1u] = 0xfc;
            }
        }
        set_bkg_data(RANK_TILE + n, 1, tile);
    }
    for (UBYTE side = 0; side < 2; ++side) {
        for (UBYTE y = 0; y < 6; ++y) {
            tile[2u * y] = side ? 0x02 : 0x80;
            tile[2u * y + 1u] = side ? 0xfc : 0x7f;
        }
        tile[12] = side ? 0xfe : 0xff;
        tile[13] = tile[14] = tile[15] = 0;
        set_bkg_data(BODY_LEFT + side, 1, tile);
    }
    /* Empty places show four corners in the face color, so the cursor
       palette lights them. */
    static const UBYTE corners[4][8] = {
        {0xe0, 0x80, 0x80, 0, 0, 0, 0, 0}, {0x0e, 0x02, 0x02, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0x80, 0x80, 0xe0, 0}, {0, 0, 0, 0, 0x02, 0x02, 0x0e, 0}
    };
    for (UBYTE c = 0; c < 4; ++c) {
        for (UBYTE y = 0; y < 8; ++y) {
            tile[2u * y] = 0;
            tile[2u * y + 1u] = corners[c][y];
        }
        set_bkg_data(SLOT_TL + c, 1, tile);
    }
    set_bkg_data(FONT, sizeof(small_glyphs) / 16u, small_glyphs);
}

/* Faces: plain, under the cursor, and picked up. Grayscale keeps red
   suits a lighter ink and shows a picked card in reverse. */
static void load_palettes(UBYTE vision) {
    UWORD *ramp = (UWORD *)BkgPalette;
    UBYTE gray = vision == PRISM_VISION_GRAYSCALE;
    ramp[0] = RGB(2, 3, 5);
    ramp[1] = gray ? RGB(9, 9, 9) : RGB(8, 11, 16);
    ramp[2] = gray ? RGB(18, 18, 18) : RGB(16, 20, 25);
    ramp[3] = RGB(31, 31, 29);
    for (UBYTE p = BLACK_PAL; p <= RED_PICKED; ++p) {
        UBYTE red = !(p & 1u), state = (p - 1u) >> 1;
        ramp = (UWORD *)BkgPalette + 4u * p;
        ramp[0] = RGB(2, 3, 5);
        ramp[1] = gray ? RGB(14, 14, 14) : RGB(13, 16, 21);
        if (gray) {
            static const UBYTE faces[3] = {31, 23, 7};
            static const UBYTE inks[3][2] = {{2, 13}, {2, 11}, {31, 22}};
            ramp[2] = RGB(faces[state], faces[state], faces[state]);
            ramp[3] = RGB(inks[state][red], inks[state][red], inks[state][red]);
        } else {
            static const UWORD faces[3] = {RGB(31, 31, 29), RGB(31, 27, 11), RGB(17, 26, 31)};
            ramp[2] = faces[state];
            ramp[3] = red ? RGB(27, 4, 6) : RGB(2, 3, 5);
        }
    }
}

static UBYTE glyph(char c) {
    if (c >= 'A' && c <= 'Z') return FONT + 11 + c - 'A';
    if (c >= '0' && c <= '9') return FONT + 1 + c - '0';
    if (c == '/') return FONT + 37;
    if (c == ':') return FONT + 42;
    return TABLE;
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
    two_digits(count, cells.sent);
    count[2] = '/';
    two_digits(count + 3, cells.goal);
    count[5] = 0;
    text_at(15, 1, count);
}

static void draw_clock(void) {
    /* A full deck allows 5:16, past what a byte holds; the low byte still
       changes every second. */
    UWORD seconds = (cells.frames + 59u) / 60u;
    if ((UBYTE)seconds == cells.shown) return;
    cells.shown = (UBYTE)seconds;
    char clock[5];
    clock[0] = '0' + (UBYTE)(seconds / 60u);
    clock[1] = ':';
    two_digits(clock + 2, (UBYTE)(seconds % 60u));
    clock[4] = 0;
    text_at(15, 0, clock);
    /* The last ten seconds tick, and the clock flashes red. */
    UBYTE warn = seconds && seconds <= WARN_SECONDS && cells.outcome == PRISM_CELLS_PLAYING;
    VBK_REG = 1;
    fill_bkg_rect(15, 0, 4, 1, warn && (seconds & 1u) ? RED_PAL : TEXT_PAL);
    VBK_REG = 0;
    if (warn) prism_sfx(PRISM_SFX_NOTE);
}

static UBYTE card_palette(UBYTE card, UBYTE state) {
    return (RED(card) ? RED_PAL : BLACK_PAL) + 2u * state;
}

/* 0 plain, 1 cursor, 2 picked. The cursor wins where both apply. */
static UBYTE place_state(UBYTE row, UBYTE col) {
    if (cells.row == row && cells.col == col) return 1;
    if (cells.pick == (row ? col : COLUMNS + col)) return 2;
    return 0;
}

static void draw_slot(UBYTE col) {
    UBYTE card = col < FREE_CELLS ? cells.free[col] : 0;
    if (col >= FREE_CELLS) {
        UBYTE suit = col - FREE_CELLS, top = cells.home[suit];
        if (top) card = (suit << 4) | top;
    }
    UBYTE tiles[4], colors[4];
    if (card) {
        tiles[0] = RANK_TILE + RANK(card) - 1u;
        tiles[1] = SUIT_TILE + SUIT(card);
        tiles[2] = BODY_LEFT;
        tiles[3] = BODY_RIGHT;
        memset(colors, card_palette(card, place_state(0, col)), 4);
    } else {
        tiles[0] = SLOT_TL; tiles[1] = SLOT_TR; tiles[2] = SLOT_BL; tiles[3] = SLOT_BR;
        memset(colors, place_state(0, col) == 1 ? BLACK_CURSOR : TEXT_PAL, 4);
    }
    UBYTE x = LEFT_X + 2u * col;
    VBK_REG = 1;
    set_bkg_tiles(x, TOP_Y, 2, 2, colors);
    VBK_REG = 0;
    set_bkg_tiles(x, TOP_Y, 2, 2, tiles);
}

static UBYTE run_length(UBYTE col);
static UBYTE capacity(UBYTE dest);

/* Columns draw in two passes through the scratch row: colors, then tiles.
   A picked column lights every card of the run that can move with it. */
static void draw_column(UBYTE col) {
    UBYTE *buffer = cells.scratch;
    UBYTE height = cells.height[col], state = place_state(1, col), lit = 1;
    if (cells.pick == col && height) {
        UBYTE room = capacity(NONE);
        lit = run_length(col);
        if (lit > room) lit = room;
    }
    UBYTE x = LEFT_X + 2u * col;
    for (UBYTE pass = 0; pass < 2; ++pass) {
        memset(buffer, pass ? TABLE : TEXT_PAL, 2 * STACK_ROWS);
        if (!height) {
            if (pass) {
                buffer[0] = SLOT_TL; buffer[1] = SLOT_TR; buffer[2] = SLOT_BL; buffer[3] = SLOT_BR;
            } else if (state == 1) memset(buffer, BLACK_CURSOR, 4);
        }
        for (UBYTE i = 0; i < height; ++i) {
            UBYTE card = cells.stack[col][i];
            UBYTE *at = buffer + 2u * i;
            if (pass) {
                at[0] = RANK_TILE + RANK(card) - 1u;
                at[1] = SUIT_TILE + SUIT(card);
                if (i + 1u == height) {
                    at[2] = BODY_LEFT;
                    at[3] = BODY_RIGHT;
                }
            } else {
                UBYTE color = card_palette(card, i + 1u == height ? state
                                           : i + lit >= height && cells.pick == col ? 2u : 0);
                at[0] = at[1] = color;
                if (i + 1u == height) at[2] = at[3] = color;
            }
        }
        VBK_REG = !pass;
        set_bkg_tiles(x, STACK_Y, 2, STACK_ROWS, buffer);
    }
    VBK_REG = 0;
}

static void draw_place(UBYTE row, UBYTE col) {
    if (row) draw_column(col);
    else draw_slot(col);
}

/* The pick is NONE, a column (0-7) or a free cell (8-11). */
static void draw_pick(UBYTE pick) {
    if (pick == NONE) return;
    if (pick < COLUMNS) draw_column(pick);
    else draw_slot(pick - COLUMNS);
}

static void deal(UWORD seed) {
    UBYTE *deck = cells.scratch;
    if (!seed) seed = 0x9e37u;
    for (UBYTE i = 0; i < DECK; ++i) deck[i] = ((i / RANKS) << 4) | (i % RANKS + 1u);
    for (UBYTE i = DECK - 1u; i; --i) {
        UBYTE j = next_random(&seed) % (i + 1u);
        UBYTE swap = deck[i];
        deck[i] = deck[j];
        deck[j] = swap;
    }
    for (UBYTE i = 0; i < DECK; ++i) cells.stack[i % COLUMNS][i / COLUMNS] = deck[i];
    memset(cells.height, DEAL, sizeof(cells.height));
}

void prism_cells_open(UBYTE goal, UBYTE vision, UWORD seed) BANKED {
    memset(&cells, 0, sizeof(cells));
    cells.goal = goal;
    cells.pick = NONE;
    cells.row = 1;
    cells.shown = 0xff;
    /* A minute, then eight more seconds for each card the goal asks for.
       At six, a steady player with no wasted moves used about four fifths
       of the clock. */
    cells.frames = (60u + 8u * goal) * 60u;
    cells.auto_wait = AUTO_FRAMES;
    deal(seed);
    if (vision >= PRISM_VISION_COUNT) vision = PRISM_VISION_ORIGINAL;
    prism_cover();
    load_palettes(vision);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, TEXT_PAL);
    VBK_REG = 0;
    load_tiles();
    fill_bkg_rect(0, 0, 20, 18, TABLE);
    text_at(1, 0, "FREE CELL");
    text_at(2, 1, "CELLS");
    text_at(10, 1, "HOME");
    draw_counter();
    draw_clock();
    for (UBYTE col = 0; col < COLUMNS; ++col) {
        draw_slot(col);
        draw_column(col);
    }
}

/* How many cards may move together: one per free cell plus one, doubled
   for each empty column that is not the destination. */
static UBYTE capacity(UBYTE dest) {
    UBYTE room = 1;
    for (UBYTE i = 0; i < FREE_CELLS; ++i) if (!cells.free[i]) ++room;
    /* No run is longer than eight cards, so stop before the byte wraps. */
    for (UBYTE i = 0; i < COLUMNS && room < RANKS; ++i) if (i != dest && !cells.height[i]) room <<= 1;
    return room;
}

/* The ordered run at the foot of a column: each card one lower and the
   other color than the card it sits on. */
static UBYTE run_length(UBYTE col) {
    UBYTE height = cells.height[col];
    if (!height) return 0;
    UBYTE length = 1;
    while (length < height) {
        UBYTE lower = cells.stack[col][height - length];
        UBYTE upper = cells.stack[col][height - length - 1u];
        if (RANK(upper) != RANK(lower) + 1u || !(RED(upper) ^ RED(lower))) break;
        ++length;
    }
    return length;
}

static UBYTE source_card(UBYTE pick) {
    if (pick < COLUMNS) {
        UBYTE height = cells.height[pick];
        return height ? cells.stack[pick][height - 1u] : 0;
    }
    return cells.free[pick - COLUMNS];
}

static void take_source(UBYTE pick) {
    if (pick < COLUMNS) --cells.height[pick];
    else cells.free[pick - COLUMNS] = 0;
}

static UBYTE send_home(UBYTE pick) {
    UBYTE card = source_card(pick);
    if (!card || cells.home[SUIT(card)] + 1u != RANK(card)) return 0;
    take_source(pick);
    cells.home[SUIT(card)] = RANK(card);
    ++cells.sent;
    prism_sfx(PRISM_SFX_SCORE);
    draw_slot(FREE_CELLS + SUIT(card));
    draw_pick(pick);
    draw_counter();
    return 1;
}

static UBYTE to_free_cell(UBYTE pick, UBYTE cell) {
    if (cells.free[cell] || pick == COLUMNS + cell) return 0;
    cells.free[cell] = source_card(pick);
    take_source(pick);
    draw_pick(pick);
    draw_slot(cell);
    return 1;
}

static UBYTE to_column(UBYTE pick, UBYTE dest) {
    UBYTE count, height = cells.height[dest];
    if (pick == dest) return 0;
    UBYTE room = capacity(dest);
    if (pick < COLUMNS) {
        UBYTE run = run_length(pick);
        if (!height) count = run < room ? run : room;
        else {
            /* Move the part of the run whose top card fits the target. */
            UBYTE target = cells.stack[dest][height - 1u];
            count = 0;
            for (UBYTE n = 1; n <= run; ++n) {
                UBYTE card = cells.stack[pick][cells.height[pick] - n];
                if (RANK(card) + 1u == RANK(target) && (RED(card) ^ RED(target))) {
                    count = n;
                    break;
                }
            }
            if (count > room) count = 0;
        }
        if (!count) return 0;
        UBYTE from = cells.height[pick] - count;
        memcpy(&cells.stack[dest][height], &cells.stack[pick][from], count);
        cells.height[pick] = from;
        cells.height[dest] = height + count;
    } else {
        UBYTE card = cells.free[pick - COLUMNS];
        if (height) {
            UBYTE target = cells.stack[dest][height - 1u];
            if (RANK(card) + 1u != RANK(target) || !(RED(card) ^ RED(target))) return 0;
        }
        cells.stack[dest][height] = card;
        cells.height[dest] = height + 1u;
        cells.free[pick - COLUMNS] = 0;
    }
    draw_pick(pick);
    draw_column(dest);
    return 1;
}

/* A card is safe to send home when no card still out could need to sit on
   it: a 2 or lower, or one whose rank the other color's homes have nearly
   reached. Safe cards go home by themselves, one at a time. */
static UBYTE safe_home(UBYTE card) {
    UBYTE rank = RANK(card), suit = SUIT(card);
    if (cells.home[suit] + 1u != rank) return 0;
    if (rank <= 2u) return 1;
    UBYTE other = (suit & 1u) ^ 1u;
    return cells.home[other] + 1u >= rank && cells.home[other + 2u] + 1u >= rank;
}

static UBYTE auto_home(void) {
    for (UBYTE pick = 0; pick < COLUMNS + FREE_CELLS; ++pick) {
        UBYTE card = source_card(pick);
        if (card && safe_home(card)) return send_home(pick);
    }
    return 0;
}

static UBYTE drop(UBYTE pick) {
    if (cells.row) return to_column(pick, cells.col);
    if (cells.col >= FREE_CELLS) return send_home(pick);
    return to_free_cell(pick, cells.col);
}

static UBYTE finish(UBYTE outcome) {
    cells.outcome = outcome;
    cells.hold = RESULT_FRAMES;
    UBYTE old = cells.pick;
    cells.pick = NONE;
    draw_pick(old);
    fill_bkg_rect(1, 0, 13, 1, TABLE);
    text_at(1, 0, outcome == PRISM_CELLS_CLEARED ? "CLEARED" : "TIME UP");
    if (outcome == PRISM_CELLS_CLEARED) prism_sfx(PRISM_SFX_GOAL);
    return outcome == PRISM_CELLS_CLEARED ? PRISM_CELLS_GOAL_MET : PRISM_CELLS_PLAYING;
}

UBYTE prism_cells_tick(UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    if (cells.outcome != PRISM_CELLS_PLAYING) {
        if (ticks >= cells.hold) return cells.outcome;
        cells.hold -= (UBYTE)ticks;
        return PRISM_CELLS_PLAYING;
    }
    if (ticks >= cells.frames) {
        cells.frames = 0;
        draw_clock();
        return finish(PRISM_CELLS_LOST);
    }
    cells.frames -= ticks;
    draw_clock();
    /* Nothing flies home while a card is in hand. */
    if (cells.pick == NONE) {
        if (ticks < cells.auto_wait) cells.auto_wait -= (UBYTE)ticks;
        else {
            cells.auto_wait = AUTO_FRAMES;
            if (auto_home()) {
                draw_place(cells.row, cells.col);
                if (cells.sent >= cells.goal) return finish(PRISM_CELLS_CLEARED);
            }
        }
    }
    UBYTE row = cells.row, col = cells.col;
    if (dir & J_LEFT) col = col ? col - 1u : COLUMNS - 1u;
    else if (dir & J_RIGHT) col = col + 1u == COLUMNS ? 0 : col + 1u;
    else if (dir & J_UP) row = 0;
    else if (dir & J_DOWN) row = 1;
    if (row != cells.row || col != cells.col) {
        UBYTE old_row = cells.row, old_col = cells.col;
        cells.row = row;
        cells.col = col;
        draw_place(old_row, old_col);
        draw_place(row, col);
    }
    UBYTE moved = 0;
    if (pressed & J_A) {
        UBYTE here = cells.row ? cells.col : COLUMNS + cells.col;
        if (cells.pick == NONE) {
            /* Homes are never picked up. */
            if ((cells.row || cells.col < FREE_CELLS) && source_card(here)) {
                cells.pick = here;
                prism_sfx(PRISM_SFX_PICK);
                draw_pick(here);
            } else prism_sfx(PRISM_SFX_REJECT);
        } else {
            UBYTE old = cells.pick;
            cells.auto_wait = AUTO_FRAMES;
            if (old == here || (moved = drop(old))) {
                /* A card sent home already chimed. */
                if (moved && cells.row) prism_sfx(PRISM_SFX_KNOCK);
                else if (old == here) prism_sfx(PRISM_SFX_DROP);
                cells.pick = NONE;
                draw_pick(old);
                draw_place(cells.row, cells.col);
            } else prism_sfx(PRISM_SFX_REJECT);
        }
    } else if (pressed & J_B) {
        if (cells.pick != NONE) {
            UBYTE old = cells.pick;
            cells.pick = NONE;
            draw_pick(old);
        } else if (cells.row || cells.col < FREE_CELLS) {
            moved = send_home(cells.row ? cells.col : COLUMNS + cells.col);
            if (!moved) prism_sfx(PRISM_SFX_REJECT);
        }
    }
    if (moved && cells.sent >= cells.goal) return finish(PRISM_CELLS_CLEARED);
    return PRISM_CELLS_PLAYING;
}
