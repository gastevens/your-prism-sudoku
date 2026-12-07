#!/usr/bin/env python3
"""Play each standalone mini ROM from tools/build_minis.py.

Every mini must boot to its own title page with the best run, and START
must open ROUND 1 with the three-box goal. Minesweeper,
Prism Ski, Free Cell and Mahjong are won once, which must open ROUND 2 with a
larger goal, and then lost. Block Run is lost at once. Each loss must show
the run's rounds and the best run. B must return to the title, now showing
that best run, and A must start again at ROUND 1.

    python3 tools/test_minis.py build/minis --output verification/minis
"""
import argparse
import json
import shutil
from pathlib import Path
from tempfile import TemporaryDirectory

from playtest import require, verify_rom_header
from test_card_minis import play_cells, play_mahjong, wait_for
from test_difficulty import DifficultyPlayer, has_label, mine_centers, mine_play, ski_course

# Goals for three unfinished boxes, then one prior clear (prism_*_goal).
MINIS = {
    'minesweeper': ('MINESWEEPER', 'SAFE GOAL', 9, 11, 'YOU HIT A MINE'),
    'block-run': ('BLOCK RUN', 'LINE GOAL', 3, None, 'STACK HIT THE TOP'),
    'prism-ski': ('PRISM SKI', 'METER GOAL', 150, 175, 'YOU HIT A TREE'),
    'free-cell': ('FREE CELL', 'CARD GOAL', 9, 11, 'THE CLOCK RAN OUT'),
    'mahjong': ('MAHJONG', 'PAIR GOAL', 6, 7, 'THE CLOCK RAN OUT'),
}


def intro(p, title, unit, round_, goal):
    require(wait_for(p, 1, 7, unit, 600), f"{title}: round {round_} page did not appear")
    p.label(14, 5, str(round_))
    p.label(14, 7, str(goal))


def title_page(p, slug, best):
    require(wait_for(p, 4, 13, 'BEST RUN', 600), f"{slug}: the title page did not appear")
    p.label(13, 13, str(best))
    require(wait_for(p, 5, 15, 'PRESS START', 60), f"{slug}: PRESS START did not blink on")


def start(p):
    p.wait(20)
    p.press('a', 30)


def mines_opening(p):
    centers = mine_centers(p)
    hidden = centers[4, 4]
    opening = {pos for pos, tile in centers.items() if tile != hidden}
    require(len(opening) == 4, f"Expected a four-square opening, saw {opening}")
    cx = 0 if (0, 0) in opening or (0, 8) in opening else 8
    cy = 0 if (0, 0) in opening or (8, 0) in opening else 8
    ix, iy = 1 if cx == 0 else -1, 1 if cy == 0 else -1
    return hidden, (cx + 2 * ix, cy + 2 * iy)


def win(p, slug, goal):
    if slug == 'minesweeper':
        hidden, cursor = mines_opening(p)
        mine_play(p, cursor, hidden, goal)
    elif slug == 'prism-ski':
        ski_course(p, goal)
    elif slug == 'free-cell':
        play_cells(p, goal)
    else:
        # Mahjong borrows the board's piece art and lays out a deal first.
        require(wait_for(p, 1, 0, 'MAHJONG', 120), "Mahjong did not open")
        p.wait(10)
        play_mahjong(p, goal)


def lose(p, slug, goal):
    if slug == 'minesweeper':
        hidden, cursor = mines_opening(p)
        mine_play(p, cursor, hidden, goal, seek_mine=True)
    elif slug == 'block-run':
        for _ in range(60):
            if has_label(p, 1, 4, 'STACK HIT THE TOP'):
                break
            p.press('up', 20)
    elif slug == 'prism-ski':
        p.wait(1200)
    else:
        p.wait(180 * 60)


def play(rom, slug, evidence):
    title, unit, first, second, ending = MINIS[slug]
    p = DifficultyPlayer(rom, evidence)
    try:
        title_page(p, slug, 0)
        p.picture(f'{slug}-title')
        p.press('start', 20)
        intro(p, title, unit, 1, first)
        p.picture(f'{slug}-round-1')
        start(p)
        wins = 0
        if second:
            win(p, slug, first)
            wins = 1
            intro(p, title, unit, 2, second)
            p.picture(f'{slug}-round-2')
            start(p)
        lose(p, slug, second or first)
        require(wait_for(p, 1, 4, ending, 900), f"{title}: no RUN OVER page after losing")
        p.label(14, 10, str(wins))
        p.label(14, 12, str(wins))
        p.picture(f'{slug}-run-over')
        p.wait(20)
        p.press('b', 20)
        title_page(p, slug, wins)
        p.press('a', 20)
        intro(p, title, unit, 1, first)
    except AssertionError:
        p.picture(f'{slug}-failure')
        raise
    finally:
        p.stop()
    return {'rounds_won_before_loss': wins, 'round_1_goal': first, 'round_2_goal': second, 'ending': ending}


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('roms', type=Path, help='folder of ROMs from build_minis.py')
    parser.add_argument('--output', type=Path,
                        default=Path(__file__).resolve().parents[1] / 'verification/minis')
    parser.add_argument('--only', choices=list(MINIS), action='append')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    report = {}
    for slug in args.only or MINIS:
        source = args.roms / f'{slug}.gbc'
        with TemporaryDirectory(prefix='prism-mini-') as temp:
            rom = Path(temp) / source.name
            shutil.copyfile(source, rom)
            result = play(rom, slug, args.output)
        result.update(rom=source.name, sha256=verify_rom_header(source), result='passed')
        report[slug] = result
        print(slug, 'passed')
    (args.output / 'playtest.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
