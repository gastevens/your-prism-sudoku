#!/usr/bin/env python3
"""Clear all 160 puzzles in Insane Classic on the supplied ROM, using only buttons.

Play runs in shelf order, Starter S01 to Nova 128. Each puzzle must open with
its book's clock (3, 4, 6, 8 or 10 minutes), show the
shipped clues, accept the solution and count the clear on the result page.
"""
import argparse
import json
from importlib.metadata import version
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory

from playtest import (SHELF, ROOT, insane_opening, level_name, require, shipped_boards,
                      unique_solution, verify_rom_header)
from playtest_v2 import stopwatch
from test_difficulty import DifficultyPlayer, confirm_solo_from_setting, expect_grid, fill, submit


def settled_clock(p):
    # The board fades in after the result page; read once the rail is drawn.
    for _ in range(30):
        try:
            return stopwatch(p)
        except AssertionError:
            p.wait(4)
    return stopwatch(p)


def campaign(p, boards, timed):
    p.menu("start")
    p.menu("a")
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    if timed:
        p.menu("up")
        p.menu("up")
        p.menu("right")
        p.label(8, 11, "TIME ATTACK")
    confirm_solo_from_setting(p)
    p.label(1, 12, "S01", large=True)
    clocks = []
    for cleared, level in enumerate(SHELF, 1):
        board = boards[level]
        if cleared == 1:
            p.open_level(board)
        else:
            # A on the result page opens the next puzzle directly.
            p.cursor = board.index(0)
        opening = settled_clock(p)
        expected = insane_opening(level)
        require(opening in (expected, expected - 1),
                f"Level {level_name(level)} opened at {opening}s, expected {expected}s")
        expect_grid(p, board)
        answer = list(unique_solution(board))
        fill(p, board, answer)
        left = stopwatch(p)
        submit(p)
        if timed:
            p.label(2, 3, "NEW BEST TIME")
        else:
            p.label(10, 12, f"{cleared:03}/160")
        clocks.append({"level": level_name(level), "opening_seconds": expected, "seconds_left": left})
        if cleared % 16 == 0:
            print(f"Cleared {cleared} levels in Insane {'Time Attack' if timed else 'Classic'}", flush=True)
        p.menu("a")
    p.label(1, 12, "128", large=True)
    if not timed:
        p.label(9, 13, "160/160 WON")
    return clocks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=ROOT / "verification/difficulty/insane-campaign.json")
    args = parser.parse_args()
    boards = shipped_boards()
    runs = []
    for timed in (False, True):
        with TemporaryDirectory(prefix="prism-insane-campaign-") as directory:
            rom = Path(directory) / args.rom.name
            shutil.copyfile(args.rom, rom)
            player = DifficultyPlayer(rom, Path(directory))
            try:
                clocks = campaign(player, boards, timed)
            except AssertionError:
                player.picture("failure")
                shutil.copyfile(Path(directory) / "failure.png", args.output.with_suffix(".failure.png"))
                raise
            finally:
                player.stop()
        runs.append({"mode": "Time Attack" if timed else "Classic", "levels_cleared": len(clocks), "levels": clocks})
    report = {
        "rom": args.rom.name,
        "sha256": verify_rom_header(args.rom),
        "emulator": f"PyBoy {version('pyboy')}",
        "method": "Gamepad input only from a fresh battery save. Each opening grid and filled grid read from "
                  "native LCD glyphs. Solutions found independently by exhaustive search. The opening clock "
                  "and the clock before submitting read from the timer rail.",
        "mode_runs": runs,
        "result": "passed",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({k: v for k, v in report.items() if k != "mode_runs"}, indent=2))


if __name__ == "__main__":
    main()
