#!/usr/bin/env python3
"""Verify the board-feel release on a fresh copy of the supplied ROM.

Covers sprite markers on matching pieces and the cursor arrows, Fill notes
in the Sane and Insane pause menus, 3x3 note pips, and the short glow when a
row, column or box is finished. All checks read native LCD pixels.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import Console, require, shipped_boards, unique_solution, verify_rom_header
from test_difficulty import DifficultyPlayer, confirm_solo_from_setting, expect_grid, has_label

PIP = (2, 6, 10)


def white(p):
    # The row arrow's widest row is solid marker white.
    row = p.cursor // 9
    return p.image().getpixel((143, row * 16 + 7))


def arrows(p):
    row, col = divmod(p.cursor, 9)
    pixels = p.image().load()
    shade = pixels[143, row * 16 + 7]
    require(sum(shade) > 600, f"No row arrow beside row {row + 1}")
    require(pixels[col * 16 + 7, 141] == shade and pixels[col * 16 + 7, 143] == shade,
            f"No column arrow under column {col + 1}")
    others = [r for r in range(9) if r != row and pixels[143, r * 16 + 7] == shade]
    require(not others, f"Row arrows also on rows {others}")


def marked(p):
    pixels = p.image().load()
    shade = white(p)
    return {i for i in range(81) if pixels[i % 9 * 16 + 2, i // 9 * 16 + 12] == shade}


def read_notes(p, cell):
    row, col = divmod(cell, 9)
    pixels = p.image().load()
    background = pixels[col * 16 + 4, row * 16 + 4]
    found = set()
    for digit in range(1, 10):
        x, y = col * 16 + PIP[(digit - 1) % 3], row * 16 + PIP[(digit - 1) // 3]
        if pixels[x, y] == background:
            continue
        square = {pixels[x + dx, y + dy] for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
        require(len(square) == 1, f"Note {digit} in cell {cell} is not a solid 3x3 pip")
        found.add(digit)
    return found


def candidates(grid, cell):
    row, col = divmod(cell, 9)
    box = row // 3 * 27 + col // 3 * 3
    peers = {grid[row * 9 + k] for k in range(9)} | {grid[k * 9 + col] for k in range(9)}
    peers |= {grid[box + k // 3 * 9 + k % 3] for k in range(9)}
    return set(range(1, 10)) - peers


def markers(p, board):
    # On a given, every copy of that piece carries a corner tab.
    first_given = next(i for i in range(81) if board[i])
    p.move(first_given)
    p.wait(4)
    arrows(p)
    digit = board[first_given]
    require(marked(p) == {i for i in range(81) if board[i] == digit},
            f"Markers {sorted(marked(p))} do not match the {digit}s")
    p.picture("markers")
    # While picking on an empty cell, the piece being chosen is marked.
    blank = board.index(0)
    p.move(blank)
    arrows(p)
    require(not marked(p), "An empty cursor cell marked pieces")
    p.press("a")
    Console.select_digit(p, 4)
    p.wait(4)
    require(marked(p) == {i for i in range(81) if board[i] == 4}, "Picker did not mark the chosen piece")
    p.picture("markers-picking")
    p.press("b")


def fill_notes(p, board, downs, top):
    p.menu("start")
    p.label(4, top + downs * 2, "FILL NOTES")
    for _ in range(downs):
        p.menu("down")
    p.gb.button("a", 3)
    # Drawing a full set of notes takes most of a second; wait for the board.
    for _ in range(30):
        p.gb.tick(4, True)
        try:
            expect_grid(p, board)
            break
        except AssertionError:
            pass
    expect_grid(p, board)
    # The cursor frame covers the corner pips, so read every other blank.
    for cell in range(81):
        if not board[cell] and cell != p.cursor:
            expected = candidates(board, cell)
            require(read_notes(p, cell) == expected,
                    f"Cell {cell} noted {sorted(read_notes(p, cell))}, expected {sorted(expected)}")
    p.picture("fill-notes")


def glow(p, board):
    answer = list(unique_solution(board))
    row = next(r for r in range(9) if sum(1 for k in range(9) if not board[r * 9 + k]) >= 2)
    blanks = [row * 9 + k for k in range(9) if not board[row * 9 + k]]
    grid = board.copy()
    for cell in blanks:
        p.move(cell)
        p.press("a")
        Console.select_digit(p, answer[cell])
        if cell != blanks[-1]:
            p.press("a")
            grid[cell] = answer[cell]
    # Place the last piece and watch the row light up, then settle.
    p.gb.button("a", 3)
    p.gb.tick(10, True)
    grid[blanks[-1]] = answer[blanks[-1]]
    pixels = p.image().load()
    faces = {pixels[k * 16 + 6, row * 16 + 2] for k in range(9)}
    require(len(faces) == 1 and sum(faces.pop()) > 700, f"Row {row + 1} did not glow")
    other = next(r for r in range(9) if r != row)
    require(len({pixels[k * 16 + 6, other * 16 + 2] for k in range(9)}) > 1, "Glow spread to another row")
    p.picture("glow")
    p.wait(30)
    expect_grid(p, grid)
    pixels = p.image().load()
    require(len({pixels[k * 16 + 6, row * 16 + 2] for k in range(9)}) > 1, "Glow did not fade")
    return row


def erase_during_glow(p, board):
    # Erase the finishing piece and pencil a note in its cell while the row
    # still glows. The note must survive the glow ending.
    answer = list(unique_solution(board))
    row = next(r for r in range(9) if sum(1 for k in range(9) if not board[r * 9 + k]) >= 2)
    blanks = [row * 9 + k for k in range(9) if not board[row * 9 + k]]
    grid = board.copy()
    for cell in blanks:
        p.move(cell)
        p.press("a")
        Console.select_digit(p, answer[cell])
        if cell != blanks[-1]:
            p.press("a")
            grid[cell] = answer[cell]
    # Placing the piece lights the row; B lands about six frames later.
    p.gb.button("a", 3)
    p.gb.tick(6, True)
    p.gb.button("b", 3)
    p.gb.tick(4, True)
    for button in ("a", "select", "b"):
        p.press(button)
    p.wait(30)
    expect_grid(p, grid)
    # The cursor frame covers corner pips, so step off the cell first.
    p.move(next(i for i in range(81) if board[i]))
    notes = read_notes(p, blanks[-1])
    require(len(notes) == 1, f"Cell {blanks[-1]} shows notes {sorted(notes)} after the glow ended")
    p.picture("note-after-glow")


def exercise(p):
    board = shipped_boards()[0]
    p.menu("start")
    p.menu("a")
    setup = p.checkpoint()
    p.menu("start")
    p.open_level(board)
    markers(p, board)
    clean, clean_cursor = p.checkpoint(), p.cursor
    # Sane Classic: Resume, Check, Next step, Fill notes on rows 3, 5, 7, 9.
    fill_notes(p, board, 3, 3)
    p.menu("start")
    for row, item in zip(range(3, 16, 2), ("RESUME", "CHECK", "NEXT STEP", "FILL NOTES",
                                           "RESTART", "LEVEL SELECT", "HOW TO PLAY")):
        p.label(4, row, item)
    p.picture("pause-sane")
    p.menu("b")
    # The picker previews pieces only on cells without notes.
    p.restore_checkpoint(clean)
    row = glow(p, board)
    p.restore_checkpoint(clean)
    p.cursor = clean_cursor
    erase_during_glow(p, board)

    # Insane Classic: Resume, Fill notes, Restart, Level select, How to play.
    p.restore_checkpoint(setup)
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    p.open_level(board)
    fill_notes(p, board, 1, 5)
    p.menu("start")
    for row_y, item in zip(range(5, 14, 2), ("RESUME", "FILL NOTES", "RESTART", "LEVEL SELECT", "HOW TO PLAY")):
        p.label(4, row_y, item)
    require(not has_label(p, 4, 15, "HOW TO PLAY"), "Insane pause drew a stale item")
    p.picture("pause-insane")
    p.menu("b")
    return {"glow_row": row + 1, "keys": p.keys}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/feel")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-feel-") as temp:
        rom = Path(temp) / args.rom.name
        shutil.copyfile(args.rom, rom)
        player = DifficultyPlayer(rom, args.output)
        try:
            report = exercise(player)
        except AssertionError:
            player.picture("failure")
            raise
        finally:
            player.stop()
    report.update(rom=args.rom.name, sha256=verify_rom_header(args.rom), result="passed")
    (args.output / "playtest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
