#!/usr/bin/env python3
"""Carry a Sane puzzle in progress from earlier releases into this one.

Plays part of puzzle 001 on each old ROM, then boots the new ROM on the same
battery save and reads the restored pieces off the screen. The new save must
be signed with the compact record layout afterwards. By default the old ROM is
the v2.2 build in the repository; pass the previous v3 build with --old too
(for example from `git show <commit>:PrismSudoku/build/Prism-Sudoku-v3.gbc`).
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import ROOT, Console, require, shipped_boards, unique_solution, verify_rom_header
from playtest_v2 import record
from test_difficulty import DifficultyPlayer, expect_grid


def open_first(p, board):
    p.menu("start")
    p.menu("a")
    p.menu("start")
    p.label(1, 12, "001", large=True)
    p.open_level(board)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--old", type=Path, nargs="+",
                        default=[ROOT / "PrismSudoku/build/Prism-Sudoku-v2.2.gbc"], help="earlier release ROMs")
    parser.add_argument("--output", type=Path, default=ROOT / "verification/save")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    board = shipped_boards()[0]
    answer = list(unique_solution(board))
    blanks = [i for i in range(81) if not board[i]]
    upgrades = []
    for old_rom in args.old:
        cells = board.copy()
        with TemporaryDirectory(prefix="prism-save-") as temp:
            old, new = Path(temp) / "old.gbc", Path(temp) / "new.gbc"
            shutil.copyfile(old_rom, old)
            shutil.copyfile(args.rom, new)
            p = DifficultyPlayer(old, args.output)
            try:
                open_first(p, board)
                for cell in blanks[::5]:
                    p.move(cell)
                    p.press("a")
                    Console.select_digit(p, answer[cell])
                    p.press("a")
                    cells[cell] = answer[cell]
                expect_grid(p, cells)
                p.picture(f"before-{old_rom.stem}")
                cursor = p.cursor
            finally:
                p.stop()
            old_save = old.with_suffix(".gbc.ram").read_bytes()
            require(old_save[3 * 8192 + 0x1fe8:3 * 8192 + 0x1fec] != b"REC4", "The old ROM already wrote the new layout")
            new.with_suffix(".gbc.ram").write_bytes(old_save)
            p = DifficultyPlayer(new, args.output)
            try:
                open_first(p, board)
                p.cursor = cursor
                expect_grid(p, cells)
                p.picture(f"after-{old_rom.stem}")
            except AssertionError:
                p.picture("failure")
                raise
            finally:
                p.stop()
            save = new.with_suffix(".gbc.ram").read_bytes()
            require(save[3 * 8192 + 0x1fe8:3 * 8192 + 0x1fec] == b"REC4", "The new ROM did not sign the compact layout")
            require(record(save, 0)[0] == 2, "Puzzle 001 is not marked as started")
        upgrades.append({"from": old_rom.name, "sha256": verify_rom_header(old_rom), "pieces_carried": len(blanks[::5])})
    report = {
        "rom": args.rom.name,
        "sha256": verify_rom_header(args.rom),
        "upgrades": upgrades,
        "result": "passed",
    }
    (args.output / "playtest.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
