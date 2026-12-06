#!/usr/bin/env python3
"""Check Prism Sudoku display settings using controller input and native LCD frames."""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image

from make_board_art import DIGITS, MOTIFS, WORD_FONT, cursor_pixel
from playtest import sane_opening, ROOT, require, shipped_boards, steps, to_library, unique_solution, verify_rom_header
from playtest_v2 import Player, record, stopwatch


MODES = ("Original", "Deuteranopia", "Protanopia", "Tritanopia", "Grayscale")
WORDS = (
    ("SUN", "TAN", "OAT", "PEA", "SEA", "ICE", "SKY", "FIG", "ASH"),
    ("OAK", "SUN", "OAT", "PEA", "SEA", "ICE", "SKY", "FIG", "ASH"),
    ("RED", "TAN", "OAT", "IVY", "PEA", "ICE", "ASH", "FIG", "LIP"),
)


def change_display(p, old, new):
    """Start and finish on the Play row of Game Setup."""
    # The first four rows are the same on v2.2 and builds with a Difficulty row.
    for _ in range(3):
        p.menu("down")
    p.label(8, 13, MODES[old].upper())
    for key in steps(old, new, len(MODES), "left", "right"):
        p.menu(key)
    p.label(8, 13, MODES[new].upper())
    for _ in range(3):
        p.menu("up")


def toggle_tiles(p):
    p.menu("down")
    p.menu("right")
    p.menu("up")


def open_first(p, board):
    p.menu("a")
    p.open_level(board)


def back_to_setup(p):
    to_library(p)
    p.menu("b")


def original_frames(oldrom, temp, board):
    copy = temp / "original-v2.gbc"
    shutil.copyfile(oldrom, copy)
    old = Player(copy, temp)
    try:
        old.menu("start")
        old.menu("a")
        frames = {}
        for colors in (False, True):
            if colors:
                toggle_tiles(old)
            open_first(old, board)
            frames[colors] = old.image().tobytes()
            back_to_setup(old)
        return frames
    finally:
        old.stop()


def points(rows, left, top):
    return {(left+x, top+y) for y, row in enumerate(rows) for x, bit in enumerate(row) if bit == "#"}


def read_word(pixels, left, top, ink):
    """Decode actual LCD lettering, splitting at the blank columns between glyphs."""
    occupied = {(x, y) for x in range(1, 13) for y in range(2, 13)
                if pixels[left+x, top+y] == ink}
    line_tops = (2, 8) if any(y == 2 for x, y in occupied) else (5,)
    glyphs = {tuple(rows): ch for ch, rows in WORD_FONT.items()}
    consumed = set()
    letters = []
    for line_top in line_tops:
        columns = sorted({x for x, y in occupied if line_top <= y < line_top+5})
        while columns:
            start = end = columns.pop(0)
            while columns and columns[0] == end + 1:
                end = columns.pop(0)
            rows = tuple("".join("#" if (x, y) in occupied else "." for x in range(start, end+1))
                         for y in range(line_top, line_top+5))
            letters.append(glyphs.get(rows, "?"))
            consumed |= points(rows, start, line_top)
    require(consumed == occupied, f"Stray ink outside a word at ({left}, {top})")
    return "".join(letters)


def symbol_pixels(value, rail):
    # An independent nearest-neighbor expansion of the original nine symbols.
    motif = MOTIFS[value]
    rows = ["".join(motif[(2*y+1)*7//18][(2*x+1)*5//18] for x in range(9)) for y in range(9)]
    return points(rows, 5 if rail else 3, 3)


def board_ink(image):
    return min(rgb for count, rgb in image.getcolors(160*144))


def check_tile(image, at, value, style, mode, rail=False, selected=False):
    left, top = at
    ink = board_ink(image)
    pixels = image.load()
    if style == "WORDS":
        expected = WORDS[mode-1][value-1]
        actual = read_word(pixels, left, top, ink)
        require(actual == expected, f"{MODES[mode]} piece {value} at {at} reads {actual!r}, expected {expected!r}")
        return
    if style == "NUMBERS":
        original = points(DIGITS[value], 7 if rail else 5, 4)
    else:
        original = symbol_pixels(value, rail)
    # This checks the entire ink area, including space that should stay clear.
    # The preserved letter/symbol foreground also proves the cursor never
    # erases the edge of a glyph, even in the selected picker row.
    for dx, dy in original:
        require(pixels[left+dx, top+dy] == ink, f"{MODES[mode]} {style} piece {value} clipped at {at} + ({dx},{dy})")
    for dy in range(3, 13):
        for dx in (range(4, 14) if rail else range(3, 13)):
            if selected and cursor_pixel(dx, dy) is not None:
                continue
            should_be_ink = (dx,dy) in original
            require((pixels[left+dx, top+dy] == ink) == should_be_ink,
                    f"{MODES[mode]} {style} piece {value} has unexpected pixels at {at} + ({dx},{dy})")


def grayscale(image, screen):
    require(all(r == g == b for _, (r, g, b) in image.getcolors(160 * 144)), f"{screen} has a colored pixel")


def relative_luminance(rgb):
    normalized = [channel / 255 for channel in rgb]
    red, green, blue = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
                        for v in normalized]
    return 0.2126 * red + 0.7152 * green + 0.0722 * blue


def check_board_labels(image, board, style, mode):
    for value in range(1, 10):
        check_tile(image, (144, (value-1)*16), value, style, mode, rail=True)
    for cell, value in enumerate(board):
        if value:
            row, col = divmod(cell, 9)
            check_tile(image, (col*16, row*16), value, style, mode)
    ink = relative_luminance(board_ink(image))
    for row in range(9):
        fill = relative_luminance(image.getpixel((159, row*16+7)))
        require((fill + 0.05) / (ink + 0.05) >= 4.5, f"{MODES[mode]} swatch {row+1} has low contrast")


def check_selected_label(image, cell, value, style, mode):
    row, col = divmod(cell, 9)
    check_tile(image, (col*16, row*16), value, style, mode, selected=True)
    check_tile(image, (144, (value-1)*16), value, style, mode, rail=True, selected=True)


def current_pick(p, cell, style, mode):
    # Sane opens the picker on a piece that fits, so read where it starts.
    for value in range(1, 10):
        try:
            check_selected_label(p.image(), cell, value, style, mode)
        except AssertionError:
            continue
        return value
    require(False, f"{MODES[mode]} {style} picker shows no piece")


def check_picker(p, board, style, mode):
    first = board.index(0)
    # Choose an empty square on both section dividers, the least available
    # space on the grid. Cycle through all nine pieces with the picker open.
    cell = next(i for i, v in enumerate(board) if not v and i // 9 % 3 == 2 and i % 3 == 2)
    p.move(cell)
    p.press("a")
    start = current_pick(p, cell, style, mode)
    for step in range(9):
        check_selected_label(p.image(), cell, (start - 1 + step) % 9 + 1, style, mode)
        p.press("right")
    p.press("b")
    p.move(first)


def check_piece_input(p, board, style, mode):
    """Place a correctly labeled piece, clear it, and reject a duplicate."""
    cell = board.index(0)
    row, col = divmod(cell, 9)
    x, y = col*16, row*16
    target = (x, y, x+16, y+16)
    blank = p.image().crop(target).tobytes()
    answer = unique_solution(board)[cell]
    p.press("a")
    for key in steps(current_pick(p, cell, style, mode)-1, answer-1, 9, "left", "right"):
        p.press(key)
    p.press("a")
    p.press("right")  # Inspect the player indicator with the cursor on a neighbor.
    image = p.image()
    check_tile(image, (x, y), answer, style, mode)
    p.press("left")
    p.press("b")
    require(p.image().crop(target).tobytes() == blank, f"{style} erase did not restore the blank")

    invalid = next(value for value in board[row*9:row*9+9] if value)
    p.press("a")
    for key in steps(current_pick(p, cell, style, mode)-1, invalid-1, 9, "left", "right"):
        p.press(key)
    preview = p.image().crop(target).tobytes()
    p.press("a")
    require(p.image().crop(target).tobytes() != preview, "Duplicate did not show conflict feedback")
    p.wait()
    p.press("b")
    require(p.image().crop(target).tobytes() == blank, f"Rejected move changed the {style} board")


def check_timed_solve(p, board):
    # Starting in Classic / Grayscale, switch only Game to Time Attack.
    p.menu("down")
    p.menu("down")
    p.menu("right")
    p.menu("up")
    p.menu("up")
    p.menu("a")
    p.label(9, 13, "SYMBOLS")
    p.open_level(board)
    before = stopwatch(p)
    p.wait(180)
    require(stopwatch(p) - before == 3, "Three seconds did not elapse on the grayscale clock")
    grayscale(p.image(), "Time Attack clock")
    p.press("a")
    grayscale(p.image(), "Time Attack picker")
    p.press("b")
    p.menu("start")
    grayscale(p.image(), "Time Attack pause")
    p.menu("start")

    solution = unique_solution(board)
    prev, grid = 1, list(board)
    for cell, value in enumerate(board):
        if value:
            continue
        p.move(cell)
        p.press("a")
        start = sane_opening(grid, cell, prev)
        for key in steps(start-1, solution[cell]-1, 9, "left", "right"):
            p.press(key)
        p.press("a")
        prev = grid[cell] = solution[cell]
    p.wait()
    p.label(2, 3, "NEW BEST TIME")
    grayscale(p.image(), "Time Attack finish")
    data = p.snapshot()
    flags, numbered, seconds, points = record(data, 0)
    require(flags == 0 and numbered == 0 and seconds and points, "Time Attack result did not reach this profile")
    return seconds, points


def check_profile_settings(p, board, seconds, points):
    p.stop()
    p.boot()
    grayscale(p.image(), "Returning player's title")
    p.menu("start")
    grayscale(p.image(), "Returning player's profile list")
    p.menu("a")
    p.label(8, 9, "SYMBOLS")
    p.label(8, 11, "TIME ATTACK")
    p.label(8, 13, "GRAYSCALE")
    p.label(15, 5, str(points))
    p.menu("b")
    p.menu("down")
    p.menu("a")
    p.menu("start")  # Save a new player in slot 2.
    p.label(8, 13, "ORIGINAL")
    p.label(8, 9, "NUMBERS")
    change_display(p, 0, 2)
    p.label(8, 9, "NUMBERS")
    toggle_tiles(p)
    p.returning()
    p.menu("a")
    p.label(8, 13, "PROTANOPIA")
    p.label(8, 9, "WORDS")
    p.menu("b")
    p.menu("up")
    p.menu("a")
    p.label(8, 13, "GRAYSCALE")
    # Grayscale was entered from Numbers, but its win belongs to the
    # non-numbered record. Both data sets must be visible after switching back.
    change_display(p, 4, 1)
    p.label(8, 9, "NUMBERS")
    p.label(15, 5, str(points))
    p.menu("start")
    p.label(9, 13, "NUMBERS")
    p.label(9, 12, "--:--")
    p.menu("b")
    toggle_tiles(p)
    p.menu("start")
    p.label(9, 13, "WORDS")
    p.label(9, 12, f"{seconds//60:02}:{seconds%60:02}")
    p.open_level(board)
    p.press("a")
    start = current_pick(p, board.index(0), "WORDS", 1)
    p.press("right")
    check_selected_label(p.image(), board.index(0), start % 9 + 1, "WORDS", 1)


def open_with_guide(p, board, rule, style):
    p.menu("start")
    p.label(9, 10, style)
    p.menu("select")
    p.label(1, 3, rule)
    p.menu("b")
    p.open_level(board)


def check_grayscale_preference(p, board):
    # Enter gray from Words, attempt each style-changing key, then switch out
    # to verify the underlying profile preference survived. Repeat from Numbers.
    require(len({frozenset(symbol_pixels(n, False)) for n in range(1, 10)}) == 9,
            "Grayscale requires nine distinct symbols")
    result = None
    for prior in ("WORDS", "NUMBERS"):
        p.label(8, 9, prior)
        change_display(p, 3, 4)
        grayscale(p.image(), "Grayscale setup")
        p.menu("down")
        for key in ("a", "left", "right"):
            p.menu(key)
            p.label(8, 9, "SYMBOLS")
        p.menu("up")
        open_with_guide(p, board, "USE NINE SYMBOLS", "SYMBOLS")
        image = p.image()
        grayscale(image, "Grayscale board")
        if result is None:
            result = image.tobytes()
            p.picture("grayscale")
        else:
            require(result == image.tobytes(), "Grayscale rendering changes with underlying tile preference")
        check_board_labels(image, board, "SYMBOLS", 4)
        check_picker(p, board, "SYMBOLS", 4)
        check_piece_input(p, board, "SYMBOLS", 4)
        back_to_setup(p)
        if prior == "WORDS":
            change_display(p, 4, 3)
            p.label(8, 9, prior)
            toggle_tiles(p)


def unmarked(image, cursor):
    """The board's pixels apart from the two cursor arrows in the gutters.

    v3 adds sprite arrows at the right and bottom edges of the board; an
    empty cursor cell has no piece markers, so the rest must match v2."""
    if isinstance(image, bytes):
        image = Image.frombytes("RGB", (160, 144), image)
    image = image.copy()
    row, col = divmod(cursor, 9)
    for x in range(141, 144):
        for y in range(row * 16, row * 16 + 16):
            image.putpixel((x, y), (0, 0, 0))
    for x in range(col * 16, col * 16 + 16):
        for y in range(141, 144):
            image.putpixel((x, y), (0, 0, 0))
    return image.tobytes()


def run(p, board, old_frames):
    p.menu("start")
    p.menu("a")
    for simple in (False, True):
        if simple:
            toggle_tiles(p)
        open_first(p, board)
        require(unmarked(p.image(), board.index(0)) == unmarked(old_frames[simple], board.index(0)),
                "Original board differs from the v2 ROM")
        back_to_setup(p)

    fills_by_mode = []
    for mode in (1, 2, 3):
        change_display(p, mode-1, mode)
        for style in ("NUMBERS", "WORDS"):
            toggle_tiles(p)
            p.label(8, 9, style)
            rule = "USE NINE WORDS" if style == "WORDS" else "PLACE DIGITS 1-9"
            open_with_guide(p, board, rule, style)
            image = p.image()
            check_board_labels(image, board, style, mode)
            if style == "WORDS":
                p.picture(MODES[mode].lower())
                fills_by_mode.append(tuple(image.getpixel((159, row*16+7)) for row in range(9)))
            elif mode == 1:
                p.picture("numbers")
            check_picker(p, board, style, mode)
            check_piece_input(p, board, style, mode)
            back_to_setup(p)
    require(len(set(fills_by_mode)) == 3, "Two colour-vision presets have identical swatches")
    check_grayscale_preference(p, board)
    seconds, points = check_timed_solve(p, board)
    check_profile_settings(p, board, seconds, points)
    return {
        "v2_original_board_pixel_match": ["numbered", "colors"],
        "words_verified_on_board_and_picker": {MODES[i]: list(WORDS[i-1]) for i in (1, 2, 3)},
        "numbers_verified_on_board_and_picker": list(range(1, 10)),
        "clues_checked_per_mode_and_style": sum(bool(v) for v in board),
        "grayscale_fixed_symbols_for_both_profile_preferences": True,
        "grayscale_place_erase_and_duplicate_rejection": True,
        "grayscale_time_attack": {"best_seconds": seconds, "high_score": points},
        "settings_survived_cold_boot_and_profile_switch": True,
        "symbols_and_words_share_the_non_numbered_record": True,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--v2", type=Path, default=ROOT/"PrismSudoku/build/Prism-Sudoku-v2.gbc")
    parser.add_argument("--output", type=Path, default=ROOT/"verification/accessibility")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    board = shipped_boards()[0]
    require(set(board) == set(range(10)), "Puzzle must display each value")
    with TemporaryDirectory(prefix="prism-accessibility-") as temp:
        directory = Path(temp)
        frames = original_frames(args.v2, directory, board)
        copy = directory / "candidate.gbc"
        shutil.copyfile(args.rom, copy)
        p = Player(copy, args.output)
        try:
            report = run(p, board, frames)
        finally:
            p.stop()
    report.update(rom=args.rom.name, sha256=verify_rom_header(args.rom), result="passed")
    output = json.dumps(report, indent=2)
    (args.output/"playtest.json").write_text(output+"\n")
    print(output)


if __name__ == "__main__":
    main()
