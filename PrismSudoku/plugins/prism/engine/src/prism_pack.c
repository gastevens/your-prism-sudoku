#pragma bank 255
#include <gbdk/platform.h>
#include "prism_levels.h"

void prism_load_givens(UBYTE level, UBYTE *out) BANKED {
    const UBYTE *packed = prism_levels[level];
    for (UBYTE i = 0; i < 81; i += 2) {
        UBYTE value = *packed++;
        out[i] = value >> 4;
        if (i < 80) out[i + 1] = value & 15;
    }
}
