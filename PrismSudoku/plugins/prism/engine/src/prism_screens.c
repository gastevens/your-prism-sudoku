#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_save.h"
#include "prism_blocks.h"
#include "prism_mines.h"
#include "prism_ski.h"
#include "prism_cells.h"
#include "prism_mahjong.h"
#include "prism_screens.h"
#include "prism_link.h"
#include "prism_transition.h"
#include "prism_face.h"
#include "prism_mini.h"

/* Generated artwork lives in separate auto-banked translation units. */
void prism_load_title(void) BANKED;
void prism_load_library_0(void) BANKED;
void prism_load_library_1(void) BANKED;
void prism_load_library_2(void) BANKED;
void prism_load_library_3(void) BANKED;
void prism_load_guide(void) BANKED;
void prism_load_pause(void) BANKED;
void prism_load_win(void) BANKED;
void prism_load_profiles(void) BANKED;
void prism_load_editor(void) BANKED;
void prism_load_setup(void) BANKED;
void prism_load_timed_pause(void) BANKED;
void prism_load_timed_win(void) BANKED;
void prism_load_insane_guide(void) BANKED;
void prism_load_block_notice(void) BANKED;
void prism_load_mine_notice(void) BANKED;
void prism_load_ski_notice(void) BANKED;
void prism_load_cells_notice(void) BANKED;
void prism_load_mahjong_notice(void) BANKED;
void prism_load_block_end(void) BANKED;
void prism_load_block_records(void) BANKED;
void prism_load_books(void) BANKED;
void prism_load_submit(void) BANKED;
void prism_load_link(void) BANKED;
void prism_load_library_daily(void) BANKED;
void prism_load_library_starter(void) BANKED;
#if PRISM_MINI
void prism_load_mini_mines(void) BANKED;
void prism_load_mini_blocks(void) BANKED;
void prism_load_mini_ski(void) BANKED;
void prism_load_mini_cells(void) BANKED;
void prism_load_mini_mahjong(void) BANKED;
void prism_load_mini_end(void) BANKED;
void prism_load_mini_title_mines(void) BANKED;
void prism_load_mini_title_blocks(void) BANKED;
void prism_load_mini_title_ski(void) BANKED;
void prism_load_mini_title_cells(void) BANKED;
void prism_load_mini_title_mahjong(void) BANKED;
#endif

enum {
    PAGE_BOARD, PAGE_TITLE, PAGE_DAWN, PAGE_TIDE, PAGE_EMBER, PAGE_NOVA, PAGE_STARTER,
    PAGE_GUIDE, PAGE_PAUSE, PAGE_WIN, PAGE_PROFILES, PAGE_EDITOR, PAGE_SETUP,
    PAGE_TIMED_PAUSE, PAGE_TIMED_WIN, PAGE_INSANE_GUIDE, PAGE_BLOCK_NOTICE,
    PAGE_MINE_NOTICE, PAGE_SKI_NOTICE, PAGE_BLOCK_END, PAGE_BLOCK_RECORDS,
    PAGE_LINK_ROLE, PAGE_LINK_WAIT, PAGE_LINK_LOST, PAGE_LINK_SETTLING, PAGE_LINK_RESULT,
    PAGE_SUBMIT, PAGE_DAILY, PAGE_CELLS_NOTICE, PAGE_MAHJONG_NOTICE,
    PAGE_MINI_INTRO, PAGE_MINI_END, PAGE_BOOKS, PAGE_TIP, PAGE_MINI_TITLE
};

/* Large digits take four tiles each. The large S for Starter puzzles has
   its own top half and shares the bottom half of the 3. */
enum { SMALL_FIRST = 170, LARGE_FIRST = 214, LARGE_S = LARGE_FIRST + 40 };
static uint8_t active_page, menu_gray;
static uint8_t menu_line[20];

static void show_page(uint8_t page) {
    static const UWORD neutral_ramp[4] = { RGB(2,2,2), RGB(10,10,10), RGB(22,22,22), RGB(31,31,31) };
    UBYTE gray = prism_vision == PRISM_VISION_GRAYSCALE;
    if (active_page == page && menu_gray == gray) return;
    prism_cover();
    if (gray) {
        for (UBYTE i = 0; i < 8; ++i)
            memcpy(&((UWORD *)BkgPalette)[i * 4], neutral_ramp, sizeof(neutral_ramp));
    } else memcpy(BkgPalette, menu_palettes, sizeof(menu_palettes));
    menu_gray = gray;
    if (active_page == page) return;
    switch (page) {
        case PAGE_TITLE: prism_load_title(); break;
        case PAGE_DAWN: prism_load_library_0(); break;
        case PAGE_TIDE: prism_load_library_1(); break;
        case PAGE_EMBER: prism_load_library_2(); break;
        case PAGE_NOVA: prism_load_library_3(); break;
        case PAGE_STARTER: prism_load_library_starter(); break;
        case PAGE_GUIDE: prism_load_guide(); break;
        case PAGE_PAUSE: prism_load_pause(); break;
        case PAGE_WIN: prism_load_win(); break;
        case PAGE_PROFILES: prism_load_profiles(); break;
        case PAGE_EDITOR: prism_load_editor(); break;
        case PAGE_SETUP: prism_load_setup(); break;
        case PAGE_TIMED_PAUSE: prism_load_timed_pause(); break;
        case PAGE_TIMED_WIN: prism_load_timed_win(); break;
        case PAGE_INSANE_GUIDE: prism_load_insane_guide(); break;
        case PAGE_BLOCK_NOTICE: prism_load_block_notice(); break;
        case PAGE_MINE_NOTICE: prism_load_mine_notice(); break;
        case PAGE_SKI_NOTICE: prism_load_ski_notice(); break;
        case PAGE_CELLS_NOTICE: prism_load_cells_notice(); break;
        case PAGE_MAHJONG_NOTICE: prism_load_mahjong_notice(); break;
        case PAGE_BLOCK_END: prism_load_block_end(); break;
        case PAGE_BLOCK_RECORDS: prism_load_block_records(); break;
        case PAGE_BOOKS: prism_load_books(); break;
        case PAGE_SUBMIT: prism_load_submit(); break;
        case PAGE_DAILY: prism_load_library_daily(); break;
#if PRISM_MINI
        case PAGE_MINI_INTRO:
            switch (PRISM_MINI - 1) {
                case PRISM_CHALLENGE_MINES: prism_load_mini_mines(); break;
                case PRISM_CHALLENGE_BLOCKS: prism_load_mini_blocks(); break;
                case PRISM_CHALLENGE_SKI: prism_load_mini_ski(); break;
                case PRISM_CHALLENGE_CELLS: prism_load_mini_cells(); break;
                default: prism_load_mini_mahjong(); break;
            }
            break;
        case PAGE_MINI_END: prism_load_mini_end(); break;
        case PAGE_MINI_TITLE:
            switch (PRISM_MINI - 1) {
                case PRISM_CHALLENGE_MINES: prism_load_mini_title_mines(); break;
                case PRISM_CHALLENGE_BLOCKS: prism_load_mini_title_blocks(); break;
                case PRISM_CHALLENGE_SKI: prism_load_mini_title_ski(); break;
                case PRISM_CHALLENGE_CELLS: prism_load_mini_title_cells(); break;
                default: prism_load_mini_title_mahjong(); break;
            }
            break;
#endif
        case PAGE_LINK_ROLE: case PAGE_LINK_WAIT: case PAGE_LINK_LOST:
        case PAGE_LINK_SETTLING: case PAGE_LINK_RESULT: prism_load_link(); break;
        default:
            VBK_REG = 1;
            fill_bkg_rect(0, 0, 20, 18, 0);
            VBK_REG = 0;
            fill_bkg_rect(0, 0, 20, 18, SMALL_FIRST);
            break;
    }
    if (page != PAGE_TITLE && (active_page == PAGE_BOARD || active_page == PAGE_TITLE)) {
        set_bkg_data(SMALL_FIRST, sizeof(small_glyphs) / 16, small_glyphs);
        set_bkg_data(LARGE_FIRST, sizeof(large_digits) / 16, large_digits);
        VBK_REG = 1;
        set_bkg_data(0, sizeof(profile_icons) / 16, profile_icons);
        VBK_REG = 0;
    }
    active_page = page;
}

static uint8_t glyph(char ch) {
    if (ch >= '0' && ch <= '9') return SMALL_FIRST + 1 + ch - '0';
    if (ch >= 'A' && ch <= 'Z') return SMALL_FIRST + 11 + ch - 'A';
    if (ch == '/') return SMALL_FIRST + 37;
    if (ch == '<') return SMALL_FIRST + 38;
    if (ch == '>') return SMALL_FIRST + 39;
    if (ch == '-') return SMALL_FIRST + 40;
    if (ch == '.') return SMALL_FIRST + 41;
    if (ch == ':') return SMALL_FIRST + 42;
    if (ch == '^') return SMALL_FIRST + 43;
    return SMALL_FIRST;
}

/* All dynamic regions are on a flat ink background. Setting attributes here
   also clears any flipped-map bits from the deduplicated base illustration. */
static void label(uint8_t x, uint8_t y, const char *str, uint8_t width, uint8_t palette) {
    uint8_t i;
    memset(menu_line, palette, width);
    VBK_REG = 1;
    set_bkg_tiles(x, y, width, 1, menu_line);
    VBK_REG = 0;
    for (i = 0; i < width; ++i) {
        menu_line[i] = glyph(*str);
        if (*str) ++str;
    }
    set_bkg_tiles(x, y, width, 1, menu_line);
}

static void three_digits(UWORD value, char *out) {
    out[0] = '0' + value / 100;
    out[1] = '0' + (value / 10) % 10;
    out[2] = '0' + value % 10;
    out[3] = 0;
}

/* Starter puzzles are named S01 to S32. The other books keep 001 to 128. */
static void level_name(UBYTE level, char *out) {
    if (PRISM_IS_STARTER(level)) {
        three_digits(level - PRISM_STARTER_FIRST + 1u, out);
        out[0] = 'S';
    } else three_digits(level + 1u, out);
}

static uint8_t book_of(UBYTE level) {
    return PRISM_IS_STARTER(level) ? 4 : level >> 5;
}

static void large_text(uint8_t x, uint8_t y, const char *text, uint8_t palette) {
    uint8_t i, digit;
    memset(menu_line, palette, 12);
    VBK_REG = 1;
    set_bkg_tiles(x, y, 6, 2, menu_line);
    VBK_REG = 0;
    for (i = 0; i < 3; ++i) {
        digit = LARGE_FIRST + 4 * (text[i] == 'S' ? 3 : text[i] - '0');
        menu_line[i * 2] = text[i] == 'S' ? LARGE_S : digit;
        menu_line[i * 2 + 1] = text[i] == 'S' ? LARGE_S + 1 : digit + 1;
        menu_line[6 + i * 2] = digit + 2;
        menu_line[6 + i * 2 + 1] = digit + 3;
    }
    set_bkg_tiles(x, y, 6, 2, menu_line);
}

static void large_number(uint8_t x, uint8_t y, UWORD value, uint8_t palette) {
    char text[4];
    three_digits(value, text);
    large_text(x, y, text, palette);
}

static void completion_count(uint8_t x, uint8_t y, uint8_t count, uint8_t compact) {
    char text[12];
    three_digits(count, text);
    strcpy(text + 3, compact ? "/160" : "/160 WON");
    label(x, y, text, compact ? 7 : 11, 0);
}

static void avatar(UBYTE x, UBYTE y, UBYTE icon) {
    static const UBYTE icon_palette[] = {5, 7, 4, 3, 1, 2, 6, 3, 0};
    UBYTE i;
    memset(menu_line, 0x08 | icon_palette[icon], 4);
    VBK_REG = 1;
    set_bkg_tiles(x, y, 2, 2, menu_line);
    VBK_REG = 0;
    for (i = 0; i < 4; ++i) menu_line[i] = icon * 4 + i;
    set_bkg_tiles(x, y, 2, 2, menu_line);
}

static void draw_number(UBYTE x, UBYTE y, uint32_t value, UBYTE width) {
    char digits[11];
    UBYTE i = 10;
    digits[i] = 0;
    do {
        digits[--i] = '0' + value % 10u;
        value /= 10u;
    } while (value);
    label(x, y, digits + i, width, 3);
}

static void clock_label(UBYTE x, UBYTE y, UWORD seconds, UBYTE best) {
    char clock[9];
    UBYTE i = 0;
    UBYTE hours = seconds / 3600u;
    UBYTE minutes = (seconds / 60u) % 60u;
    if (best && !seconds) {
        label(x, y, "--:--", 8, 2);
        return;
    }
    if (hours) {
        if (hours >= 10u) clock[i++] = '0' + hours / 10u;
        clock[i++] = '0' + hours % 10u;
        clock[i++] = ':';
    }
    clock[i++] = '0' + minutes / 10u;
    clock[i++] = '0' + minutes % 10u;
    clock[i++] = ':';
    seconds %= 60u;
    clock[i++] = '0' + seconds / 10u;
    clock[i++] = '0' + seconds % 10u;
    clock[i] = 0;
    label(x, y, clock, 8, best ? 2 : 0);
}

void prism_title(void) BANKED {
    show_page(PAGE_TITLE);
}

void prism_profiles(UBYTE slot) BANKED {
    UBYTE i, y;
    show_page(PAGE_PROFILES);
    for (i = 0; i < 4; ++i) {
        y = 4 + i * 3;
        label(1, y + 1, i == slot ? ">" : "", 1, 2);
        avatar(3, y, prism_profile_used[i] ? prism_icons[i] : 8);
        label(6, y + 1, prism_profile_used[i] ? (const char *)prism_names[i] : "NEW PROFILE",
              11, i == slot ? 2 : 0);
    }
}

void prism_editor(const char *name, UBYTE icon, UBYTE field, UBYTE remove) BANKED {
    UBYTE i, x;
    show_page(PAGE_EDITOR);
    for (i = 0; i < 6; ++i) {
        x = 3 + i * 2;
        label(x, 7, name + i, 1, i == field ? 2 : 0);
        label(x, 9, i == field ? "^" : "", 1, 2);
    }
    avatar(16, 6, icon);
    label(16, 9, field == 6 ? "^" : "", 1, 2);
    label(1, 17, remove == 2 ? "SELECT AGAIN DELETE" : remove ? "SELECT DELETE" : "", 19, remove == 2 ? 3 : 0);
}

static const char *tile_style(UBYTE unnumbered) {
    if (prism_vision == PRISM_VISION_GRAYSCALE) return "SYMBOLS";
    if (prism_vision == PRISM_VISION_ORIGINAL) return unnumbered ? "COLORS" : "NUMBERS";
    return unnumbered ? "WORDS" : "NUMBERS";
}

void prism_setup(UBYTE row, UBYTE unnumbered, UBYTE timed) BANKED {
    static const char * const displays[] = {
        "ORIGINAL", "DEUTERANOPIA", "PROTANOPIA", "TRITANOPIA", "GRAYSCALE"
    };
    UBYTE i;
    show_page(PAGE_SETUP);
    avatar(2, 3, prism_icons[prism_active_profile]);
    label(5, 3, prism_names[prism_active_profile], 6, 0);
    /* The release this cartridge was built from, for bug reports. */
    label(15, 3, PRISM_VERSION, 4, 3);
    label(1, 5, timed ? "HIGH SCORE" : "CLASSIC SCORE", 14, 0);
    draw_number(15, 5, timed ? prism_high_score : prism_classic_score, 5);
    for (i = SETUP_SOLO; i <= SETUP_SOUND; ++i) label(1, 7 + i * 2, i == row ? ">" : "", 1, 2);
    label(2, 7, "SOLO PLAY", 9, row == SETUP_SOLO ? 2 : 0);
    label(11, 7, row == SETUP_LINK ? ">" : "", 1, 2);
    label(12, 7, "LINK 2P", 7, row == SETUP_LINK ? 2 : 0);
    label(8, 9, tile_style(unnumbered), 11, 2);
    label(8, 11, timed ? "TIME ATTACK" : "CLASSIC", 11, 2);
    label(8, 13, displays[prism_vision], 12, 2);
    label(8, 15, prism_insane ? "INSANE" : "SANE", 11, 2);
    label(8, 17, prism_muted ? "OFF" : prism_music_off ? "FX" : "ON", 3, 2);
}

void prism_link_menu(UBYTE page, UBYTE selection, UBYTE race, UBYTE minutes) BANKED {
    static const char * const races[PRISM_RACE_BOOKS * 2] = {
        "< DAWN 001 >", "< DAWN REMIX >", "< TIDE 033 >", "< TIDE REMIX >",
        "< EMBER 065 >", "< EMBER REMIX >", "< NOVA 097 >", "< NOVA REMIX >",
        "< STARTER S01 >", "< STARTER REMIX >"
    };
    show_page(PAGE_LINK_ROLE + page);
    if (page == PRISM_MATCH_ROLE) {
        label(1, 3, "HOST ON ONE SYSTEM", 18, 0);
        label(1, 5, "GUEST ON THE OTHER", 18, 0);
        label(2, 7, selection ? "  HOST" : "> HOST", 16, 2);
        label(2, 9, selection ? "> GUEST" : "  GUEST", 16, 2);
        /* The host picks where the race starts; the guest follows. */
        label(1, 11, selection ? "HOST PICKS RACE" : races[PRISM_RACE_BOOK(race) * 2u + (race >> 3)], 18,
              selection ? 0 : 3);
        /* The host also sets the race length: 3, 5 or 10 minutes. */
        char line[19] = "05:00  MOST SOLVED";
        line[0] = '0' + minutes / 10u;
        line[1] = '0' + minutes % 10u;
        label(1, 12, selection ? "MOST SOLVED WINS" : line, 18, 3);
        label(1, 14, "TIES USE BOX SCORE", 18, 0);
        label(1, 15, selection ? "" : "SEL RACE TIME", 18, 0);
        label(1, 16, "A CHOOSE   B BACK", 18, 0);
    } else if (page == PRISM_MATCH_WAIT) {
        label(1, 4, selection ? "GUEST READY" : "HOST READY", 18, 3);
        label(1, 7, selection ? "WAITING FOR HOST" : "WAITING FOR GUEST", 18, 0);
        label(1, 10, "CONNECT LINK CABLE", 18, 0);
        label(1, 12, "NEEDS TWO SYSTEMS", 18, 2);
        label(1, 16, "B BACK", 18, 2);
    } else if (page == PRISM_MATCH_LOST) {
        label(1, 4, "LINK LOST", 18, 3);
        label(1, 7, "CHECK THE CABLE", 18, 0);
        label(1, 16, "B BACK", 18, 2);
    } else {
        label(1, 4, "TIME UP", 18, 3);
        label(1, 7, "COMPARING SCORES", 18, 0);
    }
}

void prism_link_result(UBYTE mine, UWORD my_score, UBYTE theirs, UWORD their_score) BANKED {
    UBYTE win = mine > theirs || (mine == theirs && my_score > their_score);
    UBYTE tie = mine == theirs && my_score == their_score;
    show_page(PAGE_LINK_RESULT);
    label(1, 4, tie ? "DRAW" : win ? "YOU WIN" : "YOU LOSE", 18, 3);
    label(1, 7, "       YOU   RIVAL", 18, 0);
    label(1, 9, "SOLVED", 6, 0);
    draw_number(8, 9, mine, 5);
    draw_number(14, 9, theirs, 5);
    label(1, 11, "SCORE", 6, 0);
    draw_number(8, 11, my_score, 5);
    draw_number(14, 11, their_score, 5);
    label(1, 16, "B BACK", 18, 2);
}

void prism_block_records(UBYTE practice_game, UBYTE practice_size, UBYTE result) BANKED {
    static const char * const games[PRISM_CHALLENGE_COUNT] = {
        "< MINESWEEPER >", "< BLOCK RUN >", "< PRISM SKI >", "< FREE CELL >", "< MAHJONG >"
    };
    show_page(PAGE_BLOCK_RECORDS);
    avatar(2, 3, prism_icons[prism_active_profile]);
    label(5, 3, prism_names[prism_active_profile], 6, 0);
    char number[4];
    UBYTE bests = 0;
    draw_number(15, 7, prism_blocks_best, 5);
    draw_number(12, 9, prism_blocks_total, 8);
    three_digits(prism_total, number);
    label(13, 11, number, 3, 3);
    label(16, 11, "/160", 4, 0);
    /* A puzzle counts once for any Time Attack best: numbers, colors or Insane. */
    for (UBYTE level = 0; level < PRISM_LEVELS; ++level)
        if (prism_best(level, 0, 0) || prism_best(level, 1, 0) || prism_best(level, 0, 1)) ++bests;
    three_digits(bests, number);
    label(16, 13, number, 3, 3);
    label(12, 3, "^ BOOKS", 7, 2);
    static const char * const sizes[PRISM_PRACTICE_SIZES] = {
        "A PLAY  ^ 1 BOX", "A PLAY  ^ 3 BOXES", "A PLAY  ^ 6 BOXES", "A PLAY  ^ 9 BOXES", "A PLAY  ^ FULL"
    };
    /* The small font has no down arrow: flip its up arrow. */
    static const UBYTE flipped = 0x40u;
    if (result == PRISM_PRACTICE_NONE) {
        /* The fastest full game of the minigame on show. */
        UWORD best = prism_practice_best(practice_game);
        char text[10] = "BEST -:--";
        if (best) {
            if (best > 599u) best = 599u;
            text[5] = '0' + best / 60u;
            text[7] = '0' + (best % 60u) / 10u;
            text[8] = '0' + best % 10u;
        }
        label(10, 15, text, 9, 2);
    } else label(10, 15, result == PRISM_PRACTICE_BEST ? "NEW BEST" : result == PRISM_PRACTICE_WON ? "CLEARED" : "TRY AGAIN",
                 9, 3);
    label(1, 16, games[practice_game], 18, 2);
    label(1, 17, sizes[practice_size < PRISM_PRACTICE_SIZES ? practice_size : 1], 18, 0);
    VBK_REG = 1;
    set_bkg_tiles(9, 17, 1, 1, &flipped);
    VBK_REG = 0;
}

/* A tip before each of the first Starter puzzles, on a plain page. The
   small font has no commas or apostrophes. */
void prism_starter_tip(UBYTE tip) BANKED {
    static const char * const lines[PRISM_STARTER_TIPS][5] = {
        { "EVERY ROW", "EVERY COLUMN AND", "EVERY 3X3 BOX", "HOLDS EACH PIECE", "EXACTLY ONCE." },
        { "FIND A ROW COLUMN", "OR BOX WITH ONE", "GAP LEFT. THE", "MISSING PIECE", "GOES THERE." },
        { "PICK A PIECE AND A", "BOX THAT LACKS IT.", "ROWS AND COLUMNS", "THAT HAVE IT RULE", "OUT CELLS THERE." },
        { "WHEN STUCK OPEN", "THE PICKER AND", "PRESS SELECT TO", "PENCIL A NOTE.", "" },
        { "IN SANE UP AND", "DOWN IN THE PICKER", "SKIP PIECES THAT", "CANNOT GO THERE.", "" }
    };
    char title[16] = "STARTER TIP 1/5";
    if (tip >= PRISM_STARTER_TIPS) tip = 0;
    title[12] = '1' + tip;
    show_page(PAGE_TIP);
    label(1, 2, title, 18, 3);
    for (UBYTE i = 0; i < 5u; ++i) label(1, 5u + 2u * i, lines[tip][i], 18, 0);
    label(1, 16, "A START    B BACK", 18, 2);
}

/* Records > Books: a square per puzzle, sixteen to a row and two rows per
   book. Nine tiles cover every pair of neighbors: to do, solved, or solved
   with an Insane best. */
enum { SQUARE_TILES = 120 };

void prism_books(void) BANKED {
    static const UBYTE firsts[5] = { PRISM_STARTER_FIRST, 0, 32, 64, 96 };
    static const UBYTE slots[5] = { 5, 1, 2, 3, 4 };
    UBYTE tile[16];
    show_page(PAGE_BOOKS);
    for (UBYTE pair = 0; pair < 9u; ++pair) {
        for (UBYTE y = 0; y < 8u; ++y) {
            UBYTE lo = 0, hi = 0;
            for (UBYTE half = 0; half < 2u; ++half) {
                UBYTE state = half ? pair % 3u : pair / 3u, shift = half ? 3u : 7u;
                if (y < 1u || y > 6u) continue;
                if (state) {
                    hi |= 7u << (shift - 2u);
                    if (state == 2u) lo |= 7u << (shift - 2u);
                } else lo |= (y == 1u || y == 6u ? 7u : 5u) << (shift - 2u);
            }
            tile[2u * y] = lo;
            tile[2u * y + 1u] = hi;
        }
        set_bkg_data(SQUARE_TILES + pair, 1, tile);
    }
    for (UBYTE book = 0; book < 5u; ++book) {
        UBYTE row = 3u + 3u * book, solved = 0, state[32];
        char count[6];
        for (UBYTE i = 0; i < 32u; ++i) {
            UBYTE level = firsts[book] + i;
            state[i] = prism_best(level, 0, 1) ? 2u : (prism_status[level] & PRISM_CLEARED) ? 1u : 0u;
            if (state[i]) ++solved;
        }
        for (UBYTE half = 0; half < 2u; ++half) {
            for (UBYTE x = 0; x < 8u; ++x) {
                UBYTE i = half * 16u + x * 2u;
                menu_line[x] = SQUARE_TILES + state[i] * 3u + state[i + 1u];
            }
            set_bkg_tiles(9, row + half, 8, 1, menu_line);
            memset(menu_line, slots[book], 8);
            VBK_REG = 1;
            set_bkg_tiles(9, row + half, 8, 1, menu_line);
            VBK_REG = 0;
        }
        count[0] = '0' + solved / 10u;
        count[1] = '0' + solved % 10u;
        count[2] = '/';
        count[3] = '3';
        count[4] = '2';
        count[5] = 0;
        label(2, row + 1u, count, 5, 2);
    }
}

void prism_challenge_notice(UBYTE reason, UBYTE challenge, UWORD clears, UBYTE unready_boxes) BANKED {
    UWORD goal;
    const char *unit;
    if (challenge == PRISM_CHALLENGE_MINES) {
        show_page(PAGE_MINE_NOTICE);
        goal = prism_mine_goal(unready_boxes, clears);
        unit = "SAFE GOAL";
    } else if (challenge == PRISM_CHALLENGE_SKI) {
        show_page(PAGE_SKI_NOTICE);
        goal = prism_ski_goal(unready_boxes, clears);
        unit = "METER GOAL";
    } else if (challenge == PRISM_CHALLENGE_CELLS) {
        show_page(PAGE_CELLS_NOTICE);
        goal = prism_cell_goal(unready_boxes, clears);
        unit = "CARD GOAL";
    } else if (challenge == PRISM_CHALLENGE_MAHJONG) {
        show_page(PAGE_MAHJONG_NOTICE);
        goal = prism_pair_goal(unready_boxes, clears);
        unit = "PAIR GOAL";
    } else {
        show_page(PAGE_BLOCK_NOTICE);
        goal = prism_block_line_goal(clears, unready_boxes);
        unit = "LINE GOAL";
    }
    label(1, 3, reason == PRISM_TIMEOUT ? "TIME RAN OUT" : "GRID HAS ERRORS", 18, 3);
    draw_number(14, 5, unready_boxes, 5);
    draw_number(14, 7, clears, 5);
    label(1, 9, unit, 11, 2);
    draw_number(14, 9, goal, 5);
}

/* Why a minigame was lost. Prism Ski names what the skier ran into. */
static const char *ending(UBYTE challenge) {
    static const char * const endings[PRISM_CHALLENGE_COUNT] = {
        "YOU HIT A MINE", "STACK HIT THE TOP", "YOU HIT A TREE",
        "THE CLOCK RAN OUT", "THE CLOCK RAN OUT"
    };
    if (challenge == PRISM_CHALLENGE_SKI && prism_ski_crash == PRISM_SKI_SKIER) return "YOU HIT A SKIER";
    if (challenge == PRISM_CHALLENGE_SKI && prism_ski_crash == PRISM_SKI_TRICK) return "TRICK NOT FINISHED";
    return endings[challenge];
}

void prism_challenge_end(UBYTE challenge, UWORD wins) BANKED {
    show_page(PAGE_BLOCK_END);
    label(1, 4, ending(challenge), 18, 3);
    draw_number(14, 10, wins, 5);
    draw_number(14, 12, prism_blocks_best, 5);
}

#if PRISM_MINI
/* A standalone mini plays round after round. Each round won raises the goal
   the way a won challenge does in Insane, starting from three boxes. */
void prism_mini_intro(UWORD round) BANKED {
    static const char * const units[PRISM_CHALLENGE_COUNT] = {
        "SAFE GOAL", "LINE GOAL", "METER GOAL", "CARD GOAL", "PAIR GOAL"
    };
    UBYTE game = PRISM_MINI - 1;
    UWORD clears = round - 1u, goal;
    if (game == PRISM_CHALLENGE_MINES) goal = prism_mine_goal(PRISM_MINI_BOXES, clears);
    else if (game == PRISM_CHALLENGE_BLOCKS) goal = prism_block_line_goal(clears, PRISM_MINI_BOXES);
    else if (game == PRISM_CHALLENGE_SKI) goal = prism_ski_goal(PRISM_MINI_BOXES, clears);
    else if (game == PRISM_CHALLENGE_CELLS) goal = prism_cell_goal(PRISM_MINI_BOXES, clears);
    else goal = prism_pair_goal(PRISM_MINI_BOXES, clears);
    show_page(PAGE_MINI_INTRO);
    draw_number(14, 5, round, 5);
    label(1, 7, units[game], 11, 2);
    draw_number(14, 7, goal, 5);
}

/* The mini's own title: its art, the best run and a blinking prompt. */
void prism_mini_title(UWORD best) BANKED {
    show_page(PAGE_MINI_TITLE);
    label(4, 13, "BEST RUN", 8, 2);
    draw_number(13, 13, best, 3);
    prism_mini_blink(1);
}

void prism_mini_blink(UBYTE on) BANKED {
    label(5, 15, on ? "PRESS START" : "", 11, 0);
}

void prism_mini_end(UWORD wins) BANKED {
    show_page(PAGE_MINI_END);
    label(1, 4, ending(PRISM_MINI - 1), 18, 3);
    draw_number(14, 10, wins, 5);
    draw_number(14, 12, prism_blocks_best, 5);
}
#endif

void prism_library(UBYTE level, UBYTE cleared, UBYTE progress, UBYTE total,
                   UBYTE unnumbered, UBYTE timed, UWORD best) BANKED {
    static const char * const insane_clock[] = {
        "4:00 CLOCK", "6:00 CLOCK", "8:00 CLOCK", "10:00 CLOCK", "3:00 CLOCK"
    };
    uint8_t book = book_of(level);
    char name[4];
    const char *status = "UNPLAYED";
    show_page(PAGE_DAWN + book);
    if (cleared) status = "SOLVED";
    if (progress && !prism_insane) status = cleared ? "REPLAY" : "IN PROGRESS";
    level_name(level, name);
    large_text(1, 12, name, book + 1);
    const char *heading = timed ? "BEST TIME" : "STATUS";
    if (!timed && prism_vision != PRISM_VISION_ORIGINAL) heading = tile_style(unnumbered);
    if (!timed && prism_insane) heading = "INSANE";
    label(9, 10, heading, 10, 0);
    /* For Insane, progress means a run left through Level Select. */
    label(1, 16, progress && prism_insane ? "A RESUME   B SETUP" : timed || prism_insane ? "A NEW RUN  B SETUP"
          : "A PLAY     B SETUP", 18, 0);
    if (timed) {
        clock_label(9, 12, best, 1);
        label(9, 13, prism_insane ? "INSANE" : tile_style(unnumbered), 10, book + 1);
    } else {
        label(9, 12, status, 11, book + 1);
        completion_count(9, 13, total, 0);
    }
    /* Insane opens with 3, 4, 6, 8 or 10 minutes, by book. */
    label(9, 14, prism_insane ? (progress ? "RUN SAVED" : insane_clock[book]) : "", 11, progress ? book + 1 : 0);
}

/* The daily page: the day in large digits, the best time for the current
   difficulty, and the streak that clearing this day would continue. */
void prism_library_daily(UWORD day) BANKED {
    char text[12];
    UWORD last = prism_daily_stat(PRISM_DAILY_LAST);
    UWORD streak = day <= last + 1u ? prism_daily_stat(PRISM_DAILY_STREAK) : 0;
    show_page(PAGE_DAILY);
    large_number(1, 12, day, 7);
    label(9, 10, "BEST TIME", 10, 0);
    clock_label(9, 12, prism_daily_stat(prism_insane ? PRISM_DAILY_BEST_INSANE : PRISM_DAILY_BEST_SANE), 1);
    label(9, 13, day == last ? "SOLVED" : day > last ? "NEW" : "REPLAY", 10, 7);
    strcpy(text, "STREAK ");
    three_digits(streak > 999u ? 999u : streak, text + 7);
    label(9, 14, text, 11, 0);
    label(1, 16, "A NEW RUN  B SETUP", 18, 0);
}

void prism_guide(UBYTE unnumbered, UBYTE timed) BANKED {
    show_page(prism_insane ? PAGE_INSANE_GUIDE : PAGE_GUIDE);
    const char *rule = "PLACE DIGITS 1-9";
    if (prism_vision == PRISM_VISION_GRAYSCALE) rule = "USE NINE SYMBOLS";
    else if (unnumbered) rule = prism_vision == PRISM_VISION_ORIGINAL ? "PLACE NINE COLORS" : "USE NINE WORDS";
    label(1, 3, rule, 18, 2);
    if (!prism_insane) label(1, 15, timed ? "RACE YOUR BEST TIME" : "PROGRESS AUTOSAVED", 19, 2);
}

static const UBYTE pause_menus[3][PRISM_ITEM_COUNT] = {
    { PRISM_ITEM_RESUME, PRISM_ITEM_RESTART, PRISM_ITEM_LIBRARY, PRISM_ITEM_GUIDE },
    { PRISM_ITEM_RESUME, PRISM_ITEM_FILL, PRISM_ITEM_RESTART, PRISM_ITEM_LIBRARY, PRISM_ITEM_GUIDE },
    { PRISM_ITEM_RESUME, PRISM_ITEM_CHECK, PRISM_ITEM_STEP, PRISM_ITEM_FILL, PRISM_ITEM_RESTART,
      PRISM_ITEM_LIBRARY, PRISM_ITEM_GUIDE }
};
static const UBYTE pause_counts[3] = { 4, 5, PRISM_ITEM_COUNT };

UBYTE prism_pause_count(UBYTE menu) BANKED {
    return pause_counts[menu];
}

UBYTE prism_pause_action(UBYTE menu, UBYTE index) BANKED {
    return pause_menus[menu][index];
}

void prism_pause(UBYTE level, UBYTE item, UBYTE timed, UWORD elapsed, UWORD best,
                 UBYTE leave_armed, UBYTE menu, UWORD day) BANKED {
    static const char * const items[PRISM_ITEM_COUNT] = {
        "RESUME", "CHECK", "NEXT STEP", "FILL NOTES", "RESTART", "LEVEL SELECT", "HOW TO PLAY"
    };
    /* The timed page keeps its drawn items on rows 8 to 14. The untimed
       page centres its list in rows 3 to 15. */
    uint8_t i, count = pause_counts[menu], top = timed ? 8 : 3 + PRISM_ITEM_COUNT - count;
    char number[4];
    show_page(timed ? PAGE_TIMED_PAUSE : PAGE_PAUSE);
    if (day) three_digits(day, number);
    else level_name(level, number);
    if (timed) {
        /* A daily run uses the timed page, headed with its day. */
        if (day) label(2, 3, "DAILY  DAY", 12, 0);
        label(14, 3, number, 3, 2);
        clock_label(9, 5, elapsed, 0);
        clock_label(9, 6, best, 1);
    } else {
        label(16, 0, number, 3, 2);
        /* The untimed page lists its items itself. Clear rows a longer
           list used before. */
        for (i = 3; i < 17; ++i) label(2, i, "", 17, 0);
        for (i = 0; i < count; ++i) label(4, top + i * 2, items[pause_menus[menu][i]], 13, 0);
    }
    if (leave_armed == PRISM_ARMED_RESTART) label(1, 17, "A AGAIN TO RESTART", 19, 3);
    else if (leave_armed == PRISM_NOTE_CLEAN) label(1, 17, "NO MISTAKES FOUND", 19, 3);
    else if (leave_armed) label(1, 17, "A AGAIN TO LEAVE", 19, 3);
    else if (prism_insane && !day) label(1, 17, "LEAVING SAVES RUN", 19, timed ? 2 : 3);
    else if (timed) label(1, 17, "LEAVING ENDS RUN", 19, 2);
    else if (prism_insane) label(1, 17, "LEAVING ENDS RUN", 19, 3);
    else label(1, 17, "A CHOOSE    B BACK", 19, 2);
    for (i = 0; i < count; ++i) label(2, top + i * 2, i == item ? ">" : " ", 1, 2);
}

void prism_win(UBYTE level, UBYTE total, UBYTE timed, UWORD elapsed,
               UWORD best, UBYTE record, UWORD day) BANKED {
    char number[4];
    show_page(timed ? PAGE_TIMED_WIN : PAGE_WIN);
    if (timed) {
        label(2, 3, record ? "NEW BEST TIME" : day ? "DAILY PUZZLE" : "TIME ATTACK", 15, record ? 3 : 2);
        avatar(2, 5, prism_icons[prism_active_profile]);
        label(5, 5, prism_names[prism_active_profile], 6, 0);
        if (day) three_digits(day, number);
        else level_name(level, number);
        if (day) label(12, 5, "DAY", 3, 2);
        label(15, 5, number, 3, 0);
        clock_label(9, 8, elapsed, 0);
        clock_label(9, 10, best, 1);
        if (day) {
            /* A daily clear shows the streak where Time Attack shows points. */
            label(2, 12, "STREAK", 7, 2);
            label(2, 13, "", 7, 0);
            draw_number(9, 12, prism_daily_stat(PRISM_DAILY_STREAK), 5);
        } else draw_number(9, 12, prism_run_score(level, elapsed), 5);
    } else {
        level_name(level, number);
        large_text(2, 12, number, book_of(level) + 1);
        completion_count(10, 12, total, 1);
        label(2, 14, "SCORE", 5, 0);
        draw_number(10, 14, prism_classic_score, 5);
    }
    label(2, 16, day ? "A NEXT DAY" : level == 127 ? "A LEVEL SELECT" : "A NEXT LEVEL", 14, 2);
    label(2, 17, "B LEVEL SELECT", 14, 0);
}

void prism_submit_confirm(UBYTE empty_cells) BANKED {
    show_page(PAGE_SUBMIT);
    draw_number(14, 4, empty_cells, 3);
}

void prism_screens_leave(void) BANKED {
    active_page = PAGE_BOARD;
}
