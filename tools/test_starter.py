#!/usr/bin/env python3
"""Verify the Starter book on a fresh copy of the supplied ROM.

Game Setup shows the build's version. A new profile opens on Starter S01, the
shelf before Dawn. The test reads the
Starter cover against its authored drawing, walks the shelf order and its
wraparound, reads the tip cards on S01 and S02, clears S01 for 50 points, follows A into S02, and checks that the
bookmark and clear survive a cold boot.
"""
import argparse
import json
import re
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

import draw_screens
from playtest import STARTER_FIRST, require, shipped_boards, unique_solution, verify_rom_header
from test_daily import solve
from test_difficulty import DifficultyPlayer, expect_grid

HEADER = Path(__file__).resolve().parents[1] / "PrismSudoku/plugins/prism/engine/include/prism_screens.h"
VERSION = re.search(r'#define PRISM_VERSION "([^"]+)"', HEADER.read_text()).group(1)


def page(p, name, status):
    p.label(1, 12, name, large=True)
    p.label(9, 12, status)


def exercise(p):
    boards = shipped_boards()
    first, second = boards[STARTER_FIRST], boards[STARTER_FIRST + 1]
    report = {"version": VERSION, "starter_puzzles": 32, "givens": [81 - boards[i].count(0) for i in range(STARTER_FIRST, STARTER_FIRST + 32)]}
    p.menu("start")
    p.menu("a")
    # Game Setup names the release, so a bug report can quote it.
    p.label(15, 3, VERSION)
    p.picture("setup-version")
    p.menu("a")
    p.artwork(draw_screens.library(4))
    page(p, "S01", "UNPLAYED")
    p.label(9, 13, "000/160 WON")
    p.picture("starter-library")

    # Shelf order: Nova 128 wraps to S01, and S32 leads into Dawn 001.
    p.menu("left")
    p.label(1, 12, "128", large=True)
    p.menu("right")
    p.label(1, 12, "S01", large=True)
    p.menu("down")
    p.label(1, 12, "001", large=True)
    p.menu("up")
    p.label(1, 12, "S01", large=True)
    for _ in range(31):
        p.menu("right")
    p.label(1, 12, "S32", large=True)
    p.menu("right")
    p.label(1, 12, "001", large=True)
    p.menu("left")
    p.label(1, 12, "S32", large=True)
    # Up from any Starter puzzle opens the daily page; Down returns to S01.
    p.menu("up")
    p.label(9, 14, "STREAK 000")
    p.menu("down")
    p.label(1, 12, "S01", large=True)

    # S01 to S05 open on a tip card until begun. B goes back to the shelf.
    p.skip_tips = False
    p.menu("a")
    p.label(1, 2, "STARTER TIP 1/5")
    p.label(1, 5, "EVERY ROW")
    p.picture("starter-tip")
    p.menu("b")
    p.label(1, 12, "S01", large=True)
    p.menu("a")
    p.label(1, 2, "STARTER TIP 1/5")
    # Clear S01: the result page names it and A opens S02.
    p.menu("a")
    p.cursor = first.index(0)
    expect_grid(p, first)
    p.picture("starter-board")
    solve(p, first, list(unique_solution(first)))
    p.wait(20)
    p.label(2, 12, "S01", large=True)
    p.label(10, 12, "001/160")
    p.label(10, 14, "50")
    p.picture("starter-cleared")
    p.menu("a")
    p.label(1, 2, "STARTER TIP 2/5")
    p.label(1, 5, "FIND A ROW COLUMN")
    p.menu("a")
    p.skip_tips = True
    report["tips"] = ["S01 1/5", "S02 2/5"]
    p.cursor = second.index(0)
    expect_grid(p, second)

    # The bookmark and the clear survive a cold boot.
    p.stop()
    p.boot()
    p.menu("start")
    p.menu("a")
    p.menu("a")
    page(p, "S02", "UNPLAYED")
    p.label(9, 13, "001/160 WON")
    p.menu("left")
    page(p, "S01", "SOLVED")
    report["keys"] = p.keys
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/starter")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-starter-") as temp:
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
