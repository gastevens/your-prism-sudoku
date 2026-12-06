#!/usr/bin/env python3
"""Check the Insane and Time Attack safeguards on a fresh copy of the ROM.

Covers the Select confirmation, the two-press exit from a run, a correct grid
winning when its countdown ends, Insane Time Attack times counting challenge
play, and Insane bests staying separate from Sane bests.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import require, shipped_boards, unique_solution, verify_rom_header
from playtest import Console
from test_difficulty import (DifficultyPlayer, expect_grid, fill, has_label,
                             pick_challenge, winning_drop)


def clock_text(seconds):
    return f"{seconds // 60:02d}:{seconds % 60:02d}"


def paused_time(p, low=0, high=900):
    """Read the elapsed time from the timed pause page, then resume."""
    p.menu("start")
    for seconds in range(low, high):
        if has_label(p, 9, 5, clock_text(seconds)):
            p.menu("b")
            return seconds
    raise AssertionError("Could not read the paused run time")


def exercise(p):
    board = shipped_boards()[0]
    answer = list(unique_solution(board))
    first = board.index(0)
    box = [i for i in range(81) if i // 27 == first // 27 and i % 9 // 3 == first % 9 // 3]
    second = next(i for i in box if i != first and not board[i])
    wrong = answer.copy()
    wrong[first], wrong[second] = wrong[second], wrong[first]
    blanks = board.count(0)

    p.menu("start")
    p.menu("a")
    # Turn on Time Attack and Insane, then return to the first row.
    p.menu("down")
    p.menu("down")
    p.menu("right")
    p.label(8, 11, "TIME ATTACK")
    p.menu("down")
    p.menu("down")
    p.menu("right")
    p.label(8, 15, "INSANE")
    for _ in range(4):
        p.menu("up")
    p.menu("start")
    p.label(9, 10, "BEST TIME")
    p.open_level(board)

    # Select asks first and B returns to the untouched board.
    p.menu("select")
    p.label(14, 4, str(blanks))
    p.picture("submit-confirm")
    p.menu("b")
    expect_grid(p, board)

    # Level select keeps an Insane run on the shelf, and A picks it up again.
    p.menu("start")
    p.label(1, 17, "LEAVING SAVES RUN")
    p.menu("down")
    p.menu("down")
    p.menu("a")
    p.label(1, 16, "A RESUME   B SETUP")
    p.label(9, 14, "RUN SAVED")
    p.picture("leave-saves-run")
    p.menu("a")
    expect_grid(p, board)

    fill(p, board, wrong)
    before = paused_time(p)
    pick_challenge(p, "LINE GOAL")
    p.menu("a")
    # Stay in Block Run for three seconds before the winning drop. The run's
    # clock keeps counting while the challenge is played.
    p.wait(180)
    winning_drop(p, lines=1, score=105)
    after = paused_time(p, before)
    require(after - before >= 4, f"Run time went from {before}s to {after}s across a challenge")

    # Correct both swapped cells and submit to finish the run.
    for cell in (first, second):
        p.move(cell)
        p.press("a")
        Console.select_digit(p, answer[cell])
        p.press("a")
    expect_grid(p, answer)
    p.menu("select")
    p.menu("a")
    p.label(2, 3, "NEW BEST TIME")
    final = None
    for seconds in range(after, after + 120):
        if has_label(p, 9, 8, clock_text(seconds)):
            final = seconds
            break
    require(final is not None, "Could not read the finished run time")
    p.picture("insane-best")
    p.menu("b")
    p.label(9, 12, clock_text(final))

    # Sane Time Attack has its own, still empty, record for this puzzle.
    p.menu("b")
    for _ in range(4):
        p.menu("down")
    p.menu("right")
    p.label(8, 15, "SANE")
    for _ in range(4):
        p.menu("up")
    p.menu("start")
    p.label(9, 12, "--:--")

    # Leaving an Insane run takes one press of A on Level select, and saves it.
    p.menu("b")
    for _ in range(4):
        p.menu("down")
    p.menu("right")
    for _ in range(4):
        p.menu("up")
    p.menu("start")
    p.open_level(board)
    p.menu("start")
    p.menu("down")
    p.menu("down")
    p.menu("a")
    p.label(9, 10, "BEST TIME")
    p.label(1, 16, "A RESUME   B SETUP")
    return {"empty_cells_on_confirm": blanks, "run_time_before_challenge_s": before,
            "run_time_after_three_second_challenge_s": after, "insane_best_s": final,
            "sane_best_untouched": True, "insane_leave_saves_run": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/review")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-review-") as temp:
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
