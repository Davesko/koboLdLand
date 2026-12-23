#!/usr/bin/env python3
"""A kaszinó két textúrája: graphics/casino_cards.png és graphics/casino_signs.png.

cards: 256x256. Fent a rulett 37 rekesze 16x16-ban, utánuk anyagok (fehér, posztó,
fa, bársony, golyó, zseton), 48-tól az 52 lap és a hátlap 25x34-ben, soronként tíz.
signs: 256x256. 32x32-es jelek a source/slots.h sorrendjében (Kobolimposz 0-8,
Csatornabanda 9-21, Csikkonomikon 22-30), a 160. sortól az alsó képernyő betűi.
Minden rajz itt készül, külső kép nincs benne. Kell hozzá: pip install pillow
"""
import math
import os

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KEY = (255, 0, 255)
S = 8  # Ennyiszeres nagyításban rajzol
RED = {1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36}

ui = Image.open(os.path.join(ROOT, "graphics", "uisheet.png"))


def glyph_dots(index):
    ox, oy = index % 32 * 8, 672 + index // 32 * 11
    return [(x, y) for y in range(11) for x in range(8) if ui.getpixel((ox + x, oy + y)) == 5]


def text(image, x, y, string, color):
    for c in string:
        dots = glyph_dots(ord(c) - 32)
        for dx, dy in dots:
            image.putpixel((x + dx, y + dy), color)
        x += max((d[0] for d in dots), default=2) + 2


def shrink(big, w, h):
    """Kicsinyít; a félig fedett szélből tömör vagy átlátszó képpont lesz."""
    small = big.resize((w, h), Image.LANCZOS)
    out = Image.new("RGB", (w, h), KEY)
    for y in range(h):
        for x in range(w):
            r, g, b, a = small.getpixel((x, y))
            if a > 120:
                out.putpixel((x, y), (r, g, b))
    return out


class Pen:
    def __init__(self, w=32, h=32):
        self.w, self.h = w, h
        self.image = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.image)

    def _p(self, points):
        return [(x * S, y * S) for x, y in points]

    def poly(self, points, fill, line=(24, 16, 28), width=1.3):
        self.d.polygon(self._p(points), fill=fill)
        if line:
            self.d.line(self._p(points + points[:2]), fill=line, width=int(width * S), joint="curve")

    def oval(self, x0, y0, x1, y1, fill, line=(24, 16, 28), width=1.3):
        self.d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], fill=fill, outline=line, width=int(width * S) if line else 0)

    def box(self, x0, y0, x1, y1, fill, line=(24, 16, 28), radius=2, width=1.3):
        self.d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius * S, fill=fill, outline=line,
                                 width=int(width * S) if line else 0)

    def line(self, points, fill, width=2):
        self.d.line(self._p(points), fill=fill, width=int(width * S), joint="curve")

    def arc(self, x0, y0, x1, y1, a, b, fill, width=2):
        self.d.arc([x0 * S, y0 * S, x1 * S, y1 * S], a, b, fill=fill, width=int(width * S))

    def done(self):
        return shrink(self.image, self.w, self.h)


def star(cx, cy, outer, inner, n, turn=0):
    out = []
    for i in range(n * 2):
        r = inner if i % 2 else outer
        a = math.pi * i / n - math.pi / 2 + turn
        out.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    return out


def flame(p, cx, cy, s, outer=(248, 128, 24), inner=(255, 232, 104)):
    def shape(k):
        return [(cx, cy - 12 * k * s), (cx + 4 * k * s, cy - 4 * k * s), (cx + 8 * k * s, cy - 6 * k * s), (cx + 9 * k * s, cy + 4 * k * s),
                (cx + 5 * k * s, cy + 10 * k * s), (cx - 5 * k * s, cy + 10 * k * s), (cx - 9 * k * s, cy + 3 * k * s), (cx - 6 * k * s, cy - 5 * k * s),
                (cx - 3 * k * s, cy - 2 * k * s)]
    p.poly(shape(1), outer)
    p.poly([(x, y + 2 * s) for x, y in shape(0.55)], inner, None)


# --- Kobolimposz ---------------------------------------------------------------


def face(p, skin, ears, eye=(208, 56, 56)):
    """Kobold arc: nagy fül, orrmány, félig lecsukott szem."""
    dark = tuple(c * 2 // 3 for c in skin)
    p.poly([(9, 13), (1, 7), (3, 18), (9, 20)], ears)
    p.poly([(23, 13), (31, 7), (29, 18), (23, 20)], ears)
    p.oval(7, 7, 25, 26, skin)
    for x in (10, 17.5):
        p.oval(x, 12, x + 4.5, 17, (250, 244, 220), None)
        p.oval(x + 1.2, 13.6, x + 3.6, 16.8, eye, None)
        p.box(x - 0.5, 11, x + 5, 13.8, dark, None, 1)
    p.oval(13, 16, 19, 21.5, dark, None)


def storm():
    p = Pen()
    face(p, (120, 144, 176), (96, 116, 152), (64, 160, 248))
    p.poly([(7, 20), (9, 28), (13, 26), (16, 31.4), (19, 26), (23, 28), (25, 20), (20, 22), (16, 21), (12, 22)], (240, 244, 248))
    p.poly([(6, 9), (5, 2), (11, 5), (16, 0.6), (21, 5), (27, 2), (26, 9)], (255, 216, 64))
    p.poly([(17, 1), (13, 6), (16, 6), (14, 10), (20, 5), (17, 5)], (255, 250, 200), None)
    return p


def beer():
    p = Pen()
    face(p, (56, 168, 152), (40, 132, 136), (248, 184, 40))
    p.oval(6, 19, 14, 27, (252, 246, 228))
    p.oval(18, 19, 26, 27, (252, 246, 228))
    p.oval(10, 20, 22, 31, (252, 246, 228))
    p.oval(11, 20, 21, 27, (252, 246, 228), None)
    p.box(9, 1, 23, 9, (240, 168, 40), radius=1)
    p.oval(8, -1, 15, 5, (255, 250, 236))
    p.oval(14, -2, 20, 5, (255, 250, 236))
    p.oval(18, -1, 25, 5, (255, 250, 236))
    return p


def butt():
    p = Pen()
    p.poly([(16, 0.6), (4, 9), (2, 30), (30, 30), (28, 9)], (72, 40, 88))
    face(p, (152, 136, 148), (72, 40, 88), (255, 112, 32))
    p.line([(19, 23), (28, 26)], (250, 244, 228), 3.4)
    p.line([(26.5, 25.4), (28.5, 26.2)], (255, 96, 24), 3.6)
    p.line([(29, 24), (27.5, 20), (30, 16.5)], (208, 200, 216), 1.2)
    p.line([(11, 23), (18, 23.4)], (56, 32, 56), 1.3)
    return p


def wild_flame():
    p = Pen()
    p.poly(star(16, 16, 15.4, 11, 12), (255, 208, 48))
    flame(p, 16, 17, 0.85)
    return p


# --- Csatornabanda ---------------------------------------------------------------


def ring(n, r, turn=0.0):
    return [(16 + math.cos(2 * math.pi * i / n + turn) * r, 16 + math.sin(2 * math.pi * i / n + turn) * r) for i in range(n)]


def car():
    """Fehér karosszéria: a játék festi a színére."""
    p = Pen()
    p.poly([(2, 23), (3, 15), (10, 14), (13, 17), (28, 17), (30.5, 24)], (244, 244, 244))
    p.oval(9, 3, 21, 16, (152, 196, 92))
    p.poly([(9, 8), (3, 4), (8, 12)], (152, 196, 92))
    p.poly([(21, 8), (27, 4), (22, 12)], (152, 196, 92))
    p.box(10, 7, 20, 10.6, (64, 48, 72), radius=1.6)
    p.oval(11, 7.6, 14.4, 10.2, (120, 216, 248), None)
    p.oval(16, 7.6, 19.4, 10.2, (120, 216, 248), None)
    p.line([(13, 13.6), (18, 13)], (48, 64, 32), 1.2)
    for x in (4, 20):
        p.oval(x, 20, x + 9, 29, (56, 52, 60))
        p.oval(x + 3, 23, x + 6, 26, (200, 200, 208), None)
    p.box(26, 18.4, 30, 21.4, (255, 240, 128), radius=1)
    return p


def part(kind):
    p = Pen()
    p.box(1, 1, 31, 31, (60, 56, 72), radius=6)
    p.box(3, 3, 29, 29, (112, 108, 128), None, 5)
    if kind == 0:  # Trutyi: feljebb a kövek
        p.oval(5, 10, 27, 28, (104, 224, 72))
        p.poly([(16, 3.6), (24, 13), (19.6, 13), (19.6, 22), (12.4, 22), (12.4, 13), (8, 13)], (250, 255, 216))
    if kind == 1:  # Robbantó: nagyobb tábla
        for sx, sy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
            p.poly([(16 + sx * 11.5, 16 + sy * 11.5), (16 + sx * 3, 16 + sy * 11.5), (16 + sx * 11.5, 16 + sy * 3)], (255, 136, 40))
        p.oval(11.5, 11.5, 20.5, 20.5, (255, 232, 96))
    if kind == 2:  # Kormány: új szín
        p.oval(4.6, 4.6, 27.4, 27.4, (232, 64, 72))
        p.oval(9, 9, 23, 23, (112, 108, 128))
        for a in (-90, 30, 150):
            p.line([(16, 16), (16 + 9.5 * math.cos(math.radians(a)), 16 + 9.5 * math.sin(math.radians(a)))], (24, 16, 28), 4)
        p.oval(12.4, 12.4, 19.6, 19.6, (248, 208, 72))
    if kind == 3:  # Érme
        p.oval(5, 5, 27, 27, (248, 192, 40))
        p.oval(8.4, 8.4, 23.6, 23.6, (255, 226, 104), (176, 112, 16), 1)
        flame(p, 16, 16.6, 0.48, (200, 104, 16), (255, 246, 176))
    if kind == 4:  # Szorzó
        p.poly(star(16, 16, 13.4, 10, 10), (152, 88, 232))
        p.line([(10.4, 10.4), (21.6, 21.6)], (255, 255, 255), 4)
        p.line([(21.6, 10.4), (10.4, 21.6)], (255, 255, 255), 4)
    if kind == 5:  # Benzin
        p.box(8, 9, 25, 28, (232, 56, 40))
        p.box(11, 4, 19, 9, (232, 56, 40), radius=1)
        p.line([(20, 8), (26, 4)], (24, 16, 28), 3.4)
        p.poly([(18, 11), (12, 19.6), (16, 19.6), (14, 26), (21.6, 17), (17.4, 17)], (255, 236, 96))
    if kind == 6:  # Bónuszkulcs
        p.oval(4.6, 8, 17, 20.4, (255, 216, 56))
        p.oval(8.4, 11.8, 13.2, 16.6, (112, 108, 128))
        p.line([(16, 15), (27.4, 24)], (24, 16, 28), 5.6)
        p.line([(16, 15), (27, 23.7)], (255, 216, 56), 3)
        p.line([(22, 20), (19.6, 24)], (255, 216, 56), 2.6)
        p.line([(26, 23), (23.4, 27)], (255, 216, 56), 2.6)
    return p


# --- Kobold figurák: minden gépnek a sajátjai -------------------------------------


def disc(color, shape=None):
    """Színes háttér a fej mögé: a színéről messziről is felismerni a jelet."""
    p = Pen()
    light = tuple(min(255, c + 60) for c in color)
    points = shape or ring(20, 15.2)
    p.poly(points, color, width=1.6)
    p.poly([(16 + (x - 16) * 0.86, 15.4 + (y - 16) * 0.84) for x, y in points], light, None)
    p.poly([(16 + (x - 16) * 0.8, 16.2 + (y - 16) * 0.8) for x, y in points], color, None)
    return p


def kobold(p, skin, ears="up", eye=(208, 56, 56), sleepy=True, teeth=False):
    """Kisebb fej a háttérre: a fül alakja, a szem és a száj változik."""
    dark = tuple(c * 3 // 5 for c in skin)
    if ears == "up":
        p.poly([(10, 13), (4.4, 4.6), (13, 9)], skin)
        p.poly([(22, 13), (27.6, 4.6), (19, 9)], skin)
    if ears == "wide":
        p.poly([(9, 13), (0.8, 10), (4, 18), (9, 19)], skin)
        p.poly([(23, 13), (31.2, 10), (28, 18), (23, 19)], skin)
    if ears == "down":
        p.poly([(9, 11), (2.6, 16), (4, 25), (9.4, 19)], skin)
        p.poly([(23, 11), (29.4, 16), (28, 25), (22.6, 19)], skin)
    p.oval(7.6, 8, 24.4, 26, skin)
    for x in (10, 17.4):
        p.oval(x, 12.4, x + 4.6, 17.4, (252, 246, 224), None)
        p.oval(x + 1.2, 13.8, x + 3.6, 17, eye, None)
        if sleepy:
            p.box(x - 0.5, 11.4, x + 5.1, 14, dark, None, 1)
    p.oval(13, 16.6, 19, 21.4, dark, None)
    p.line([(11.6, 22.6), (16, 24), (20.4, 22.6)], (40, 20, 32), 1.2)
    if teeth:
        p.poly([(12.6, 22.8), (14.8, 23.4), (13.6, 26.4)], (255, 252, 236), None)
        p.poly([(19.4, 22.8), (17.2, 23.4), (18.4, 26.4)], (255, 252, 236), None)


INK = (24, 16, 28)


def nymph():  # Korsós Kati: sör a feje tetején
    p = disc((224, 136, 24))
    kobold(p, (232, 176, 120), "wide", (96, 56, 24))
    p.box(10, 1, 20, 10, (248, 176, 48), radius=1)
    p.arc(18, 2, 24.4, 9, -90, 90, INK, 2.4)
    p.oval(8.6, -0.6, 15, 4.4, (255, 252, 240))
    p.oval(14, -0.6, 21.4, 4.4, (255, 252, 240))
    return p


def satyr():  # Komlókoszorús szatír, szarvval
    p = disc((72, 152, 48))
    p.line([(10, 10), (6, 6), (7.6, 1.4)], INK, 4)
    p.line([(22, 10), (26, 6), (24.4, 1.4)], INK, 4)
    p.line([(10, 10), (6, 6), (7.6, 1.8)], (240, 224, 184), 2)
    p.line([(22, 10), (26, 6), (24.4, 1.8)], (240, 224, 184), 2)
    kobold(p, (176, 120, 72), "down", (64, 160, 40))
    for x in (8.6, 12.6, 16.6, 20.4):
        p.oval(x - 1, 6.4, x + 4.4, 11.4, (160, 224, 80), width=1)
    return p


def runner():  # Amforás kobold: fejére szorult a váza
    p = disc((48, 120, 184))
    kobold(p, (216, 112, 80), "wide", (48, 88, 176), sleepy=False)
    p.poly([(12, 0.8), (20, 0.8), (19, 4), (25.6, 9), (24.6, 13), (7.4, 13), (6.4, 9), (13, 4)], (208, 96, 48))
    p.line([(8, 9.4), (11, 8), (14, 10), (17, 8), (20, 10), (24, 8.6)], (250, 216, 160), 1.2)
    return p


def hoplite():  # Hoplita: sisak, tarajjal
    p = disc((192, 48, 48))
    kobold(p, (136, 168, 88), None, (255, 208, 64), sleepy=False, teeth=True)
    p.poly([(7, 24), (6.4, 13), (10, 7), (16, 5.4), (22, 7), (25.6, 13), (25, 24), (21, 21), (21.4, 14), (17.4, 12.6), (16, 18), (14.6, 12.6), (10.6, 14), (11, 21)], (184, 196, 216))
    p.poly([(12.6, 6.6), (11, 0.8), (21, 0.8), (19.4, 6.6)], (255, 216, 64))
    return p


def bard():  # Lantos: babér és lant
    p = disc((152, 88, 200))
    kobold(p, (120, 184, 176), "up", (152, 64, 184))
    p.line([(8, 11), (12, 8), (20, 8), (24, 11)], (248, 208, 64), 2.8)
    p.arc(17, 17, 30, 31.4, 0, 180, INK, 4)
    p.arc(17.8, 17, 29.2, 30.6, 0, 180, (240, 184, 64), 2)
    for x in (18.4, 28.6):
        p.line([(x, 25), (x, 17)], INK, 3.4)
        p.line([(x, 25), (x, 17.6)], (240, 184, 64), 1.6)
    for x in (22, 25):
        p.line([(x, 19), (x, 29)], (255, 255, 255), 0.9)
    return p


SQUARE = [(2, 5), (5, 2), (27, 2), (30, 5), (30, 27), (27, 30), (5, 30), (2, 27)]
RATS = [ring(16, 15), [(16, 0.4), (31.6, 16), (16, 31.6), (0.4, 16)], ring(6, 15.6), SQUARE, [(16, 0.6), (31.4, 25), (27, 31), (5, 31), (0.6, 25)]]


def boss():  # Piros: a góré, kalapban, szivarral
    p = disc((216, 40, 48), RATS[0])
    kobold(p, (200, 152, 112), "wide", (40, 24, 24))
    p.box(3.6, 8, 28.4, 11.4, (48, 40, 56), radius=1.4)
    p.box(8.6, 1.4, 23.4, 9, (48, 40, 56), radius=2)
    p.box(9.4, 6.4, 22.6, 8.8, (248, 208, 72), None, 0)
    p.line([(18, 23), (27, 25)], INK, 3.6)
    p.line([(18, 23), (26, 24.8)], (136, 80, 40), 2)
    p.line([(26, 24.8), (27.4, 25)], (255, 120, 32), 2.4)
    return p


def diver():  # Kék: a búvár, szemüveggel és pipával
    p = disc((40, 104, 232), RATS[1])
    kobold(p, (112, 200, 184), None, sleepy=False)
    p.box(7.4, 10.4, 24.6, 18.6, (255, 208, 48), radius=3)
    p.box(9.2, 12, 22.8, 17, (144, 232, 255), None, 2)
    p.line([(11, 16), (14, 12.6)], (255, 255, 255), 1.4)
    p.line([(26, 21), (26, 4.6)], INK, 4)
    p.line([(26, 21), (26, 5)], (248, 88, 56), 2)
    p.line([(20, 23), (26, 21.4)], (248, 88, 56), 1.8)
    return p


def slimer():  # Zöld: a trutyis, a fejéről csorog
    p = disc((40, 160, 64), RATS[2])
    kobold(p, (184, 208, 96), "down", (232, 40, 120), sleepy=False)
    p.poly([(7, 12), (8, 6), (13, 2.6), (20, 3), (24.4, 7), (25, 13), (23, 16.6), (21.4, 11), (18, 10.4), (16.4, 14), (14.6, 10.4), (11, 11), (9.6, 18)], (120, 248, 88))
    p.oval(11.6, 4.6, 14.6, 7, (232, 255, 216), None)
    return p


def digger():  # Sárga: a csatornás, lámpás sisakban
    p = disc((232, 176, 24), RATS[3])
    kobold(p, (184, 128, 96), "wide", (32, 96, 200))
    p.poly([(5, 11.4), (8, 5), (13, 2), (19, 2), (24, 5), (27, 11.4)], (255, 120, 32))
    p.oval(12.4, 3.4, 19.6, 10.4, (255, 252, 200))
    p.oval(14.2, 5.2, 17.8, 8.6, (255, 255, 255), None)
    return p


def punk():  # Lila: a punk, tarajjal, fülbevalóval
    p = disc((152, 56, 216), RATS[4])
    p.poly([(11, 10), (9, 3), (13, 5), (14, 0.6), (17, 4.4), (20, 0.8), (20.4, 5), (24, 4), (21, 10)], (255, 80, 168))
    kobold(p, (168, 176, 192), "wide", (255, 80, 168), teeth=True)
    p.oval(3, 16.6, 7, 20.6, (255, 220, 88), width=1)
    p.line([(8, 11.4), (13, 13)], INK, 1.6)
    p.line([(24, 11.4), (19, 13)], INK, 1.6)
    return p


def tome():  # Joker: a könyv, amelyiknek kobold arca van
    p = Pen()
    p.poly([(7, 7), (3.4, 0.6), (13, 4)], (136, 40, 72))
    p.poly([(25, 7), (28.6, 0.6), (19, 4)], (136, 40, 72))
    p.box(3, 4, 29, 30, (72, 24, 56), radius=2)
    p.box(5, 5.6, 27.4, 28.4, (152, 48, 80), None, 1)
    p.box(5, 5.6, 7.6, 28.4, (232, 184, 72), None, 0)
    for x in (9.4, 18.2):
        p.oval(x, 9.4, x + 7.4, 17.4, (255, 240, 160))
        p.oval(x + 2.4, 11.4, x + 5, 16.4, (216, 40, 24), None)
    p.poly([(9, 20.4), (26, 20.4), (23, 26.6), (12, 26.6)], (40, 8, 32))
    for x in (11, 15, 19, 23):
        p.poly([(x - 1.4, 20.8), (x + 1.4, 20.8), (x, 23.8)], (255, 252, 236), None)
    return p


def explorer():  # Kalapos kutató
    p = disc((200, 152, 64), SQUARE)
    kobold(p, (208, 136, 80), "wide", (56, 104, 40), sleepy=False)
    p.oval(2.6, 7, 29.4, 13, (136, 88, 48))
    p.poly([(9, 10), (10, 2.4), (16, 4), (22, 2.4), (23, 10)], (136, 88, 48))
    p.line([(9.6, 8.8), (22.4, 8.8)], (72, 40, 24), 2)
    return p


def bones():  # Csontkobold
    p = disc((72, 32, 96), SQUARE)
    bone = (240, 232, 208)
    p.poly([(10, 13), (3.4, 5), (13, 8)], bone)
    p.poly([(22, 13), (28.6, 5), (19, 8)], bone)
    p.oval(6.6, 6.6, 25.4, 22.6, bone)
    p.box(11, 19, 21, 27.4, bone)
    p.box(11.8, 18, 20.2, 22, bone, None, 0)
    for x in (9, 17.4):
        p.oval(x, 11, x + 5.8, 18, (48, 16, 48), None)
        p.oval(x + 1.8, 13.6, x + 4, 16, (120, 255, 120), None)
    p.poly([(16, 17), (17.8, 20.4), (14.2, 20.4)], (48, 16, 48), None)
    for x in (13.6, 16, 18.4):
        p.line([(x, 23), (x, 27)], (48, 16, 48), 0.9)
    return p


def alchemist():  # Lombikfejű alkimista: szemüveg, égnek álló haj
    p = disc((32, 136, 176), SQUARE)
    p.poly([(8, 12), (3, 7), (9, 7), (7, 1), (13, 5), (16, 0), (19, 5), (25, 1), (23, 7), (29, 7), (24, 12)], (248, 248, 255))
    kobold(p, (136, 200, 120), None, (24, 24, 40), sleepy=False)
    for x in (8.6, 16.6):
        p.oval(x, 11, x + 7, 18.4, (184, 240, 255))
        p.oval(x + 2.4, 13.4, x + 4.8, 16.4, (24, 24, 40), None)
    return p


def cultist():  # Csuklyás szektás, a kapucnija alól csak a szeme látszik
    p = disc((176, 40, 64), SQUARE)
    p.poly([(16, 0.6), (6, 10), (4, 30), (28, 30), (26, 10)], (64, 24, 72))
    p.oval(8.4, 10, 23.6, 27, (24, 8, 32), None)
    p.oval(10, 14, 14.6, 18.4, (255, 176, 32), None)
    p.oval(17.4, 14, 22, 18.4, (255, 176, 32), None)
    p.oval(13.6, 18.6, 18.4, 22.4, (112, 80, 96), None)
    p.line([(16, 3), (16, 8)], (255, 176, 32), 1.4)
    p.line([(13.8, 5), (18.2, 5)], (255, 176, 32), 1.4)
    return p


def totem(color, kind):
    """Kőbe vésett koboldpofák, négy külön fejformával és kedvvel."""
    p = Pen()
    shapes = [
        [(4, 9), (1, 2), (10, 6), (22, 6), (31, 2), (28, 9), (27, 28), (21, 31), (11, 31), (5, 28)],
        [(16, 1), (24, 7), (31, 14), (26, 18), (24, 28), (16, 31), (8, 28), (6, 18), (1, 14), (8, 7)],
        [(3, 4), (12, 7), (20, 7), (29, 4), (30, 20), (25, 30), (7, 30), (2, 20)],
        [(8, 3), (24, 3), (27, 10), (31, 24), (25, 23), (22, 31), (10, 31), (7, 23), (1, 24), (5, 10)],
    ]
    dark = tuple(c // 3 for c in color)
    p.poly(shapes[kind], tuple(c * 3 // 5 for c in color), width=1.6)
    p.poly([(16 + (x - 16) * 0.82, 16.4 + (y - 16.4) * 0.82) for x, y in shapes[kind]], color, None)
    if kind == 0:  # Mérges
        p.line([(8, 12), (14, 15.4)], dark, 3)
        p.line([(24, 12), (18, 15.4)], dark, 3)
        p.line([(9.6, 24.6), (12, 22), (14.4, 24.6), (16.8, 22), (19.2, 24.6), (22.4, 22)], dark, 2)
    if kind == 1:  # Bámul
        for x in (8.6, 17.4):
            p.oval(x, 11, x + 6.4, 18, dark, None)
            p.oval(x + 2, 13, x + 4.6, 16, (255, 255, 255), None)
        p.oval(13.4, 21, 18.6, 27, dark, None)
    if kind == 2:  # Vigyorog
        p.arc(7, 11, 14, 19, 180, 360, dark, 2.6)
        p.arc(18, 11, 25, 19, 180, 360, dark, 2.6)
        p.poly([(8, 20), (24, 20), (20, 27), (12, 27)], dark, None)
        p.box(11, 20, 14, 22.4, (255, 255, 255), None, 0)
        p.box(18, 20, 21, 22.4, (255, 255, 255), None, 0)
    if kind == 3:  # Alszik
        p.line([(9, 14), (14, 14)], dark, 2.6)
        p.line([(18, 14), (23, 14)], dark, 2.6)
        p.line([(12, 24), (20, 24)], dark, 2.4)
    p.oval(14, 16.4, 18, 20.4, dark, None)
    return p


SIGNS = [
    wild_flame(), storm(), beer(), butt(), nymph(), satyr(), runner(), hoplite(), bard(),
    boss(), diver(), slimer(), digger(), punk(), car(), *[part(k) for k in range(7)],
    tome(), explorer(), bones(), alchemist(), cultist(),
    totem((232, 104, 88), 0), totem((104, 192, 232), 1), totem((144, 216, 96), 2), totem((200, 168, 224), 3),
]

# Az utolsó sorban: lámpa, zseton, szikra, füst.
lamp = Pen()
lamp.oval(6, 6, 26, 26, (255, 255, 255), (150, 150, 150), 2)
lamp.oval(11, 10, 16, 15, (255, 255, 255), None)
chip = Pen()
chip.oval(2, 2, 30, 30, (255, 255, 255), (70, 70, 70), 1.6)
for a in range(0, 360, 60):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    chip.line([(16 + c * 10, 16 + s * 10), (16 + c * 13.4, 16 + s * 13.4)], (110, 110, 110), 5)
chip.oval(8, 8, 24, 24, (225, 225, 225), (130, 130, 130), 1.2)
spark = Pen()
spark.poly(star(16, 16, 15, 4, 4), (255, 255, 255), None)
frame = Pen()
frame.box(0.6, 0.6, 31.4, 31.4, None, (255, 255, 255), 5, 2.6)
EXTRAS = [lamp, chip, spark, frame]


def palette(image, name):
    """Legfeljebb 255 szín, a 0. a bíbor: azt a grit is előre teszi."""
    small = image.quantize(255, method=Image.MEDIANCUT, dither=Image.NONE).convert("RGB")
    small.paste(image, mask=image.convert("L").point(lambda _: 0))
    for y in range(image.height):
        for x in range(image.width):
            if image.getpixel((x, y)) == KEY:
                small.putpixel((x, y), KEY)
    colors = sorted(set(small.getdata()) - {KEY})[:255]
    out = Image.new("P", image.size, 0)
    flat = list(KEY) + [c for color in colors for c in color]
    out.putpalette(flat + [0] * (768 - len(flat)))
    index = {color: i + 1 for i, color in enumerate(colors)}
    index[KEY] = 0
    out.putdata([index[c] for c in small.getdata()])
    out.save(os.path.join(ROOT, "graphics", name))


# --- Lapok ----------------------------------------------------------------------------

cards = Image.new("RGB", (256, 256), KEY)
for n in range(37):
    base = (24, 128, 64) if not n else (200, 32, 40) if n in RED else (36, 32, 40)
    cell = Image.new("RGB", (16, 16), base)
    string = str(n)
    width = sum(max(d[0] for d in glyph_dots(ord(c) - 32)) + 2 for c in string) - 1
    text(cell, (16 - width) // 2, 3, string, (255, 250, 236))
    cards.paste(cell, (n % 16 * 16, n // 16 * 16))


def material(index, paint):
    for y in range(16):
        for x in range(16):
            color = paint(x, y)
            if color:
                cards.putpixel((index % 16 * 16 + x, index // 16 * 16 + y), color)


material(37, lambda x, y: (255, 255, 255))
material(38, lambda x, y: (28 + (x * 7 + y * 5) % 3 * 6, 108 + (x * 5 + y * 11) % 4 * 6, 60))
material(39, lambda x, y: (112 + (x * 3 + y * 13) % 5 * 5 - (20 if y % 8 == 7 else 0), 60 + (x + y * 7) % 3 * 5 - (12 if y % 8 == 7 else 0), 36))
material(40, lambda x, y: tuple(int(c * (0.55 + 0.45 * math.sin(math.pi * x / 8) ** 2)) for c in (150, 24, 84)))
material(41, lambda x, y: (255, 255, 255) if math.hypot(x - 7.5, y - 7.5) < 7.6 else None)
material(42, lambda x, y: (232 - y * 6, 180 - y * 6, 56))

SUITS = [(200, 24, 40), (28, 24, 36), (200, 24, 40), (28, 24, 36)]  # kör, treff, káró, pikk


def suit(p, kind, x, y, s):
    color = SUITS[kind]
    if kind == 0:
        p.oval(x - s, y - s, x + 0.1 * s, y + 0.2 * s, color, None)
        p.oval(x - 0.1 * s, y - s, x + s, y + 0.2 * s, color, None)
        p.poly([(x - 0.95 * s, y - 0.2 * s), (x + 0.95 * s, y - 0.2 * s), (x, y + s)], color, None)
    if kind == 1:
        for dx, dy in ((0, -0.5), (-0.52, 0.2), (0.52, 0.2)):
            p.oval(x + dx * s - 0.5 * s, y + dy * s - 0.5 * s, x + dx * s + 0.5 * s, y + dy * s + 0.5 * s, color, None)
        p.poly([(x, y - 0.2 * s), (x + 0.4 * s, y + s), (x - 0.4 * s, y + s)], color, None)
    if kind == 2:
        p.poly([(x, y - s), (x + 0.75 * s, y), (x, y + s), (x - 0.75 * s, y)], color, None)
    if kind == 3:
        p.poly([(x - 0.95 * s, y + 0.25 * s), (x + 0.95 * s, y + 0.25 * s), (x, y - s)], color, None)
        p.oval(x - s, y - 0.25 * s, x + 0.05 * s, y + 0.7 * s, color, None)
        p.oval(x - 0.05 * s, y - 0.25 * s, x + s, y + 0.7 * s, color, None)
        p.poly([(x, y), (x + 0.4 * s, y + s), (x - 0.4 * s, y + s)], color, None)


RANKS = ["2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"]
for card in range(53):
    p = Pen(25, 34)
    if card == 52:
        p.box(0.5, 0.5, 24.5, 33.5, (250, 240, 224), (40, 32, 40), 2.4, 1)
        p.box(2.6, 2.6, 22.4, 31.4, (136, 24, 72), None, 1.4)
        for k in range(-3, 9):
            p.line([(3, 6 * k), (22, 6 * k + 19)], (184, 56, 96), 0.8)
            p.line([(22, 6 * k), (3, 6 * k + 19)], (184, 56, 96), 0.8)
        flame(p, 12.5, 17, 0.6)
    else:
        kind = card // 13
        p.box(0.5, 0.5, 24.5, 33.5, (252, 248, 236), (40, 32, 40), 2.4, 1)
        suit(p, kind, 14.6, 22.4, 7.4)
        suit(p, kind, 19.6, 7.4, 3.6)
    small = p.done()
    if card < 52:
        text(small, 3, 2, RANKS[card % 13], SUITS[card // 13])
    cards.paste(small, (card % 10 * 25, 48 + card // 10 * 34))
palette(cards, "casino_cards.png")

signs = Image.new("RGB", (256, 256), KEY)
for i, sign in enumerate(SIGNS):
    signs.paste(sign.done(), (i % 8 * 32, i // 8 * 32))
for i, sign in enumerate(EXTRAS):
    signs.paste(sign.done(), (i * 32, 128))
for g in range(113):
    for x, y in glyph_dots(g):
        signs.putpixel((g % 32 * 8 + x, 160 + g // 32 * 11 + y), (255, 255, 255))
palette(signs, "casino_signs.png")
