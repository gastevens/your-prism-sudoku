#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "states/prism.h"
#include "prism_board.h"
#include "prism_blocks.h"
#include "prism_link.h"
#include "prism_match.h"
#include "prism_mines.h"
#include "prism_ski.h"
#include "prism_cells.h"
#include "prism_mahjong.h"
#include "prism_mini.h"
#include "prism_pack.h"
#include "prism_render.h"
#include "prism_screens.h"
#include "prism_save.h"
#include "prism_sound.h"
#include "prism_transition.h"
#include "actor.h"
#include "camera.h"
#include "input.h"
#include "math.h"

enum { TITLE, PROFILES, EDITOR, SETUP, LIBRARY, GUIDE, BOARD, PAUSE, SOLVED,
       CHALLENGE_NOTICE, CHALLENGE_GAME, CHALLENGE_END, BLOCK_RECORDS, SUBMIT_CONFIRM,
       LINK_ROLE, LINK_WAITING, LINK_BOARD, LINK_SETTLING, LINK_SCORE, LINK_LOST, BOOKS, TIP,
       MINI_TITLE };
static UBYTE screen, guide_return, level, cells[81], givens[81];
static UBYTE cursor, choice, picking, flash, pause_item, initialized, leave_armed;
static UBYTE held_direction, repeat_wait, victory_ticks;
/* Sane undo keeps the last sixteen placements and erasures. */
#define UNDO_DEPTH 16u
static UBYTE undo_cell[UNDO_DEPTH], undo_value[UNDO_DEPTH], undo_head, undo_count;

static UBYTE slot, setup_row, edit_field, edit_icon, edit_remove, clock_arm;
static char edit_name[7];
static UWORD elapsed, last_tick, challenge_clears;
static UWORD challenge_rng, challenge_seed;
static UBYTE challenge_kind;
static uint32_t subsecond, countdown_fraction;
static UWORD seconds_left;
static UBYTE seconds_to_dim, dim_interval, dim_frames, challenge_boxes;
static UBYTE link_role, solo_level, next_puzzle_delay;
/* The host's race options (see prism_link.h) and the puzzle count within a
   race, which seeds remixes so both consoles build the same grids. */
static UBYTE link_race, race_puzzle, link_length = 1;

static UBYTE link_minutes(void) {
    static const UBYTE minutes[PRISM_MATCH_LENGTHS] = { 3, 5, 10 };
    return minutes[link_length];
}
/* Practice plays one minigame from the Records page with nothing at stake. */
static UBYTE practice_game, practice_size = 1, practicing, practice_timing;
static UWORD practice_frames;
static UBYTE glow, glow_cell, glow_units;
#define GLOW_FRAMES 14u
/* The daily page and its runs. A daily run is timed like Time Attack, on a
   remix of the shipped puzzle in level, and keeps its own records. */
static UBYTE daily;
static UWORD day;
#define DAYS 999u
#define TIMED (prism_time_attack || daily)

/* Solo Insane starts at full brightness. Only win-back rounds dim the board.
   Harder books get longer: Starter 3:00, Dawn 4:00, Tide 6:00, Ember 8:00,
   Nova 10:00. */
static UWORD insane_opening(void) {
    if (PRISM_IS_STARTER(level)) return 180u;
    return 240u + (UWORD)(level >> 5) * 120u;
}

/* The library shows Starter, then Dawn to Nova. Starter is stored after
   Nova, so steps are taken in shelf order and mapped back. */
static UBYTE shelf_step(UBYTE from, BYTE step) {
    UBYTE shelf = PRISM_IS_STARTER(from) ? from - PRISM_STARTER_FIRST : from + 32u;
    shelf = (UBYTE)((shelf + PRISM_LEVELS + step) % PRISM_LEVELS);
    return shelf < 32u ? shelf + PRISM_STARTER_FIRST : shelf - 32u;
}

static void start_countdown(UWORD seconds, UBYTE light_interval) {
    seconds_left = seconds;
    countdown_fraction = 0;
    dim_frames = 0;
    dim_interval = seconds_to_dim = light_interval;
}

/* The interrupt increments a 16-bit counter on an 8-bit CPU. */
static UWORD clock_sample(void) {
    UWORD now;
    __critical { now = sys_time; }
    return now;
}

/* A Game Boy frame lasts 70,224 dots at 4,194,304 Hz. Divide both
   constants by 16 to keep fractional seconds exact across redraws. */
static UWORD frame_delta(void) {
    UWORD now = clock_sample();
    UWORD ticks = now - last_tick;
    last_tick = now;
    return ticks;
}

/* Time Attack counts every second of an attempt, including Insane
   challenges, so a run's time is the time it took to solve the puzzle. */
static void add_elapsed(UWORD ticks) {
    if (!TIMED) return;
    subsecond += (uint32_t)ticks * 4389ul;
    while (subsecond >= 262144ul) {
        subsecond -= 262144ul;
        if (elapsed < 65535u) ++elapsed;
    }
}

static UBYTE advance_board_clocks(void) {
    UWORD ticks = frame_delta();
    uint32_t fraction = (uint32_t)ticks * 4389ul;
    add_elapsed(ticks);
    if (TIMED && !seconds_left) prism_board_clock(elapsed);
    if (seconds_left) {
        dim_frames = ticks < dim_frames ? dim_frames - ticks : 0;
        countdown_fraction += fraction;
        while (countdown_fraction >= 262144ul) {
            countdown_fraction -= 262144ul;
            if (!--seconds_left) return 1;
            if (dim_interval && !--seconds_to_dim) {
                dim_frames = 48;
                seconds_to_dim = dim_interval;
            }
        }
        /* A single gradual dip and recovery, with long bright intervals. */
        UBYTE shade = dim_frames > 40 ? 1 : dim_frames > 32 ? 2 :
                      dim_frames > 16 ? 3 : dim_frames > 8 ? 2 : !!dim_frames;
        prism_board_shade(shade);
        prism_board_clock(seconds_left);
    }
    return 0;
}

/* Short square-wave notes provide feedback even when the player is looking
   at the grid, rather than at the color rail. */

static UBYTE direction_event(void) {
    UBYTE dir = joy & INPUT_DPAD;
    if (dir != held_direction) {
        held_direction = dir;
        repeat_wait = 17;
        return dir;
    }
    if (!dir || --repeat_wait) return 0;
    repeat_wait = 6;
    return dir;
}

/* Symbols always use the non-numbered record. Keep the player's saved choice
   for when they return from grayscale to a display with two tile styles. */
static UBYTE unnumbered_tiles(void) {
    return prism_colors_only || prism_vision == PRISM_VISION_GRAYSCALE;
}

/* A suspended Insane run resumes only in the same game mode. */
#define RUN_FLAGS (0x80u | (TIMED ? 1u : 0u))

static void library(void) {
    UBYTE unnumbered = unnumbered_tiles();
    screen = LIBRARY;
    if (daily) {
        prism_library_daily(day);
        return;
    }
    prism_library(level, prism_status[level] & PRISM_CLEARED,
                  prism_insane ? prism_suspended_level(RUN_FLAGS) == level : (prism_status[level] & PRISM_STARTED) != 0,
                  prism_total,
                  unnumbered, prism_time_attack, prism_best(level, unnumbered, prism_insane));
}

static void guide(UBYTE previous) {
    screen = GUIDE;
    guide_return = previous;
    prism_guide(unnumbered_tiles(), TIMED);
}

static void draw_board(void) {
    prism_board_draw(cells, givens, cursor, choice, picking, flash != 0);
}

static void board(void) {
    screen = BOARD;
    glow = 0;
    prism_screens_leave();
    prism_board_open(unnumbered_tiles(), TIMED || seconds_left, prism_vision);
    if (seconds_left || TIMED) prism_board_clock(seconds_left ? seconds_left : elapsed);
    draw_board();
    clock_arm = 1;
}

static void fresh_grid(void) {
    prism_load_givens(level, givens);
    memcpy(cells, givens, sizeof(cells));
    prism_notes_clear();
    undo_head = undo_count = 0;
    for (cursor = 0; cursor < 80 && cells[cursor]; cursor++) { }
    picking = flash = 0;
    choice = 1;
}

/* Sane Classic keeps the notes of the puzzle you last noted in. */
static void keep_notes(void) {
    if (!TIMED && !prism_insane && !prism_match_active) prism_store_notes(level);
}

/* The lights dip more often with each minigame won on this puzzle. */
static UBYTE run_dim_interval(void) {
    static const UBYTE dim_intervals[] = {20, 15, 12, 10, 8, 6};
    UBYTE tier = challenge_clears > 6 ? 6 : (UBYTE)challenge_clears;
    return tier ? dim_intervals[tier - 1u] : 0;
}

static void play_level(void) {
    /* A daily run replaces level with the day's shipped puzzle. */
    prism_remix(daily ? prism_daily_seed(day) : 0);
    if (daily) level = prism_daily_level(day);
    fresh_grid();
    elapsed = 0;
    subsecond = 0;
    challenge_clears = 0;
    start_countdown(prism_insane ? insane_opening() : 0, 0);
    if (prism_insane && !daily) {
        prism_run_t run;
        if (prism_resume(level, RUN_FLAGS, &run, cells)) {
            cursor = run.cursor;
            choice = run.choice;
            elapsed = run.elapsed;
            challenge_clears = run.clears;
            start_countdown(run.seconds, run_dim_interval());
        }
    }
    if (!TIMED && !prism_insane) {
        UWORD *masks = (UWORD *)&prism_render;
        prism_restore(level, cells, &cursor, &choice);
        if (prism_restore_notes(level, masks)) {
            for (UBYTE i = 0; i < 81; ++i) if (cells[i]) masks[i] = 0;
            prism_notes_replace(masks);
        }
    }
    if (!daily) prism_remember_level(level);
    /* The first Starter puzzles open on a tip until they are begun. */
    if (!daily && PRISM_IS_STARTER(level) && level - PRISM_STARTER_FIRST < PRISM_STARTER_TIPS &&
        !(prism_status[level] & (PRISM_STARTED | PRISM_CLEARED))) {
        screen = TIP;
        prism_starter_tip(level - PRISM_STARTER_FIRST);
        return;
    }
    board();
}

static UWORD current_best(void) {
    if (daily) return prism_daily_stat(prism_insane ? PRISM_DAILY_BEST_INSANE : PRISM_DAILY_BEST_SANE);
    return prism_best(level, unnumbered_tiles(), prism_insane);
}

/* Leaving an Insane attempt or a timed run discards it. */
static UBYTE run_at_risk(void) {
    return prism_insane || TIMED;
}

/* Check and Next step help in Sane Classic only, so records stay fair.
   Fill notes also helps in Insane Classic. Time Attack keeps four items. */
static UBYTE pause_kind(void) {
    return TIMED ? PRISM_MENU_TIMED : prism_insane ? PRISM_MENU_INSANE : PRISM_MENU_SANE;
}

static void pause_menu(void) {
    screen = PAUSE;
    prism_pause(level, pause_item, TIMED, elapsed, current_best(), leave_armed, pause_kind(), daily ? day : 0);
}

static void move_cursor(UBYTE dir) {
    UBYTE column = cursor % 9;
    if (dir & J_LEFT) cursor = column ? cursor - 1 : cursor + 8;
    else if (dir & J_RIGHT) cursor = column < 8 ? cursor + 1 : cursor - 8;
    else if (dir & J_UP) cursor = cursor < 9 ? cursor + 72 : cursor - 9;
    else if (dir & J_DOWN) cursor = cursor >= 72 ? cursor - 72 : cursor + 9;
}

static UBYTE legal_move(void) {
    UBYTE row = cursor / 9, col = cursor % 9;
    UBYTE box = (row / 3) * 27 + (col / 3) * 3;
    for (UBYTE i = 0; i < 9; i++) {
        UBYTE r = row * 9 + i, c = i * 9 + col, b = box + (i / 3) * 9 + i % 3;
        if ((r != cursor && cells[r] == choice) ||
            (c != cursor && cells[c] == choice) ||
            (b != cursor && cells[b] == choice)) return 0;
    }
    return 1;
}

/* Pieces already used in the cursor's row, column or box, as bits 0-8. */
static UWORD blocked_pieces(void) {
    UBYTE row = cursor / 9, col = cursor % 9;
    UBYTE box = (row / 3) * 27 + (col / 3) * 3;
    UWORD used = 0;
    for (UBYTE i = 0; i < 9; i++) {
        UBYTE r = row * 9 + i, c = i * 9 + col, b = box + (i / 3) * 9 + i % 3;
        if (r != cursor && cells[r]) used |= 1u << (cells[r] - 1u);
        if (c != cursor && cells[c]) used |= 1u << (cells[c] - 1u);
        if (b != cursor && cells[b]) used |= 1u << (cells[b] - 1u);
    }
    return used;
}

/* Sane and link races turn away repeats, so their picker can skip them. */
#define PICKER_SKIPS (prism_match_active || !prism_insane)

/* Step the picker once, or with skip set, to the next piece that is not
   in skip. A full lap without one is a plain step. */
static void step_choice(UBYTE forward, UWORD skip) {
    UBYTE start = choice;
    for (UBYTE n = 0; n < 9; ++n) {
        choice = forward ? (choice < 9 ? choice + 1 : 1) : (choice > 1 ? choice - 1 : 9);
        if (!(skip & (1u << (choice - 1u)))) return;
    }
    choice = start;
    choice = forward ? (choice < 9 ? choice + 1 : 1) : (choice > 1 ? choice - 1 : 9);
}

/* The picker opens on the cell's piece, else on a noted piece, else on
   the last piece used; in Sane it moves past a piece that can't go here. */
static void open_choice(void) {
    UWORD skip = PICKER_SKIPS ? blocked_pieces() : 0;
    /* Link matches have no notes; their tiles hold the match effects. */
    UWORD notes = prism_match_active ? 0 : prism_note_get(cursor) & ~skip;
    if (cells[cursor]) { choice = cells[cursor]; return; }
    if (notes && !(notes & (1u << (choice - 1u)))) {
        choice = 1;
        while (!(notes & (1u << (choice - 1u)))) ++choice;
        return;
    }
    if ((skip & (1u << (choice - 1u))) && skip != 0x1ffu) step_choice(1, skip);
}

static void reject(void) {
    flash = 15;
    prism_sfx(PRISM_SFX_REJECT);
    draw_board();
}

static void finish_puzzle(void) {
    UBYTE unnumbered = unnumbered_tiles(), record = 0;
    screen = SOLVED;
    victory_ticks = 1;
    prism_sfx(PRISM_SFX_SOLVED);
    if (TIMED) {
        if (!elapsed) elapsed = 1;
        record = daily ? prism_daily_finish(day, prism_insane, elapsed)
                       : prism_submit_time(level, unnumbered, prism_insane, elapsed);
    } else {
        prism_store(level, cells, givens, cursor, choice, 1);
        prism_notes_clear();
        keep_notes();
    }
    prism_win(level, prism_total, TIMED, elapsed, current_best(), record, daily ? day : 0);
}

/* The title input seeds this full-period xorshift. Advance on game updates,
   including pauses, so the fixed countdown length does not select the game. */
static void advance_challenge_rng(void) {
    UWORD x = challenge_rng;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    challenge_rng = x;
}

static void check_grid(UBYTE reason) {
    challenge_boxes = prism_unready_boxes(level, cells);
    /* A correct grid wins whether it was submitted or the countdown ended. */
    if (!challenge_boxes) {
        finish_puzzle();
        return;
    }
    /* Each game receives 13,107 of the 65,535 nonzero states. The
       notice and the course use this draw even if the player waits. */
    challenge_seed = challenge_rng;
    challenge_kind = challenge_seed % PRISM_CHALLENGE_COUNT;
    picking = flash = dim_frames = seconds_left = 0;
    prism_sfx(PRISM_SFX_LOSE);
    screen = CHALLENGE_NOTICE;
    prism_challenge_notice(reason, challenge_kind, challenge_clears, challenge_boxes);
}

static void remember(void) {
    undo_cell[undo_head] = cursor;
    undo_value[undo_head] = cells[cursor];
    undo_head = (undo_head + 1u) & (UNDO_DEPTH - 1u);
    if (undo_count < UNDO_DEPTH) ++undo_count;
}

static void undo(void) {
    if (!undo_count) { reject(); return; }
    undo_head = (undo_head - 1u) & (UNDO_DEPTH - 1u);
    --undo_count;
    cursor = undo_cell[undo_head];
    cells[cursor] = undo_value[undo_head];
    if (!TIMED) prism_store(level, cells, givens, cursor, choice, 0);
    prism_sfx(PRISM_SFX_ERASE);
    draw_board();
}

/* Placing a piece clears its cell's notes and that piece's notes in the
   same row, column and box. Returns nonzero if any note changed. */
static UBYTE clear_notes(void) {
    UWORD bit = 1u << (choice - 1u);
    UBYTE row = cursor / 9, col = cursor % 9, changed = 0;
    UBYTE box = (row / 3) * 27 + (col / 3) * 3;
    if (prism_note_get(cursor)) { prism_note_set(cursor, 0); changed = 1; }
    for (UBYTE i = 0; i < 9; i++) {
        UBYTE peers[3];
        peers[0] = row * 9 + i;
        peers[1] = i * 9 + col;
        peers[2] = box + (i / 3) * 9 + i % 3;
        for (UBYTE n = 0; n < 3; n++) {
            UWORD mask = prism_note_get(peers[n]);
            if (mask & bit) { prism_note_set(peers[n], mask & ~bit); changed = 1; }
        }
    }
    return changed;
}

static void toggle_note(void) {
    if (givens[cursor] || cells[cursor]) { reject(); return; }
    prism_note_set(cursor, prism_note_get(cursor) ^ (1u << (choice - 1u)));
    keep_notes();
    prism_sfx(PRISM_SFX_NOTE);
    draw_board();
}

/* A row, column or box with nine different pieces is finished. Bit 0 is
   the cursor's row, bit 1 its column and bit 2 its box. */
static UBYTE finished_units(void) {
    UBYTE row = cursor / 9, col = cursor % 9, box = (row / 3) * 27 + (col / 3) * 3, units = 0;
    for (UBYTE unit = 0; unit < 3; ++unit) {
        UWORD seen = 0;
        for (UBYTE k = 0; k < 9; ++k) {
            UBYTE value = cells[unit == 0 ? row * 9 + k : unit == 1 ? k * 9 + col : box + (k / 3) * 9 + k % 3];
            if (value) seen |= 1u << (value - 1u);
        }
        if (seen == 0x1ffu) units |= 1u << unit;
    }
    return units;
}

static void end_glow(void) {
    if (!glow) return;
    glow = 0;
    prism_board_glow(cells, glow_cell, glow_units, 0);
}

static void place(void) {
    if ((prism_match_active || !prism_insane) && !legal_move()) { reject(); return; }
    picking = flash = 0;
    if (!prism_match_active) {
        if (!prism_insane) remember();
        if (clear_notes()) keep_notes();
    }
    cells[cursor] = choice;
    if (prism_match_active) {
        if (prism_match_placed(level, cells, cursor)) {
            next_puzzle_delay = PRISM_MATCH_SWEEP;
            prism_sfx(PRISM_SFX_SOLVED);
            draw_board();
            return;
        }
    } else if (!prism_insane) {
        UBYTE i = 0;
        while (i < 81 && cells[i]) ++i;
        if (i == 81) { finish_puzzle(); return; }
        if (!TIMED) prism_store(level, cells, givens, cursor, choice, 0);
    }
    if (!prism_match_active) {
        UBYTE units = finished_units();
        if (units) {
            /* A short rising chime, higher when two or three units finish. */
            end_glow();
            draw_board();
            glow_cell = cursor;
            glow_units = units;
            glow = GLOW_FRAMES;
            prism_board_glow(cells, cursor, units, 1);
            prism_sfx(units == 1 || units == 2 || units == 4 ? PRISM_SFX_UNIT : PRISM_SFX_UNITS);
            return;
        }
    }
    prism_sfx(PRISM_SFX_PLACE);
    draw_board();
}

static void update_board(UBYTE dir) {
    if (!prism_match_active && INPUT_START_PRESSED) {
        picking = flash = pause_item = leave_armed = 0;
        pause_menu();
        return;
    }
    if (!prism_match_active && INPUT_SELECT_PRESSED && picking) { toggle_note(); return; }
    if (!prism_match_active && INPUT_SELECT_PRESSED && !prism_insane) { undo(); return; }
    if (!prism_match_active && INPUT_SELECT_PRESSED && prism_insane && !picking) {
        UBYTE empty = 0;
        for (UBYTE i = 0; i < 81; ++i) if (!cells[i]) ++empty;
        screen = SUBMIT_CONFIRM;
        prism_submit_confirm(empty);
        return;
    }
    if (INPUT_B_PRESSED) {
        if (picking) picking = 0;
        else if (givens[cursor] || (prism_match_active && prism_match_locked(cursor))) { reject(); return; }
        else if (cells[cursor]) {
            if (!prism_match_active && !prism_insane) remember();
            cells[cursor] = 0;
            if (!prism_match_active && !TIMED && !prism_insane)
                prism_store(level, cells, givens, cursor, choice, 0);
            prism_sfx(PRISM_SFX_ERASE);
        }
        flash = 0;
        draw_board();
        return;
    }
    if (INPUT_A_PRESSED) {
        if (givens[cursor] || (prism_match_active && prism_match_locked(cursor))) reject();
        else if (picking) place();
        else {
            open_choice();
            flash = 0;
            picking = 1;
            draw_board();
        }
        return;
    }
    if (dir) {
        if (!picking) move_cursor(dir);
        /* Left and Right visit every piece. Up and Down skip repeats in Sane. */
        else step_choice(!(dir & (J_LEFT | J_UP)),
                         (dir & (J_UP | J_DOWN)) && PICKER_SKIPS ? blocked_pieces() : 0);
        flash = 0;
        draw_board();
    } else if (flash && !--flash) draw_board();
}

static void records(UBYTE result);

static void profiles(void) {
    screen = PROFILES;
    prism_profiles(slot);
}

static void setup(void) {
    screen = SETUP;
    prism_setup(setup_row, unnumbered_tiles(), prism_time_attack);
}

static void focus_solo(void) {
    setup_row = SETUP_SOLO;
    setup();
}

static void link_roles(void) {
    screen = LINK_ROLE;
    prism_link_menu(PRISM_MATCH_ROLE, link_role, link_race, link_minutes());
}

static void update_link_roles(UBYTE dir) {
    if (INPUT_B_PRESSED) { focus_solo(); return; }
    if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
        screen = LINK_WAITING;
        prism_link_menu(PRISM_MATCH_WAIT, link_role, link_race, link_minutes());
        prism_link_open(link_role == 0, (UWORD)link_minutes() * 60u, link_race);
    } else if (INPUT_SELECT_PRESSED && link_role == 0) {
        link_length = link_length + 1u == PRISM_MATCH_LENGTHS ? 0 : link_length + 1u;
        prism_sfx(PRISM_SFX_MENU);
        link_roles();
    } else if (dir & (J_UP | J_DOWN)) {
        link_role ^= 1;
        link_roles();
    } else if (dir && link_role == 0) {
        /* Ten races: each book from its first puzzle, shipped or remixed.
           The original race, Dawn as shipped, comes first. */
        UBYTE option = PRISM_RACE_BOOK(link_race) * 2u + (link_race >> 3);
        option = dir & J_LEFT ? (option ? option - 1u : 2u * PRISM_RACE_BOOKS - 1u)
                              : (option + 1u == 2u * PRISM_RACE_BOOKS ? 0 : option + 1u);
        link_race = (option >> 1) | ((option & 1u) ? PRISM_RACE_REMIX : 0);
        link_roles();
    }
}

/* Remixed races seed each puzzle from the session and its place in the race. */
static void race_grid(void) {
    prism_remix(prism_link_race & PRISM_RACE_REMIX
                ? prism_daily_seed(((UWORD)prism_link_session << 8) + race_puzzle + 1u) : 0);
    fresh_grid();
}

static void start_link_board(void) {
    /* The original race plays the shipped puzzles from Dawn 001. */
    static const UBYTE firsts[PRISM_RACE_BOOKS] = { 0, 32, 64, 96, PRISM_STARTER_FIRST };
    daily = 0;
    level = firsts[PRISM_RACE_BOOK(prism_link_race)];
    race_puzzle = 0;
    next_puzzle_delay = 0;
    race_grid();
    screen = LINK_BOARD;
    prism_match_begin();
    prism_screens_leave();
    prism_board_open(unnumbered_tiles(), 1, prism_vision);
    prism_board_clock(prism_link_seconds);
    draw_board();
    clock_arm = 1;
}

static void update_link_board(UBYTE dir) {
    UWORD ticks = frame_delta();
    UBYTE redraw = prism_match_tick(ticks);
    if (picking && prism_match_locked(cursor)) {
        picking = 0;
        redraw = 1;
    }
    prism_board_clock(prism_link_seconds);
    if (next_puzzle_delay) {
        if (ticks >= next_puzzle_delay) {
            next_puzzle_delay = 0;
            /* Races follow the shelf; after Nova 128 they wrap to Dawn 001. */
            level = level == 127u ? 0 : shelf_step(level, 1);
            ++race_puzzle;
            race_grid();
            prism_match_new_board();
            redraw = 1;
        } else next_puzzle_delay -= (UBYTE)ticks;
        if (redraw) draw_board();
        return;
    }
    if (redraw) draw_board();
    update_board(dir);
}

static void leave_link(void) {
    prism_link_close();
    prism_match_active = 0;
    level = solo_level;
    focus_solo();
}

static void update_link(UBYTE dir) {
    prism_link_poll();
    switch (prism_link_state) {
        case PRISM_LINK_WAIT:
            if (INPUT_B_PRESSED) {
                prism_link_close();
                link_roles();
            }
            break;
        case PRISM_LINK_PLAY:
            if (screen == LINK_WAITING) start_link_board();
            else update_link_board(dir);
            break;
        case PRISM_LINK_SETTLING:
            if (screen != LINK_SETTLING) {
                prism_match_active = 0;
                screen = LINK_SETTLING;
                prism_link_menu(PRISM_MATCH_SETTLING, link_role, link_race, link_minutes());
            }
            break;
        case PRISM_LINK_RESULT:
            if (screen != LINK_SCORE) {
                prism_match_active = 0;
                screen = LINK_SCORE;
                prism_link_result(prism_link_local_solved, prism_link_local_score,
                                  prism_link_peer_solved, prism_link_peer_score);
            } else if (INPUT_A_PRESSED || INPUT_B_PRESSED || INPUT_START_PRESSED) leave_link();
            break;
        case PRISM_LINK_LOST:
            if (screen != LINK_LOST) {
                prism_match_active = 0;
                screen = LINK_LOST;
                prism_link_menu(PRISM_MATCH_LOST, link_role, link_race, link_minutes());
            } else if (INPUT_A_PRESSED || INPUT_B_PRESSED || INPUT_START_PRESSED) leave_link();
            break;
    }
}

static void open_profile(void) {
    daily = 0;
    level = prism_select_profile(slot);
    focus_solo();
}

static UBYTE can_delete(void) {
    UBYTE used = 0;
    for (UBYTE i = 0; i < PRISM_PROFILES; i++) used += prism_profile_used[i];
    return prism_profile_used[slot] && used > 1;
}

static void start_editor(void) {
    if (prism_profile_used[slot]) memcpy(edit_name, prism_names[slot], 7);
    else prism_default_name(slot, edit_name);
    for (UBYTE i = 0; i < 6; ++i) if (!edit_name[i]) edit_name[i] = ' ';
    edit_name[6] = 0;
    edit_icon = prism_profile_used[slot] ? prism_icons[slot] : slot;
    edit_field = 0;
    edit_remove = can_delete();
    screen = EDITOR;
    prism_editor(edit_name, edit_icon, edit_field, edit_remove);
}

static void update_profiles(UBYTE dir) {
    if (INPUT_B_PRESSED) { screen = TITLE; prism_title(); }
    else if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
        if (prism_profile_used[slot]) open_profile();
        else start_editor();
    } else if (INPUT_SELECT_PRESSED) start_editor();
    else if (dir & (J_UP | J_DOWN)) {
        slot = (slot + ((dir & J_UP) ? 3u : 1u)) & 3u;
        profiles();
    }
}

static void update_editor(UBYTE dir) {
    if (INPUT_B_PRESSED) { profiles(); return; }
    if (INPUT_SELECT_PRESSED && edit_remove) {
        if (edit_remove == 2 && prism_delete_profile(slot)) {
            prism_sfx(PRISM_SFX_REJECT);
            profiles();
            return;
        }
        edit_remove = 2;
        prism_editor(edit_name, edit_icon, edit_field, edit_remove);
        return;
    }
    if (edit_remove == 2 && (dir || INPUT_A_PRESSED || INPUT_START_PRESSED)) edit_remove = 1;
    if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
        UBYTE end = 6;
        while (end && edit_name[end - 1] == ' ') --end;
        if (!end) { prism_sfx(PRISM_SFX_REJECT); return; }
        edit_name[end] = 0;
        prism_set_identity(slot, edit_name, edit_icon);
        open_profile();
        return;
    }
    if (dir & J_LEFT) edit_field = edit_field ? edit_field - 1 : 6;
    else if (dir & J_RIGHT) edit_field = edit_field == 6 ? 0 : edit_field + 1;
    else if (dir & (J_UP | J_DOWN)) {
        if (edit_field == 6) edit_icon = (edit_icon + ((dir & J_UP) ? 1u : 7u)) & 7u;
        else {
            char ch = edit_name[edit_field];
            if (dir & J_UP) ch = ch == ' ' ? 'A' : ch == 'Z' ? ' ' : ch + 1;
            else ch = ch == ' ' ? 'Z' : ch == 'A' ? ' ' : ch - 1;
            edit_name[edit_field] = ch;
        }
    } else return;
    prism_editor(edit_name, edit_icon, edit_field, edit_remove);
}

static void update_setup(UBYTE dir) {
    UBYTE row = setup_row == SETUP_LINK ? SETUP_SOLO : setup_row;
    if (INPUT_B_PRESSED) { profiles(); return; }
    if (INPUT_SELECT_PRESSED) { records(PRISM_PRACTICE_NONE); return; }
    if (row == SETUP_SOLO && (INPUT_A_PRESSED || INPUT_START_PRESSED)) {
        if (setup_row == SETUP_SOLO) library();
        else {
            link_role = 0;
            solo_level = level;
            link_roles();
        }
        return;
    }
    if (INPUT_START_PRESSED) { focus_solo(); return; }
    if (dir & J_UP) setup_row = row == SETUP_SOLO ? SETUP_DIFFICULTY : row - 1;
    else if (dir & J_DOWN) setup_row = row == SETUP_SOUND ? SETUP_SOLO : row + 1;
    else if (row == SETUP_SOLO && (dir & (J_LEFT | J_RIGHT)))
        setup_row = (dir & J_LEFT) ? SETUP_SOLO : SETUP_LINK;
    else if (INPUT_A_PRESSED || (dir & (J_LEFT | J_RIGHT))) {
        if (setup_row == SETUP_TILES) {
            if (prism_vision == PRISM_VISION_GRAYSCALE) return;
            prism_set_modes(!prism_colors_only, prism_time_attack);
        } else if (setup_row == SETUP_GAME) prism_set_modes(prism_colors_only, !prism_time_attack);
        else if (setup_row == SETUP_DISPLAY) {
            UBYTE next = prism_vision;
            if (dir & J_LEFT) next = next ? next - 1 : PRISM_VISION_COUNT - 1;
            else next = next + 1 == PRISM_VISION_COUNT ? 0 : next + 1;
            prism_set_vision(next);
        } else if (setup_row == SETUP_DIFFICULTY) prism_set_insane(!prism_insane);
        else if (setup_row == SETUP_SOUND) {
            /* ON, FX (effects without music), OFF; Left steps back. */
            UBYTE mode = PRISM_SOUND_MODE;
            if (dir & J_LEFT) mode = mode ? mode - 1 : PRISM_SOUND_OFF;
            else mode = mode == PRISM_SOUND_OFF ? PRISM_SOUND_ON : mode + 1;
            prism_set_sound(mode);
            prism_silence();
            prism_sfx(PRISM_SFX_MENU);
        } else return;
    } else return;
    setup();
}

/* Start in the library jumps to a random puzzle not yet cleared, or to any
   other puzzle once all 160 are cleared. The cartridge has no clock, so
   this stands in for a daily puzzle. */
static void random_level(void) {
    UBYTE open = 0, pick;
    UWORD seed = clock_sample() ^ ((UWORD)DIV_REG << 8);
    for (UBYTE i = 0; i < PRISM_LEVELS; ++i)
        if (i != level && !(prism_status[i] & PRISM_CLEARED)) ++open;
    /* The puzzle on show is the only one left to clear: stay on it. */
    if (!open && !(prism_status[level] & PRISM_CLEARED)) { prism_sfx(PRISM_SFX_MENU); return; }
    pick = (UBYTE)(seed % (open ? open : PRISM_LEVELS - 1u));
    for (UBYTE i = 0; i < PRISM_LEVELS; ++i) {
        if (i == level || (open && (prism_status[i] & PRISM_CLEARED))) continue;
        if (!pick--) { level = i; break; }
    }
    prism_sfx(PRISM_SFX_MENU);
    library();
}

/* The daily page opens on the day after the last one cleared. */
static void open_daily(void) {
    UWORD last = prism_daily_stat(PRISM_DAILY_LAST);
    daily = 1;
    day = last < DAYS ? last + 1u : DAYS;
    library();
}

static void update_daily(UBYTE dir) {
    if (INPUT_START_PRESSED) {
        prism_sfx(PRISM_SFX_MENU);
        open_daily();
    } else if (INPUT_A_PRESSED) play_level();
    else if (INPUT_SELECT_PRESSED) guide(LIBRARY);
    else if (INPUT_B_PRESSED) focus_solo();
    else if (dir & (J_UP | J_DOWN)) {
        /* The daily page sits between Nova and Starter. */
        daily = 0;
        prism_remix(0);
        level = dir & J_UP ? 96u : PRISM_STARTER_FIRST;
        library();
    } else if (dir) {
        if (dir & J_LEFT) day = day > 1u ? day - 1u : DAYS;
        else day = day < DAYS ? day + 1u : 1u;
        library();
    }
}

static void update_library(UBYTE dir) {
    if (daily) update_daily(dir);
    else if ((dir & J_UP && PRISM_IS_STARTER(level)) || (dir & J_DOWN && level >= 96u && level < 128u))
        open_daily();
    else if (INPUT_START_PRESSED) random_level();
    else if (INPUT_A_PRESSED) play_level();
    else if (INPUT_SELECT_PRESSED) guide(LIBRARY);
    else if (INPUT_B_PRESSED) focus_solo();
    else if (dir) {
        if (dir & J_LEFT) level = shelf_step(level, -1);
        else if (dir & J_RIGHT) level = shelf_step(level, 1);
        else if (dir & J_UP) level = shelf_step(level, -32);
        else level = shelf_step(level, 32);
        library();
    }
}

/* Restart clears the player's pieces and notes and starts a new run. */
static void restart_level(void) {
    fresh_grid();
    elapsed = 0;
    subsecond = 0;
    challenge_clears = 0;
    start_countdown(prism_insane ? insane_opening() : 0, 0);
    if (!TIMED && !prism_insane) prism_store(level, cells, givens, cursor, choice, 0);
    keep_notes();
    prism_sfx(PRISM_SFX_ERASE);
    board();
}

/* Mistakes are pieces that differ from the answer. Show the first one with
   the same flash a rejected move uses. */
static void check_mistakes(void) {
    for (UBYTE i = 0; i < 81; ++i) {
        if (cells[i] && !givens[i] && cells[i] != prism_solution(level, i)) {
            cursor = i;
            board();
            reject();
            return;
        }
    }
    leave_armed = PRISM_NOTE_CLEAN;
    prism_sfx(PRISM_SFX_MENU);
    pause_menu();
}

static UBYTE bit_count(UWORD mask) {
    UBYTE n = 0;
    for (; mask; mask &= mask - 1u) ++n;
    return n;
}

/* Next step moves the cursor to a cell the player can fill by logic alone:
   first a cell with one possible piece, then a piece with one possible cell
   in a row, column or box. Only correct pieces narrow the choices, so a
   mistake can neither hide a step nor invent one. The work masks borrow the
   board's render memory, which the board rebuilds when it reopens. */
static void next_step(void) {
    UWORD *cand = (UWORD *)&prism_render, *used = cand + 81;
    UBYTE i, unit, found = 81, fewest = 10;
    memset(used, 0, 27 * sizeof(UWORD));
    for (i = 0; i < 81; ++i) {
        UBYTE answer = prism_solution(level, i), row = i / 9, col = i % 9;
        /* Remember the answer in the mask slot until the second pass. */
        cand[i] = answer;
        if (cells[i] == answer) {
            UWORD bit = 1u << (answer - 1u);
            used[row] |= bit;
            used[9 + col] |= bit;
            used[18 + (row / 3) * 3 + col / 3] |= bit;
        }
    }
    for (i = 0; i < 81; ++i) {
        UBYTE row = i / 9, col = i % 9;
        UBYTE answer = (UBYTE)cand[i];
        cand[i] = 0;
        if (!givens[i] && cells[i] != answer)
            cand[i] = ~(used[row] | used[9 + col] | used[18 + (row / 3) * 3 + col / 3]) & 0x1ffu;
    }
    for (i = 0; i < 81 && found == 81; ++i)
        if (!cells[i] && bit_count(cand[i]) == 1) found = i;
    for (unit = 0; unit < 27 && found == 81; ++unit) {
        for (UBYTE digit = 0; digit < 9 && found == 81; ++digit) {
            UWORD bit = 1u << digit;
            UBYTE count = 0, last = 0;
            for (UBYTE k = 0; k < 9; ++k) {
                UBYTE cell = unit < 9 ? unit * 9 + k : unit < 18 ? k * 9 + unit - 9 :
                             ((unit - 18) / 3) * 27 + ((unit - 18) % 3) * 3 + (k / 3) * 9 + k % 3;
                if (cand[cell] & bit) { ++count; last = cell; }
            }
            if (count == 1 && !cells[last]) found = last;
        }
    }
    /* Harder books may need a deeper idea: point at the most constrained cell. */
    if (found == 81) {
        for (i = 0; i < 81; ++i) {
            UBYTE n = bit_count(cand[i]);
            if (!cells[i] && n && n < fewest) { fewest = n; found = i; }
        }
    }
    if (found == 81) {
        /* Every empty cell is blocked by a mistake: show it instead. */
        check_mistakes();
        return;
    }
    cursor = found;
    board();
    prism_sfx(PRISM_SFX_PICK);
}

/* Fill notes pencils every legal piece into each empty cell, replacing all
   notes. Pieces already placed decide what is legal. The masks borrow the
   board's render memory, which the board rebuilds when it reopens. */
static void fill_notes(void) {
    UWORD *masks = (UWORD *)&prism_render;
    for (UBYTE i = 0; i < 81; ++i) {
        masks[i] = 0;
        if (givens[i] || cells[i]) continue;
        UBYTE row = i / 9, col = i % 9;
        UBYTE box = (row / 3) * 27 + (col / 3) * 3;
        UWORD used = 0;
        for (UBYTE k = 0; k < 9; ++k) {
            UBYTE r = cells[row * 9 + k], c = cells[k * 9 + col], b = cells[box + (k / 3) * 9 + k % 3];
            if (r) used |= 1u << (r - 1u);
            if (c) used |= 1u << (c - 1u);
            if (b) used |= 1u << (b - 1u);
        }
        masks[i] = ~used & 0x1ffu;
    }
    prism_notes_replace(masks);
    keep_notes();
    prism_sfx(PRISM_SFX_NOTE);
    board();
}

static UBYTE pause_action(void) {
    return prism_pause_action(pause_kind(), pause_item);
}

static void update_pause(UBYTE dir) {
    UBYTE last = prism_pause_count(pause_kind()) - 1u;
    if (INPUT_B_PRESSED || INPUT_START_PRESSED) board();
    else if (INPUT_A_PRESSED) {
        UBYTE action = pause_action();
        if (action == PRISM_ITEM_RESUME) board();
        else if (action == PRISM_ITEM_CHECK) check_mistakes();
        else if (action == PRISM_ITEM_STEP) next_step();
        else if (action == PRISM_ITEM_FILL) fill_notes();
        else if (action == PRISM_ITEM_RESTART) {
            /* Restart always asks for a second press. */
            if (leave_armed != PRISM_ARMED_RESTART) {
                leave_armed = PRISM_ARMED_RESTART;
                prism_sfx(PRISM_SFX_REJECT);
                pause_menu();
            } else restart_level();
        } else if (action == PRISM_ITEM_LIBRARY) {
            if (prism_insane && !daily) {
                /* An Insane run is kept, to resume from the same puzzle. */
                prism_run_t run;
                run.level = level;
                run.flags = RUN_FLAGS;
                run.cursor = cursor;
                run.choice = choice;
                run.seconds = seconds_left;
                run.elapsed = elapsed;
                run.clears = challenge_clears;
                prism_suspend(&run, cells);
                library();
                return;
            }
            /* A run that would be lost asks for a second press. */
            if (run_at_risk() && leave_armed != PRISM_ARMED_LEAVE) {
                leave_armed = PRISM_ARMED_LEAVE;
                prism_sfx(PRISM_SFX_REJECT);
                pause_menu();
            } else library();
        }
        else guide(PAUSE);
    } else if (dir & (J_UP | J_DOWN)) {
        if (dir & J_UP) pause_item = pause_item ? pause_item - 1 : last;
        else pause_item = pause_item < last ? pause_item + 1 : 0;
        leave_armed = 0;
        pause_menu();
    }
}

static void open_challenge(void) {
    prism_screens_leave();
    switch (challenge_kind) {
        case PRISM_CHALLENGE_MINES:
            prism_mines_open(prism_mine_goal(challenge_boxes, challenge_clears), prism_vision, challenge_seed);
            break;
        case PRISM_CHALLENGE_BLOCKS:
            prism_blocks_open(challenge_clears, prism_vision, challenge_boxes);
            break;
        case PRISM_CHALLENGE_SKI:
            prism_ski_open(prism_ski_goal(challenge_boxes, challenge_clears), prism_vision, challenge_seed);
            break;
        case PRISM_CHALLENGE_CELLS:
            prism_cells_open(prism_cell_goal(challenge_boxes, challenge_clears), prism_vision, challenge_seed);
            break;
        case PRISM_CHALLENGE_MAHJONG:
            prism_mahjong_open(prism_pair_goal(challenge_boxes, challenge_clears), unnumbered_tiles(),
                               prism_vision, challenge_seed);
            break;
    }
    screen = CHALLENGE_GAME;
    clock_arm = 1;
}

static void records(UBYTE result) {
    screen = BLOCK_RECORDS;
    prism_block_records(practice_game, practice_size, result);
}

/* A practice round asks what three unfinished boxes would on a first try:
   three lines, nine safe squares, 150 meters, nine cards home or six pairs. */
static void start_practice(void) {
    practicing = 1;
    challenge_kind = practice_game;
    challenge_seed = challenge_rng;
    /* A full game asks for what a long Insane run would: every card,
       pair and safe square to the cap, 600 m, or 25 lines at top speed. */
    static const UBYTE boxes[PRISM_PRACTICE_SIZES] = { 1, 3, 6, 9, 9 };
    challenge_boxes = boxes[practice_size];
    challenge_clears = practice_size == PRISM_PRACTICE_FULL ? 16u : 0u;
    practice_frames = 0;
    practice_timing = 1;
    open_challenge();
}

static void end_practice(UBYTE won) {
    UBYTE result = won ? PRISM_PRACTICE_WON : PRISM_PRACTICE_LOST;
    practicing = 0;
    /* Only a full game sets a best: the time until its goal was met. */
    if (won && practice_size == PRISM_PRACTICE_FULL &&
        prism_record_practice(practice_game, (practice_frames + 59u) / 60u)) result = PRISM_PRACTICE_BEST;
    prism_sfx(won ? PRISM_SFX_GOAL : PRISM_SFX_LOSE);
    records(result);
}

static void update_records(UBYTE dir) {
    if (INPUT_A_PRESSED) start_practice();
    else if (INPUT_B_PRESSED || INPUT_SELECT_PRESSED || INPUT_START_PRESSED) setup();
    else if (dir & J_DOWN) {
        practice_size = practice_size + 1u == PRISM_PRACTICE_SIZES ? 0 : practice_size + 1u;
        prism_sfx(PRISM_SFX_MENU);
        records(PRISM_PRACTICE_NONE);
    } else if (dir & J_UP) {
        screen = BOOKS;
        prism_sfx(PRISM_SFX_MENU);
        prism_books();
    } else if (dir & (J_LEFT | J_RIGHT)) {
        if (dir & J_LEFT) practice_game = practice_game ? practice_game - 1 : PRISM_CHALLENGE_COUNT - 1;
        else practice_game = practice_game + 1 == PRISM_CHALLENGE_COUNT ? 0 : practice_game + 1;
        prism_sfx(PRISM_SFX_MENU);
        records(PRISM_PRACTICE_NONE);
    }
}

static void resume_after_challenge(void) {
    UBYTE tier = challenge_clears > 6 ? 6 : (UBYTE)challenge_clears;
    start_countdown(120u - (tier - 1u) * 15u, run_dim_interval());
    prism_sfx(PRISM_SFX_GOAL);
    board();
}

#if PRISM_MINI
/* A standalone mini: rounds of one minigame with goals that grow as an
   Insane run's do, and a best run kept in the profile's challenge record. */
static void mini_round(void) {
    challenge_kind = PRISM_MINI - 1;
    challenge_boxes = PRISM_MINI_BOXES;
    screen = CHALLENGE_NOTICE;
    prism_mini_intro(challenge_clears + 1u);
}

/* The mini opens on its own title page, with the best run so far. */
static UBYTE mini_blink;
static void mini_title(void) {
    screen = MINI_TITLE;
    mini_blink = 0;
    challenge_clears = 0;
    prism_mini_title(prism_blocks_best);
}
#endif

/* The menus share one loop; a puzzle plays its book's song, and the
   minigames their own. */
static UBYTE screen_song(void) {
    if (screen >= CHALLENGE_NOTICE && screen <= CHALLENGE_END) return PRISM_SONG_TRIAL;
    if ((screen >= BOARD && screen <= SOLVED) || screen == LINK_BOARD || screen == LINK_SETTLING || screen == TIP)
        return PRISM_IS_STARTER(level) ? PRISM_SONG_STARTER : PRISM_SONG_DAWN + (level >> 5);
    return PRISM_SONG_MENU;
}

void prism_init(void) BANKED {
    PLAYER.flags |= ACTOR_FLAG_HIDDEN;
    camera_settings = CAMERA_UNLOCKED;
    camera_x = PX_TO_SUBPX(80);
    camera_y = PX_TO_SUBPX(72);
    challenge_rng = 0;
    initialized = held_direction = repeat_wait = clock_arm = practicing = 0;
    prism_match_active = 0;
    screen = TITLE;
}

void prism_update(void) BANKED {
    if (!initialized) {
        initialized = 1;
        level = prism_save_init();
        slot = prism_active_profile;
        /* The startup scene uses the original title palette. Apply the
           returning player's grayscale display before accepting input. */
        prism_screens_leave();
        if (prism_vision == PRISM_VISION_GRAYSCALE) {
            prism_title();
            prism_present();
        }
#if PRISM_MINI
        prism_insane = 1;
        mini_title();
#endif
        return;
    }
    UBYTE dir = direction_event();
    advance_challenge_rng();
    prism_music(screen_song());
    switch (screen) {
        case TITLE:
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
                if (!challenge_rng) {
                    challenge_rng = clock_sample() ^ ((UWORD)DIV_REG << 8);
                    if (!challenge_rng) challenge_rng = 1;
                }
                profiles();
            }
            break;
        case PROFILES: update_profiles(dir); break;
        case EDITOR: update_editor(dir); break;
        case SETUP: update_setup(dir); break;
        case LINK_ROLE: update_link_roles(dir); break;
        case LINK_WAITING: case LINK_BOARD: case LINK_SETTLING: case LINK_SCORE: case LINK_LOST:
            update_link(dir); break;
        case LIBRARY: update_library(dir); break;
        case BOARD:
            /* The glow assumes its units hold only placed pieces, so it ends
               before any button that could erase, undo or add a note. */
            if (glow && ((joy_pressed & (J_A | J_B | J_SELECT)) || glow == 1u)) end_glow();
            else if (glow) --glow;
            if ((TIMED || seconds_left) && advance_board_clocks())
                check_grid(PRISM_TIMEOUT);
            else update_board(dir);
            break;
        case CHALLENGE_NOTICE:
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
#if PRISM_MINI
                /* The press time seeds each round's deal or course. */
                challenge_seed = challenge_rng ^ clock_sample() ^ ((UWORD)DIV_REG << 8);
                if (!challenge_seed) challenge_seed = 1;
                challenge_rng = challenge_seed;
#endif
                open_challenge();
            }
            break;
        case CHALLENGE_GAME: {
            UBYTE goal_met, cleared, lost;
            UWORD ticks = frame_delta();
            add_elapsed(ticks);
            prism_shake_tick(ticks);
            if (challenge_kind == PRISM_CHALLENGE_BLOCKS) {
                UBYTE result = prism_blocks_tick(joy, joy_pressed, dir, ticks);
                goal_met = result == PRISM_BLOCKS_GOAL_MET;
                cleared = result == PRISM_BLOCKS_CLEARED;
                lost = result == PRISM_BLOCKS_TOPPED_OUT;
            } else if (challenge_kind == PRISM_CHALLENGE_MINES) {
                UBYTE result = prism_mines_tick(joy_pressed, dir, ticks);
                goal_met = result == PRISM_MINES_GOAL_MET;
                cleared = result == PRISM_MINES_CLEARED;
                lost = result == PRISM_MINES_LOST;
            } else if (challenge_kind == PRISM_CHALLENGE_CELLS) {
                UBYTE result = prism_cells_tick(joy_pressed, dir, ticks);
                goal_met = result == PRISM_CELLS_GOAL_MET;
                cleared = result == PRISM_CELLS_CLEARED;
                lost = result == PRISM_CELLS_LOST;
            } else if (challenge_kind == PRISM_CHALLENGE_MAHJONG) {
                UBYTE result = prism_mahjong_tick(joy_pressed, dir, ticks);
                goal_met = result == PRISM_MAHJONG_GOAL_MET;
                cleared = result == PRISM_MAHJONG_CLEARED;
                lost = result == PRISM_MAHJONG_LOST;
            } else {
                UBYTE result = prism_ski_tick(joy, joy_pressed, dir, ticks);
                goal_met = result == PRISM_SKI_GOAL_MET;
                cleared = result == PRISM_SKI_CLEARED;
                lost = result == PRISM_SKI_LOST;
            }
            if (practicing) {
                /* The goal is met a moment before the result screen ends. */
                if (practice_timing && practice_frames < 65535u - ticks) practice_frames += ticks;
                if (goal_met) practice_timing = 0;
                if (cleared || lost) end_practice(cleared);
                break;
            }
            if (lost) prism_sfx(PRISM_SFX_LOSE);
            if (goal_met && challenge_clears < 65535u) {
                ++challenge_clears;
                prism_record_challenge_win(challenge_clears);
            }
#if PRISM_MINI
            if (cleared) { prism_sfx(PRISM_SFX_GOAL); mini_round(); }
            else if (lost) {
                screen = CHALLENGE_END;
                prism_mini_end(challenge_clears);
            }
            break;
        }
        case CHALLENGE_END:
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) { challenge_clears = 0; mini_round(); }
            else if (INPUT_B_PRESSED) mini_title();
            break;
        case MINI_TITLE:
            /* PRESS START blinks about twice a second. */
            if (!(++mini_blink & 15u)) prism_mini_blink(!(mini_blink & 16u));
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
                prism_sfx(PRISM_SFX_MENU);
                challenge_clears = 0;
                mini_round();
            }
            break;
#else
            if (cleared) resume_after_challenge();
            else if (lost) {
                screen = CHALLENGE_END;
                prism_challenge_end(challenge_kind, challenge_clears);
            }
            break;
        }
        case CHALLENGE_END:
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) library();
            break;
#endif
        case SUBMIT_CONFIRM:
            if (INPUT_A_PRESSED || INPUT_SELECT_PRESSED) check_grid(PRISM_GRID_ERROR);
            else if (INPUT_B_PRESSED || INPUT_START_PRESSED) board();
            break;
        case BLOCK_RECORDS: update_records(dir); break;
        case BOOKS:
            if (INPUT_B_PRESSED || INPUT_A_PRESSED || INPUT_SELECT_PRESSED || (dir & (J_UP | J_DOWN))) {
                prism_sfx(PRISM_SFX_MENU);
                records(PRISM_PRACTICE_NONE);
            }
            break;
        case PAUSE: update_pause(dir); break;
        case TIP:
            if (INPUT_A_PRESSED || INPUT_START_PRESSED) board();
            else if (INPUT_B_PRESSED) library();
            break;
        case GUIDE:
            if (INPUT_A_PRESSED || INPUT_B_PRESSED || INPUT_START_PRESSED || INPUT_SELECT_PRESSED) {
                if (guide_return == PAUSE) pause_menu();
                else library();
            }
            break;
        case SOLVED:
            if (victory_ticks && ++victory_ticks == 9) prism_note(2, 1881, 0x83);
            if (victory_ticks == 18) { prism_note(2, 1949, 0x84); victory_ticks = 0; }
            if (INPUT_B_PRESSED) library();
            else if (INPUT_A_PRESSED || INPUT_START_PRESSED) {
                if (daily) { day = day % DAYS + 1u; play_level(); }
                else if (level == 127) library();
                else { level = shelf_step(level, 1); play_level(); }
            }
            break;
    }
    prism_present();
    if (clock_arm) { last_tick = clock_sample(); clock_arm = 0; }
}
