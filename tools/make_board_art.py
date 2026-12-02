"""Build Prism Sudoku's RGB555 board tiles, accessibility art, and native tile indices."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "PrismSudoku/plugins/prism/engine"
OUTPUT = ENGINE / "include/prism_board_art.h"
WORD_ART = ENGINE / "src/prism_word_art.c"

INK = (15, 23, 40)
MILK = (255, 248, 223)
COLORS = [
    (INK, (42, 57, 77), (85, 110, 124), MILK),
    (INK, (247, 96, 99), (255, 163, 74), MILK),
    (INK, (255, 209, 74), (174, 223, 71), MILK),
    (INK, (46, 199, 133), (58, 213, 218), MILK),
    (INK, (101, 152, 249), (167, 205, 255), MILK),
    (INK, (169, 126, 239), (224, 188, 255), MILK),
    (INK, (241, 126, 189), (255, 181, 218), MILK),
]
PALETTE = [0, 1, 1, 2, 2, 3, 3, 4, 5, 6]
FILL = [1, 1, 2, 1, 2, 1, 2, 1, 1, 1]
# Each position corresponds to the same Sudoku value across display modes.
# The color-vision palettes vary both lightness and hue within the available
# dichromatic gamut. These swatches are already quantized to display RGB555.
ACCESS_FILLS = [
    ("FFBD08", "AD7B29", "FFEF8C", "9CDEAD", "088C9C", "ADEFFF", "087BEF", "9CADFF", "7B7B6B"),
    ("BD6B3A", "CE9C29", "FFEF8C", "9CCE9C", "088C7B", "9CFFFF", "3A8CFF", "CEBDFF", "5A7BAD"),
    ("EF4A4A", "EFAD9C", "FFEFAD", "29AD5A", "ADEF9C", "7BFFFF", "6B7B9C", "9C6BAD", "CE5A8C"),
    ("B5B5B5", "CECECE", "DEDEDE", "A5A5A5", "BDBDBD", "CECECE", "B5B5B5", "D6D6D6", "A5A5A5"),
]


def access_palettes(fills, gray):
    ink = (8, 8, 8) if gray else (0, 0, 0)
    light = (255, 255, 255)
    empty = (ink, (49, 49, 49), (99, 99, 99), light) if gray else (ink, *COLORS[0][1:3], light)
    ramps = [list(empty)] + [[ink, light, light, light] for _ in range(6)]
    for digit, fill in enumerate(fills, 1):
        ramps[PALETTE[digit]][FILL[digit]] = tuple(bytes.fromhex(fill))
    return ramps


# Names describe the nine swatches of each accessible color palette. Every
# name is one short word on one line, so no label splits across two rows.
# The cell and its matching picker tab use the same letterforms.
WORD_LABELS = (
    ("SUN", "TAN", "OAT", "PEA", "SEA", "ICE", "SKY", "FIG", "ASH"),
    ("OAK", "SUN", "OAT", "PEA", "SEA", "ICE", "SKY", "FIG", "ASH"),
    ("RED", "TAN", "OAT", "IVY", "PEA", "ICE", "ASH", "FIG", "LIP"),
)
WORD_FONT = {
    "A": (".#.", "#.#", "###", "#.#", "#.#"),
    "B": ("##.", "#.#", "##.", "#.#", "##."),
    "C": (".##", "#..", "#..", "#..", ".##"),
    "D": ("##.", "#.#", "#.#", "#.#", "##."),
    "E": ("###", "#..", "##.", "#..", "###"),
    "F": ("###", "#..", "##.", "#..", "#.."),
    "G": (".##", "#..", "#.#", "#.#", ".##"),
    "H": ("#.#", "#.#", "###", "#.#", "#.#"),
    "I": ("#", "#", "#", "#", "#"),
    "J": ("..#", "..#", "..#", "#.#", ".#."),
    "K": ("#.#", "#.#", "##.", "#.#", "#.#"),
    "L": ("#.", "#.", "#.", "#.", "##"),
    "M": ("#...#", "##.##", "#.#.#", "#...#", "#...#"),
    "N": ("#..#", "##.#", "#.##", "#..#", "#..#"),
    "O": (".#.", "#.#", "#.#", "#.#", ".#."),
    "P": ("##.", "#.#", "##.", "#..", "#.."),
    "Q": (".#.", "#.#", "#.#", ".#.", "..#"),
    "R": ("##.", "#.#", "##.", "#.#", "#.#"),
    "S": (".##", "#..", ".#.", "..#", "##."),
    "T": ("###", ".#.", ".#.", ".#.", ".#."),
    "U": ("#.#", "#.#", "#.#", "#.#", "###"),
    "V": ("#.#", "#.#", "#.#", "#.#", ".#."),
    "Y": ("#.#", "#.#", ".#.", ".#.", ".#."),
}


# Five rows per line; wide M and N remain distinguishable at native size.
# Short words stay on one line. Longer names are centered over two lines.
def text_width(text):
    return sum(len(WORD_FONT[ch][0]) + 1 for ch in text) - 1


def word_lines(word):
    if text_width(word) <= 12:
        return (word,)
    cuts = [(word[:i], word[i:]) for i in range(1, len(word))]
    return min(cuts, key=lambda parts: (max(map(text_width, parts)), abs(len(parts[0])-len(parts[1]))))


def word_label(image, word):
    lines = word_lines(word)
    for i, line in enumerate(lines):
        width = text_width(line)
        assert width <= 12, word
        x = 1 + (12 - width + 1) // 2
        y = 5 if len(lines) == 1 else 2 + 6*i
        for ch in line:
            glyph = WORD_FONT[ch]
            for dy, row in enumerate(glyph):
                for dx, mark in enumerate(row):
                    if mark == "#":
                        image[y+dy][x+dx] = 0
            x += len(glyph[0]) + 1


# Grayscale uses the same 9x9 symbol on its grid and matching picker tab.
MOTIFS = (
    (),
    (".###.", "##.##", "#...#", "#...#", "#...#", "##.##", ".###."),  # ring
    ("#####", ".....", ".....", "#####", ".....", ".....", "#####"),  # horizontal bars
    ("#.#.#", "#.#.#", "#.#.#", "#.#.#", "#.#.#", "#.#.#", "#.#.#"),  # vertical bars
    ("..##.", ".##..", "##..#", "#..##", "..##.", ".##..", "##..#"),  # diagonal hatching
    ("##..#", "##..#", "..##.", "..##.", "##..#", "##..#", "..##."),  # checks
    ("..#..", "..#..", ".###.", ".###.", "#####", "#####", "#####"),  # triangle
    ("..#..", "..#..", "#####", "#####", "#####", "..#..", "..#.."),  # cross
    ("#####", ".###.", "..#..", "..#..", "..#..", ".###.", "#####"),  # hourglass
    ("#.#.#", ".....", ".#.#.", ".....", "#.#.#", ".....", ".#.#."),  # dots
)


def motif(image, digit, left, top):
    for y in range(9):
        for x in range(9):
            # Sample pixel centers to keep the source motif symmetrical.
            row = (2*y + 1) * 7 // 18
            col = (2*x + 1) * 5 // 18
            if MOTIFS[digit][row][col] == "#":
                image[top + y][left + x] = 0


# Bolder than the microfont used in menus, with open joins at handheld scale.
DIGITS = [
    (),
    ("..##.", ".###.", "..##.", "..##.", "..##.", "..##.", ".####"),
    (".###.", "##.##", "...##", "..##.", ".##..", "##...", "#####"),
    ("####.", "...##", "...##", ".###.", "...##", "...##", "####."),
    ("...##", "..###", ".#.##", "##.##", "#####", "...##", "...##"),
    ("#####", "##...", "##...", "####.", "...##", "...##", "####."),
    (".###.", "##...", "##...", "####.", "##.##", "##.##", ".###."),
    ("#####", "...##", "..##.", "..##.", ".##..", ".##..", ".##.."),
    (".###.", "##.##", "##.##", ".###.", "##.##", "##.##", ".###."),
    (".###.", "##.##", "##.##", ".####", "...##", "...##", ".###."),
]


def glyph(image, digit, left, top, color):
    for y, row in enumerate(DIGITS[digit]):
        for x, bit in enumerate(row):
            if bit == "#":
                image[top + y][left + x] = color


def face(digit, style, gutters, numbered=True, patterned=False, word=None):
    """The thick edge of each three-cell band sits on its last row/column."""
    image = [[0] * 16 for _ in range(16)]
    if digit:
        pigment = FILL[digit]
        other = 3 - pigment
        # Inset corners are a single pixel. Bounds leave room for a dark grid.
        for y in range(15):
            for x in range(15):
                if (x in (0, 14)) and (y in (0, 14)):
                    continue
                image[y][x] = pigment
        # The shared palettes contain two different jewels. Narrow
        # reflective cuts use their neighbor's hue where the others use a tint.
        for x, y in ((1, 1), (2, 1), (3, 1), (4, 1), (5, 1), (1, 2), (1, 3),
                     (13, 11), (13, 12), (12, 13), (11, 13)):
            image[y][x] = other
        if word:
            word_label(image, word)
        elif patterned:
            motif(image, digit, 3, 3)
        elif numbered:
            glyph(image, digit, 5, 4, 0)
        if style == 1 and word:
            # A short pearl bar above the word leaves both lines free.
            image[0][8:13] = [0, 3, 3, 3, 0]
            image[1][9:12] = [0, 0, 0]
        elif style == 1 and patterned:
            # An outlined pearl sits above the icon so it cannot erase a stroke.
            for x, y in ((9, 0), (10, 0), (11, 0), (8, 1), (12, 1), (9, 2), (10, 2), (11, 2)):
                image[y][x] = 0
            for x in (9, 10, 11):
                image[1][x] = 3
        elif style == 1:  # The player's pieces have a pearl inset in one corner.
            for x, y in ((12, 10), (11, 11), (12, 11), (13, 11), (12, 12)):
                image[y][x] = 3
    else:
        for y in range(15):
            for x in range(15):
                image[y][x] = 1
        image[7][7] = 2
        if style == 2:
            # Slightly different engraving in alternating 3x3 boxes.
            image[7][8] = 2
    if gutters & 1:
        for row in image:
            row[14] = row[13] = 0
    if gutters & 2:
        image[13] = [0] * 16
        image[14] = [0] * 16
    return image


def swatch(digit, parked=False, numbered=True, patterned=False, word=None):
    image = [[0] * 16 for _ in range(16)]
    # The swatch rail has nine compact, cut-corner enamel tabs.
    for y in range(2, 14):
        for x in range(3, 16):
            if x in (3, 15) and y in (2, 13):
                continue
            image[y][x] = FILL[digit]
    image[3][4] = image[3][5] = 3 - FILL[digit]
    if word:
        # Widen tabs for the word style so board and rail lettering align.
        for y in range(1, 14):
            image[y][1:16] = [FILL[digit]] * 15
        word_label(image, word)
    elif patterned:
        motif(image, digit, 5, 3)
    elif numbered:
        glyph(image, digit, 7, 4, 0)
    if parked:
        image[6][0] = image[7][0] = image[8][0] = 3
        if not word:
            image[7][1] = 3
    return image


def cursor_pixel(x, y):
    """Pixel mask for the four high-contrast finder brackets."""
    u, v = min(x, 15 - x), min(y, 15 - y)
    if (u < 2 and v < 5) or (v < 2 and u < 5):
        return 3
    if (u == 2 and 1 <= v <= 5) or (v == 2 and 1 <= u <= 5):
        return 0
    return None


def word_cursor(x, y):
    # Leave the entire x=1..12, y=2..12 type area untouched.
    u, v = min(x, 15 - x), min(y, 15 - y)
    if (u == 0 and v < 6) or (v < 2 and u < 5):
        return 3
    return None


def pack(tile):
    result = []
    for row in tile:
        for plane in (0, 1):
            result.append(sum(((color >> plane) & 1) << (7 - x) for x, color in enumerate(row)))
    return tuple(result)


def quadrants(image):
    return [pack([row[x:x+8] for row in image[y:y+8]])
            for y in (0, 8) for x in (0, 8)]


def c_row(values, indent="    "):
    return indent + "{ " + ", ".join(str(n) for n in values) + " },"


def clock_art(put_tile):
    # The 16px rail can hold two large digits side by side at native resolution.
    zero = (".###.", "##.##", "##.##", "##.##", "##.##", "##.##", ".###.")
    letters = {
        "H": ("#.#", "#.#", "###", "#.#", "#.#"),
        "R": ("##.", "#.#", "##.", "#.#", "#.#"),
        "M": ("#...#", "##.##", "#.#.#", "#...#", "#...#"),
        "I": ("###", ".#.", ".#.", ".#.", "###"),
        "N": ("#..#", "##.#", "##.#", "#.##", "#..#"),
        "S": (".##", "#..", ".#.", "..#", "##."),
        "E": ("###", "#..", "##.", "#..", "###"),
    "F": ("###", "#..", "##.", "#..", "#.."),
        "C": (".##", "#..", "#..", "#..", ".##"),
    }

    def tiles(rows, width, ink):
        pixels = [[0] * width for _ in range(8)]
        top, left = (8 - len(rows)) // 2, (width - len(rows[0])) // 2
        for y, row in enumerate(rows):
            for x, bit in enumerate(row):
                if bit == "#":
                    pixels[top + y][left + x] = ink
        return [put_tile(pack([row[x:x+8] for row in pixels])) for x in range(0, width, 8)]

    def label(word):
        rows = [".".join(letters[ch][row] for ch in word) for row in range(5)]
        return tiles(rows, 16, 3)

    digits = [tiles(pattern, 8, 3)[0] for pattern in (zero, *DIGITS[1:])]
    blank = tiles(["."], 16, 0)
    rail = blank * 18
    # A small stopwatch with a crown and second hand.
    rail[4:8] = tiles(["...###...", "....#....", "..#####..", ".#.....#.",
                       "#...#...#", "#...#...#", "#...#...#", "#....##.#"], 16, 3) + \
                tiles([".#.....#.", "..#####..", ".........", ".........",
                       ".........", ".........", ".........", "........."], 16, 3)
    hour_label_row, hour_row, min_row, sec_row = 5, 6, 9, 12
    for row, word in [(min_row, "MIN"), (sec_row, "SEC")]:
        rail[2*(row-1):2*row] = label(word)
        rail[2*row:2*row+2] = [digits[0]] * 2
    return digits, rail, label("HR"), (hour_label_row, hour_row, min_row, sec_row)


def generate():
    unique = {}

    def put_tile(tile):
        return unique.setdefault(tile, len(unique))

    def index(image):
        return [put_tile(tile) for tile in quadrants(image)]

    # Rejected placements show a diagonal cross so color is not the only cue.
    errors = []
    for edges in range(4):
        error = face(1, 0, edges, numbered=False)
        for y in range(3, 12):
            for x in range(3, 12):
                if abs(x-y) <= 1 or abs(14-x-y) <= 1:
                    error[y][x] = 0
        errors.append(index(error))
    clock_digits, clock_rail, clock_hr, clock_rows = clock_art(put_tile)
    # Only one atlas is on screen at a time. Each starts with the
    # same error artwork and timer so their indices remain stable.
    common = dict(unique)
    faces, swatches, tile_data = {}, {}, {}
    for atlas, variants in (
        ("original", (("number", True, False), ("color", False, False))),
        ("marked_color", (("marked_color", False, True),)),
    ):
        unique = dict(common)
        for variant, numbered, patterned in variants:
            faces[variant] = []
            # 0..9 = empty/fixed, 10 = adjacent box's empty, 11..19 = player.
            for base in range(20):
                digit = base % 10
                style = 2 if base == 10 else int(base > 10)
                faces[variant].append([index(face(digit, style, edge, numbered, patterned))
                                       for edge in range(4)])
            swatches[variant] = [index(swatch(digit, parked, numbered, patterned))
                                 for parked in (False, True) for digit in range(1, 10)]
        assert len(unique) <= 248, f"{atlas} would overwrite the two dynamic cursors"
        tile_data[atlas] = list(unique)[len(common):]
    # Keep tile indices identical across the three word palettes. Index
    # triples of corresponding tiles as one key, so the map lives once in ROM.
    word_tiles = {(tile, tile, tile): i for tile, i in common.items()}
    def word_index(images):
        return [word_tiles.setdefault(triple, len(word_tiles))
                for triple in zip(*(quadrants(im) for im in images))]
    faces["word"] = []
    for base in range(20):
        digit = base % 10
        style = 2 if base == 10 else int(base > 10)
        faces["word"].append([
            word_index([face(digit, style, edge, False, word=names[digit-1] if digit else None)
                        for names in WORD_LABELS])
            for edge in range(4)])
    swatches["word"] = [
        word_index([swatch(digit, parked, False, word=names[digit-1]) for names in WORD_LABELS])
        for parked in (False, True) for digit in range(1, 10)]
    assert len(word_tiles) <= 248, f"Word atlas has {len(word_tiles)} tiles"
    variants = list(zip(*list(word_tiles)[len(common):]))
    words = [
        "/* Generated by tools/make_board_art.py. */",
        "#pragma bank 255", "#include <gb/gb.h>",
        "static const UINT8 word_tiles[3][" + str(len(variants[0])) + "][16] = {",
    ]
    for tiles in variants:
        words.append("    {")
        words.extend(c_row(tile, "        ") for tile in tiles)
        words.append("    },")
    words.extend([
        "};",
        "void prism_load_word_tiles(UBYTE palette) BANKED {",
        f"    set_bkg_data({len(common)}, {len(variants[0])}, &word_tiles[palette][0][0]);",
        "}", "",
    ])
    WORD_ART.write_text("\n".join(words))
    masks = [[cursor_pixel(x, y) for x in range(16)] for y in range(16)]
    preserve = quadrants([[3 if c is None else 0 for c in row] for row in masks])
    drawn = quadrants([[c or 0 for c in row] for row in masks])
    out = ["/* Generated by tools/make_board_art.py. */",
           "static const UWORD board_palettes[5][7][4] = {"]
    palettes = [COLORS] + [access_palettes(fills, i == 3) for i, fills in enumerate(ACCESS_FILLS)]
    for scheme in palettes:
        out.append("    {")
        for pal in scheme:
            rgb = [f"RGB({round(r*31/255)}, {round(g*31/255)}, {round(b*31/255)})" for r,g,b in pal]
            out.append("        { " + ", ".join(rgb) + " },")
        out.append("    },")
    out += ["};", "static const UINT8 digit_palette[] = " + c_row(PALETTE, "")[:-1] + ";"]
    for name, tiles in (("common", list(common)), *tile_data.items()):
        out += [f"#define {name.upper()}_TILE_COUNT {len(tiles)}u",
                f"static const UINT8 {name}_tiles[][16] = {{"]
        out += [c_row(tile) for tile in tiles]
        out.append("};")
    for variant in faces:
        out.append(f"static const UINT8 {variant}_board_faces[20][4][4] = {{")
        for variants in faces[variant]:
            out.append("    {")
            out.extend(c_row(i, "        ") for i in variants)
            out.append("    },")
        out += ["};", f"static const UINT8 {variant}_rail_faces[18][4] = {{"]
        out.extend(c_row(i) for i in swatches[variant])
        out.append("};")
    out.append("static const UINT8 error_faces[4][4] = {")
    out.extend(c_row(i) for i in errors)
    out.append("};")
    for name, row in zip(("HR_LABEL", "HOURS", "MINUTES", "SECONDS"), clock_rows):
        out.append(f"#define CLOCK_{name}_ROW {row}u")
    for name, values in (("clock_digits", clock_digits), ("clock_rail", clock_rail), ("clock_hr", clock_hr)):
        out.append(f"static const UINT8 {name}[] = " + c_row(values, "")[:-1] + ";")
    marks = [[word_cursor(x, y) for x in range(16)] for y in range(16)]
    word_keep = quadrants([[3 if c is None else 0 for c in row] for row in marks])
    word_draw = quadrants([[c or 0 for c in row] for row in marks])
    for name, tiles in (("cursor_keep", preserve), ("cursor_draw", drawn),
                        ("word_cursor_keep", word_keep), ("word_cursor_draw", word_draw)):
        out.append(f"static const UINT8 {name}[4][16] = {{")
        out.extend(c_row(i) for i in tiles)
        out.append("};")
    OUTPUT.write_text("\n".join(out) + "\n")
    print(f"words: {len(word_tiles)} static tiles + 8 cursor tiles")
    for name, tiles in tile_data.items():
        print(f"{name}: {len(common) + len(tiles)} static tiles + 8 cursor tiles")


if __name__ == "__main__":
    generate()
