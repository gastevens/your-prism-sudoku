#pragma bank 255

#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "palette.h"
#include "prism_face.h"
#include "prism_marks.h"
#include "prism_render.h"
#include "prism_save.h"
#include "prism_ski.h"
#include "prism_sound.h"
#include "prism_ski_art.h"
#include "prism_transition.h"

#define ski prism_render.ski

extern volatile OAM_item_t shadow_OAM2[40];

/* What ended the last run, for the result page. */
UBYTE prism_ski_crash;

enum { LANES = 7, FIELD_X = 3, FIELD_Y = 3, FIELD_W = 14, FIELD_H = 13,
       RIDER_Y = 40, GATE_SPACING = 28, RESULT_FRAMES = 75, READY_FRAMES = 45,
       MESSAGE_FRAMES = 70 };
enum { SNOW, RIPPLE, WIND, LEFT_BANK, RIGHT_BANK, TRACK_L, TRACK_R, RULE,
       TREE, FLAG = TREE + 10, RAMP = FLAG + 10, FONT = RAMP + 10 };
/* Sprite figures in VRAM bank 1, four tiles each. */
enum { GLIDE = 0, TUCK = 4, CRASH = 8, BACK = 12, SIDE = 16, SHADOW = 20 };
/* Rider, then its shadow, then two slots per skier. */
enum { RIDER_SLOT = 0, SHADOW_SLOT = 2, SKIER_SLOT = 4 };
/* Background palettes: HUD, course, red gate, blue gate. Sprites use
   palette 3 for the rider and 4-6 for the other skiers. */
enum { RED_GATE = 2, BLUE_GATE = 3, RIDER_PALETTE = 3 };

/* Air is counted in course ticks (three per meter), so a jump always spans
   the same stretch of slope. A ramp clears the next row and lands midway
   to the one after; a hop is just long enough to clear one row. */
enum { HOP_AIR = 32, RAMP_AIR = 128, RECOVER = 12, TRICK_FRAMES = 32,
       GATE_BONUS = 5, RUN_BONUS = 10 };
enum { NO_TRICK, SPIN_LEFT, SPIN_RIGHT, FRONT_FLIP, BACK_FLIP };
enum { DOWNHILL, SLALOM };
#define NO_TRACK 0xffu
/* Skier heights are 8.8 fixed-point pixels. The course passes two thirds
   of a pixel each frame at a glide, and twice that in a tuck. */
#define SKIER_TOP (FIELD_Y * 8)
#define SKIER_BOTTOM ((FIELD_Y + FIELD_H) * 8 - 16)
#define GLIDE_PACE 171

static const UWORD accents[PRISM_VISION_COUNT][3] = {
    {RGB(5,17,15), RGB(29,8,9), RGB(5,11,28)},     /* pine, jacket, blue gate */
    {RGB(6,13,22), RGB(30,19,3), RGB(4,9,26)},
    {RGB(5,14,22), RGB(30,22,5), RGB(4,9,26)},
    {RGB(4,15,15), RGB(27,10,14), RGB(6,8,24)},
    {RGB(10,10,10), RGB(16,16,16), RGB(7,7,7)}
};
/* Jackets for the other skiers. */
static const UWORD skier_colors[2][3] = {
    {RGB(30,24,4), RGB(20,9,26), RGB(4,22,20)},
    {RGB(22,22,22), RGB(13,13,13), RGB(19,19,19)}
};
/* A quarter, half, three quarters and five quarters of a glide. */
static const UBYTE skier_speeds[4] = { 43, 85, 128, 213 };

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
static UBYTE pines(UBYTE first) {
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

/* Rows shift toward the skier: 0 was just passed, 1 is next, 2 follows.
   The first rows are pines only. Later rows may be a slalom run of three
   or four gates that alternate sides, or a ramp beside a pine or two. */
static void next_row(void) {
    UBYTE trees = 0, flags = 0, ramps = 0;
    ski.trees[0] = ski.trees[1]; ski.trees[1] = ski.trees[2];
    ski.flags[0] = ski.flags[1]; ski.flags[1] = ski.flags[2];
    ski.ramps[0] = ski.ramps[1]; ski.ramps[1] = ski.ramps[2];
    UWORD random = random_word();
    UBYTE roll = (UBYTE)random % 20u;
    if (!ski.run && ski.rows >= 4u && roll < 4u) {
        ski.run = 3u + ((random >> 8) & 1u);
        ski.run_gap = 1u + (UBYTE)(random >> 9) % (LANES - 2u);
    }
    if (ski.run) {
        UBYTE gap = ski.run_gap;
        flags = (UBYTE)(5u << (gap - 1u));
        ski.run_gap = gap <= 2u ? gap + 2u : gap >= 4u ? gap - 2u : (random & 0x4000u) ? 1u : 5u;
        --ski.run;
    } else if (ski.rows >= 3u && roll < 8u) {
        UBYTE lane = (UBYTE)(random >> 8) % LANES;
        ramps = 1u << lane;
        trees = pines(0) & (UBYTE)~ramps;
        /* Keep at most two pines so the ramp is easy to reach. */
        if (trees & (trees - 1u) & ((trees & (trees - 1u)) - 1u))
            trees &= trees - 1u;
    } else trees = pines(ski.rows == 0);
    ski.trees[2] = trees;
    ski.flags[2] = flags;
    ski.ramps[2] = ramps;
    ++ski.rows;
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
    for (UBYTE i = 0; i < 3; ++i) {
        ramp += 4;
        ramp[0] = snow;
        ramp[1] = shadow;
        ramp[2] = accents[vision][i];
        ramp[3] = ink;
    }
    ramp = (UWORD *)&SprPalette[RIDER_PALETTE];
    for (UBYTE i = 0; i < 4; ++i, ramp += 4) {
        ramp[0] = snow;
        ramp[1] = shadow;
        ramp[2] = i ? skier_colors[gray][i - 1u] : accents[vision][1];
        ramp[3] = ink;
    }
    set_sprite_palette(RIDER_PALETTE, 4, (const UWORD *)&SprPalette[RIDER_PALETTE]);
}

static void label(UBYTE x, UBYTE y, const char *s) {
    UBYTE ids[18], n = 0;
    while (*s && n < 18u) {
        char c = *s++;
        if (c >= 'A' && c <= 'Z') ids[n++] = FONT + 11u + (c - 'A');
        else if (c >= '0' && c <= '9') ids[n++] = FONT + 1u + (c - '0');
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

/* The bottom line shows the controls, alternating every few rows, until a
   gate, trick or landing briefly takes it over. */
static void say(const char *text) {
    fill_bkg_rect(1, 16, 18, 1, SNOW);
    label(1, 16, text);
}

static void show_hint(void) {
    ski.hint = (ski.rows >> 2) & 1u;
    say(ski.hint ? "A JUMP  AIR TRICKS" : "<> STEER  DN TUCK");
}

static void announce(const char *text, UBYTE meters) {
    UBYTE n = 0;
    char line[19];
    while (*text) line[n++] = *text++;
    if (meters) {
        line[n++] = ' ';
        if (meters >= 10u) line[n++] = '0' + meters / 10u;
        line[n++] = '0' + meters % 10u;
        line[n++] = 'M';
    }
    line[n] = 0;
    say(line);
    ski.message = MESSAGE_FRAMES;
}

/* Short square-wave notes on channel 1 leave the board's channel alone. */
static void chirp(UWORD frequency, UBYTE envelope) {
    prism_note(1, frequency, envelope);
}

static void object_row(UBYTE *row, UBYTE *colors, UBYTE k, int16_t top, UBYTE y) {
    UBYTE trees = ski.trees[k], flags = ski.flags[k], ramps = ski.ramps[k];
    if (!(trees | flags | ramps)) return;
    int16_t dy = (int16_t)y * 8 - (top & ~7);
    if (dy < 0 || dy >= (top & 4 ? 24 : 16)) return;
    UBYTE offset = (top & 4 ? 4u : 0u) + ((UBYTE)dy >> 2);
    /* Consecutive rows alternate red and blue gates. */
    UBYTE color = (ski.rows + k) & 1u ? RED_GATE : BLUE_GATE;
    for (UBYTE lane = 0, bit = 1; lane < LANES; ++lane, bit <<= 1) {
        UBYTE tile;
        if (trees & bit) tile = TREE;
        else if (flags & bit) tile = FLAG;
        else if (ramps & bit) tile = RAMP;
        else continue;
        tile += offset;
        row[2u * lane] = tile;
        row[2u * lane + 1u] = tile + 1u;
        if (tile >= FLAG && tile < RAMP) colors[2u * lane] = colors[2u * lane + 1u] = color;
    }
}

static void draw_slope(void) {
    /* Every two meters brings the course four pixels uphill. Three rows
       keep the passed row and both upcoming rows on screen. */
    int16_t top = 96 - (int16_t)(ski.gate_meters >> 1) * 4;
    for (UBYTE iy = 0; iy < FIELD_H; ++iy) {
        UBYTE row[FIELD_W] = {0}, colors[FIELD_W];
        UBYTE y = FIELD_Y + iy;
        memset(colors, 1, sizeof(colors));
        if (iy & 1) row[(iy * 5u) % FIELD_W] = RIPPLE;
        else if (iy & 2) row[(iy * 3u) % FIELD_W] = WIND;
        object_row(row, colors, 0, top - 56, y);
        object_row(row, colors, 1, top, y);
        object_row(row, colors, 2, top + 56, y);
        if (y < RIDER_Y / 8u && ski.tracks[iy] != NO_TRACK) {
            UBYTE x = 2u * ski.tracks[iy];
            /* Draw tracks on bare snow, leaving passing objects intact. */
            if (row[x] < LEFT_BANK && row[x+1u] < LEFT_BANK) {
                row[x] = TRACK_L;
                row[x+1u] = TRACK_R;
            }
        }
        /* Fletcher's checksum notices a changed tile and a moved one. */
        UBYTE a = iy, b = 0;
        for (UBYTE i = 0; i < FIELD_W; ++i) {
            a += row[i] + (colors[i] << 6);
            b += a;
        }
        UWORD sum = a | ((UWORD)b << 8);
        if (ski.drawn[iy] != sum) {
            ski.drawn[iy] = sum;
            VBK_REG = 1;
            set_bkg_tiles(FIELD_X, y, FIELD_W, 1, colors);
            VBK_REG = 0;
            set_bkg_tiles(FIELD_X, y, FIELD_W, 1, row);
        }
    }
}

/* Sprites sit in the board's marker slots. The tile byte of each shadow
   entry holds its Y, and the slot's tile lives in RAM; see prism_marks.c. */
static void put(UBYTE slot, UBYTE x, UBYTE y, UBYTE tile, UBYTE prop) {
    UBYTE i = PRISM_MARK_FIRST + slot;
    shadow_OAM[i].x = shadow_OAM2[i].x = x;
    shadow_OAM[i].tile = shadow_OAM2[i].tile = y;
    shadow_OAM[i].prop = shadow_OAM2[i].prop = prop | S_BANK;
    ski.sprite_tiles[slot] = tile;
}

/* A 16x16 figure is two 8x16 sprites. Mirroring swaps their columns. */
static void figure(UBYTE slot, UBYTE x, UBYTE y, UBYTE tiles, UBYTE prop) {
    UBYTE flip = prop & S_FLIPX ? 2u : 0u;
    put(slot, x + 8u, y + 16u, tiles + flip, prop);
    put(slot + 1u, x + 16u, y + 16u, tiles + (2u - flip), prop);
}

static void hide(UBYTE slot) {
    put(slot, 0, 0, 0, 0);
    put(slot + 1u, 0, 0, 0, 0);
}

/* A parabola peaking at 20 pixels off a ramp and 10 on a hop. */
static UBYTE height(void) {
    UBYTE left = ski.air;
    UWORD arc = (UWORD)left * (UBYTE)(ski.air_len - left) * 5u;
    return (UBYTE)(ski.ramp_air ? arc >> 10 : arc >> 7);
}

static void draw_rider(void) {
    /* Steering slides the rider across to the new lane over a few frames,
       leaning into the turn. Collisions still go by lane. */
    UBYTE goal = ski.lane * 16u, leaning = 0;
    if (ski.rider_x + 4u < goal) { ski.rider_x += 4u; leaning = 1; }
    else if (ski.rider_x > goal + 4u) { ski.rider_x -= 4u; leaning = 2; }
    else ski.rider_x = goal;
    UBYTE x = FIELD_X * 8u + ski.rider_x, y = RIDER_Y, tiles, prop = RIDER_PALETTE;
    if (ski.outcome == PRISM_SKI_LOST) tiles = CRASH;
    else if (ski.trick_frames) {
        UBYTE phase = (UBYTE)(TRICK_FRAMES - ski.trick_frames) >> 3;
        if (ski.trick <= SPIN_RIGHT) {
            static const UBYTE spin[4] = { GLIDE, SIDE, BACK, SIDE };
            tiles = spin[phase];
            if ((phase == 1u) == (ski.trick == SPIN_RIGHT) && tiles == SIDE) prop |= S_FLIPX;
        } else {
            static const UBYTE flip[4] = { TUCK, GLIDE, TUCK, TUCK };
            tiles = flip[phase];
            if (phase == 1u || phase == 2u) prop |= S_FLIPY;
            if (ski.trick == BACK_FLIP && phase == 2u) prop |= S_FLIPX;
        }
    } else if (leaning && !ski.air && !ski.tucked) {
        tiles = SIDE;
        if (leaning == 2u) prop |= S_FLIPX;
    } else tiles = ski.tucked ? TUCK : GLIDE;
    if (ski.air) {
        figure(SHADOW_SLOT, x, y, SHADOW, RIDER_PALETTE);
        y -= height();
    } else hide(SHADOW_SLOT);
    figure(RIDER_SLOT, x, y, tiles, prop);
}

static void draw_skiers(void) {
    for (UBYTE i = 0; i < PRISM_SKIERS; ++i) {
        UBYTE slot = SKIER_SLOT + 2u * i;
        if (!ski.skiers[i].speed) { hide(slot); continue; }
        UBYTE prop = 4u + i;
        if (ski.skiers[i].kind == SLALOM && (ski.skiers[i].phase & 0x20u)) prop |= S_FLIPX;
        figure(slot, FIELD_X * 8u + ski.skiers[i].x, (UBYTE)(ski.skiers[i].y >> 8),
               ski.skiers[i].kind == SLALOM ? GLIDE : TUCK, prop);
    }
}

void prism_ski_open(UWORD goal, UBYTE vision, UWORD seed) BANKED {
    memset(&ski, 0, sizeof(ski));
    ski.seed = seed ? seed : 1;
    ski.goal = goal;
    ski.lane = ski.tracks[0] = ski.tracks[1] = LANES / 2;
    ski.rider_x = ski.lane * 16u;
    prism_ski_crash = PRISM_SKI_TREE;
    next_row();
    next_row();
    ski.spawn = 30;
    memset(ski.drawn, 0xff, sizeof(ski.drawn));
    prism_cover();
    load_palettes(vision);
    VBK_REG = 1;
    fill_bkg_rect(0, 0, 20, 18, 0);
    fill_bkg_rect(FIELD_X - 1, FIELD_Y, FIELD_W + 2, FIELD_H, 1);
    set_sprite_data(0, sizeof(ski_sprite_tiles) / 16u, ski_sprite_tiles[0]);
    VBK_REG = 0;
    set_bkg_data(0, FONT, ski_course_tiles[0]);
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
    for (UBYTE slot = 0; slot < 11u; ++slot) put(slot, 0, 0, 0, 0);
    draw_rider();
    prism_marks_install();
}

static void add_meters(UBYTE meters) {
    ski.distance += meters;
    if (ski.distance >= ski.goal) {
        ski.distance = ski.goal;
        if (ski.outcome == PRISM_SKI_PLAYING) ski.outcome = PRISM_SKI_CLEARED;
    }
}

static void launch(UBYTE air, UBYTE ramp) {
    ski.air = ski.air_len = air;
    ski.ramp_air = ramp;
    chirp(ramp ? 1650 : 1550, 0x71);
}

static void land(void) {
    ski.air = 0;
    ski.recover = RECOVER;
    if (ski.trick_frames) {
        ski.outcome = PRISM_SKI_LOST;
        prism_ski_crash = PRISM_SKI_TRICK;
        return;
    }
    if (ski.trick_bonus) {
        announce("LANDED", ski.trick_bonus);
        chirp(1899, 0x83);
        add_meters(ski.trick_bonus);
    }
    ski.trick_bonus = ski.ramp_air = ski.trick = 0;
}

/* Each row is judged as it reaches the skier. In the air, the skier sails
   over pines, flags and ramps, and still scores a gate flown through. */
static void cross_row(void) {
    UBYTE bit = 1u << ski.lane;
    UBYTE flags = ski.flags[1];
    if (flags) {
        /* A missed gate spoils the run's streak until its last gate. */
        if (ski.lane && ((flags >> (ski.lane - 1u)) & 5u) == 5u) {
            if (ski.streak < 0x80u) ++ski.streak;
            if (!ski.flags[2] && ski.streak >= 3u && ski.streak < 0x80u) {
                announce("CLEAN RUN", GATE_BONUS + RUN_BONUS);
                add_meters(GATE_BONUS + RUN_BONUS);
            } else {
                announce("GATE", GATE_BONUS);
                add_meters(GATE_BONUS);
            }
            chirp(1797, 0x62);
        } else {
            ski.streak = 0x80u;
            if (!ski.air && (flags & bit)) chirp(1200, 0x52);
        }
        if (!ski.flags[2]) ski.streak = 0;
    }
    if (!ski.air) {
        if (ski.trees[1] & bit) ski.outcome = PRISM_SKI_LOST;
        else if (ski.ramps[1] & bit) launch(RAMP_AIR, 1);
    }
}

static void advance_meter(void) {
    ++ski.distance;
    ++ski.gate_meters;
    if (ski.gate_meters == GATE_SPACING) {
        cross_row();
        next_row();
        ski.gate_meters = 0;
        if (!ski.message && ski.hint != ((ski.rows >> 2) & 1u)) show_hint();
    }
    if (!(ski.distance & 3u)) {
        ski.tracks[0] = ski.tracks[1];
        ski.tracks[1] = ski.air ? NO_TRACK : ski.lane;
    }
    if (ski.spawn) --ski.spawn;
    if (ski.outcome == PRISM_SKI_PLAYING && ski.distance >= ski.goal)
        ski.outcome = PRISM_SKI_CLEARED;
}

/* Lanes blocked by pines or flags within 40 pixels below a skier. */
static UBYTE blocked_below(int16_t y) {
    int16_t top = 96 - (int16_t)(ski.gate_meters >> 1) * 4 - 56;
    UBYTE mask = 0;
    for (UBYTE k = 0; k < 3u; ++k, top += 56) {
        int16_t gap = top - y;
        if (gap > -12 && gap < 40) mask |= ski.trees[k] | ski.flags[k];
    }
    return mask;
}

static void spawn_skier(void) {
    UWORD random = random_word();
    UBYTE i = 0;
    while (ski.skiers[i].speed) if (++i == PRISM_SKIERS) return;
    UBYTE speed = skier_speeds[(UBYTE)random & 3u];
    /* Only a tucked skier overtakes the fastest racers. */
    if (speed > GLIDE_PACE && !ski.tucked) speed = skier_speeds[(UBYTE)random & 1u];
    UBYTE kind = (random & 0x0400u) ? SLALOM : DOWNHILL;
    UBYTE lane = (UBYTE)(random >> 8) % (kind == SLALOM ? LANES - 1u : LANES);
    ski.skiers[i].y = SKIER_BOTTOM << 8;
    ski.skiers[i].base = ski.skiers[i].target = lane;
    ski.skiers[i].x = lane * 16u;
    ski.skiers[i].speed = speed;
    ski.skiers[i].kind = kind;
    ski.skiers[i].phase = 0;
    ski.spawn = 18u + (UBYTE)(random >> 11) % 24u;
}

/* Other skiers keep their own pace down the slope and step aside for
   pines and flags. Slalom racers weave across two lanes as they go. */
static void move_skiers(UBYTE frames) {
    UWORD pace = ski.tucked ? 2u * GLIDE_PACE : GLIDE_PACE;
    UBYTE rider_x = ski.lane * 16u;
    for (UBYTE i = 0; i < PRISM_SKIERS; ++i) {
        if (!ski.skiers[i].speed) continue;
        UBYTE speed = ski.skiers[i].speed;
        ski.skiers[i].y -= (int16_t)frames * ((int16_t)pace - speed);
        int16_t y = ski.skiers[i].y >> 8;
        if (y < SKIER_TOP || y > SKIER_BOTTOM) {
            ski.skiers[i].speed = 0;
            continue;
        }
        UBYTE wide = ski.skiers[i].kind == SLALOM;
        UBYTE blocked = blocked_below(y);
        UBYTE need = wide ? 3u : 1u;
        /* Skiers see the rider beside them and never cut across. */
        UBYTE beside = y > RIDER_Y - 24 && y < RIDER_Y + 28;
        if (beside) blocked |= 1u << ski.lane;
        if (blocked & (need << ski.skiers[i].target)) {
            UBYTE target = ski.skiers[i].target, open = 3;
            for (UBYTE d = 1; open && d < LANES; ++d) {
                UBYTE lane = target + d;
                if (lane + wide >= LANES || (beside && lane == ski.lane)) open &= ~1u;
                if ((open & 1u) && !(blocked & (need << lane))) { ski.skiers[i].target = lane; break; }
                lane = target - d;
                if (lane >= LANES || (beside && lane + wide == ski.lane)) open &= ~2u;
                if ((open & 2u) && !(blocked & (need << lane))) { ski.skiers[i].target = lane; break; }
            }
        }
        for (UBYTE f = frames; f; --f) {
            if (ski.skiers[i].base < ski.skiers[i].target) ++ski.skiers[i].base;
            else if (ski.skiers[i].base > ski.skiers[i].target) --ski.skiers[i].base;
            ++ski.skiers[i].phase;
        }
        UBYTE x = ski.skiers[i].base * 16u;
        if (wide) {
            UBYTE p = ski.skiers[i].phase & 0x3fu;
            x += (p < 0x20u ? p : 0x3fu - p) >> 1;
        }
        /* Bases step a lane at a time, so ease the drawn position. */
        if (ski.skiers[i].x + 2u < x) ski.skiers[i].x += 2u;
        else if (ski.skiers[i].x > x + 2u) ski.skiers[i].x -= 2u;
        else ski.skiers[i].x = x;
        if (!ski.air && ski.outcome == PRISM_SKI_PLAYING) {
            UBYTE dx = ski.skiers[i].x > rider_x ? ski.skiers[i].x - rider_x : rider_x - ski.skiers[i].x;
            int16_t dy = y - RIDER_Y;
            if (dx < 12u && dy > -10 && dy < 10) {
                ski.outcome = PRISM_SKI_LOST;
                prism_ski_crash = PRISM_SKI_SKIER;
            }
        }
    }
}

static void trick_done(void) {
    UBYTE flip = ski.trick >= FRONT_FLIP;
    ski.trick_bonus += flip ? 15u : 10u;
    announce(flip ? "FLIP" : "SPIN", 0);
    chirp(flip ? 1923 : 1860, 0x62);
}

UBYTE prism_ski_tick(UBYTE held, UBYTE pressed, UBYTE dir, UWORD ticks) BANKED {
    prism_marks_tiles = ski.sprite_tiles;
    prism_marks_on = 1;
    if (ski.outcome == PRISM_SKI_PLAYING && ski.hold) {
        if (ticks < ski.hold) {
            ski.hold -= (UBYTE)ticks;
            return PRISM_SKI_PLAYING;
        }
        ski.hold = 0;
        show_hint();
        return PRISM_SKI_PLAYING;
    }
    if (ski.outcome != PRISM_SKI_PLAYING) {
        if (ticks >= ski.hold) return ski.outcome;
        ski.hold -= (UBYTE)ticks;
        return PRISM_SKI_PLAYING;
    }
    UBYTE old_lane = ski.lane, old_tuck = ski.tucked;
    UWORD old_distance = ski.distance;
    /* Off a ramp the arrows turn into tricks; otherwise they steer. */
    if (ski.ramp_air) {
        /* Fresh presses only, so a tuck held onto the ramp stays a tuck. */
        if (!ski.trick_frames && (pressed & (J_LEFT | J_RIGHT | J_UP | J_DOWN))) {
            ski.trick = pressed & J_LEFT ? SPIN_LEFT : pressed & J_RIGHT ? SPIN_RIGHT :
                        pressed & J_UP ? FRONT_FLIP : BACK_FLIP;
            ski.trick_frames = TRICK_FRAMES;
        }
    } else {
        if ((dir & J_LEFT) && ski.lane) --ski.lane;
        else if ((dir & J_RIGHT) && ski.lane + 1u < LANES) ++ski.lane;
    }
    if (!ski.air) {
        ski.tucked = !!(held & J_DOWN);
        if ((pressed & J_A) && !ski.recover) launch(HOP_AIR, 0);
    }
    if (old_tuck != ski.tucked) write_speed();
    /* A missed update cannot send a row past the skier unseen. */
    if (ticks > 6) ticks = 6;
    UBYTE course = (UBYTE)ticks * (ski.tucked ? 2u : 1u);
    if (ski.trick_frames) {
        if (ticks >= ski.trick_frames) {
            ski.trick_frames = 0;
            trick_done();
        } else ski.trick_frames -= (UBYTE)ticks;
    }
    if (ski.air) {
        if (course >= ski.air) land();
        else ski.air -= course;
    } else if (ski.recover) ski.recover = ski.recover > course ? ski.recover - course : 0;
    ski.ticks += course;
    while (ski.ticks >= 3 && ski.outcome == PRISM_SKI_PLAYING) {
        ski.ticks -= 3u;
        advance_meter();
    }
    if (!ski.spawn && ski.outcome == PRISM_SKI_PLAYING) spawn_skier();
    move_skiers((UBYTE)ticks);
    if (ski.message) {
        if (ski.message > ticks) ski.message -= (UBYTE)ticks;
        else {
            ski.message = 0;
            show_hint();
        }
    }
    if (old_distance != ski.distance) write_distance();
    if ((old_distance >> 1) != (ski.distance >> 1) || old_lane != ski.lane ||
        ski.outcome != PRISM_SKI_PLAYING) draw_slope();
    draw_rider();
    draw_skiers();
    if (ski.outcome == PRISM_SKI_PLAYING) return PRISM_SKI_PLAYING;
    say(ski.outcome == PRISM_SKI_LOST ? "CRASH" : "FINISH");
    chirp(ski.outcome == PRISM_SKI_LOST ? 1000 : 1949, 0x84);
    ski.hold = RESULT_FRAMES;
    return ski.outcome == PRISM_SKI_CLEARED ? PRISM_SKI_GOAL_MET : PRISM_SKI_PLAYING;
}
