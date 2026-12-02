"""Solve all 160 numbered Classic puzzles on the supplied ROM, using only buttons.

A new profile opens on Starter S01, and A on each result page plays on
through Starter into Dawn and on to Nova 128.
"""

import argparse
import json
from importlib.metadata import version
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory

from playtest import (SHELF, Console, ROOT, clear_points, level_name, require, shipped_boards,
                      solve_level, verify_rom_header)


def open_default_profile(console, expected_score):
    console.press("start", 45)
    console.label(6, 5, "PLAYER")
    console.press("a", 45)
    console.label(5, 3, "PLAYER")
    console.label(8, 9, "NUMBERS")
    console.label(8, 11, "CLASSIC")
    console.label(15, 5, str(expected_score))
    console.press("a", 45)


def check_cleared_save(console, count):
    save = console.rom.with_suffix(console.rom.suffix + ".ram").read_bytes()
    bank = save[3 * 8192:]
    # 41-byte records: the empty cells sit in bytes 5 to 32, checksum last.
    for level in range(count):
        start = 0x100 + level * 41
        record = bank[start:start + 41]
        require(record[:3] == bytes((0xd4, level, 1)), f"Level {level+1} is not cleared on SRAM")
        require(record[5:33] == bytes(28), f"Level {level+1} retained active entries")
        low, high = level + 1, 0x65
        for value in record[1:39]:
            low = (low + value) & 255
            high = (high + low) & 255
        require(record[39:] == bytes((low, high)), f"Level {level+1} SRAM checksum failed")


def campaign(console, boards):
    open_default_profile(console, 0)
    console.label(1, 12, "S01", large=True)
    console.label(9, 13, "000/160 WON")
    console.press("a", 45)
    score = 0
    for cleared, level in enumerate(SHELF, 1):
        givens = boards[level]
        console.cursor = givens.index(0)
        console.board(givens, f"Level {level_name(level)} opening board")
        solve_level(console, level, givens, givens.copy())
        score += clear_points(level)
        console.label(2, 12, level_name(level), large=True)
        console.label(10, 12, f"{cleared:03d}/160")
        console.label(10, 14, str(score))
        if cleared % 16 == 0:
            print(f"Cleared {cleared} levels, {score} points", flush=True)
        console.press("a", 45)
    require(score == 33600, "Unexpected final Classic score")
    console.label(1, 12, "128", large=True)
    console.label(9, 12, "SOLVED")
    console.label(9, 13, "160/160 WON")
    console.stop()
    check_cleared_save(console, len(boards))
    console.boot()
    open_default_profile(console, score)
    console.label(9, 13, "160/160 WON")
    console.press("a", 45)
    last = boards[127]
    console.cursor = last.index(0)
    console.board(last, "Final puzzle after cold boot")
    solve_level(console, 127, last, last.copy())
    console.label(10, 12, "160/160")
    console.label(10, 14, str(score))
    return score


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=ROOT / "verification/v2/campaign.json")
    args = parser.parse_args()
    boards = shipped_boards()
    require(len({tuple(board) for board in boards}) == 160, "Duplicate opening board")
    with TemporaryDirectory(prefix="prism-v2-campaign-") as directory:
        rom = Path(directory) / args.rom.name
        shutil.copyfile(args.rom, rom)
        digest = verify_rom_header(rom)
        console = Console(rom, Path(directory))
        try:
            score = campaign(console, boards)
        finally:
            console.stop()
    report = {
        "rom": args.rom.name,
        "sha256": digest,
        "emulator": "PyBoy " + version("pyboy"),
        "board": "Numbered",
        "mode": "Classic",
        "distinct_opening_boards_verified": len(boards),
        "levels_solved_through_handheld_buttons": len(boards),
        "sram_clear_records_verified": len(boards),
        "profile_score_after_cold_boot": score,
        "replay_verified_at_160_clears_and_33600_points": True,
        "button_presses_including_replay": console.keys,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
