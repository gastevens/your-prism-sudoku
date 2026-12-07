#!/usr/bin/env python3
"""Play Free Cell and Mahjong on a fresh copy of the supplied Game Boy Color ROM.

Both minigames are won and lost as Records practice, then won as real Insane
challenges that hand the Sudoku back, and one is lost to its clock. The
player reads the cards and tiles from the background tile map, plans moves
like a person would, and enters them with the buttons only.
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import require, shipped_boards, unique_solution, verify_rom_header
from playtest_v2 import stopwatch
from test_difficulty import (DifficultyPlayer, confirm_solo_from_setting, fill, has_label,
                             pick_challenge)

# Tile numbers from prism_cells.c and prism_mahjong.c. The engine uses the
# signed tile table, where PyBoy reports tiles 0-127 as 256-383.
RANK_TILE, SUIT_TILE = 1, 9
COLUMNS, CELLS, STACK_Y, TOP_Y, LEFT_X = 8, 4, 5, 2, 2
MJ_FONT = 194
MJ_BLANK = MJ_FONT + 44
MJ_PIP, MJ_DIM, MJ_PICK = MJ_BLANK + 1, MJ_BLANK + 4, MJ_BLANK + 9
WIDE, DEEP = 6, 4


def tile(p, x, y):
    number = p.gb.tilemap_background[x, y]
    return number - 256 if number >= 256 else number


def wait_for(p, x, y, text, frames):
    for _ in range(frames // 10):
        if has_label(p, x, y, text):
            return True
        p.wait(10)
    return has_label(p, x, y, text)


# Free Cell -----------------------------------------------------------------

def card_at(p, x, y):
    rank = tile(p, x, y) - RANK_TILE + 1
    if not 1 <= rank <= 8:
        return None
    return rank, tile(p, x + 1, y) - SUIT_TILE


def read_cells(p):
    columns = []
    for c in range(COLUMNS):
        stack = []
        for row in range(STACK_Y, 18):
            card = card_at(p, LEFT_X + 2 * c, row)
            if not card:
                break
            stack.append(card)
        columns.append(tuple(stack))
    free = tuple(card_at(p, LEFT_X + 2 * c, TOP_Y) for c in range(CELLS))
    home = [0] * 4
    for suit in range(4):
        card = card_at(p, LEFT_X + 2 * (CELLS + suit), TOP_Y)
        if card:
            require(card[1] == suit, "A home showed the wrong suit")
            home[card[1]] = card[0]
    return tuple(columns), free, tuple(home)


def red(card):
    return card[1] & 1


def fits(card, target):
    return card[0] + 1 == target[0] and red(card) != red(target)


def run_length(column):
    n = 1 if column else 0
    while n < len(column) and fits(column[-n], column[-n - 1]):
        n += 1
    return n


def capacity(state, dest):
    columns, free, _ = state
    room = 1 + sum(1 for c in free if c is None)
    for i, column in enumerate(columns):
        if i != dest and not column:
            room <<= 1
    return room


def source(state, src):
    columns, free, _ = state
    if src < COLUMNS:
        return columns[src][-1] if columns[src] else None
    return free[src - COLUMNS]


def take(state, src, count=1):
    columns, free, home = state
    columns, free = list(columns), list(free)
    if src < COLUMNS:
        moved = columns[src][len(columns[src]) - count:]
        columns[src] = columns[src][:len(columns[src]) - count]
    else:
        moved = (free[src - COLUMNS],)
        free[src - COLUMNS] = None
    return columns, free, list(home), moved


def apply(state, move):
    """The cartridge's own rules for one move, or None when it refuses."""
    src, kind, where = move
    card = source(state, src)
    if card is None:
        return None
    columns, free, home = state
    if kind == "home":
        if home[card[1]] + 1 != card[0]:
            return None
        c, f, h, _ = take(state, src)
        h[card[1]] = card[0]
    elif kind == "cell":
        if free[where] is not None or src == COLUMNS + where:
            return None
        c, f, h, moved = take(state, src)
        f[where] = moved[0]
    else:
        if src == where:
            return None
        target = columns[where]
        room = capacity(state, where)
        if src < COLUMNS:
            run = run_length(columns[src])
            if not target:
                count = min(run, room)
            else:
                count = next((n for n in range(1, run + 1)
                              if fits(columns[src][-n], target[-1])), 0)
                if count > room:
                    count = 0
            if not count:
                return None
        else:
            if target and not fits(card, target[-1]):
                return None
            count = 1
        c, f, h, moved = take(state, src, count)
        c[where] = c[where] + tuple(moved)
    return tuple(c), tuple(f), tuple(h)


def safe_home(state, card):
    """prism_cells.c's safe_home(): no card still out could need this one."""
    home = state[2]
    rank, suit = card
    if home[suit] + 1 != rank:
        return False
    if rank <= 2:
        return True
    other = (suit & 1) ^ 1
    return home[other] + 1 >= rank and home[other + 2] + 1 >= rank


def auto_home(state):
    """Safe cards fly home by themselves until none is left."""
    while True:
        for src in range(COLUMNS + CELLS):
            card = source(state, src)
            if card and safe_home(state, card):
                state = apply(state, (src, "home", None))
                break
        else:
            return state


def settled_cells(p):
    """Read the table once the cards flying home have landed."""
    state = read_cells(p)
    for _ in range(40):
        p.wait(12)
        now = read_cells(p)
        if now == state:
            return state
        state = now
    raise AssertionError("Free Cell cards kept moving")


def canonical(state):
    columns, free, home = state
    return tuple(sorted(columns)), tuple(sorted(free, key=lambda c: c or (0, 0))), home


def plan(state, goal, limit=400000):
    """Depth-first search for moves that send `goal` cards home. After each
    move, safe cards fly home as they do on the cartridge."""
    seen = set()
    path = []

    def search(state):
        if sum(state[2]) >= goal:
            return True
        key = canonical(state)
        if key in seen or len(seen) > limit:
            return False
        seen.add(key)
        # A card that can go home always does: it never hurts a short deck.
        for src in range(COLUMNS + CELLS):
            after = apply(state, (src, "home", None))
            if after:
                after = auto_home(after)
                path.append((src, "home", None))
                if search(after):
                    return True
                path.pop()
                return False
        moves = []
        for src in range(COLUMNS + CELLS):
            for dest in range(COLUMNS):
                if src < COLUMNS and not state[0][dest] and run_length(state[0][src]) == len(state[0][src]):
                    continue
                moves.append((src, "column", dest))
            if src < COLUMNS:
                empty = next((i for i, c in enumerate(state[1]) if c is None), None)
                if empty is not None:
                    moves.append((src, "cell", empty))
        for move in moves:
            after = apply(state, move)
            if after:
                after = auto_home(after)
                path.append(move)
                if search(after):
                    return True
                path.pop()
        return False

    import sys
    sys.setrecursionlimit(10000)
    require(search(state), "No plan reached the card goal")
    return path


class Cursor:
    """Walks a wrapping cursor with single presses."""

    def __init__(self, p, x, y, wide):
        self.p, self.x, self.y, self.wide = p, x, y, wide

    def go(self, x, y, deep=None):
        while self.y != y:
            if deep is None:
                self.p.press("up" if y < self.y else "down", 4)
                self.y = y
            else:
                down = (y - self.y) % deep
                self.p.press("down" if down <= deep // 2 else "up", 4)
                self.y = (self.y + (1 if down <= deep // 2 else -1)) % deep
        right = (x - self.x) % self.wide
        while self.x != x:
            self.p.press("right" if right <= self.wide // 2 else "left", 4)
            self.x = (self.x + (1 if right <= self.wide // 2 else -1)) % self.wide


def play_cells(p, goal):
    """Plan from the table once safe cards have flown home, then make each
    move and let the safe cards it frees fly home before the next."""
    cursor = Cursor(p, 0, 1, COLUMNS)
    state = settled_cells(p)
    made = 0
    for src, kind, where in plan(state, goal) if sum(state[2]) < goal else ():
        made += 1
        moved = apply(state, (src, kind, where))
        expected = auto_home(moved)
        flying = sum(expected[2]) - sum(moved[2])
        cursor.go(src if src < COLUMNS else src - COLUMNS, 1 if src < COLUMNS else 0)
        if kind == "home":
            p.press("b", 4)
        else:
            p.press("a", 4)
            cursor.go(where, 1 if kind == "column" else 0)
            p.press("a", 4)
        if sum(expected[2]) >= goal:
            # The goal ends the round, perhaps as a freed card flies home.
            if flying:
                p.wait(10 * flying + 6)
            break
        # One safe card flies home every ten frames, once the hand is empty.
        if flying:
            p.wait(10 * flying + 6)
        state = read_cells(p)
        require(state == expected, f"Free Cell move {src}->{kind} {where} left {state}, expected {expected}")
    return made


# Mahjong ---------------------------------------------------------------------

def read_mahjong(p):
    places = {}
    for place in range(WIDE * DEEP):
        x, y = 1 + 3 * (place % WIDE), 3 + 3 * (place // WIDE)
        if tile(p, x, y) == MJ_BLANK:
            continue
        pip = tile(p, x, y + 2)
        face = tuple(tile(p, x + i % 2, y + i // 2) for i in range(4))
        places[place] = (face, MJ_PIP <= pip < MJ_PIP + 3 or pip == MJ_PICK)
    return places


def play_mahjong(p, goal):
    cursor = Cursor(p, 2, 1, WIDE)
    pairs = 0
    shuffles = 0
    while pairs < goal:
        places = read_mahjong(p)
        free = [place for place, (_, open_) in places.items() if open_]
        match = next(((a, b) for i, a in enumerate(free) for b in free[i + 1:]
                      if places[a][0] == places[b][0]), None)
        require(match, "Mahjong showed no free pair to take")
        for place in match:
            cursor.go(place % WIDE, place // WIDE, DEEP)
            p.press("a", 4)
        pairs += 1
        # A matched pair flickers for 18 frames before it is taken.
        p.wait(20)
        # A shuffle can hold the game for most of a second before it redraws
        # anything, so first wait for the board to change, then for it to settle.
        settled = read_mahjong(p)
        for _ in range(60):
            if settled != places:
                break
            p.wait(5)
            settled = read_mahjong(p)
        for _ in range(30):
            p.wait(10)
            now = read_mahjong(p)
            if now == settled:
                break
            settled = now
        if pairs < goal:
            p.label(15, 1, f"{pairs:02}/{goal:02}")
            shuffles += has_label(p, 1, 16, "NO PAIRS  SHUFFLED")
    return shuffles


# Runs ------------------------------------------------------------------------

def practice(p):
    p.menu("select")
    for _ in range(3):
        p.menu("right")
    p.label(1, 16, "< FREE CELL >")
    records = p.checkpoint()

    p.press("a", 0)
    require(wait_for(p, 1, 0, "FREE CELL", 120), "Practice did not open Free Cell")
    p.label(2, 1, "CELLS")
    p.label(15, 1, "00/09")
    p.label(15, 0, "2:12")
    p.picture("free-cell")
    moves = play_cells(p, 9)
    p.label(1, 0, "CLEARED")
    p.picture("free-cell-cleared")
    require(wait_for(p, 10, 15, "CLEARED", 200), "A finished Free Cell practice did not report CLEARED")
    p.label(1, 16, "< FREE CELL >")

    p.restore_checkpoint(records)
    p.press("a", 0)
    require(wait_for(p, 1, 0, "FREE CELL", 120), "Practice did not open Free Cell again")
    p.wait(132 * 60)
    p.label(1, 0, "TIME UP")
    p.label(15, 0, "0:00")
    require(wait_for(p, 10, 15, "TRY AGAIN", 200), "An unplayed Free Cell practice did not time out")

    p.menu("right")
    p.label(1, 16, "< MAHJONG >")
    p.press("a", 0)
    require(wait_for(p, 1, 0, "MAHJONG", 120), "Practice did not open Mahjong")
    p.label(9, 1, "PAIRS")
    p.label(15, 1, "00/06")
    p.label(15, 0, "1:06")
    p.label(1, 16, "A MATCH   B DROP")
    p.picture("mahjong")
    play_mahjong(p, 6)
    p.label(1, 0, "CLEARED")
    p.picture("mahjong-cleared")
    require(wait_for(p, 10, 15, "CLEARED", 200), "A finished Mahjong practice did not report CLEARED")
    p.label(1, 16, "< MAHJONG >")
    p.label(10, 15, "CLEARED")

    # Down picks the size: 1, 3, 6 or 9 boxes, or a full game. Only a full
    # game sets the best, shown beside PRACTICE.
    sizes = []
    for _ in range(5):
        p.menu("down")
        sizes.append(next(t for t in ("1 BOX", "3 BOXES", "6 BOXES", "9 BOXES", "FULL") if has_label(p, 11, 17, t)))
    require(sizes == ["6 BOXES", "9 BOXES", "FULL", "1 BOX", "3 BOXES"], f"Down stepped sizes {sizes}")
    p.label(10, 15, "BEST -:--")
    for _ in range(3):
        p.menu("down")
    p.label(11, 17, "FULL")
    p.press("a", 0)
    require(wait_for(p, 1, 0, "MAHJONG", 120), "A full Mahjong practice did not open")
    p.label(15, 1, "00/18")
    play_mahjong(p, 18)
    require(wait_for(p, 10, 15, "NEW BEST", 200), "A full Mahjong practice did not report a new best")
    p.picture("mahjong-new-best")
    p.menu("right")
    p.menu("left")
    p.label(10, 15, "BEST ")
    require(not has_label(p, 10, 15, "BEST -:--"), "The Mahjong best was not kept")
    p.menu("right")
    p.label(1, 16, "< MINESWEEPER >")
    p.label(10, 15, "BEST -:--")
    p.menu("b")
    return {"free_cell_goal": 9, "free_cell_moves": moves, "mahjong_goal": 6,
            "free_cell_timeout": "TRY AGAIN", "sizes": sizes, "mahjong_full_best": True}


def notice(p, kind, boxes, previous, goal, title):
    pick_challenge(p, kind)
    p.label(1, 3, "GRID HAS ERRORS")
    p.label(14, 5, str(boxes))
    p.label(14, 7, str(previous))
    p.label(14, 9, str(goal))
    p.picture(kind.lower().replace(" ", "-"))
    p.wait(56)
    p.press("a", 0)
    require(wait_for(p, 1, 0, title, 60), f"{title} did not open within a second")


def insane(p):
    board = shipped_boards()[0]
    answer = unique_solution(board)
    p.menu("up")
    p.menu("right")
    p.label(8, 15, "INSANE")
    confirm_solo_from_setting(p)
    p.open_level(board)
    first = board.index(0)
    edited = board.copy()
    edited[first] = answer[first] % 9 + 1
    fill(p, board, edited)

    notice(p, "CARD GOAL", 9, 0, 27, "FREE CELL")
    p.label(15, 0, "4:36")
    moves = play_cells(p, 27)
    p.wait(90)
    require(119 <= stopwatch(p) <= 120, "A Free Cell win did not return to a two-minute timer")

    notice(p, "PAIR GOAL", 9, 1, 18, "MAHJONG")
    p.label(15, 0, "2:18")
    shuffles = play_mahjong(p, 18)
    p.wait(90)
    require(104 <= stopwatch(p) <= 105, "A Mahjong win did not return to the 105s timer")

    notice(p, "CARD GOAL", 9, 2, 31, "FREE CELL")
    p.wait(308 * 60)
    p.label(1, 0, "TIME UP")
    p.wait(100)
    p.label(1, 4, "THE CLOCK RAN OUT")
    p.picture("free-cell-ended")
    return {"free_cell": {"goal": 27, "moves": moves, "timer_after_s": 120},
            "mahjong": {"goal": 18, "shuffles": shuffles, "timer_after_s": 105},
            "timeout_end_page": "THE CLOCK RAN OUT"}


def exercise(p):
    p.menu("start")
    p.menu("a")
    return {"practice": practice(p), "insane": insane(p), "keys": p.keys}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parents[1] / "verification/card-minis")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="prism-cards-") as temp:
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
