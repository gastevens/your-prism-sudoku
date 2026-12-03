#ifndef PRISM_SCREENS_H
#define PRISM_SCREENS_H

#include <gbdk/platform.h>

/* Shown on Game Setup. Bump it with each release. */
#define PRISM_VERSION "V3.2"

void prism_title(void) BANKED;
void prism_profiles(UBYTE slot) BANKED;
/* remove: 0 when the profile cannot be deleted, 1 offers it, 2 is armed. */
void prism_editor(const char *name, UBYTE icon, UBYTE field, UBYTE remove) BANKED;
enum { SETUP_SOLO, SETUP_TILES, SETUP_GAME, SETUP_DISPLAY, SETUP_DIFFICULTY, SETUP_LINK };
void prism_setup(UBYTE row, UBYTE unnumbered, UBYTE timed) BANKED;
enum { PRISM_MATCH_ROLE, PRISM_MATCH_WAIT, PRISM_MATCH_LOST, PRISM_MATCH_SETTLING };
/* race: the host's race options from prism_link.h, shown on the role page. */
void prism_link_menu(UBYTE page, UBYTE selection, UBYTE race) BANKED;
void prism_link_result(UBYTE mine, UWORD my_score, UBYTE theirs, UWORD their_score) BANKED;
/* Records also choose a minigame to practise. result shows how the last
   practice round ended. */
enum { PRISM_PRACTICE_NONE, PRISM_PRACTICE_WON, PRISM_PRACTICE_LOST };
void prism_block_records(UBYTE practice_game, UBYTE result) BANKED;
enum { PRISM_GRID_ERROR, PRISM_TIMEOUT };
enum { PRISM_CHALLENGE_MINES, PRISM_CHALLENGE_BLOCKS, PRISM_CHALLENGE_SKI,
       PRISM_CHALLENGE_CELLS, PRISM_CHALLENGE_MAHJONG, PRISM_CHALLENGE_COUNT };
void prism_challenge_notice(UBYTE reason, UBYTE challenge, UWORD clears, UBYTE unready_boxes) BANKED;
void prism_challenge_end(UBYTE challenge, UWORD wins) BANKED;
void prism_library(UBYTE level, UBYTE cleared, UBYTE progress, UBYTE total,
                   UBYTE unnumbered, UBYTE timed, UWORD best) BANKED;
void prism_guide(UBYTE unnumbered, UBYTE timed) BANKED;
/* The daily puzzle page in the library, for days 1 to 999. */
void prism_library_daily(UWORD day) BANKED;
#define PRISM_ARMED_LEAVE 1u
#define PRISM_ARMED_RESTART 2u
/* Check found nothing wrong. Shown on the same line as the armed prompts. */
#define PRISM_NOTE_CLEAN 3u
/* Pause menus by mode: Time Attack keeps its drawn four items, Insane
   Classic adds Fill notes, and Sane Classic also adds Check and Next step. */
enum { PRISM_ITEM_RESUME, PRISM_ITEM_CHECK, PRISM_ITEM_STEP, PRISM_ITEM_FILL, PRISM_ITEM_RESTART,
       PRISM_ITEM_LIBRARY, PRISM_ITEM_GUIDE, PRISM_ITEM_COUNT };
enum { PRISM_MENU_TIMED, PRISM_MENU_INSANE, PRISM_MENU_SANE };
UBYTE prism_pause_count(UBYTE menu) BANKED;
UBYTE prism_pause_action(UBYTE menu, UBYTE index) BANKED;
void prism_pause(UBYTE level, UBYTE item, UBYTE timed, UWORD elapsed, UWORD best,
                 UBYTE leave_armed, UBYTE menu, UWORD day) BANKED;
/* Ask before an Insane grid is checked. */
void prism_submit_confirm(UBYTE empty_cells) BANKED;
void prism_win(UBYTE level, UBYTE total, UBYTE timed, UWORD elapsed,
               UWORD best, UBYTE record, UWORD day) BANKED;
/* The board uses its own tiles. Invalidate the menu art cache before entering it. */
void prism_screens_leave(void) BANKED;

#endif
