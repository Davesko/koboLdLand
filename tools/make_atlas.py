#!/usr/bin/env python3
"""Az ideiglenes textúralap (graphics/atlas.png) elkészítése.

128x256 képpont, 16x16-os csempékből. A sorrend a source/gfx.h TILE_ listája.
Ha valaki kézzel átrajzolja a képet, ezt a programot többé ne futtassátok.
Kell hozzá: pip install pillow
"""
import math
import os
import random

from PIL import Image

KEY = (255, 0, 255)  # Átlátszó szín
random.seed(7)
atlas = Image.new("RGB", (128, 256), KEY)


def tile(index, paint):
    ox, oy = index % 8 * 16, index // 8 * 16
    for y in range(16):
        for x in range(16):
            color = paint(x, y)
            if color is not None:
                atlas.putpixel((ox + x, oy + y), color)


def noise(*colors):
    return lambda x, y: random.choice(colors)


def speckle(base, spots, count):
    points = {(random.randrange(16), random.randrange(16)): random.choice(spots)
              for _ in range(count)}
    return lambda x, y: points.get((x, y), base)


def bricks(base, line, light):
    def paint(x, y):
        shift = 4 if y // 4 % 2 else 0
        if y % 4 == 3 or (x + shift) % 8 == 7:
            return line
        return light if y % 4 == 0 else base
    return paint


def planks(base, line, light):
    return lambda x, y: line if y % 5 == 4 else (light if (x * 3 + y) % 11 == 0 else base)


def grass(flowers):
    blades = speckle((96, 176, 72), [(120, 200, 88), (72, 144, 56)], 60)
    blooms = {(3, 4): (248, 224, 96), (11, 9): (240, 144, 192), (6, 13): (248, 248, 248)}
    return lambda x, y: blooms.get((x, y), blades(x, y)) if flowers else blades(x, y)


def leaves(dark, base, light):
    return lambda x, y: [base, light, base, dark][(x // 2 + y // 2 * 3 + (x * y) % 3) % 4]


def ring(center, colors, limits):
    def paint(x, y):
        d = math.hypot(x - 7.5, y - center)
        for color, limit in zip(colors, limits):
            if d < limit:
                return color
        return None
    return paint


def eyes(x, y):
    # Félig lecsukott, vörös szemek: ettől álmos a kobold.
    for left in (1, 10):
        if left <= x < left + 5:
            if y in (5, 6):
                return (56, 72, 32)
            if y in (7, 8, 9):
                if left + 1 < x < left + 4 and y < 9:
                    return (24, 16, 24)
                return (248, 208, 200) if y < 9 else (208, 72, 72)
    if 4 <= x <= 11 and y == 14:
        return (72, 32, 32)
    return None


def cap(x, y):
    for cx, cy in ((3, 4), (11, 3), (7, 10), (14, 12)):
        if (x - cx) ** 2 + (y - cy) ** 2 < 5:
            return (255, 240, 216)
    return (216, 72, 128)


def door(x, y):
    if 4 <= x < 12 and y >= 4:
        return (56, 32, 16) if x in (4, 11) or y == 4 else (120, 72, 40)
    return bricks((208, 176, 120), (152, 120, 80), (224, 200, 144))(x, y)


def flame(x, y):
    width = 7 * (y / 15) ** 0.7
    d = abs(x - 7.5 + math.sin(y) * 0.8)
    if d > width:
        return None
    return (255, 240, 144) if d < width * 0.4 else ((255, 168, 48) if d < width * 0.75 else (232, 80, 32))


def spark(x, y):
    d = abs(x - 7.5) * abs(y - 7.5)
    return (255, 255, 255) if d < 4 and abs(x - 7.5) + abs(y - 7.5) < 8 else None


def shield(x, y):
    d = math.hypot(x - 7.5, y - 7.5)
    if d < 2.5:
        return (248, 216, 96)
    return (232, 232, 240) if d > 6.5 else ((184, 184, 200) if (x + y) % 2 else (160, 160, 176))


def mail(x, y):
    return (200, 200, 208) if (x + y % 4 // 2 * 2) % 4 in (0, 1) and y % 2 == 0 else (112, 112, 128)


def plate(x, y):
    if x in (0, 15) or y in (0, 15):
        return (120, 120, 136)
    return (248, 248, 255) if x - y in (2, 3) else (200, 200, 216)


def rasta(x, y):
    return [(200, 48, 40), (240, 200, 56), (56, 144, 64), (40, 32, 32)][y // 4]


def gem(x, y):
    d = abs(x - 7.5) + abs(y - 7.5)
    return None if d > 7 else ((255, 255, 255) if x + y < 13 else (208, 208, 216))


TILES = [
    grass(False), grass(False), grass(True),
    speckle((192, 160, 104), [(168, 136, 80), (216, 184, 128)], 50),
    speckle((120, 80, 152), [(152, 104, 184), (88, 56, 120), (96, 224, 192)], 60),
    speckle((136, 128, 120), [(112, 104, 96), (160, 152, 144)], 70),
    speckle((80, 64, 64), [(104, 80, 72), (56, 40, 48), (232, 104, 40)], 60),
    speckle((232, 240, 248), [(208, 224, 240), (255, 255, 255)], 50),
    speckle((224, 200, 136), [(208, 184, 120), (240, 216, 160)], 50),
    lambda x, y: (144, 216, 240) if (y + (x // 4) % 2 * 2) % 8 == 0 and x % 8 < 5 else (64, 144, 208),
    planks((160, 112, 64), (96, 64, 32), (184, 136, 80)),
    lambda x, y: (88, 56, 32) if (x + y // 5) % 4 == 0 else (120, 80, 48),
    leaves((40, 104, 48), (56, 136, 64), (88, 168, 80)),
    bricks((208, 176, 120), (152, 120, 80), (224, 200, 144)),
    bricks((176, 80, 48), (112, 48, 32), (208, 112, 64)),
    door,
    cap,
    lambda x, y: (240, 224, 192) if x % 5 else (208, 184, 152),
    lambda x, y: (16, 12, 20),
    lambda x, y: (200, 168, 112) if x % 8 < 6 else (160, 72, 56),
    speckle((104, 96, 104), [(80, 72, 80), (96, 224, 232), (128, 120, 128)], 60),
    lambda x, y: (255, 216, 96) if (x * 5 + y * 3) % 13 < 3 else ((232, 80, 24) if (x + y * 2) % 7 < 4 else (248, 136, 40)),
    leaves((72, 112, 120), (224, 236, 244), (248, 252, 255)),
    lambda x, y: (120, 80, 48) if y % 4 else (72, 48, 24),
    lambda x, y: (208, 208, 208) if (x + y // 3 % 2 * 2) % 4 == 0 and y % 3 == 0 else (248, 248, 248),
    eyes,
    rasta,
    lambda x, y: (208, 208, 208) if x % 5 == 0 else (248, 248, 248),
    speckle((176, 120, 72), [(152, 96, 56), (200, 144, 88)], 50),
    mail,
    plate,
    lambda x, y: (255, 255, 255) if x in (6, 7) else (192, 200, 216),
    ring(7.5, [(255, 255, 255), (232, 232, 240), (208, 208, 224)], [3, 5.5, 7.5]),
    flame,
    spark,
    lambda x, y: (240, 240, 240),
    gem,
    shield,
    lambda x, y: (216, 216, 216) if x % 3 == 0 else (255, 255, 255),
    lambda x, y: (168, 128, 56) if (x * 2 + y) % 5 == 0 else (224, 192, 104),
    lambda x, y: (56, 32, 24) if abs(x - 7.5) < y / 2.6 else ((200, 168, 112) if x % 8 < 6 else (160, 72, 56)),
]
# Sebzésszámok: 8x8-as számjegyek, csempénként négy.
FONT = {
    0: "01110100011000110001100011000101110", 1: "00100011000010000100001000010001110",
    2: "01110100010000100110010001000011111", 3: "11110000010000101110000010000111110",
    4: "00010001100101010010111110001000010", 5: "11111100001111000001000011000101110",
    6: "01110100001000011110100011000101110", 7: "11111000010001000100010000100001000",
    8: "01110100011000101110100011000101110", 9: "01110100011000101111000010000101110",
}


def digits(first):
    def lit(x, y):
        d = first + x // 8 + y // 8 * 2
        col, row = x % 8 - 1, y % 8
        if d > 9 or not (0 <= col < 5 and 0 <= row < 7):
            return False
        return FONT[d][row * 5 + col] == "1"

    def paint(x, y):
        if lit(x, y):
            return (255, 255, 255)
        near = [(x + a, y + b) for a in (-1, 0, 1) for b in (-1, 0, 1)
                if (x + a) // 8 == x // 8 and (y + b) // 8 == y // 8]
        return (16, 12, 20) if any(lit(a, b) for a, b in near if a >= 0 and b >= 0) else None
    return paint


TILES += [digits(0), digits(4), digits(8)]
for index, paint in enumerate(TILES):
    tile(index, paint)

# --- A koboldok és a felszerelés csempéi -------------------------------------
# Fehér és szürke: a játék színezi át őket. A sorrend a gfx.h második fele.

HIDE = lambda x, y: (208, 208, 208) if (x + y // 3 % 2 * 2) % 4 == 0 and y % 3 == 0 else (248, 248, 248)


def art(*rows, ink=(255, 255, 255), top=0):
    """Kis rajz: # a tinta, o fekete, + világosszürke, - sötétszürke, r piros, a pont átlátszó."""
    colors = {"#": ink, "o": (24, 16, 24), "+": (208, 208, 208), "-": (112, 112, 128), "r": (208, 72, 72),
              "w": (255, 255, 255), "g": (248, 208, 96)}

    def paint(x, y):
        row = rows[y - top] if 0 <= y - top < len(rows) else ""
        return colors.get(row[x]) if x < len(row) else None
    return paint


def both(*rows, top):
    """Szemek: a bal felet rajzoljuk, a jobb a tükörképe."""
    return art(*[r.ljust(8, ".") + r.ljust(8, ".")[::-1] for r in rows], top=top)


def spots(points, size, dark):
    return lambda x, y: dark if any((x - a) ** 2 + (y - b) ** 2 <= size for a, b in points) else HIDE(x, y)


SKINS = [
    spots([(3, 3), (10, 2), (7, 8), (14, 9), (2, 12), (11, 13)], 2, (176, 176, 176)),
    lambda x, y: (168, 168, 168) if (y + abs(x - 8) // 3) % 5 == 0 else HIDE(x, y),
    spots([(2, 4), (13, 11), (12, 2)], 14, (184, 184, 184)),
    lambda x, y: (176, 176, 176) if (y % 4 == 3 and (x + y // 4 * 2) % 4 != 1) or (x + y // 4 * 2) % 4 == 3 and y % 4 == 2 else (248, 248, 248),
    spots([(2, 6), (5, 8), (3, 10), (13, 6), (10, 8), (12, 10), (7, 2), (9, 13)], 0, (152, 152, 152)),
    lambda x, y: (255, 255, 255) if abs(x - 7.5) < 5 - abs(y - 9) / 3 else (184, 184, 184),
    lambda x, y: (160, 160, 160) if y < 3 + (x * 5) % 4 else HIDE(x, y),
]
EYES = [
    both("", "..---...", ".-----..", ".wwwww..", ".wwwww..", ".rrrrr..", top=4),            # Álmos
    both("..ooo...", ".owwwo..", ".wwwww..", ".wwwww..", ".owwwo..", "..ooo...", top=5),   # Kerek
    both("oo......", ".wooo...", ".wwwwo..", ".wwwwo..", "..www...", top=5),               # Dühös
    both("....oo..", "..oowo..", ".owwwo..", ".owwwo..", "..www...", top=5),               # Bús
    both(".ooooo..", ".wwwww..", ".wwwww..", ".ooooo..", top=6),                            # Keskeny
    both(".oooooo.", "owwwwwo.", "owwwwwwo", "owwwwwwo", "owwwwwwo", "owwwwwo.", ".ooooo..", top=4),  # Óriás
    both("...oo...", "..owwo..", ".owwwwo.", ".wwwww..", "..owo...", top=5),               # Mandula
    both("........", ".ooooo..", ".wwwww..", ".owwwo..", ".rrrrr..", "..rrr...", top=5),   # Karikás
    both("o.......", "ooooo...", ".wwwwo..", ".wwwww..", "..ooo...", top=5),               # Ravasz
    both(".o.o.o..", ".ooooo..", ".wwwww..", ".wwwww..", "..www...", top=4),               # Pillás
    both("..www...", ".wwwww..", ".wwwww..", ".wwwww..", "..www...", top=5),               # Üveges
    both(".rrrrr..", ".wwrww..", ".wwwww..", ".wrwww..", ".rrrrr..", top=5),               # Véreres
    art("................", ".ooooo..........", ".-----....ooo...", ".-----...owwwo..", ".-----...wwwww..",
        ".ooooo...wwwww..", "..........ooo...", top=4),                                     # Kacsintós
    both("..ooo...", ".ooooo..", ".owwwo..", ".owwwo..", ".ooooo..", "..ooo...", top=5),   # Kialvatlan
]
PUPILS = [
    both("..##....", "..o#....", "..##....", top=7), both("..##....", "..oo....", "..##....", "..oo....", top=6),
    both("...o....", "..#o#...", "...o....", top=7), both("........", ".#ooo#..", top=6),
    both("..#.#...", "..###...", "...#....", top=6), both("...#....", "..#o#...", "...#....", top=6),
    both(".####...", ".#oo#...", ".####...", top=6), both("...##...", "...o#...", top=7),
]
BROWS = [
    both(".ooooo..", top=3), both(".oooooo.", ".oooooo.", top=2), both("oo......", ".ooo....", "...ooo..", top=2),
    both("....oo..", "..ooo...", "oo......", top=2), both("...oooo.", "...oo...", top=3),
    art("..ooooooooooo...", "..ooooooooooo...", top=3), both("oo.o....", ".oooooo.", top=2),
]
MOUTHS = [
    art("..oooooooooooo..", "...rrrrrrrrrr...", top=8), art(".o............o.", ".oo..........oo.", "..oooooooooooo..", top=7),
    art("...oooooooooo...", ".ooo........ooo.", ".o............o.", top=8),
    art(".oooooooooooooo.", ".owwowwowwowwoo.", ".owwowwowwowwoo.", ".oooooooooooooo.", top=7),
    art("..oooooooooooo..", "..owo......owo..", "...o........o...", top=8),
    art("..oooooooooooo..", ".....owwowwo....", ".....owwowwo....", ".....oooooo.....", top=8),
    art(".....oooooo.....", "....orrrrrro....", "....orrrrrro....", ".....oooooo.....", top=7),
    art("..oooooooooooo..", ".......rrrr.....", ".......rrrr.....", "........rr......", top=8),
    art("...........ooo..", "......ooooo.....", "..oooo..........", top=7),
    art(".oooooooooooooo.", ".oogwoowwoowgoo.", ".oooooooooooooo.", top=8),
    art("..o.o.o.o.o.o...", "..oooooooooooo..", "..o.o.o.o.o.o...", top=7), art("......oooo......", top=9),
]
MARKS = [
    art("...##...........", "....##..........", ".....##.........", "......##........", ".......##.......", top=2),
    both("", ".######.", ".######.", ".######.", ".######.", top=5),
    both("", "", "##......", "###.....", "##......", top=8), both("", "...##...", "...##...", "...##...", "....#...", top=8),
    both(".......#", "......##", ".....###", "......##", ".......#", top=0),
    art("................", ".##########.....", ".##########.....", ".##########.....", top=5),
    both("##......", ".##.....", "..##....", "...##...", top=9), both("#.#.....", ".#......", "#.#.....", top=10),
    both("########", "########", "########", top=0),
    art("################", "################", "................", "................", "................", "################", top=5),
    both("..#.....", ".###....", "..#.....", top=10), both("#....###", "##....##", "#......#", top=0),
    art("########........", "########........", "########........", "########........", "########........", "########........",
        "########........", "########........", "########........", "########........", "########........", "########........",
        "########........", "########........", "########........", "########........", top=0),
]


def edge(base, rim, inside):
    return lambda x, y: rim if x in (0, 15) or y in (0, 15) else inside(x, y) or base


GEAR = [
    edge((208, 208, 220), (120, 120, 136), lambda x, y: (255, 255, 255) if x % 11 in (2, 3) and y % 11 in (2, 3) else None),
    lambda x, y: (112, 112, 128) if y % 5 == 4 else (248, 248, 255) if y % 5 == 0 else (200, 200, 212),
    edge((192, 192, 204), (112, 112, 128), lambda x, y: (128, 128, 144) if abs((x - 7.5) ** 2 + (y - 7.5) ** 2 - 20) < 5 or x == y else None),
    lambda x, y: (112, 112, 128) if (x + y // 4 % 2 * 2) % 4 == 0 or y % 4 == 3 else (232, 232, 240),
    lambda x, y: (96, 96, 112) if (x % 4 - 1.5) ** 2 + (y % 4 - 1.5) ** 2 < 1 else (208, 208, 216),
    lambda x, y: (255, 248, 216) if x % 5 == 2 and y % 5 == 2 else (184, 184, 184) if (x + y) % 7 == 0 else (224, 224, 224),
    lambda x, y: (120, 120, 120) if (x in (5, 10) and y % 3) or y == 15 else (224, 224, 224) if (x + y * 3) % 9 else (200, 200, 200),
    lambda x, y: (136, 136, 136) if (x + y) % 6 == 0 or (x - y) % 6 == 0 else (232, 232, 232),
    lambda x, y: (128, 128, 128) if (3 <= x <= 8 and 4 <= y <= 9 and (x in (3, 8) or y in (4, 9))) or (y > 12 and x % 4 < 2)
        else (184, 184, 184) if 3 < x < 8 and 4 < y < 9 else (224, 224, 224) if (x * 3 + y) % 7 else (200, 200, 200),
    lambda x, y: (168, 168, 168) if x // 3 % 2 else (248, 248, 248),
    lambda x, y: (255, 255, 255) if (x % 8, y % 8) in ((3, 2), (2, 3), (3, 3), (4, 3), (3, 4)) else (192, 192, 192),
    lambda x, y: (176, 176, 176) if (x // 4 + y // 4) % 2 else (248, 248, 248),
]
CURLS = [
    lambda x, y: (176, 176, 176) if (x % 4 - 1.5) ** 2 + ((y + x // 4 % 2 * 2) % 4 - 1.5) ** 2 < 1 else (255, 255, 255),
    lambda x, y: (192, 192, 192) if (x + (y // 4) % 2) % 4 == 0 else (232, 232, 232) if x % 4 == 2 else (255, 255, 255),
]
SECOND = SKINS + EYES + PUPILS + BROWS + MOUTHS + MARKS  # 64-től
for index, paint in enumerate(SECOND):
    tile(64 + index, paint)
# A hegyek melletti üres helyek
HOLES = [44, 45, 46, 47, 52, 53, 54, 55, 60, 61, 62, 63]
SPARE = 64 + len(SECOND)
for index, paint in zip(HOLES + list(range(SPARE, 128)), GEAR + CURLS):
    tile(index, paint)
assert SPARE + len(CURLS) <= 128

# Távoli hegyek: 64x32 képpont a bal alsó sarokban, körbe ismételhető.
for x in range(64):
    t = x / 64 * 2 * math.pi
    top = 12 - 6 * math.sin(t) - 4 * math.sin(3 * t + 1) - 2 * math.sin(7 * t)
    for y in range(32):
        if y >= top:
            snow = y < top + 4 + x % 3 and top < 11
            atlas.putpixel((x, 96 + y), (255, 255, 255) if snow else (168, 176, 200) if (x + y) % 5 else (152, 160, 184))

# Négy saját, 8x8-as szerepjel az utolsó csempében.
assert SPARE + len(CURLS) == 127
icons = [
    ["...##...", "..####..", "..####..", "...##...", "...##...", "........", "...##...", "...##..."],
    ["..####..", ".##..##.", ".....##.", "....##..", "...##...", "........", "...##...", "...##..."],
    ["..####..", "..#..#..", ".######.", ".######.", ".##..##.", ".######.", ".######.", "........"],
    ["........", ".######.", "########", "########", ".######.", "...##...", "..##....", "........"],
]
def icon(x, y):
    glyph = icons[(y // 8) * 2 + x // 8]
    x, y = x % 8, y % 8
    if glyph[y][x] == "#":
        return (255, 255, 255)
    if any("#" in row[max(0,x-1):x+2] for row in glyph[max(0,y-1):y+2]):
        return (40, 32, 48)

tile(127, icon)

# 255 szín plusz az átlátszó.
used = sorted(set(atlas.getdata()) - {KEY})
assert len(used) < 256
palette = [KEY] + used
out = Image.new("P", atlas.size)
out.putpalette([c for color in palette for c in color] + [0] * (768 - 3 * len(palette)))
lookup = {color: i for i, color in enumerate(palette)}
out.putdata([lookup[p] for p in atlas.getdata()])
path = os.path.join(os.path.dirname(__file__), "..", "graphics", "atlas.png")
out.save(path)
print(len(palette), "szín,", len(TILES) + len(SECOND) + len(GEAR) + len(CURLS), "csempe")
