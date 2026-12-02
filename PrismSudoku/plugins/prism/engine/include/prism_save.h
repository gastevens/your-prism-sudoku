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
extern UWORD prism_blocks_best;
extern uint32_t prism_blocks_total;

UBYTE prism_save_init(void) BANKED;
UBYTE prism_select_profile(UBYTE slot) BANKED;
void prism_set_identity(UBYTE slot, const char *name, UBYTE icon) BANKED;
/* Deletes a saved profile unless it is the only one. Returns 1 on success. */
UBYTE prism_delete_profile(UBYTE slot) BANKED;
void prism_set_modes(UBYTE colors, UBYTE timed) BANKED;
void prism_set_vision(UBYTE vision) BANKED;
void prism_set_insane(UBYTE insane) BANKED;
/* Call once per won challenge with this attempt's new win count. */
void prism_record_challenge_win(UWORD run_wins) BANKED;
void prism_remember_level(UBYTE level) BANKED;
void prism_restore(UBYTE level, UBYTE *cells, UBYTE *cursor, UBYTE *choice) BANKED;
void prism_store(UBYTE level, const UBYTE *cells, const UBYTE *givens, UBYTE cursor, UBYTE choice, UBYTE won) BANKED;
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
