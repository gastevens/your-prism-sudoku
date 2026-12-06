#ifndef PRISM_SOUND_H
#define PRISM_SOUND_H
#include <gb/gb.h>

/* Short sound effects. Channel 2 carries the board's blips, channel 1
   rising and falling sweeps, and channel 4 noise for knocks and crashes.
   Nothing plays while the active profile has sound turned off. */
enum {
    PRISM_SFX_PLACE, PRISM_SFX_ERASE, PRISM_SFX_NOTE, PRISM_SFX_MENU,
    PRISM_SFX_REJECT, PRISM_SFX_UNIT, PRISM_SFX_UNITS, PRISM_SFX_SOLVED,
    PRISM_SFX_GOAL, PRISM_SFX_LOSE, PRISM_SFX_CRASH, PRISM_SFX_KNOCK,
    PRISM_SFX_SCORE, PRISM_SFX_PICK, PRISM_SFX_DROP, PRISM_SFX_COUNT
};
void prism_sfx(UBYTE effect) BANKED;
/* One square-wave note on channel 1 (sweep off) or 2. */
void prism_note(UBYTE channel, UWORD frequency, UBYTE envelope) BANKED;
/* Stop the music and every channel at once, for turning sound off. */
void prism_silence(void) BANKED;
/* Background music, on the wave channel only: one loop for the menus, one
   per book and one for the minigames. Asking for the song already playing
   does nothing; nothing plays while the profile has music turned off. */
enum {
    PRISM_SONG_MENU, PRISM_SONG_STARTER, PRISM_SONG_DAWN, PRISM_SONG_TIDE,
    PRISM_SONG_EMBER, PRISM_SONG_NOVA, PRISM_SONG_TRIAL, PRISM_SONG_NONE
};
void prism_music(UBYTE song) BANKED;
#endif
