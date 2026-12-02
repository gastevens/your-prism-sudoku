#!/usr/bin/env python3
"""Verify the daily puzzle on a fresh copy of the supplied ROM.

A Python copy of the cartridge's remix builds each day's grid from the
shipped puzzles. The test checks that the screen shows that grid, that the
remix keeps exactly one solution, and that clears, streaks, best times and
the day picker behave and survive a cold boot.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import Console, require, shipped_boards, unique_solution, verify_rom_header
from playtest_v2 import stopwatch
from test_difficulty import DifficultyPlayer, confirm_solo_from_setting, expect_grid, has_label

ORDERS = ((0, 1, 2), (0, 2, 1), (1, 0, 2), (1, 2, 0), (2, 0, 1), (2, 1, 0))


def xorshift(state):
    state ^= (state << 7) & 0xFFFF
    state ^= state >> 9
    state ^= (state << 8) & 0xFFFF
    return state


def daily_seed(day):
    return xorshift((day * 0x9E37 + 0x79B9) & 0xFFFF) or 1


def daily_level(day):
    return ((day - 1) & 3) * 32 + (daily_seed(day) >> 8) % 32


def remix(board, answer, seed):
    """Mirror prism_remix: relabel, reorder bands and rows, then transpose."""
    state = seed

    def draw(limit):
        nonlocal state
        state = xorshift(state)
        return state % limit

    digits = list(range(1, 10))
    for i in range(8, 0, -1):
        j = draw(i + 1)
        digits[i], digits[j] = digits[j], digits[i]
    rows = [draw(6) for _ in range(4)]
    cols = [draw(6) for _ in range(4)]
    flip = draw(2)

    def reorder(order, index):
        return ORDERS[order[0]][index // 3] * 3 + ORDERS[order[1 + index // 3]][index % 3]

    givens, solution = [], []
    for cell in range(81):
        row, col = reorder(rows, cell // 9), reorder(cols, cell % 9)
        base = col * 9 + row if flip else row * 9 + col
        solution.append(digits[answer[base] - 1])
        givens.append(solution[-1] if board[base] else 0)
    return givens, solution


def daily_grid(day):
    level = daily_level(day)
    board = shipped_boards()[level]
    givens, solution = remix(board, list(unique_solution(board)), daily_seed(day))
    require(list(unique_solution(givens)) == solution, f"Day {day} remix lost its unique solution")
    require(givens != board, f"Day {day} remix matches its shipped puzzle")
    return level, givens, solution


def solve(p, givens, solution):
    blanks = [i for i in range(81) if not givens[i]]
    grid = givens.copy()
    for cell in blanks:
        p.move(cell)
        p.press("a")
        Console.select_digit(p, solution[cell])
        p.press("a")
        grid[cell] = solution[cell]
        if cell == blanks[len(blanks) // 2]:
            expect_grid(p, grid)


def daily_page(p, day, status, streak):
    p.label(1, 12, f"{day:03}", large=True)
    p.label(9, 13, status)
    p.label(9, 14, f"STREAK {streak:03}")


def leave_run(p):
    # Level select ends a timed run, so it asks for a second A.
    p.menu("start")
    p.menu("down")
    p.menu("down")
    p.menu("a")
    p.menu("a")


def exercise(p):
    report = {"days": []}
    p.menu("start")
    p.menu("a")
    setup = p.checkpoint()
    p.menu("a")
    p.label(1, 12, "S01", large=True)
    # Up from Starter, the first shelf, opens the daily page on day 1.
    p.menu("up")
    daily_page(p, 1, "NEW", 0)
    p.label(9, 12, "--:--")
    p.picture("daily-page")

    level, givens, solution = daily_grid(1)
    p.menu("a")
    p.cursor = givens.index(0)
    expect_grid(p, givens)
    p.picture("daily-board")
    solve(p, givens, solution)
    p.wait(20)
    p.label(2, 3, "NEW BEST TIME")
    p.label(12, 5, "DAY")
    p.label(15, 5, "001")
    p.label(2, 12, "STREAK")
    p.label(9, 12, "1")
    p.label(2, 16, "A NEXT DAY")
    p.picture("daily-cleared")
    report["days"].append({"day": 1, "shipped_level": level + 1})

    # A opens the next day, a different remix of a Tide puzzle.
    level, givens, solution = daily_grid(2)
    p.menu("a")
    p.cursor = givens.index(0)
    expect_grid(p, givens)
    report["days"].append({"day": 2, "shipped_level": level + 1})
    p.menu("start")
    p.label(2, 3, "DAILY  DAY")
    p.label(14, 3, "002")
    p.picture("daily-pause")
    p.menu("b")
    leave_run(p)
    daily_page(p, 2, "NEW", 1)
    p.menu("left")
    daily_page(p, 1, "SOLVED", 1)
    p.menu("right")
    p.menu("right")
    # Skipping a day would start a new streak.
    daily_page(p, 3, "NEW", 0)
    p.menu("left")
    p.menu("left")
    p.menu("left")
    p.label(1, 12, "999", large=True)
    p.menu("right")
    # Start jumps back to the day after the last clear.
    p.menu("start")
    daily_page(p, 2, "NEW", 1)
    p.menu("down")
    p.label(1, 12, "S01", large=True)
    p.menu("up")
    daily_page(p, 2, "NEW", 1)
    p.menu("up")
    p.label(1, 12, "097", large=True)
    p.menu("down")
    daily_page(p, 2, "NEW", 1)

    # Records survive a cold boot.
    p.stop()
    p.boot()
    p.menu("start")
    p.menu("a")
    p.menu("a")
    p.menu("up")
    daily_page(p, 2, "NEW", 1)
    require(not has_label(p, 9, 12, "--:--"), "The daily best time was lost on a cold boot")

    # Insane daily runs get the clock of the day's book: day 2 is Tide.
    p.restore_checkpoint(setup)
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    p.menu("up")
    p.menu("right")
    daily_page(p, 2, "NEW", 0)
    p.menu("a")
    p.cursor = givens.index(0)
    expect_grid(p, givens)
    opening = stopwatch(p)
    require(opening in (359, 360), f"Insane daily on day 2 opened at {opening}s, expected 360s")
    report["insane_opening_seconds"] = 360
    report["keys"] = p.keys
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/daily")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    # Every day keeps one solution and differs from its shipped puzzle.
    for day in range(1, 1000):
        daily_grid(day)
    with TemporaryDirectory(prefix="prism-daily-") as temp:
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
    report.update(rom=args.rom.name, sha256=verify_rom_header(args.rom), days_checked=999, result="passed")
    (args.output / "playtest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
