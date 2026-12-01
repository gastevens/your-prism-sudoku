#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_face.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_ski.h"
#include "prism_transition.h"

#define ski prism_render.ski

enum { LANES = 7, FIELD_X = 3, FIELD_Y = 3, FIELD_W = 14, FIELD_H = 13,
       RIDER_Y = 40, GATE_SPACING = 28, RESULT_FRAMES = 75, READY_FRAMES = 45 };
enum { SNOW, RIPPLE, WIND, LEFT_BANK, RIGHT_BANK, TRACK_L, TRACK_R, RULE,
       TREE, HALF_TREE = TREE + 4, GLIDE = HALF_TREE + 6, TUCK = GLIDE + 4,
       CRASH = TUCK + 4, FONT = CRASH + 4 };

/* Course tiles use snow, blue shadow, trim and dark ink, in that order.
   Each 16-pixel figure is stored as two tiles across in reading order. */
static const UBYTE tiles[][16] = {
    { 0 },
    { 0,0, 0,0, 0,0, 0x20,0, 0x1c,0, 1,0, 0,0, 0,0 },
    { 0,0, 0,0, 0,0, 0x0e,0, 0x70,0, 0,0, 0,0, 0,0 },
    { 0x0f,0xf0, 0x07,0xf8, 0x07,0xf8, 0x0f,0xf0, 0x1f,0xe0, 0x1f,0xe0, 0x0f,0xf0, 0x0f,0xf0 },
    { 0xf0,0x0f, 0xe0,0x1f, 0xe0,0x1f, 0xf0,0x0f, 0xf8,0x07, 0xf8,0x07, 0xf0,0x0f, 0xf0,0x0f },
    { 0x08,0, 0x08,0, 0x08,0, 0x08,0, 0x08,0, 0x08,0, 0x08,0, 0x08,0 },
    { 0x10,0, 0x10,0, 0x10,0, 0x10,0, 0x10,0, 0x10,0, 0x10,0, 0x10,0 },
    { 0,0, 0,0, 0,0, 0xff,0, 0,0, 0,0, 0,0, 0,0 },
    /* Pine, aligned. */
    {0x01, 0x01, 0x02, 0x02, 0x03, 0x02, 0x04, 0x07, 0x0e, 0x09, 0x04, 0x07, 0x09, 0x0e, 0x1c, 0x13},
    {0x80, 0x80, 0xc0, 0x40, 0x40, 0xc0, 0x60, 0xa0, 0x30, 0xd0, 0x60, 0xa0, 0xf0, 0x10, 0x58, 0xa8},
    {0x08, 0x0f, 0x11, 0x1e, 0x27, 0x38, 0x70, 0x4e, 0x18, 0x1f, 0x05, 0x01, 0x03, 0x01, 0x01, 0x00},
    {0x30, 0xd0, 0x78, 0x88, 0x04, 0xfc, 0x22, 0xde, 0x58, 0xb8, 0xe0, 0x80, 0xb0, 0x80, 0xf8, 0x00},
    /* Pine, four pixels lower. */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x02, 0x02, 0x03, 0x02, 0x04, 0x07},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x80, 0xc0, 0x40, 0x40, 0xc0, 0x60, 0xa0},
    {0x0e, 0x09, 0x04, 0x07, 0x09, 0x0e, 0x1c, 0x13, 0x08, 0x0f, 0x11, 0x1e, 0x27, 0x38, 0x70, 0x4e},
    {0x30, 0xd0, 0x60, 0xa0, 0xf0, 0x10, 0x58, 0xa8, 0x30, 0xd0, 0x78, 0x88, 0x04, 0xfc, 0x22, 0xde},
    {0x18, 0x1f, 0x05, 0x01, 0x03, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x58, 0xb8, 0xe0, 0x80, 0xb0, 0x80, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* Gliding skier. */
    {0x00, 0x00, 0x01, 0x01, 0x02, 0x03, 0x03, 0x03, 0x06, 0x07, 0x09, 0x0f, 0x14, 0x17, 0x12, 0x13},
    {0xc0, 0xc0, 0x20, 0xe0, 0x20, 0xe0, 0x20, 0x20, 0x60, 0xe0, 0x90, 0xf0, 0x28, 0xe8, 0x48, 0xc8},
    {0x22, 0x23, 0x23, 0x23, 0x42, 0x42, 0x0e, 0x04, 0x0c, 0x08, 0x14, 0x10, 0x1c, 0x1c, 0x0c, 0x00},
    {0x44, 0xc4, 0xc4, 0xc4, 0x42, 0x42, 0x60, 0x20, 0x30, 0x10, 0x28, 0x08, 0x38, 0x38, 0x1c, 0x00},
    /* Tucked skier. */
    {0x00, 0x00, 0x01, 0x01, 0x02, 0x03, 0x03, 0x03, 0x06, 0x07, 0x08, 0x0f, 0x16, 0x1f, 0x09, 0x09},
    {0x00, 0x00, 0xc0, 0xc0, 0x20, 0xe0, 0x20, 0x20, 0x60, 0xe0, 0x10, 0xf0, 0x68, 0xf8, 0x90, 0x90},
    {0x0a, 0x0e, 0x07, 0x07, 0x0e, 0x02, 0x04, 0x04, 0x0c, 0x08, 0x14, 0x10, 0x1c, 0x1c, 0x0c, 0x00},
    {0x50, 0x70, 0xe0, 0xe0, 0x70, 0x40, 0x20, 0x20, 0x30, 0x10, 0x28, 0x08, 0x38, 0x38, 0x1c, 0x00},
    /* Collision. */
    {0x20, 0x21, 0x10, 0x11, 0x0a, 0x09, 0x25, 0x07, 0x12, 0x0f, 0x0c, 0x3f, 0x14, 0x0f, 0x04, 0x7f},
    {0x04, 0x84, 0x08, 0x88, 0x50, 0x90, 0xa4, 0xe0, 0x48, 0xf0, 0x30, 0xfc, 0x28, 0xf0, 0x20, 0xfe},
    {0x04, 0x7f, 0x13, 0x0f, 0x08, 0x07, 0x14, 0x13, 0x22, 0x21, 0x02, 0x00, 0x04, 0x00, 0x00, 0x00},
    {0x20, 0xfe, 0xc8, 0xf0, 0x10, 0xe0, 0x28, 0xc8, 0x44, 0x84, 0x40, 0x00, 0x20, 0x00, 0x00, 0x00},
};

static const UWORD accents[PRISM_VISION_COUNT][2] = {
    {RGB(5,17,15), RGB(29,8,9)},    /* pine and ski jacket */
    {RGB(6,13,22), RGB(30,19,3)},
    {RGB(5,14,22), RGB(30,22,5)},
    {RGB(4,15,15), RGB(27,10,14)},
    {RGB(10,10,10), RGB(16,16,16)}
};

UWORD prism_ski_goal(UBYTE boxes, UWORD cleared) BANKED {
    if (cleared >= 24) return 600;
    UWORD meters = (UWORD)boxes * 50u + cleared * 25u;
    return meters > 600u ? 600u : meters;
}

static UWORD random_word(void) {
    UWORD x = ski.seed;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    return ski.seed = x;
}

/* A stride from one to six visits distinct lanes modulo seven. Two or three
   pines leave four or five lanes open. Even at full tuck the next group is
   visible for over a second and arrives 42 VBlanks after the last one. */
static UBYTE next_gate(UBYTE first) {
    UWORD random = random_word();
    UBYTE lane = first ? LANES / 2 : (UBYTE)random % LANES;
    UBYTE step = 1u + (UBYTE)(random >> 8) % (LANES - 1u);
    UBYTE trees = (random & 0x1000u) ? 3u : 2u;
    UBYTE mask = 0;
    while (trees--) {
        mask |= 1u << lane;
        lane += step;
        if (lane >= LANES) lane -= LANES;
    }
    return mask;
}

static void load_palettes(UBYTE vision) {
    if (vision >= PRISM_VISION_COUNT) vision = PRISM_VISION_ORIGINAL;
    UBYTE gray = vision == PRISM_VISION_GRAYSCALE;
    UWORD ink = gray ? RGB(3,3,3) : RGB(3,6,10);
    UWORD shadow = gray ? RGB(23,23,23) : RGB(21,26,28);
    UWORD snow = gray ? RGB(30,30,30) : RGB(29,30,31);
    UWORD *ramp = (UWORD *)BkgPalette;
    ramp[0] = ink;
    ramp[1] = accents[vision][0];
    ramp[2] = shadow;
    ramp[3] = snow;
    for (UBYTE i = 0; i < 2; ++i) {
        ramp += 4;
        ramp[0] = snow;
        ramp[1] = shadow;
        ramp[2] = accents[vision][i];
        ramp[3] = ink;
    }
}

static void label(UBYTE x, UBYTE y, const char *s) {
    UBYTE ids[18], n = 0;
    while (*s) {
        char c = *s++;
        if (c >= 'A' && c <= 'Z') ids[n++] = FONT + 11u + (c - 'A');
        else if (c == '/') ids[n++] = FONT + 37u;
        else if (c == '<') ids[n++] = FONT + 38u;
        else if (c == '>') ids[n++] = FONT + 39u;
        else ids[n++] = SNOW;
    }
    set_bkg_tiles(x, y, n, 1, ids);
}

static void digits(UBYTE *out, UWORD meters) {
    out[0] = FONT + 1u + meters / 100u;
    out[1] = FONT + 1u + (meters / 10u) % 10u;
    out[2] = FONT + 1u + meters % 10u;
}

/* A tilemap write is VRAM-safe during HBlank, but a changing digit can
   still split across two values if the LCD is scanning its eight rows.
   At the top of the frame, let row 1 finish. The rest of the frame has
   ample time for the small HUD write before the next scan of this row. */
static void wait_for_hud_row(void) {
    while (LY_REG < 16u) { }
}

static void write_distance(void) {
    UBYTE ids[3];
    digits(ids, ski.distance);
    wait_for_hud_row();
    set_bkg_tiles(1, 1, 3, 1, ids);
}

static void write_speed(void) {
    wait_for_hud_row();
    label(14, 1, ski.tucked ? "TUCK " : "GLIDE");
}

static void rider_palette(UBYTE lane, UBYTE palette) {
    VBK_REG = 1;
    fill_bkg_rect(FIELD_X + lane * 2u, RIDER_Y / 8u, 2, 2, palette);
    VBK_REG = 0;
}

static void tree_row(UBYTE *row, UBYTE mask, int16_t top, UBYTE y) {
    int16_t dy = (int16_t)y * 8 - (top & ~7);
    if (!mask || dy < 0 || dy >= (top & 4 ? 24 : 16)) return;
    UBYTE tile = (top & 4 ? HALF_TREE : TREE) + ((UBYTE)dy >> 2);
    for (UBYTE lane = 0; mask; ++lane, mask >>= 1) {
        if (mask & 1) {
            row[2u * lane] = tile;
            row[2u * lane + 1u] = tile + 1u;
        }
    }
}

static void draw_slope(void) {
    /* Every two meters brings the trees four pixels uphill. Three masks
       keep the last passing group and both upcoming groups on screen. */
    int16_t top = 96 - (int16_t)(ski.gate_meters >> 1) * 4;
    for (UBYTE iy = 0; iy < FIELD_H; ++iy) {
        UBYTE row[FIELD_W] = {0};
        UBYTE y = FIELD_Y + iy;
        if (iy & 1) row[(iy * 5u) % FIELD_W] = RIPPLE;
        else if (iy & 2) row[(iy * 3u) % FIELD_W] = WIND;
        tree_row(row, ski.last_gate, top - 56, y);
        tree_row(row, ski.gate, top, y);
        tree_row(row, ski.next_gate, top + 56, y);
        if (y < RIDER_Y / 8u) {
            UBYTE x = 2u * ski.tracks[iy];
            /* Draw tracks on bare snow, leaving passing trees intact. */
            if (row[x] < LEFT_BANK && row[x+1u] < LEFT_BANK) {
                row[x] = TRACK_L;
                row[x+1u] = TRACK_R;
            }
        }
        if (y == RIDER_Y / 8u || y == RIDER_Y / 8u + 1u) {
            UBYTE tile = ski.outcome == PRISM_SKI_LOST ? CRASH : ski.tucked ? TUCK : GLIDE;
            if (y != RIDER_Y / 8u) tile += 2u;
            row[2u * ski.lane] = tile;
            row[2u * ski.lane + 1u] = tile + 1u;
        }
        if (memcmp(ski.drawn[iy], row, FIELD_W)) {
            memcpy(ski.drawn[iy], row, FIELD_W);
            set_bkg_tiles(FIELD_X, y, FIELD_W, 1, row);
        }
    }
}

void prism_ski_open(UWORD goal, UBYTE vision, UWORD seed) BANKED {
    memset(&ski, 0, sizeof(ski));
    ski.seed = seed ? seed : 1;
    ski.goal = goal;
    ski.lane = ski.tracks[0] = ski.tracks[1] = LANES / 2;
    ski.gate = next_gate(1);
    ski.next_gate = next_gate(0);
    memset(ski.drawn, 0xff, sizeof(ski.drawn));
    prism_cover();
    load_palettes(vision);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, 0);
    fill_bkg_rect(FIELD_X - 1, FIELD_Y, FIELD_W + 2, FIELD_H, 1);
    rider_palette(ski.lane, 2);
    set_bkg_data(0, FONT, tiles[0]);
    set_bkg_data(FONT, sizeof(small_glyphs) / 16u, small_glyphs);
    fill_bkg_rect(0, 0, 20, 18, SNOW);
    fill_bkg_rect(1, 2, 18, 1, RULE);
    fill_bkg_rect(1, 17, 18, 1, RULE);
    fill_bkg_rect(FIELD_X - 1, FIELD_Y, 1, FIELD_H, LEFT_BANK);
    fill_bkg_rect(FIELD_X + FIELD_W, FIELD_Y, 1, FIELD_H, RIGHT_BANK);
    label(1, 0, "PRISM SKI");
    label(4, 1, "/");
    UBYTE target[3];
    digits(target, ski.goal);
    set_bkg_tiles(5, 1, 3, 1, target);
    label(8, 1, "M");
    write_distance();
    write_speed();
    /* A short READY beat lets the player see the first trees. */
    label(1, 16, "READY");
    ski.hold = READY_FRAMES;
    draw_slope();
}

static void advance_meter(void) {
    ++ski.distance;
    ++ski.gate_meters;
    if (ski.gate_meters == GATE_SPACING) {
        if (ski.gate & (1u << ski.lane)) ski.outcome = PRISM_SKI_LOST;
        ski.last_gate = ski.gate;
        ski.gate = ski.next_gate;
        ski.next_gate = next_gate(0);
        ski.gate_meters = 0;
    }
    if (!(ski.distance & 3u)) {
        ski.tracks[0] = ski.tracks[1];
        ski.tracks[1] = ski.lane;
    }
    if (ski.outcome == PRISM_SKI_PLAYING && ski.distance >= ski.goal)
        ski.outcome = PRISM_SKI_CLEARED;
}

UBYTE prism_ski_tick(UBYTE held, UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    (void)pressed;
    if (ski.outcome == PRISM_SKI_PLAYING && ski.hold) {
        if (ticks < ski.hold) {
            ski.hold -= (UBYTE)ticks;
            return PRISM_SKI_PLAYING;
        }
        ski.hold = 0;
        label(1, 16, "<> STEER  DN TUCK");
        return PRISM_SKI_PLAYING;
    }
    if (ski.outcome != PRISM_SKI_PLAYING) {
        if (ticks >= ski.hold) return ski.outcome;
        ski.hold -= (UBYTE)ticks;
        return PRISM_SKI_PLAYING;
    }
    UBYTE old_lane = ski.lane, old_tuck = ski.tucked;
    UWORD old_distance = ski.distance;
    if ((dir & J_LEFT) && ski.lane) --ski.lane;
    else if ((dir & J_RIGHT) && ski.lane + 1u < LANES) ++ski.lane;
    ski.tucked = !!(held & J_DOWN);
    if (old_lane != ski.lane) {
        rider_palette(old_lane, 1);
        rider_palette(ski.lane, 2);
    }
    if (old_tuck != ski.tucked) write_speed();
    /* A missed update cannot send a gate past the skier unseen. */
    if (ticks > 6) ticks = 6;
    ski.ticks += (UBYTE)ticks * (ski.tucked ? 2u : 1u);
    while (ski.ticks >= 3 && ski.outcome == PRISM_SKI_PLAYING) {
        ski.ticks -= 3u;
        advance_meter();
    }
    if (old_distance != ski.distance) write_distance();
    if ((old_distance >> 1) != (ski.distance >> 1) || old_lane != ski.lane ||
        old_tuck != ski.tucked || ski.outcome != PRISM_SKI_PLAYING) draw_slope();
    if (ski.outcome == PRISM_SKI_PLAYING) return PRISM_SKI_PLAYING;
    fill_bkg_rect(1, 16, 18, 1, SNOW);
    label(1, 16, ski.outcome == PRISM_SKI_LOST ? "CRASH" : "FINISH");
    ski.hold = RESULT_FRAMES;
    return ski.outcome == PRISM_SKI_CLEARED ? PRISM_SKI_GOAL_MET : PRISM_SKI_PLAYING;
}
