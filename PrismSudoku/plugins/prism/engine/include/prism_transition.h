#ifndef PRISM_TRANSITION_H
#define PRISM_TRANSITION_H
#include <gb/gb.h>
void prism_cover(void) BANKED;
void prism_present(void) BANKED;
void prism_shake(UBYTE frames, UBYTE blank) BANKED;
void prism_shake_tick(UWORD ticks) BANKED;
#endif
