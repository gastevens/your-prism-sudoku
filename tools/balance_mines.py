#!/usr/bin/env python3
"""Minesweeper balance: how often does a perfect player win a round?

Ports the field generator from prism_mines.c, then plays each field with a
player who digs every square the clues prove safe (checking every
arrangement of mines the clues allow) and, when stuck, guesses the square
least likely to hide a mine. Run with --shield to give each round one free
mine, as the game does since the December 2026 balance pass.

Findings (3000 fields, no shield): a perfect player wins about 89% of
three-square rounds and 86% of 15-square rounds, because most fields need a
guess right after the opening. With the shield (800 fields) it is about 99%
at every goal from 3 to 27, so a round is lost to judgement, not luck.
"""
import argparse
import itertools, random
SIDE, STRIDE, MINES = 9, 11, 10
NB = [-STRIDE-1, -STRIDE, -STRIDE+1, -1, 1, STRIDE-1, STRIDE, STRIDE+1]

def nxt(s):
    x = s
    x ^= (x << 7) & 0xFFFF
    x ^= x >> 9
    x ^= (x << 8) & 0xFFFF
    return x

class R:
    def __init__(s, seed): s.s = seed or 0x9e37
    def __call__(s):
        s.s = nxt(s.s); return s.s

def cc(x, y, corner):
    if corner & 1: x = SIDE-1-x
    if corner & 2: y = SIDE-1-y
    return (y+1)*STRIDE + x + 1

def make(seed):
    r = R(seed)
    corner = r() & 3
    cells = []; avail = []
    for y in range(SIDE):
        for x in range(SIDE):
            pos = cc(x, y, corner); cells.append(pos)
            if x >= 3 or y >= 3: avail.append(pos)
    bombs = {cc(2, r() & 1, corner)}
    bombs.add(cc(r() & 1, 2, corner))
    for i in range(2, MINES):
        pick = (r() & 0xFFFF) % len(avail)
        bombs.add(avail[pick]); avail[pick] = avail[-1]; avail.pop()
    return set(cells), bombs, cc(0, 0, corner)

def count(pos, bombs): return sum(pos+d in bombs for d in NB)

def reveal(start, cells, bombs, opened):
    q = [start]; opened.add(start); n = 1
    while q:
        pos = q.pop()
        if count(pos, bombs): continue
        for d in NB:
            p = pos + d
            if p in cells and p not in bombs and p not in opened:
                opened.add(p); q.append(p); n += 1
    return n

def deduce(cons, unknown, left):
    """Cells that are safe, or mines, in every assignment consistent with the
    clues and the mine count."""
    frontier = sorted(set().union(*[u for u, _ in cons])) if cons else []
    index = {c: i for i, c in enumerate(frontier)}
    clist = [([index[c] for c in u], k) for u, k in set(cons)]
    by_cell = [[] for _ in frontier]
    for ci, (u, k) in enumerate(clist):
        for i in u: by_cell[i].append(ci)
    other = len(unknown) - len(frontier)
    val = [None] * len(frontier)
    mine_count = [0] * len(frontier)
    sols = [0]; other_mines = [0.0]
    from math import comb
    def ok(i):
        for ci in by_cell[i]:
            u, k = clist[ci]
            m = sum(1 for j in u if val[j] == 1); f = sum(1 for j in u if val[j] is None)
            if m > k or m + f < k: return False
        return True
    def go(i, used):
        if used > left: return
        if i == len(frontier):
            rest = left - used
            if rest > other: return
            w = comb(other, rest)
            sols[0] += w
            for j in range(len(frontier)):
                if val[j]: mine_count[j] += w
            other_mines[0] += w * rest
            return
        for v in (0, 1):
            val[i] = v
            if ok(i): go(i + 1, used + v)
        val[i] = None
    go(0, 0)
    global LAST_PROBS
    LAST_PROBS = {frontier[j]: mine_count[j] / sols[0] for j in range(len(frontier))}
    if other:
        po = other_mines[0] / (sols[0] * other)
        for c in set(unknown) - set(frontier): LAST_PROBS[c] = po
    safe = {frontier[j] for j in range(len(frontier)) if mine_count[j] == 0}
    bombs = {frontier[j] for j in range(len(frontier)) if mine_count[j] == sols[0]}
    if other and other_mines[0] == 0:
        safe |= set(unknown) - set(frontier)
    return safe, bombs

GUESS = False
LAST_PROBS = {}
def play(seed, goal, shield=0):
    cells, bombs, start = make(seed)
    opened = set(); reveal(start, cells, bombs, opened)
    if len(bombs) != MINES: return None
    safe = 0; known_bomb = set()
    while safe < goal:
        # Constraints from opened numbered cells.
        cons = []
        for p in opened:
            n = count(p, bombs)
            unk = [p+d for d in NB if p+d in cells and p+d not in opened and p+d not in known_bomb]
            if not unk: continue
            k = n - sum(p+d in known_bomb for d in NB)
            cons.append((frozenset(unk), k))
        safe_cells, new_bombs = deduce(cons, cells - opened - known_bomb, MINES - len(known_bomb))
        known_bomb |= new_bombs
        if safe_cells:
            for c in safe_cells:
                if c not in opened:
                    safe += reveal(c, cells, bombs, opened)
        elif not new_bombs:
            if not GUESS: return safe
            # Guess the least likely mine, preferring a clue-free spot on a tie.
            c = min(LAST_PROBS, key=lambda c: (round(LAST_PROBS[c], 6), -sum(c+d in cells for d in NB)))
            if c in bombs:
                if not shield: return -safe - 1   # hit a mine
                shield -= 1
                known_bomb.add(c)
                continue
            safe += reveal(c, cells, bombs, opened)
    return safe

def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--fields', type=int, default=500)
    parser.add_argument('--shield', action='store_true')
    parser.add_argument('--goals', default='3,9,18,27,36')
    args = parser.parse_args()
    global GUESS
    GUESS = True
    rng = random.Random(1)
    seeds = [rng.randrange(1, 65536) for _ in range(args.fields)]
    print(f"goal  perfect-player win % ({args.fields} fields, {'one shield' if args.shield else 'no shield'})")
    for goal in map(int, args.goals.split(',')):
        wins = sum(play(seed, goal, int(args.shield)) >= goal for seed in seeds)
        print(f'{goal:4}  {100 * wins / len(seeds):5.1f}', flush=True)


if __name__ == '__main__':
    main()
