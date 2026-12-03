#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include "palette.h"
#include "prism_transition.h"
#include "prism_marks.h"

/* Texture and map uploads span several LCD scans. Mask them in ink while
   leaving the LCD and engine VBlank interrupts running normally. */
#define INK RGB(2, 3, 5)
#define INK_RAMP INK, INK, INK, INK
static const UWORD cover_palettes[32] = {
    INK_RAMP, INK_RAMP, INK_RAMP, INK_RAMP,
    INK_RAMP, INK_RAMP, INK_RAMP, INK_RAMP
};
static UBYTE covered;

void prism_cover(void) BANKED {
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
