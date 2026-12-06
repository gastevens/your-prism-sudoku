#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_board.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_transition.h"
#include "prism_board_art.h"
#include "prism_effects.h"
#include "prism_match.h"
#include "prism_marks.h"

extern volatile OAM_item_t shadow_OAM2[40];

void prism_load_word_tiles(UBYTE palette) BANKED;

#define FACE_MASK       0x3fu
#define RAIL_FACE       20u
#define ERROR_FACE      38u
#define CLOCK_FACE      39u

/* The last eight tile slots hold two independent cursor composites. */
#define GRID_CURSOR_TILE 248u
#define RAIL_CURSOR_TILE 252u

prism_render_t prism_render;
#define board prism_render.board

#define NOTE_STATE  0x80u
#define NOTE_SLOTS  56u
#define NOTE_COLOR  3u
#define NOTE_STORE  240u   /* Bank 1 tiles 240-250 hold 81 two-byte masks. */
#define VRAM_BANK_1 0x08u

/* One bit per cell says whether its VRAM mask is meaningful. */
static UBYTE noted[11];

static UWORD note_mask;

static void note_tile(UINT8 cell, UBYTE *bytes) {
    VBK_REG = 1;
    get_bkg_data(NOTE_STORE + (cell >> 3), 1, bytes);
    VBK_REG = 0;
}

void prism_notes_clear(void) BANKED {
    memset(noted, 0, sizeof(noted));
}

UWORD prism_note_get(UINT8 cell) BANKED {
    UBYTE bytes[16];
    if (!(noted[cell >> 3] & (1u << (cell & 7u)))) return 0;
    note_tile(cell, bytes);
    return bytes[(cell & 7u) << 1] | ((UWORD)bytes[((cell & 7u) << 1) + 1u] << 8);
}

void prism_note_set(UINT8 cell, UWORD mask) BANKED {
    UBYTE bytes[16];
    note_tile(cell, bytes);
    bytes[(cell & 7u) << 1] = (UBYTE)mask;
    bytes[((cell & 7u) << 1) + 1u] = (UBYTE)(mask >> 8);
    VBK_REG = 1;
    set_bkg_data(NOTE_STORE + (cell >> 3), 1, bytes);
    VBK_REG = 0;
    if (mask) noted[cell >> 3] |= 1u << (cell & 7u);
    else noted[cell >> 3] &= ~(1u << (cell & 7u));
    board.drawn[(cell / 9u) * 10u + cell % 9u] = 0xffu;
}

/* Marker sprites, as 8x16 pairs: a corner tab on each copy of the piece in
   focus, and two small arrows in the dark gutters at the right and bottom
   edges of the board that point at the cursor's row and column. */
static const UBYTE mark_tiles[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x40, 0x00, 0x20, 0x40, 0x10, 0x60, 0x08, 0x70, 0x04, 0x78, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x60, 0x00, 0xe0,
    0x00, 0x60, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x70, 0x00, 0xf8,
};
#define MARK_PALETTE 7u
/* The outline is lighter than the board ink, so it never reads as
   lettering. Grayscale keeps every color neutral. */
static const UWORD mark_colors[2][4] = {
    { RGB(0, 0, 0), RGB(6, 8, 13), RGB(31, 31, 31), RGB(31, 31, 31) },
    { RGB(0, 0, 0), RGB(6, 6, 6), RGB(31, 31, 31), RGB(31, 31, 31) },
};
static UBYTE marks_installed;

void prism_marks_install(void) BANKED {
    if (!marks_installed) {
        CRITICAL { add_VBL(prism_marks_vbl); }
        marks_installed = 1;
    }
}
/* What the markers last showed. Re-placing them scans all 81 cells, so it
   only happens when the cursor, the piece in focus or a cell changes; the
   link race redraws on every frame of its box and blast animations. */
static UBYTE marked_cursor, marked_digit, marks_stale;

static void open_marks(UBYTE gray) {
    VBK_REG = 1;
    set_sprite_data(PRISM_MARK_PIECE_TILE, sizeof(mark_tiles) / 16u, mark_tiles);
    VBK_REG = 0;
    memcpy(&SprPalette[MARK_PALETTE], mark_colors[gray], sizeof(mark_colors[0]));
    set_sprite_palette(MARK_PALETTE, 1, mark_colors[gray]);
    prism_marks_install();
}

/* Park one marker in both shadow buffers. Y 0 keeps the slot hidden. */
static void park_mark(UBYTE slot, UBYTE x, UBYTE y) {
    shadow_OAM[slot].x = shadow_OAM2[slot].x = x;
    shadow_OAM[slot].tile = shadow_OAM2[slot].tile = y;
    shadow_OAM[slot].prop = shadow_OAM2[slot].prop = MARK_PALETTE | S_BANK;
}

static void place_marks(const UINT8 *cells, UINT8 cursor, UINT8 digit) {
    UBYTE slot = PRISM_MARK_FIRST + 2u;
    UBYTE row = cursor / 9u, col = cursor % 9u;
    park_mark(PRISM_MARK_FIRST, col * 16u + 13u, 144u);
    park_mark(PRISM_MARK_FIRST + 1u, 149u, row * 16u + 16u);
    for (UBYTE i = 0; digit && i < 81u && slot < PRISM_MARK_FIRST + PRISM_MARK_COUNT; ++i)
        if (cells[i] == digit) park_mark(slot++, (i % 9u) * 16u + 8u, (i / 9u) * 16u + 16u);
    while (slot < PRISM_MARK_FIRST + PRISM_MARK_COUNT) park_mark(slot++, 0, 0);
    prism_marks_tiles = 0;
    prism_marks_on = 1;
    marked_cursor = cursor;
    marked_digit = digit;
    marks_stale = 0;
}

void prism_board_glow(const UINT8 *cells, UINT8 cell, UINT8 units, UINT8 on) BANKED {
    /* One attribute write per unit keeps the glow inside a frame. A
       finished unit has no notes, so its tiles are all in bank 0 and its
       resting palettes follow from its pieces. */
    UBYTE *attrs = board.work.draw.row_ids;
    UBYTE row = cell / 9u, col = cell % 9u;
    for (UBYTE unit = 0; unit < 3u; ++unit) {
        if (!(units & (1u << unit))) continue;
        UBYTE x0 = unit == 0 ? 0 : unit == 1 ? col * 2u : (col / 3u) * 6u;
        UBYTE y0 = unit == 0 ? row * 2u : unit == 1 ? 0 : (row / 3u) * 6u;
        UBYTE w = unit == 0 ? 18u : unit == 1 ? 2u : 6u;
        UBYTE h = unit == 0 ? 2u : unit == 1 ? 18u : 6u;
        UBYTE n = 0;
        for (UBYTE ty = 0; ty < h; ++ty)
            for (UBYTE tx = 0; tx < w; ++tx)
                attrs[n++] = on ? 7u : digit_palette[cells[((y0 + ty) >> 1) * 9u + ((x0 + tx) >> 1)]];
        VBK_REG = 1;
        set_bkg_tiles(x0, y0, w, h, attrs);
        VBK_REG = 0;
    }
}

/* One store tile's eight masks, with cells that hold no notes cleared.
   Returns nonzero if any of them has a note. */
UBYTE prism_notes_tile(UBYTE tile, UBYTE *bytes) BANKED {
    UBYTE any = 0;
    VBK_REG = 1;
    get_bkg_data(NOTE_STORE + tile, 1, bytes);
    VBK_REG = 0;
    for (UBYTE k = 0; k < 8u; ++k) {
        if (!(noted[tile] & (1u << k))) bytes[k << 1] = bytes[(k << 1) + 1u] = 0;
        any |= bytes[k << 1] | bytes[(k << 1) + 1u];
    }
    return any;
}

/* Replace every note at once: 81 masks, padded to 88, become the 11 store
   tiles in one VRAM write. The masks may live in this module's render
   memory, because the caller reopens the board afterwards. */
void prism_notes_replace(UWORD *masks) BANKED {
    memset(noted, 0, sizeof(noted));
    for (UBYTE cell = 0; cell < 88u; ++cell) {
        if (cell >= 81u) masks[cell] = 0;
        else if (masks[cell]) noted[cell >> 3] |= 1u << (cell & 7u);
    }
    VBK_REG = 1;
    set_bkg_data(NOTE_STORE, 11, (const UBYTE *)masks);
    VBK_REG = 0;
}

static void open_link_effects(void) {
    UBYTE corners[5];
    prism_effects_open();
    for (UBYTE face = 0; face < 20; ++face) {
        /* Box dividers only change the bottom and right edges. */
        corners[0] = board.active_faces[face][0][0];
        for (UBYTE gutters = 0; gutters < 4; ++gutters)
            corners[1 + gutters] = board.active_faces[face][gutters][3];
        prism_effects_cache_face(face, corners);
    }
}

void prism_board_open(UBYTE colors_only, UBYTE timed, UBYTE vision) BANKED {
    UBYTE count;
    if (vision >= PRISM_VISION_COUNT) vision = PRISM_VISION_ORIGINAL;
    prism_cover();
    VBK_REG = 0;
    set_bkg_data(0, COMMON_TILE_COUNT, &common_tiles[0][0]);
    if (vision == PRISM_VISION_GRAYSCALE) {
        board.active_tiles = marked_color_tiles;
        count = MARKED_COLOR_TILE_COUNT;
        board.active_faces = marked_color_board_faces;
        board.active_rail = marked_color_rail_faces;
    } else if (vision != PRISM_VISION_ORIGINAL && colors_only) {
        /* Three sets of lettering share the same tile numbers but live in a
           separate ROM bank. Cursor copies read their active tiles from VRAM. */
        board.active_tiles = NULL;
        count = 0;
        board.active_faces = word_board_faces;
        board.active_rail = word_rail_faces;
        prism_load_word_tiles(vision - PRISM_VISION_DEUTERANOPIA);
    } else {
        board.active_tiles = original_tiles;
        count = ORIGINAL_TILE_COUNT;
        board.active_faces = colors_only ? color_board_faces : number_board_faces;
        board.active_rail = colors_only ? color_rail_faces : number_rail_faces;
    }
    if (board.active_tiles) set_bkg_data(COMMON_TILE_COUNT, count, &board.active_tiles[0][0]);
    /* GB Studio fades use the WRAM palette shadow. Link play uses the
       eighth background palette for scorched cells. */
    memcpy(BkgPalette, board_palettes[vision], sizeof(board_palettes[0]));
    if (prism_match_active) open_link_effects();
    else {
        /* A finished row, column or box briefly takes the spare eighth
           palette: the board's own ink on white. */
        UWORD *glow = &((UWORD *)BkgPalette)[4 * 7];
        glow[0] = board_palettes[vision][0][0];
        glow[1] = glow[2] = glow[3] = RGB(31, 31, 31);
    }
    open_marks(vision == PRISM_VISION_GRAYSCALE);
    marks_stale = 1;
    board.current_shade = 0;
    board.timed_mode = timed;
    board.clock_visible = 0;
    board.elapsed = 0;
    if (timed) memcpy(board.clock_map, clock_rail, sizeof(board.clock_map));
    board.fresh = 1;
}

/* The nine given pieces as the open board shows them, without dividers,
   for minigames that borrow the player's pieces. Call it straight after
   prism_board_open: 36 tile ids, then one palette per piece. */
void prism_board_piece_faces(UBYTE *ids, UBYTE *palettes) BANKED {
    for (UBYTE digit = 1; digit <= 9u; ++digit) {
        memcpy(ids + 4u * (digit - 1u), board.active_faces[digit][0], 4);
        palettes[digit - 1u] = digit_palette[digit];
    }
}

void prism_board_shade(UBYTE shade) BANKED {
    if (shade == board.current_shade) return;
    board.current_shade = shade;
    const UWORD *base = (const UWORD *)BkgPalette;
    if (!shade) {
        set_bkg_palette(0, 7, base);
        return;
    }
    UBYTE scale = 8u - shade;
    for (UBYTE i = 0; i < 28; ++i) {
        UWORD color = base[i];
        UBYTE r = ((color & 31u) * scale) >> 3;
        UBYTE g = (((color >> 5) & 31u) * scale) >> 3;
        UBYTE b = ((color >> 10) * scale) >> 3;
        board.work.shaded_palettes[i] = RGB(r, g, b);
    }
    set_bkg_palette(0, 7, board.work.shaded_palettes);
}

static void clock_pair(UINT8 row, UINT8 left, UINT8 right) {
    UINT8 *pair = board.clock_map + (row << 1);
    if (pair[0] == left && pair[1] == right) return;
    pair[0] = left;
    pair[1] = right;
    if (board.clock_visible) {
        VBK_REG = 0;
        set_bkg_tiles(18, row, 2, 1, pair);
    }
}

static void clock_number(UINT8 row, UINT8 value) {
    clock_pair(row, clock_digits[value / 10u], clock_digits[value % 10u]);
}

void prism_board_clock(UWORD seconds) BANKED {
    UBYTE hours;
    if (!board.timed_mode || seconds == board.elapsed) return;
    board.elapsed = seconds;
    hours = seconds / 3600u;
    if (hours) {
        clock_pair(CLOCK_HR_LABEL_ROW, clock_hr[0], clock_hr[1]);
        clock_number(CLOCK_HOURS_ROW, hours);
    } else {
        clock_pair(CLOCK_HR_LABEL_ROW, clock_rail[CLOCK_HR_LABEL_ROW * 2u],
                   clock_rail[CLOCK_HR_LABEL_ROW * 2u + 1u]);
        clock_pair(CLOCK_HOURS_ROW, clock_rail[CLOCK_HOURS_ROW * 2u],
                   clock_rail[CLOCK_HOURS_ROW * 2u + 1u]);
    }
    clock_number(CLOCK_MINUTES_ROW, (seconds / 60u) % 60u);
    clock_number(CLOCK_SECONDS_ROW, seconds % 60u);
}

/* Copy one bank 0 tile's pixels into the work buffer. */
static void tile_pixels(UINT8 id, UBYTE *pixels) {
    if (id < COMMON_TILE_COUNT) memcpy(pixels, common_tiles[id], 16);
    else if (board.active_tiles) memcpy(pixels, board.active_tiles[id - COMMON_TILE_COUNT], 16);
    else {
        VBK_REG = 0;
        get_bkg_data(id, 1, pixels);
    }
}

static void apply_cursor(UBYTE *pixels, UINT8 tile) {
    const UINT8 (*keep)[16] = board.active_tiles ? cursor_keep : word_cursor_keep;
    const UINT8 (*draw)[16] = board.active_tiles ? cursor_draw : word_cursor_draw;
    for (UINT8 byte = 0; byte < 16u; ++byte)
        pixels[byte] = (pixels[byte] & keep[tile][byte]) | draw[tile][byte];
}

static void make_cursor(const UINT8 *tile_ids, UINT8 first) {
    UBYTE *pixels = board.work.draw.cursor_tile;
    for (UINT8 tile = 0; tile < 4u; ++tile) {
        tile_pixels(tile_ids[tile], pixels);
        apply_cursor(pixels, tile);
        board.prepared_ids[tile] = first + tile;
        VBK_REG = 0;
        set_bkg_data(first + tile, 1, pixels);
    }
}

/* Pips are 3x3 squares at pixels 1, 5 and 9 of the 16x16 cell, so none
   crosses an 8x8 tile edge or the box dividers on the right and bottom. */
static void make_notes(UINT8 state, UINT8 gutters, UINT8 cell, UINT8 slot) {
    static const UINT8 pip_x[3] = { 0, 0, 1 }, pip_at[3] = { 1, 5, 1 };
    const UINT8 *ids = board.active_faces[state & FACE_MASK][gutters];
    UBYTE *pixels = board.work.draw.cursor_tile;
    UWORD mask = note_mask;
    UINT8 first = slot << 2;
    for (UINT8 tile = 0; tile < 4u; ++tile) {
        tile_pixels(ids[tile], pixels);
        for (UINT8 digit = 0; digit < 9u; ++digit) {
            if (!(mask & (1u << digit))) continue;
            UINT8 col = digit % 3u, row = digit / 3u;
            if (pip_x[col] != (tile & 1u) || pip_x[row] != (tile >> 1)) continue;
            UINT8 bits = 0xe0u >> pip_at[col];
            for (UINT8 y = pip_at[row]; y < pip_at[row] + 3u; ++y) {
                pixels[y << 1] = (pixels[y << 1] & ~bits) | ((NOTE_COLOR & 1u) ? bits : 0);
                pixels[(y << 1) + 1u] = (pixels[(y << 1) + 1u] & ~bits) | ((NOTE_COLOR & 2u) ? bits : 0);
            }
        }
        if (state & PRISM_BOARD_CURSOR) apply_cursor(pixels, tile);
        board.prepared_ids[tile] = first + tile;
        VBK_REG = 1;
        set_bkg_data(first + tile, 1, pixels);
        VBK_REG = 0;
    }
    board.prepared_palette = digit_palette[0] | VRAM_BANK_1;
}

/* The 16x16 glass pieces each map to four reusable 8x8 hardware tiles.
   Box dividers are part of their tile faces, so they cost no extra space. */
static void prepare(UINT8 state, UINT8 gutters) {
    UINT8 face = state & FACE_MASK;
    UINT8 first_tile = GRID_CURSOR_TILE;
    const UINT8 *ids;

    if (face == ERROR_FACE) {
        ids = error_faces[gutters];
        board.prepared_palette = digit_palette[1];
    } else if (face >= RAIL_FACE) {
        UINT8 rail = face - RAIL_FACE;
        UINT8 digit = rail < 9u ? rail + 1u : rail - 8u;
        ids = board.active_rail[rail];
        board.prepared_palette = digit_palette[digit];
        first_tile = RAIL_CURSOR_TILE;
    } else {
        ids = board.active_faces[face][gutters];
        board.prepared_palette = digit_palette[face < 10u ? face : face - 10u];
    }
    if (state & PRISM_BOARD_CURSOR) make_cursor(ids, first_tile);
    else memcpy(board.prepared_ids, ids, sizeof(board.prepared_ids));
}

static void write_cell(UINT8 x, UINT8 y) {
    UINT8 attrs[4];
    memset(attrs, board.prepared_palette, sizeof(attrs));
    VBK_REG = 1;
    set_bkg_tiles(x, y, 2, 2, attrs);
    VBK_REG = 0;
    set_bkg_tiles(x, y, 2, 2, board.prepared_ids);
}

void prism_board_draw(const UINT8 *cells, const UINT8 *givens,
                      UINT8 cursor, UINT8 choice, UINT8 picking, UINT8 conflict) BANKED {
    UINT8 x, y, cache = 0, cell = 0, slot = 0, note_cell = 0, note_slot = 0;
    UBYTE effects = prism_match_active && prism_effects_plan();
    UBYTE batch = board.fresh && !effects;
    board.clock_visible = board.timed_mode && !picking;
    for (y = 0; y < 9u; ++y) {
        UINT8 lower = (y == 2u || y == 5u || y == 8u) ? 2u : 0u;
        for (x = 0; x < 10u; ++x, ++cache) {
            UINT8 state;
            UBYTE effect = 0, changed_effect = 0;
            UINT8 right = x == 2u || x == 5u || x == 8u;
            if (x == 9u && board.clock_visible) {
                state = CLOCK_FACE;
            } else if (x == 9u) {
                state = RAIL_FACE + y;
                if (y + 1u == choice) {
                    if (picking) state |= PRISM_BOARD_CURSOR;
                    else state += 9u; /* Small rail pip in movement mode. */
                }
            } else {
                if (prism_match_active) {
                    effect = prism_match_desired[cell];
                    changed_effect = prism_match_appearance[cell] != effect;
                    prism_match_appearance[cell] = effect;
                }
                UINT8 value = cells[cell];
                UINT8 chosen = cell == cursor;
                UBYTE has_notes = 0;
                if (!prism_match_active && !givens[cell] && !value && slot < NOTE_SLOTS) {
                    note_mask = prism_note_get(cell);
                    has_notes = note_mask != 0;
                }
                /* While picking, an empty cell with notes keeps showing them;
                   the rail shows the piece being chosen. */
                if (picking && chosen && !givens[cell] && !has_notes) value = choice;
                state = value;
                if (value && !givens[cell]) state += 10u;
                if (!value && ((x >= 3u && x < 6u) != (y >= 3u && y < 6u))) state = 10u;
                if (has_notes) {
                    state |= NOTE_STATE;
                    note_cell = cell;
                    note_slot = slot;
                }
                if (!givens[cell]) ++slot;
                if (chosen) {
                    if (conflict) state = ERROR_FACE;
                    state |= PRISM_BOARD_CURSOR;
                }
                ++cell;
            }
            if (!board.fresh && !changed_effect && board.drawn[cache] == state) continue;
            if (x != 9u && board.drawn[cache] != state) marks_stale = 1;
            board.drawn[cache] = state;
            if (state == CLOCK_FACE) {
                memcpy(board.prepared_ids, board.clock_map + (y << 2), sizeof(board.prepared_ids));
                board.prepared_palette = 0;
            } else if (state & NOTE_STATE) {
                make_notes(state, right | lower, note_cell, note_slot);
            } else {
                prepare(state, right | lower);
            }
            if (effect) {
                prism_effects_write(x, y, state, right | lower, effect);
            } else if (batch) {
                UINT8 position = x << 1;
                board.work.draw.row_ids[position] = board.prepared_ids[0];
                board.work.draw.row_ids[position + 1u] = board.prepared_ids[1];
                board.work.draw.row_ids[position + 20u] = board.prepared_ids[2];
                board.work.draw.row_ids[position + 21u] = board.prepared_ids[3];
                board.work.draw.row_palettes[position] = board.work.draw.row_palettes[position + 1u] = board.prepared_palette;
            } else {
                write_cell(x << 1, y << 1);
            }
        }
        if (batch) {
            VBK_REG = 1;
            set_bkg_tiles(0, y << 1, 20, 1, board.work.draw.row_palettes);
            set_bkg_tiles(0, (y << 1) + 1u, 20, 1, board.work.draw.row_palettes);
            VBK_REG = 0;
            set_bkg_tiles(0, y << 1, 20, 2, board.work.draw.row_ids);
        }
    }
    board.fresh = 0;
    /* Mark the piece being picked, or the piece under the cursor. */
    choice = picking ? choice : cells[cursor];
    if (marks_stale || cursor != marked_cursor || choice != marked_digit)
        place_marks(cells, cursor, choice);
}
