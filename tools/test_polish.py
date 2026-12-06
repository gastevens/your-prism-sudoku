#!/usr/bin/env python3
"""Verify the polish release on a fresh copy of the supplied Game Boy Color ROM.

Covers the Insane clock per book, Check and Next step in the Sane pause menu,
and practice rounds of the minigames from the Records page.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import Console, require, shipped_boards, unique_solution, verify_rom_header
from test_difficulty import DifficultyPlayer, confirm_solo_from_setting, expect_grid, has_label, ski_course


def units():
    rows = [[r * 9 + k for k in range(9)] for r in range(9)]
    cols = [[k * 9 + c for k in range(9)] for c in range(9)]
    boxes = [[(b // 3) * 27 + (b % 3) * 3 + (k // 3) * 9 + k % 3 for k in range(9)] for b in range(9)]
    return rows + cols + boxes


def next_step(givens, cells, answer):
    """Mirror the cartridge: naked single, then hidden single, then fewest choices."""
    used = [0] * 27
    for i, value in enumerate(cells):
        if value and value == answer[i]:
            bit = 1 << (value - 1)
            r, c = divmod(i, 9)
            used[r] |= bit
            used[9 + c] |= bit
            used[18 + r // 3 * 3 + c // 3] |= bit
    cand = [0] * 81
    for i in range(81):
        r, c = divmod(i, 9)
        if not givens[i] and cells[i] != answer[i]:
            cand[i] = ~(used[r] | used[9 + c] | used[18 + r // 3 * 3 + c // 3]) & 0x1ff
    for i in range(81):
        if not cells[i] and bin(cand[i]).count("1") == 1:
            return i
    for unit in units():
        for digit in range(9):
            hits = [cell for cell in unit if cand[cell] >> digit & 1]
            if len(hits) == 1 and not cells[hits[0]]:
                return hits[0]
    options = [(bin(cand[i]).count("1"), i) for i in range(81) if not cells[i] and cand[i]]
    return min(options)[1] if options else None


def pause_item(p, downs):
    p.menu("start")
    for _ in range(downs):
        p.menu("down")
    p.menu("a")


def insane_clocks(p):
    # Setup opens on PLAY; the difficulty row sits above it.
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    # A new profile opens on Starter, which has the shortest clock.
    p.label(1, 12, "S01", large=True)
    p.label(9, 14, "3:00 CLOCK")
    p.picture("library-insane-starter")
    p.menu("down")
    p.label(9, 14, "4:00 CLOCK")
    p.picture("library-insane-dawn")
    for clock in ("6:00 CLOCK", "8:00 CLOCK", "10:00 CLOCK"):
        p.menu("down")
        p.label(9, 14, clock)
    p.picture("library-insane-nova")
    p.menu("b")
    p.menu("up")
    p.menu("left")
    p.label(8, 15, "SANE")
    confirm_solo_from_setting(p)
    # The library remembers the last book shown.
    p.label(1, 12, "097", large=True)
    for _ in range(4):
        p.menu("up")
    p.label(1, 12, "S01", large=True)
    p.menu("down")
    p.label(1, 12, "001", large=True)
    # Sane shows no clock line.
    require(not has_label(p, 9, 14, "4:00 CLOCK"), "Sane library showed an Insane clock")
    p.menu("b")


def check_and_step(p, board):
    answer = list(unique_solution(board))
    blanks = [i for i in range(81) if not board[i]]
    p.menu("start")
    p.label(1, 12, "001", large=True)
    p.open_level(board)

    # Next step points at the same cell the Python mirror finds; fill it.
    cells = board.copy()
    for _ in range(3):
        expected = next_step(board, cells, answer)
        pause_item(p, 2)
        p.cursor = expected
        p.press("a")
        Console.select_digit(p, answer[expected])
        p.press("a")
        cells[expected] = answer[expected]
        expect_grid(p, cells)
    p.picture("next-step")

    # Check finds a legal-looking wrong piece after the cursor moved away.
    wrong = next(i for i in blanks if not cells[i] and any(
        d != answer[i] and d not in [cells[j] for j in units()[i // 9]]
        and d not in [cells[j] for j in units()[9 + i % 9]] for d in range(1, 10)))
    r, c = divmod(wrong, 9)
    peers = set(units()[r]) | set(units()[9 + c]) | set(units()[18 + r // 3 * 3 + c // 3])
    digit = next(d for d in range(1, 10) if d != answer[wrong] and all(cells[j] != d for j in peers))
    p.move(wrong)
    p.press("a")
    Console.select_digit(p, digit)
    p.press("a")
    cells[wrong] = digit
    expect_grid(p, cells)
    p.move(next(i for i in blanks if not cells[i] and i != wrong))
    pause_item(p, 1)
    p.wait(30)
    # B erases at the cursor, so the wrong piece vanishes only if Check moved there.
    p.press("b")
    cells[wrong] = 0
    expect_grid(p, cells)
    p.cursor = wrong
    p.picture("check")

    # With no mistakes left, Check says so on the pause page.
    pause_item(p, 1)
    p.label(1, 17, "NO MISTAKES FOUND")
    p.picture("check-clean")
    p.menu("b")
    expect_grid(p, cells)
    return {"next_step_cells": sum(1 for i in range(81) if cells[i] and not board[i]), "check_cell": wrong}


def wait_for(p, x, y, text, frames):
    for _ in range(frames // 10):
        if has_label(p, x, y, text):
            return True
        p.wait(10)
    return has_label(p, x, y, text)


def practice(p):
    p.menu("select")
    p.label(1, 16, "< MINESWEEPER >")
    p.label(1, 17, "A PLAY")
    p.label(11, 17, "3 BOXES")
    p.label(10, 15, "BEST -:--")
    p.menu("right")
    p.label(1, 16, "< BLOCK RUN >")
    p.menu("right")
    p.label(1, 16, "< PRISM SKI >")
    p.picture("records-practice")
    start = p.checkpoint()

    p.press("a", 0)
    require(wait_for(p, 1, 0, "PRISM SKI", 120), "Practice did not open Prism Ski")
    require(wait_for(p, 1, 16, "<> STEER", 200), "Practice ski never left READY")
    goal = next(t for t in range(20, 400) if has_label(p, 4, 1, f"/{t:03}M"))
    ski_course(p, goal)
    require(wait_for(p, 10, 15, "CLEARED", 400), "A finished practice run did not report CLEARED")
    p.label(1, 16, "< PRISM SKI >")
    p.label(15, 7, "0")
    p.label(12, 9, "0")
    p.picture("practice-cleared")

    # Block Run with no input tops out and reports a loss.
    p.restore_checkpoint(start)
    p.menu("left")
    p.label(1, 16, "< BLOCK RUN >")
    p.press("a", 0)
    require(wait_for(p, 10, 15, "TRY AGAIN", 30000), "An unplayed Block Run practice never ended")
    p.label(1, 16, "< BLOCK RUN >")
    p.label(15, 7, "0")
    p.label(12, 9, "0")
    p.picture("practice-lost")
    p.menu("b")
    return {"ski_goal": goal}


def timed_pause(p, board):
    # Time Attack keeps the drawn four-item menu; the cursor must sit beside it.
    setup = p.checkpoint()
    p.menu("down")
    p.menu("down")
    p.menu("right")
    p.label(8, 11, "TIME ATTACK")
    confirm_solo_from_setting(p)
    p.open_level(board)
    p.menu("start")
    for row in (8, 10, 12, 14):
        p.label(2, row, ">")
        p.menu("down")
    p.label(2, 8, ">")
    p.picture("timed-pause")
    p.restore_checkpoint(setup)


def exercise(p):
    board = shipped_boards()[0]
    p.menu("start")
    p.menu("a")
    report = {"profile": "new"}
    timed_pause(p, board)
    insane_clocks(p)
    report["practice"] = practice(p)
    report["helpers"] = check_and_step(p, board)
    report["keys"] = p.keys
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/polish")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-polish-") as temp:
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
