#!/usr/bin/env python3
"""Play the Sane/Insane loop on a fresh copy of the supplied Game Boy Color ROM."""
import argparse
import io
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from draw_screens import GLYPHS
from make_board_art import DIGITS
from playtest import Console, ROOT, require, shipped_boards, to_library, unique_solution, verify_rom_header
from playtest_v2 import Player, stopwatch
from test_accessibility import grayscale


class DifficultyPlayer(Player):
    def hold(self, buttons, frames, check=None):
        for key in buttons:
            self.gb.button_press(key)
        self.gb.tick(frames, True)
        if check:
            check()
        for key in buttons:
            self.gb.button_release(key)
        self.gb.tick(1, True)

    def checkpoint(self):
        data = io.BytesIO()
        self.gb.save_state(data)
        return data.getvalue()

    def restore_checkpoint(self, state):
        self.gb.load_state(io.BytesIO(state))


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
    p.label(15, 7, str(best))
    p.label(12, 9, str(lifetime))
    p.menu("b")


def confirm_solo_from_setting(p):
    p.menu("start")
    p.label(1, 7, ">SOLO PLAY")
    p.menu("a")


def has_label(p, x, y, label):
    try:
        p.label(x, y, label)
    except AssertionError:
        return False
    return True


def submit(p):
    # Select opens a confirmation page first. A submits the grid.
    p.menu("select")
    p.menu("a")


def pick_challenge(p, kind, timeout_frames=0):
    # Replay button timing from the same board until the requested minigame
    # appears. A dwell in Pause varies the draw without consuming the timer.
    if timeout_frames:
        p.menu("start")
    before = p.checkpoint()
    for delay in range(64):
        if delay:
            p.restore_checkpoint(before)
            p.wait(delay)
        if timeout_frames:
            p.menu("b")
            p.wait(timeout_frames)
        else:
            submit(p)
        if has_label(p, 1, 9, kind):
            return
        labels = ("LINE GOAL", "SAFE GOAL", "METER GOAL", "CARD GOAL", "PAIR GOAL")
        require(any(has_label(p, 1, 9, label) for label in labels if label != kind),
                "Challenge notice has an unknown goal")
    raise AssertionError(f"Did not reach {kind} through 64 different input timings")


def challenge(p, reason, stage, boxes, target, timeout_frames=0):
    pick_challenge(p, "LINE GOAL", timeout_frames)
    p.label(1, 3, reason)
    p.label(14, 5, str(boxes))
    p.label(14, 7, str(stage - 1))
    p.label(14, 9, str(target))
    p.menu("a")
    p.label(12, 0, "ROUND")
    p.label(12, 1, str(stage))
    p.label(12, 3, "LINES")
    p.label(12, 4, f"0/{target}")
    p.label(12, 6, "SCORE")
    p.label(12, 7, "0")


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
    p.label(12, 4, f"{lines}/{lines}")
    p.label(12, 7, str(score))
    p.label(12, 9, "CLEARED")
    # Line count and points remain readable after the full row disappears.
    p.wait(35)
    p.label(12, 4, f"{lines}/")
    p.label(12, 7, str(score))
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


# Insane opens with 4, 6, 8 or 10 minutes by book. These checks use Dawn.
OPENING = 240


def opening_timeout(p, board, answer, timed):
    """Run the first deadline on real buttons and LCD pixels, including its last second."""
    require(stopwatch(p) == OPENING, "A fresh Dawn Insane run must open at 04:00")
    p.picture("opening-time-attack" if timed else "opening-classic")
    p.press("a")
    p.read_rail(False)
    p.wait(130)
    p.press("b")
    remaining = stopwatch(p)
    require(OPENING - 3 <= remaining <= OPENING - 2, "The opening countdown stopped in the picker")
    p.menu("start")
    paused = p.image().tobytes()
    p.wait(300)
    require(p.image().tobytes() == paused, "Pause screen changed while paused")
    p.menu("b")
    require(abs(stopwatch(p) - remaining) <= 1, "The opening countdown ran during pause")

    # Insane Classic lists Fill notes before Restart; Time Attack does not.
    p.menu("start")
    p.menu("down")
    if not timed:
        p.menu("down")
    p.menu("a")
    p.label(1, 17, "A AGAIN TO RESTART")
    p.menu("a")
    require(stopwatch(p) == OPENING, "Restart must restore the full four-minute Dawn opening")
    p.cursor = board.index(0)
    expect_grid(p, board)

    entries = answer.copy() if timed else board.copy()
    if not timed:
        # Finish just the center box. All other boxes still contain blanks.
        for i in (32, 48):
            entries[i] = answer[i]
    fill(p, board, entries)
    if timed:
        # Decide between submitting and letting an identical solved board expire.
        solved = p.checkpoint()
        elapsed = OPENING - stopwatch(p)
        submit(p)
        p.label(2, 3, "NEW BEST TIME")
        require(any(has_label(p, 9, 8, f"{t//60:02}:{t%60:02}") for t in range(elapsed, elapsed+2)),
                "Time Attack result did not use elapsed solving time")
        p.restore_checkpoint(solved)

    # Let the short glow for a finished row, column or box fade first.
    p.wait(20)
    start = stopwatch(p)
    steady = p.image().crop((0, 0, 144, 144)).tobytes()
    # The retry pulses last 48 VBlanks. Sampling every 12 throughout the
    # opening catches accidental retry lighting while also checking the board.
    watched = 0
    while stopwatch(p) > 2:
        p.wait(12)
        watched += 12
        require(p.image().crop((0, 0, 144, 144)).tobytes() == steady,
                "The first Insane period changed the board lighting or artwork")
        require(watched < OPENING * 60, "The opening countdown never reached its deadline")
    require(abs(watched / 59.73 - (start - 2)) <= 1, "Opening countdown drifted")
    before_expiry = p.checkpoint()
    for _ in range(65):
        if stopwatch(p) != 2:
            break
        p.wait(1)
    require(stopwatch(p) == 1, "Opening timer skipped its last second")
    p.wait(100)
    observations = {"start_seconds": OPENING, "last_second_seen": 1,
                    "steady_board_frames_sampled": watched, "picker_kept_counting": True,
                    "pause_froze_countdown": True, "restart_restored_full_opening": True}
    if timed:
        # An already-correct grid wins even when the player lets the clock expire.
        p.label(2, 3, "NEW BEST TIME")
        p.picture("opening-timeout-solved")
        return dict(observations, correct_board_won_on_timeout=True)

    p.label(1, 3, "TIME RAN OUT")
    p.picture("opening-timeout-eight-boxes")
    goals = {"LINE GOAL": 8, "SAFE GOAL": 24, "METER GOAL": 400}
    for label, goal in goals.items():
        p.restore_checkpoint(before_expiry)
        pick_challenge(p, label, timeout_frames=150)
        p.label(1, 3, "TIME RAN OUT")
        p.label(14, 5, "8 ")
        p.label(14, 7, "0 ")
        p.label(14, 9, f"{goal} ")
    return dict(observations, first_timeout_boxes=8, first_timeout_goals=goals)


def restart_insane(p, board):
    p.returning()
    p.menu("a")
    p.label(8, 15, "INSANE")
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)


def mine_centers(p):
    # The cursor changes the corner pixels. The middle of each cell identifies
    # its tile even while the cursor is resting there. A mine shakes the
    # screen sideways for a moment; read it once it is still.
    for _ in range(60):
        if p.gb.memory[0xFF43] == 0:
            break
        p.wait(1)
    image = p.image()
    return {(x, y): image.crop((18 + 8*x, 34 + 8*y, 22 + 8*x, 38 + 8*y)).tobytes()
            for y in range(9) for x in range(9)}


def mine_move(p, source, target):
    dx, dy = target[0] - source[0], target[1] - source[1]
    for _ in range(abs(dx)):
        p.press("right" if dx > 0 else "left")
    for _ in range(abs(dy)):
        p.press("down" if dy > 0 else "up")


def mine_notice(p, reason, boxes, previous, target, timeout_frames=0):
    pick_challenge(p, "SAFE GOAL", timeout_frames)
    p.label(1, 3, reason)
    p.label(14, 5, str(boxes))
    p.label(14, 7, str(previous))
    p.label(14, 9, str(target))
    # A delayed confirmation must still open the announced minigame.
    p.wait(83)
    p.menu("a")
    p.label(2, 1, "MINESWEEPER")
    p.label(13, 4, "SAFE")
    p.label(13, 6, f"0/{target}")
    centers = mine_centers(p)
    hidden = centers[4, 4]
    opening = {pos for pos, tile in centers.items() if tile != hidden}
    require(len(opening) == 4, f"Expected four safe squares in the opening, saw {opening}")
    cx = 0 if (0, 0) in opening or (0, 8) in opening else 8
    cy = 0 if (0, 0) in opening or (8, 0) in opening else 8
    ix, iy = 1 if cx == 0 else -1, 1 if cy == 0 else -1
    require(opening == {(cx + ix * x, cy + iy * y) for y in range(2) for x in range(2)},
            f"Opening did not form a corner patch: {opening}")
    for x, y, clue in [(cx + ix, cy, "1"), (cx, cy + iy, "1"), (cx + ix, cy + iy, "2")]:
        p.label(2 + x, 4 + y, clue)
    return hidden, (cx + 2*ix, cy + 2*iy)


def check_mine_flag(p, cursor, hidden, target):
    p.press("b")
    flagged = mine_centers(p)[cursor]
    require(flagged != hidden, "Flag did not change the tile")
    p.press("a")
    p.label(13, 6, f"0/{target}")
    require(mine_centers(p)[cursor] == flagged, "Digging revealed a flagged cell")
    p.press("b")
    require(mine_centers(p)[cursor] == hidden, "Unflag did not restore the covered tile")


def mine_play(p, cursor, hidden, target, seek_mine=False):
    # Replay legal digs from a checkpoint to exercise a cascade and a mine
    # independently on each generated layout, using only visible LCD state.
    # The first mine of a round is shown and spent as a shield instead of
    # ending it. Winning play steps around it; seek_mine spends it, then
    # finds a second mine.
    score = 0
    first_cascade = 0
    require(has_label(p, 13, 12, "SHIELD"), "A Minesweeper round opened without its shield")
    shield = True
    while score < target:
        before = p.checkpoint()
        covered = {pos for pos, tile in mine_centers(p).items() if tile == hidden}
        choices = sorted(covered, key=lambda pos: (abs(pos[0]-cursor[0]) + abs(pos[1]-cursor[1]), pos))
        for index, choice in enumerate(choices):
            if index:
                p.restore_checkpoint(before)
            mine_move(p, cursor, choice)
            # A mine shakes the screen for up to half a second.
            p.press("a", 36)
            if has_label(p, 2, 15, "MINE HIT"):
                require(not shield, "A mine ended the round while the shield was up")
                if seek_mine:
                    return
                continue
            if shield and not has_label(p, 13, 12, "SHIELD"):
                require(not has_label(p, 2, 15, "CLEARED"), "A shielded mine cleared the round")
                if seek_mine:
                    shield = False
                    cursor = choice
                    p.picture("mines-shield-spent")
                    break
                continue
            # A spent shield leaves its mine on show; it is not a safe square.
            exposed = sum(tile != hidden for tile in mine_centers(p).values()) - 4 - (not shield)
            p.label(13, 6, f"{exposed}/{target}")
            require(exposed > score, "A new safe dig left the count unchanged")
            if seek_mine or (not first_cascade and exposed == score + 1):
                continue
            if not first_cascade:
                first_cascade = exposed - score
            score = exposed
            cursor = choice
            if score < target:
                # A second press on a revealed square earns nothing, unless
                # it is a digit whose mines are all shown: then it digs the
                # squares around it, which must all be safe.
                p.press("a", 36)
                require(not has_label(p, 2, 15, "MINE HIT"), "A chord dig set off a mine")
                if not has_label(p, 2, 15, "CLEARED"):
                    again = sum(tile != hidden for tile in mine_centers(p).values()) - 4 - (not shield)
                    require(again >= score, "A second press hid squares")
                    p.label(13, 6, f"{again}/{target}")
                    score = again
                else:
                    score = max(score, target)
            break
        else:
            raise AssertionError("Could not find the requested safe cascade or mine on this field")
    p.label(2, 15, "CLEARED")
    return score, first_cascade


def exercise_mines(p, board, wrong):
    # The second slot has just been created and verified to have zero records.
    p.menu("b")
    p.menu("down")
    p.menu("a")
    records(p, 0, 0)
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    p.open_level(board)
    edited = board.copy()
    first = board.index(0)
    edited[first] = wrong[first]
    fill(p, board, edited)
    mine_goal = 27
    hidden, cursor = mine_notice(p, "GRID HAS ERRORS", 9, 0, mine_goal)
    p.picture("mines-open")
    check_mine_flag(p, cursor, hidden, mine_goal)
    score, cascade = mine_play(p, cursor, hidden, mine_goal)
    p.picture("mines-cleared")
    p.wait(100)
    require(119 <= stopwatch(p) <= 120, "Mine win did not start a two-minute countdown")
    expect_grid(p, edited)
    fill(p, board, wrong)
    challenge(p, "GRID HAS ERRORS", 2, boxes=1, target=2)
    p.menu("up")
    winning_drop(p, lines=2, score=210)
    require(104 <= stopwatch(p) <= 105, "Second challenge did not start at 1:45")
    expect_grid(p, wrong)
    # Run the timer close to expiry before taking the branch-selection state.
    p.wait(102*60)
    hidden, cursor = mine_notice(p, "TIME RAN OUT", 1, 2, 7, timeout_frames=5*60)
    mine_play(p, cursor, hidden, 7, seek_mine=True)
    p.wait(100)
    p.label(1, 4, "YOU HIT A MINE")
    p.menu("a")
    p.menu("b")
    records(p, 2, 2)
    p.returning()
    p.menu("a")
    records(p, 2, 2)

    # Open another real field under Grayscale and distinguish the clue faces,
    # cursor and flag by their pixel patterns. The same scorer must start at 0.
    p.menu("up")
    p.menu("up")
    p.menu("left")
    p.label(8, 13, "GRAYSCALE")
    confirm_solo_from_setting(p)
    p.open_level(board)
    hidden, cursor = mine_notice(p, "GRID HAS ERRORS", 9, 0, mine_goal)
    p.press("b")
    require(mine_centers(p)[cursor] != hidden, "Grayscale flag had no distinct face")
    grayscale(p.image(), "Grayscale minefield and flag")
    p.picture("mines-grayscale")
    p.press("b")
    # Keep all nine boxes unfinished through six real challenges. The sixth
    # would require 37 squares without the cap.
    goals = [mine_goal, 29, 31, 33, 35, 36]
    for previous, goal in enumerate(goals):
        if previous:
            hidden, cursor = mine_notice(p, "GRID HAS ERRORS", 9, previous, goal)
        mine_play(p, cursor, hidden, goal)
        p.wait(100)
        duration = 120 - previous * 15
        require(duration - 1 <= stopwatch(p) <= duration, f"Expected {duration}s after mine win")
    return {
        "first_challenge": {"boxes": 9, "goal": mine_goal, "free_open_cells": 4,
                            "initial_score": 0, "first_cascade": cascade, "winning_count": score},
        "flag_protected_covered_cell": True,
        "timed_sudoku_retained_player_entry_after_mine_win": True,
        "mixed_sequence": ["Minesweeper", "Block Run", "Minesweeper"],
        "second_challenge": {"boxes": 1, "previous_clears": 1, "line_goal": 2},
        "timeout_challenge": {"boxes": 1, "previous_clears": 2, "safe_goal": 7},
        "mine_hit_ended_attempt": True,
        "persisted_block_best_and_lifetime": [1, 1],
        "grayscale_flag_and_numbered_clues_visible": True,
        "nine_box_goals_after_each_clear": goals,
    }


def sample_challenges(p):
    # Vary only the frame of the same Select press. Observe the unmodified
    # release ROM's actual notice each time, then restore the playing board.
    before = p.checkpoint()
    labels = {"LINE GOAL": "Block Run", "SAFE GOAL": "Minesweeper", "METER GOAL": "Prism Ski",
              "CARD GOAL": "Free Cell", "PAIR GOAL": "Mahjong"}
    counts = {name: 0 for name in labels.values()}
    for delay in range(90):
        p.restore_checkpoint(before)
        if delay:
            p.wait(delay)
        submit(p)
        matches = [name for label, name in labels.items() if has_label(p, 1, 9, label)]
        require(len(matches) == 1, f"Expected one visible challenge notice, found {matches}")
        counts[matches[0]] += 1
    p.restore_checkpoint(before)
    require(all(counts.values()), f"An Insane challenge never appeared: {counts}")
    return counts


def ski_notice(p, reason, boxes, previous, target, timeout_frames=0):
    pick_challenge(p, "METER GOAL", timeout_frames)
    p.label(1, 3, reason)
    p.label(14, 5, str(boxes))
    p.label(14, 7, str(previous))
    p.label(14, 9, str(target))
    p.wait(56)
    p.press("a", 0)
    for _ in range(50):
        if has_label(p, 1, 0, "PRISM SKI"):
            break
        p.wait(1)
    p.label(1, 0, "PRISM SKI")
    p.label(1, 1, f"000/{target:03}M")
    p.label(14, 1, "GLIDE")
    # A short READY beat precedes the run, then the controls appear.
    p.label(1, 16, "READY")
    for _ in range(80):
        if has_label(p, 1, 16, "<> STEER"):
            break
        p.wait(1)
    p.label(1, 16, "<> STEER  DN TUCK")
    p.label(1, 1, f"000/{target:03}M")


def ski_distance(p):
    patterns = {GLYPHS[str(i)]: str(i) for i in range(10)}
    pixels = p.image().load()
    digits = []
    for x in (8, 16, 24):
        ink = pixels[x, 8]
        bits = tuple(sum((16 >> col) for col in range(5)
                         if pixels[x + 1 + col, 8 + row] != ink) for row in range(7))
        require(bits in patterns, "Ski HUD displayed an incomplete digit")
        digits.append(patterns[bits])
    return int("".join(digits))


def upcoming_trees(p, top):
    pixels = p.image().load()
    occupied = set()
    for lane in range(7):
        left = 24 + 16 * lane
        # Snow occupies the largest area. Pine branches have a connected
        # dark silhouette distinct from the trail markings in every preset.
        dark = sum(sum(pixels[x,y]) < 380 for x in range(left+2, left+14)
                   for y in range(top+3,top+14))
        if dark >= 16:
            occupied.add(lane)
    require(0 < len(occupied) < 7, f"Expected a tree group at pixel row {top}: {occupied}")
    return occupied


# Course tiles: pines, slalom flags and ramps, each four tiles aligned to
# the grid and then six tiles four pixels lower (see tools/make_ski_art.py).
SKI_OBJECTS = range(8, 38)
SKI_RIDER_SLOT = 29
SKI_SKIER_SLOTS = range(33, 39, 2)


def ski_obstacles(p):
    """Top pixel rows of the pines, flags and ramps below the skier, per lane."""
    tiles = p.gb.tilemap_background
    tops = [[] for _ in range(7)]
    for lane in range(7):
        for row in range(3, 16):
            tile = tiles[3 + 2 * lane, row] % 256
            if tile in SKI_OBJECTS and (tile - 8) % 10 in (0, 4):
                tops[lane].append(row * 8 + (4 if (tile - 8) % 10 == 4 else 0))
    return tops


def ski_sprites(p):
    rider = p.gb.get_sprite(SKI_RIDER_SLOT)
    skiers = []
    for slot in SKI_SKIER_SLOTS:
        sprite = p.gb.get_sprite(slot)
        if sprite.on_screen:
            skiers.append((sprite.x - 24, sprite.y))
    return (rider.x - 24) // 16, skiers


def ski_course(p, goal):
    """Steer clear of pines, flags, ramps and other skiers until FINISH.

    Rows are judged when their top reaches the skier's top at y=40. Other
    skiers are sprites; any overlap on the ground is a crash.
    """
    steering = 0
    held = None
    steered = 3
    for frame in range(6000):
        if has_label(p, 1, 16, "FINISH"):
            break
        require(not has_label(p, 1, 16, "CRASH"), "Skier crashed despite steering clear")
        lane, skiers = ski_sprites(p)
        tops = ski_obstacles(p)
        # Steering changes lanes at once, but the rider slides across over a
        # few frames. Until it arrives, go by the lane last steered to.
        sliding = p.gb.get_sprite(SKI_RIDER_SLOT).x % 16 != 8
        if sliding:
            lane = steered
        else:
            steered = lane

        def threat(l, reach):
            return any(40 < top <= 40 + reach for top in tops[l])

        def crowded(l, below):
            return any(abs(x - 16 * l) < 15 and -15 < y - 40 < below for x, y in skiers)

        safe = [l for l in range(7) if not threat(l, 40) and not crowded(l, 40)]
        target = lane
        if lane not in safe:
            for l in sorted(safe, key=lambda l: abs(l - lane)):
                step = 1 if l > lane else -1
                path = range(lane + step, l + step, step)
                if all(not threat(n, 6) and not crowded(n, 16) for n in path):
                    target = l
                    break
        keys = []
        if target != lane:
            keys.append("right" if target > lane else "left")
        elif threat(lane, 4) or crowded(lane, 14):
            keys.append("a")
        elif not threat(lane, 64) and not crowded(lane, 72):
            keys.append("down")
        # Each new direction press steps one lane; release between steps,
        # and wait for the rider to arrive before the next step.
        if keys and keys[0] in ("left", "right") and (keys == held or sliding):
            keys = []
        if keys != held:
            for key in held or ():
                p.gb.button_release(key)
            for key in keys:
                p.gb.button_press(key)
                if key in ("left", "right"):
                    steering += 1
                    steered += 1 if key == "right" else -1
            held = keys
        p.gb.tick(1, True)
    for key in held or ():
        p.gb.button_release(key)
    p.gb.tick(1, True)
    p.label(1, 16, "FINISH")
    p.label(1, 1, f"{goal:03}/{goal:03}M")
    require(steering, "Course finished without exercising steering")
    return steering


def ski_speed_check(p):
    start = p.checkpoint()
    p.wait(30)
    glide = ski_distance(p)
    p.restore_checkpoint(start)
    p.hold(("down",), 29, lambda: p.label(14, 1, "TUCK"))
    tuck = ski_distance(p)
    require(glide > 0 and tuck > glide, f"30 frames produced {glide}m gliding and {tuck}m tucked")
    p.restore_checkpoint(start)
    trees = upcoming_trees(p, 96)
    lane = min((lane for lane in range(7) if lane not in trees), key=lambda lane: abs(lane-3))
    for _ in range(abs(lane-3)):
        p.press("left" if lane < 3 else "right")
    # Read every LCD frame across several tens transitions, including the
    # first tree group. A split old/new digit must fail instead of retrying.
    last = ski_distance(p)
    for _ in range(100):
        p.wait(1)
        current = ski_distance(p)
        require(last <= current <= last+2, "Ski HUD distance jumped or went backwards")
        last = current
    p.restore_checkpoint(start)
    return {"glide": glide, "tuck": tuck}


def exercise_ski(p, board, wrong):
    # The second profile just won six Minesweeper rounds on an unfinished
    # grayscale Sudoku. The shared modifier now makes the ski goal hit 600m.
    ski_notice(p, "GRID HAS ERRORS", 9, 6, 600)
    grayscale(p.image(), "Grayscale ski slope")
    ski_course(p, 600)
    p.wait(90)
    require(44 <= stopwatch(p) <= 45, "Late ski win did not return to the shortest timer")

    ski_notice(p, "GRID HAS ERRORS", 9, 7, 600)
    for _ in range(36):
        p.wait(5)
        if has_label(p, 1, 16, "CRASH"):
            break
    p.label(1, 16, "CRASH")
    p.wait(100)
    p.label(1, 4, "YOU HIT A TREE")
    p.menu("a")
    p.menu("b")
    records(p, 7, 9)
    p.menu("up")
    p.menu("up")
    p.menu("right")
    p.label(8, 13, "ORIGINAL")
    confirm_solo_from_setting(p)
    p.open_level(board)
    edited = board.copy()
    cell = board.index(0)
    edited[cell] = wrong[cell]
    fill(p, board, edited)
    counts = sample_challenges(p)
    ski_notice(p, "GRID HAS ERRORS", 9, 0, 450)
    speeds = ski_speed_check(p)
    p.picture("ski-slope")
    turns = ski_course(p, 450)
    p.picture("ski-finish")
    p.wait(40)
    p.label(1, 16, "FINISH")
    p.wait(55)
    require(119 <= stopwatch(p) <= 120, "First ski win did not start a two-minute timer")
    expect_grid(p, edited)
    fill(p, board, wrong)
    hidden, cursor = mine_notice(p, "GRID HAS ERRORS", 1, 1, 5)
    mine_play(p, cursor, hidden, 5)
    p.wait(100)
    require(104 <= stopwatch(p) <= 105, "Ski then mine win did not return to the 105s timer")
    expect_grid(p, wrong)
    p.wait(102*60)
    ski_notice(p, "TIME RAN OUT", 1, 2, 100, timeout_frames=5*60)
    p.wait(200)
    p.label(1, 4, "YOU HIT A TREE")
    p.menu("a")
    p.menu("b")
    records(p, 7, 11)
    p.returning()
    p.menu("a")
    records(p, 7, 11)
    return {
        "90_submit_timings": counts,
        "nine_box_opening_goal_m": 450,
        "meters_after_equal_input_frames": speeds,
        "consecutive_readable_distance_frames": 100,
        "steering_inputs_to_win": turns,
        "finish_distance_m": 450,
        "timed_sudoku_retained_player_entry_after_ski_win": True,
        "one_box_minesweeper_goal_after_ski": 5,
        "one_box_ski_goal_after_two_clears_on_timeout_m": 100,
        "grayscale_ski_goal_after_six_clears_m": 600,
        "tree_crash_ended_attempt": True,
        "persisted_challenge_best_and_lifetime": [7, 11],
    }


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
    p.label(8, 15, "SANE")
    records(p, 0, 0)
    sane_setup = p.checkpoint()
    p.menu("down")
    p.menu("down")
    p.menu("right")
    p.label(8, 11, "TIME ATTACK")
    confirm_solo_from_setting(p)
    p.open_level(board)
    require(stopwatch(p) <= 1, "Sane Time Attack did not start its stopwatch at zero")
    p.wait(18000)
    require(300 <= stopwatch(p) <= 302, "Sane Time Attack did not continue past five minutes")
    expect_grid(p, board)
    p.restore_checkpoint(sane_setup)
    p.menu("start")
    p.open_level(board)
    p.read_rail(False)
    p.wait(18000)
    p.read_rail(False)
    expect_grid(p, board)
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
    p.label(8, 15, "INSANE")
    p.picture("insane-setup")
    insane_setup = p.checkpoint()
    opening = {}
    for mode in ("Classic", "Time Attack"):
        if mode == "Time Attack":
            p.menu("up")
            p.menu("up")
            p.menu("right")
            p.label(8, 11, "TIME ATTACK")
        confirm_solo_from_setting(p)
        p.open_level(board)
        opening[mode] = opening_timeout(p, board, answer, mode == "Time Attack")
        p.restore_checkpoint(insane_setup)
    confirm_solo_from_setting(p)
    p.open_level(board)
    expect_grid(p, board)
    # Nine unfinished boxes remain nine, regardless of how many cells are blank.
    challenge(p, "GRID HAS ERRORS", 1, boxes=9, target=9)
    p.press("right")
    p.press("up")
    p.label(12, 4, "0")
    p.label(12, 7, "5")
    p.press("up")
    p.label(12, 4, "0")
    p.label(12, 7, "10")
    restart_insane(p, board)

    # A wrong digit and a blank in the same box together count once. An
    # additional blank in another box contributes exactly one more line.
    outside = [i for i, given in enumerate(board) if not given and i not in first_box]
    unfinished = answer.copy()
    unfinished[first] = next(board[i] for i in first_box if board[i])
    unfinished[second] = unfinished[outside[0]] = 0
    fill(p, board, unfinished)
    challenge(p, "GRID HAS ERRORS", 1, boxes=2, target=2)
    restart_insane(p, board)

    fill(p, board, wrong)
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
    challenge(p, "GRID HAS ERRORS", 2, boxes=1, target=2)
    second_interval = fall_interval(p)
    require(second_interval < first_interval, "Second round gravity did not speed up")
    p.menu("up")
    p.label(12, 4, "1")
    p.label(12, 7, "105")
    winning_drop(p, lines=2, score=210)
    pulses_second = timer_and_lights(p, wrong, 105, 101, [15, 30, 45, 60, 75, 90])
    # Change the grid after a clear. Timeout must count current boxes afresh.
    p.move(outside[0])
    p.press("b")
    challenge(p, "TIME RAN OUT", 3, boxes=2, target=4, timeout_frames=6 * 60)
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
    p.label(8, 15, "INSANE")
    records(p, 2, 2)

    # Finish the grid during a separate attempt and deliberately let it expire
    # without pressing Select. Timeout must recognize the solved grid.
    p.menu("start")
    p.open_level(board)
    expect_grid(p, board)
    fill(p, board, wrong)
    challenge(p, "GRID HAS ERRORS", 1, boxes=1, target=1)
    winning_drop(p, lines=1, score=105)
    for cell in (first, second):
        p.move(cell)
        p.press("a")
        Console.select_digit(p, answer[cell])
        p.press("a")
    expect_grid(p, answer)
    # A correct grid wins when the countdown ends, without a Select press.
    p.wait(122 * 60)
    p.label(10, 12, "001/160")
    p.label(10, 14, "100")
    p.menu("b")
    p.menu("b")
    p.menu("select")
    p.label(15, 7, "2")
    p.label(12, 9, "3")
    p.picture("block-records")
    p.menu("b")
    p.menu("up")
    p.menu("left")
    p.label(8, 15, "SANE")
    confirm_solo_from_setting(p)
    p.open_level(board)
    expect_grid(p, sane)

    # A new profile starts fresh, even after a cold boot on the other slot.
    p.returning()
    p.menu("down")
    p.menu("a")
    p.menu("start")
    p.label(8, 15, "SANE")
    records(p, 0, 0)
    p.menu("b")
    p.menu("up")
    p.menu("a")
    records(p, 2, 3)
    mines_result = exercise_mines(p, board, wrong)
    ski_result = exercise_ski(p, board, wrong)
    return {
        "start_from_settings_highlighted_solo_before_confirmation": True,
        "opening_deadlines": opening,
        "sane_time_attack_counts_up_past_five_minutes": True,
        "sane_classic_keeps_picker_rail_past_five_minutes": True,
        "prism_ski": ski_result,
        "minesweeper": mines_result,
        "sane_rejected_duplicate": True,
        "insane_accepted_wrong_full_grid": True,
        "correct_grid_won_on_submit_or_timeout": True,
        "first_run_line_goals_seen": [9, 2, 1],
        "within_box_swap_charged_once": True,
        "duplicate_and_blank_in_same_box_charged_once": True,
        "locked_without_clearing": {"points": 10, "lines": 0},
        "consecutive_run_box_counts": [1, 1, 2],
        "consecutive_run_line_goals": [1, 2, 4],
        "solved_unsubmitted_timeout_won": True,
        "winning_scores_displayed_before_sudoku": [105, 210],
        "measured_gravity_frames_per_row": [first_interval, second_interval],
        "timed_grid_retained_after_each_challenge": True,
        "countdowns_seconds": [120, 105],
        "dim_pulse_elapsed_seconds": [pulses_first, pulses_second],
        "timeout_triggered_third_challenge": True,
        "top_out_ended_attempt": True,
        "clears_in_two_recorded_attempts": [2, 1],
        "best_single_attempt": 2,
        "lifetime_clears": 3,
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
