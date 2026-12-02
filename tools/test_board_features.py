#!/usr/bin/env python3
"""Check pencil marks, Sane undo and Restart on a fresh copy of the ROM.

Notes are read from the framebuffer: each digit is a small pip placed like a
phone keypad inside the cell. The test also confirms that notes survive an
Insane challenge and that Restart clears a Classic grid on the cartridge.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import SHELF, Console, level_name, require, shipped_boards, steps, unique_solution, verify_rom_header
from test_difficulty import DifficultyPlayer, expect_grid, fill, has_label, pick_challenge, winning_drop

# Centers of the 3x3 pips at cell pixels 1-3, 5-7 and 9-11.
PIP = (2, 6, 10)


def has_note(p, cell, digit):
    row, col = divmod(cell, 9)
    pixels = p.image().load()
    x, y = col * 16 + PIP[(digit - 1) % 3], row * 16 + PIP[(digit - 1) // 3]
    pip = pixels[x, y]
    # The gap between the first two pips is always bare cell background.
    if pip == pixels[col * 16 + 4, row * 16 + 4]:
        return False
    square = {pixels[x + dx, y + dy] for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
    require(square == {pip}, f"Note {digit} in cell {cell} is not a solid 3x3 pip")
    return True


def notes(p, cell):
    return {digit for digit in (1, 2, 3, 4, 6, 7, 8, 9) if has_note(p, cell, digit)}


def shows_level(p, level):
    try:
        p.label(1, 12, level_name(level), large=True)
    except AssertionError:
        return False
    return True


def toggle(p, cell, digits):
    """Pick on an empty cell without notes, choose the first digit, then
    Select each digit in turn. The picker stays open between notes."""
    p.move(cell)
    p.press("a")
    Console.select_digit(p, digits[0])
    current = digits[0]
    for digit in digits:
        for name in steps(current - 1, digit - 1, 9, "left", "right"):
            p.press(name)
        current = digit
        p.press("select")
    p.press("b")
    return current


def away(p, cell, board):
    """Park the cursor on a clue so it covers none of the noted cells."""
    p.move(next(i for i, given in enumerate(board) if given and i // 9 != cell // 9))


def exercise(p):
    board = shipped_boards()[0]
    answer = list(unique_solution(board))
    target = board.index(0)
    row = [i for i in range(target // 9 * 9, target // 9 * 9 + 9) if not board[i] and i != target]
    peer = next(i for i in row if answer[i] not in (5, answer[target]))
    digit = answer[peer]
    other = next(d for d in (1, 2, 3, 4, 6, 7, 8, 9) if d not in (digit, answer[target]))

    p.menu("start")
    p.menu("a")
    # Records list puzzles cleared and Time Attack bests for a new profile.
    p.menu("select")
    p.label(15, 7, "0")
    p.label(13, 11, "000")
    p.label(16, 11, "/160")
    p.label(16, 13, "000")
    p.picture("records")
    p.menu("b")
    p.menu("start")

    # A new profile opens on Starter S01. Start in the library jumps to
    # another, uncleared puzzle on any shelf.
    p.label(1, 12, "S01", large=True)
    p.menu("start")
    random_level = next(n for n in SHELF[1:] if shows_level(p, n))
    shelf = SHELF.index(random_level)
    # Walk back to Dawn 001, the second shelf, without passing the daily page.
    if shelf < 32:
        p.menu("down")
    for _ in range(shelf // 32 - 1):
        p.menu("up")
    for _ in range(shelf % 32):
        p.menu("left")
    p.label(1, 12, "001", large=True)
    p.open_level(board)

    # Two notes appear as pips in their keypad positions.
    choice = toggle(p, target, [digit, other])
    away(p, target, board)
    require(notes(p, target) == {digit, other}, f"Expected notes {digit},{other}; saw {notes(p, target)}")
    p.picture("notes")

    # Placing a piece removes that piece's notes from the row.
    p.move(peer)
    p.press("a")
    Console.select_digit(p, digit)
    p.press("a")
    placed = board.copy()
    placed[peer] = digit
    expect_grid(p, placed)
    away(p, target, board)
    require(notes(p, target) == {other}, f"Placing {digit} left notes {notes(p, target)}")

    # Select undoes the placement; an empty history changes nothing.
    p.press("select")
    expect_grid(p, board)
    p.cursor = peer
    p.press("select")
    p.wait(20)
    expect_grid(p, board)

    # Placing a piece on a noted cell clears its notes, also after erasing.
    p.move(target)
    p.press("a")
    for name in steps(digit - 1, answer[target] - 1, 9, "left", "right"):
        p.press(name)
    p.press("a")
    placed = board.copy()
    placed[target] = answer[target]
    expect_grid(p, placed)
    p.press("b")
    away(p, target, board)
    require(not notes(p, target), "Erasing a placed piece brought its notes back")

    # Restart asks twice, clears pieces and notes, and saves the empty grid.
    toggle(p, target, [other])
    p.move(peer)
    p.press("a")
    Console.select_digit(p, digit)
    p.press("a")
    # Sane Classic lists Check, Next step and Fill notes before Restart.
    p.menu("start")
    for _ in range(4):
        p.menu("down")
    p.menu("a")
    p.label(1, 17, "A AGAIN TO RESTART")
    p.picture("restart-confirm")
    p.menu("a")
    expect_grid(p, board)
    away(p, target, board)
    require(not notes(p, target), "Restart kept a note")
    p.returning()
    p.menu("a")
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)

    # Insane: notes on the board survive a Block Run win. One unfinished box
    # asks for one line.
    p.menu("start")
    for _ in range(5):
        p.menu("down")
    p.menu("a")
    p.menu("b")
    for _ in range(4):
        p.menu("down")
    p.menu("right")
    p.label(8, 15, "INSANE")
    for _ in range(4):
        p.menu("up")
    p.menu("start")
    p.open_level(board)
    box = [i for i in range(81) if i // 27 == target // 27 and i % 9 // 3 == target % 9 // 3]
    first, second = [i for i in box if i != target and not board[i]][:2]
    wrong = answer.copy()
    wrong[first], wrong[second] = wrong[second], wrong[first]
    wrong[target] = 0
    fill(p, board, wrong)
    toggle(p, target, [other, 9 if other != 9 else 1])
    kept = {other, 9 if other != 9 else 1}
    away(p, target, board)
    require(notes(p, target) == kept, "Insane notes did not appear")
    pick_challenge(p, "LINE GOAL")
    p.menu("a")
    winning_drop(p, lines=1, score=105)
    p.wait(30)
    require(notes(p, target) == kept, f"Notes after a challenge win: {notes(p, target)}")
    p.picture("notes-after-challenge")
    return {"random_puzzle_from_level_1": random_level, "notes_shown": sorted([digit, other]), "placement_cleared_peer_note": digit,
            "undo_restored_empty_cell": True, "erase_kept_notes_cleared": True,
            "restart_cleared_saved_grid": True, "notes_survived_block_run": sorted(kept)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/board")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-board-") as temp:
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
