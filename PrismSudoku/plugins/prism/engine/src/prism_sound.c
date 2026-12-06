#pragma bank 255
#include <gb/gb.h>
#include "prism_sound.h"
#include "prism_save.h"
#include "music_manager.h"

#define SONG(name) BANKREF_EXTERN(prism_song_##name) extern const hUGESong_t prism_song_##name;
SONG(menu) SONG(starter) SONG(dawn) SONG(tide) SONG(ember) SONG(nova) SONG(trial)

static UBYTE playing = PRISM_SONG_NONE;

/* Each effect: channel (1, 2 or 4), then for squares the sweep or duty,
   envelope and 11-bit frequency; for noise the envelope and polynomial. */
typedef struct { UBYTE channel, shape, envelope; UWORD tone; } effect_t;

static const effect_t effects[PRISM_SFX_COUNT] = {
    { 2, 0x80, 0x61, 1862 },  /* place: the board's familiar blip */
    { 2, 0x80, 0x51, 1518 },  /* erase or undo: a step lower */
    { 2, 0x40, 0x31, 1924 },  /* note: a thin tick */
    { 2, 0x80, 0x41, 1750 },  /* menu choice */
    { 4, 0x00, 0x92, 0x5d },  /* reject: a short buzz */
    { 1, 0x15, 0x72, 1985 },  /* a row, column or box finished */
    { 1, 0x16, 0x82, 2010 },  /* two or three at once */
    { 1, 0x17, 0x84, 1798 },  /* puzzle solved */
    { 1, 0x14, 0x83, 1881 },  /* minigame goal reached */
    { 1, 0x2c, 0xa4, 1650 },  /* lost: a falling sweep */
    { 4, 0x00, 0xc3, 0x71 },  /* crash, mine or top-out rumble */
    { 4, 0x00, 0x41, 0x22 },  /* knock: a block locks, a card lands */
    { 1, 0x13, 0x73, 1840 },  /* score: a line, a card home, a pair */
    { 2, 0x40, 0x41, 1950 },  /* pick up, flag */
    { 2, 0x40, 0x41, 1650 },  /* put down, dig */
};

static void power(UBYTE channels) {
    NR52_REG = 0x80;
    NR50_REG = 0x77;
    NR51_REG |= channels;
}

void prism_note(UBYTE channel, UWORD frequency, UBYTE envelope) BANKED {
    if (prism_muted) return;
    if (channel == 1) {
        power(0x11);
        NR10_REG = 0;
        NR11_REG = 0x80;
        NR12_REG = envelope;
        NR13_REG = (UBYTE)frequency;
        NR14_REG = 0x80 | (frequency >> 8);
    } else {
        power(0x22);
        NR21_REG = 0x80;
        NR22_REG = envelope;
        NR23_REG = (UBYTE)frequency;
        NR24_REG = 0x80 | (frequency >> 8);
    }
}

void prism_sfx(UBYTE effect) BANKED {
    const effect_t *e = &effects[effect];
    if (prism_muted || effect >= PRISM_SFX_COUNT) return;
    if (e->channel == 1) {
        power(0x11);
        NR10_REG = e->shape;
        NR11_REG = 0x80;
        NR12_REG = e->envelope;
        NR13_REG = (UBYTE)e->tone;
        NR14_REG = 0x80 | (e->tone >> 8);
    } else if (e->channel == 2) {
        power(0x22);
        NR21_REG = e->shape;
        NR22_REG = e->envelope;
        NR23_REG = (UBYTE)e->tone;
        NR24_REG = 0x80 | (e->tone >> 8);
    } else {
        power(0x88);
        NR41_REG = 0;
        NR42_REG = e->envelope;
        NR43_REG = (UBYTE)e->tone;
        NR44_REG = 0x80;
    }
}

void prism_silence(void) BANKED {
    music_stop();
    playing = PRISM_SONG_NONE;
    NR52_REG = 0;
}

void prism_music(UBYTE song) BANKED {
    if (prism_music_off) song = PRISM_SONG_NONE;
    if (song == playing) return;
    playing = song;
    if (song == PRISM_SONG_NONE) { music_stop(); return; }
    /* The songs only use the wave channel; keep the driver off the others
       so the sound effects there are never cut short. */
    music_global_mute_mask = MUSIC_CH_1 | MUSIC_CH_2 | MUSIC_CH_4;
    power(0x44);
    switch (song) {
        case PRISM_SONG_MENU: music_load(BANK(prism_song_menu), &prism_song_menu); break;
        case PRISM_SONG_STARTER: music_load(BANK(prism_song_starter), &prism_song_starter); break;
        case PRISM_SONG_DAWN: music_load(BANK(prism_song_dawn), &prism_song_dawn); break;
        case PRISM_SONG_TIDE: music_load(BANK(prism_song_tide), &prism_song_tide); break;
        case PRISM_SONG_EMBER: music_load(BANK(prism_song_ember), &prism_song_ember); break;
        case PRISM_SONG_NOVA: music_load(BANK(prism_song_nova), &prism_song_nova); break;
        default: music_load(BANK(prism_song_trial), &prism_song_trial); break;
    }
}
