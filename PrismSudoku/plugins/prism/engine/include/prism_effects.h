#ifndef PRISM_EFFECTS_H
#define PRISM_EFFECTS_H

#include <gb/gb.h>

void prism_effects_open(void) BANKED;
void prism_effects_cache_face(UBYTE face, const UBYTE *corners) BANKED;
UBYTE prism_effects_plan(void) BANKED;
void prism_effects_write(UBYTE x, UBYTE y, UBYTE state, UBYTE gutters, UBYTE effect) BANKED;

#endif
