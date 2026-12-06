#!/usr/bin/env python3
"""Play the built Prism Sudoku cartridge with PyBoy 2.7 and inspect native pixels.

Run in the Chromatic toolchain's pyboy-venv with a cartridge path. The run uses
a fresh temporary copy, so it never opens a player's existing save.
"""
import argparse
import hashlib
from importlib.metadata import version
import json
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory

from pyboy import PyBoy
from PIL import Image

from generate_puzzles import HEADER, read_levels, unique_solution
from make_board_art import DIGITS
import draw_screens

ROOT = Path(__file__).resolve().parents[1]
PATTERNS = {tuple(ch == "#" for line in glyph for ch in line): i
            for i, glyph in enumerate(DIGITS) if i}
PATTERNS[(False,) * 35] = 0


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def shipped_boards():
    """Every packed puzzle by storage index: Dawn to Nova 0-127, Starter 128-159."""
    return [grid for grid, _ in read_levels(HEADER.read_text())]


STARTER_FIRST = 128
# The library shows Starter first, then Dawn to Nova.
SHELF = list(range(STARTER_FIRST, STARTER_FIRST + 32)) + list(range(STARTER_FIRST))


def level_name(level):
    """S01-S32 for Starter, 001-128 for the four main books."""
    return f"S{level - STARTER_FIRST + 1:02d}" if level >= STARTER_FIRST else f"{level + 1:03d}"


def clear_points(level):
    return 50 if level >= STARTER_FIRST else (level // 32 + 1) * 100


def insane_opening(level):
    return 180 if level >= STARTER_FIRST else 240 + level // 32 * 120


def steps(start, end, size, back, forward):
    offset = (end - start) % size
    if offset <= size // 2:
        return [forward] * offset
    return [back] * (size - offset)


class Console:
    def __init__(self, rom, evidence):
        self.rom = rom
        self.evidence = evidence
        self.keys = 0
        self.gb = None
        self.boot()

    def boot(self):
        self.gb = PyBoy(str(self.rom), window="null", sound_emulated=False, log_level="ERROR")
        self.gb.set_emulation_speed(0)
        self.gb.tick(240, True)

    def stop(self):
        if self.gb is not None:
            self.gb.stop()
            self.gb = None

    # The first five Starter puzzles open on a tip card until begun. Most
    # tests are about the board, so A on the card is pressed for them;
    # test_starter turns this off to read the cards.
    skip_tips = True

    def press(self, name, settle=5):
        self.gb.button(name, 3)
        self.gb.tick(3 + settle, True)
        self.keys += 1
        if self.skip_tips and name in ("a", "start") and self.showing_tip():
            self.gb.button("a", 3)
            self.gb.tick(3 + max(settle, 5), True)
            self.keys += 1

    def showing_tip(self):
        try:
            self.label(1, 2, "STARTER TIP")
            return True
        except AssertionError:
            return False

    def wait(self, frames=40):
        self.gb.tick(frames, True)

    def image(self):
        return self.gb.screen.image.convert("RGB")

    def picture(self, name):
        self.image().save(self.evidence / f"{name}.png")

    def artwork(self, page, height=80):
        # Menus put changing numbers below their fixed artwork. Match the ink
        # silhouette at native resolution, independent of RGB555 LCD conversion.
        box = (0, 0, 160, height)
        reference = page.pixels.crop(box).tobytes()
        pixels = self.image().load()
        y, x = divmod(reference.index(0), 160)
        ink = pixels[x, y]
        matches = all((pixels[i % 160, i // 160] == ink) == (shade == 0)
                      for i, shade in enumerate(reference))
        require(matches, f"{page.name}: framebuffer differs from the authored menu drawing")

    def label(self, tile_x, tile_y, text, large=False):
        pixels = self.image().load()
        left, top = tile_x * 8, tile_y * 8
        ink = pixels[left, top]
        scale = 2 if large else 1
        for index, char in enumerate(text):
            x = left + index * scale * 8 + scale
            y = top + int(large)
            for row, bits in enumerate(draw_screens.GLYPHS[char]):
                for col in range(5):
                    lit = pixels[x + col * scale, y + row * scale] != ink
                    require(lit == bool(bits & (16 >> col)), f"Expected framebuffer text {text!r} at ({left},{top})")

    def cell_digit(self, i, pixels, ink):
        row, col = divmod(i, 9)
        bits = tuple(pixels[col * 16 + 5 + x, row * 16 + 4 + y] == ink
                     for y in range(7) for x in range(5))
        return PATTERNS.get(bits, -1)

    def board(self, expected, label):
        pixels = self.image().load()
        # Read ink from the first rail numeral. Its top row is "..##.".
        ink = pixels[153, 4]
        swatches = [pixels[150, 16 * row + 7] for row in range(9)]
        require(len(set(swatches)) == 9, f"{label}: rail needs nine distinct pigments; got {swatches}")
        for i, digit in enumerate(expected):
            row, col = divmod(i, 9)
            actual = self.cell_digit(i, pixels, ink)
            require(actual == digit, f"{label}: row {row+1}, column {col+1} showed {actual}, expected {digit}")
            if digit:
                face = pixels[16 * col + 6, 16 * row + 2]
                require(face == swatches[digit-1], f"{label}: cell {i} does not match color {digit}")

    def move(self, target):
        r, c = divmod(self.cursor, 9)
        tr, tc = divmod(target, 9)
        for name in steps(c, tc, 9, "left", "right") + steps(r, tr, 9, "up", "down"):
            self.press(name)
        self.cursor = target

    def select_digit(self, digit):
        pixels = self.image().load()
        value = self.cell_digit(self.cursor, pixels, pixels[153, 4])
        require(value in range(1, 10), f"Picker cursor at {self.cursor} showed no digit ({value})")
        for name in steps(value - 1, digit - 1, 9, "left", "right"):
            self.press(name)

    def enter(self, cell, digit):
        self.move(cell)
        self.press("a")
        self.select_digit(digit)
        self.press("a")


def current_record(save, level):
    records = []
    for bank in (1, 2):
        start = bank * 8192 + level * 48
        data = save[start:start+48]
        if len(data) != 48 or data[0] != 0xB7:
            continue
        a, b = level + 1, 0x65
        for value in data[1:46]:
            a = (a + value) & 255
            b = (b + a) & 255
        require((a, b) == tuple(data[46:]), f"Level {level+1} save checksum failed in bank {bank}")
        records.append(data)
    require(records, f"Missing level {level+1} in battery save")
    if len(records) == 2 and (records[1][1] - records[0][1]) % 256 < 128:
        return records[1]
    return records[0]


def check_record(save, level, flags, entries):
    record = current_record(save, level)
    require(record[2] == flags, f"Unexpected progress flags {record[2]} on level {level+1}")
    saved = [n for pair in record[5:46] for n in divmod(pair, 16)][:81]
    require(saved == entries, f"Unexpected stored player entries on level {level+1}")


def check_conflicts(console, grid):
    """Isolate one duplicate per unit type so each rule is exercised independently."""
    samples = {}
    for i, v in enumerate(grid):
        if v:
            continue
        r, c = divmod(i, 9)
        row = set(grid[r*9:r*9+9])
        col = set(grid[c::9])
        box = {grid[y*9+x] for x in range(c//3*3, c//3*3+3)
               for y in range(r//3*3, r//3*3+3)}
        for name, unique in (("row", row-col-box), ("column", col-row-box), ("box", box-row-col)):
            if unique and name not in samples:
                samples[name] = (i, min(unique))
    require(set(samples) == {"row", "column", "box"}, "Missing unit-isolated duplicate examples")
    for name, (cell, digit) in samples.items():
        console.move(cell)
        console.press("a")
        console.select_digit(digit)
        console.press("a")
        if name == "row":
            console.picture("duplicate")
        console.wait()
        # If A incorrectly committed the value, Right would move the board
        # cursor. In the picker Right previews the next digit in the same cell.
        console.press("right")
        preview = grid.copy()
        preview[cell] = digit % 9 + 1
        console.board(preview, f"Level 1 {name} duplicate kept the picker open")
        console.press("b")
        console.board(grid, f"Level 1 {name} duplicate did not modify the board")


def basic_controls(console, grid):
    first = grid.index(0)
    console.cursor = first
    fixed = next(i for i, v in enumerate(grid) if v)
    console.move(fixed)
    console.press("a")
    console.wait()
    console.board(grid, "Locked clue preserved after A")
    console.press("b")
    console.wait()
    console.board(grid, "Locked clue preserved after B")
    check_conflicts(console, grid)
    solution = unique_solution(grid)
    console.move(first)
    console.press("a")
    console.select_digit(solution[first])
    console.picture("picker")
    console.press("b")
    console.board(grid, "Cancelled edit")
    console.enter(first, solution[first])
    stored = grid.copy()
    stored[first] = solution[first]
    console.board(stored, "Placed a digit")
    console.press("b")
    console.board(grid, "Cleared a digit")
    console.enter(first, solution[first])
    console.stop()
    ram = console.rom.with_suffix(console.rom.suffix + ".ram").read_bytes()
    entries = [0] * 81
    entries[first] = solution[first]
    check_record(ram, 0, 2, entries)
    console.boot()
    return stored


def solve_level(console, level, givens, current):
    solution = unique_solution(givens)
    blanks = [i for i, d in enumerate(current) if not d]
    require(bool(blanks), f"Level {level+1} opened pre-solved")
    for i in blanks:
        console.enter(i, solution[i])
        current[i] = solution[i]
        if i == blanks[len(blanks)//2] and level in (0, 32, 64, 127):
            # Let any finished row, column or box stop glowing first.
            console.wait(20)
            console.board(current, f"Level {level+1} half solved")
    console.wait()


def sane_opening(grid, cell, last):
    """The piece a Sane picker opens on in an empty cell without notes: the
    last piece used if it fits, else the next one round that does."""
    row, col = divmod(cell, 9)
    box = row // 3 * 27 + col // 3 * 3
    used = {grid[row * 9 + k] for k in range(9)} | {grid[k * 9 + col] for k in range(9)}
    used |= {grid[box + k // 3 * 9 + k % 3] for k in range(9)}
    if last not in used or len(used - {0}) == 9:
        return last
    return next(d for d in [(last + k - 1) % 9 + 1 for k in range(1, 10)] if d not in used)


def verify_rom_header(rom):
    data = rom.read_bytes()
    require(len(data) >= 0x8000 and len(data) == 0x8000 << data[0x148], "ROM size/header mismatch")
    require(data[0x143] in (0x80, 0xc0), "CGB color flag missing")
    require(data[0x147] in (0x1b, 0x1e) and data[0x149] == 3, "Expected MBC5+RAM+BATTERY and 32 KiB SRAM")
    checksum = -sum(data[0x134:0x14d]) - 25
    require((checksum & 255) == data[0x14d], "Invalid header checksum")
    total = sum(data) - data[0x14e] - data[0x14f]
    require((total & 65535) == int.from_bytes(data[0x14e:0x150], "big"), "Invalid ROM checksum")
    return hashlib.sha256(data).hexdigest()


def open_or_resume(console):
    console.press("a", 45)


def to_library(console):
    # Level select is second from the bottom of the pause menu in every
    # version: the third of four items, or the second of three.
    console.press("start", 35)
    console.press("up", 18)
    console.press("up", 18)
    console.press("a", 35)


def menu_checks(console, boards):
    console.artwork(draw_screens.title(), 144)
    console.picture("title")
    title = console.image().tobytes()
    console.press("start", 45)
    library = console.image().tobytes()
    require(library != title, "START did not open the library")
    console.artwork(draw_screens.library(0))
    console.label(1, 12, "001", large=True)
    console.label(9, 12, "UNPLAYED")
    console.label(9, 13, "000/128 WON")
    console.picture("library")
    console.press("select", 35)
    guide = console.image().tobytes()
    require(guide not in (title, library), "Guide was not displayed")
    # The v2 guide varies with tile style. Check the original release against
    # its retained, controller-captured guide instead of regenerated v2 art.
    with Image.open(ROOT / "verification/guide.png") as original_guide:
        require(console.image().tobytes() == original_guide.convert("RGB").tobytes(),
                "Original release guide differs from its verified framebuffer")
    console.picture("guide")
    console.press("b", 35)
    require(console.image().tobytes() == library, "Guide did not return to library")

    console.press("down", 20)
    console.artwork(draw_screens.library(1))
    console.label(1, 12, "033", large=True)
    open_or_resume(console)
    console.board(boards[32], "Library Down opened the next book")
    console.press("start", 35)
    console.artwork(draw_screens.pause(), 30)
    console.picture("pause")
    console.press("up", 20)  # Wrap from Resume to Guide.
    guide_selected = console.image().tobytes()
    console.press("a", 35)
    require(console.image().tobytes() == guide, "Pause guide did not open")
    console.press("b", 35)
    require(console.image().tobytes() == guide_selected, "Guide did not return to pause")
    console.press("start", 45)
    console.board(boards[32], "Resumed the paused board")
    to_library(console)
    console.press("up", 20)
    require(console.image().tobytes() == library, "Failed to return to first book")
    console.press("left", 20)
    open_or_resume(console)
    console.board(boards[127], "Library Left wrapped to 128")
    to_library(console)
    console.press("right", 20)
    require(console.image().tobytes() == library, "Library Right did not wrap to level 1")
    open_or_resume(console)
    console.board(boards[0], "Opened level 1")
    console.picture("board")


def run_campaign(console, boards):
    menu_checks(console, boards)
    stored = basic_controls(console, boards[0])
    console.press("start", 35)
    console.label(9, 12, "IN PROGRESS")
    open_or_resume(console)
    console.board(stored, "Cold boot resumed the committed first move")
    # Keep two puzzles in progress and verify that switching books restores
    # each board separately, including its saved cursor.
    to_library(console)
    console.press("down", 20)
    open_or_resume(console)
    other = boards[32].copy()
    other_cell = other.index(0)
    console.cursor = other_cell
    other[other_cell] = unique_solution(other)[other_cell]
    console.enter(other_cell, other[other_cell])
    to_library(console)
    console.press("up", 20)
    open_or_resume(console)
    console.board(stored, "First level retained its edit while another book was played")
    to_library(console)
    console.press("down", 20)
    open_or_resume(console)
    console.board(other, "Second book retained its independent edit")
    console.press("b")
    console.board(boards[32], "Restored second-book cursor erased the correct entry")
    to_library(console)
    console.press("up", 20)
    open_or_resume(console)
    console.cursor = boards[0].index(0)
    for level, givens in enumerate(boards):
        if level:
            console.cursor = givens.index(0)
            console.board(givens, f"Level {level+1} opening board")
        current = stored.copy() if level == 0 else givens.copy()
        solve_level(console, level, givens, current)
        console.artwork(draw_screens.win())
        console.label(2, 12, f"{level+1:03d}", large=True)
        console.label(10, 12, f"{level+1:03d}/128")
        if level in (0, 127):
            console.picture("solved" if level == 0 else "all-cleared")
        if (level+1) % 16 == 0:
            print(f"Completed {level+1} of 128 puzzles through the gamepad", flush=True)
        console.press("a", 45)
    end_library = console.image().tobytes()
    console.artwork(draw_screens.library(3))
    console.label(1, 12, "128", large=True)
    console.label(9, 12, "SOLVED")
    console.label(9, 13, "128/128 WON")
    console.picture("final-library")
    console.stop()
    ram = console.rom.with_suffix(console.rom.suffix + ".ram").read_bytes()
    require(ram[0x1fc0:0x1fc4] == b"PS\x7f\x80", "The last level bookmark did not persist")
    for level in range(128):
        check_record(ram, level, 1, [0] * 81)
    console.boot()
    console.press("start", 45)
    require(console.image().tobytes() == end_library, "Cold boot failed to restore the completed library")
    open_or_resume(console)
    console.board(boards[127], "Replay completed level 128 after cold boot")
    replay = boards[127].copy()
    first = replay.index(0)
    console.cursor = first
    replay[first] = unique_solution(replay)[first]
    console.enter(first, replay[first])
    to_library(console)
    console.label(9, 12, "REPLAY")
    console.label(9, 13, "128/128 WON")
    open_or_resume(console)
    console.board(replay, "Replay resumed after revisiting the library")
    solve_level(console, 127, boards[127], replay)
    console.label(10, 12, "128/128")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=ROOT / "verification")
    args = parser.parse_args()
    boards = shipped_boards()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-playtest-") as directory:
        copy = Path(directory) / args.rom.name
        shutil.copyfile(args.rom, copy)
        digest = verify_rom_header(copy)
        captures = Path(directory) / "captures"
        captures.mkdir()
        console = Console(copy, captures)
        try:
            run_campaign(console, boards)
        except Exception:
            if console.gb is not None:
                console.picture("failure")
                shutil.copyfile(captures / "failure.png", args.output / "failure.png")
            raise
        finally:
            console.stop()
        screenshots = {}
        for capture in sorted(captures.glob("*.png")):
            screenshots[capture.name] = hashlib.sha256(capture.read_bytes()).hexdigest()
            shutil.copyfile(capture, args.output / capture.name)
    report = {
        "rom": args.rom.name,
        "sha256": digest,
        "emulator": f"PyBoy {version('pyboy')}",
        "resolution": [160, 144],
        "framebuffer_sha256": screenshots,
        "opening_boards_checked_against_packed_givens": 128,
        "colors_checked_against_distinct_swatch_colors": 9,
        "levels_solved_with_handheld_buttons": 128,
        "button_presses": console.keys,
        "sram_cleared_records_verified_after_completion": 128,
        "cold_boot_checks": ["in-progress placement", "last level", "completed library", "replay"],
        "interaction_checks": ["title", "library wrap", "book jump", "guide", "pause",
                               "clue lock", "picker", "cancel", "place", "erase",
                               "row duplicate", "column duplicate", "box duplicate", "next level",
                               "independent progress in two books", "replay does not increase the total"],
    }
    (args.output / "playtest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
