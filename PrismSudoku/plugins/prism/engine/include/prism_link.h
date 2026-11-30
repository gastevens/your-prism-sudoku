#ifndef PRISM_LINK_H
#define PRISM_LINK_H

#include <gb/gb.h>

enum { PRISM_LINK_WAIT, PRISM_LINK_PLAY, PRISM_LINK_SETTLING,
       PRISM_LINK_RESULT, PRISM_LINK_LOST };

extern UBYTE prism_link_state, prism_link_local_solved, prism_link_peer_solved;
extern UWORD prism_link_seconds, prism_link_local_score, prism_link_peer_score;

/* Both consoles poll the protocol through the lobby, race and results. Only
   the host supplies the common time limit (1 .. 1000 seconds). */
void prism_link_open(UBYTE host, UWORD seconds) BANKED;
void prism_link_close(void) BANKED;
void prism_link_poll(void) BANKED;

/* Attacks are acknowledged individually. A second read of the same incoming
   event returns 255, as does polling when no new attack is available. */
void prism_link_attack(UBYTE cell) BANKED;
UBYTE prism_link_receive_attack(void) BANKED;

#endif
