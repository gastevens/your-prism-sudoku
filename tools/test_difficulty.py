#!/usr/bin/env python3
"""Play the Sane/Insane loop on a fresh copy of the supplied Game Boy Color ROM."""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from make_board_art import DIGITS
from playtest import Console, ROOT, require, shipped_boards, to_library, unique_solution, verify_rom_header
from playtest_v2 import Player, stopwatch


def expect_grid(p, grid):
    # The clock replaces the picker rail on timed boards. Read ink from one
    # known clue so this comparison also works during a lighting change.
    first = next(i for i, digit in enumerate(grid) if digit)
    rows = DIGITS[grid[first]]
    dy, dx = next((y, row.index("#")) for y, row in enumerate(rows) if "#" in row)
    pixels = p.image().load()
    ink = pixels[first % 9 * 16 + 5 + dx, first // 9 * 16 + 4 + dy]
    actual = [p.cell_digit(i, pixels, ink) for i in range(81)]
    require(actual == grid, "Sudoku grid differed at cells "
            + str([(i, a, b) for i, (a, b) in enumerate(zip(actual, grid)) if a != b]))


def records(p, best, lifetime):
    p.menu("select")
    p.label(2, 9, str(best))
    p.label(2, 13, str(lifetime))
    p.menu("b")


def challenge(p, reason, stage, boxes, target):
    p.label(1, 3, reason)
    p.label(14, 5, str(boxes))
    p.label(14, 6, str(stage - 1))
    p.label(14, 8, str(target))
    p.menu("a")
    p.label(12, 0, "ROUND")
    p.label(12, 1, str(stage))
    p.label(12, 3, "LINES")
    p.label(12, 4, "0")
    p.label(12, 5, "GOAL")
    p.label(12, 6, str(target))
    p.label(12, 7, "SCORE")
    p.label(12, 8, "0")


def fall_interval(p):
    # After a cell move, rendering the 16-row well may span several frames.
    # Sample only the top rows and wait for two full, resting row positions.
    def upper_well():
        return p.image().crop((8, 8, 88, 72)).tobytes()
    previous = upper_well()
    changes = []
    for frame in range(1, 160):
        p.wait(1)
        current = upper_well()
        if current != previous:
            if not changes or frame - changes[-1] > 8:
                changes.append(frame)
                if len(changes) == 2:
                    return changes[1] - changes[0]
            previous = current
    raise AssertionError("Falling piece did not advance two rows")


def timer_and_lights(p, grid, duration, seconds_to_watch, expected_pulses):
    start = stopwatch(p)
    require(duration - 1 <= start <= duration, f"Expected {duration}s, saw {start}")
    expect_grid(p, grid)
    pixels = p.image().load()
    # Use a bright filled piece, sampling away from its glyph and the cursor.
    swatches = [(16 * (i % 9) + 6, 16 * (i // 9) + 2) for i, value in enumerate(grid) if value]
    point = max(swatches, key=lambda pos: sum(pixels[pos]))
    normal = sum(pixels[point])
    darkest = normal
    pulses = []
    dim = False
    for frame in range(0, seconds_to_watch * 60, 6):
        p.wait(6)
        level = sum(p.image().getpixel(point))
        if level < normal - 4:
            if not dim:
                pulses.append(round((frame + 6) / 59.73))
            if len(pulses) == 1 and level < darkest:
                darkest = level
                p.picture(f"timed-{duration}-dim")
            dim = True
        else:
            dim = False
    require(len(pulses) == len(expected_pulses) and not dim and
            all(abs(actual - expected) <= 1 for actual, expected in zip(pulses, expected_pulses)),
            f"Expected light dips at {expected_pulses}s, saw {pulses}s")
    require(abs((start - stopwatch(p)) - seconds_to_watch) <= 1, "Sudoku countdown drifted")
    expect_grid(p, grid)
    return pulses


def winning_drop(p, lines, score, capture=False):
    p.press("up")
    p.label(12, 4, str(lines))
    p.label(12, 6, str(lines))
    p.label(12, 8, str(score))
    p.label(12, 9, "CLEARED")
    # Line count and points remain readable after the full row disappears.
    p.wait(35)
    p.label(12, 4, str(lines))
    p.label(12, 8, str(score))
    if capture:
        p.picture("block-score")
    p.wait(55)


def fill(p, puzzle, entries):
    for cell, given in enumerate(puzzle):
        if not given and entries[cell]:
            # Decode digits while the picker is open, independently of the
            # board rail that shows the countdown during timed periods.
            p.move(cell)
            p.press("a")
            Console.select_digit(p, entries[cell])
            p.press("a")
    expect_grid(p, entries)


def restart_insane(p, board):
    p.returning()
    p.menu("a")
    p.label(11, 15, "INSANE")
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)


def exercise(p):
    board = shipped_boards()[0]
    first = board.index(0)
    answer = list(unique_solution(board))
    wrong = answer.copy()
    # Swap two editable cells in the same 3x3 box. The resulting box still
    # contains all nine symbols, but both entries disagree with the solution.
    first_box = [i for i in range(81) if i // 27 == first // 27 and i % 9 // 3 == first % 9 // 3]
    second = next(i for i in first_box if i != first and not board[i])
    wrong[first], wrong[second] = wrong[second], wrong[first]
    duplicate = next(digit for digit in board[first//9*9:first//9*9+9] if digit)
    sane = board.copy()
    sane[first] = answer[first]

    p.menu("start")
    p.menu("a")
    p.label(11, 15, "SANE")
    records(p, 0, 0)
    p.menu("start")
    p.open_level(board)
    p.read_rail(False)
    p.enter(first, duplicate)
    p.wait()
    p.press("b")
    expect_grid(p, board)
    p.enter(first, sane[first])
    expect_grid(p, sane)
    to_library(p)
    p.menu("b")
    p.menu("up")
    p.menu("right")
    p.label(11, 15, "INSANE")
    p.picture("insane-setup")
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)
    # Nine unfinished boxes remain nine, regardless of how many cells are blank.
    p.menu("select")
    challenge(p, "GRID HAS ERRORS", 1, boxes=9, target=9)
    p.press("right")
    p.press("up")
    p.label(12, 4, "0")
    p.label(12, 8, "5")
    p.press("up")
    p.label(12, 4, "0")
    p.label(12, 8, "10")
    restart_insane(p, board)

    # A wrong digit and a blank in the same box together count once. An
    # additional blank in another box contributes exactly one more line.
    outside = [i for i, given in enumerate(board) if not given and i not in first_box]
    unfinished = answer.copy()
    unfinished[first] = next(board[i] for i in first_box if board[i])
    unfinished[second] = unfinished[outside[0]] = 0
    fill(p, board, unfinished)
    p.menu("select")
    challenge(p, "GRID HAS ERRORS", 1, boxes=2, target=2)
    restart_insane(p, board)

    fill(p, board, wrong)
    p.menu("select")
    challenge(p, "GRID HAS ERRORS", 1, boxes=1, target=1)
    p.picture("block-round-one")
    first_interval = fall_interval(p)
    field = (8, 8, 88, 136)
    horizontal = p.image().crop(field).tobytes()
    p.press("a")
    require(p.image().crop(field).tobytes() != horizontal, "A did not rotate the piece")
    p.press("b")
    winning_drop(p, lines=1, score=105, capture=True)
    p.picture("insane-countdown")
    pulses_first = timer_and_lights(p, wrong, 120, 112, [20, 40, 60, 80, 100])
    p.menu("select")
    challenge(p, "GRID HAS ERRORS", 2, boxes=1, target=2)
    second_interval = fall_interval(p)
    require(second_interval < first_interval, "Second round gravity did not speed up")
    p.menu("up")
    p.label(12, 4, "1")
    p.label(12, 8, "105")
    winning_drop(p, lines=2, score=210)
    pulses_second = timer_and_lights(p, wrong, 105, 101, [15, 30, 45, 60, 75, 90])
    # Change the grid after a clear. Timeout must count current boxes afresh.
    p.move(outside[0])
    p.press("b")
    p.wait(6 * 60)
    challenge(p, "TIME RAN OUT", 3, boxes=2, target=4)
    # Deliberately miss the gap, then stack pieces at their spawn column.
    p.press("right")
    p.press("up")
    for _ in range(28):
        p.press("up")
    p.wait()
    p.label(14, 10, "2")
    p.label(14, 12, "2")
    p.picture("block-top-out")
    p.menu("a")
    p.menu("b")
    records(p, 2, 2)
    p.returning()
    p.menu("a")
    p.label(11, 15, "INSANE")
    records(p, 2, 2)

    # Finish the grid during a separate attempt and deliberately let it expire
    # without pressing Select. Only the repeat-run modifier is still owed.
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)
    fill(p, board, wrong)
    p.menu("select")
    challenge(p, "GRID HAS ERRORS", 1, boxes=1, target=1)
    winning_drop(p, lines=1, score=105)
    for cell in (first, second):
        p.move(cell)
        p.press("a")
        Console.select_digit(p, answer[cell])
        p.press("a")
    expect_grid(p, answer)
    p.wait(122 * 60)
    challenge(p, "TIME RAN OUT", 2, boxes=0, target=1)
    winning_drop(p, lines=1, score=105)
    expect_grid(p, answer)
    p.menu("select")
    p.label(10, 12, "001/128")
    p.label(10, 14, "100")
    p.menu("b")
    p.menu("b")
    p.menu("select")
    p.label(2, 9, "2")
    p.label(2, 13, "4")
    p.picture("block-records")
    p.menu("b")
    p.menu("up")
    p.menu("left")
    p.label(11, 15, "SANE")
    p.menu("start")
    p.open_level(board)
    expect_grid(p, sane)

    # A new profile starts fresh, even after a cold boot on the other slot.
    p.returning()
    p.menu("down")
    p.menu("a")
    p.menu("start")
    p.label(11, 15, "SANE")
    records(p, 0, 0)
    p.menu("b")
    p.menu("up")
    p.menu("a")
    records(p, 2, 4)
    return {
        "sane_rejected_duplicate": True,
        "insane_accepted_wrong_full_grid": True,
        "correct_grid_won_only_on_submit": True,
        "first_run_line_goals_seen": [9, 2, 1],
        "within_box_swap_charged_once": True,
        "duplicate_and_blank_in_same_box_charged_once": True,
        "locked_without_clearing": {"points": 10, "lines": 0},
        "consecutive_run_box_counts": [1, 1, 2],
        "consecutive_run_line_goals": [1, 2, 4],
        "solved_unsubmitted_timeout": {"boxes": 0, "modifier": 1, "lines": 1},
        "winning_scores_displayed_before_sudoku": [105, 210],
        "measured_gravity_frames_per_row": [first_interval, second_interval],
        "timed_grid_retained_after_each_challenge": True,
        "countdowns_seconds": [120, 105],
        "dim_pulse_elapsed_seconds": [pulses_first, pulses_second],
        "timeout_triggered_third_challenge": True,
        "top_out_ended_attempt": True,
        "clears_in_two_recorded_attempts": [2, 2],
        "best_single_attempt": 2,
        "lifetime_clears": 4,
        "second_profile_best_and_lifetime": [0, 0],
        "sane_partial_preserved_after_insane_win": True,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=ROOT / "verification/difficulty")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-difficulty-") as temp:
        rom = Path(temp) / args.rom.name
        shutil.copyfile(args.rom, rom)
        player = Player(rom, args.output)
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
