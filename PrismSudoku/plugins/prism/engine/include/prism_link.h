#ifndef PRISM_LINK_H
#define PRISM_LINK_H

#include <gb/gb.h>

enum { PRISM_LINK_WAIT, PRISM_LINK_PLAY, PRISM_LINK_SETTLING,
       PRISM_LINK_RESULT, PRISM_LINK_LOST };

extern UBYTE prism_link_state, prism_link_local_solved, prism_link_peer_solved;
extern UWORD prism_link_seconds, prism_link_local_score, prism_link_peer_score;

/* Race options, chosen by the host. 0 is the original race: Dawn 001 on, as
   shipped. Otherwise the low bits pick the starting book and REMIX asks for
   remixed puzzles seeded by the session. */
enum { PRISM_RACE_DAWN, PRISM_RACE_TIDE, PRISM_RACE_EMBER, PRISM_RACE_NOVA,
       PRISM_RACE_STARTER, PRISM_RACE_BOOKS };
#define PRISM_RACE_REMIX 8u
#define PRISM_RACE_BOOK(race) ((race) & 7u)
/* The race both consoles agreed on, and the session number that seeds its
   remixes. Valid once the race has started. */
extern UBYTE prism_link_race, prism_link_session;

/* Both consoles poll the protocol through the lobby, race and results. Only
   the host supplies the common time limit (1 .. 1000 seconds) and the race. */
void prism_link_open(UBYTE host, UWORD seconds, UBYTE race) BANKED;
void prism_link_close(void) BANKED;
void prism_link_poll(void) BANKED;

/* Attacks are acknowledged individually. A second read of the same incoming
   event returns 255, as does polling when no new attack is available. */
void prism_link_attack(UBYTE cell) BANKED;
UBYTE prism_link_receive_attack(void) BANKED;

#endif
