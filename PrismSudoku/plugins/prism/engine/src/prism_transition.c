#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include "palette.h"
#include "prism_transition.h"
#include "prism_marks.h"
#include "scroll.h"

/* Texture and map uploads span several LCD scans. Mask them in ink while
   leaving the LCD and engine VBlank interrupts running normally. */
#define INK RGB(2, 3, 5)
#define INK_RAMP INK, INK, INK, INK
static const UWORD cover_palettes[32] = {
    INK_RAMP, INK_RAMP, INK_RAMP, INK_RAMP,
    INK_RAMP, INK_RAMP, INK_RAMP, INK_RAMP
};
static UBYTE covered, shake;

void prism_cover(void) BANKED {
    shake = 0;
    scroll_offset_x = 0;
    prism_marks_on = 0;
    prism_marks_tiles = 0;
    vsync();
    set_bkg_palette(0, 8, cover_palettes);
    covered = 1;
}

void prism_present(void) BANKED {
    if (covered) {
        vsync();
        set_bkg_palette(0, 8, (const UWORD *)BkgPalette);
        covered = 0;
    }
}

/* A short sideways jolt for a mine, a crash or a topped-out well. The
   background slides two pixels either way, so the columns just past each
   edge of the screen are set to the game's blank tile first. */
void prism_shake(UBYTE frames, UBYTE blank) BANKED {
    VBK_REG = 1;
    fill_bkg_rect(20, 0, 1, 18, 0);
    fill_bkg_rect(31, 0, 1, 18, 0);
    VBK_REG = 0;
    fill_bkg_rect(20, 0, 1, 18, blank);
    fill_bkg_rect(31, 0, 1, 18, blank);
    shake = frames;
}

void prism_shake_tick(UWORD ticks) BANKED {
    if (!shake) return;
    shake = ticks >= shake ? 0 : shake - (UBYTE)ticks;
    scroll_offset_x = !shake ? 0 : (shake & 2u) ? 2 : -2;
}
