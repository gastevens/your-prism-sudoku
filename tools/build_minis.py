#!/usr/bin/env python3
"""Build the five Prism minis: one Game Boy Color ROM per minigame.

Each mini is the full engine compiled with PRISM_MINI set (see
PrismSudoku/plugins/prism/engine/include/prism_mini.h). It skips the
Sudoku and plays its minigame round after round, raising the goal the way
an Insane run does, and keeps a best run in its save.

The ROMs are for The Color Pages' Minis section, which plays them in the
browser only. Usage, from the repository root:

    python3 tools/build_minis.py --cli path/to/gb-studio-cli.js --out build/minis
"""
import argparse
import json
import shutil
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / 'PrismSudoku'
# Slug, ROM title and the PRISM_CHALLENGE_* order in prism_screens.h.
MINIS = [
    ('minesweeper', 'Prism Minesweeper', 0),
    ('block-run', 'Prism Block Run', 1),
    ('prism-ski', 'Prism Ski', 2),
    ('free-cell', 'Prism Free Cell', 3),
    ('mahjong', 'Prism Mahjong', 4),
]


def build(cli, slug, title, kind, out):
    with TemporaryDirectory() as tmp:
        work = Path(tmp) / 'PrismSudoku'
        shutil.copytree(PROJECT, work, ignore=shutil.ignore_patterns('build'))
        header = work / 'plugins/prism/engine/include/prism_mini.h'
        text = header.read_text()
        header.write_text(text.replace('#ifndef PRISM_MINI\n', f'#define PRISM_MINI {kind + 1}\n#ifndef PRISM_MINI\n'))
        # The pre-game scene shows the mini's own title, drawn by
        # tools/draw_screens.py, so the Sudoku title never flashes up.
        launch = ROOT / 'tools/mini_launch'
        backgrounds = work / 'assets/backgrounds'
        shutil.copyfile(launch / f'{slug}.png', backgrounds / 'prism_title.png')
        descriptor = backgrounds / 'prism_title.png.gbsres'
        resource = json.loads(descriptor.read_text())
        resource['tileColors'] = json.loads((launch / f'{slug}.json').read_text())['tileColors']
        descriptor.write_text(json.dumps(resource, indent=2) + '\n')
        project = work / 'project.gbsproj'
        data = json.loads(project.read_text())
        data['name'] = title
        project.write_text(json.dumps(data, indent=2) + '\n')
        rom = out / f'{slug}.gbc'
        command = ['node', str(cli), 'make:rom', 'project.gbsproj', str(rom)]
        subprocess.run(command, cwd=work, check=True)
        if not rom.exists():
            raise SystemExit(f'{slug}: GB Studio made no ROM')
        print(f'{slug:12} {rom.stat().st_size // 1024} KB  {rom}')


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--cli', type=Path, required=True, help='gb-studio-cli.js from GB Studio 4.3.2')
    parser.add_argument('--out', type=Path, default=ROOT / 'build/minis')
    parser.add_argument('--only', choices=[slug for slug, _, _ in MINIS], action='append')
    options = parser.parse_args()
    options.out = options.out.resolve()
    options.out.mkdir(parents=True, exist_ok=True)
    for slug, title, kind in MINIS:
        if not options.only or slug in options.only:
            build(options.cli.resolve(), slug, title, kind, options.out)


if __name__ == '__main__':
    main()
