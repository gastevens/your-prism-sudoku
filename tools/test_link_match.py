#!/usr/bin/env python3
"""Drive two copies of a Prism Sudoku ROM over SameBoy's emulated serial pins.

Use the project's PyBoy/Pillow Python environment, a SameBoy source checkout,
a compatible open boot ROM, and a C compiler. See verification/link/README.md.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from PIL import Image, ImageChops
from playtest import STARTER_FIRST, Console, require, shipped_boards, unique_solution
from playtest_v2 import stopwatch
from test_daily import daily_seed, remix
from test_difficulty import expect_grid

HERE = Path(__file__).resolve().parent
KEYS = {"right": 1, "left": 2, "up": 4, "down": 8, "a": 16, "b": 32,
        "select": 64, "start": 128, None: 0}


def build_core(source, output):
    subprocess.run([
        os.environ.get("CC", "cc"), "-shared", "-fPIC", "-O2", "-std=gnu11",
        "-D_GNU_SOURCE", "-DGB_INTERNAL", '-DGB_VERSION="test"',
        '-DGB_COPYRIGHT_YEAR="2026"', "-I", str(source),
        str(HERE / "test_link_cable.c"), *sorted((source / "Core").glob("*.c")),
        "-lm", "-o", str(output),
    ], check=True)


class Pair:
    def __init__(self, library, rom, boot):
        self.lib = C.CDLL(str(library))
        self.lib.pair_pixels.restype = C.c_void_p
        self.lib.pair_clock_edges.restype = C.c_uint32
        self.lib.pair_connect.argtypes = [C.c_bool]
        self.lib.pair_start.argtypes = [C.c_char_p, C.c_char_p]
        require(self.lib.pair_start(os.fsencode(rom), os.fsencode(boot)) == 0,
                "SameBoy could not open the ROM or bootstrap")
        self.frame = 0
        self.recording = None
        self.players = [Player(self, i) for i in range(2)]
        self.advance(265)

    def advance(self, frames, key0=None, key1=None):
        while frames:
            step = frames if self.recording is None else min(frames, self.next_capture - self.frame)
            self.lib.pair_frames(KEYS[key0], KEYS[key1], step)
            self.frame += step
            frames -= step
            if self.recording is not None and self.frame == self.next_capture:
                self.recording.append(self.image())
                self.next_capture += 3

    def start_recording(self):
        self.recording = [self.image()]
        self.next_capture = self.frame + 3

    def save_recording(self, path):
        self.recording[0].save(path, save_all=True, append_images=self.recording[1:],
                               duration=50, loop=0, optimize=True)
        self.recording = None

    def press(self, key0=None, key1=None, settle=5):
        self.advance(3, key0, key1)
        self.advance(settle)

    def both(self, key, settle=38):
        self.press(key, key, settle=settle)

    def image(self):
        image = Image.new("RGB", (320, 144))
        for i, player in enumerate(self.players):
            image.paste(player.image(), (i * 160, 0))
        return image

    def screenshot(self, path):
        self.image().save(path)

    def close(self):
        self.lib.pair_stop()


class Player(Console):
    def __init__(self, pair, side):
        self.pair, self.side = pair, side
        self.cursor = 0

    def image(self):
        data = C.string_at(self.pair.lib.pair_pixels(self.side), 160 * 144 * 4)
        return Image.frombytes("RGBA", (160, 144), data).convert("RGB")

    def press(self, key, settle=5):
        keys = [None, None]
        keys[self.side] = key
        self.pair.press(*keys, settle=settle)

    def wait(self, frames=40):
        self.pair.advance(frames)

    def enter(self, cell, digit):
        # A match redraws its effects for several frames after the picker
        # opens. The picker often opens on the right piece now, so let that
        # redraw finish before the second A, or the game sees one long press.
        self.move(cell)
        self.press("a", settle=12)
        self.select_digit(digit)
        self.press("a")


def in_tab(x, y):
    """The lower-left corner of a cell, where the same-piece tab sprite sits."""
    return y >= 8 and x <= 6 and x <= y - 7


def cells_changed(before, after, ignore_tabs=False):
    diff = ImageChops.difference(before, after)
    changed = set()
    for cell in range(81):
        face = diff.crop(cell_rect(cell))
        if ignore_tabs:
            face = face.load()
            if any(face[x, y] != (0, 0, 0) for y in range(16) for x in range(16) if not in_tab(x, y)):
                changed.add(cell)
        elif face.getbbox():
            changed.add(cell)
    return changed


def cell_rect(cell):
    y, x = divmod(cell, 9)
    return (16 * x, 16 * y, 16 * x + 16, 16 * y + 16)


def crop_board(player):
    return player.image().crop((0, 0, 144, 144))


def choose_link_roles(pair):
    pair.both("right")
    pair.press("a", "start", settle=38)
    for player in pair.players:
        player.label(1, 3, "HOST ON ONE SYSTEM")
    pair.press(None, "down", settle=38)


def expect_play_choice(player, link):
    player.label(2, 7, "SOLO PLAY")
    player.label(12, 7, "LINK 2P")
    player.label(1, 7, " " if link else ">")
    player.label(11, 7, ">" if link else " ")


def open_lobby(pair, out=None):
    host, solo = pair.players
    pair.both("start")
    pair.both("a")
    for player in pair.players:
        expect_play_choice(player, link=False)
    pair.both("right")
    # A held direction may repeat; it must only highlight Link.
    pair.advance(120, "right", "right")
    pair.advance(38)
    for player in pair.players:
        expect_play_choice(player, link=True)

    # Start on a settings row brings the player back to Solo for confirmation.
    pair.press(None, "down", settle=38)
    pair.press(None, "start", settle=38)
    expect_play_choice(solo, link=False)
    if out is not None:
        pair.screenshot(out / "play-choices.png")
    pair.press("a", "start", settle=38)
    host.label(1, 3, "HOST ON ONE SYSTEM")
    solo.label(1, 16, "A PLAY     B SETUP")
    # A new profile opens on Starter; step down to Dawn 001 for the solo game.
    solo.label(1, 12, "S01", large=True)
    pair.press(None, "down", settle=38)
    solo.label(1, 12, "001", large=True)
    pair.advance(180)
    idle_edges = [pair.lib.pair_clock_edges(i) for i in range(2)]
    require(idle_edges == [0, 0], f"Serial clock started before confirming a role: {idle_edges}")

    # A real host is now polling the cable while the peer plays solo.
    pair.both("a", settle=180)
    host.label(1, 4, "HOST READY")
    board = shipped_boards()[0]
    solo.board(board, "Solo game with a waiting host")
    cell = board.index(0)
    solo.cursor = cell
    entered = board.copy()
    entered[cell] = unique_solution(board)[cell]
    solo.enter(cell, entered[cell])
    solo.board(entered, "Solo move with a waiting host")
    solo.press("b")
    solo.board(board, "Solo erase with a waiting host")
    peer_edges = [pair.lib.pair_clock_edges(i) for i in range(2)]
    require(peer_edges[0] > 0 and peer_edges[1] == 0, f"Unexpected cable clock: {peer_edges}")
    pair.press("b", "start", settle=38)
    pair.press("b", "down", settle=38)
    # Sane Classic pauses with Resume, Check, Next step, Fill notes, Restart,
    # then Level select.
    for _ in range(4):
        pair.press(None, "down", settle=38)
    expect_play_choice(host, link=False)
    pair.press(None, "a", settle=38)
    pair.press(None, "b", settle=38)
    expect_play_choice(solo, link=False)
    pair.both("right")
    pair.both("left")
    for player in pair.players:
        expect_play_choice(player, link=False)
    choose_link_roles(pair)
    return {"clock_edges_before_confirming_role": idle_edges,
            "solo_played_with_waiting_host": True,
            "settings_shortcut_and_returns_focused_solo": True}


def wait_until(pair, condition, max_frames, message):
    for _ in range(max_frames):
        if condition():
            return pair.frame
        pair.advance(1)
    raise AssertionError(message)


def has_timer(player):
    try:
        return 0 < stopwatch(player) <= 300
    except AssertionError:
        return False


def launch(pair):
    host, guest = pair.players
    pair.press("a", None, settle=90)
    pair.press(None, "a")
    wait_until(pair, lambda: all(has_timer(p) for p in pair.players), 480,
               "Both systems did not reach a five-minute match")
    pair.advance(8)
    first = shipped_boards()[0]
    for player in (host, guest):
        expect_grid(player, first)
        player.cursor = first.index(0)
    clocks = [stopwatch(p) for p in pair.players]
    require(all(298 <= t <= 300 for t in clocks) and abs(clocks[0] - clocks[1]) <= 1,
            f"Clocks at start: {clocks}")
    return clocks


def set_entry(player, grid, cell, solution):
    player.enter(cell, solution[cell])
    grid[cell] = solution[cell]


def verify_scorch(guest, before, burned, grid, cross):
    """Check the actual colors, ash texture, and surviving digit on every locked face."""
    neutral = {}
    for shade in range(32):
        rgba = guest.pair.lib.pair_gray(guest.side, shade)
        neutral[tuple((rgba >> shift) & 255 for shift in (0, 8, 16))] = shade
    require(cells_changed(before, burned) == cross, "Scorch extended outside the locked cross")
    lcd = burned.load()
    for cell in sorted(cross):
        prior = before.crop(cell_rect(cell))
        face = burned.crop(cell_rect(cell))
        # The same-piece corner tab is a sprite over the lower-left corner of
        # every copy of the cursor's piece, scorched or not. Leave it out.
        colors = {face.getpixel((x, y)) for y in range(16) for x in range(16) if not in_tab(x, y)}
        require(colors <= neutral.keys(), f"Cell {cell} retained colored pixels while scorched: {colors - neutral.keys()}")
        shades = {neutral[c] for c in colors}
        require(len(shades) >= 3 and max(shades) - min(shades) >= 10,
                f"Cell {cell} lacks contrasting gray ash: {shades}")
        # Broken edges must be visible on both empty and filled squares.
        # Look for contrasting marks on a part of the previously uniform fill.
        _, original_fill = max(prior.getcolors())
        original, ash = prior.load(), face.load()
        fill_shades = {neutral[ash[x, y]] for y in range(16) for x in range(16)
                       if original[x, y] == original_fill and not in_tab(x, y)}
        require(max(fill_shades) - min(fill_shades) >= 5,
                f"Formerly flat cell {cell} lacks a contrasting ash texture")
        for y in (0, 8):
            for x in (0, 8):
                quad = (x, y, x + 8, y + 8)
                require(prior.crop(quad).tobytes() != face.crop(quad).tobytes(),
                        f"Cell {cell} retained its original quadrant at {x},{y}")
        if grid[cell]:
            require(any(guest.cell_digit(cell, lcd, ink) == grid[cell] for ink in colors),
                    f"The scorched glyph in cell {cell} no longer reads as {grid[cell]}")


def test_attack(pair, out):
    # The bottom left of the central box is R6C4. It sends a four-way blast
    # across two edges of the box and onto both filled and empty peer cells.
    host, guest = pair.players
    first = shipped_boards()[0]
    sol = unique_solution(first)
    host_grid, guest_grid = first.copy(), first.copy()
    drop = 48
    armed_row, armed_col, editable = 46, 75, 0
    for cell in (armed_row, armed_col, editable):
        set_entry(guest, guest_grid, cell, sol)
    guest.move(armed_row)
    set_entry(host, host_grid, 32, sol)
    host.move(drop)
    host.press("a")
    host.select_digit(sol[drop])
    base = crop_board(guest)
    snapshots, flames = [], {}
    planted = detonation = None
    cross = {i for i in range(81) if i // 9 == drop // 9 or i % 9 == drop % 9}
    ends = {45, 53, 3, 75}
    pair.start_recording()
    pair.press("a", None, settle=0)
    host_grid[drop] = sol[drop]
    for offset in range(230):
        if offset < 112:
            snapshots.append(crop_board(host))
        visible = cells_changed(base, crop_board(guest))
        if planted is None and visible == {drop}:
            planted = pair.frame
            pair.screenshot(out / "fuse.png")
        if visible - {drop} and detonation is None:
            detonation = pair.frame
        if detonation is not None:
            require(visible <= cross, f"Blast changed an unrelated cell: {visible - cross}")
            for cell in cross:
                tile = pair.lib.pair_tile(1, cell)
                # Tile 168 starts a horizontal flame, 172 a vertical one,
                # and 176 the origin flare. The effect artwork uses bank 1.
                expected = 168 if cell // 9 == drop // 9 else 172
                if cell == drop:
                    expected = 176
                if tile == (256 + expected) and cell not in flames:
                    flames[cell] = pair.frame
            if pair.frame - detonation == 9:
                pair.screenshot(out / "blast.png")
            if pair.frame - detonation >= 38:
                require(visible == cross, "All seventeen cells must visibly remain locked")
                break
        pair.advance(1)
    require(planted is not None and detonation is not None, "The fuse or detonation never appeared")
    require(110 <= detonation - planted <= 130,
            f"Fuse lasted {detonation - planted} frames")
    require(set(flames) == cross, f"Missing flame tiles at {cross - set(flames)}")
    for end in ends:
        stride = (1 if end > drop else -1) * (1 if end // 9 == drop // 9 else 9)
        route = list(range(drop, end + stride, stride))
        # A draw spans the LCD refresh: the tilemap can expose the upper
        # neighbor one sample before its lower neighbor in the same wave.
        require(all(flames[a] <= flames[b] + 1 for a, b in zip(route, route[1:])),
                f"Flame timings along {route}: {[flames[i] - detonation for i in route]}")
        require(flames[end] > flames[drop], "Flames did not propagate out from the origin")
    scorched = crop_board(guest)
    verify_scorch(guest, base, scorched, guest_grid, cross)
    pair.screenshot(out / "scorched.png")
    # With the sender parked, compare the animation frames to its completed
    # resting board. Every change must belong to the solved box perimeter.
    normal = crop_board(host)
    box = {r * 9 + c for r in range(3, 6) for c in range(3, 6)}
    rim = box - {40}
    # Corner tabs on copies of the sender's piece may come and go meanwhile.
    frames = [cells_changed(normal, sample, ignore_tabs=True) for sample in snapshots]
    visited = set.union(*frames)
    require(rim <= visited and visited <= box,
            f"Sender perimeter animation visited cells {sorted(visited)}")
    order, starts = [], []
    for frame, changed in enumerate(frames):
        if len(changed) == 1:
            cell = next(iter(changed))
            if not order or order[-1] != cell:
                order.append(cell)
                starts.append(frame)
    require(order == [30, 31, 32, 41, 50, 49, 48, 39] * 2,
            f"The box sweep ran in the wrong order: {order}")
    require(all(4 <= b - a <= 8 for a, b in zip(starts, starts[1:])),
            f"Unexpected timing between highlight positions: {starts}")
    sweep_duration = 1 + max(i for i, changed in enumerate(frames) if changed) - starts[0]
    require(90 <= sweep_duration <= 100, f"Two border laps lasted {sweep_duration} frames")
    guest.press("b")
    guest.move(armed_col)
    guest.press("b")
    guest.move(editable)
    guest.press("b")
    guest_grid[editable] = 0
    guest.move(armed_row)
    pair.advance(max(0, detonation + 270 - pair.frame))
    require(cells_changed(scorched, crop_board(guest)) == {editable},
            "Scorched cells changed appearance before their lock expired")
    wait_until(pair, lambda: cells_changed(base, crop_board(guest)) == {editable},
               330, "Blast overlay did not expire")
    expiry = pair.frame
    require(280 <= expiry - detonation <= 320,
            f"Blast remained visible for {expiry - detonation} frames")
    expect_grid(guest, guest_grid)
    pair.advance(15)
    pair.save_recording(out / "box-attack.gif")
    guest.press("b")
    guest_grid[armed_row] = 0
    guest.move(armed_col)
    guest.press("b")
    guest_grid[armed_col] = 0
    expect_grid(guest, guest_grid)
    return host_grid, guest_grid, {
        "fuse_frames": detonation - planted,
        "blast_frames": expiry - detonation,
        "flame_end_frames": {str(i): flames[i] - flames[drop] for i in sorted(ends)},
        "clockwise_box_cells": order,
        "two_lap_frames": sweep_duration,
        "scorched_cells": len(cross),
        "restored_cells": len(cross),
    }


def label_visible(player, x, y, text):
    try:
        player.label(x, y, text)
        return True
    except AssertionError:
        return False


def rematch(pair):
    pair.both("b")
    for player in pair.players:
        expect_play_choice(player, link=False)
    choose_link_roles(pair)
    return launch(pair)


def clock_check(pair):
    before = [stopwatch(p) for p in pair.players]
    # START in a cable game must leave its common clock running.
    pair.both("start", settle=180)
    after = [stopwatch(p) for p in pair.players]
    require(abs(after[0] - after[1]) <= 1, f"Clocks drifted: {after}")
    require(all(2 <= a - b <= 4 for a, b in zip(before, after)),
            f"Unexpected change across three seconds: {before} to {after}")
    return after


def finish(pair, labels, stats):
    left = stopwatch(pair.players[0])
    pair.advance(max(0, int((left - 1) * 59.7275)))
    wait_until(pair, lambda: all(label_visible(p, 1, 4, label)
                                 for p, label in zip(pair.players, labels)),
               420, f"Missing final verdicts {labels}")
    # Let both LCDs finish drawing the scorecard, including its bottom half.
    pair.advance(24)
    for p, ((ours, points), (theirs, other_points)) in zip(pair.players, (stats, stats[::-1])):
        p.label(8, 9, str(ours))
        p.label(14, 9, str(theirs))
        p.label(8, 11, str(points))
        p.label(14, 11, str(other_points))


def overlap(pair):
    """Two boxes finish on column four, with independent scorched rows."""
    host, guest = pair.players
    givens = shipped_boards()[0]
    solution = unique_solution(givens)
    before = crop_board(guest)
    for cell in (32, 5, 13, 14):
        host.enter(cell, solution[cell])
    host.enter(48, solution[48])
    host.enter(12, solution[12])
    column = set(range(3, 81, 9))
    first = column | set(range(45, 54))
    second = column | set(range(9, 18))
    both = first | second
    # Let both advancing flames finish before examining their overlapping ash.
    pair.advance(210)
    verify_scorch(guest, before, crop_board(guest), givens, both)
    wait_until(pair, lambda: cells_changed(before, crop_board(guest)) == second,
               300, "The first scorched row did not restore independently")
    verify_scorch(guest, before, crop_board(guest), givens, second)
    wait_until(pair, lambda: crop_board(guest).tobytes() == before.tobytes(),
               200, "Overlapping locks did not restore the entire original board")


def race_seed(session, puzzle):
    """Mirror race_grid: puzzle counts from 0 within a race."""
    return daily_seed(((session << 8) + puzzle + 1) & 0xFFFF)


def shows_grid(player, grid):
    try:
        expect_grid(player, grid)
    except AssertionError:
        return False
    return True


def race_options(pair, out):
    """The host picks a remixed Tide race, then a shipped Starter race."""
    host, guest = pair.players
    boards = shipped_boards()
    pair.both("b")
    choose_link_roles(pair)
    host.label(1, 11, "< DAWN 001 >")
    guest.label(1, 11, "HOST PICKS RACE")
    for label in ("< DAWN REMIX >", "< TIDE 033 >", "< TIDE REMIX >"):
        host.press("right", settle=38)
        host.label(1, 11, label)
    pair.screenshot(out / "race-options.png")
    pair.press("a", None, settle=90)
    pair.press(None, "a")
    wait_until(pair, lambda: all(has_timer(p) for p in pair.players), 480,
               "A Tide remix race did not start on both systems")
    pair.advance(8)
    # The session byte is random, so find the remix the screen shows. Only
    # one session's Tide 033 remix should match, and both systems show it.
    tide = boards[32]
    answer = list(unique_solution(tide))
    matches = [s for s in range(1, 128) if shows_grid(host, remix(tide, answer, race_seed(s, 0))[0])]
    require(len(matches) == 1, f"Expected one session to explain the host's grid, found {matches}")
    session = matches[0]
    givens, solution = remix(tide, answer, race_seed(session, 0))
    require(givens != tide, "The remixed race showed the shipped Tide 033")
    for player in pair.players:
        expect_grid(player, givens)
        player.cursor = givens.index(0)
    pair.screenshot(out / "race-remix.png")
    # Solving it moves the host on to the next remix, of Tide 034.
    grid = givens.copy()
    for cell in [i for i, digit in enumerate(givens) if not digit]:
        set_entry(host, grid, cell, solution)
    nxt = boards[33]
    following = remix(nxt, list(unique_solution(nxt)), race_seed(session, 1))[0]
    wait_until(pair, lambda: shows_grid(host, following), 400,
               "The host did not move on to the next remixed puzzle")
    host.cursor = following.index(0)
    finish(pair, ["YOU WIN", "YOU LOSE"], [(1, 90), (0, 0)])

    # The choice is kept between rematches. Left wraps from Dawn to Starter.
    pair.both("b")
    choose_link_roles(pair)
    host.label(1, 11, "< TIDE REMIX >")
    for label in ("< TIDE 033 >", "< DAWN REMIX >", "< DAWN 001 >", "< STARTER REMIX >", "< STARTER S01 >"):
        host.press("left", settle=38)
        host.label(1, 11, label)
    # Select on the host steps the race length: 5, 10, then 3 minutes.
    host.label(1, 12, "05:00  MOST SOLVED")
    guest.label(1, 12, "MOST SOLVED WINS")
    for length in ("10:00", "03:00"):
        host.press("select", settle=38)
        host.label(1, 12, length + "  MOST SOLVED")
    pair.screenshot(out / "race-length.png")
    pair.press("a", None, settle=90)
    pair.press(None, "a")
    wait_until(pair, lambda: all(has_timer(p) for p in pair.players), 480,
               "A Starter race did not start on both systems")
    pair.advance(8)
    short = [stopwatch(p) for p in pair.players]
    require(all(178 <= t <= 180 for t in short) and abs(short[0] - short[1]) <= 1,
            f"A three-minute race started at {short}")
    for player in pair.players:
        expect_grid(player, boards[STARTER_FIRST])
        player.cursor = boards[STARTER_FIRST].index(0)
    pair.screenshot(out / "race-starter.png")
    finish(pair, ["DRAW", "DRAW"], [(0, 0), (0, 0)])
    return {"remix_race": "Tide 033 and 034 remixed from the session byte on both systems",
            "remix_session_candidates": len(matches), "starter_race": "S01 shipped on both systems",
            "race_choice_kept_between_rematches": True, "three_minute_race_start_seconds": short}


def exercise(pair, out):
    host, guest = pair.players
    choices = open_lobby(pair, out)
    start = launch(pair)
    clocks = clock_check(pair)
    host_grid, guest_grid, timing = test_attack(pair, out)
    first = shipped_boards()[0]
    solution = unique_solution(first)
    # Send a fresh attack back the other way, at the top-right of the same box.
    set_entry(guest, guest_grid, 48, solution)
    guest.move(32)
    guest.press("a")
    guest.select_digit(solution[32])
    base = crop_board(host)
    guest.press("a")
    wait_until(pair, lambda: cells_changed(base, crop_board(host)) == {32},
               120, "Guest completion did not send a bomb at R4C6 to the host")
    pair.advance(450)
    expect_grid(host, host_grid)
    # Erasing and replacing a scored cell should never award the same box twice.
    guest.press("b")
    set_entry(guest, guest_grid, 32, solution)
    pair.advance(100)
    # The host's same-piece tabs blink, so only the faces are compared.
    require(not cells_changed(base, crop_board(host), ignore_tabs=True),
            "A previously won box sent a second bomb")

    remaining = [cell for cell, value in enumerate(host_grid) if not value]
    for cell in remaining[:-1]:
        set_entry(host, host_grid, cell, solution)
    last = remaining[-1]
    require(last == 80, "Test expects the last open cell in the lower right box")
    host.move(last)
    host.press("a")
    host.select_digit(solution[last])
    pair.advance(3, "a")
    perimeter = [60, 61, 62, 71, 80, 79, 78, 69]
    final_order = []
    for _ in range(112):
        # Box 8 uses highlight tiles starting at 32 in VRAM bank 1.
        marked = [i for i in perimeter if pair.lib.pair_tile(0, i) == 256 + 32]
        if len(marked) == 1 and final_order[-1:] != marked:
            final_order.extend(marked)
        pair.advance(1)
    require(final_order == perimeter * 2,
            f"Final box changed to the next puzzle before its second lap: {final_order}")
    expect_grid(host, shipped_boards()[1])
    finish(pair, ["YOU WIN", "YOU LOSE"], [(1, 90), (0, 10)])
    pair.screenshot(out / "puzzles-win.png")

    rematch(pair)
    # Detonation must cancel a picker that was already open on a threatened
    # row. Trying to commit the staged digit during the freeze leaves it blank.
    host.move(33)
    host.press("a")
    host.select_digit(solution[33])
    for cell in (48, 32):
        guest.enter(cell, solution[cell])
    wait_until(pair, lambda: has_timer(host), 220, "The blast did not close an open picker")
    host.press("a")
    pair.advance(340)
    expect_grid(host, first)
    finish(pair, ["YOU LOSE", "YOU WIN"], [(0, 0), (0, 10)])
    pair.screenshot(out / "score-tiebreak.png")

    rematch(pair)
    finish(pair, ["DRAW", "DRAW"], [(0, 0), (0, 0)])
    pair.screenshot(out / "draw.png")

    rematch(pair)
    pair.lib.pair_connect(False)
    wait_until(pair, lambda: all(label_visible(p, 1, 4, "LINK LOST") for p in pair.players),
               720, "Pulling the cable did not end the match on both screens")
    pair.advance(20)
    pair.screenshot(out / "unplugged.png")
    pair.lib.pair_connect(True)
    rematch(pair)
    overlap(pair)
    # The host scored both boxes in the overlap; it wins on box score.
    finish(pair, ["YOU WIN", "YOU LOSE"], [(0, 20), (0, 0)])
    options = race_options(pair, out)
    edges = [pair.lib.pair_clock_edges(i) for i in range(2)]
    require(edges[0] > 1000 and edges[1] == 0, f"Expected one internal serial clock: {edges}")
    return {
        "play_choices": choices, "start_seconds": start, "after_three_seconds": clocks, **timing,
        "host_solved_score": [1, 90], "guest_box_score": [0, 10], "final_box_laps": 2,
        "detonation_cancelled_picker": True, "box_replay_awarded_once": True,
        "guest_score_tiebreak": True, "draw": True,
        "disconnect_and_rematch": True, "overlapping_locks_restored": True,
        "serial_clock_edges": edges, **options,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--sameboy", required=True, type=Path)
    parser.add_argument("--boot", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as scratch:
        library = Path(scratch) / "paired.so"
        rom = Path(scratch) / args.rom.name
        rom.write_bytes(args.rom.read_bytes())
        build_core(args.sameboy, library)
        pair = Pair(library, rom, args.boot)
        try:
            report = exercise(pair, args.output)
        except BaseException:
            pair.screenshot(args.output / "failure.png")
            raise
        finally:
            pair.close()
        report["rom_sha256"] = hashlib.sha256(rom.read_bytes()).hexdigest()
        report["sameboy_revision"] = subprocess.check_output(
            ["git", "-C", str(args.sameboy), "rev-parse", "HEAD"], text=True).strip()
        (args.output / "results.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
