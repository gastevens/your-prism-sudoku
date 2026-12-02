#!/usr/bin/env python3
"""Verify the release ROM via gamepad input, LCD pixels and battery saves."""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import (Console, ROOT, STARTER_FIRST, current_record, require, shipped_boards,
                      steps, to_library, unique_solution, verify_rom_header)

STARTER_BOARD = shipped_boards()[STARTER_FIRST]


def showing_first_starter(p):
    try:
        p.label(1, 12, "S01", large=True)
    except (AssertionError, IndexError):
        return False
    return True


class Player(Console):
    def menu(self, key):
        self.press(key, 38)

    def configure(self, colors=False, timed=False):
        """Toggle the requested settings from PLAY and enter the library."""
        if colors or timed:
            self.menu("down")
            if colors:
                self.menu("right")
            if timed:
                self.menu("down")
                self.menu("right")
                # Walk back to PLAY on both the three- and four-row setup screens.
                self.menu("up")
                self.menu("up")
            else:
                self.menu("up")
        self.menu("a")

    def open_level(self, board):
        # A new profile opens on Starter S01, the shelf just above Dawn.
        if board != STARTER_BOARD and showing_first_starter(self):
            self.menu("down")
        self.menu("a")
        self.cursor = board.index(0)

    def pigment(self, cell):
        row, col = divmod(cell, 9)
        return self.image().getpixel((col * 16 + 6, row * 16 + 2))

    def read_rail(self, colors):
        pixels = self.image().load()
        self.swatches = [pixels[150, row * 16 + 7] for row in range(9)]
        require(len(set(self.swatches)) == 9, "Expected nine distinct swatches on the LCD")
        if colors:
            for row, pigment in enumerate(self.swatches):
                require(all(pixels[x, row*16+y] == pigment for y in range(4,11) for x in range(151,156)),
                        "A numeral appeared on the colors-only picker")

    def select_digit(self, digit):
        start = self.swatches.index(self.pigment(self.cursor))
        for key in steps(start, digit - 1, 9, "left", "right"):
            self.press(key)

    def check_colors(self, expected):
        pixels = self.image().load()
        for i, digit in enumerate(expected):
            r, c = divmod(i, 9)
            actual = pixels[16*c+6, 16*r+2]
            if not digit:
                require(actual not in self.swatches, f"Unexpected color at blank {i}")
                continue
            require(actual == self.swatches[digit-1], f"Color mismatch at cell {i}")
            require(all(pixels[16*c+x, 16*r+y] == actual for x in range(5,10) for y in range(4,11)),
                    f"Unexpected glyph in colored cell {i}")

    def solve(self, board, current=None):
        solution = unique_solution(board)
        for i, value in enumerate(current or board):
            if not value:
                self.enter(i, solution[i])
        self.wait()

    def returning(self):
        self.stop()
        self.boot()
        self.menu("start")

    def snapshot(self):
        self.stop()
        data = self.rom.with_suffix(self.rom.suffix + ".ram").read_bytes()
        self.boot()
        self.menu("start")
        return data


def record(data, slot, level=0):
    # Banks signed REC4 use 41-byte records; older builds used 54 bytes.
    bank = ((slot + 3) % 4) * 8192
    compact = data[bank + 0x1fe8:bank + 0x1fec] == b"REC4"
    size, mark, fields = (41, 0xd4, (33, 35, 37)) if compact else (54, 0xd2, (46, 48, 50))
    raw = data[bank + 0x100 + level * size:bank + 0x100 + (level + 1) * size]
    if raw[0] != mark:
        return 0, 0, 0, 0
    require(raw[1] == level, "Record belongs to wrong puzzle")
    return (raw[2], *(int.from_bytes(raw[i:i+2], "little") for i in fields))


def edit_name(p, old, new, icon_steps):
    alphabet = " ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    for a, b in zip(old.ljust(6), new.ljust(6)):
        for key in steps(alphabet.index(a), alphabet.index(b), 27, "down", "up"):
            p.menu(key)
        p.menu("right")
    for _ in range(icon_steps):
        p.menu("up")
    p.menu("start")


def validate_rules(p, board):
    samples = {}
    for cell, value in enumerate(board):
        if value:
            continue
        r, c = divmod(cell, 9)
        units = [set(board[r*9:r*9+9]), set(board[c::9]),
                 {board[y*9+x] for y in range(r//3*3, r//3*3+3) for x in range(c//3*3, c//3*3+3)}]
        for k in range(3):
            isolated = units[k] - units[(k+1)%3] - units[(k+2)%3] - {0}
            if isolated:
                samples[k] = cell, min(isolated)
    require(len(samples) == 3, "Missing isolated rule cases")
    for cell, digit in samples.values():
        p.move(cell)
        p.press("a")
        p.select_digit(digit)
        p.press("a")
        p.wait()
        p.press("right")
        require(p.pigment(cell) == p.swatches[digit % 9], "Duplicate did not leave picker open")
        p.press("b")
        p.check_colors(board)


def migrate(p, oldrom, boards):
    old = p.rom.parent / "old.gbc"
    shutil.copyfile(oldrom, old)
    v1 = Console(old, p.evidence)
    try:
        v1.press("start", 40)
        v1.press("a", 40)
        first = boards[0]
        v1.cursor = first.index(0)
        solution = unique_solution(first)
        for i, value in enumerate(first):
            if not value:
                v1.enter(i, solution[i])
        v1.press("a", 40)
        second = boards[1]
        cell = second.index(0)
        v1.cursor = cell
        value = unique_solution(second)[cell]
        v1.enter(cell, value)
    finally:
        v1.stop()
    old_save = old.with_suffix(".gbc.ram").read_bytes()
    require(current_record(old_save, 0)[2] == 1 and current_record(old_save, 1)[2] == 2,
            "Legacy save fixture was not created through both boards")
    p.stop()
    p.rom.with_suffix(".gbc.ram").write_bytes(old_save)
    p.boot()
    p.menu("start")
    p.menu("a")
    p.menu("a")
    p.menu("a")
    expected = second.copy()
    expected[cell] = value
    p.board(expected, "v1 bookmark and saved move after v2 migration")
    data = p.snapshot()
    require(record(data, 0, 0)[0] == 1 and record(data, 0, 1)[0] == 2,
            "Legacy win and partial puzzle did not survive")
    return "Original release cleared puzzle 1, saved a move on puzzle 2, then resumed puzzle 2 on v2"


def stopwatch(p):
    """Read the digits displayed in the timer rail from native LCD pixels."""
    from make_board_art import DIGITS
    zero = (".###.", "##.##", "##.##", "##.##", "##.##", "##.##", ".###.")
    patterns = [zero, *DIGITS[1:]]
    pix = p.image().load()
    values = []
    for y in (72, 96):
        for x in (144, 152):
            ink = pix[x, y]
            pat = tuple("".join("#" if pix[x+1+c,y+r] != ink else "." for c in range(5)) for r in range(7))
            require(pat in patterns, f"Unreadable stopwatch at {x},{y}: {pat}")
            values.append(patterns.index(pat))
    return (values[0]*10+values[1])*60 + values[2]*10+values[3]


def exercise(p, boards):
    board = boards[0]
    first = board.index(0)
    partial = board.copy()
    partial[first] = unique_solution(board)[first]
    p.menu("start")
    p.menu("select")
    edit_name(p, "PLAYER", "ASTRA", 1)
    p.menu("b")
    for name in ("IRIS", "MOSS", "NOVA"):
        p.menu("down")
        p.menu("a")
        edit_name(p, "PLAYER", name, 1)
        p.menu("b")
    p.returning()
    # Slot four was the last one used. All four names and distinct avatars
    # must survive a power cycle. Compare against the authored silhouettes.
    from draw_screens import avatar_tiles
    icons = avatar_tiles()
    for i, name in enumerate(("ASTRA", "IRIS", "MOSS", "NOVA")):
        p.label(6, 5 + i * 3, name)
        x, y = 24, 32 + i*24
        pixels = p.image().load()
        ink = pixels[x,y]
        for dy in range(16):
            for dx in range(16):
                tile = (i+1)*4 + (dy//8)*2 + dx//8
                offset = tile*16 + (dy%8)*2
                mask = 128 >> (dx%8)
                filled = (icons[offset] | icons[offset+1]) & mask
                require((pixels[x+dx, y+dy] != ink) == bool(filled), f"Profile {i+1} icon mismatch")
    p.menu("down")
    p.picture("profiles")
    p.menu("a")
    p.configure(colors=True)
    p.open_level(board)
    p.read_rail(colors=True)
    p.check_colors(board)
    p.picture("colors-board")
    validate_rules(p, board)
    p.enter(first, partial[first])
    p.check_colors(partial)
    to_library(p)
    p.menu("b")
    p.configure(timed=True)
    p.open_level(board)
    p.check_colors(board)
    before = stopwatch(p)
    p.wait(180)
    after = stopwatch(p)
    require(after - before == 3, f"180 VBlanks should equal three seconds, saw {before}..{after}")
    p.picture("time-attack")
    p.menu("start")
    paused = p.image().tobytes()
    p.wait(600)
    require(paused == p.image().tobytes(), "Pause screen timer kept running")
    p.menu("b")
    require(abs(stopwatch(p)-after) <= 1, "Paused time counted against the run")
    p.press("a")
    p.read_rail(colors=True)
    p.picture("colors-picker")
    p.wait(135)
    p.press("b")
    require(stopwatch(p) >= after + 2, "Clock stopped while using picker")
    to_library(p)
    p.open_level(board)
    require(stopwatch(p) <= 1, "Abandoned stopwatch did not reset")
    p.check_colors(board)
    p.solve(board)
    p.label(2, 3, "NEW BEST TIME")
    p.label(5, 5, "ASTRA")
    p.picture("time-result")
    data = p.snapshot()
    flags, numbered, best, points = record(data, 0)
    require(flags == 2 and numbered == 0 and best > 0 and points == 100 + 60000//(60+best),
            f"Timed record did not preserve classic progress: {(flags, numbered, best, points)}")
    # Replay the identical input sequence with a 15-second delay.
    p.menu("a")
    p.configure()
    p.open_level(board)
    p.wait(900)
    p.solve(board)
    data = p.snapshot()
    require(record(data, 0) == (flags, 0, best, points), "Slower run changed personal best")
    p.menu("a")
    p.label(14, 5, str(points))
    p.configure(colors=True)  # Retain Time Attack, change style to numbered.
    p.open_level(board)
    p.wait(360)
    p.solve(board)
    data = p.snapshot()
    flags, numbered, colors, high = record(data, 0)
    require(flags == 2 and numbered > best and colors == best and high == max(points, 100+60000//(60+numbered)),
            "Styles did not maintain separate records")
    p.menu("a")
    p.configure(colors=True, timed=True)  # Colors / Classic.
    p.open_level(board)
    p.cursor = first
    p.check_colors(partial)
    p.solve(board, partial)
    p.label(10, 14, "100")
    p.picture("classic-result")
    data = p.snapshot()
    require(record(data, 0) == (1, numbered, best, high), "Classic clear lost Time Attack scores")
    p.menu("down")
    p.menu("a")
    p.label(5, 3, "IRIS")
    p.label(14, 5, "0")
    p.configure()
    p.open_level(board)
    p.board(board, "Second profile starts in numbered Classic on its own blank puzzle")
    p.enter(first, partial[first])
    data = p.snapshot()
    require(record(data, 0) == (1, numbered, best, high) and record(data, 1) == (2, 0, 0, 0),
            "Profile progress or high scores leaked")
    return {"profiles": ["ASTRA", "IRIS", "MOSS", "NOVA"], "isolated_duplicate_rejections": ["row","column","box"],
            "clock_advance_in_180_vblanks": after-before, "paused_vblanks_ignored":600,
            "level_1_best_seconds": {"numbered":numbered,"colors":best}, "time_attack_high_score":high}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--legacy", type=Path, default=ROOT / "PrismSudoku/build/Prism-Sudoku.gbc")
    parser.add_argument("--output", type=Path, default=ROOT / "verification/v2")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    boards = shipped_boards()
    with TemporaryDirectory(prefix="prism-v2-") as temp:
        rom = Path(temp) / "v2.gbc"
        shutil.copyfile(args.rom, rom)
        p = Player(rom, args.output)
        try:
            report = exercise(p, boards)
            report["legacy_migration"] = migrate(p, args.legacy, boards)
        finally:
            p.stop()
    report["sha256"] = verify_rom_header(args.rom)
    report["result"] = "passed"
    (args.output / "playtest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
