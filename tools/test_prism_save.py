#!/usr/bin/env python3
"""Compile the cartridge's save module against 32 KiB of simulated battery RAM.

Run with python3 tools/test_prism_save.py. Fault tests interrupt the real C
operation before each individual SRAM write and reboot from the resulting bytes.
The v3 module from git builds saves in the older 54-byte layout, so the
conversion is checked against bytes that cartridge really wrote.
"""
import ctypes as ct
from pathlib import Path
import subprocess
import tempfile
import unittest

from generate_puzzles import read_levels

ENGINE = Path(__file__).resolve().parents[1] / "PrismSudoku/plugins/prism/engine"
PLATFORM = """
#include <stdint.h>
typedef uint8_t UBYTE;
typedef uint16_t UWORD;
#define BANKED
#define ENABLE_RAM (enabled = 1)
#define DISABLE_RAM (enabled = 0)
#define SWITCH_RAM(n) (sim_bank = (n))
#define PRISM_SRAM(offset) sram(offset)
#define PRISM_WRITE(address, value) store_byte(address, value)
"""
HOST = """
#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
static int sim_bank, enabled, stop_at = -1;
static jmp_buf reset;
uint8_t ram[4][8192] = {{0}};
#ifndef PRISM_V3
#include <gbdk/platform.h>
#include "prism_levels.h"
void prism_load_clues(UBYTE level, UBYTE *out);
void prism_load_clues(UBYTE level, UBYTE *out) {
    for (int i = 0; i < 11; ++i) out[i] = prism_levels[level][41 + i];
}
uint8_t board_notes[176];
UBYTE prism_notes_tile(UBYTE tile, UBYTE *bytes);
UBYTE prism_notes_tile(UBYTE tile, UBYTE *bytes) {
    UBYTE any = 0;
    for (int i = 0; i < 16; ++i) any |= bytes[i] = board_notes[tile * 16 + i];
    return any;
}
#endif
static uint8_t *sram(unsigned offset) {
    assert(enabled && sim_bank >= 0 && sim_bank < 4 && offset < 8192);
    return &ram[sim_bank][offset];
}
static void store_byte(volatile uint8_t *address, uint8_t value) {
    uintptr_t pos = (uintptr_t)address, base = (uintptr_t)ram;
    if (pos >= base && pos < base + sizeof(ram)) {
        assert(enabled && (pos - base) / 8192 == (unsigned)sim_bank);
        if (stop_at == 0) longjmp(reset, 1);
        if (stop_at > 0) --stop_at;
    }
    *address = value;
}
#include "prism_save.c"
int interrupt_after(int writes, int action) {
    stop_at = writes;
    int interrupted = setjmp(reset);
    if (!interrupted) {
        UBYTE cells[81] = {0}, givens[81] = {0};
        switch (action) {
            case 0: prism_save_init(); break;
            case 1: prism_submit_time(73, 1, 0, 34); break;
            case 2: cells[4] = 9; prism_store(73, cells, givens, 4, 9, 0); break;
            case 3: prism_set_identity(0, "PATCH", 7); break;
            case 4: prism_select_profile(1); break;
            case 5: prism_set_modes(1, 1); break;
            case 6: prism_remember_level(55); break;
            case 7: prism_set_identity(1, "NORTH", 5); break;
            case 8: prism_set_vision(4); break;
            case 9: prism_set_insane(1); break;
            case 10: prism_record_challenge_win(2); break;
            case 11: prism_store(73, cells, givens, 4, 9, 1); break;
            case 12: prism_delete_profile(0); break;
#ifndef PRISM_V3
            case 13: prism_daily_finish(5, 0, 250); break;
            case 14: prism_store_notes(73); break;
#endif
            default: assert(0);
        }
    }
    stop_at = -1;
    sim_bank = enabled = 0;
    return !!interrupted;
}
"""
Byte = ct.c_ubyte
Word = ct.c_uint16
DWord = ct.c_uint32
Grid = Byte * 81
RAM = Byte * 32768
LEVELS = [grid for grid, _ in read_levels((ENGINE / "src/prism_levels.h").read_text())]
ANSWERS = [answer for _, answer in read_levels((ENGINE / "src/prism_levels.h").read_text())]
SAVE_SOURCE = ENGINE / "src/prism_save.c"


def givens(level):
    return Grid(*LEVELS[level])


def build(path, source, name, defines=()):
    (path / name).mkdir()
    host = path / name / "host.c"
    host.write_text(HOST.replace('#include "prism_save.c"', f'#include "{source}"'))
    lib = path / name / "save.so"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unknown-pragmas", "-shared", "-fPIC", "-I", str(path),
                    "-I", str(ENGINE / "src"), "-I", str(ENGINE / "include"),
                    *defines, str(host), "-o", str(lib)], check=True)
    api = ct.CDLL(str(lib))
    for fname, kind in (("prism_best", Word), ("prism_run_score", Word),
                        ("prism_save_init", Byte), ("prism_select_profile", Byte),
                        ("prism_submit_time", Byte), ("prism_delete_profile", Byte),
                        ("prism_daily_stat", Word), ("prism_daily_finish", Byte),
                        ("prism_suspended_level", Byte), ("prism_resume", Byte)):
        if hasattr(api, fname):
            getattr(api, fname).restype = kind
    return api


def legacy_record(level, gen, flags, cursor):
    rec = bytearray(48)
    rec[:5] = bytes((0xb7, gen, flags, cursor, 9))
    if flags & 2:
        rec[5], rec[45] = 0x90, 0x80
    a, b = level + 1, 0x65
    for value in rec[1:46]:
        a = (a + value) & 255
        b = (b + a) & 255
    rec[46:] = (a, b)
    return rec


class SaveTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        path = Path(cls.tmp.name)
        (path / "gbdk").mkdir()
        (path / "gbdk/platform.h").write_text(PLATFORM)
        cls.api = build(path, SAVE_SOURCE, "current")
        # The v3 code and its own header sit together, so its quoted include
        # finds the 128-puzzle header rather than the current one.
        (path / "v3src").mkdir()
        for name in ("src/prism_save.c", "include/prism_save.h"):
            old = subprocess.run(["git", "show", f"74b83aa:PrismSudoku/plugins/prism/engine/{name}"],
                                 cwd=ENGINE, check=True, capture_output=True).stdout
            (path / "v3src" / Path(name).name).write_bytes(old)
        cls.v3 = build(path, path / "v3src/prism_save.c", "v3", ("-DPRISM_V3",))
        cls.v3_ram = RAM.in_dll(cls.v3, "ram")
        cls.ram = RAM.in_dll(cls.api, "ram")
        cls.status = (Byte * 160).in_dll(cls.api, "prism_status")
        cls.used = (Byte * 4).in_dll(cls.api, "prism_profile_used")
        cls.names = ((ct.c_char * 7) * 4).in_dll(cls.api, "prism_names")
        cls.icons = (Byte * 4).in_dll(cls.api, "prism_icons")

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        ct.memset(self.ram, 255, len(self.ram))

    def var(self, name, kind=Byte):
        return kind.in_dll(self.api, "prism_" + name).value

    def contents(self, level, start=None):
        grid = Grid(*start) if start else Grid()
        cursor, choice = Byte(0), Byte(1)
        self.api.prism_restore(level, grid, ct.byref(cursor), ct.byref(choice))
        return bytes(grid), cursor.value, choice.value

    def block_stats(self):
        return self.var("insane"), self.var("blocks_best", Word), self.var("blocks_total", DWord)

    def install_legacy(self, levels, bookmark=82):
        for level in levels:
            bank_one = 8192 + 48 * level
            bank_two = 16384 + 48 * level
            # Exercise bank selection before and after generation wrap, as well
            # as recovery from a corrupted newer replica.
            first = legacy_record(level, 255, 2, 12)
            second = legacy_record(level, 0, 3, 25)
            if level % 3 == 1:
                first = legacy_record(level, 0, 2, 12)
                second = legacy_record(level, 255, 3, 25)
            if level % 3 == 2:
                second[46] ^= 0xff
            self.ram[bank_one:bank_one+48] = first
            self.ram[bank_two:bank_two+48] = second
        self.ram[0x1fc0:0x1fc4] = (ord("P"), ord("S"), bookmark, bookmark ^ 255)

    def test_legacy_all_levels_and_migration_source_survives(self):
        self.install_legacy(range(128))
        original = bytes(self.ram)
        self.assertEqual(self.api.prism_save_init(), 82)
        self.assertEqual(self.names[0].value, b"PLAYER")
        self.assertEqual(self.var("vision"), 0)
        self.assertEqual(self.block_stats(), (0, 0, 0))
        self.assertEqual(list(self.used), [1, 0, 0, 0])
        for bank in (1, 2):
            start = 8192 * bank
            self.assertEqual(bytes(self.ram[start:start+6144]), original[start:start+6144])
        self.assertEqual(bytes(self.ram[0x1fc0:0x1fc4]), original[0x1fc0:0x1fc4])
        # Dawn 017-032 were replaced, so their legacy records are dropped.
        bridged = range(16, 32)
        self.assertEqual(self.var("total"), 43 - sum(1 for i in bridged if i % 3 == 0))
        points = sum((i // 32 + 1) * 100 for i in range(0, 128, 3) if i not in bridged)
        self.assertEqual(self.var("classic_score", Word), points)
        for slot in range(1, 4):
            self.api.prism_set_identity(slot, b"SLOT", slot)
            self.api.prism_select_profile(slot)
            self.assertFalse(any(self.status))
            self.assertEqual(self.var("classic_score", Word), 0)
        self.assertEqual(self.api.prism_select_profile(0), 82)
        for i in range(128):
            grid, cursor, choice = self.contents(i, LEVELS[i])
            if i in bridged:
                self.assertEqual((bytes(grid) == bytes(LEVELS[i]), self.status[i]), (True, 0))
                continue
            # Only cells that are empty in the shipped puzzle are kept.
            self.assertEqual((grid[0], grid[80], cursor, choice),
                             (LEVELS[i][0] or 9, LEVELS[i][80] or 8, 25 if i % 3 == 0 else 12, 9))
            self.assertEqual(self.status[i], 3 if i % 3 == 0 else 2)

    def test_bridge_drops_replaced_dawn_records_once(self):
        # Only a v3 bank can predate the bridge; it is applied before conversion.
        ct.memset(self.v3_ram, 255, len(self.v3_ram))
        self.assertEqual(self.v3.prism_save_init(), 0)
        for level in (15, 16, 31, 32):
            self.v3.prism_store(level, Grid(), Grid(), 0, 1, 1)
            self.assertEqual(self.v3.prism_submit_time(level, 0, 1, 90 + level), 1)
        # Pretend this bank predates the bridge, then boot the new module.
        bank = 3 * 8192
        self.v3_ram[bank + 0x1fd8:bank + 0x1fdc] = bytes(4)
        ct.memmove(self.ram, self.v3_ram, len(self.ram))
        self.api.prism_save_init()
        self.assertEqual([self.status[i] for i in (15, 16, 31, 32)], [1, 0, 0, 1])
        self.assertEqual([self.api.prism_best(i, 0, 1) for i in (15, 16, 31, 32)], [105, 0, 0, 122])
        self.assertEqual(self.var("total"), 2)
        # Progress on a new Dawn puzzle survives the next boot.
        self.api.prism_store(20, Grid(), Grid(), 0, 1, 1)
        self.api.prism_save_init()
        self.assertEqual(self.status[20], 1)
        self.assertEqual(self.var("total"), 3)

    def test_four_profiles_every_puzzle_and_style(self):
        self.assertEqual(self.api.prism_save_init(), 128)
        names = (b"  amber", b"Roo   ", b"  A B", b" JANE# ")
        for slot in range(4):
            self.api.prism_set_identity(slot, names[slot], 7-slot)
            self.api.prism_select_profile(slot)
            self.api.prism_remember_level(slot * 30 + 60)
            self.api.prism_set_vision(slot + 1)
            self.api.prism_set_modes(slot & 1, slot >> 1)
            for level in range(160):
                for style in range(2):
                    seconds = (slot + 1) * 200 + level + style
                    self.assertEqual(self.api.prism_submit_time(level, style, 0, seconds), 1)
                    self.assertEqual(self.api.prism_submit_time(level, style, 0, seconds), 0)
                    self.assertEqual(self.api.prism_submit_time(level, style, 0, seconds+3), 0)
                self.api.prism_store(level, Grid(), Grid(), 0, 1, 1)
                self.api.prism_store(level, Grid(), Grid(), 0, 1, 1)
            self.assertEqual(self.var("total"), 160)
            # Starter clears earn 50 points each on top of the four books' 32,000.
            self.assertEqual(self.var("classic_score", Word), 33600)
        self.assertEqual(self.api.prism_save_init(), 150)
        self.assertEqual(self.var("active_profile"), 3)
        self.assertEqual([n.value for n in self.names], [b"AMBER", b"ROO", b"A B", b"JANE"])
        self.assertEqual(list(self.icons), [7, 6, 5, 4])
        for slot in range(4):
            self.assertEqual(self.api.prism_select_profile(slot), 60 + slot * 30)
            self.assertEqual(self.var("vision"), slot + 1)
            self.assertEqual((self.var("colors_only"), self.var("time_attack")), (slot & 1, slot >> 1))
            expected_high = 0
            for level in range(160):
                seconds = (slot + 1) * 200 + level
                self.assertEqual(self.api.prism_best(level, 0, 0), seconds)
                self.assertEqual(self.api.prism_best(level, 1, 0), seconds + 1)
                self.assertEqual(self.status[level], 1)
                points = 50 if level >= 128 else (level // 32 + 1) * 100
                expected_high = max(expected_high, points + 60000//(60+seconds))
            self.assertEqual(self.var("high_score", Word), expected_high)
        self.assertEqual(self.api.prism_submit_time(127, 0, 0, 0), 0)
        self.assertEqual(self.api.prism_run_score(127, 65535), 400)
        self.assertEqual(self.api.prism_run_score(0, 1), 100 + 60000//61)
        self.assertEqual(self.api.prism_run_score(159, 65535), 50)
        self.assertEqual(self.api.prism_run_score(160, 1), 0)

    def test_v2_profile_reads_original_and_accepts_vision_without_resetting_scores(self):
        # Reproduce the on-cartridge v2 metadata layout. Byte 4 holds style
        # and timer; the remaining bits were always written as zero.
        self.api.prism_save_init()
        self.api.prism_store(73, Grid(), Grid(), 8, 4, 1)
        self.api.prism_submit_time(73, 1, 0, 63)
        profile = bytearray((0xa6, 34, 6, 73, 3)) + bytearray(b"ORCHID")
        a, b = 0, 0x65
        for value in profile[1:]:
            a = (a + value) & 255
            b = (b + a) & 255
        profile.extend((a, b))
        bank = 3 * 8192
        self.ram[bank+0x1e00:bank+0x1e0d] = profile
        self.ram[bank+0x1e20] = 0
        original = bytes(self.ram)
        self.assertEqual(self.api.prism_save_init(), 73)
        self.assertEqual(bytes(self.ram), original)
        self.assertEqual(self.block_stats(), (0, 0, 0))
        self.assertEqual((self.var("colors_only"), self.var("time_attack"), self.var("vision")), (1, 1, 0))
        for vision in (2, 4, 0, 3):
            self.api.prism_set_vision(vision)
            self.assertEqual(self.api.prism_save_init(), 73)
            self.assertEqual((self.names[0].value, self.icons[0]), (b"ORCHID", 6))
            self.assertEqual((self.var("colors_only"), self.var("time_attack"), self.var("vision")), (1, 1, vision))
            self.assertEqual((self.status[73], self.var("classic_score", Word)), (1, 300))
            self.assertEqual(self.api.prism_best(73, 1, 0), 63)
        committed = bytes(self.ram)
        self.api.prism_set_vision(255)
        self.assertEqual(bytes(self.ram), committed)
        self.assertEqual(self.var("vision"), 3)

    def test_block_records_and_difficulty_stay_with_profile(self):
        self.api.prism_save_init()
        for slot in range(4):
            self.api.prism_set_identity(slot, b"PRISM", slot)
            self.api.prism_select_profile(slot)
            self.assertEqual(self.block_stats(), (0, 0, 0))
            self.api.prism_set_insane(1)
            self.api.prism_record_challenge_win(0)
            self.assertEqual(self.block_stats(), (1, 0, 0))
            # Multiple attempts at the same level: best is for one run.
            for run_length in (slot + 1, 2):
                for count in range(1, run_length + 1):
                    self.api.prism_record_challenge_win(count)
            self.api.prism_set_modes(slot & 1, slot >> 1)
            self.api.prism_set_vision(slot + 1)
            self.api.prism_set_insane(slot & 1)
            self.api.prism_set_identity(slot, b"RENAM", 5)
        self.api.prism_save_init()
        for slot in range(4):
            self.api.prism_select_profile(slot)
            self.assertEqual(self.block_stats(), (slot & 1, max(slot + 1, 2), slot + 3))
            self.assertEqual((self.var("vision"), self.var("time_attack")), (slot + 1, slot >> 1))
        # Exercise the lifetime counter's low-word carry and upper limit
        # without playing billions of individual rounds.
        total = DWord.in_dll(self.api, "prism_blocks_total")
        total.value = 65535
        self.api.prism_record_challenge_win(65535)
        self.api.prism_save_init()
        self.assertEqual(self.block_stats(), (1, 65535, 65536))
        total.value = 0xffffffff
        self.api.prism_record_challenge_win(1)
        self.api.prism_save_init()
        self.assertEqual(self.block_stats(), (1, 65535, 0xffffffff))

    def cut_at_every_byte(self, action, check, *, already_booted=True):
        baseline = bytes(self.ram)
        cut = 0
        while True:
            ct.memmove(self.ram, baseline, len(baseline))
            if already_booted:
                self.api.prism_save_init()
            interrupted = self.api.interrupt_after(cut, action)
            with self.subTest(action=action, cut=cut):
                bookmark = self.api.prism_save_init()
                check(bookmark)
                self.assertEqual(self.api.prism_save_init(), bookmark)
            if not interrupted:
                break
            cut += 1
        self.assertGreater(cut, 0)
        return cut

    def test_torn_migration(self):
        levels = (0, 1, 2, 64, 127)
        self.install_legacy(levels)
        def check(bookmark):
            self.assertEqual(bookmark, 82)
            self.assertEqual(list(self.used), [1, 0, 0, 0])
            self.assertEqual([self.status[i] for i in levels], [3, 2, 2, 2, 2])
            for i in levels:
                self.assertEqual(self.contents(i, LEVELS[i])[0][80], LEVELS[i][80] or 8)
        self.cut_at_every_byte(0, check, already_booted=False)

    def test_torn_placements_and_score_records(self):
        self.api.prism_save_init()
        self.api.prism_submit_time(73, 1, 0, 100)
        self.api.prism_submit_time(73, 0, 0, 250)
        grid = Grid()
        grid[0] = 7
        self.api.prism_store(73, grid, Grid(), 0, 7, 0)
        original = bytes(self.ram)
        def score(_):
            seconds = self.api.prism_best(73, 1, 0)
            self.assertIn(seconds, (34, 100))
            self.assertEqual(self.var("high_score", Word), 300 + 60000//(60+seconds))
            self.assertEqual(self.api.prism_best(73, 0, 0), 250)
            self.assertEqual(self.contents(73), (bytes(grid), 0, 7))
        self.cut_at_every_byte(1, score)
        ct.memmove(self.ram, original, len(original))
        next_grid = Grid()
        next_grid[4] = 9
        def board(_):
            self.assertIn(self.contents(73), ((bytes(grid), 0, 7), (bytes(next_grid), 4, 9)))
            self.assertEqual(self.api.prism_best(73, 1, 0), 100)
            self.assertEqual(self.api.prism_best(73, 0, 0), 250)
        self.cut_at_every_byte(2, board)
        # Cut after journal commit and inside the level-slot write, then cut
        # again at every possible point while replaying that journal on boot.
        ct.memmove(self.ram, original, len(original))
        self.api.prism_save_init()
        self.assertEqual(self.api.interrupt_after(60, 1), 1)
        def recovered(_):
            self.assertEqual(self.api.prism_best(73, 1, 0), 34)
            self.assertEqual(self.api.prism_best(73, 0, 0), 250)
            self.assertEqual(self.contents(73), (bytes(grid), 0, 7))
        self.cut_at_every_byte(0, recovered, already_booted=False)

    def test_insane_runs_preserve_sane_progress_during_torn_writes(self):
        self.api.prism_save_init()
        grid = Grid()
        grid[3] = 5
        self.api.prism_store(73, grid, Grid(), 3, 5, 0)
        self.api.prism_submit_time(73, 0, 0, 111)
        self.cut_at_every_byte(9, lambda _: self.assertIn(self.block_stats(), ((0, 0, 0), (1, 0, 0))))
        self.api.prism_record_challenge_win(1)
        def count(_):
            self.assertIn(self.block_stats(), ((1, 1, 1), (1, 2, 2)))
            self.assertEqual(self.api.prism_best(73, 0, 0), 111)
        self.cut_at_every_byte(10, count)
        # A duplicate placed in Insane must never enter the Sane save.
        invalid = Grid()
        invalid[0] = invalid[1] = 5
        self.api.prism_store(73, invalid, Grid(), 0, 5, 0)
        self.assertEqual(self.contents(73), (bytes(Grid()), 0, 1))
        self.api.prism_set_insane(0)
        self.assertEqual(self.contents(73), (bytes(grid), 3, 5))
        self.api.prism_set_insane(1)
        def clear(_):
            self.assertIn(self.status[73], (2, 3))
            self.assertEqual(self.var("classic_score", Word), 300 if self.status[73] & 1 else 0)
            self.assertEqual(self.block_stats(), (1, 2, 2))
            self.assertEqual(self.api.prism_best(73, 0, 0), 111)
            self.api.prism_set_insane(0)
            self.assertEqual(self.contents(73), (bytes(grid), 3, 5))
            self.api.prism_set_insane(1)
        self.cut_at_every_byte(11, clear)
        self.api.prism_store(73, invalid, Grid(), 0, 5, 1)
        self.assertEqual(self.var("classic_score", Word), 300)

    def test_delete_profile(self):
        self.api.prism_save_init()
        # The only profile cannot be deleted.
        self.assertEqual(self.api.prism_delete_profile(0), 0)
        self.assertEqual(list(self.used), [1, 0, 0, 0])
        self.assertEqual(self.api.prism_submit_time(73, 1, 0, 50), 1)
        self.api.prism_set_identity(1, b"NORTH", 5)
        self.assertEqual(self.api.prism_delete_profile(2), 0)
        original = bytes(self.ram)
        def deleted(_):
            self.assertIn(list(self.used), ([1, 1, 0, 0], [0, 1, 0, 0]))
            self.assertEqual(self.names[1].value, b"NORTH")
            if self.used[0]:
                self.assertEqual(self.names[0].value, b"PLAYER")
            else:
                self.assertEqual(self.var("active_profile"), 1)
        self.cut_at_every_byte(12, deleted)
        ct.memmove(self.ram, original, len(original))
        self.api.prism_save_init()
        self.assertEqual(self.var("active_profile"), 0)
        self.assertEqual(self.api.prism_delete_profile(0), 1)
        self.assertEqual(self.var("active_profile"), 1)
        self.api.prism_save_init()
        self.assertEqual(list(self.used), [0, 1, 0, 0])
        self.assertEqual(self.var("active_profile"), 1)
        # A new profile in the freed slot starts without the old records.
        self.api.prism_set_identity(0, b"OPAL", 2)
        self.api.prism_select_profile(0)
        self.assertEqual(self.api.prism_best(73, 1, 0), 0)
        self.assertEqual(self.var("total"), 0)

    def test_torn_profile_changes(self):
        self.api.prism_save_init()
        def created(_):
            self.assertIn((self.used[1], self.names[1].value, self.icons[1]),
                          ((0, b"", 0), (1, b"NORTH", 5)))
        self.cut_at_every_byte(7, created)
        def selected(_):
            self.assertIn(self.var("active_profile"), (0, 1))
            self.assertEqual(self.names[1].value, b"NORTH")
        self.cut_at_every_byte(4, selected)
        self.api.prism_select_profile(0)
        def identity(_):
            self.assertIn((self.names[0].value, self.icons[0]), ((b"PLAYER", 0), (b"PATCH", 7)))
        self.cut_at_every_byte(3, identity)
        def prefs(_):
            self.assertIn((self.var("colors_only"), self.var("time_attack")), ((0, 0), (1, 1)))
        self.cut_at_every_byte(5, prefs)
        def display(_):
            self.assertIn(self.var("vision"), (0, 4))
            self.assertEqual((self.var("colors_only"), self.var("time_attack")), (1, 1))
        self.cut_at_every_byte(8, display)
        self.cut_at_every_byte(6, lambda bookmark: self.assertIn(bookmark, (128, 55)))
        # Alternate enough times to wrap the metadata generation.
        for i in range(600):
            self.api.prism_remember_level((i + 1) % 160)
            self.assertEqual(self.api.prism_save_init(), (i + 1) % 160)


    def test_insane_times_are_separate_and_start_empty(self):
        # A v3.0 save has 0xff filler after its metadata. The Insane table
        # must start empty there instead of reading 65535-second records.
        self.assertEqual(self.api.prism_save_init(), 128)
        self.assertEqual(self.api.prism_best(5, 0, 1), 0)
        self.assertEqual(self.api.prism_submit_time(5, 0, 0, 90), 1)
        self.assertEqual(self.api.prism_best(5, 0, 1), 0)
        self.assertEqual(self.api.prism_submit_time(5, 1, 1, 120), 1)
        self.assertEqual(self.api.prism_submit_time(5, 0, 1, 130), 0)
        self.assertEqual(self.api.prism_submit_time(5, 0, 1, 110), 1)
        # One Insane best per puzzle, whatever the tile style.
        self.assertEqual(self.api.prism_best(5, 1, 1), 110)
        self.assertEqual(self.api.prism_best(5, 0, 1), 110)
        self.assertEqual(self.api.prism_best(5, 0, 0), 90)
        self.assertEqual(self.api.prism_best(5, 1, 0), 0)
        self.api.prism_save_init()
        self.assertEqual(self.api.prism_best(5, 0, 1), 110)
        # A new profile in another slot starts with an empty Insane table.
        self.api.prism_set_identity(2, b"NEW", 1)
        self.api.prism_select_profile(2)
        self.assertEqual(self.api.prism_best(5, 0, 1), 0)
        self.api.prism_select_profile(0)
        self.assertEqual(self.api.prism_best(5, 0, 1), 110)


    def v3_save(self, levels):
        """Play a v3 cartridge: two profiles, Sane grids, wins and bests."""
        v3 = self.v3
        ct.memset(self.v3_ram, 255, len(self.v3_ram))
        v3.prism_save_init()
        v3.prism_set_identity(1, b"NORTH", 5)
        expected = {}
        for slot in (0, 1):
            v3.prism_select_profile(slot)
            for k, level in enumerate(levels):
                start, answer = LEVELS[level], ANSWERS[level]
                blanks = [i for i in range(81) if not start[i]]
                cells = Grid(*start)
                for i in blanks[slot::3 + k % 2]:
                    cells[i] = answer[i]
                won = level % 4 == 0
                v3.prism_store(level, cells, givens(level), blanks[-1], 1 + (level + slot) % 9, int(won))
                if level % 3 == 0:
                    v3.prism_submit_time(level, 0, 0, 300 + level + slot)
                if level % 5 == 0:
                    v3.prism_submit_time(level, 1, 1, 200 + level + slot)
                expected[slot, level] = (bytes(start if won else cells), blanks[-1], 1 + (level + slot) % 9)
            v3.prism_remember_level(levels[-1])
        ct.memmove(self.ram, self.v3_ram, len(self.ram))
        return expected

    def assert_converted(self, levels, expected):
        for slot in (0, 1):
            self.api.prism_select_profile(slot)
            total = 0
            for level in levels:
                won = level % 4 == 0
                total += won
                self.assertEqual(self.status[level], 1 if won else 2)
                if not won:
                    self.assertEqual(self.contents(level, LEVELS[level]), expected[slot, level])
                self.assertEqual(self.api.prism_best(level, 0, 0), 300 + level + slot if level % 3 == 0 else 0)
                self.assertEqual(self.api.prism_best(level, 1, 1), 200 + level + slot if level % 5 == 0 else 0)
            self.assertEqual(self.var("total"), total)
            # Old records overlapped the Starter slots; they start unplayed.
            self.assertFalse(any(self.status[128:160]))
            for level in (128, 159):
                self.assertEqual(self.api.prism_best(level, 0, 0), 0)
                self.assertEqual(self.contents(level, LEVELS[level])[0], bytes(LEVELS[level]))

    def test_v3_saves_convert_without_losing_progress(self):
        levels = (0, 1, 2, 3, 4, 5, 15, 33, 60, 64, 75, 96, 120, 127)
        expected = self.v3_save(levels)
        self.assertEqual(self.api.prism_save_init(), levels[-1])
        self.assertEqual([n.value for n in self.names][:2], [b"PLAYER", b"NORTH"])
        self.assert_converted(levels, expected)
        # New play after the conversion keeps working, including the
        # puzzles that sit where old records used to be.
        start = LEVELS[3]
        cells = Grid(*start)
        blank = start.index(0)
        cells[blank] = ANSWERS[3][blank]
        self.api.prism_store(3, cells, givens(3), blank, 4, 0)
        self.assertEqual(self.api.prism_save_init(), levels[-1])
        self.assertEqual(self.contents(3, start), (bytes(cells), blank, 4))

    def test_torn_v3_conversion(self):
        levels = (0, 1, 2, 3, 4, 40, 127)
        expected = self.v3_save(levels)
        def check(bookmark):
            self.assertEqual(bookmark, 127)
            self.assert_converted(levels, expected)
            self.api.prism_select_profile(1)
        # Every write of the conversion was interrupted once.
        self.assertGreater(self.cut_at_every_byte(0, check, already_booted=False), 2000)

    def test_every_empty_cell_fits(self):
        self.api.prism_save_init()
        for level in range(160):
            start, answer = LEVELS[level], ANSWERS[level]
            self.assertLessEqual(start.count(0), 56)
            cells = Grid(*answer)
            cells[start.index(0)] = 0
            self.api.prism_store(level, cells, givens(level), 0, 1, 0)
        self.api.prism_save_init()
        for level in range(160):
            cells = list(ANSWERS[level])
            cells[LEVELS[level].index(0)] = 0
            self.assertEqual(self.contents(level, LEVELS[level])[0], bytes(cells))

    def daily(self):
        return [self.api.prism_daily_stat(i) for i in range(5)]

    def test_daily_streaks_and_bests(self):
        self.api.prism_save_init()
        self.assertEqual(self.daily(), [0, 0, 0, 0, 0])
        self.assertEqual(self.api.prism_daily_finish(1, 0, 300), 1)
        self.assertEqual(self.api.prism_daily_finish(2, 0, 320), 0)
        self.assertEqual(self.api.prism_daily_finish(3, 1, 500), 1)
        self.assertEqual(self.daily(), [3, 3, 3, 300, 500])
        # Replaying an earlier day can improve a time but never the streak.
        self.assertEqual(self.api.prism_daily_finish(2, 0, 200), 1)
        self.assertEqual(self.api.prism_daily_finish(3, 0, 250), 0)
        self.assertEqual(self.daily(), [3, 3, 3, 200, 500])
        # A gap starts a new streak; the longest one is kept.
        self.api.prism_daily_finish(5, 1, 600)
        self.api.prism_daily_finish(6, 1, 450)
        self.assertEqual(self.daily(), [6, 2, 3, 200, 450])
        # Each profile keeps its own daily record across boots.
        self.api.prism_set_identity(1, b"NORTH", 1)
        self.api.prism_select_profile(1)
        self.assertEqual(self.daily(), [0, 0, 0, 0, 0])
        self.api.prism_daily_finish(9, 0, 99)
        self.api.prism_save_init()
        self.assertEqual(self.daily(), [9, 1, 1, 99, 0])
        self.api.prism_select_profile(0)
        self.assertEqual(self.daily(), [6, 2, 3, 200, 450])
        # Deleting a profile clears its daily record.
        self.api.prism_delete_profile(1)
        self.api.prism_set_identity(1, b"SOUTH", 2)
        self.api.prism_select_profile(1)
        self.assertEqual(self.daily(), [0, 0, 0, 0, 0])

    def test_torn_daily_clear(self):
        self.api.prism_save_init()
        self.api.prism_daily_finish(4, 0, 300)
        before = self.daily()
        self.assertEqual(before, [4, 1, 1, 300, 0])
        def check(_):
            self.assertIn(self.daily(), (before, [5, 2, 2, 250, 0]))
        self.assertGreater(self.cut_at_every_byte(13, check), 5)

    def test_blank_names_fall_back_to_a_name_per_slot(self):
        self.api.prism_save_init()
        for slot, name in enumerate((b"PLAYER", b"SECOND", b"THIRD", b"FOURTH")):
            self.api.prism_set_identity(slot, b"  ", 0)
            self.assertEqual(self.names[slot].value, name)

    def sound(self):
        return self.var("muted"), self.var("music_off")

    def test_sound_setting_stays_with_profile_beside_insane(self):
        self.api.prism_save_init()
        self.assertEqual((self.sound(), self.var("insane")), ((0, 0), 0))
        self.api.prism_set_sound(2)
        self.api.prism_set_insane(1)
        self.api.prism_save_init()
        self.assertEqual((self.sound(), self.var("insane")), ((1, 1), 1))
        self.api.prism_set_insane(0)
        self.api.prism_save_init()
        self.assertEqual((self.sound(), self.var("insane")), ((1, 1), 0))
        # Effects only: the music is off but the effects stay on.
        self.api.prism_set_sound(1)
        self.api.prism_save_init()
        self.assertEqual(self.sound(), (0, 1))
        # A second profile starts with music and effects on.
        self.api.prism_set_identity(1, b"NORTH", 1)
        self.api.prism_select_profile(1)
        self.assertEqual(self.sound(), (0, 0))
        self.api.prism_select_profile(0)
        self.assertEqual(self.sound(), (0, 1))

    def test_practice_bests_per_game_and_profile(self):
        self.api.prism_save_init()
        self.assertEqual([self.api.prism_practice_best(g) for g in range(5)], [0] * 5)
        self.assertEqual(self.api.prism_record_practice(4, 95), 1)
        self.assertEqual(self.api.prism_record_practice(4, 120), 0)
        self.assertEqual(self.api.prism_record_practice(4, 80), 1)
        self.assertEqual(self.api.prism_record_practice(1, 300), 1)
        self.api.prism_save_init()
        self.assertEqual([self.api.prism_practice_best(g) for g in range(5)], [0, 300, 0, 0, 80])
        # A second profile keeps its own times.
        self.api.prism_set_identity(1, b"NORTH", 1)
        self.api.prism_select_profile(1)
        self.assertEqual(self.api.prism_practice_best(4), 0)
        self.api.prism_select_profile(0)
        self.assertEqual(self.api.prism_practice_best(4), 80)

    def test_suspended_insane_run_resumes_once(self):
        class Run(ct.Structure):
            _fields_ = [("level", Byte), ("flags", Byte), ("cursor", Byte), ("choice", Byte),
                        ("seconds", Word), ("elapsed", Word), ("clears", Word)]
        self.api.prism_save_init()
        self.assertEqual(self.api.prism_suspended_level(0x81), 0xff)
        cells = Grid(*LEVELS[73])
        cells[4], cells[80] = 9, 3
        self.api.prism_suspend(ct.byref(Run(73, 0x81, 80, 3, 412, 188, 2)), cells)
        self.api.prism_save_init()
        # Other modes don't see it; the same modes do.
        self.assertEqual(self.api.prism_suspended_level(0x80), 0xff)
        self.assertEqual(self.api.prism_suspended_level(0x81), 73)
        out, grid = Run(), Grid()
        self.assertEqual(self.api.prism_resume(72, 0x81, ct.byref(out), grid), 0)
        self.assertEqual(self.api.prism_resume(73, 0x80, ct.byref(out), grid), 0)
        self.assertEqual(self.api.prism_resume(73, 0x81, ct.byref(out), grid), 1)
        self.assertEqual(list(grid), list(cells))
        self.assertEqual((out.level, out.flags, out.cursor, out.choice, out.seconds, out.elapsed, out.clears),
                         (73, 0x81, 80, 3, 412, 188, 2))
        # It resumes only once, and the puzzle records around it are untouched.
        self.assertEqual(self.api.prism_resume(73, 0x81, ct.byref(out), grid), 0)
        self.assertEqual(self.api.prism_suspended_level(0x81), 0xff)
        # A damaged slot is ignored, and another profile has its own slot.
        self.api.prism_suspend(ct.byref(Run(10, 0x80, 0, 1, 60, 0, 0)), cells)
        bank = next(b for b in range(4) if self.ram[b * 8192 + 0x1aa0] == 0xc5)
        self.ram[bank * 8192 + 0x1aa0 + 20] ^= 1
        self.assertEqual(self.api.prism_resume(10, 0x80, ct.byref(out), grid), 0)
        self.api.prism_set_identity(1, b"NORTH", 1)
        self.api.prism_select_profile(1)
        self.assertEqual(self.api.prism_suspended_level(0x80), 0xff)

    def set_board_notes(self, masks):
        notes = (Byte * 176).in_dll(self.api, "board_notes")
        ct.memset(notes, 0, 176)
        for cell, mask in masks.items():
            notes[cell * 2], notes[cell * 2 + 1] = mask & 255, mask >> 8

    def saved_notes(self, level):
        masks = (Word * 88)()
        if not self.api.prism_restore_notes(level, masks):
            return None
        return {cell: masks[cell] for cell in range(81) if masks[cell]}

    def test_notes_follow_the_last_puzzle_and_profile(self):
        self.api.prism_save_init()
        self.assertIsNone(self.saved_notes(73))
        self.set_board_notes({3: 0x1ff, 80: 0x101})
        self.api.prism_store_notes(73)
        self.assertEqual(self.saved_notes(73), {3: 0x1ff, 80: 0x101})
        self.assertIsNone(self.saved_notes(74))
        # Reboots keep them; a second puzzle's notes replace them.
        self.api.prism_save_init()
        self.assertEqual(self.saved_notes(73), {3: 0x1ff, 80: 0x101})
        self.set_board_notes({5: 2})
        self.api.prism_store_notes(74)
        self.assertIsNone(self.saved_notes(73))
        self.assertEqual(self.saved_notes(74), {5: 2})
        # Restarting or solving another puzzle without notes keeps them.
        self.set_board_notes({})
        self.api.prism_store_notes(73)
        self.assertEqual(self.saved_notes(74), {5: 2})
        # An empty board clears its own puzzle's slot.
        self.set_board_notes({})
        self.api.prism_store_notes(74)
        self.assertIsNone(self.saved_notes(74))
        # Each profile has its own slot, and Insane never reads or writes it.
        self.set_board_notes({7: 4})
        self.api.prism_store_notes(10)
        self.api.prism_set_identity(1, b"NORTH", 1)
        self.api.prism_select_profile(1)
        self.assertIsNone(self.saved_notes(10))
        self.api.prism_select_profile(0)
        self.api.prism_set_insane(1)
        self.assertIsNone(self.saved_notes(10))
        self.api.prism_store_notes(11)
        self.api.prism_set_insane(0)
        self.assertEqual(self.saved_notes(10), {7: 4})
        # Deleting the profile clears its notes.
        self.api.prism_select_profile(1)
        self.api.prism_delete_profile(0)
        self.api.prism_set_identity(0, b"SOUTH", 2)
        self.api.prism_select_profile(0)
        self.assertIsNone(self.saved_notes(10))

    def test_notes_do_not_disturb_a_v3_bank_before_conversion(self):
        # The slot reuses the v3 Insane table, so it must stay untouched
        # until the bank is converted.
        self.api.prism_save_init()
        bank = 3 * 8192  # profile 0
        self.ram[bank + 0x1fe8:bank + 0x1fec] = b"OLD!"
        before = bytes(self.ram[bank + 0x1ec0:bank + 0x1fc0])
        self.set_board_notes({1: 1})
        self.api.prism_store_notes(73)
        self.assertEqual(bytes(self.ram[bank + 0x1ec0:bank + 0x1fc0]), before)

    def test_torn_notes(self):
        self.api.prism_save_init()
        self.set_board_notes({3: 0x1ff})
        self.api.prism_store_notes(73)
        self.set_board_notes({3: 0x0f0, 9: 1})
        def check(_):
            self.assertIn(self.saved_notes(73), (None, {3: 0x1ff}, {3: 0x0f0, 9: 1}))
        self.assertGreater(self.cut_at_every_byte(14, check), 100)
        self.assertEqual(self.saved_notes(73), {3: 0x0f0, 9: 1})


if __name__ == "__main__":
    unittest.main()
