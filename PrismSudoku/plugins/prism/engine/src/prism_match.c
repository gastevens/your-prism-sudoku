#pragma bank 255
#include <string.h>
#include "prism_match.h"
#include "prism_link.h"
#include "prism_pack.h"

UBYTE prism_match_active;
static UWORD awarded;

void prism_match_new_board(void) BANKED {
    awarded = 0;
    memset(prism_match_sweep, 0, sizeof(prism_match_sweep));
}

void prism_match_begin(void) BANKED {
    prism_match_active = 1;
    memset(prism_match_effects, 0, sizeof(*prism_match_effects));
    prism_match_new_board();
}

UBYTE prism_match_locked(UBYTE cell) BANKED {
    return prism_match_rows[cell / 9] || prism_match_cols[cell % 9];
}

UBYTE prism_match_placed(UBYTE level, const UBYTE *cells, UBYTE cell) BANKED {
    UBYTE box = (cell / 27) * 3 + (cell % 9) / 3;
    UWORD bit = (UWORD)1 << box;
    if (!(awarded & bit) && prism_box_ready(level, cells, box)) {
        awarded |= bit;
        prism_link_local_score = prism_link_local_score > 65525u ? 65535u : prism_link_local_score + 10;
        prism_match_sweep[box] = PRISM_MATCH_SWEEP;
        prism_link_attack(cell);
    }
    for (UBYTE i = 0; i < 81; ++i) if (!cells[i]) return 0;
    if (prism_unready_boxes(level, cells)) return 0;
    if (prism_link_local_solved < 255) ++prism_link_local_solved;
    return 1;
}

static UWORD remaining(UWORD value, UWORD elapsed) {
    return elapsed >= value ? 0 : value - elapsed;
}

UBYTE prism_match_tick(UWORD ticks) BANKED {
    UBYTE changed = 0;
    for (UBYTE i = 0; i < 9; ++i) {
        UWORD row = prism_match_rows[i], col = prism_match_cols[i];
        UBYTE sweep = prism_match_sweep[i];
        prism_match_rows[i] = remaining(row, ticks);
        prism_match_cols[i] = remaining(col, ticks);
        prism_match_sweep[i] = remaining(sweep, ticks);
        if ((row && !prism_match_rows[i]) || (col && !prism_match_cols[i]) ||
            (sweep && (!prism_match_sweep[i] || (sweep - 1u) / PRISM_SWEEP_STEP_FRAMES !=
                                               (prism_match_sweep[i] - 1u) / PRISM_SWEEP_STEP_FRAMES))) changed = 1;
    }
    for (UBYTE i = 0; i < PRISM_MATCH_BOMBS; ++i) {
        prism_match_bomb_t *bomb = &prism_match_bombs[i];
        UBYTE old = bomb->ticks;
        if (!old) continue;
        bomb->ticks = remaining(old, ticks);
        if (old > PRISM_MATCH_WAVE && bomb->ticks <= PRISM_MATCH_WAVE) {
            UWORD after = ticks - (old - PRISM_MATCH_WAVE);
            UWORD hold = remaining(PRISM_MATCH_LOCK, after);
            UBYTE row = bomb->cell / 9, col = bomb->cell % 9;
            if (prism_match_rows[row] < hold) prism_match_rows[row] = hold;
            if (prism_match_cols[col] < hold) prism_match_cols[col] = hold;
        }
        if (old != bomb->ticks && (bomb->ticks <= PRISM_MATCH_WAVE || (old >> 3) != (bomb->ticks >> 3))) changed = 1;
    }
    /* The cable delivers each event once. Keep independent fuses, including
       repeated coordinates from adjacent puzzles. Two seconds can span at
       most two boards with this puzzle pack and the pick/confirm controls. */
    UBYTE cell;
    while ((cell = prism_link_receive_attack()) < 81) {
        for (UBYTE i = 0; i < PRISM_MATCH_BOMBS; ++i) {
            if (prism_match_bombs[i].ticks) continue;
            prism_match_bombs[i].cell = cell;
            prism_match_bombs[i].ticks = PRISM_MATCH_FUSE + PRISM_MATCH_WAVE;
            changed = 1;
            break;
        }
    }
    return changed;
}
