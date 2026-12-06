#!/usr/bin/env python3
"""Verify the comfort release on a fresh copy of the supplied ROM.

Covers a distinct name for a second profile, the Sound setting (music
and effects, effects only, or off), the Sane picker skipping repeats on Up and Down, Sane Classic notes that survive leaving the puzzle and a power
cycle, and Restart clearing them,
the Books page lighting a solved puzzle's square, and an Insane run
left through Level Select resuming once with its grid and clock. All checks read native LCD pixels.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from pyboy import PyBoy

from playtest import Console, require, shipped_boards, unique_solution, verify_rom_header
from test_board_feel import candidates, fill_notes, read_notes
from playtest_v2 import stopwatch
from test_difficulty import DifficultyPlayer, confirm_solo_from_setting, expect_grid, fill


def wait_for_grid(p, board, tries=30):
    for _ in range(tries):
        p.gb.tick(4, True)
        try:
            expect_grid(p, board)
            return
        except AssertionError:
            pass
    expect_grid(p, board)


def noted_cells(p, board):
    # The cursor frame covers the corner pips, so skip the cursor cell.
    return {cell: read_notes(p, cell) for cell in range(81) if not board[cell] and cell != p.cursor}


def pause_item(p, downs):
    p.menu("start")
    for _ in range(downs):
        p.menu("down")
    p.menu("a")


def reopen(p, board):
    # Sane pause: Resume, Check, Next step, Fill notes, Restart, Level select.
    pause_item(p, 5)
    p.label(1, 16, "A PLAY     B SETUP")
    p.menu("a")
    wait_for_grid(p, board)


def picked(p):
    pixels = p.image().load()
    value = p.cell_digit(p.cursor, pixels, pixels[153, 4])
    require(value in range(1, 10), f"Picker at {p.cursor} showed no piece ({value})")
    return value


def picker(p, board):
    # Up and Down skip pieces already in the row, column or box; Left and
    # Right still visit all nine, so a repeat can still be tried and turned away.
    cell = board.index(0)
    legal = candidates(board, cell)
    p.move(cell)
    p.press("a")
    first = picked(p)
    require(first in legal, f"Picker opened on {first}, which can't go in cell {cell}")
    seen = [first]
    for _ in range(len(legal) - 1):
        p.press("down")
        seen.append(picked(p))
    require(set(seen) == legal and seen == sorted(seen, key=lambda d: (d < first, d)),
            f"Down visited {seen}, expected each of {sorted(legal)} once in order")
    p.press("down")
    require(picked(p) == first, "Down did not wrap to the first legal piece")
    p.press("up")
    require(picked(p) == seen[-1], "Up did not step back past repeats")
    stepped = [picked(p)]
    for _ in range(8):
        p.press("right")
        stepped.append(picked(p))
    require(set(stepped) == set(range(1, 10)), f"Right skipped pieces: {stepped}")
    p.press("b")
    expect_grid(p, board)
    return {"cell": cell, "down": seen}


def saved_notes(p, board):
    fill_notes(p, board, 3, 3)
    expected = {cell: candidates(board, cell) for cell in range(81) if not board[cell] and cell != p.cursor}
    require(noted_cells(p, board) == expected, "Fill notes did not pencil every candidate")
    reopen(p, board)
    require(noted_cells(p, board) == expected, "Notes were lost on leaving the puzzle")
    p.picture("notes-reopened")
    # A single toggled note must also survive a power cycle.
    blank = next(cell for cell in range(81) if not board[cell] and cell != p.cursor)
    p.move(blank)
    p.press("a")
    p.press("select")
    p.press("b")
    p.move(next(i for i in range(81) if board[i]))
    after = noted_cells(p, board)
    require(after[blank] != expected[blank], "Select in the picker did not toggle a note")
    p.returning()
    p.menu("a")
    p.menu("start")
    p.menu("a")
    wait_for_grid(p, board)
    # No pieces were placed, so the cursor opens on the first empty cell.
    p.cursor = board.index(0)
    p.move(next(i for i in range(81) if board[i]))
    require(noted_cells(p, board) == after, "Notes were lost across a power cycle")
    p.picture("notes-after-reboot")
    # Restart clears the notes for good.
    pause_item(p, 4)
    p.menu("a")
    wait_for_grid(p, board)
    reopen(p, board)
    p.cursor = board.index(0)
    require(not any(noted_cells(p, board).values()), "Restart left saved notes behind")
    return {"noted_cells": len(expected), "toggled_cell": blank}


class SoundPlayer(DifficultyPlayer):
    # Sound registers only read back when PyBoy emulates the sound chip.
    def boot(self):
        self.gb = PyBoy(str(self.rom), window="null", sound_emulated=True, log_level="ERROR")
        self.gb.set_emulation_speed(0)
        self.gb.tick(240, True)


def apu_on(p):
    # NR52: bit 7 powers the chip; bits 0-3 show which channels play.
    return (p.gb.memory[0xFF26] & 0x8F) > 0x80


def music_playing(p, frames=90):
    # NR52 bit 2: the wave channel, which carries the music, is sounding.
    for _ in range(frames):
        p.gb.tick(1, True)
        if p.gb.memory[0xFF26] & 0x04:
            return True
    return False


def place_and_erase(p, board):
    cell = board.index(0)
    p.move(cell)
    p.gb.button("a", 3)
    p.gb.tick(4, True)
    p.gb.button("a", 3)
    p.gb.tick(2, True)
    sounding = apu_on(p)
    p.wait(10)
    p.press("b")
    p.wait(10)
    return sounding


def sound_setting(p, board, setup):
    # Sound sits below Rules: Down four times from Solo Play.
    p.restore_checkpoint(setup)
    p.label(8, 17, "ON")
    require(music_playing(p), "No music on the setup screen with sound on")
    for _ in range(5):
        p.menu("down")
    p.label(1, 17, ">")
    # ON, then FX: effects without music, then OFF.
    p.menu("a")
    p.label(8, 17, "FX")
    require(not music_playing(p), "Music kept playing with sound set to FX")
    p.picture("setup-sound-fx")
    p.menu("a")
    p.label(8, 17, "OFF")
    require(not p.gb.memory[0xFF26] & 0x80, "Turning sound off left the sound chip running")
    p.picture("setup-sound-off")
    # Up from Solo Play still reaches Rules, as before.
    p.menu("down")
    p.menu("up")
    p.label(1, 15, ">")
    p.menu("start")
    p.menu("a")
    p.open_level(board)
    wait_for_grid(p, board)
    p.cursor = board.index(0)
    require(not place_and_erase(p, board), "A piece made a sound with sound off")
    # The setting is kept per profile across a power cycle.
    p.returning()
    p.menu("a")
    p.label(8, 17, "OFF")
    for _ in range(5):
        p.menu("down")
    p.menu("right")
    p.label(8, 17, "ON")
    p.menu("start")
    p.menu("a")
    p.open_level(board)
    wait_for_grid(p, board)
    p.cursor = board.index(0)
    require(music_playing(p), "No music on the board with sound on")
    require(place_and_erase(p, board), "A piece made no sound with sound on")
    return {"modes": ["ON", "FX", "OFF"], "music_on_menus_and_board": True}


def square(p, row, index):
    # Records > Books: sixteen squares a row from tile column 9, four pixels
    # apart. The middle of a square is ink when it is still to do.
    pixels = p.image().load()
    return pixels[72 + 4 * index + 1, 8 * row + 4]


def books(p, board, setup):
    # Solve the first Dawn puzzle, then find its square lit on the Books page.
    p.restore_checkpoint(setup)
    p.menu("select")
    p.label(12, 3, "^ BOOKS")
    p.menu("up")
    p.label(2, 4, "00/32")
    p.label(2, 7, "00/32")
    ink = p.image().load()[150, 30]
    require(square(p, 6, 0) == ink, "An unsolved Dawn puzzle's square was filled")
    p.picture("books-empty")
    p.menu("b")
    p.label(12, 3, "^ BOOKS")
    p.menu("start")
    p.menu("start")
    p.open_level(board)
    wait_for_grid(p, board)
    p.cursor = board.index(0)
    answer = unique_solution(board)
    last = max(i for i in range(81) if not board[i])
    partial = list(answer)
    partial[last] = 0
    fill(p, board, partial)
    p.move(last)
    p.press("a")
    Console.select_digit(p, answer[last])
    p.press("a")
    p.wait(240)
    p.returning()
    p.menu("a")
    p.menu("select")
    p.menu("up")
    p.label(2, 7, "01/32")
    p.label(2, 4, "00/32")
    require(square(p, 6, 0) != ink, "A solved Dawn puzzle's square stayed empty")
    require(square(p, 6, 1) == ink, "The next Dawn square was filled too")
    p.picture("books-one-solved")
    return {"dawn_solved_after": 1}


def suspend(p, board, setup):
    # Leave an Insane run through Level Select, then pick it up again.
    p.restore_checkpoint(setup)
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    p.label(1, 16, "A NEW RUN  B SETUP")
    p.open_level(board)
    wait_for_grid(p, board)
    p.cursor = board.index(0)
    answer = unique_solution(board)
    entries = list(board)
    for cell in [i for i in range(81) if not board[i]][:3]:
        entries[cell] = answer[cell]
    fill(p, board, entries)
    p.wait(600)
    left = stopwatch(p)
    p.menu("start")
    p.label(1, 17, "LEAVING SAVES RUN")
    p.menu("up")
    p.menu("up")
    p.menu("a")
    p.label(1, 16, "A RESUME   B SETUP")
    p.label(9, 14, "RUN SAVED")
    p.picture("insane-run-saved")
    # Time stands still while the run waits on the shelf.
    p.wait(600)
    p.menu("a")
    wait_for_grid(p, entries)
    resumed = stopwatch(p)
    require(left - 2 <= resumed <= left, f"The run left at {left}s resumed at {resumed}s")
    p.picture("insane-run-resumed")
    # A run resumes once: after a power cycle the puzzle starts afresh.
    p.returning()
    p.menu("a")
    p.menu("start")
    p.label(1, 16, "A NEW RUN  B SETUP")
    p.open_level(board)
    wait_for_grid(p, board)
    require(stopwatch(p) == 240, "A fresh Dawn Insane run did not open at 04:00")
    return {"left_at_seconds": left, "resumed_at_seconds": resumed, "resumes_once": True}


def second_profile(p):
    # A fresh second profile is named SECOND, not a second PLAYER.
    p.returning()
    p.menu("down")
    p.menu("a")
    p.menu("start")
    p.label(5, 3, "SECOND")
    p.picture("second-profile")
    return "SECOND"


def exercise(p):
    board = shipped_boards()[0]
    p.menu("start")
    p.menu("a")
    setup = p.checkpoint()
    p.menu("start")
    p.open_level(board)
    wait_for_grid(p, board)
    report = {"picker": picker(p, board)}
    report["notes"] = saved_notes(p, board)
    report["sound"] = sound_setting(p, board, setup)
    report["books"] = books(p, board, setup)
    report["suspend"] = suspend(p, board, setup)
    report["second_profile"] = second_profile(p)
    report["keys"] = p.keys
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parents[1] / "verification/comfort")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-comfort-") as temp:
        rom = Path(temp) / args.rom.name
        shutil.copyfile(args.rom, rom)
        player = SoundPlayer(rom, args.output)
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
