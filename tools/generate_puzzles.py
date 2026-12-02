#!/usr/bin/env python3
"""Build or verify the cartridge's five books of 32 Sudoku puzzles (Python 3.10+).

python3 tools/generate_puzzles.py           # regenerate the four main books
python3 tools/generate_puzzles.py --check   # grade and count solutions in the header
python3 tools/generate_puzzles.py --bridge  # replace Dawn 017-032 with the bridge ramp
python3 tools/generate_puzzles.py --starter # (re)build the Starter book

The Starter book plays before Dawn but is stored after Nova, at 128-159, so
saved progress keyed by puzzle number stays where it was. It ramps from 56
down to 49 givens with naked singles only, ahead of Dawn's 46 or 47.

The original Dawn puzzles all had 46 or 47 givens, while Tide starts at 37.
The bridge keeps Dawn 001-016 and ramps 017-032 from 45 down to 38 givens,
still solvable with naked singles alone, so the step into Tide is smaller.
"""
import argparse
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path
import random
import re

SEED = 0xC010B10C
BRIDGE_SEED = 0xB1D6E5EE
BRIDGE_FIRST = 16
STARTER_SEED = 0x5EED0001
PER_BOOK = 32
BOOKS = ("naked singles", "hidden singles", "locked candidates", "subsets or wings")
# Stored after the four books; the grade it must reach and its clue range.
STARTER = ("naked singles (Starter)", 0, 49, 56)
HEADER = (Path(__file__).resolve().parents[1] /
          "PrismSudoku/plugins/prism/engine/src/prism_levels.h")
FULL = (1 << 9) - 1
ROWS = [tuple(9 * r + c for c in range(9)) for r in range(9)]
COLS = [tuple(9 * r + c for r in range(9)) for c in range(9)]
BOXES = [tuple(9 * (r // 3 * 3 + i // 3) + r % 3 * 3 + i % 3
               for i in range(9)) for r in range(9)]
UNITS = ROWS + COLS + BOXES
CELL_UNITS = [[u for u in UNITS if cell in u] for cell in range(81)]
PEERS = [tuple(sorted(set().union(*units) - {cell}))
         for cell, units in enumerate(CELL_UNITS)]
# A digit confined to the shared segment of two units can be removed from
# the rest of the second unit. This covers both pointing and claiming.
INTERSECTIONS = []
for source in UNITS:
    overlaps = []
    for target in UNITS:
        common = set(source) & set(target)
        if len(common) == 3:
            overlaps.append((tuple(sorted(common)), tuple(i for i in target if i not in common)))
    INTERSECTIONS.append(overlaps)


def complete_grid(givens, rng=None):
    """Enumerate valid completions with MRV search. Randomize only for authoring."""
    grid = list(givens)
    rows, cols, boxes = [0] * 9, [0] * 9, [0] * 9
    blank = []
    for i, value in enumerate(grid):
        r, c = divmod(i, 9)
        b = r // 3 * 3 + c // 3
        if not value:
            blank.append((i, r, c, b))
            continue
        bit = 1 << (value - 1)
        if (rows[r] | cols[c] | boxes[b]) & bit:
            return
        rows[r] |= bit
        cols[c] |= bit
        boxes[b] |= bit

    def visit(depth):
        if depth == len(blank):
            yield tuple(grid)
            return
        best, count = depth, 10
        for j in range(depth, len(blank)):
            _, r, c, b = blank[j]
            mask = FULL & ~(rows[r] | cols[c] | boxes[b])
            n = mask.bit_count()
            if n < count:
                best, count = j, n
                if n <= 1:
                    break
        if count == 0:
            return
        blank[depth], blank[best] = blank[best], blank[depth]
        i, r, c, b = blank[depth]
        mask = FULL & ~(rows[r] | cols[c] | boxes[b])
        choices = []
        while mask:
            bit = mask & -mask
            choices.append(bit)
            mask ^= bit
        if rng is not None:
            rng.shuffle(choices)
        for bit in choices:
            rows[r] |= bit
            cols[c] |= bit
            boxes[b] |= bit
            grid[i] = bit.bit_length()
            yield from visit(depth + 1)
            rows[r] ^= bit
            cols[c] ^= bit
            boxes[b] ^= bit
        grid[i] = 0
        blank[depth], blank[best] = blank[best], blank[depth]

    yield from visit(0)


def unique_solution(grid):
    solutions = complete_grid(grid)
    first = next(solutions, None)
    return first if first and next(solutions, None) is None else None


def union(masks, indices):
    result = 0
    for i in indices:
        result |= masks[i]
    return result


def locked_move(masks):
    for unit, overlaps in zip(UNITS, INTERSECTIONS):
        for segment, outside in overlaps:
            other = (i for i in unit if i not in segment)
            locked = union(masks, segment) & ~union(masks, other)
            if locked and any(masks[i] & locked for i in outside):
                return outside, locked
    return (), 0


def advanced_move(masks):
    for unit in UNITS:
        for size in (2, 3):
            eligible = [i for i in unit if 2 <= masks[i].bit_count() <= size]
            for group in combinations(eligible, size):
                digits = union(masks, group)
                if digits.bit_count() == size:
                    others = [i for i in unit if i not in group and masks[i] & digits]
                    if others:
                        return others, digits
    # XY-wing: either value in the pivot forces the same third digit in one
    # of its two wings. A square seeing both wings cannot contain that digit.
    bivalue = {i for i, m in enumerate(masks) if m.bit_count() == 2}
    for pivot in sorted(bivalue):
        wings = [i for i in PEERS[pivot] if i in bivalue and
                 (masks[i] & masks[pivot]).bit_count() == 1]
        for a, b in combinations(wings, 2):
            common = masks[a] & masks[b]
            if common.bit_count() != 1 or common & masks[pivot]:
                continue
            targets = [i for i in PEERS[a] if i in PEERS[b] and masks[i] & common]
            if targets:
                return targets, common
    # X-wing: two rows sharing the same two possible columns for a digit
    # eliminate that digit from the rest of those columns (and conversely).
    for lines, crossing in ((ROWS, COLS), (COLS, ROWS)):
        for power in range(9):
            digit = 1 << power
            seen = {}
            for n, line in enumerate(lines):
                positions = tuple(j for j, i in enumerate(line) if masks[i] & digit)
                if len(positions) != 2:
                    continue
                if positions in seen:
                    other = seen[positions]
                    targets = [i for pos in positions for j, i in enumerate(crossing[pos])
                               if j not in (n, other) and masks[i] & digit]
                    if targets:
                        return targets, digit
                seen[positions] = n
    return (), 0


@dataclass(frozen=True)
class Rating:
    book: int
    effort: tuple


def grade(grid):
    """Apply simpler techniques to exhaustion before admitting a harder step."""
    masks = [0 if d else FULL for d in grid]
    for i, d in enumerate(grid):
        if d:
            for peer in PEERS[i]:
                masks[peer] &= ~(1 << (d - 1))
    left = grid.count(0)
    rounds = [0] * 4
    while left:
        placements = [(i, m) for i, m in enumerate(masks) if m.bit_count() == 1]
        if placements:
            step = 0
        else:
            for unit in UNITS:
                used, multiple = 0, 0
                for i in unit:
                    multiple |= used & masks[i]
                    used |= masks[i]
                unique = used & ~multiple
                if unique:
                    placements = [(i, masks[i] & unique) for i in unit if masks[i] & unique]
                    break
            step = 1
        if placements:
            rounds[step] += 1
            for i, bit in placements:
                if bit.bit_count() != 1 or not masks[i] & bit:
                    raise ValueError("Inconsistent placement in logical solve")
                masks[i] = 0
                left -= 1
                for peer in PEERS[i]:
                    masks[peer] &= ~bit
            continue
        targets, bits = locked_move(masks)
        step = 2
        if not targets:
            targets, bits = advanced_move(masks)
            step = 3
        if not targets:
            return None
        rounds[step] += 1
        for i in targets:
            masks[i] &= ~bits
    book = max(i for i, n in enumerate(rounds) if n)
    return Rating(book, tuple(reversed(rounds)) + (grid.count(0),))


def carve(rng, solutions_seen, masks_seen, books):
    solution = next(complete_grid([0] * 81, rng))
    if solution in solutions_seen:
        return
    grid = list(solution)
    # The bank's 180-degree clue layouts give each board a visual composition.
    pairs = list(range(41))
    rng.shuffle(pairs)
    for i in pairs:
        opposite = 80 - i
        grid[i] = grid[opposite] = 0
        if unique_solution(grid) is None:
            grid[i], grid[opposite] = solution[i], solution[opposite]
            continue
        clues = 81 - grid.count(0)
        possible = [j for j, (low, high) in enumerate(((40, 47), (31, 37), (24, 32), (22, 31)))
                    if low <= clues <= high and len(books[j]) < PER_BOOK]
        if not possible:
            continue
        shape = tuple(bool(d) for d in grid)
        if shape in masks_seen:
            continue
        rating = grade(grid)
        if rating and rating.book in possible:
            solutions_seen.add(solution)
            masks_seen.add(shape)
            books[rating.book].append((rating.effort, tuple(grid)))
            return


def carve_to(rng, target):
    """Remove symmetric clue pairs until target givens, keeping a naked-singles solve."""
    solution = next(complete_grid([0] * 81, rng))
    grid = list(solution)
    pairs = list(range(41))
    rng.shuffle(pairs)
    for i in pairs:
        if 81 - grid.count(0) <= target:
            break
        opposite = 80 - i
        saved = grid[i], grid[opposite]
        grid[i] = grid[opposite] = 0
        rating = grade(grid) if unique_solution(grid) else None
        if rating is None or rating.book != 0:
            grid[i], grid[opposite] = saved
    if 81 - grid.count(0) > target:
        return None
    return solution, tuple(grid)


def bridge(grids):
    """Replace Dawn 017-032 with a ramp from 45 to 38 givens."""
    rng = random.Random(BRIDGE_SEED)
    extra = grids[PER_BOOK * len(BOOKS):]
    grids = grids[:PER_BOOK * len(BOOKS)]
    keep = grids[:BRIDGE_FIRST] + grids[PER_BOOK:]
    solutions = {unique_solution(g) for g in keep}
    shapes = {tuple(bool(d) for d in g) for g in keep}
    floor = grade(grids[BRIDGE_FIRST - 1]).effort
    targets = [45 - (n * 8) // (PER_BOOK - BRIDGE_FIRST) for n in range(PER_BOOK - BRIDGE_FIRST)]
    chosen = []
    for target in targets:
        while True:
            carved = carve_to(rng, target)
            if carved is None:
                continue
            solution, grid = carved
            shape = tuple(bool(d) for d in grid)
            effort = grade(grid).effort
            if solution in solutions or shape in shapes or effort < floor:
                continue
            solutions.add(solution)
            shapes.add(shape)
            chosen.append((effort, grid))
            print(f"Bridge {BRIDGE_FIRST + len(chosen):03d}: {81 - grid.count(0)} givens", flush=True)
            break
    return grids[:BRIDGE_FIRST] + [g for _, g in sorted(chosen)] + grids[PER_BOOK:] + extra


def starter(grids):
    """Append a Starter ramp from 56 to 49 givens to the four main books."""
    rng = random.Random(STARTER_SEED)
    main = grids[:PER_BOOK * len(BOOKS)]
    solutions = {unique_solution(g) for g in main}
    shapes = {tuple(bool(d) for d in g) for g in main}
    _, _, low, high = STARTER
    chosen = []
    for n in range(PER_BOOK):
        target = high - (n * (high - low + 1)) // PER_BOOK
        while True:
            carved = carve_to(rng, target)
            if carved is None:
                continue
            solution, grid = carved
            shape = tuple(bool(d) for d in grid)
            if 81 - grid.count(0) != target or solution in solutions or shape in shapes:
                continue
            solutions.add(solution)
            shapes.add(shape)
            chosen.append((-(81 - grid.count(0)), grade(grid).effort, grid))
            print(f"Starter {len(chosen):02d}: {81 - grid.count(0)} givens", flush=True)
            break
    return main + [g for *_, g in sorted(chosen)]


def generate():
    rng = random.Random(SEED)
    books = [[] for _ in BOOKS]
    solutions_seen, masks_seen = set(), set()
    attempts = 0
    while any(len(book) < PER_BOOK for book in books):
        carve(rng, solutions_seen, masks_seen, books)
        attempts += 1
        if attempts % 100 == 0:
            print(f"Candidate {attempts}: {[len(b) for b in books]}", flush=True)
    return [grid for book in books for _, grid in sorted(book)]


def pack(grid):
    cells = (*grid, 0)
    return tuple(16 * a + b for a, b in zip(cells[::2], cells[1::2]))


def format_header(grids):
    lines = ["/* Generated by tools/generate_puzzles.py. Row-major, high nibble/bit first.",
             "   Each level has 41 bytes of solution followed by 11 bytes of fixed-clue flags. */",
             "#ifndef PRISM_LEVELS_H", "#define PRISM_LEVELS_H", "",
             f"static const unsigned char prism_levels[{len(grids)}][52] = {{"]
    for i, grid in enumerate(grids):
        if i % PER_BOOK == 0:
            book = i // PER_BOOK
            name = f"Book {book + 1}: {BOOKS[book]}" if book < len(BOOKS) else f"Starter: {STARTER[0]}"
            lines.append(f"    /* {name}. */")
        solution = unique_solution(grid)
        if solution is None:
            raise ValueError(f"Board {i + 1} has no unique solution")
        clues = bytearray(11)
        for cell, value in enumerate(grid):
            if value:
                clues[cell // 8] |= 0x80 >> (cell % 8)
        values = ", ".join(f"0x{b:02x}" for b in (*pack(solution), *clues))
        lines.append(f"    {{{values}}},")
    return "\n".join(lines + ["};", "", "#endif", ""])


def read_levels(header):
    rows = re.findall(r"^\s*\{([^{}]+)\},$", header, re.MULTILINE)
    if len(rows) not in (PER_BOOK * len(BOOKS), PER_BOOK * (len(BOOKS) + 1)):
        raise ValueError(f"Expected 128 or 160 puzzles, got {len(rows)}")
    for i, row in enumerate(rows):
        data = bytes(int(n.strip(), 16) for n in row.split(","))
        if len(data) != 52 or data[40] & 0x0f or data[51] & 0x7f:
            raise ValueError(f"Malformed packed board {i + 1}")
        answer = tuple(n for b in data[:41] for n in divmod(b, 16))[:81]
        if any(d < 1 or d > 9 for d in answer):
            raise ValueError(f"Invalid answer digit at board {i + 1}")
        grid = [d if data[41 + j // 8] & (0x80 >> (j % 8)) else 0
                for j, d in enumerate(answer)]
        yield grid, answer


def verify(header):
    solutions, shapes = set(), set()
    names = BOOKS + (STARTER[0],)
    clue_counts = [[] for _ in names]
    prev_effort = None
    for i, (grid, answer) in enumerate(read_levels(header)):
        shape = tuple(bool(d) for d in grid)
        solution = unique_solution(grid)
        if solution != answer or any({answer[k] for k in u} != set(range(1, 10)) for u in UNITS):
            raise ValueError(f"Board {i + 1} has an invalid solution count or completion")
        if solution in solutions or shape in shapes or shape[::-1] != shape:
            raise ValueError(f"Duplicate completion, repeated or asymmetric layout at board {i + 1}")
        solutions.add(solution)
        shapes.add(shape)
        book = i // PER_BOOK
        rating = grade(grid)
        expected = STARTER[1] if book == len(BOOKS) else book
        if book == len(BOOKS) and not STARTER[2] <= sum(shape) <= STARTER[3]:
            raise ValueError(f"Starter board {i + 1} has {sum(shape)} givens")
        if book == len(BOOKS) and i % PER_BOOK and sum(shape) > clue_counts[book][-1]:
            raise ValueError(f"Starter board {i + 1} has more givens than the one before")
        if rating is None or rating.book != expected:
            raise ValueError(f"Board {i + 1} has wrong technique grade {rating}")
        if book < len(BOOKS) and i % PER_BOOK and prev_effort > rating.effort:
            raise ValueError(f"Board {i + 1} is out of effort order")
        prev_effort = rating.effort
        clue_counts[book].append(sum(shape))
    for name, counts in zip(names, clue_counts):
        if counts:
            print(f"{len(counts)} unique-solution puzzles using {name}, {min(counts)}–{max(counts)} givens.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify packed shipped levels")
    parser.add_argument("--bridge", action="store_true", help="replace Dawn 017-032 with the bridge ramp")
    parser.add_argument("--starter", action="store_true", help="append or rebuild the Starter book")
    options = parser.parse_args()
    if options.check:
        verify(HEADER.read_text())
    elif options.starter:
        header = format_header(starter([list(g) for g, _ in read_levels(HEADER.read_text())]))
        verify(header)
        HEADER.write_text(header)
    elif options.bridge:
        header = format_header(bridge([list(g) for g, _ in read_levels(HEADER.read_text())]))
        verify(header)
        HEADER.write_text(header)
    else:
        header = format_header(generate())
        verify(header)
        HEADER.parent.mkdir(exist_ok=True, parents=True)
        HEADER.write_text(header)
