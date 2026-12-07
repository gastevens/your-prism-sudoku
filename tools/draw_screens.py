"""Draw the native menu pages and encode flipped tiles and CGB attributes.

Run with Python 3 and Pillow. Optional --preview DIR writes reference PNGs.
The generated cartridge data is checked in, so a normal build needs no Python.
"""
from argparse import ArgumentParser
import json
from itertools import groupby
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1] / 'PrismSudoku/plugins/prism/engine'

# Each ramp shares the night ink. Other entries are glass shadow, face, and light.
PALETTES = [
    ('12162e', '364367', '7f99b3', 'f9f0d3'),
    ('12162e', '823752', 'ed705d', 'ffd795'),  # dawn
    ('12162e', '124d67', '20afa7', 'a5f1cf'),  # tide
    ('12162e', '924331', 'f0873c', 'ffe66f'),  # ember
    ('12162e', '4e386e', 'a86bdd', 'f5c1eb'),  # nova
    ('12162e', '254896', '408ad8', 'a5e5ff'),
    ('12162e', '803465', 'e65e92', 'ffcbdd'),
    ('12162e', '3c5856', 'a4b971', 'f3ecaa'),
]
# A compact hand-drawn five-column face. Rows are bitmasks with bit 4 at left.
GLYPHS = {
    'A':(14,17,17,31,17,17,17), 'B':(30,17,17,30,17,17,30),
    'C':(15,16,16,16,16,16,15), 'D':(30,17,17,17,17,17,30),
    'E':(31,16,16,30,16,16,31), 'F':(31,16,16,30,16,16,16),
    'G':(15,16,16,23,17,17,15), 'H':(17,17,17,31,17,17,17),
    'I':(14,4,4,4,4,4,14), 'J':(7,2,2,2,2,18,12),
    'K':(17,18,20,24,20,18,17), 'L':(16,16,16,16,16,16,31),
    'M':(17,27,21,21,17,17,17), 'N':(17,25,25,21,19,19,17),
    'O':(14,17,17,17,17,17,14), 'P':(30,17,17,30,16,16,16),
    'Q':(14,17,17,17,21,18,13), 'R':(30,17,17,30,20,18,17),
    'S':(15,16,16,14,1,1,30), 'T':(31,4,4,4,4,4,4),
    'U':(17,17,17,17,17,17,14), 'V':(17,17,17,17,17,10,4),
    'W':(17,17,17,21,21,27,17), 'X':(17,17,10,4,10,17,17),
    'Y':(17,17,10,4,4,4,4), 'Z':(31,1,2,4,8,16,31),
    '0':(14,17,19,21,25,17,14), '1':(4,12,4,4,4,4,14),
    '2':(14,17,1,2,4,8,31), '3':(30,1,1,14,1,1,30),
    '4':(2,6,10,18,31,2,2), '5':(31,16,16,30,1,1,30),
    '6':(14,16,16,30,17,17,14), '7':(31,1,2,4,8,8,8),
    '8':(14,17,17,14,17,17,14), '9':(14,17,17,15,1,1,14),
    '/':(1,2,2,4,8,8,16), '-':(0,0,0,31,0,0,0),
    '.':(0,0,0,0,0,0,4), ',':(0,0,0,0,0,4,8), ':':(0,4,0,0,4,0,0), ' ': (0,)*7,
    '<':(0,2,4,8,4,2,0), '>':(0,8,4,2,4,8,0),
    '^':(4,14,21,4,4,0,0), 'v':(0,0,4,4,21,14,4), '+':(0,4,4,31,4,4,0),
}
# The Starter book (index 4) is shelved before Dawn.
BOOKS = ('DAWN', 'TIDE', 'EMBER', 'NOVA', 'STARTER')
DIFFICULTY = ('EASY', 'MEDIUM', 'HARD', 'EXPERT', 'GENTLE')


def lettering(image, xy, value, color=3, scale=1, track=None):
    pen = ImageDraw.Draw(image)
    x,y = xy
    for ch in value:
        for row, bits in enumerate(GLYPHS[ch]):
            for col in range(5):
                if bits & (16 >> col):
                    left, top = x+col*scale, y+row*scale
                    pen.rectangle((left,top,left+scale-1,top+scale-1),fill=color)
        x += track if track is not None else 6*scale


class Page:
    def __init__(self, name):
        self.name = name
        self.pixels = Image.new('L',(160,144))
        self.attrs = Image.new('L',(20,18))
        self.pen = ImageDraw.Draw(self.pixels)

    def tint(self, box, slot):
        l,t,r,b = box
        ImageDraw.Draw(self.attrs).rectangle((l//8,t//8,r//8,b//8),fill=slot)

    def text(self, x, y, msg, color=3, scale=1, track=None):
        lettering(self.pixels,(x,y),msg,color,scale,track)

    def star(self, x, y, r=3):
        self.pen.polygon([(x,y-r),(x+1,y-1),(x+r,y),(x+1,y+1),
                          (x,y+r),(x-1,y+1),(x-r,y),(x-1,y-1)],fill=3)

    def rgb(self):
        out = Image.new('RGB',self.pixels.size)
        ramps=[[tuple(bytes.fromhex(v)) for v in ramp] for ramp in PALETTES]
        for y in range(144):
            for x in range(160):
                out.putpixel((x,y),ramps[self.attrs.getpixel((x//8,y//8))][self.pixels.getpixel((x,y))])
        return out


def gem(page, x, y, size):
    """Six kite-shaped faces meet along the central ridge of a cut crystal."""
    p=page.pen
    a=(x,y-size); b=(x+size//2,y-size//2); c=(x+size//2,y+size//3)
    d=(x,y+size); e=(x-size//2,y+size//3); f=(x-size//2,y-size//2)
    ridge=(x,y+size//5)
    for verts,col in [((a,b,ridge),3),((b,c,ridge),2),((c,d,ridge),1),
                      ((d,e,ridge),2),((e,f,ridge),1),((f,a,ridge),2)]:
        p.polygon(verts,fill=col,outline=0)
    p.line((a,f,e),fill=3)


def window(page):
    pen=page.pen
    # Art Deco fanlight, drawn in mirrored panes with hand-set lead lines.
    # Each oblique edge follows a scaffold shared by neighboring panes.
    apex=(80,60)
    border=[(0,57),(0,34),(10,23),(28,12),(52,5),(80,2),
            (107,5),(131,12),(149,23),(159,34),(159,57)]
    for n in range(len(border)-1):
        left,right=border[n:n+2]
        pen.polygon((left,right,apex),fill=(n%3)+1,outline=0)
        mx,my=(left[0]+right[0])//2,(left[1]+right[1])//2
        knee=((2*mx+apex[0])//3,(2*my+apex[1])//3)
        pen.polygon((left,knee,apex),fill=1,outline=0)
        pen.polygon((left,(mx,my),knee),fill=2,outline=0)
        pen.line((left,right),fill=3)
    for x in range(20):
        pal=(5,2,5,2,4,6,1,3,3,7,7,3,3,1,6,4,2,5,2,5)[x]
        page.tint((x*8,0,x*8+7,63),pal)
    # The front wings overlap the fanlight and support the crystal bezel.
    for flip in (False,True):
        def polygon(points, fill, outline=0):
            pen.polygon([(159-x if flip else x,y) for x,y in points],fill=fill,outline=outline)
        polygon([(0,35),(12,45),(27,39),(46,53),(64,46),(80,61),(0,67)],2)
        polygon([(0,48),(16,58),(28,52),(50,63),(64,56),(80,64),(0,70)],1)
        polygon([(0,57),(15,66),(33,61),(54,68),(64,64),(80,68),(0,72)],0)
        for x,y in [(8,63),(19,65),(37,64),(48,66)]:
            pen.point((159-x if flip else x,y),fill=3)
    # Faceted halo and floating jewel use a single high-contrast color family
    # per tile but span both warm and cool palettes across the centerline.
    pen.polygon([(80,3),(106,31),(80,64),(53,31)],fill=0)
    pen.line([(80,4),(104,31),(80,61),(55,31),(80,4)],fill=3)
    pen.line([(80,8),(101,31),(80,57),(58,31),(80,8)],fill=1)
    gem(page,80,32,20)
    page.tint((64,16,79,55),2)
    page.tint((80,8,95,55),5)
    for x,y in [(42,5),(117,5),(25,9),(134,9)]:
        page.star(x,y,2)


# Original geometric display lettering. Counters are cut into the silicon outline.
LETTERS = {
    'P':([[(0,0),(18,0),(23,5),(23,12),(18,17),(6,17),(6,25),(0,25)]], [[(6,5),(16,5),(18,7),(18,10),(16,12),(6,12)]]),
    'R':([[(0,0),(18,0),(23,5),(23,12),(18,17),(24,25),(17,25),(11,17),(6,17),(6,25),(0,25)]], [[(6,5),(16,5),(18,7),(18,10),(16,12),(6,12)]]),
    'I':([[(0,0),(14,0),(14,4),(10,4),(10,21),(14,21),(14,25),(0,25),(0,21),(4,21),(4,4),(0,4)]],[]),
    'S':([[(5,0),(23,0),(23,5),(8,5),(6,7),(6,9),(8,11),(18,11),(23,16),(23,20),(18,25),(0,25),(0,20),(15,20),(17,18),(15,16),(5,16),(0,11),(0,5)]],[]),
    'M':([[(0,0),(5,0),(13,10),(21,0),(26,0),(26,25),(20,25),(20,10),(13,18),(6,10),(6,25),(0,25)]],[]),
}


def title():
    page=Page('title'); window(page); p=page.pen
    word=Image.new('L',(160,144)); mask=ImageDraw.Draw(word)
    for ch,offset in zip('PRISM',(17,44,72,90,117)):
        faces,holes=LETTERS[ch]
        for shape in faces+holes:
            mask.polygon([(x+offset,y+74) for x,y in shape],fill=0 if shape in holes else 255)
    p.bitmap((1,2),word,fill=1)
    for y in range(74,100):
        for x in range(160):
            if word.getpixel((x,y)):
                col=3 if y<92 else 2
                if y>=96+(x%22)//6: col=1
                p.point((x,y),fill=col)
    for x,pal in enumerate((0,0,2,2,2,5,5,5,5,4,4,4,4,6,6,1,1,3,3,0)):
        page.tint((x*8,72,x*8+7,103),pal)
    page.text(52,108,'SUDOKU',track=10)
    p.line((13,111,44,111),fill=1); p.line((112,111,146,111),fill=1)
    for v in (18,141): page.star(v,111,2)
    page.text(51,128,'A / START',track=7)
    for v in (39,120): page.star(v,131,3)
    page.tint((32,124,47,135),2); page.tint((112,124,127,135),1)
    return page


def header(page,text):
    p=page.pen
    p.polygon([(8,7),(12,3),(16,7),(12,11)],fill=2)
    p.line([(8,7),(12,3),(14,5)],fill=3)
    page.text(21,4,text)
    page.tint((8,0,15,15),2)
    p.line((8,16,151,16),fill=1)
    for n,slot in enumerate((1,2,3,4)):
        x=120+8*n
        p.polygon([(x,8),(x+3,5),(x+6,8),(x+3,11)],fill=2)
        page.tint((x,4,x+6,13),slot)


def emblem(page,x,y,book):
    p=page.pen
    pts=[(x,y-24),(x+24,y),(x,y+24),(x-24,y)]
    p.polygon(pts,fill=0,outline=2)
    p.line([(x-20,y),(x,y-20),(x+20,y)],fill=1)
    p.line([(x-20,y),(x,y+20),(x+20,y)],fill=1)
    if book==0:
        p.pieslice((x-9,y-8,x+9,y+10),180,360,fill=3)
        p.line((x-13,y+2,x+13,y+2),fill=2)
        p.line((x-8,y+5,x+8,y+5),fill=2)
        for dx,dy in [(-9,-8),(-5,-12),(0,-14),(6,-11),(10,-8)]: p.point((x+dx,y+dy),fill=3)
    elif book==1:
        p.polygon([(x-13,y+4),(x-7,y+1),(x-3,y-6),(x+3,y-11),(x+9,y-11),
                   (x+13,y-7),(x+7,y-8),(x+4,y-5),(x+3,y),(x+7,y+4),(x+12,y+3),
                   (x+9,y+7),(x+3,y+8),(x-3,y+6),(x-8,y+7)],fill=2)
        p.line([(x-12,y+3),(x-7,y),(x-3,y-7),(x+3,y-12),(x+9,y-12)],fill=3)
    elif book==2:
        p.polygon([(x-6,y+8),(x-10,y+3),(x-9,y-4),(x-5,y-2),(x-3,y-8),
                   (x+1,y-14),(x+2,y-5),(x+5,y-2),(x+8,y-5),(x+9,y+2),(x+6,y+8),(x,y+11)],fill=2)
        p.polygon([(x-3,y+7),(x-4,y+3),(x,y-4),(x+1,y+1),(x+4,y+3),(x+2,y+7),(x,y+8)],fill=3)
    elif book==3:
        page.star(x,y,13)
        for dx,dy in [(-8,-8),(8,-8),(-8,8),(8,8)]:
            p.line((x+dx,y+dy,x+dx//2,y+dy//2),fill=2)
    elif book==4:
        # The Starter sprout: two leaves on a stem above a mound.
        p.line((x,y+9,x,y-3),fill=3)
        p.polygon([(x,y-2),(x-4,y-8),(x-10,y-10),(x-9,y-5),(x-5,y-2)],fill=2,outline=3)
        p.polygon([(x,y-4),(x+4,y-11),(x+11,y-13),(x+10,y-7),(x+5,y-4)],fill=2,outline=3)
        p.chord((x-12,y+6,x+12,y+18),180,360,fill=1)
        p.line((x-12,y+12,x+12,y+12),fill=2)
    else:
        # The daily sun: a disc with eight short rays.
        p.ellipse((x-6,y-6,x+6,y+6),fill=2,outline=3)
        p.arc((x-6,y-6,x+6,y+6),200,290,fill=3)
        for dx,dy in [(0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)]:
            length=3 if dx and dy else 4
            p.line((x+dx*9,y+dy*9,x+dx*(9+length),y+dy*(9+length)),fill=3)


def profiles():
    page = Page('profiles')
    header(page, 'PROFILES')
    page.text(8, 21, 'CHOOSE YOUR PROFILE', 2)
    for row in range(4):
        y = 32 + 24 * row
        page.pen.line((8, y + 19, 151, y + 19), fill=1)
    page.text(8, 132, 'A OPEN   SELECT EDIT', 3)
    return page


def editor():
    page = Page('editor')
    header(page, 'EDIT PROFILE')
    page.text(18, 38, 'NAME', 2)
    page.text(124, 38, 'ICON', 2)
    for x in (24, 40, 56, 72, 88, 104):
        page.pen.line((x - 1, 66, x + 7, 66), fill=1)
    page.pen.line((8, 86, 151, 86), fill=1)
    page.text(9, 94, '< > FIELD     ^ v CHANGE')
    page.text(9, 108, 'A / START SAVE', 3)
    page.text(9, 122, 'B CANCEL', 2)
    return page


def setup():
    page = Page('setup')
    header(page, 'GAME SETUP')
    page.pen.line((8, 51, 151, 51), fill=1)
    for i, title in enumerate(('TILES', 'GAME', 'DISPLAY', 'RULES', 'SOUND')):
        page.text(18, 72 + i * 16, title, 2)
    # Sound's ON / OFF fills tiles 8-10 of the last row; the records hint
    # takes the rest of it.
    page.text(92, 136, 'SEL RECORDS', 3)
    return page


def library(book):
    page=Page('library_'+('starter' if book==4 else str(book))); header(page,'LEVEL SELECT'); p=page.pen
    slot=1+book
    # The faceted binding and the chapter illustrations give each volume a cover.
    for line in [((8,23),(145,23),(151,29),(151,73),(14,73),(8,67),(8,23)),
                 ((11,27),(11,65),(16,70),(146,70))]: p.line(line,fill=1)
    page.tint((8,18,151,79),slot)
    page.text(18,29,'FIRST STEPS' if book==4 else 'BOOK '+('I','II','III','IV')[book],2)
    # STARTER has seven letters, so it closes up to clear the emblem.
    page.text(17,41,BOOKS[book],3,2,11 if book==4 else None)
    page.text(18,60,DIFFICULTY[book],2)
    emblem(page,121,48,book)
    # Dynamic labels use whole tile rows: 10, 12, 13 and 16. Keep the fixed
    # hints on rows 15 and 17 so nothing touches or runs off the bottom.
    page.text(9,80,'LEVEL',2)
    page.text(9,120,'< > LEVEL    ^ v BOOK',2)
    page.text(8,136,'SELECT GUIDE START RANDOM',2)
    return page


def guide():
    page=Page('guide'); header(page,'HOW TO PLAY'); p=page.pen
    page.text(8,35,'ONCE IN EVERY ROW, COLUMN',3)
    page.text(8,46,'AND THREE BY THREE BOX.',3)
    p.line((8,58,151,58),fill=1)
    for i,(key,action) in enumerate([('D-PAD','MOVE / PICK'),('A','PICK / PLACE'),('B','CANCEL / ERASE'),
                                       ('SELECT','UNDO'),('START','PAUSE AND HELP')]):
        y=64+i*8
        page.text(8,y,key,3); page.text(50,y,action,3)
        page.tint((8,y,39,y+6),2)
    p.line((8,108,151,108),fill=1)
    page.text(8,112,'PICK, THEN SELECT: NOTE.',3)
    page.text(8,134,'B BACK',2)
    return page


def insane_guide():
    page = Page('insane_guide')
    header(page, 'INSANE RULES')
    # Row 3 holds the piece rule, drawn by the game.
    page.text(8, 35, 'ONCE IN EVERY ROW, COLUMN', 3)
    page.text(8, 45, 'AND THREE BY THREE BOX.', 3)
    page.pen.line((8, 56, 151, 56), fill=1)
    for y, key, action in ((64, 'A', 'PLACE'), (72, 'B', 'ERASE'), (80, 'SELECT', 'SUBMIT'),
                           (88, 'START', 'PAUSE')):
        page.text(8, y, key, 3)
        page.tint((8, y, 47, y + 6), 2)
        page.text(56, y, action, 3)
    page.pen.line((8, 100, 151, 100), fill=1)
    page.text(8, 104, 'CLOCK: 4, 6, 8 OR 10 MIN.', 3)
    page.text(8, 112, 'ERRORS START A CHALLENGE.', 3)
    page.text(8, 120, 'PICK, THEN SELECT: NOTE.', 2)
    page.text(8, 136, 'B BACK', 3)
    return page


def challenge_notice(mines=False):
    page = Page('mine_notice' if mines else 'block_notice')
    header(page, 'MINESWEEPER' if mines else 'BLOCK RUN')
    page.text(8, 41, 'BOXES TO FIX X3' if mines else 'BOXES TO FIX', 3)
    page.text(8, 57, 'PRIOR CLEARS X2' if mines else 'EXTRA LINES', 3)
    page.pen.line((8, 83, 151, 83), fill=1)
    if mines:
        page.text(8, 88, 'DIGITS COUNT NEARBY MINES', 3)
        page.text(8, 99, 'A DIG   B FLAG', 3)
        page.text(8, 110, 'A ON A DIGIT DIGS AROUND.', 2)
        page.text(8, 134, 'A START MINESWEEPER', 3)
    else:
        for y, key, action in ((88, '< / >', 'MOVE'), (99, 'A / B', 'TURN'),
                               (110, 'DOWN', 'SOFT DROP'), (121, 'UP', 'HARD DROP')):
            page.text(8, y, key, 3)
            page.tint((8, y, 47, y + 6), 2)
            page.text(52, y, action, 3)
        page.text(8, 134, 'A START BLOCK RUN', 3)
    return page


def cells_notice():
    page = Page('cells_notice')
    header(page, 'FREE CELL')
    page.text(8, 41, 'BOXES TO FIX X3', 3)
    page.text(8, 57, 'PRIOR CLEARS X2', 3)
    page.pen.line((8, 83, 151, 83), fill=1)
    page.text(8, 88, 'BUILD DOWN, RED/BLACK.', 3)
    page.text(8, 99, 'A TAKE, A PLACE  B HOME', 3)
    page.tint((8, 99, 13, 106), 2)
    page.tint((56, 99, 61, 106), 2)
    page.tint((104, 99, 109, 106), 2)
    page.text(8, 110, '4 CELLS HOLD ONE CARD.', 3)
    page.text(8, 121, 'CLOCK 1:00 + 0:08 A CARD', 2)
    page.text(8, 134, 'A START FREE CELL', 3)
    return page


def mahjong_notice():
    page = Page('mahjong_notice')
    header(page, 'MAHJONG')
    page.text(8, 41, 'BOXES TO FIX X2', 3)
    page.text(8, 57, 'PRIOR CLEARS', 3)
    page.pen.line((8, 83, 151, 83), fill=1)
    page.text(8, 88, 'MATCH TWO FREE TILES.', 3)
    page.text(8, 99, 'FREE: NOTHING ON TOP,', 3)
    page.text(8, 110, 'AN OPEN LEFT OR RIGHT.', 3)
    page.text(8, 121, 'CLOCK 0:30 + 0:06 A PAIR', 2)
    page.text(8, 134, 'A START MAHJONG', 3)
    return page


def ski_notice():
    page = Page('ski_notice')
    header(page, 'PRISM SKI')
    page.text(8, 41, 'BOXES TO FIX X50', 3)
    page.text(8, 57, 'PRIOR CLEARS X25', 3)
    page.pen.line((8, 73, 151, 73), fill=1)
    page.text(8, 77, '< / >   STEER', 3)
    page.text(8, 86, 'DOWN    TUCK FOR SPEED', 3)
    page.text(8, 95, 'A       HOP OVER TREES', 3)
    page.text(8, 104, 'RAMP    ARROWS DO TRICKS', 3)
    page.tint((8, 77, 39, 111), 2)
    page.text(8, 115, 'GATES, TRICKS ADD METERS', 3)
    page.text(8, 124, 'MAX GOAL 600 METERS', 2)
    page.text(8, 134, 'A START SKIING', 3)
    return page


def block_end():
    page = Page('block_end')
    header(page, 'RUN OVER')
    page.text(16, 44, 'THIS PUZZLE RUN ENDED.', 2)
    page.pen.line((8, 56, 151, 56), fill=1)
    page.text(16, 67, 'CHALLENGES WON', 2)
    page.text(16, 80, 'THIS PUZZLE', 3)
    page.text(16, 96, 'PROFILE BEST', 3)
    page.pen.line((8, 119, 151, 119), fill=1)
    page.text(16, 132, 'A LEVEL SELECT', 3)
    return page


def mini_intro(name, notice, top):
    """A standalone mini's round page: the notice's controls under ROUND and a goal row."""
    page = notice
    page.name = 'mini_' + name
    page.pen.rectangle((0, 20, 159, top), fill=0)
    ImageDraw.Draw(page.attrs).rectangle((0, 3, 19, top // 8), fill=0)
    page.text(8, 41, 'ROUND', 3)
    return page


def mini_end():
    page = Page('mini_end')
    header(page, 'RUN OVER')
    page.pen.line((8, 56, 151, 56), fill=1)
    page.text(16, 67, 'ROUNDS IN A ROW', 2)
    page.text(16, 80, 'THIS RUN', 3)
    page.text(16, 96, 'BEST RUN', 3)
    page.pen.line((8, 119, 151, 119), fill=1)
    page.text(16, 132, 'A PLAY AGAIN   B TITLE', 3)
    return page


def logo(page, word, y):
    """A mini's name in double-size lettering, lit from above, over a
    rainbow of the menu palettes like the title's PRISM."""
    width = 12 * len(word) - 2
    x = (160 - width) // 2
    shade = Image.new('L', (160, 144))
    lettering(shade, (x + 1, y + 1), word, 1, 2, 12)
    face = Image.new('L', (160, 144))
    lettering(face, (x, y), word, 3, 2, 12)
    for py in range(y, y + 16):
        for px in range(160):
            if face.getpixel((px, py)):
                page.pixels.putpixel((px, py), 3 if py < y + 8 else 2)
            elif shade.getpixel((px, py)):
                page.pixels.putpixel((px, py), 1)
    rainbow = (2, 2, 5, 5, 4, 4, 6, 6, 1, 1, 3, 3, 7, 7, 2, 2, 5, 5, 4, 4)
    for col in range(20):
        page.tint((col * 8, y, col * 8 + 7, y + 15), rainbow[col])


def mini_frame(page, word):
    """Shared parts of a mini's title page. The game writes the best run
    on tile row 13 and a blinking PRESS START on row 15."""
    p = page.pen
    page.text(48, 2, 'PRISM MINIS', 2)
    for x, slot in ((36, 3), (123, 2)):
        p.polygon([(x - 3, 5), (x, 2), (x + 3, 5), (x, 8)], fill=2)
        p.line([(x - 3, 5), (x, 2), (x + 2, 4)], fill=3)
        page.tint((x - 3, 0, x + 3, 7), slot)
    logo(page, word, 72)
    p.line((16, 95, 143, 95), fill=1)
    for x in (10, 149):
        page.star(x, 95, 2)
    page.text(26, 137, 'A COLOR PAGES MINI', 1)


def bevel(page, box, face=2, light=3, dark=1):
    l, t, r, b = box
    p = page.pen
    p.rectangle(box, fill=face)
    p.line((l, t, r - 1, t), fill=light)
    p.line((l, t, l, b - 1), fill=light)
    p.line((l + 1, b, r, b), fill=dark)
    p.line((r, t + 1, r, b), fill=dark)


def title_mines():
    page = Page('mini_title_mines')
    # A corner of a field: covered glass, a cascade of clues, a flag and
    # the mine the clues point at.
    rows = ['CC21CCCC',
            'C21.1FCC',
            '21...1CM']
    for gy, row in enumerate(rows):
        for gx, cell in enumerate(row):
            l, t = 16 + 16 * gx, 16 + 16 * gy
            box = (l, t, l + 15, t + 15)
            if cell in 'CFM':
                bevel(page, box)
                page.tint(box, 2)
                if cell == 'F':
                    p = page.pen
                    p.line((l + 6, t + 3, l + 6, t + 12), fill=0)
                    p.polygon([(l + 7, t + 3), (l + 12, t + 5), (l + 7, t + 8)], fill=3)
                    p.line((l + 4, t + 12, l + 9, t + 12), fill=0)
                    page.tint(box, 1)
                elif cell == 'M':
                    p = page.pen
                    p.ellipse((l + 4, t + 4, l + 11, t + 11), fill=0)
                    for dx, dy in ((0, -6), (0, 6), (-6, 0), (6, 0)):
                        p.line((l + 7 + dx // 2, t + 7 + dy // 2, l + 7 + dx, t + 7 + dy), fill=0)
                    p.point((l + 6, t + 6), fill=3)
                    page.tint(box, 3)
            else:
                page.pen.rectangle(box, outline=1)
                if cell != '.':
                    page.text(l + 3, t + 1, cell, 3, 2)
                page.tint(box, {'1': 5, '2': 1}.get(cell, 0))
    mini_frame(page, 'MINESWEEPER')
    return page


def title_blocks():
    page = Page('mini_title_blocks')
    p = page.pen
    # A well in cross-section: a stack with one gap and a bar on its way down.
    p.line((39, 16, 39, 64), fill=1)
    p.line((120, 16, 120, 64), fill=1)
    p.line((39, 64, 120, 64), fill=1)
    stack = {(0, 5): 1, (1, 5): 1, (2, 5): 3, (3, 5): 3, (5, 5): 2, (6, 5): 2, (7, 5): 5, (8, 5): 5, (9, 5): 4,
             (0, 4): 4, (1, 4): 1, (2, 4): 3, (3, 4): 3, (5, 4): 6, (6, 4): 6, (7, 4): 5, (8, 4): 4, (9, 4): 4,
             (0, 3): 4, (1, 3): 7, (7, 3): 6, (8, 3): 6, (9, 3): 7,
             (4, 0): 2, (4, 1): 2, (4, 2): 2}
    for (cx, cy), slot in stack.items():
        l, t = 40 + 8 * cx, 16 + 8 * cy
        bevel(page, (l, t, l + 7, t + 7))
        page.tint((l, t, l + 7, t + 7), slot)
    # Open brackets mark where the bar will land.
    for cy in (4, 5):
        l, t = 40 + 8 * 4, 16 + 8 * cy
        p.line((l + 1, t + 1, l + 2, t + 1), fill=2); p.line((l + 1, t + 1, l + 1, t + 2), fill=2)
        p.line((l + 5, t + 6, l + 6, t + 6), fill=2); p.line((l + 6, t + 5, l + 6, t + 6), fill=2)
        page.tint((l, t, l + 7, t + 7), 2)
    for x, y in ((20, 24), (140, 36), (26, 52)):
        page.star(x, y, 2)
    mini_frame(page, 'BLOCK RUN')
    return page


def title_ski():
    page = Page('mini_title_ski')
    p = page.pen
    # Peaks against a dawn sky, then a slope of snow with pines, a gate and
    # a skier. Each band keeps to one palette, so the snow stays one color.
    p.rectangle((0, 16, 159, 39), fill=3)
    p.polygon([(0, 36), (24, 20), (44, 30), (70, 17), (98, 32), (124, 19), (159, 34), (159, 39), (0, 39)], fill=1)
    for x, y in ((24, 20), (70, 17), (124, 19)):
        p.polygon([(x, y), (x + 6, y + 4), (x + 2, y + 3), (x, y + 5), (x - 2, y + 3), (x - 6, y + 4)], fill=2)
    page.tint((0, 16, 159, 39), 4)
    p.rectangle((0, 40, 159, 63), fill=3)
    for x, y in ((6, 44), (40, 52), (118, 46), (150, 56)):
        p.line((x, y, x + 9, y), fill=2)
    page.tint((0, 40, 159, 63), 5)
    for x, y in ((16, 41), (138, 45), (110, 40), (30, 48)):
        p.polygon([(x, y), (x + 5, y + 8), (x - 5, y + 8)], fill=1)
        p.polygon([(x, y + 4), (x + 6, y + 13), (x - 6, y + 13)], fill=1)
        p.line((x - 4, y + 12, x + 1, y + 9), fill=2)
        p.line((x, y + 14, x, y + 15), fill=0)
    for x in (58, 94):
        p.line((x, 47, x, 60), fill=0)
        p.polygon([(x + 1, 47), (x + 7, 50), (x + 1, 53)], fill=1 if x < 70 else 2)
    # The skier, mid-carve between the gate poles, throwing up snow.
    sx, sy = 74, 44
    p.ellipse((sx + 3, sy, sx + 7, sy + 4), fill=0)
    p.polygon([(sx + 2, sy + 5), (sx + 8, sy + 5), (sx + 9, sy + 11), (sx + 1, sy + 11)], fill=0)
    p.line((sx + 3, sy + 6, sx + 7, sy + 6), fill=2)
    p.line((sx, sy + 7, sx - 3, sy + 13), fill=1)
    p.line((sx + 10, sy + 7, sx + 13, sy + 12), fill=1)
    p.line((sx - 2, sy + 14, sx + 12, sy + 11), fill=0)
    p.line((sx - 1, sy + 15, sx + 13, sy + 12), fill=1)
    for dx, dy in ((-6, 12), (-8, 9), (-4, 8), (-10, 13)):
        p.point((sx + dx, sy + dy), fill=2)
    mini_frame(page, 'PRISM SKI')
    return page


SUIT_ART = {'S': (4, 14, 31, 31, 31, 4, 14), 'H': (10, 31, 31, 31, 14, 4, 0),
            'C': (14, 14, 31, 31, 21, 4, 14), 'D': (4, 14, 14, 31, 14, 14, 4)}


def title_cells():
    page = Page('mini_title_cells')
    p = page.pen
    # A run of five cards, red and black in turn, fanned in an arch.
    for i, (rank, suit) in enumerate((('8', 'S'), ('7', 'H'), ('6', 'C'), ('5', 'D'), ('4', 'S'))):
        l, t = 20 + 24 * i, (26, 19, 16, 19, 26)[i]
        # Card faces sit on ink, the same in every palette, so each card's
        # palette can fill its columns from the top of the art to the logo.
        p.rectangle((l, t, l + 21, t + 37), fill=3, outline=1)
        page.text(l + 3, t + 3, rank, 0 if suit in 'SC' else 1)
        for row, bits in enumerate(SUIT_ART[suit]):
            for col in range(5):
                if bits & (16 >> col):
                    p.point((l + 9 + col, t + 3 + row), fill=0 if suit in 'SC' else 1)
        # A large pip in the middle of the face.
        for row, bits in enumerate(SUIT_ART[suit]):
            for col in range(5):
                if bits & (16 >> col):
                    p.rectangle((l + 6 + 2 * col, t + 16 + 2 * row, l + 7 + 2 * col, t + 17 + 2 * row),
                                fill=0 if suit in 'SC' else 1)
        page.tint((l, 16, l + 23, 71), 0 if suit in 'SC' else 1)
    mini_frame(page, 'FREE CELL')
    return page


def title_mahjong():
    page = Page('mini_title_mahjong')
    p = page.pen
    # A small pyramid of tiles bearing Sudoku pieces.
    layout = [((64, 16), '5', 4), ((88, 16), '9', 6),
              ((40, 32), '2', 2), ((64, 32), '7', 3), ((88, 32), '4', 5), ((112, 32), '2', 2),
              ((16, 48), '1', 1), ((40, 48), '6', 7), ((64, 48), '3', 2), ((88, 48), '8', 4),
              ((112, 48), '6', 7), ((136, 48), '1', 1)]
    for (l, t), digit, slot in layout:
        p.rectangle((l, t, l + 15, t + 13), fill=2, outline=1)
        p.line((l + 1, t + 14, l + 15, t + 14), fill=1)
        p.line((l + 1, t + 15, l + 15, t + 15), fill=0)
        p.line((l + 1, t + 1, l + 14, t + 1), fill=3)
        page.text(l + 5, t + 4, digit, 3)
        page.tint((l, t, l + 15, t + 15), slot)
    mini_frame(page, 'MAHJONG')
    return page


def block_records():
    page = Page('block_records')
    header(page, 'RECORDS')
    # Values sit on tile rows 7, 9, 11 and 13; practice uses rows 15 to 17.
    page.text(16, 41, 'CHALLENGES WON', 3)
    page.text(16, 57, 'ONE PUZZLE', 2)
    page.text(16, 73, 'ALL PUZZLES', 2)
    page.pen.line((8, 84, 151, 84), fill=1)
    page.text(16, 89, 'PUZZLES SOLVED', 2)
    page.text(16, 105, 'TIME ATTACK BESTS', 2)
    page.pen.line((8, 116, 151, 116), fill=1)
    page.text(16, 121, 'PRACTICE', 3)
    return page


def books():
    """Records > Books: one row per book, Starter first. The game draws each
    book's 32 squares into tiles 10-17 of its two rows and the count below
    its name."""
    page = Page('books')
    header(page, 'BOOKS')
    for i, (book, slot) in enumerate(((4, 5), (0, 1), (1, 2), (2, 3), (3, 4))):
        top = 24 + 24 * i
        page.text(16, top + 1, BOOKS[book], 3)
        page.tint((72, top, 143, top + 15), slot)
        if i:
            page.pen.line((8, top - 4, 151, top - 4), fill=1)
    # Key: an empty square, a solved one and one with an Insane best.
    for x, fill, word in ((8, None, 'TO DO'), (54, 2, 'SOLVED'), (106, 3, 'INSANE')):
        page.pen.rectangle((x, 138, x + 2, 143), fill=fill, outline=1 if fill is None else fill)
        page.text(x + 6, 137, word, 2)
    return page


def submit():
    page = Page('submit')
    header(page, 'SUBMIT GRID')
    page.text(16, 33, 'EMPTY CELLS', 2)
    page.pen.line((8, 52, 151, 52), fill=1)
    page.text(16, 62, 'EVERY BOX IS CHECKED.', 3)
    page.text(16, 76, 'A WRONG OR EMPTY BOX', 3)
    page.text(16, 88, 'STARTS A CHALLENGE.', 3)
    page.pen.line((8, 104, 151, 104), fill=1)
    page.text(16, 114, 'A SUBMIT', 3)
    page.tint((16, 112, 23, 120), 3)
    page.text(16, 130, 'B KEEP SOLVING', 2)
    return page


def link():
    page = Page('link')
    header(page, 'LINK MATCH')
    return page


def daily():
    page=Page('library_daily'); header(page,'LEVEL SELECT'); p=page.pen
    slot=7
    for line in [((8,23),(145,23),(151,29),(151,73),(14,73),(8,67),(8,23)),
                 ((11,27),(11,65),(16,70),(146,70))]: p.line(line,fill=1)
    page.tint((8,18,151,79),slot)
    page.text(18,29,'EVERY DAY',2)
    page.text(17,41,'DAILY',3,2)
    page.text(18,60,'REMIX',2)
    emblem(page,121,48,5)
    # Dynamic labels sit on rows 10, 12, 13, 14 and 16, as on the books.
    page.text(9,80,'DAY',2)
    page.text(9,120,'< > DAY      ^ v BOOK',2)
    page.text(8,136,'SELECT GUIDE START NEXT',2)
    return page


def pause():
    # The game draws the menu items (up to seven in Sane Classic), so this
    # header is one tile row: PAUSED and LEVEL share row 0 with the number.
    page=Page('pause'); p=page.pen
    p.polygon([(8,4),(12,0),(16,4),(12,8)],fill=2)
    p.line([(8,4),(12,0),(14,2)],fill=3)
    page.tint((8,0,15,8),2)
    page.text(21,1,'PAUSED')
    page.text(81,1,'LEVEL',2)
    p.line((8,12,151,12),fill=1)
    return page


def timed_pause():
    page = Page('timed_pause')
    header(page, 'PAUSED')
    page.text(16, 24, 'TIME ATTACK', 3)
    page.text(16, 40, 'TIME', 2)
    page.text(16, 49, 'BEST', 2)
    page.pen.line((16, 60, 143, 60), fill=1)
    for i, title in enumerate(('RESUME', 'RESTART', 'LEVEL SELECT', 'HOW TO PLAY')):
        page.text(35, 66 + 16 * i, title)
    page.pen.line((16, 124, 143, 124), fill=1)
    page.text(16, 127, 'A CHOOSE      B BACK', 3)
    return page


def win():
    page=Page('win'); header(page,'LEVEL CLEARED'); p=page.pen
    # Radiating lozenges repeat the fanlight silhouette from the title.
    for i in range(3):
        width=47-i*9; h=24-i*4
        p.line([(80,49-h),(80+width,49),(80,49+h),(80-width,49),(80,49-h)],fill=(1,2,1)[i])
    gem(page,80,49,16)
    for x,y in [(25,34),(135,34),(21,58),(139,58),(47,25),(113,25)]:page.star(x,y,3)
    for a,slot in [(0,4),(32,6),(56,1),(72,3),(80,7),(96,2),(120,5)]:
        page.tint((a,18,min(159,a+31),79),slot)
    page.text(16,84,'LEVEL',2); page.text(85,84,'CLEARED',2)
    return page


def timed_win():
    page = Page('timed_win')
    header(page, 'LEVEL CLEARED')
    page.text(105, 40, 'LV', 2)
    page.pen.line((16, 61, 143, 61), fill=1)
    for i, title in enumerate(('TIME', 'BEST', 'POINTS')):
        page.text(16, 66 + 16 * i, title, 2)
    page.pen.line((16, 113, 143, 113), fill=1)
    return page


def bitplanes(tile):
    out=bytearray()
    for y in range(8):
        row=[tile.getpixel((x,y)) for x in range(8)]
        for bit in (0,1): out.append(sum(((c>>bit)&1)<<(7-x) for x,c in enumerate(row)))
    return bytes(out)


def pack(page):
    bank=[]; seen={}; tilemap=[]; attrs=[]
    for row in range(18):
        for col in range(20):
            tile=page.pixels.crop((8*col,8*row,8*col+8,8*row+8))
            bits=bitplanes(tile)
            if bits not in seen:
                idx=len(bank); bank.append(bits)
                for flags,flip in [(0,None),(32,Image.Transpose.FLIP_LEFT_RIGHT),(64,Image.Transpose.FLIP_TOP_BOTTOM),(96,Image.Transpose.ROTATE_180)]:
                    seen.setdefault(bitplanes(tile.transpose(flip) if flip is not None else tile),(idx,flags))
            idx,flags=seen[bits]
            tilemap.append(idx); attrs.append(page.attrs.getpixel((col,row))|flags)
    return b''.join(bank),tilemap,attrs


def c_array(name,data):
    lines=[', '.join(f'0x{v:02x}' for v in data[i:i+16])+',' for i in range(0,len(data),16)]
    return 'static const unsigned char '+name+'[] = {\n    '+'\n    '.join(lines)+'\n};\n'


def write_art(pages, bundle, guard=None):
    output=['/* Generated by tools/draw_screens.py. */', '#pragma bank 255', '#include "prism_page.h"','']
    if guard: output[3:3]=['#include "prism_mini.h"', '#if '+guard]
    for page in pages:
        tiles,tilemap,attrs=pack(page); count=len(tiles)//16
        print(f'{page.name:<15} {count:3} tiles')
        if count> (250 if page.name=='title' else 170): raise ValueError('Page exceeds tile budget')
        for suffix,data in [('tiles',tiles),('map',tilemap),('attrs',attrs)]:
            output.append(c_array(page.name+'_'+suffix,data))
        output.append(f'void prism_load_{page.name}(void) BANKED {{\n    prism_load_page({count}, {page.name}_tiles, {page.name}_map, {page.name}_attrs);\n}}\n')
    if guard: output.append('#endif')
    (ROOT/'src'/('prism_art_'+bundle+'.c')).write_text('\n'.join(output))


def avatar_tiles():
    """Sixteen-pixel glass badges, with one empty setting for an unused slot."""
    icons = [Image.new('L', (16, 16)) for _ in range(9)]
    diamond, leaf, moon, flame, star, wave, flower, bolt, empty = map(ImageDraw.Draw, icons)
    diamond.polygon([(4,2),(11,2),(15,6),(8,14),(0,6)], fill=2)
    diamond.polygon([(4,2),(7,2),(5,6),(1,6)], fill=3)
    diamond.polygon([(9,2),(11,2),(15,6),(10,6)], fill=1)
    diamond.line([(5,6),(8,13),(10,6),(5,6)], fill=3)
    leaf.polygon([(1,13),(1,8),(4,4),(9,2),(14,1),(14,6),(12,10),(7,13)], fill=2)
    leaf.line([(1,14),(5,10),(9,7),(12,4)], fill=3)
    leaf.line([(6,8),(6,6)], fill=1)
    moon.ellipse((1,1,14,14), fill=2)
    moon.arc((1,1,14,14), 75, 265, fill=3)
    moon.ellipse((6,-2,17,10), fill=0)
    moon.point((12,3), fill=3)
    flame.polygon([(2,9),(4,5),(5,7),(8,1),(9,6),(12,4),(13,8),(14,11),
                   (11,14),(5,14),(2,12)], fill=2)
    flame.polygon([(5,11),(8,6),(8,9),(10,9),(11,12),(8,14)], fill=3)
    star.polygon([(8,0),(10,5),(15,6),(11,10),(12,15),(8,12),(3,15),
                  (4,10),(0,6),(6,5)], fill=2)
    star.polygon([(8,1),(8,8),(1,6),(6,6)], fill=3)
    star.line([(8,8),(11,14)], fill=1)
    wave.polygon([(0,12),(3,8),(5,4),(8,2),(12,2),(15,5),(11,5),(9,7),(9,9),
                  (12,11),(15,9),(14,13),(10,14),(5,12),(1,14)], fill=2)
    wave.line([(1,11),(3,8),(5,4),(8,2),(12,2)], fill=3)
    wave.line([(9,7),(9,9),(12,11)], fill=1)
    for bounds in [(5,0,10,7),(9,4,15,10),(7,9,12,15),(2,9,7,15),(0,4,6,10)]:
        flower.ellipse(bounds, fill=2, outline=1)
    flower.ellipse((5,5,10,10), fill=3)
    bolt.polygon([(8,1),(14,1),(9,6),(14,6),(3,15),(6,9),(1,9)], fill=2)
    bolt.line([(1,9),(8,1),(14,1)], fill=3)
    bolt.line([(3,15),(11,8)], fill=1)
    empty.polygon([(8,1),(14,7),(8,14),(1,7)], outline=1)
    empty.line((5,7,10,7), fill=2)
    empty.line((8,5,8,10), fill=2)
    return b''.join(bitplanes(icon.crop((x,y,x+8,y+8)))
                    for icon in icons for y in (0,8) for x in (0,8))


def write_font():
    # Bank 0 holds the text face, and portraits occupy tiles 0..35 in bank 1.
    chars=' 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/<>-.:^'
    singles=bytearray(); big=bytearray()
    for ch in chars:
        im=Image.new('L',(8,8)); lettering(im,(1,0),ch); singles.extend(bitplanes(im))
    for ch in '0123456789':
        im=Image.new('L',(16,16)); lettering(im,(2,1),ch,scale=2)
        for y in (0,8):
            for x in (0,8): big.extend(bitplanes(im.crop((x,y,x+8,y+8))))
    # Starter puzzles are S01-S32. Only the top half of the large S is new:
    # its lower half matches the 3, so it fits the two tiles left in VRAM.
    GLYPHS['$']=(15,16,16,14,1,1,30)
    im=Image.new('L',(16,16)); lettering(im,(2,1),'$',scale=2)
    three=Image.new('L',(16,16)); lettering(three,(2,1),'3',scale=2)
    if im.crop((0,8,16,16)).tobytes()!=three.crop((0,8,16,16)).tobytes():
        raise ValueError('The large S no longer shares the lower half of the 3')
    for x in (0,8): big.extend(bitplanes(im.crop((x,0,x+8,8))))
    del GLYPHS['$']
    packed=[]
    for ramp in PALETTES:
        for entry in ramp:
            r,g,b=bytes.fromhex(entry); packed.append((r>>3)|((g>>3)<<5)|((b>>3)<<10))
    palette=',\n    '.join(', '.join(f'0x{n:04x}' for n in packed[i:i+4]) for i in range(0,len(packed),4))
    data='/* Generated by tools/draw_screens.py. */\nstatic const uint16_t menu_palettes[] = {\n    '+palette+'\n};\n'
    data += c_array('small_glyphs',singles)+c_array('large_digits',big)+c_array('profile_icons',avatar_tiles())
    (ROOT/'include/prism_face.h').write_text(data)


def launch_pixels(page, path):
    """Save a page as a GB Studio background PNG and return its tileColors."""
    # tileDataIndexFn in GB Studio maps green >=205 to 0, >=130 to 1,
    # >=65 to 2, and below 65 to 3. The engine palette puts ink at index 0.
    engine_shades = ['e0f8cf', '86c06c', '306850', '071821']
    source = page.pixels.convert('P')
    source.putpalette(b''.join(bytes.fromhex(color) for color in engine_shades))
    source.convert('RGB').save(path)

    def encoded_run(value, run):
        count = sum(1 for _ in run)
        suffix = '!' if count == 1 else f'{count:x}+'
        return f'{value:02x}' + suffix

    return ''.join(encoded_run(n, run) for n, run in groupby(page.attrs.tobytes()))


def write_mini_launch(page, slug):
    """A mini ROM's pre-game scene shows its own title. tools/build_minis.py
    puts these in place of the Sudoku title in its copy of the project."""
    folder = Path(__file__).resolve().parent / 'mini_launch'
    folder.mkdir(exist_ok=True)
    colors = launch_pixels(page, folder / (slug + '.png'))
    (folder / (slug + '.json')).write_text(json.dumps({'tileColors': colors}, indent=2) + '\n')


def write_launch_background(page):
    """Give GB Studio's pre-game scene the same pixels and RGB555 ramps as the title."""
    project = ROOT.parents[2]
    backgrounds = project / 'assets/backgrounds'

    def write_json(path, data):
        path.write_text(json.dumps(data, indent=2) + '\n')

    colors = launch_pixels(page, backgrounds / 'prism_title.png')
    descriptor = backgrounds / 'prism_title.png.gbsres'
    resource = json.loads(descriptor.read_text())
    resource['autoColor'] = False
    resource['tileColors'] = colors
    write_json(descriptor, resource)

    palette_ids = []
    for name, ramp in zip(('Ink', 'Dawn', 'Tide', 'Ember', 'Nova', 'Azure', 'Rose', 'Gold'), PALETTES):
        palette_id = 'prism-glass-' + name.lower()
        palette_ids.append(palette_id)
        palette = {'_resourceType': 'palette', 'id': palette_id, 'name': 'Prism ' + name,
                   'colors': [color.upper() for color in ramp]}
        write_json(project / 'project/palettes' / (palette_id + '.gbsres'), palette)

    descriptor = project / 'project/scenes/start/scene.gbsres'
    scene = json.loads(descriptor.read_text())
    scene['paletteIds'] = palette_ids
    write_json(descriptor, scene)


if __name__=='__main__':
    parser=ArgumentParser(__doc__); parser.add_argument('--preview',type=Path)
    options=parser.parse_args()
    groups={'title':[title()],'books_a':[library(0),library(1)],'books_b':[library(2),library(3)],
            'menus':[guide(),pause(),win(),insane_guide()],
            'profiles':[profiles(),editor(),setup(),block_records(),books()],
            'trials':[timed_pause(),timed_win(),challenge_notice(),challenge_notice(True),block_end(),ski_notice()],
            'confirm':[submit(),link()],'cards':[cells_notice(),mahjong_notice()],'daily':[daily()],'starter':[library(4)]}
    # Standalone minis (see tools/build_minis.py) open on these pages instead
    # of the Sudoku's notices. The full game leaves them out.
    minis={'minis_a':[mini_intro('mines',challenge_notice(True),82),mini_intro('blocks',challenge_notice(),82),
                      mini_intro('ski',ski_notice(),72)],
           'minis_b':[mini_intro('cells',cells_notice(),82),mini_intro('mahjong',mahjong_notice(),82),mini_end()],
           'minis_c':[title_mines(),title_blocks(),title_ski()],
           'minis_d':[title_cells(),title_mahjong()]}
    for bundle,pages in list(groups.items())+list(minis.items()):
        write_art(pages,bundle,'PRISM_MINI' if bundle in minis else None)
        if options.preview:
            options.preview.mkdir(parents=True,exist_ok=True)
            for page in pages:page.rgb().resize((480,432),Image.Resampling.NEAREST).save(options.preview/(page.name+'.png'))
    write_font()
    write_launch_background(groups['title'][0])
    for page, slug in zip(minis['minis_c'] + minis['minis_d'],
                          ('minesweeper', 'block-run', 'prism-ski', 'free-cell', 'mahjong')):
        write_mini_launch(page, slug)
