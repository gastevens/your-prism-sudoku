#ifndef PRISM_MATCH_H
#define PRISM_MATCH_H

#include <gb/gb.h>
#include "ui.h"

#define PRISM_MATCH_BOMBS 18
#define PRISM_MATCH_FUSE 120u
#define PRISM_MATCH_WAVE 30u
#define PRISM_MATCH_LOCK 300u
#define PRISM_SWEEP_STEP_FRAMES 6u
#define PRISM_SWEEP_STEPS 8u
#define PRISM_MATCH_SWEEP (2u * PRISM_SWEEP_STEPS * PRISM_SWEEP_STEP_FRAMES)
#define PRISM_MATCH_SECONDS 300u
/* The host picks a race of 3, 5 (the default) or 10 minutes. */
#define PRISM_MATCH_LENGTHS 3u

typedef struct { UBYTE cell, ticks; } prism_match_bomb_t;

/* The native game never invokes the GB Studio dialogue window. Its 256-byte
   text buffer is available throughout a cable match, including during VBlank. */
typedef struct {
    prism_match_bomb_t bombs[PRISM_MATCH_BOMBS];
    UWORD rows[9], cols[9];
    UBYTE sweep[9], appearance[81], desired[81];
} prism_match_effects_t;
typedef char prism_match_fits_text_buffer[
    sizeof(prism_match_effects_t) <= sizeof(ui_text_data) ? 1 : -1];
#define prism_match_effects ((prism_match_effects_t *)(void *)ui_text_data)
#define prism_match_bombs (prism_match_effects->bombs)
#define prism_match_rows (prism_match_effects->rows)
#define prism_match_cols (prism_match_effects->cols)
#define prism_match_sweep (prism_match_effects->sweep)
#define prism_match_appearance (prism_match_effects->appearance)
#define prism_match_desired (prism_match_effects->desired)
extern UBYTE prism_match_active;

void prism_match_begin(void) BANKED;
void prism_match_new_board(void) BANKED;
UBYTE prism_match_placed(UBYTE level, const UBYTE *cells, UBYTE cell) BANKED;
UBYTE prism_match_locked(UBYTE cell) BANKED;
UBYTE prism_match_tick(UWORD ticks) BANKED;

#endif
