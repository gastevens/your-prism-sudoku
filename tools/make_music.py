#!/usr/bin/env python3
"""Write the soundtrack: one hUGEDriver song per book, plus the menus and
the minigames, as PrismSudoku/plugins/prism/engine/src/prism_music.c.

Every song plays on the wave channel only (channel 3), so the board's sound
effects keep channels 1, 2 and 4 to themselves. A single voice carries both
the tune and its harmony: broken chords, and held notes whose arpeggio
effect (0xy) shimmers through the chord. Run with Python 3; the generated
C is checked in, so a normal build needs no Python.
"""
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'PrismSudoku/plugins/prism/engine/src/prism_music.c'
ROWS = 64          # hUGEDriver patterns are 64 rows
BAR = 16           # 16th-note rows, four bars to a pattern
NOTE_NAMES = ['C_', 'Cs', 'D_', 'Ds', 'E_', 'F_', 'Fs', 'G_', 'Gs', 'A_', 'As', 'B_']
MAJOR = (0, 2, 4, 5, 7, 9, 11)
MINOR = (0, 2, 3, 5, 7, 8, 10)
DORIAN = (0, 2, 3, 5, 7, 9, 10)

# Soft waveforms, 32 four-bit samples each.
WAVES = {
    'flute': [8, 10, 12, 13, 14, 15, 15, 15, 14, 13, 12, 10, 8, 6, 4, 3,
              2, 1, 0, 0, 0, 1, 2, 3, 4, 6, 8, 9, 10, 9, 8, 8],
    'glass': [15, 15, 14, 13, 11, 9, 7, 5, 3, 2, 1, 0, 0, 1, 2, 3,
              5, 7, 9, 11, 13, 14, 15, 15, 12, 9, 6, 3, 1, 3, 6, 9],
    'reed':  [0, 2, 4, 6, 8, 10, 12, 14, 15, 15, 14, 12, 10, 8, 6, 4,
              15, 13, 11, 9, 7, 5, 3, 1, 0, 1, 3, 5, 7, 9, 11, 13],
}
WAVE_ORDER = list(WAVES)


def note_name(n):
    octave, pitch = divmod(n, 12)
    return f'{NOTE_NAMES[pitch]}{octave + 3}'


class Song:
    """root: hUGE note number of the tonic (C_3 is 0). Each chord is a scale
    degree (0-6); each bar uses a style from the song's list in turn."""

    def __init__(self, name, root, scale, chords, tempo, styles, wave, volume=2, seed=1):
        self.name, self.root, self.scale, self.chords = name, root, scale, chords
        self.tempo, self.styles, self.wave, self.volume, self.seed = tempo, styles, wave, volume, seed

    def degree(self, d):
        octave, step = divmod(d, 7)
        return self.root + self.scale[step] + 12 * octave

    def triad(self, d):
        return [self.degree(d), self.degree(d + 2), self.degree(d + 4), self.degree(d + 7)]

    def arpeggio_param(self, d):
        # The arpeggio effect adds two semitone offsets to the held note.
        tones = self.triad(d)
        return ((tones[1] - tones[0]) << 4) | (tones[2] - tones[0])

    def random(self):
        self.seed = (self.seed * 75 + 74) % 65537
        return self.seed

    def bar(self, index, chord):
        style = self.styles[index % len(self.styles)]
        tones = self.triad(chord)
        cells = [None] * BAR
        cut = 0xE00 | max(1, self.tempo - 2)
        if style == 'alberti':        # low-high-middle-high in 8ths
            for i, t in enumerate((0, 2, 1, 2, 0, 2, 1, 2)):
                cells[i * 2] = (tones[t], cut)
        elif style == 'rise':         # up and back down the chord
            for i, t in enumerate((0, 1, 2, 3, 2, 1, 2, 1)):
                cells[i * 2] = (tones[t] + 12, cut)
        elif style == 'shimmer':      # two held notes, the chord shimmering
            cells[0] = (tones[0] + 12, self.arpeggio_param(chord))
            cells[8] = (tones[2] + 12 if index & 1 else tones[1] + 12, self.arpeggio_param(chord) if index & 1 else 0)
        elif style == 'tune':         # a stepwise tune over the chord
            step = chord + 7
            for beat in range(4):
                r = self.random()
                step += (-1, 1, 0, 2, -2, 1)[r % 6]
                step = max(chord + 4, min(chord + 11, step))
                pitch = self.degree(step)
                cells[beat * 4] = (pitch, 0xE00 | max(1, self.tempo * 3 // 2) if beat == 3 else 0)
                if r % 3 == 0 and beat < 3:
                    cells[beat * 4 + 2] = (self.degree(step + 1), cut)
        elif style == 'pulse':        # driving repeated roots and fifths
            for i in range(8):
                cells[i * 2] = (tones[0] + (12 if i % 4 == 3 else 0) if i % 2 == 0 else tones[2], 0xE02)
        elif style == 'sparse':       # a bell every half bar
            cells[0] = (tones[0] + 12, 0xE00 | self.tempo - 1)
            cells[6] = (tones[2] + 12, 0xE00 | self.tempo - 1)
            cells[12] = (tones[1] + 24, 0xE00 | self.tempo - 1)
        return cells

    def patterns(self):
        bars = [self.bar(i, c) for i, c in enumerate(self.chords)]
        assert len(bars) % 4 == 0, self.name
        return [sum(bars[i:i + 4], []) for i in range(0, len(bars), 4)]


SONGS = [
    # Menus: calm C major, I-vi-IV-V twice, then a tune over ii-V-I.
    Song('menu', 12, MAJOR, [0, 5, 3, 4, 0, 5, 3, 4, 1, 4, 0, 0, 3, 4, 0, 0],
         9, ['alberti', 'alberti', 'shimmer', 'tune'], 'flute', seed=3),
    # Starter: slow and open, G major bells.
    Song('starter', 7, MAJOR, [0, 3, 0, 4, 0, 3, 4, 0],
         11, ['sparse', 'shimmer'], 'glass', seed=5),
    # Dawn: bright D major, rising chords.
    Song('dawn', 14, MAJOR, [0, 4, 5, 3, 0, 4, 3, 4, 5, 3, 0, 4, 3, 4, 0, 0],
         8, ['rise', 'tune', 'rise', 'shimmer'], 'flute', seed=11),
    # Tide: flowing A minor, i-VI-III-VII.
    Song('tide', 9, MINOR, [0, 5, 2, 6, 0, 5, 3, 4, 0, 5, 2, 6, 3, 6, 0, 0],
         9, ['alberti', 'tune', 'alberti', 'shimmer'], 'reed', seed=17),
    # Ember: driving E minor.
    Song('ember', 4, MINOR, [0, 0, 5, 6, 0, 0, 3, 4, 5, 6, 0, 3, 5, 6, 4, 4],
         7, ['pulse', 'tune', 'pulse', 'rise'], 'reed', seed=23),
    # Nova: dorian shimmer, wandering and starlit.
    Song('nova', 9, DORIAN, [0, 3, 0, 3, 6, 3, 4, 0, 1, 4, 0, 3, 6, 4, 0, 0],
         10, ['shimmer', 'tune', 'sparse', 'tune'], 'glass', seed=29),
    # Minigames: quick and tense, D minor.
    Song('trial', 14, MINOR, [0, 6, 5, 4, 0, 6, 5, 4, 3, 4, 0, 0, 3, 4, 5, 4],
         6, ['pulse', 'pulse', 'tune', 'rise'], 'reed', seed=31),
]


def cell_c(cell, instrument):
    if cell is None:
        return 'DN(___, 0, 0x000)'
    note, effect = cell
    # The wave channel sounds an octave below the squares for the same
    # note, so lift every song an octave to keep it out of the mud.
    note += 12
    assert 0 <= note < 72, note
    return f'DN({note_name(note)}, {instrument}, 0x{effect:03X})'


def main():
    out = ['/* Generated by tools/make_music.py. Do not edit. */', '#pragma bank 255', '',
           '#include "hUGEDriver.h"', '#include <stddef.h>', '#include "hUGEDriverRoutines.h"', '',
           'static const unsigned char silence[] = {']
    out += ['    DN(___, 0, 0x000),'] * ROWS
    out += ['};', '']
    out.append('static const hUGEDutyInstr_t duty_instruments[] = {')
    out += ['    { 0x00, 0x80, 0xF0, 0, 0x80 },'] * 15
    out.append('};')
    out.append('static const hUGENoiseInstr_t noise_instruments[] = {')
    out += ['    { 0xF1, 0, 0x00, 0, 0 },'] * 15
    out.append('};')
    out.append('static const unsigned char waves[] = {')
    for name in WAVE_ORDER:
        w = WAVES[name]
        out.append('    ' + ', '.join(f'0x{(w[i * 2] << 4) | w[i * 2 + 1]:02X}' for i in range(16)) + ',')
    for _ in range(16 - len(WAVE_ORDER)):
        out.append('    ' + ', '.join(['0x88'] * 16) + ',')
    out.append('};')
    # One wave instrument per waveform and volume: 1-3 at 50%, 4-6 at 25%.
    out.append('static const hUGEWaveInstr_t wave_instruments[] = {')
    for volume in (2, 3):
        for index in range(len(WAVE_ORDER)):
            out.append(f'    {{ 0x00, 0x{volume << 5:02X}, {index}, 0, 0x80 }},')
    for _ in range(15 - 2 * len(WAVE_ORDER)):
        out.append('    { 0x00, 0x40, 0, 0, 0x80 },')
    out.append('};')
    out.append('')
    total = 0
    for song in SONGS:
        instrument = WAVE_ORDER.index(song.wave) + 1 + (len(WAVE_ORDER) if song.volume == 3 else 0)
        patterns = song.patterns()
        names = []
        for n, pattern in enumerate(patterns):
            name = f'{song.name}_{n}'
            names.append(name)
            out.append(f'static const unsigned char {name}[] = {{')
            out += [f'    {cell_c(c, instrument)},' for c in pattern]
            out.append('};')
        quiet = ', '.join(['silence'] * len(names))
        out.append(f'static const unsigned char {song.name}_count = {len(names) * 2};')
        for channel in (1, 2, 4):
            out.append(f'static const unsigned char * const {song.name}_order{channel}[] = {{{quiet}}};')
        out.append(f'static const unsigned char * const {song.name}_order3[] = {{{", ".join(names)}}};')
        out += [f'const void __at(255) __bank_prism_song_{song.name};',
                f'const hUGESong_t prism_song_{song.name} = {{',
                f'    {song.tempo}, &{song.name}_count,',
                f'    {song.name}_order1, {song.name}_order2, {song.name}_order3, {song.name}_order4,',
                '    duty_instruments, wave_instruments, noise_instruments, routines, waves',
                '};', '']
        total += len(names)
    OUT.write_text('\n'.join(out) + '\n')
    print(f'{len(SONGS)} songs, {total} patterns -> {OUT.name}')


if __name__ == '__main__':
    main()
