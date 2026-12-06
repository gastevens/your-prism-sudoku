#ifndef PRISM_SAVE_H
#define PRISM_SAVE_H
#include <gbdk/platform.h>
#define PRISM_CLEARED 1u
#define PRISM_STARTED 2u
#define PRISM_PROFILES 4u
#define PRISM_NAME_LENGTH 6u
#define PRISM_ICONS 8u
/* Dawn to Nova are puzzles 0-127. The Starter book plays first but is
   stored after them, so older saves keep their puzzle numbers. */
#define PRISM_LEVELS 160u
#define PRISM_STARTER_FIRST 128u
#define PRISM_IS_STARTER(level) ((level) >= PRISM_STARTER_FIRST)

enum {
    PRISM_VISION_ORIGINAL, PRISM_VISION_DEUTERANOPIA, PRISM_VISION_PROTANOPIA,
    PRISM_VISION_TRITANOPIA, PRISM_VISION_GRAYSCALE, PRISM_VISION_COUNT
};

extern UBYTE prism_active_profile;
extern char prism_names[PRISM_PROFILES][PRISM_NAME_LENGTH + 1];
extern UBYTE prism_icons[PRISM_PROFILES], prism_profile_used[PRISM_PROFILES];
extern UBYTE prism_status[PRISM_LEVELS], prism_total;
extern UBYTE prism_colors_only, prism_time_attack, prism_vision;
extern UWORD prism_classic_score, prism_high_score;
extern UBYTE prism_insane;
/* Nonzero when the active profile has all sound turned off, and when it
   has the music turned off (also set whenever prism_muted is). */
extern UBYTE prism_muted, prism_music_off;
/* The Sound setting: music and effects, effects only, or silence. */
enum { PRISM_SOUND_ON, PRISM_SOUND_FX, PRISM_SOUND_OFF };
#define PRISM_SOUND_MODE (prism_muted ? PRISM_SOUND_OFF : prism_music_off ? PRISM_SOUND_FX : PRISM_SOUND_ON)
extern UWORD prism_blocks_best;
extern uint32_t prism_blocks_total;

/* A new profile's name until the player picks one: PLAYER, SECOND,
   THIRD or FOURTH, so four fresh profiles never share a name. Copies it,
   with its terminator, into out (7 bytes). */
void prism_default_name(UBYTE slot, char *out) BANKED;
UBYTE prism_save_init(void) BANKED;
UBYTE prism_select_profile(UBYTE slot) BANKED;
void prism_set_identity(UBYTE slot, const char *name, UBYTE icon) BANKED;
/* Deletes a saved profile unless it is the only one. Returns 1 on success. */
UBYTE prism_delete_profile(UBYTE slot) BANKED;
void prism_set_modes(UBYTE colors, UBYTE timed) BANKED;
void prism_set_vision(UBYTE vision) BANKED;
void prism_set_insane(UBYTE insane) BANKED;
void prism_set_sound(UBYTE mode) BANKED;
/* A suspended Insane run: leaving one through Level Select keeps it, and
   opening the same puzzle in the same modes resumes it once. */
typedef struct { UBYTE level, flags, cursor, choice; UWORD seconds, elapsed, clears; } prism_run_t;
void prism_suspend(const prism_run_t *run, const UBYTE *cells) BANKED;
UBYTE prism_resume(UBYTE level, UBYTE flags, prism_run_t *run, UBYTE *cells) BANKED;
/* The level of the run suspended in these modes, or 0xff when none. */
UBYTE prism_suspended_level(UBYTE flags) BANKED;
/* Fastest full practice round per minigame, in seconds; 0 when none. */
#define PRISM_PRACTICE_GAMES 5u
UWORD prism_practice_best(UBYTE game) BANKED;
/* Keeps seconds if it beats the stored time. Returns 1 for a new best. */
UBYTE prism_record_practice(UBYTE game, UWORD seconds) BANKED;
/* Call once per won challenge with this attempt's new win count. */
void prism_record_challenge_win(UWORD run_wins) BANKED;
void prism_remember_level(UBYTE level) BANKED;
void prism_restore(UBYTE level, UBYTE *cells, UBYTE *cursor, UBYTE *choice) BANKED;
void prism_store(UBYTE level, const UBYTE *cells, const UBYTE *givens, UBYTE cursor, UBYTE choice, UBYTE won) BANKED;
/* Pencil notes are kept for one Sane Classic puzzle per profile, the last
   one whose notes changed. masks takes 88 words. */
void prism_store_notes(UBYTE level) BANKED;
UBYTE prism_restore_notes(UBYTE level, UWORD *masks) BANKED;
/* Sane bests are kept per tile style. Insane keeps one best per puzzle. */
UWORD prism_best(UBYTE level, UBYTE colors, UBYTE insane) BANKED;
UBYTE prism_submit_time(UBYTE level, UBYTE colors, UBYTE insane, UWORD seconds) BANKED;
UWORD prism_run_score(UBYTE level, UWORD seconds) BANKED;
/* Daily puzzle records for the active profile. */
enum { PRISM_DAILY_LAST, PRISM_DAILY_STREAK, PRISM_DAILY_LONGEST,
       PRISM_DAILY_BEST_SANE, PRISM_DAILY_BEST_INSANE, PRISM_DAILY_STATS };
UWORD prism_daily_stat(UBYTE which) BANKED;
/* Records a cleared day and returns 1 for a new best time. */
UBYTE prism_daily_finish(UWORD day, UBYTE insane, UWORD seconds) BANKED;
#endif
