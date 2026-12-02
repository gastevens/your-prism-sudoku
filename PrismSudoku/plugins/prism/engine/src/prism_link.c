#pragma bank 255

#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "sio.h"
#include "prism_link.h"

/* Only markers have bit 7 set. A dropped byte or an unplugged cable (0xff)
   cannot start a plausible packet. Opposite markers also reject two hosts
   or two guests. Increment the marker pair for incompatible wire formats. */
enum { HOST_MARK = 0xb5, GUEST_MARK = 0xca, EMPTY = 0xff, NO_BOMB = 0x7f,
       BODY = 9, FRAME_BYTES = BODY + 2, QUEUE = 16,
       LEAD_IN = 100, TIMEOUT = 180, ACK_HOLD = 66 };
enum { HELLO, READY, ARMED, RACING, FROZEN, COMMIT, RECEIPT, FINAL };

UBYTE prism_link_state, prism_link_local_solved, prism_link_peer_solved;
UWORD prism_link_seconds, prism_link_local_score, prism_link_peer_score;
UBYTE prism_link_race, prism_link_session;

/* Before the race the bomb byte carries the race options: the host offers
   them in HELLO and the guest echoes them in READY. The original race sends
   NO_BOMB there, exactly as before, so an older guest can still join it. A
   guest that does not echo other options never lets the host arm. Option
   bytes sit above the 81 board cells, so they can never read as a bomb. */
#define RACE_BYTE(race) ((race) ? (UBYTE)(0x60u | (race)) : (UBYTE)NO_BOMB)

/* GB Studio's unused serial packet buffer is 32 bytes. While this driver
   owns SIO we use it for the outgoing frame and two receive buffers, keeping
   stack space available during board draws and nested interrupts. */
#define outgoing (link_packet)
#define incoming (link_packet + FRAME_BYTES)
#define mailbox (link_packet + FRAME_BYTES + BODY)
#if LINK_MAX_PACKET_LENGTH < 29
#error Prism link needs at least 29 bytes of serial packet storage.
#endif

static UBYTE active, host, saved_sio_ie, session_number;
static volatile UBYTE phase, nonce, tx_index, rx_index, received, skip_tick;
static volatile UWORD ticks_left, header_at, mailbox_at;
static volatile UBYTE out_solved, out_ack, out_sequence, out_cell, race_byte;
static volatile UWORD out_score;
static UBYTE queued[QUEUE], first, count, pending_cell;
static UWORD duration, last_peer, receipt_at;

static UWORD now(void) {
    UWORD tick;
    __critical { tick = sys_time; }
    return tick;
}

/* 70224 LCD dots per VBlank, 4194304 per second. Keeping the full VBlank
   count on the wire lets both consoles stop accepting edits at the same
   deadline even while the other screen is busy drawing a puzzle. */
static UWORD seconds_to_ticks(UWORD seconds) {
    return (UWORD)(((uint32_t)seconds * 262144ul) / 4389ul);
}

static UWORD ticks_to_seconds(UWORD ticks) {
    return (UWORD)(((uint32_t)ticks * 4389ul + 262143ul) >> 18);
}

static UBYTE checksum(const UBYTE *data) {
    UBYTE v = 0x53, i;
    for (i = 0; i < BODY; ++i)
        v = (((v << 1) | (v >> 6)) ^ data[i]) & 0x7f;
    return v;
}

static void frame_start(void) {
    UWORD t = ticks_left, score = out_score;
    outgoing[0] = host ? HOST_MARK : GUEST_MARK;
    outgoing[1] = nonce;
    outgoing[2] = phase | (out_ack << 3) | (out_sequence << 4) | ((out_solved >> 7) << 5);
    outgoing[3] = t & 0x7f;
    outgoing[4] = (t >> 7) & 0x7f;
    outgoing[5] = (t >> 14) | ((score >> 14) << 2);
    outgoing[6] = out_solved & 0x7f;
    outgoing[7] = score & 0x7f;
    outgoing[8] = (score >> 7) & 0x7f;
    outgoing[9] = out_cell;
    outgoing[10] = checksum(outgoing + 1);
}

static void accept_byte(UBYTE value) {
    if (value & 0x80) {
        rx_index = EMPTY;
        if (value == (host ? GUEST_MARK : HOST_MARK)) {
            rx_index = 0;
            header_at = sys_time;
        }
    } else if (rx_index < BODY) {
        incoming[rx_index++] = value;
    } else if (rx_index == BODY) {
        if (value == checksum(incoming)) {
            memcpy(mailbox, incoming, BODY);
            mailbox_at = header_at;
            received = 1;
        }
        rx_index = EMPTY;
    }
}

/* Fixed-ROM IRQ shim calls the banked pump so the bulk of the transport
   does not consume ROM0. No banked address survives a callback. */
void prism_link_vblank_pump(void) BANKED {
    UBYTE done = IF_REG & SIO_IFLAG;
    if ((phase == ARMED || phase == RACING) && ticks_left) --ticks_left;

    if (done) {
        UBYTE byte = SB_REG;
        IF_REG &= (UBYTE)~SIO_IFLAG;
        SC_REG = 0;
        accept_byte(byte);
    }
    if (host) {
        /* The external-clock side has a whole VBlank between bytes to
           rearm, even if the two LCDs have different VBlank phases. */
        skip_tick ^= 1u;
        if (skip_tick) return;
    } else if (!done && (SC_REG & 0x80u)) return;

    if (!tx_index) frame_start();
    SC_REG = 0;
    SB_REG = outgoing[tx_index];
    if (++tx_index == FRAME_BYTES) tx_index = 0;
    SC_REG = host ? 0x81 : 0x80;
}

static void link_vblank(void) NONBANKED {
    prism_link_vblank_pump();
}

void prism_link_close(void) BANKED {
    if (!active) return;
    __critical {
        remove_VBL(link_vblank);
        SC_REG = 0;
        IF_REG &= (UBYTE)~SIO_IFLAG;
        SB_REG = 0x66; /* GB Studio DT_IDLE */
        SC_REG = 0x80;
        IE_REG |= saved_sio_ie;
        active = 0;
    }
}

void prism_link_open(UBYTE is_host, UWORD seconds, UBYTE race) BANKED {
    prism_link_close();
    host = !!is_host;
    prism_link_race = host && PRISM_RACE_BOOK(race) < PRISM_RACE_BOOKS ? race & 15u : 0;
    if (seconds < 1) seconds = 1;
    if (seconds > 1000) seconds = 1000;
    duration = host ? seconds_to_ticks(seconds) : 0;
    nonce = 0;
    if (host) {
        ++session_number;
        nonce = (UBYTE)(session_number + DIV_REG + (UBYTE)now()) & 0x7f;
        if (!nonce) nonce = 1;
    }
    phase = HELLO;
    prism_link_state = PRISM_LINK_WAIT;
    prism_link_local_solved = prism_link_peer_solved = 0;
    prism_link_local_score = prism_link_peer_score = 0;
    prism_link_seconds = host ? seconds : 0;
    ticks_left = duration;
    tx_index = received = skip_tick = first = count = 0;
    out_solved = out_score = out_sequence = out_ack = 0;
    rx_index = pending_cell = EMPTY;
    out_cell = race_byte = RACE_BYTE(prism_link_race);
    prism_link_session = nonce;
    last_peer = now();
    __critical {
        saved_sio_ie = IE_REG & SIO_IFLAG;
        IE_REG &= (UBYTE)~SIO_IFLAG;
        link_byte_sent = 0;
        link_operation_mode = LINK_MODE_NONE;
        SIO_status = IO_IDLE;
        SC_REG = 0;
        IF_REG &= (UBYTE)~SIO_IFLAG;
        active = 1;
        add_VBL(link_vblank);
    }
}

static void send_next(void) {
    if (count) {
        out_sequence ^= 1u;
        out_cell = queued[first];
    } else out_cell = NO_BOMB;
}

void prism_link_attack(UBYTE cell) BANKED {
    if (cell >= 81 || prism_link_state != PRISM_LINK_PLAY) return;
    /* Normal play generates at most nine awards before an entire fresh grid
       must be filled. Never silently discard a credited attack. */
    if (count == QUEUE) {
        prism_link_state = PRISM_LINK_LOST;
        prism_link_close();
        return;
    }
    queued[(first + count) & (QUEUE - 1)] = cell;
    if (++count == 1) { __critical { send_next(); } }
}

UBYTE prism_link_receive_attack(void) BANKED {
    UBYTE cell = pending_cell;
    pending_cell = EMPTY;
    return cell;
}

static void settle(void) {
    prism_link_seconds = 0;
    __critical { ticks_left = 0; phase = FROZEN; }
    prism_link_state = PRISM_LINK_SETTLING;
}

static void peer_frame(const UBYTE *p, UWORD at, UWORD tick) {
    UBYTE peer_phase = p[1] & 7u;
    UBYTE peer_sequence = (p[1] >> 4) & 1u;
    UBYTE solved = p[5] | ((p[1] & 0x20u) << 2);
    UWORD remaining = p[2] | ((UWORD)p[3] << 7) | ((UWORD)(p[4] & 3u) << 14);
    UWORD score = p[6] | ((UWORD)p[7] << 7) | ((UWORD)(p[4] >> 2) << 14);
    if (!p[0] || (p[4] & 0x70u)) return;

    if (!host && (phase == HELLO || phase == READY) && peer_phase == HELLO) {
        UBYTE race = p[8] >= 0x60u && p[8] < 0x70u ? p[8] & 15u : 0;
        if (!remaining || remaining > seconds_to_ticks(1000)) return;
        if (p[8] != NO_BOMB && (!race || PRISM_RACE_BOOK(race) >= PRISM_RACE_BOOKS)) return;
        duration = remaining;
        prism_link_race = race;
        prism_link_session = p[0];
        __critical {
            nonce = p[0]; ticks_left = duration; phase = READY;
            out_cell = race_byte = RACE_BYTE(race);
        }
    }
    if (p[0] != nonce || (phase >= RACING && peer_phase < ARMED)) return;
    last_peer = tick;

    if (host && phase == HELLO && peer_phase == READY && p[8] == race_byte) {
        __critical { ticks_left = duration + LEAD_IN; phase = ARMED; }
    }
    if (!host && peer_phase >= ARMED && (phase == READY || phase == ARMED || phase == RACING)) {
        UWORD age = (UWORD)(tick - at) + 1u;
        UWORD estimate = remaining > age ? remaining - age : 0;
        __critical {
            ticks_left = estimate;
            if (phase == READY) phase = ARMED;
        }
    }

    if (peer_phase >= ARMED && phase >= ARMED) {
        if (solved > prism_link_peer_solved) prism_link_peer_solved = solved;
        if (score > prism_link_peer_score) prism_link_peer_score = score;
    }
    if (phase == RACING && peer_phase == RACING) {
        if (count && ((p[1] >> 3) & 1u) == out_sequence) {
            first = (first + 1u) & (QUEUE - 1);
            --count;
            __critical { send_next(); }
        }
        if (p[8] < 81 && peer_sequence != out_ack && pending_cell == EMPTY) {
            pending_cell = p[8];
            out_ack = peer_sequence;
        }
    }
    /* Both scores are frozen before the host commits them. The guest echoes
       a receipt and only displays results after seeing the host's FINAL.
       The host keeps FINAL on the wire before allowing results dismissal. */
    if (host && phase == FROZEN && peer_phase == FROZEN) phase = COMMIT;
    if (!host && phase == FROZEN && peer_phase == COMMIT) phase = RECEIPT;
    if (host && phase == COMMIT && peer_phase == RECEIPT) {
        phase = FINAL;
        receipt_at = tick;
    }
    if (!host && phase == RECEIPT && peer_phase == FINAL) prism_link_state = PRISM_LINK_RESULT;
}

void prism_link_poll(void) BANKED {
    UBYTE packet[BODY], available;
    UWORD at, tick, remaining;
    if (!active || prism_link_state == PRISM_LINK_LOST) return;
    __critical {
        out_solved = prism_link_local_solved;
        out_score = prism_link_local_score;
        tick = sys_time;
        available = received;
        if (available) {
            memcpy(packet, mailbox, BODY);
            at = mailbox_at;
            received = 0;
        } else at = 0;
    }
    if (available) peer_frame(packet, at, tick);
    __critical { remaining = ticks_left; }
    if (phase == ARMED && remaining <= duration) {
        __critical {
            phase = RACING;
            /* The race options have done their job; the byte is for bombs now. */
            if (!count) out_cell = NO_BOMB;
        }
        prism_link_state = PRISM_LINK_PLAY;
    }
    if (phase == RACING && !remaining) settle();
    if (phase == RACING || phase == READY || phase == ARMED) {
        if (remaining > duration) remaining = duration;
        prism_link_seconds = ticks_to_seconds(remaining);
    }
    if (host && phase == FINAL && (UWORD)(tick - receipt_at) >= ACK_HOLD)
        prism_link_state = PRISM_LINK_RESULT;
    if (phase >= ARMED && prism_link_state != PRISM_LINK_RESULT &&
        (UWORD)(tick - last_peer) >= TIMEOUT) {
        prism_link_state = PRISM_LINK_LOST;
        prism_link_close();
    }
}
