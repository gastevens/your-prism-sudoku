#pragma bank 255
#include "prism_save.h"
#include "prism_pack.h"
#include <string.h>

/* One 8 KiB bank per profile. Slot zero uses bank three so its upgrade
   can finish before any writes overlap the old bank-one/two puzzle data. */
#define LEVELS PRISM_LEVELS
/* Saves before the Starter book held the four main books only. */
#define OLD_LEVELS 128u
#define LEVEL_BASE 0x0100u
/* Each puzzle keeps a 41-byte record: mark, level, flags, cursor, choice,
   the player's pieces for the empty cells only (two per byte, up to 56
   cells), the two Sane bests, the best run score and a checksum. Room is
   kept for 168 puzzles, so a fifth book fits in the same bank. */
#define LEVEL_SLOTS 168u
#define RECORD_SIZE 41u
#define RECORD_MARK 0xd4u
#define ENTRIES 5u
#define GRID_CELLS 56u
#define TIME_NUMBERED 33u
#define TIME_COLORS 35u
#define RUN_POINTS 37u
#define JOURNAL 0x1c00u
#define PROFILE_A 0x1e00u
#define GLOBAL_A 0x1e40u
#define BLOCKS_A 0x1e80u
/* Insane Time Attack keeps one best per puzzle. The signature is written
   after the table is cleared, so old saves start empty. */
#define INSANE_TIMES 0x1c40u
#define INSANE_SIGN 0x1fd0u
/* The v3 layout used 54-byte records holding every cell, and a 128-entry
   Insane table. A bank without the layout signature is converted once.
   Progress is kept twice, so a torn update leaves the previous value. */
#define OLD_RECORD_SIZE 54u
#define OLD_MARK 0xd2u
#define OLD_TIMES 0x1ec0u
/* The daily puzzle record: last day cleared, current and longest streak,
   and the best Sane and Insane times. Two alternating copies. */
#define DAILY_A 0x1da0u
#define DAILY_MARK 0xb9u
#define DAILY_SIZE 14u
/* Pencil notes for the last Sane Classic puzzle touched: mark, level, the
   board's 11 note-store tiles (81 masks of two bytes, padded to 88) and a
   checksum. They reuse the v3 Insane table, which nothing reads once the
   bank carries the layout signature. */
#define NOTES_A OLD_TIMES
#define NOTES_MARK 0xe1u
#define NOTES_TILES 11u
#define NOTES_SIZE (2u + NOTES_TILES * 16u + 2u)
/* Fastest full practice round per minigame, after the notes in the same
   spare table: a mark, then per game the seconds (two bytes) and a check
   byte, so a torn write loses at most the one time being replaced. */
#define PRACTICE_A (OLD_TIMES + 0xe0u)
#define PRACTICE_MARK 0x9du
/* One suspended Insane run per profile, in the spare record slots after
   the 160 puzzles (cleared with them): mark, level, mode flags, cursor,
   choice, the clock, time used and wins, all 81 cells and a checksum. */
#define SUSPEND_A (LEVEL_BASE + (UWORD)PRISM_LEVELS * RECORD_SIZE)
#define SUSPEND_MARK 0xc5u
#define SUSPEND_HEAD 11u
#define SUSPEND_SIZE (SUSPEND_HEAD + 81u + 2u)
#define MIGRATE_A 0x1fe0u
#define MIGRATE_B 0x1fe4u
#define LAYOUT_SIGN 0x1fe8u
/* Dawn 017-032 were replaced to soften the step into Tide. A bank without
   this signature drops those sixteen records and Insane bests once. */
#define BRIDGE_SIGN 0x1fd8u
#define BRIDGE_FIRST 16u
#define BRIDGE_END 32u
#define SECOND_COPY 0x20u
#define PROFILE_MARK 0xa6u
#define GLOBAL_MARK 0xabu
#define BLOCKS_MARK 0xc5u
#define PROFILE_SIZE 13u
#define GLOBAL_SIZE 9u
#define BLOCKS_SIZE 11u

#ifndef PRISM_SRAM
#define PRISM_SRAM(offset) ((volatile UBYTE *)(0xa000u + (UWORD)(offset)))
#endif
#ifndef PRISM_WRITE
#define PRISM_WRITE(address, value) (*(address) = (value))
#endif
#define PROFILE_BANK(slot) (((slot) + 3u) & 3u)

UBYTE prism_active_profile;
char prism_names[PRISM_PROFILES][PRISM_NAME_LENGTH + 1];
UBYTE prism_icons[PRISM_PROFILES], prism_profile_used[PRISM_PROFILES];
UBYTE prism_status[LEVELS], prism_total;
UBYTE prism_colors_only, prism_time_attack, prism_vision;
UWORD prism_classic_score, prism_high_score;
UBYTE prism_insane, prism_muted, prism_music_off;
UWORD prism_blocks_best;
uint32_t prism_blocks_total;

static UBYTE last_level[PRISM_PROFILES], modes[PRISM_PROFILES];
/* Shared scratch keeps records off the handheld's stack. The bytes after
   a record hold a puzzle's clue flags while it is being converted. */
static UBYTE scratch[RECORD_SIZE + 11u];
#define CLUE_FLAGS (scratch + RECORD_SIZE)

static void close_ram(void) {
    SWITCH_RAM(0);
    DISABLE_RAM;
}

static UWORD read_word(const volatile UBYTE *p) {
    return ((UWORD)p[1] << 8) | p[0];
}

static void write_word(UBYTE *p, UWORD value) {
    p[0] = (UBYTE)value;
    p[1] = (UBYTE)(value >> 8);
}

static UWORD checksum(const volatile UBYTE *data, UBYTE end, UBYTE seed) {
    UBYTE a = seed, b = 0x65;
    for (UBYTE i = 1; i < end; i++) {
        a += data[i];
        b += a;
    }
    return ((UWORD)b << 8) | a;
}

static UBYTE checked(const volatile UBYTE *data, UBYTE size, UBYTE seed, UBYTE mark) {
    return data[0] == mark && read_word(data + size - 2u) == checksum(data, size - 2u, seed);
}

static void copy_body(volatile UBYTE *to, const volatile UBYTE *from, UBYTE size) {
    for (UBYTE i = 1; i < size; i++) PRISM_WRITE(to + i, from[i]);
}

static void commit(volatile UBYTE *to, const volatile UBYTE *from, UBYTE size, UBYTE mark) {
    PRISM_WRITE(to, 0);
    copy_body(to, from, size);
    PRISM_WRITE(to, mark);
}

/* Both profile identity/bookmark and last-used slot use alternating copies.
   The most recent valid generation wins, also across an 8-bit wrap. */
static volatile UBYTE *latest(volatile UBYTE *first, UBYTE size, UBYTE seed, UBYTE mark) {
    volatile UBYTE *second = first + SECOND_COPY;
    UBYTE has_first = checked(first, size, seed, mark);
    if (checked(second, size, seed, mark) &&
        (!has_first || (UBYTE)(second[1] - first[1]) < 128u)) return second;
    return has_first ? first : 0;
}

static void save_metadata(volatile UBYTE *first, UBYTE size, UBYTE seed, UBYTE mark) {
    volatile UBYTE *old = latest(first, size, seed, mark);
    scratch[1] = old ? old[1] + 1u : 0;
    write_word(scratch + size - 2u, checksum(scratch, size - 2u, seed));
    commit(old == first ? first + SECOND_COPY : first, scratch, size, mark);
}

static void save_profile(UBYTE slot) {
    SWITCH_RAM(PROFILE_BANK(slot));
    scratch[2] = prism_icons[slot];
    scratch[3] = last_level[slot];
    scratch[4] = modes[slot];
    memcpy(scratch + 5, prism_names[slot], PRISM_NAME_LENGTH);
    save_metadata(PRISM_SRAM(PROFILE_A), PROFILE_SIZE, slot, PROFILE_MARK);
}

static void save_active(UBYTE slot) {
    SWITCH_RAM(PROFILE_BANK(0));
    memcpy(scratch + 2, "PSV2", 4);
    scratch[6] = slot;
    save_metadata(PRISM_SRAM(GLOBAL_A), GLOBAL_SIZE, 0x93, GLOBAL_MARK);
}

/* The two new metadata slots are outside the v2.2 profile, global, puzzle
   and journal ranges. Both counters commit together, including on rollover. */
static void save_blocks(void) {
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    /* Bit 1 turns all sound off, bit 2 the music only. Older builds read
       bit 0 only. */
    scratch[2] = prism_insane | (prism_muted << 1) | (prism_music_off << 2);
    write_word(scratch + 3, prism_blocks_best);
    write_word(scratch + 5, (UWORD)prism_blocks_total);
    write_word(scratch + 7, (UWORD)(prism_blocks_total >> 16));
    save_metadata(PRISM_SRAM(BLOCKS_A), BLOCKS_SIZE, prism_active_profile, BLOCKS_MARK);
    close_ram();
}

static void load_blocks(UBYTE slot) {
    volatile UBYTE *rec = latest(PRISM_SRAM(BLOCKS_A), BLOCKS_SIZE, slot, BLOCKS_MARK);
    prism_insane = prism_muted = prism_music_off = 0;
    prism_blocks_best = 0;
    prism_blocks_total = 0;
    if (rec) {
        prism_insane = rec[2] & 1u;
        prism_muted = (rec[2] >> 1) & 1u;
        prism_music_off = prism_muted | ((rec[2] >> 2) & 1u);
        prism_blocks_best = read_word(rec + 3);
        prism_blocks_total = ((uint32_t)read_word(rec + 7) << 16) | read_word(rec + 5);
    }
}

static const UBYTE insane_sign[4] = { 'I', 'T', 'M', '1' };

static void prepare_insane_times(void) {
    volatile UBYTE *sign = PRISM_SRAM(INSANE_SIGN);
    for (UBYTE i = 0; i < 4; ++i) if (sign[i] != insane_sign[i]) goto reset;
    return;
reset:
    for (UBYTE i = 0; i < 4; ++i) PRISM_WRITE(sign + i, 0);
    for (UWORD i = 0; i < LEVEL_SLOTS * 2u; ++i) PRISM_WRITE(PRISM_SRAM(INSANE_TIMES + i), 0);
    for (UBYTE i = 0; i < 4; ++i) PRISM_WRITE(sign + i, insane_sign[i]);
}

static volatile UBYTE *level_record(UBYTE level) {
    return PRISM_SRAM(LEVEL_BASE + (UWORD)level * RECORD_SIZE);
}

static volatile UBYTE *old_record(UBYTE level) {
    return PRISM_SRAM(LEVEL_BASE + (UWORD)level * OLD_RECORD_SIZE);
}

static UBYTE nibble(const volatile UBYTE *grid, UBYTE i) {
    UBYTE pair = grid[i >> 1];
    return (i & 1u) ? (pair & 15u) : (pair >> 4);
}

/* Cells are packed in order, so an even cell starts a fresh byte. */
static void put_nibble(UBYTE *grid, UBYTE i, UBYTE digit) {
    if (i & 1u) grid[i >> 1] |= digit;
    else grid[i >> 1] = digit << 4;
}

static const UBYTE bridge_sign[4] = { 'D', 'W', 'N', '2' };

/* Runs after journal recovery, so a replayed write to an old puzzle is
   dropped too. The signature is written last. */
static void prepare_bridge(void) {
    volatile UBYTE *sign = PRISM_SRAM(BRIDGE_SIGN);
    for (UBYTE i = 0; i < 4; ++i) if (sign[i] != bridge_sign[i]) goto reset;
    return;
reset:
    for (UBYTE level = BRIDGE_FIRST; level < BRIDGE_END; ++level) {
        volatile UBYTE *best = PRISM_SRAM(OLD_TIMES + ((UWORD)level << 1));
        PRISM_WRITE(old_record(level), 0);
        PRISM_WRITE(best, 0);
        PRISM_WRITE(best + 1, 0);
    }
    for (UBYTE i = 0; i < 4; ++i) PRISM_WRITE(sign + i, bridge_sign[i]);
}

static UBYTE level_seed(UBYTE slot, UBYTE level) {
    return level + 1u + slot * 37u;
}

static UBYTE valid_shape(const volatile UBYTE *record, UBYTE size, UBYTE mark, UBYTE slot, UBYTE level) {
    return record[0] == mark && record[1] == level && record[2] <= 3 &&
           record[3] < 81 && record[4] >= 1 && record[4] <= 9 &&
           checked(record, size, level_seed(slot, level), mark);
}

static UBYTE valid_level(const volatile UBYTE *record, UBYTE slot, UBYTE level) {
    return valid_shape(record, RECORD_SIZE, RECORD_MARK, slot, level);
}

static void empty_record(UBYTE level) {
    memset(scratch, 0, RECORD_SIZE);
    scratch[1] = level;
    scratch[4] = 1;
}

static void load_record(UBYTE level) {
    volatile UBYTE *rec = level_record(level);
    if (valid_level(rec, prism_active_profile, level)) copy_body(scratch, rec, RECORD_SIZE);
    else empty_record(level);
}

/* The journal holds one complete replacement, including its destination level.
   Its signature survives until the destination has committed. Replaying a
   journal after a reset is idempotent, even after a second interruption. */
static void save_level(UBYTE level) {
    volatile UBYTE *journal = PRISM_SRAM(JOURNAL);
    write_word(scratch + RECORD_SIZE - 2u,
               checksum(scratch, RECORD_SIZE - 2u, level_seed(prism_active_profile, level)));
    commit(journal, scratch, RECORD_SIZE, RECORD_MARK);
    commit(level_record(level), journal, RECORD_SIZE, RECORD_MARK);
    PRISM_WRITE(journal, 0);
}

static void recover_journal(UBYTE slot) {
    volatile UBYTE *journal = PRISM_SRAM(JOURNAL);
    UBYTE level = journal[1];
    if (level < LEVELS && valid_level(journal, slot, level)) {
        commit(level_record(level), journal, RECORD_SIZE, RECORD_MARK);
        PRISM_WRITE(journal, 0);
    }
}

static void recover_old_journal(UBYTE slot) {
    volatile UBYTE *journal = PRISM_SRAM(JOURNAL);
    UBYTE level = journal[1];
    if (level < OLD_LEVELS && valid_shape(journal, OLD_RECORD_SIZE, OLD_MARK, slot, level)) {
        commit(old_record(level), journal, OLD_RECORD_SIZE, OLD_MARK);
        PRISM_WRITE(journal, 0);
    }
}

static const UBYTE layout_sign[4] = { 'R', 'E', 'C', '4' };

static UBYTE layout_ready(void) {
    volatile UBYTE *sign = PRISM_SRAM(LAYOUT_SIGN);
    for (UBYTE i = 0; i < 4; ++i) if (sign[i] != layout_sign[i]) return 0;
    return 1;
}

static void sign_layout(void) {
    for (UBYTE i = 0; i < 4; ++i) PRISM_WRITE(PRISM_SRAM(LAYOUT_SIGN + i), layout_sign[i]);
}

static void clear_records(void) {
    PRISM_WRITE(PRISM_SRAM(BLOCKS_A), 0);
    PRISM_WRITE(PRISM_SRAM(BLOCKS_A + SECOND_COPY), 0);
    PRISM_WRITE(PRISM_SRAM(DAILY_A), 0);
    PRISM_WRITE(PRISM_SRAM(DAILY_A + SECOND_COPY), 0);
    PRISM_WRITE(PRISM_SRAM(JOURNAL), 0);
    PRISM_WRITE(PRISM_SRAM(NOTES_A), 0);
    PRISM_WRITE(PRISM_SRAM(PRACTICE_A), 0);
    PRISM_WRITE(PRISM_SRAM(INSANE_SIGN), 0);
    for (UBYTE i = 0; i < LEVEL_SLOTS; i++) PRISM_WRITE(level_record(i), 0);
    sign_layout();
}

/* Turns a full 81-cell grid into a record, keeping only the cells that
   are empty in the shipped puzzle. Older formats share the first five
   bytes and the grid position; v3 records also carry their bests. */
static void convert_record(const volatile UBYTE *old, UBYTE level, UBYTE with_bests) {
    UBYTE n = 0;
    memset(scratch, 0, RECORD_SIZE);
    scratch[1] = level;
    scratch[2] = old[2];
    scratch[3] = old[3];
    scratch[4] = old[4];
    prism_load_clues(level, CLUE_FLAGS);
    for (UBYTE i = 0; i < 81u && n < GRID_CELLS; ++i)
        if (!(CLUE_FLAGS[i >> 3] & (0x80u >> (i & 7u))))
            put_nibble(scratch + ENTRIES, n++, nibble(old + ENTRIES, i));
    if (with_bests)
        for (UBYTE i = 0; i < 6u; ++i) scratch[TIME_NUMBERED + i] = old[46u + i];
}

static UBYTE read_progress(UWORD at) {
    volatile UBYTE *p = PRISM_SRAM(at);
    return p[0] == 'M' && (UBYTE)(p[1] ^ p[2]) == 0xffu && p[1] && p[1] <= OLD_LEVELS ? p[1] : 0;
}

static void write_progress(UBYTE done) {
    for (UWORD at = MIGRATE_A; at <= MIGRATE_B; at += MIGRATE_B - MIGRATE_A) {
        PRISM_WRITE(PRISM_SRAM(at), 0);
        PRISM_WRITE(PRISM_SRAM(at + 1u), done);
        PRISM_WRITE(PRISM_SRAM(at + 2u), (UBYTE)~done);
        PRISM_WRITE(PRISM_SRAM(at), 'M');
    }
}

/* Converts a v3 bank in place. A new record never reaches past the start
   of the next old one, so each puzzle is read before anything overwrites
   it. Each converted record goes through the journal first, and the
   journal is replayed if the progress count missed it. */
static void migrate_records(UBYTE slot) {
    volatile UBYTE *journal = PRISM_SRAM(JOURNAL);
    UBYTE level = read_progress(MIGRATE_A);
    if (!level) level = read_progress(MIGRATE_B);
    if (!level) {
        /* The old Insane table is never overwritten, so this can repeat. */
        UBYTE keep = 1;
        for (UBYTE i = 0; i < 4; ++i) if (PRISM_SRAM(INSANE_SIGN)[i] != insane_sign[i]) keep = 0;
        for (UWORD i = 0; i < LEVEL_SLOTS * 2u; ++i)
            PRISM_WRITE(PRISM_SRAM(INSANE_TIMES + i), keep && i < 256u ? PRISM_SRAM(OLD_TIMES)[i] : 0);
    }
    if (level < OLD_LEVELS && valid_level(journal, slot, level)) {
        commit(level_record(level), journal, RECORD_SIZE, RECORD_MARK);
        write_progress(++level);
    }
    PRISM_WRITE(journal, 0);
    for (; level < OLD_LEVELS; ++level) {
        volatile UBYTE *old = old_record(level);
        if (valid_shape(old, OLD_RECORD_SIZE, OLD_MARK, slot, level)) {
            convert_record(old, level, 1);
            write_word(scratch + RECORD_SIZE - 2u,
                       checksum(scratch, RECORD_SIZE - 2u, level_seed(slot, level)));
            commit(journal, scratch, RECORD_SIZE, RECORD_MARK);
            commit(level_record(level), journal, RECORD_SIZE, RECORD_MARK);
        } else PRISM_WRITE(level_record(level), 0);
        write_progress(level + 1u);
        PRISM_WRITE(journal, 0);
    }
    for (level = OLD_LEVELS; level < LEVEL_SLOTS; ++level) PRISM_WRITE(level_record(level), 0);
    sign_layout();
}

static UWORD clear_points(UBYTE level) {
    return level >= PRISM_STARTER_FIRST ? 50u : (1u + (level >> 5)) * 100u;
}

/* The v2 preferences byte used bits 0 and 1 only. Zero in the upper
   bits selects the original palette, so existing profiles need no rewrite. */
static void apply_modes(UBYTE flags) {
    prism_colors_only = flags & 1u;
    prism_time_attack = (flags >> 1) & 1u;
    prism_vision = flags >> 2;
}

static void load_active(UBYTE slot) {
    prism_active_profile = slot;
    apply_modes(modes[slot]);
    prism_total = 0;
    prism_classic_score = prism_high_score = 0;
    SWITCH_RAM(PROFILE_BANK(slot));
    load_blocks(slot);
    if (!layout_ready()) {
        recover_old_journal(slot);
        prepare_bridge();
        migrate_records(slot);
    } else recover_journal(slot);
    prepare_insane_times();
    for (UBYTE level = 0; level < LEVELS; level++) {
        volatile UBYTE *rec = level_record(level);
        prism_status[level] = 0;
        if (valid_level(rec, slot, level)) {
            UWORD points = read_word(rec + RUN_POINTS);
            if (points > prism_high_score) prism_high_score = points;
            prism_status[level] = rec[2];
            if (rec[2] & PRISM_CLEARED) {
                prism_total++;
                prism_classic_score += clear_points(level);
            }
        }
    }
}

static UBYTE legacy_valid(const volatile UBYTE *rec, UBYTE level) {
    return rec[0] == 0xb7u && rec[2] <= 3 && rec[3] < 81 &&
           rec[4] >= 1 && rec[4] <= 9 && checked(rec, 48, level + 1u, 0xb7u);
}

static void migrate_legacy(void) {
    /* A new cartridge opens on the first Starter puzzle. */
    UBYTE bookmark = PRISM_STARTER_FIRST;
    SWITCH_RAM(0);
    volatile UBYTE *legacy = PRISM_SRAM(0x1fc0u);
    if (legacy[0] == 'P' && legacy[1] == 'S' && legacy[2] < OLD_LEVELS &&
        (UBYTE)(legacy[2] ^ legacy[3]) == 0xffu) bookmark = legacy[2];

    /* The original banks and bookmark stay intact throughout this operation.
       Only the global PSV2 signature, written last, publishes the upgrade. */
    for (UBYTE slot = 0; slot < PRISM_PROFILES; slot++) {
        SWITCH_RAM(PROFILE_BANK(slot));
        PRISM_WRITE(PRISM_SRAM(PROFILE_A), 0);
        PRISM_WRITE(PRISM_SRAM(PROFILE_A + SECOND_COPY), 0);
    }
    SWITCH_RAM(PROFILE_BANK(0));
    clear_records();
    for (UBYTE level = 0; level < OLD_LEVELS; level++) {
        UBYTE bank = 0, generation;
        /* Dawn 017-032 were replaced since this layout was written. */
        if (level >= BRIDGE_FIRST && level < BRIDGE_END) continue;
        SWITCH_RAM(1);
        legacy = PRISM_SRAM((UWORD)level * 48u);
        if (legacy_valid(legacy, level)) bank = 1;
        generation = legacy[1];
        SWITCH_RAM(2);
        legacy = PRISM_SRAM((UWORD)level * 48u);
        if (legacy_valid(legacy, level) && (!bank || (UBYTE)(legacy[1] - generation) < 128u)) bank = 2;
        if (bank) {
            SWITCH_RAM(bank);
            legacy = PRISM_SRAM((UWORD)level * 48u);
            convert_record(legacy, level, 0);
            write_word(scratch + RECORD_SIZE - 2u, checksum(scratch, RECORD_SIZE - 2u, level_seed(0, level)));
            SWITCH_RAM(PROFILE_BANK(0));
            commit(level_record(level), scratch, RECORD_SIZE, RECORD_MARK);
        }
    }
    memcpy(prism_names[0], "PLAYER", 7);
    prism_icons[0] = modes[0] = 0;
    last_level[0] = bookmark;
    save_profile(0);
    save_active(0);
}

void prism_default_name(UBYTE slot, char *out) BANKED {
    static const char names[PRISM_PROFILES][PRISM_NAME_LENGTH + 1] = { "PLAYER", "SECOND", "THIRD", "FOURTH" };
    memcpy(out, names[slot & 3u], PRISM_NAME_LENGTH + 1);
}

UBYTE prism_save_init(void) BANKED {
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(0));
    volatile UBYTE *root = latest(PRISM_SRAM(GLOBAL_A), GLOBAL_SIZE, 0x93, GLOBAL_MARK);
    UBYTE active = 0;
    if (root && root[2] == 'P' && root[3] == 'S' && root[4] == 'V' && root[5] == '2' && root[6] < PRISM_PROFILES) {
        active = root[6];
    } else migrate_legacy();
    for (UBYTE slot = 0; slot < PRISM_PROFILES; slot++) {
        SWITCH_RAM(PROFILE_BANK(slot));
        volatile UBYTE *rec = latest(PRISM_SRAM(PROFILE_A), PROFILE_SIZE, slot, PROFILE_MARK);
        prism_profile_used[slot] = !!rec;
        memset(prism_names[slot], 0, PRISM_NAME_LENGTH + 1);
        prism_icons[slot] = modes[slot] = 0;
        last_level[slot] = PRISM_STARTER_FIRST;
        if (rec) {
            prism_icons[slot] = rec[2] & 7u;
            last_level[slot] = rec[3] < LEVELS ? rec[3] : 0;
            modes[slot] = rec[4] < (PRISM_VISION_COUNT << 2) ? rec[4] : rec[4] & 3u;
            for (UBYTE i = 0; i < PRISM_NAME_LENGTH; i++) prism_names[slot][i] = rec[5+i];
        }
    }
    if (!prism_profile_used[active]) {
        active = 0;
        while (active + 1u < PRISM_PROFILES && !prism_profile_used[active]) ++active;
        if (!prism_profile_used[active]) active = 0;
    }
    load_active(active);
    close_ram();
    return last_level[active];
}

UBYTE prism_select_profile(UBYTE slot) BANKED {
    if (slot < PRISM_PROFILES && prism_profile_used[slot] && slot != prism_active_profile) {
        ENABLE_RAM;
        save_active(slot);
        load_active(slot);
        close_ram();
    }
    return last_level[prism_active_profile];
}

void prism_set_identity(UBYTE slot, const char *name, UBYTE icon) BANKED {
    if (slot >= PRISM_PROFILES || !name) return;
    char normalized[PRISM_NAME_LENGTH + 1] = {0};
    UBYTE length = 0;
    while (*name && length < PRISM_NAME_LENGTH) {
        char c = *name++;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if ((c >= 'A' && c <= 'Z') || (c == ' ' && length)) normalized[length++] = c;
    }
    while (length && normalized[length - 1] == ' ') normalized[--length] = 0;
    if (!length) prism_default_name(slot, normalized);
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(slot));
    if (!prism_profile_used[slot]) {
        clear_records();
        modes[slot] = 0;
        last_level[slot] = PRISM_STARTER_FIRST;
    }
    memcpy(prism_names[slot], normalized, sizeof(normalized));
    prism_icons[slot] = icon & 7u;
    save_profile(slot);
    prism_profile_used[slot] = 1;
    close_ram();
}

UBYTE prism_delete_profile(UBYTE slot) BANKED {
    UBYTE other = PRISM_PROFILES;
    if (slot >= PRISM_PROFILES || !prism_profile_used[slot]) return 0;
    for (UBYTE i = 0; i < PRISM_PROFILES; i++)
        if (i != slot && prism_profile_used[i]) { other = i; break; }
    if (other == PRISM_PROFILES) return 0;
    ENABLE_RAM;
    /* Move the active pointer away first, then retire the profile record
       before its puzzles. A torn delete leaves an unlisted, unused bank. */
    if (slot == prism_active_profile) {
        save_active(other);
        load_active(other);
    }
    SWITCH_RAM(PROFILE_BANK(slot));
    PRISM_WRITE(PRISM_SRAM(PROFILE_A), 0);
    PRISM_WRITE(PRISM_SRAM(PROFILE_A + SECOND_COPY), 0);
    clear_records();
    prism_profile_used[slot] = 0;
    memset(prism_names[slot], 0, PRISM_NAME_LENGTH + 1);
    prism_icons[slot] = modes[slot] = 0;
    last_level[slot] = PRISM_STARTER_FIRST;
    close_ram();
    return 1;
}

static void store_modes(UBYTE flags) {
    if (modes[prism_active_profile] == flags) return;
    apply_modes(flags);
    modes[prism_active_profile] = flags;
    ENABLE_RAM;
    save_profile(prism_active_profile);
    close_ram();
}

void prism_set_modes(UBYTE colors, UBYTE timed) BANKED {
    store_modes((prism_vision << 2) | ((!!timed) << 1) | (!!colors));
}

void prism_set_vision(UBYTE vision) BANKED {
    if (vision < PRISM_VISION_COUNT)
        store_modes((vision << 2) | (modes[prism_active_profile] & 3u));
}

void prism_set_insane(UBYTE insane) BANKED {
    insane = !!insane;
    if (prism_insane == insane) return;
    prism_insane = insane;
    save_blocks();
}

void prism_set_sound(UBYTE mode) BANKED {
    UBYTE muted = mode >= PRISM_SOUND_OFF, music_off = mode != PRISM_SOUND_ON;
    if (prism_muted == muted && prism_music_off == music_off) return;
    prism_muted = muted;
    prism_music_off = music_off;
    save_blocks();
}

void prism_record_challenge_win(UWORD run_wins) BANKED {
    if (!prism_insane || !run_wins) return;
    if (run_wins > prism_blocks_best) prism_blocks_best = run_wins;
    if (prism_blocks_total != UINT32_MAX) ++prism_blocks_total;
    save_blocks();
}

void prism_remember_level(UBYTE level) BANKED {
    if (level >= LEVELS || last_level[prism_active_profile] == level) return;
    last_level[prism_active_profile] = level;
    ENABLE_RAM;
    save_profile(prism_active_profile);
    close_ram();
}

void prism_restore(UBYTE level, UBYTE *cells, UBYTE *cursor, UBYTE *choice) BANKED {
    if (prism_insane || level >= LEVELS || !(prism_status[level] & PRISM_STARTED)) return;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *rec = level_record(level);
    if (valid_level(rec, prism_active_profile, level)) {
        UBYTE n = 0;
        *cursor = rec[3];
        *choice = rec[4];
        /* Clues are already on the board; the record lists the rest. */
        for (UBYTE i = 0; i < 81u && n < GRID_CELLS; i++) {
            if (cells[i]) continue;
            UBYTE digit = nibble(rec + ENTRIES, n++);
            if (digit <= 9) cells[i] = digit;
        }
    }
    close_ram();
}

void prism_store(UBYTE level, const UBYTE *cells, const UBYTE *givens, UBYTE cursor, UBYTE choice, UBYTE won) BANKED {
    if (level >= LEVELS || cursor >= 81 || choice == 0 || choice > 9) return;
    /* An Insane attempt has its own transient grid. Credit its first win
       while preserving any partially solved Sane board for the same level. */
    if (prism_insane && (!won || (prism_status[level] & PRISM_CLEARED))) return;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    load_record(level);
    UBYTE flags = scratch[2] & PRISM_CLEARED;
    if (won && !flags) {
        flags = PRISM_CLEARED;
        prism_total++;
        prism_classic_score += clear_points(level);
    }
    if (prism_insane) {
        scratch[2] |= PRISM_CLEARED;
        save_level(level);
        prism_status[level] = scratch[2];
        close_ram();
        return;
    }
    scratch[3] = cursor;
    scratch[4] = choice;
    UBYTE n = 0;
    for (UBYTE i = 0; i < 81u && n < GRID_CELLS; i++) {
        if (givens[i]) continue;
        UBYTE digit = won ? 0 : cells[i];
        if (digit) flags |= PRISM_STARTED;
        put_nibble(scratch + ENTRIES, n++, digit);
    }
    while (n < GRID_CELLS) put_nibble(scratch + ENTRIES, n++, 0);
    scratch[2] = flags;
    save_level(level);
    prism_status[level] = flags;
    close_ram();
}

UWORD prism_best(UBYTE level, UBYTE colors, UBYTE insane) BANKED {
    if (level >= LEVELS) return 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    UWORD seconds;
    if (insane) {
        prepare_insane_times();
        seconds = read_word(PRISM_SRAM(INSANE_TIMES + ((UWORD)level << 1)));
    } else {
        volatile UBYTE *rec = level_record(level);
        seconds = valid_level(rec, prism_active_profile, level) ? read_word(rec + (colors ? TIME_COLORS : TIME_NUMBERED)) : 0;
    }
    close_ram();
    return seconds;
}

static UWORD run_score(UBYTE level, UWORD seconds) {
    return clear_points(level) + (seconds > 60000u ? 0 : 60000u / (60u + seconds));
}

UWORD prism_run_score(UBYTE level, UWORD seconds) BANKED {
    return level < LEVELS && seconds ? run_score(level, seconds) : 0;
}

UBYTE prism_submit_time(UBYTE level, UBYTE colors, UBYTE insane, UWORD seconds) BANKED {
    if (level >= LEVELS || !seconds) return 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    load_record(level);
    UBYTE at = colors ? TIME_COLORS : TIME_NUMBERED;
    volatile UBYTE *insane_best = PRISM_SRAM(INSANE_TIMES + ((UWORD)level << 1));
    if (insane) prepare_insane_times();
    UWORD old = insane ? read_word(insane_best) : read_word(scratch + at);
    UBYTE improved = !old || seconds < old;
    if (improved) {
        UWORD points = run_score(level, seconds);
        if (insane) {
            /* Clear the high byte first so a torn write reads as a slower time. */
            PRISM_WRITE(insane_best + 1, 0xffu);
            PRISM_WRITE(insane_best, (UBYTE)seconds);
            PRISM_WRITE(insane_best + 1, (UBYTE)(seconds >> 8));
        } else write_word(scratch + at, seconds);
        if (points > read_word(scratch + RUN_POINTS)) write_word(scratch + RUN_POINTS, points);
        save_level(level);
        if (points > prism_high_score) prism_high_score = points;
    }
    close_ram();
    return improved;
}

/* Reads one daily value from the active profile. Opening its bank is
   enough: a v3 bank never had this area in use. */
UWORD prism_daily_stat(UBYTE which) BANKED {
    UWORD value = 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *rec = latest(PRISM_SRAM(DAILY_A), DAILY_SIZE, prism_active_profile, DAILY_MARK);
    if (rec && which < PRISM_DAILY_STATS) value = read_word(rec + 2u + which * 2u);
    close_ram();
    return value;
}

/* A clear of the day after the last one cleared extends the streak. An
   earlier day can be replayed for time, but never moves the streak. */
UBYTE prism_daily_finish(UWORD day, UBYTE insane, UWORD seconds) BANKED {
    UWORD stats[PRISM_DAILY_STATS];
    UBYTE improved;
    for (UBYTE i = 0; i < PRISM_DAILY_STATS; ++i) stats[i] = prism_daily_stat(i);
    if (day > stats[PRISM_DAILY_LAST]) {
        stats[PRISM_DAILY_STREAK] = day == stats[PRISM_DAILY_LAST] + 1u ? stats[PRISM_DAILY_STREAK] + 1u : 1u;
        stats[PRISM_DAILY_LAST] = day;
        if (stats[PRISM_DAILY_STREAK] > stats[PRISM_DAILY_LONGEST])
            stats[PRISM_DAILY_LONGEST] = stats[PRISM_DAILY_STREAK];
    }
    insane = insane ? PRISM_DAILY_BEST_INSANE : PRISM_DAILY_BEST_SANE;
    improved = seconds && (!stats[insane] || seconds < stats[insane]);
    if (improved) stats[insane] = seconds;
    for (UBYTE i = 0; i < PRISM_DAILY_STATS; ++i) write_word(scratch + 2u + i * 2u, stats[i]);
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    save_metadata(PRISM_SRAM(DAILY_A), DAILY_SIZE, prism_active_profile, DAILY_MARK);
    close_ram();
    return improved;
}

/* From prism_board.c; declared here so the save module builds on a host. */
UBYTE prism_notes_tile(UBYTE tile, UBYTE *bytes) BANKED;

static UWORD notes_seed(UBYTE level) {
    return (UWORD)(level ^ 0x5au) + prism_active_profile * 11u;
}

/* Writes the board's notes for a Sane Classic puzzle. The mark is cleared
   first and set last, so a torn write leaves no notes rather than wrong
   ones. A board without notes clears only its own puzzle's notes, so
   playing another puzzle without notes keeps the last noted one. */
void prism_store_notes(UBYTE level) BANKED {
    volatile UBYTE *slot;
    UBYTE a = (UBYTE)notes_seed(level), b = 0x65, any = 0;
    if (level >= LEVELS || prism_insane) return;
    for (UBYTE t = 0; t < NOTES_TILES; ++t) any |= prism_notes_tile(t, scratch);
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    slot = PRISM_SRAM(NOTES_A);
    if (!layout_ready()) { close_ram(); return; }
    if (!any) {
        if (slot[1] == level) PRISM_WRITE(slot, 0);
        close_ram();
        return;
    }
    PRISM_WRITE(slot, 0);
    PRISM_WRITE(slot + 1, level);
    a += level;
    b += a;
    for (UBYTE t = 0; t < NOTES_TILES; ++t) {
        volatile UBYTE *to = slot + 2u + (t << 4);
        prism_notes_tile(t, scratch);
        for (UBYTE k = 0; k < 16u; ++k) {
            PRISM_WRITE(to + k, scratch[k]);
            a += scratch[k];
            b += a;
        }
    }
    PRISM_WRITE(slot + NOTES_SIZE - 2u, a);
    PRISM_WRITE(slot + NOTES_SIZE - 1u, b);
    PRISM_WRITE(slot, NOTES_MARK);
    close_ram();
}

/* Copies saved notes for this puzzle into 88 masks. Returns 1 if the slot
   holds this puzzle's notes. */
UBYTE prism_restore_notes(UBYTE level, UWORD *masks) BANKED {
    volatile UBYTE *slot;
    UBYTE *bytes = (UBYTE *)masks, ok = 0;
    UBYTE a = (UBYTE)notes_seed(level), b = 0x65;
    if (prism_insane || level >= LEVELS) return 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    slot = PRISM_SRAM(NOTES_A);
    if (layout_ready() && slot[0] == NOTES_MARK && slot[1] == level) {
        for (UBYTE i = 1; i < NOTES_SIZE - 2u; ++i) {
            a += slot[i];
            b += a;
            if (i >= 2u) bytes[i - 2u] = slot[i];
        }
        ok = slot[NOTES_SIZE - 2u] == a && slot[NOTES_SIZE - 1u] == b;
    }
    close_ram();
    return ok;
}

static UBYTE practice_check(UBYTE game, UBYTE lo, UBYTE hi) {
    return (UBYTE)(lo ^ (hi << 1) ^ 0xa5u ^ (game * 37u) ^ (prism_active_profile * 11u));
}

UWORD prism_practice_best(UBYTE game) BANKED {
    UWORD seconds = 0;
    if (game >= PRISM_PRACTICE_GAMES) return 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *slot = PRISM_SRAM(PRACTICE_A);
    if (layout_ready() && slot[0] == PRACTICE_MARK) {
        volatile UBYTE *entry = slot + 1u + game * 3u;
        if (entry[2] == practice_check(game, entry[0], entry[1])) seconds = entry[0] | ((UWORD)entry[1] << 8);
    }
    close_ram();
    return seconds;
}

UBYTE prism_record_practice(UBYTE game, UWORD seconds) BANKED {
    UWORD best = prism_practice_best(game);
    if (game >= PRISM_PRACTICE_GAMES || !seconds || (best && best <= seconds)) return 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *slot = PRISM_SRAM(PRACTICE_A);
    if (!layout_ready()) { close_ram(); return 0; }
    if (slot[0] != PRACTICE_MARK) {
        for (UBYTE i = 1; i <= PRISM_PRACTICE_GAMES * 3u; ++i) PRISM_WRITE(slot + i, 0);
        PRISM_WRITE(slot, PRACTICE_MARK);
    }
    volatile UBYTE *entry = slot + 1u + game * 3u;
    PRISM_WRITE(entry + 2, 0);
    PRISM_WRITE(entry, (UBYTE)seconds);
    PRISM_WRITE(entry + 1, (UBYTE)(seconds >> 8));
    PRISM_WRITE(entry + 2, practice_check(game, (UBYTE)seconds, (UBYTE)(seconds >> 8)));
    close_ram();
    return 1;
}

static UWORD suspend_seed(void) {
    return 0x3cu + prism_active_profile * 13u;
}

void prism_suspend(const prism_run_t *run, const UBYTE *cells) BANKED {
    UBYTE head[SUSPEND_HEAD], a = (UBYTE)suspend_seed(), b = 0x65;
    if (run->level >= LEVELS) return;
    head[0] = SUSPEND_MARK;
    head[1] = run->level;
    head[2] = run->flags;
    head[3] = run->cursor;
    head[4] = run->choice;
    write_word(head + 5, run->seconds);
    write_word(head + 7, run->elapsed);
    write_word(head + 9, run->clears);
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *slot = PRISM_SRAM(SUSPEND_A);
    if (!layout_ready()) { close_ram(); return; }
    PRISM_WRITE(slot, 0);
    for (UBYTE i = 1; i < SUSPEND_SIZE - 2u; ++i) {
        UBYTE value = i < SUSPEND_HEAD ? head[i] : cells[i - SUSPEND_HEAD];
        PRISM_WRITE(slot + i, value);
        a += value;
        b += a;
    }
    PRISM_WRITE(slot + SUSPEND_SIZE - 2u, a);
    PRISM_WRITE(slot + SUSPEND_SIZE - 1u, b);
    PRISM_WRITE(slot, SUSPEND_MARK);
    close_ram();
}

UBYTE prism_resume(UBYTE level, UBYTE flags, prism_run_t *run, UBYTE *cells) BANKED {
    UBYTE a = (UBYTE)suspend_seed(), b = 0x65, ok = 0;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *slot = PRISM_SRAM(SUSPEND_A);
    if (layout_ready() && slot[0] == SUSPEND_MARK && slot[1] == level && slot[2] == flags) {
        for (UBYTE i = 1; i < SUSPEND_SIZE - 2u; ++i) {
            a += slot[i];
            b += a;
        }
        ok = slot[SUSPEND_SIZE - 2u] == a && slot[SUSPEND_SIZE - 1u] == b;
    }
    if (ok) {
        UBYTE head[SUSPEND_HEAD];
        for (UBYTE i = 0; i < SUSPEND_HEAD; ++i) head[i] = slot[i];
        for (UBYTE i = 0; i < 81u; ++i) {
            UBYTE value = slot[SUSPEND_HEAD + i];
            cells[i] = value > 9u ? 0 : value;
        }
        run->level = level;
        run->flags = flags;
        run->cursor = head[3] < 81u ? head[3] : 0;
        run->choice = head[4] >= 1u && head[4] <= 9u ? head[4] : 1;
        run->seconds = read_word(head + 5);
        run->elapsed = read_word(head + 7);
        run->clears = read_word(head + 9);
        /* A run resumes once: leaving again saves it afresh. */
        PRISM_WRITE(slot, 0);
    }
    close_ram();
    return ok;
}

UBYTE prism_suspended_level(UBYTE flags) BANKED {
    UBYTE level = 0xffu;
    ENABLE_RAM;
    SWITCH_RAM(PROFILE_BANK(prism_active_profile));
    volatile UBYTE *slot = PRISM_SRAM(SUSPEND_A);
    if (layout_ready() && slot[0] == SUSPEND_MARK && slot[2] == flags) level = slot[1];
    close_ram();
    return level;
}
