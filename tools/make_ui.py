#!/usr/bin/env python3
"""Az alsó képernyő ideiglenes grafikája (graphics/uisheet.png): háttér, ikonok, betűk.

256 képpont széles lap. A helyek és a színsorok a source/ui.h-val egyeznek.
Ha valaki kézzel átrajzolja, ezt a programot többé ne futtassátok.
Kell hozzá: pip install pillow
"""
import math
import os
import random

from PIL import Image, ImageDraw

random.seed(11)
KEY = (255, 0, 255)
# Festhető színek: a játék a négy árnyalatot anyag- vagy ritkaságszínre cseréli.
P = [(1, 0, 0), (2, 0, 0), (3, 0, 0), (4, 0, 0)]
INK = (24, 12, 8)
GOLD = [(96, 56, 16), (160, 104, 32), (216, 160, 64), (255, 224, 136)]
WOODS = [(40, 22, 12), (62, 36, 20), (80, 48, 26), (104, 64, 34)]
HEIGHT = 968

# Négy árnyalatú színsorok, a sorrend a RAMP_ lista a ui.h-ban.
RAMPS = [
    [(64, 64, 80), (120, 120, 144), (184, 184, 208), (248, 248, 255)],   # IRON
    [(48, 56, 72), (88, 96, 120), (136, 144, 168), (192, 200, 216)],     # MAIL
    [(72, 40, 16), (120, 72, 32), (168, 112, 56), (216, 160, 96)],       # LEATHER
    [(56, 24, 72), (96, 48, 120), (136, 80, 168), (184, 128, 208)],      # CLOTH
    [(56, 32, 16), (96, 56, 24), (144, 88, 40), (192, 128, 64)],         # WOOD
    GOLD,
    [(24, 16, 12), (32, 22, 16), (44, 30, 20), (56, 38, 26)],            # GHOST
    [(64, 64, 72), (104, 104, 112), (152, 152, 160), (208, 208, 216)],   # Közönséges
    [(16, 72, 24), (32, 120, 40), (72, 184, 72), (144, 240, 136)],       # Jó
    [(16, 40, 112), (32, 72, 176), (72, 128, 240), (152, 200, 255)],     # Ritka
    [(72, 16, 104), (120, 40, 160), (176, 88, 224), (224, 160, 255)],    # Hősi
    [(120, 48, 0), (184, 88, 8), (248, 144, 32), (255, 208, 120)],       # Legendás
    [(56, 88, 32), (88, 136, 48), (124, 184, 76), (176, 220, 120)],      # Bőrszínek
    [(120, 40, 24), (168, 64, 40), (212, 100, 68), (240, 152, 120)],
    [(104, 64, 24), (152, 96, 40), (200, 140, 76), (232, 184, 120)],
    [(24, 88, 96), (48, 128, 136), (80, 168, 176), (144, 216, 216)],
    [(80, 40, 112), (120, 72, 160), (160, 104, 200), (200, 152, 232)],
    [(120, 96, 40), (168, 136, 64), (220, 188, 100), (248, 224, 152)],
    [(96, 16, 24), (152, 32, 48), (208, 48, 64), (240, 120, 120)],       # Köpenyek
    [(16, 48, 96), (32, 80, 144), (48, 120, 200), (120, 184, 240)],
    [(120, 72, 8), (176, 112, 16), (232, 160, 32), (255, 208, 104)],
    [(56, 24, 96), (88, 40, 144), (128, 64, 200), (176, 120, 240)],
]
# Névvel használt színek, a sorrend a COLOR_ lista a ui.h-ban, a 96. helytől.
NAMED = [
    (16, 8, 6), (255, 236, 196), (200, 168, 120), (255, 208, 104), (136, 232, 120), (248, 112, 96),
    (216, 48, 64), (136, 24, 40), (120, 200, 72), (64, 120, 40), (32, 20, 20),
    (100, 168, 72), (124, 192, 88), (128, 88, 160), (148, 108, 184), (136, 128, 120), (160, 152, 144),
    (88, 72, 72), (112, 88, 80), (228, 236, 244), (248, 252, 255), (220, 196, 132), (240, 220, 164),
    (192, 156, 100), (212, 180, 124), (232, 88, 24), (255, 168, 56), (64, 136, 208), (104, 176, 232),
    (255, 255, 255), (88, 184, 255),
]

sheet = Image.new("RGB", (256, HEIGHT), KEY)


# --- Háttér ---------------------------------------------------------------

def shade(color, amount):
    return tuple(max(0, min(255, c + amount)) for c in color)


def wood(img, x0, y0, x1, y1, colors, plank):
    """Vízszintes deszkák erezettel, görcsökkel és résekkel."""
    for row, top in enumerate(range(y0, y1, plank)):
        tone = random.choice((-6, 0, 5))
        knots = [(random.randrange(x0, x1), top + random.randrange(5, max(6, plank - 5)))]
        phase = random.random() * 6
        for y in range(top, min(top + plank, y1)):
            for x in range(x0, x1):
                wave = y + 1.6 * math.sin(x / 19 + phase + row)
                for kx, ky in knots:
                    d = math.hypot((x - kx) / 2.6, y - ky)
                    wave += 5 * math.exp(-d / 3.5)
                grain = math.sin(wave * 1.9) + 0.4 * math.sin(wave * 4.3 + x / 9)
                index = 1 if grain < -0.5 else 2 if grain < 0.75 else 3
                color = shade(colors[index], tone)
                if y == top:
                    color = shade(colors[3], tone + 8)
                elif y == top + plank - 1:
                    color = colors[0]
                img.putpixel((x, y), color)
        joint = random.randrange(x0 + 20, max(x0 + 21, x1 - 20))
        for y in range(top + 1, min(top + plank - 1, y1)):
            img.putpixel((joint, y), colors[0])


def frame(d, x, y, w, h, fill=(30, 18, 12), rivets=True):
    """Domború bronzkeret süllyesztett belsővel."""
    d.rectangle((x + 1, y + 2, x + w, y + h), fill=(18, 10, 6))
    d.rectangle((x, y, x + w - 1, y + h - 1), fill=GOLD[1], outline=INK)
    d.line((x + 1, y + h - 2, x + 1, y + 1, x + w - 2, y + 1), fill=GOLD[3])
    d.line((x + 2, y + h - 2, x + w - 2, y + h - 2, x + w - 2, y + 2), fill=GOLD[0])
    d.rectangle((x + 2, y + 2, x + w - 3, y + h - 3), outline=GOLD[2])
    d.rectangle((x + 3, y + 3, x + w - 4, y + h - 4), fill=fill, outline=INK)
    d.line((x + 4, y + h - 5, x + w - 5, y + h - 5, x + w - 5, y + 4), fill=shade(fill, 18))
    if rivets:
        for cx in (x + 3, x + w - 5):
            for cy in (y + 3, y + h - 5):
                d.rectangle((cx - 1, cy - 1, cx + 2, cy + 2), fill=GOLD[0])
                d.rectangle((cx, cy, cx + 1, cy + 1), fill=GOLD[2])
                d.point((cx, cy), fill=(255, 248, 208))


def mushroom(d, x, y, size, cap, spots):
    d.rectangle((x - size // 4, y - size, x + size // 4, y), fill=(224, 208, 168))
    d.line((x + size // 4, y - size, x + size // 4, y), fill=(168, 144, 104))
    d.pieslice((x - size, y - size * 2, x + size, y), 180, 360, fill=cap, outline=INK)
    d.line((x - size, y - size, x + size, y - size), fill=INK)
    for sx, sy in ((-size // 2, -size - 3), (size // 4, -size - size // 2), (size // 2, -size - 2)):
        d.rectangle((x + sx, y + sy, x + sx + 1, y + sy + 1), fill=spots)


def moss(d, x, y, w):
    for i in range(w):
        drop = random.choice((1, 2, 2, 3, 4, 6))
        d.line((x + i, y, x + i, y + drop), fill=random.choice(((72, 112, 40), (96, 144, 56), (56, 88, 32))))


def tabs(d):
    for i in range(5):
        frame(d, 4 + i * 50, 160, 48, 30, (48, 28, 16))


def play_screen():
    img = Image.new("RGB", (256, 192))
    d = ImageDraw.Draw(img)
    wood(img, 0, 0, 256, 192, WOODS, 24)
    d.rectangle((0, 156, 255, 157), fill=INK)
    # Tábla közepe köré faragott korong
    cx, cy = 128, 74
    d.ellipse((cx - 70, cy - 68, cx + 71, cy + 73), fill=(18, 10, 6))
    for r, color in ((70, INK), (69, GOLD[3]), (68, GOLD[2]), (66, GOLD[1]), (65, GOLD[0]),
                     (64, INK), (63, (32, 20, 20)), (55, INK), (54, GOLD[2]), (53, INK), (52, (48, 40, 40))):
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=color)
    for i in range(24):
        a = i * math.pi / 12
        x, y = cx + 67 * math.sin(a), cy + 67 * math.cos(a)
        d.point((round(x), round(y)), fill=GOLD[0])
    # Felül a napszak foglalata
    d.polygon([(114, 0), (142, 0), (138, 17), (128, 22), (118, 17)], fill=GOLD[1], outline=INK)
    d.line((116, 1, 120, 16, 128, 20), fill=GOLD[3])
    d.ellipse((121, 2, 135, 16), fill=(32, 28, 56), outline=INK)
    # Négy képesség és két gyorsgomb
    for x in (3, 199):
        frame(d, x, 3, 54, 51)
        frame(d, x, 57, 54, 51)
        frame(d, x, 113, 54, 39)
    # Szalag a helynévnek
    d.polygon([(58, 142), (74, 138), (74, 153), (58, 156), (64, 149)], fill=(120, 32, 32), outline=INK)
    d.polygon([(198, 142), (182, 138), (182, 153), (198, 156), (192, 149)], fill=(120, 32, 32), outline=INK)
    d.rectangle((68, 136, 188, 152), fill=(224, 196, 136), outline=INK)
    d.line((69, 137, 187, 137), fill=(248, 228, 176))
    d.line((69, 151, 187, 151), fill=(176, 136, 80))
    for x in (59, 189):
        moss(d, x, 0, 8)
    mushroom(d, 63, 134, 6, (216, 64, 120), (255, 240, 216))
    mushroom(d, 193, 134, 6, (56, 200, 184), (224, 255, 248))
    mushroom(d, 72, 135, 4, (240, 152, 48), (255, 240, 200))
    mushroom(d, 185, 135, 4, (152, 96, 208), (240, 216, 255))
    tabs(d)
    return img


def bag_screen():
    img = Image.new("RGB", (256, 192))
    d = ImageDraw.Draw(img)
    wood(img, 0, 0, 256, 192, WOODS, 24)
    d.rectangle((0, 156, 255, 157), fill=INK)
    frame(d, 31, 3, 60, 107, (40, 26, 24))
    d.ellipse((38, 84, 83, 100), fill=(28, 18, 16))
    for i in range(4):
        frame(d, 2, 3 + i * 27, 27, 26, rivets=False)
        frame(d, 93, 3 + i * 27, 27, 26, rivets=False)
    frame(d, 123, 3, 131, 107, (52, 34, 22), rivets=False)
    for row in range(4):
        for col in range(5):
            x, y = 127 + col * 25, 7 + row * 25
            d.rectangle((x, y, x + 23, y + 23), fill=(28, 18, 12), outline=(20, 12, 8))
            d.line((x, y + 23, x + 23, y + 23, x + 23, y), fill=(92, 60, 36))
    d.rectangle((3, 113, 158, 154), fill=(224, 196, 136), outline=INK)
    d.line((4, 153, 4, 114, 157, 114), fill=(248, 228, 176))
    d.line((5, 153, 157, 153, 157, 115), fill=(176, 136, 80))
    frame(d, 161, 112, 93, 21, (72, 96, 32), rivets=False)
    frame(d, 161, 134, 93, 21, (88, 36, 28), rivets=False)
    tabs(d)
    return img


# A hátterek kevés színt kapnak, hogy az ikonoknak is maradjon.
backs = Image.new("RGB", (256, 384))
backs.paste(play_screen(), (0, 0))
backs.paste(bag_screen(), (0, 192))
sheet.paste(backs.quantize(72, dither=0).convert("RGB"), (0, 0))


# --- Ikonok ----------------------------------------------------------------

def outlined(img):
    out = img.copy()
    w, h = img.size
    for y in range(h):
        for x in range(w):
            if img.getpixel((x, y)) != KEY:
                continue
            around = [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
            if any(0 <= a < w and 0 <= b < h and img.getpixel((a, b)) != KEY for a, b in around):
                out.putpixel((x, y), INK)
    return out


def sprite(x, y, size, paint, outline=True):
    img = Image.new("RGB", size, KEY)
    paint(ImageDraw.Draw(img))
    sheet.paste(outlined(img) if outline else img, (x, y))


STEEL = RAMPS[0]
RED, ORANGE, YELLOW = (216, 56, 40), (248, 136, 40), (255, 224, 104)
BLUE, CYAN, WHITE = (56, 112, 216), (136, 216, 255), (255, 255, 255)
GREEN, LIME, PURPLE = (56, 152, 56), (152, 232, 88), (152, 80, 208)
STONE = [(80, 76, 80), (120, 116, 116), (168, 160, 152)]


def sword(d, x0, y0, x1, y1, c=STEEL):
    """Átlós kard: hegy az első pontnál."""
    dx, dy = (x1 > x0) - (x1 < x0), (y1 > y0) - (y1 < y0)
    for i in range(abs(x1 - x0)):
        x, y = x0 + dx * i, y0 + dy * i
        d.line((x, y, x + 2, y), fill=c[2])
        d.point((x, y), fill=c[3])
        d.point((x + 2, y), fill=c[1])
    d.line((x1 - 4 * dx, y1 + 2 * dy, x1 + 4 * dx, y1 - 4 * dy), fill=GOLD[2], width=3)
    d.line((x1 + dx, y1 + dy, x1 + 6 * dx, y1 + 6 * dy), fill=(136, 72, 32), width=3)


def arrow(d, x0, y0, x1, y1, head, shaft=(184, 128, 64)):
    d.line((x0, y0, x1, y1), fill=shaft, width=2)
    a = math.atan2(y1 - y0, x1 - x0)
    pts = [(x1 + 6 * math.cos(a), y1 + 6 * math.sin(a))]
    pts += [(x1 + 4 * math.cos(a + s), y1 + 4 * math.sin(a + s)) for s in (2.0, -2.0)]
    d.polygon(pts, fill=head)
    for s in (0.6, -0.6):
        d.line((x0, y0, x0 - 5 * math.cos(a + s), y0 - 5 * math.sin(a + s)), fill=WHITE)


def star(d, x, y, r, color, points=4, inner=0.35):
    d.polygon([(x + (r if i % 2 == 0 else r * inner) * math.sin(i * math.pi / points),
                y - (r if i % 2 == 0 else r * inner) * math.cos(i * math.pi / points))
               for i in range(points * 2)], fill=color)


def flame(d, x, y, r):
    d.polygon([(x, y - 2 * r), (x + r, y - r // 2), (x + r, y + r // 2), (x, y + r), (x - r, y + r // 2), (x - r, y - r // 3), (x - r // 3, y - r)], fill=RED)
    d.polygon([(x, y - r), (x + r * 2 // 3, y), (x, y + r - 1), (x - r * 2 // 3, y)], fill=ORANGE)
    d.ellipse((x - r // 3, y - r // 4, x + r // 3, y + r * 2 // 3), fill=YELLOW)


def shield(d, x, y, r, face, light):
    d.polygon([(x - r, y - r), (x, y - r - 2), (x + r, y - r), (x + r, y + r // 3), (x, y + r + 3), (x - r, y + r // 3)], fill=GOLD[2])
    d.polygon([(x - r + 2, y - r + 2), (x, y - r), (x, y + r), (x - r + 2, y + r // 3)], fill=light)
    d.polygon([(x, y - r), (x + r - 2, y - r + 2), (x + r - 2, y + r // 3), (x, y + r)], fill=face)
    d.rectangle((x - 1, y - 3, x + 1, y + 3), fill=GOLD[3])


def bolt(d, x, y, s, color):
    d.polygon([(x + 2 * s, y - 6 * s), (x - 3 * s, y + s), (x, y + s), (x - 2 * s, y + 7 * s), (x + 4 * s, y - s), (x + s, y - s)], fill=color)


def rock(d, x, y, r):
    d.polygon([(x - r, y + r // 2), (x - r // 2, y - r), (x + r // 2, y - r), (x + r, y), (x + r // 2, y + r), (x - r // 2, y + r)], fill=STONE[1])
    d.polygon([(x - r, y + r // 2), (x - r // 2, y - r), (x, y - r // 3), (x - r // 3, y + r // 2)], fill=STONE[2])


def dagger(d, x, y, flip, c):
    s = -1 if flip else 1
    d.line((x, y, x + 10 * s, y - 10), fill=c[2], width=3)
    d.line((x, y - 1, x + 10 * s, y - 11), fill=c[3])
    d.line((x - 3 * s, y - 3, x + 3 * s, y + 3), fill=GOLD[2], width=2)
    d.line((x - s, y + 1, x - 5 * s, y + 5), fill=(136, 72, 32), width=3)


def fan_blades(d):
    for i in range(5):
        a = -2.6 + i * 0.52
        d.line((16, 26, 16 + 20 * math.cos(a), 26 + 20 * math.sin(a)), fill=STEEL[2 + i % 2], width=3)
    d.ellipse((12, 22, 20, 30), fill=GOLD[2])


def snow(d):
    for i in range(3):
        a = i * math.pi / 3
        x, y = 13 * math.sin(a), 13 * math.cos(a)
        d.line((16 - x, 16 - y, 16 + x, 16 + y), fill=CYAN, width=3)
        for s in (-1, 1):
            bx, by = 16 + s * x * 0.6, 16 + s * y * 0.6
            for t in (-0.7, 0.7):
                d.line((bx, by, bx + s * 6 * math.sin(a + t), by + s * 6 * math.cos(a + t)), fill=WHITE)
    d.ellipse((13, 13, 19, 19), fill=WHITE)


def swirl(d):
    d.arc((4, 4, 27, 27), 30, 330, fill=ORANGE, width=5)
    d.arc((6, 6, 25, 25), 60, 300, fill=YELLOW, width=1)
    d.polygon([(20, 3), (30, 8), (22, 14)], fill=ORANGE)
    d.line((10, 22, 21, 11), fill=STEEL[3], width=3)


def horn(d):
    d.polygon([(4, 14), (8, 11), (22, 5), (22, 27), (8, 19), (4, 18)], fill=(216, 176, 112))
    d.polygon([(8, 11), (22, 5), (22, 11), (8, 14)], fill=(248, 220, 168))
    d.ellipse((19, 5, 25, 27), fill=GOLD[1])
    for r in (5, 9):
        d.arc((24 - r, 16 - r, 24 + r, 16 + r), -45, 45, fill=YELLOW, width=2)


def target(d):
    for r, c in ((11, RED), (8, WHITE), (5, RED), (2, YELLOW)):
        d.ellipse((13 - r, 18 - r, 13 + r, 18 + r), fill=c)
    arrow(d, 27, 4, 17, 14, STEEL[3])


def trap(d):
    d.arc((3, 8, 28, 30), 180, 360, fill=STEEL[1], width=4)
    d.rectangle((3, 20, 28, 24), fill=STEEL[2])
    for i in range(5):
        x = 5 + i * 5
        d.polygon([(x, 20), (x + 3, 20), (x + 1, 13)], fill=WHITE)
    d.ellipse((12, 23, 19, 28), fill=GOLD[2])


def rain_arrows(d):
    for x, y in ((8, 3), (17, 8), (26, 4)):
        arrow(d, x, y, x - 3, y + 13, STEEL[3])


def orb(d):
    d.ellipse((4, 4, 27, 27), fill=(88, 48, 160))
    d.ellipse((6, 6, 25, 25), fill=PURPLE)
    d.arc((8, 8, 23, 23), 180, 280, fill=WHITE, width=2)
    star(d, 17, 17, 7, CYAN)


def meteor(d):
    for i, c in enumerate((RED, ORANGE, YELLOW)):
        d.polygon([(30 - i * 2, 2 + i * 2), (22 - i, 22), (10 + i, 10)], fill=c)
    rock(d, 12, 20, 8)


def heal(d):
    d.rectangle((12, 4, 19, 27), fill=LIME)
    d.rectangle((4, 12, 27, 19), fill=LIME)
    d.line((13, 5, 13, 26), fill=WHITE)
    d.line((5, 13, 12, 13), fill=WHITE)


def stone_skin(d):
    shield(d, 16, 15, 11, STONE[1], STONE[2])
    d.line((10, 8, 14, 14, 11, 20), fill=STONE[0])
    d.line((20, 10, 18, 16, 21, 19), fill=STONE[0])


def cloud(d):
    for x, y, r in ((10, 11, 6), (17, 8, 7), (23, 12, 6)):
        d.ellipse((x - r, y - r, x + r, y + r), fill=(208, 232, 224))
    d.rectangle((9, 12, 24, 17), fill=(168, 208, 200))
    for x, y in ((8, 21), (14, 24), (20, 21), (25, 25)):
        d.line((x, y, x - 1, y + 4), fill=LIME, width=2)


def venom(d):
    dagger(d, 12, 19, False, [(24, 88, 24), (56, 136, 40), (104, 192, 64), (184, 248, 120)])
    d.ellipse((21, 19, 27, 26), fill=LIME)
    d.polygon([(21, 22), (27, 22), (24, 15)], fill=LIME)


def stun(d):
    d.rectangle((14, 14, 18, 29), fill=(136, 80, 40))
    d.ellipse((9, 10, 23, 20), fill=STONE[1])
    d.ellipse((10, 10, 19, 15), fill=STONE[2])
    for x, y in ((7, 6), (16, 4), (25, 6)):
        star(d, x, y, 4, YELLOW)


def skull(d):
    d.ellipse((6, 3, 25, 21), fill=(240, 232, 208))
    d.rectangle((10, 18, 21, 26), fill=(240, 232, 208))
    d.ellipse((9, 10, 14, 16), fill=RED)
    d.ellipse((17, 10, 22, 16), fill=RED)
    for x in (12, 15, 18):
        d.line((x, 21, x, 26), fill=INK)


def rune(d, glow, body):
    d.polygon([(8, 5), (23, 3), (26, 15), (22, 28), (9, 28), (5, 14)], fill=body)
    d.line((16, 8, 16, 24), fill=glow, width=2)
    d.line((16, 9, 22, 14, 16, 18, 10, 13), fill=glow, width=2)


def quake(d):
    d.polygon([(2, 20), (10, 16), (22, 16), (30, 20), (26, 29), (6, 29)], fill=STONE[1])
    d.line((16, 16, 13, 21, 18, 24, 15, 29), fill=ORANGE, width=2)
    for x, y, r in ((7, 9, 3), (16, 5, 4), (25, 10, 3)):
        rock(d, x, y, r)


def oath(d):
    shield(d, 16, 17, 10, BLUE, CYAN)
    star(d, 16, 6, 5, YELLOW, 5, 0.45)


SKILLS = [
    lambda d: (sword(d, 26, 3, 11, 18), d.arc((2, 2, 24, 24), 90, 180, fill=YELLOW, width=2)),
    lambda d: (shield(d, 13, 16, 10, BLUE, (104, 160, 240)), star(d, 25, 8, 6, YELLOW)),
    swirl, horn, target,
    lambda d: (arrow(d, 6, 26, 20, 12, LIME), d.ellipse((20, 20, 27, 27), fill=GREEN), d.ellipse((21, 21, 24, 24), fill=LIME)),
    trap, rain_arrows,
    lambda d: flame(d, 16, 19, 9),
    snow, orb, meteor,
    lambda d: bolt(d, 15, 15, 2, YELLOW),
    heal, stone_skin, cloud, venom, stun, fan_blades, skull,
    lambda d: rune(d, CYAN, STONE[1]),
    lambda d: (d.rectangle((6, 10, 25, 28), fill=STONE[1]), [d.rectangle((x, 5, x + 4, 10), fill=STONE[2]) for x in (6, 14, 21)], shield(d, 16, 19, 6, BLUE, CYAN)),
    quake, oath,
]
for i, paint in enumerate(SKILLS):
    sprite(i % 8 * 32, 384 + i // 8 * 32, (32, 32), paint)


def gem(d, x, y, r):
    d.polygon([(x, y - r), (x + r, y), (x, y + r), (x - r, y)], fill=P[2])
    d.polygon([(x, y - r), (x, y), (x - r, y)], fill=P[3])
    d.polygon([(x, y + r), (x, y), (x + r, y)], fill=P[1])


def bow(d):
    d.arc((-6, 1, 18, 22), -75, 75, fill=P[2], width=3)
    d.line((10, 2, 10, 21), fill=(224, 224, 208))
    d.line((4, 12, 20, 12), fill=(184, 128, 64))


def body(d):
    d.polygon([(3, 5), (8, 3), (15, 3), (20, 5), (21, 11), (18, 11), (18, 21), (5, 21), (5, 11), (2, 11)], fill=P[2])
    d.polygon([(3, 5), (8, 3), (9, 21), (5, 21), (5, 11), (2, 11)], fill=P[3])
    d.rectangle((15, 8, 18, 21), fill=P[1])
    d.rectangle((5, 16, 18, 17), fill=P[0])
    d.rectangle((9, 3, 14, 5), fill=P[0])


def hands(d):
    for x in (2, 13):
        d.rectangle((x + 1, 4, x + 7, 12), fill=P[1])
        d.rectangle((x, 11, x + 8, 19), fill=P[2])
        d.line((x + 1, 12, x + 1, 18), fill=P[3])
        d.line((x + 3, 16, x + 3, 19), fill=P[0])
        d.line((x + 6, 16, x + 6, 19), fill=P[0])


def legs(d):
    d.rectangle((5, 2, 18, 8), fill=P[2])
    d.rectangle((5, 8, 10, 21), fill=P[2])
    d.rectangle((13, 8, 18, 21), fill=P[1])
    d.line((6, 3, 6, 20), fill=P[3])
    d.rectangle((5, 3, 18, 4), fill=P[0])


def ring(d):
    d.ellipse((4, 8, 19, 22), outline=GOLD[2], width=3)
    d.arc((4, 8, 19, 22), 120, 250, fill=GOLD[3], width=1)
    gem(d, 12, 6, 5)


def amulet(d):
    d.arc((4, -6, 19, 15), 10, 170, fill=GOLD[2], width=2)
    gem(d, 12, 16, 5)


# A sorrend 9-ig a content/items.def azonosítóié, utána hely szerint.
ITEMS = [
    lambda d: sword(d, 19, 2, 9, 12, P),
    lambda d: (d.line((5, 20, 17, 5), fill=(144, 88, 40), width=3), d.pieslice((7, 0, 23, 16), 250, 60, fill=P[2]), d.arc((7, 0, 23, 16), 250, 60, fill=P[3], width=1)),
    bow,
    lambda d: dagger(d, 9, 14, False, P),
    lambda d: (d.line((5, 21, 16, 8), fill=(144, 88, 40), width=3), gem(d, 17, 6, 5)),
    lambda d: (d.line((6, 18, 14, 10), fill=(200, 168, 120), width=2), star(d, 17, 6, 6, P[2]), d.point((17, 6), fill=P[3])),
    lambda d: (d.line((5, 20, 14, 10), fill=(144, 88, 40), width=3), d.ellipse((10, 2, 20, 12), fill=P[2]), d.arc((11, 3, 19, 11), 170, 290, fill=P[3], width=2), d.rectangle((14, 0, 15, 1), fill=P[3]), d.rectangle((21, 6, 22, 7), fill=P[1])),
    lambda d: (d.polygon([(3, 4), (12, 2), (20, 4), (20, 13), (12, 21), (3, 13)], fill=P[1]), d.polygon([(5, 6), (12, 4), (12, 18), (5, 12)], fill=P[3]), d.polygon([(12, 4), (18, 6), (18, 12), (12, 18)], fill=P[2]), d.ellipse((9, 8, 14, 13), fill=GOLD[2])),
    lambda d: (d.rectangle((9, 2, 14, 6), fill=GOLD[1]), gem(d, 12, 13, 8)),
    lambda d: (d.pieslice((3, 3, 20, 26), 180, 360, fill=P[2]), d.rectangle((3, 13, 20, 18), fill=P[1]), d.arc((4, 4, 19, 24), 190, 260, fill=P[3], width=2), d.rectangle((7, 14, 16, 18), fill=P[0])),
    lambda d: (d.polygon([(12, 1), (19, 9), (20, 21), (3, 21), (4, 9)], fill=P[2]), d.polygon([(12, 1), (4, 9), (3, 21), (7, 21), (8, 9)], fill=P[3]), d.ellipse((7, 9, 16, 21), fill=P[0])),
    lambda d: (d.ellipse((1, 15, 22, 21), fill=P[1]), d.polygon([(14, 1), (18, 17), (5, 17), (8, 8)], fill=P[2]), d.line((13, 3, 7, 15), fill=P[3], width=2)),
    body, hands, legs, ring, amulet,
]
for i, paint in enumerate(ITEMS):
    sprite(i % 10 * 24, 480 + i // 10 * 24, (24, 24), paint)


def potion(d):
    d.rectangle((12, 3, 19, 7), fill=(184, 128, 64))
    d.rectangle((13, 7, 18, 12), fill=(216, 232, 240))
    d.ellipse((5, 10, 26, 29), fill=(216, 232, 240))
    d.pieslice((7, 12, 24, 27), -10, 190, fill=RED)
    d.rectangle((8, 17, 23, 19), fill=(248, 96, 88))
    d.arc((8, 13, 22, 26), 150, 230, fill=WHITE, width=2)


def pet(d):
    d.polygon([(4, 3), (12, 10), (5, 16)], fill=(152, 96, 56))
    d.polygon([(27, 3), (19, 10), (26, 16)], fill=(152, 96, 56))
    d.ellipse((5, 8, 26, 27), fill=(192, 136, 80))
    d.ellipse((10, 17, 21, 27), fill=(232, 192, 136))
    for x in (9, 19):
        d.rectangle((x, 14, x + 3, 17), fill=INK)
        d.point((x, 14), fill=WHITE)
    d.rectangle((14, 18, 17, 20), fill=INK)


def bag(d):
    d.arc((10, 2, 21, 14), 180, 360, fill=(136, 80, 40), width=2)
    d.polygon([(7, 10), (24, 10), (28, 26), (24, 28), (7, 28), (3, 26)], fill=(176, 112, 56))
    d.polygon([(7, 10), (12, 10), (9, 28), (7, 28), (3, 26)], fill=(216, 152, 88))
    d.rectangle((6, 14, 25, 17), fill=(112, 64, 32))
    d.rectangle((13, 13, 18, 20), fill=GOLD[2])


def scroll(d):
    d.rectangle((7, 5, 24, 26), fill=(240, 216, 160))
    for y in (3, 24):
        d.rectangle((4, y, 27, y + 4), fill=(200, 160, 96))
    d.rectangle((14, 9, 17, 17), fill=RED)
    d.rectangle((14, 19, 17, 21), fill=RED)


def party(d):
    for x, y, c in ((9, 11, RAMPS[13]), (22, 11, RAMPS[16]), (16, 15, RAMPS[12])):
        d.polygon([(x - 9, y - 6), (x - 4, y - 3), (x - 5, y + 1)], fill=c[1])
        d.polygon([(x + 9, y - 6), (x + 4, y - 3), (x + 5, y + 1)], fill=c[1])
        d.ellipse((x - 6, y - 6, x + 6, y + 5), fill=c[2])
        d.rectangle((x - 3, y - 1, x - 2, y), fill=INK)
        d.rectangle((x + 2, y - 1, x + 3, y), fill=INK)
        d.rectangle((x - 5, y + 6, x + 5, y + 12), fill=c[0])


def gear(d):
    for i in range(8):
        a = i * math.pi / 4
        x, y = 16 + 11 * math.sin(a), 16 + 11 * math.cos(a)
        d.rectangle((x - 2, y - 2, x + 2, y + 2), fill=GOLD[2])
    d.ellipse((6, 6, 26, 26), fill=GOLD[2])
    d.arc((7, 7, 25, 25), 170, 280, fill=GOLD[3], width=2)
    d.ellipse((12, 12, 20, 20), fill=INK)


for i, paint in enumerate((potion, pet)):
    sprite(i * 32, 528, (32, 32), paint)

# A fülek ikonjai 22 képpontosra kicsinyítve, a lap meglévő színeivel.
tab_colors = sorted({c for c in sheet.getdata() if c != KEY and c not in P})
for i, paint in enumerate((bag, lambda d: star(d, 16, 17, 14, YELLOW, 5, 0.45), scroll, party, gear)):
    big = Image.new("RGB", (32, 32), KEY)
    paint(ImageDraw.Draw(big))
    small = Image.new("RGB", (22, 22), KEY)
    for y in range(20):
        for x in range(20):
            cell = [big.getpixel((u, v)) for u in range(x * 8 // 5, x * 8 // 5 + 2) for v in range(y * 8 // 5, y * 8 // 5 + 2)]
            cell = [c for c in cell if c != KEY]
            if len(cell) >= 2:
                mean = [sum(c[k] for c in cell) / len(cell) for k in range(3)]
                small.putpixel((x + 1, y + 1), min(tab_colors, key=lambda c: sum((c[k] - mean[k]) ** 2 for k in range(3))))
    sheet.paste(outlined(small), (i * 24, 720))


# --- Térképjelek, 8x8 -------------------------------------------------------

def tree(dark, light):
    return lambda d: (d.rectangle((3, 6, 4, 7), fill=(88, 56, 32)), d.polygon([(3, 0), (4, 0), (7, 6), (0, 6)], fill=dark), d.polygon([(3, 0), (3, 5), (1, 5)], fill=light))


MARKS = [
    tree((32, 88, 40), (72, 144, 64)), tree((136, 168, 184), WHITE),
    lambda d: (d.rectangle((3, 4, 4, 7), fill=(232, 216, 176)), d.pieslice((0, 0, 7, 8), 180, 360, fill=(224, 72, 136)), d.point((2, 2), fill=WHITE), d.point((5, 1), fill=WHITE)),
    lambda d: (d.polygon([(0, 6), (2, 2), (5, 2), (7, 6)], fill=STONE[0]), d.line((2, 3, 4, 3), fill=STONE[2])),
    lambda d: (d.rectangle((1, 4, 6, 7), fill=(224, 192, 136)), d.polygon([(0, 4), (3, 0), (4, 0), (7, 4)], fill=(184, 64, 40)), d.rectangle((3, 5, 4, 7), fill=INK)),
    lambda d: (d.polygon([(3, 0), (4, 0), (7, 7), (0, 7)], fill=(208, 168, 104)), d.polygon([(3, 3), (4, 3), (5, 7), (2, 7)], fill=(96, 40, 24))),
    lambda d: (d.polygon([(3, 0), (6, 4), (5, 7), (2, 7), (1, 4)], fill=ORANGE), d.rectangle((3, 4, 4, 6), fill=YELLOW)),
    lambda d: (d.polygon([(0, 7), (1, 2), (3, 0), (5, 0), (7, 3), (7, 7)], fill=STONE[0]), d.rectangle((2, 3, 5, 7), fill=INK)),
    lambda d: (d.ellipse((1, 1, 6, 6), fill=(255, 168, 120)), d.rectangle((0, 5, 7, 7), fill=(200, 96, 96))),
    lambda d: d.ellipse((1, 1, 6, 6), fill=YELLOW),
    lambda d: (d.ellipse((1, 1, 6, 6), fill=ORANGE), d.rectangle((0, 5, 7, 7), fill=PURPLE)),
    lambda d: (d.ellipse((1, 0, 7, 7), fill=(232, 236, 200)), d.ellipse((3, -1, 8, 5), fill=(32, 28, 56))),
]
for i, paint in enumerate(MARKS):
    sprite(i * 8, 560, (8, 8), paint, outline=False)


# --- Öltöztethető kobold, 24x32 rétegekben ------------------------------------

def rect(d, x, y, w, h, c):
    d.rectangle((x, y, x + w - 1, y + h - 1), fill=c)


def doll_base(d):
    rect(d, 8, 26, 3, 5, P[1]); rect(d, 13, 26, 3, 5, P[1]); rect(d, 7, 29, 4, 2, P[2]); rect(d, 13, 29, 4, 2, P[2])
    rect(d, 4, 19, 3, 7, P[1]); rect(d, 17, 19, 3, 7, P[1])
    rect(d, 7, 18, 10, 9, (112, 88, 64)); rect(d, 7, 24, 10, 1, GOLD[2])
    rect(d, 5, 7, 14, 11, P[2]); rect(d, 6, 7, 12, 1, P[3]); rect(d, 5, 16, 14, 2, P[1])
    rect(d, 9, 14, 6, 3, P[3]); rect(d, 10, 15, 1, 1, P[0]); rect(d, 13, 15, 1, 1, P[0])
    for x in (6, 14):
        rect(d, x, 10, 4, 1, P[0]); rect(d, x, 11, 4, 2, (248, 216, 208)); rect(d, x + 1, 11, 2, 1, INK); rect(d, x, 12, 4, 1, (208, 72, 72))


def soft_body(d):
    rect(d, 7, 18, 10, 9, P[2]); rect(d, 7, 18, 3, 8, P[3]); rect(d, 15, 18, 2, 9, P[1]); rect(d, 7, 24, 10, 1, P[0])
    rect(d, 4, 18, 3, 4, P[2]); rect(d, 17, 18, 3, 4, P[1])


def held(paint):
    """Jobb kézben tartott fegyver: a néző bal oldalán."""
    return paint


BONE = (240, 224, 176)
DOLL = [
    doll_base,
    lambda d: (d.polygon([(5, 8), (2, 1), (8, 7)], fill=P[2]), d.polygon([(18, 8), (21, 1), (15, 7)], fill=P[2]), d.line((5, 7, 3, 2), fill=P[3])),
    lambda d: (rect(d, 2, 8, 3, 9, P[1]), rect(d, 19, 8, 3, 9, P[1]), rect(d, 5, 6, 14, 2, P[1])),
    lambda d: (d.polygon([(5, 10), (0, 5), (5, 14)], fill=P[2]), d.polygon([(18, 10), (23, 5), (18, 14)], fill=P[1])),
    lambda d: (rect(d, 5, 4, 14, 4, P[2]), rect(d, 6, 3, 11, 2, P[3]), rect(d, 4, 6, 2, 4, P[1]), rect(d, 18, 6, 2, 4, P[1]), rect(d, 13, 7, 4, 1, P[1])),
    lambda d: (rect(d, 5, 4, 14, 4, P[2]), rect(d, 6, 3, 11, 2, P[3]), rect(d, 3, 6, 2, 14, P[1]), rect(d, 19, 6, 2, 14, P[1]), rect(d, 4, 6, 1, 12, P[2])),
    lambda d: (rect(d, 10, 1, 4, 7, P[2]), rect(d, 11, 0, 2, 3, P[3]), rect(d, 13, 3, 1, 5, P[1])),
    soft_body,
    lambda d: (soft_body(d), rect(d, 2, 17, 6, 4, P[3]), rect(d, 16, 17, 6, 4, P[2]), rect(d, 11, 18, 2, 6, P[3])),
    lambda d: (soft_body(d), d.polygon([(7, 25), (16, 25), (19, 30), (4, 30)], fill=P[2]), rect(d, 11, 25, 1, 5, P[0])),
    lambda d: (rect(d, 3, 22, 5, 4, P[2]), rect(d, 16, 22, 5, 4, P[1]), rect(d, 3, 22, 1, 3, P[3])),
    lambda d: (rect(d, 8, 26, 3, 3, P[2]), rect(d, 13, 26, 3, 3, P[1]), rect(d, 7, 29, 4, 2, P[1]), rect(d, 13, 29, 4, 2, P[1])),
    lambda d: (rect(d, 5, 3, 14, 6, P[2]), rect(d, 6, 3, 4, 5, P[3]), rect(d, 5, 8, 14, 1, P[0]), rect(d, 11, 0, 2, 6, RED), rect(d, 4, 8, 2, 7, P[1]), rect(d, 18, 8, 2, 7, P[1])),
    lambda d: (rect(d, 5, 4, 14, 5, P[2]), rect(d, 6, 4, 4, 4, P[3]), rect(d, 4, 7, 2, 11, P[1]), rect(d, 18, 7, 2, 11, P[1])),
    lambda d: (rect(d, 1, 7, 22, 2, P[1]), d.polygon([(6, 7), (12, -4), (17, 7)], fill=P[2]), d.line((11, 0, 8, 6), fill=P[3], width=2)),
    lambda d: (rect(d, 3, 9, 2, 14, P[2]), rect(d, 3, 9, 1, 14, P[3]), rect(d, 1, 22, 6, 1, GOLD[2]), rect(d, 3, 23, 2, 3, (136, 72, 32))),
    lambda d: (rect(d, 3, 10, 2, 19, (144, 88, 40)), d.polygon([(4, 9), (-1, 7), (-1, 17), (4, 15)], fill=P[2]), rect(d, 0, 8, 1, 8, P[3])),
    lambda d: (d.arc((-5, 10, 5, 31), -80, 80, fill=(200, 144, 80), width=2), d.line((1, 11, 1, 30), fill=(232, 232, 216))),
    lambda d: (rect(d, 3, 15, 2, 8, P[2]), rect(d, 3, 15, 1, 8, P[3]), rect(d, 2, 23, 4, 1, GOLD[2]), rect(d, 3, 24, 2, 2, (136, 72, 32))),
    lambda d: (rect(d, 3, 7, 2, 24, (144, 88, 40)), gem(d, 3, 5, 4)),
    lambda d: (rect(d, 3, 16, 1, 9, (200, 168, 120)), star(d, 3, 14, 4, P[3])),
    lambda d: (rect(d, 3, 14, 2, 15, (144, 88, 40)), d.ellipse((0, 8, 7, 15), fill=P[2]), rect(d, 2, 9, 2, 2, P[3])),
    lambda d: (d.polygon([(15, 18), (23, 18), (23, 26), (19, 30), (15, 26)], fill=P[1]), d.polygon([(16, 19), (19, 19), (19, 28), (16, 25)], fill=P[3]), d.polygon([(19, 19), (22, 19), (22, 25), (19, 28)], fill=P[2]), rect(d, 18, 22, 2, 2, GOLD[2])),
    lambda d: (rect(d, 18, 19, 1, 4, GOLD[2]), gem(d, 18, 25, 3)),
]
for i, paint in enumerate(DOLL):
    sprite(i % 10 * 24, 576 + i // 10 * 32, (24, 32), paint)


# --- Betűk: soronként egy hexa számjegy, a bal szélső képpont a 8-as bit ----------

FONT = {
    "A": "699f999", "B": "e99e99e", "C": "6988896", "D": "e99999e", "E": "f88e88f", "F": "f88e888",
    "G": "698b997", "H": "999f999", "I": "e44444e", "J": "1111196", "K": "9acca99", "L": "888888f",
    "N": "9ddbb99", "O": "6999996", "P": "e99e888", "Q": "69999b7", "R": "e99ea99", "S": "788611e",
    "T": "e444444", "U": "9999996", "V": "9999966", "X": "9966699", "Y": "aaa4444", "Z": "f12488f",
    "a": "0061797", "b": "88e999e", "c": "0078887", "d": "1179997", "e": "0069f87", "f": "64e4444",
    "g": "007999716", "h": "88e9999", "i": "8088888", "j": "20222222c", "k": "889aca9", "l": "8888888",
    "n": "00e9999", "o": "0069996", "p": "00e999e88", "q": "007999711", "r": "00bc888", "s": "007861e",
    "t": "44e4442", "u": "0099997", "v": "0099966", "x": "0099699", "y": "009999716", "z": "00f248f",
    "0": "69bd996", "1": "4c4444e", "2": "691248f", "3": "e11611e", "4": "999f111", "5": "f88e11e",
    "6": "688e996", "7": "f112244", "8": "6996996", "9": "6997116",
    ".": "0000008", ",": "000000448", ":": "0080008", "!": "8888808", "?": "6912404", "-": "000e000",
    "+": "004e400", "%": "0912489", "/": "1122448", "(": "4888884", ")": "8444448", "'": "8800000",
}
WIDE = {"M": "11 1b 15 15 11 11 11", "W": "11 11 11 15 15 1b 11", "m": "0 0 1a 15 15 15 15",
        "w": "0 0 11 15 15 15 a"}
ACUTE, DOTS, DOUBLE = (2, 4), (0, 10), (5, 10)
ACCENTS = [("a", ACUTE), ("e", ACUTE), ("i", (4, 8)), ("o", ACUTE), ("o", DOTS), ("o", DOUBLE),
           ("u", ACUTE), ("u", DOTS), ("u", DOUBLE)]
INK_TEXT = (5, 0, 0)


def glyph(index, rows, wide=False, mark=None, mark_y=0):
    ox, oy = index % 32 * 8, 672 + index // 32 * 11
    for y, row in enumerate(rows):
        for x in range(5):
            if row >> ((4 if wide else 3) - x) & 1 if (4 if wide else 3) - x >= 0 else 0:
                sheet.putpixel((ox + x, oy + 2 + y), INK_TEXT)
    for y, row in enumerate(mark or ()):
        for x in range(4):
            if row >> (3 - x) & 1:
                sheet.putpixel((ox + x, oy + mark_y + y), INK_TEXT)


for c, rows in FONT.items():
    glyph(ord(c) - 32, [int(r, 16) for r in rows])
for c, rows in WIDE.items():
    glyph(ord(c) - 32, [int(r, 16) for r in rows.split()], wide=True)
for i, (c, mark) in enumerate(ACCENTS):
    rows = [int(r, 16) for r in FONT[c]]
    if c == "i":
        rows[0] = 0
    glyph(95 + i, rows, mark=mark, mark_y=1)
    glyph(104 + i, [int(r, 16) for r in FONT[c.upper()]], mark=mark, mark_y=0)


# --- Ismételhető deszkafal a füleknek és a menüknek: a hátterek színeiből ---------

back_colors = sorted(set(sheet.crop((0, 0, 256, 384)).getdata()))
planks = Image.new("RGB", (256, 48))
wood(planks, 0, 0, 256, 48, WOODS, 24)
nearest = {c: min(back_colors, key=lambda b: sum((p - q) ** 2 for p, q in zip(b, c)))
           for c in set(planks.getdata())}
planks.putdata([nearest[c] for c in planks.getdata()])
sheet.paste(planks, (0, 744))


# --- A képességfa további ikonjai, a 25. azonosítótól -----------------------------

VIOLET, BONE, BROWN = (88, 48, 160), (240, 232, 208), (136, 80, 40)


def crack(d, color):
    d.polygon([(2, 21), (10, 18), (22, 18), (30, 21), (26, 29), (6, 29)], fill=STONE[1])
    d.line((16, 17, 12, 22, 19, 25, 15, 30), fill=color, width=2)


def rays(d, x, y, r0, r1, n, color, width=2):
    for i in range(n):
        a = i * 2 * math.pi / n
        d.line((x + r0 * math.sin(a), y - r0 * math.cos(a), x + r1 * math.sin(a), y - r1 * math.cos(a)), fill=color, width=width)


def eye(d, x, y, r, color):
    d.polygon([(x - r, y), (x, y - r * 2 // 3), (x + r, y), (x, y + r * 2 // 3)], fill=WHITE)
    d.ellipse((x - r // 3, y - r // 3, x + r // 3, y + r // 3), fill=color)


def puffs(d, dots, color, light):
    for x, y, r in dots:
        d.ellipse((x - r, y - r, x + r, y + r), fill=color)
    for x, y, r in dots:
        d.ellipse((x - r + 1, y - r + 1, x, y), fill=light)


def banner(d, cloth, sign):
    d.rectangle((6, 2, 8, 30), fill=BROWN)
    d.polygon([(9, 4), (28, 4), (24, 12), (28, 20), (9, 20)], fill=cloth)
    star(d, 17, 12, 6, sign, 5, 0.45)


def totem(d):
    d.rectangle((11, 12, 20, 30), fill=BROWN)
    d.rectangle((9, 19, 22, 21), fill=GOLD[2])
    for x in (12, 17):
        d.rectangle((x, 14, x + 2, 16), fill=YELLOW)
    d.rectangle((13, 24, 18, 27), fill=INK)
    flame(d, 16, 8, 5)


def swirl2(d, dark, light):
    for r, c in ((13, dark), (9, light), (5, dark)):
        d.arc((16 - r, 16 - r, 16 + r, 16 + r), r * 25, r * 25 + 290, fill=c, width=3)
    d.ellipse((13, 13, 19, 19), fill=WHITE)


def wave_icon(d, dark, light, foam):
    d.polygon([(2, 28), (4, 14), (12, 6), (22, 6), (28, 13), (22, 12), (18, 16), (22, 23), (30, 28)], fill=dark)
    d.polygon([(6, 26), (8, 15), (14, 9), (20, 9), (15, 14), (17, 26)], fill=light)
    for x, y in ((12, 5), (18, 4), (24, 7), (28, 12)):
        d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=foam)


def keg(d):
    d.ellipse((7, 8, 25, 14), fill=BROWN)
    d.rectangle((7, 11, 25, 26), fill=BROWN)
    d.ellipse((7, 23, 25, 29), fill=BROWN)
    d.rectangle((7, 14, 25, 15), fill=STEEL[1])
    d.rectangle((7, 23, 25, 24), fill=STEEL[1])
    skullish = (13, 17, 19, 21)
    d.rectangle(skullish, fill=BONE)
    d.line((16, 9, 19, 4), fill=BONE, width=2)
    star(d, 21, 4, 5, YELLOW)


def moon(d):
    d.ellipse((4, 3, 28, 27), fill=VIOLET)
    d.ellipse((8, 5, 26, 23), fill=YELLOW)
    d.ellipse((13, 3, 29, 19), fill=VIOLET)
    dagger(d, 9, 26, False, STEEL)


def anchor(d):
    d.line((16, 6, 16, 27), fill=STEEL[2], width=3)
    d.line((9, 11, 23, 11), fill=STEEL[2], width=3)
    d.arc((5, 10, 27, 29), 20, 160, fill=STEEL[2], width=3)
    d.ellipse((12, 1, 20, 9), fill=GOLD[2])
    d.ellipse((15, 4, 17, 6), fill=INK)


def boot(d):
    d.polygon([(12, 6), (21, 6), (20, 18), (28, 23), (28, 27), (11, 27)], fill=BROWN)
    d.rectangle((11, 25, 28, 28), fill=INK)
    d.rectangle((12, 6, 21, 9), fill=BONE)
    for y in (11, 17, 23):
        d.line((2, y, 8, y), fill=CYAN, width=2)


def paw(d, color):
    d.ellipse((9, 14, 23, 27), fill=color)
    for x, y in ((7, 11), (13, 6), (20, 6), (26, 11)):
        d.ellipse((x - 3, y - 4, x + 3, y + 4), fill=color)


MORE_SKILLS = [
    lambda d: (crack(d, YELLOW), sword(d, 16, 21, 28, 9), rays(d, 14, 14, 6, 12, 7, YELLOW)),
    lambda d: (shield(d, 21, 16, 8, RED, ORANGE), [d.line((1, y, 11, y), fill=WHITE, width=2) for y in (9, 16, 23)]),
    lambda d: ([d.rectangle((x, y, x + 8, y + 6), fill=STONE[1 + (x + y) % 2]) for y in (5, 13, 21) for x in (2, 12, 22)], shield(d, 16, 17, 7, BLUE, CYAN)),
    lambda d: (shield(d, 15, 16, 11, STEEL[1], STEEL[2]), d.line((14, 5, 18, 13, 12, 18, 17, 28), fill=INK, width=2), star(d, 24, 8, 6, RED)),
    lambda d: banner(d, RED, YELLOW),
    lambda d: (arrow(d, 3, 27, 25, 7, YELLOW), d.ellipse((9, 9, 23, 23), outline=ORANGE, width=2)),
    keg,
    lambda d: (d.ellipse((4, 6, 28, 28), outline=RED, width=3), eye(d, 16, 17, 10, RED), rays(d, 16, 17, 12, 15, 4, RED, 3)),
    boot,
    lambda d: paw(d, ORANGE),
    lambda d: (d.arc((3, 6, 29, 32), 180, 360, fill=RED, width=6), [flame(d, x, y, 4) for x, y in ((6, 20), (16, 13), (26, 20))]),
    lambda d: (d.polygon([(29, 2), (22, 16), (6, 29), (3, 28), (15, 9)], fill=CYAN), d.line((27, 4, 6, 27), fill=WHITE, width=2), star(d, 9, 9, 5, WHITE)),
    lambda d: (puffs(d, ((9, 9, 6), (17, 7, 7), (24, 10, 6)), CYAN, WHITE), [star(d, x, y, 5, WHITE) for x, y in ((7, 23), (16, 27), (25, 22))]),
    lambda d: (star(d, 16, 16, 14, PURPLE, 4, 0.4), star(d, 16, 16, 9, CYAN, 4, 0.4), d.ellipse((5, 5, 27, 27), outline=PURPLE, width=2)),
    lambda d: swirl2(d, VIOLET, PURPLE),
    lambda d: (bolt(d, 9, 12, 1, YELLOW), bolt(d, 18, 17, 1, CYAN), bolt(d, 26, 22, 1, YELLOW), d.line((5, 5, 13, 16, 21, 14, 28, 27), fill=WHITE)),
    lambda d: (puffs(d, ((8, 9, 6), (17, 7, 7), (25, 9, 5)), VIOLET, PURPLE), bolt(d, 10, 22, 1, YELLOW), bolt(d, 21, 22, 1, YELLOW)),
    lambda d: wave_icon(d, BLUE, CYAN, WHITE),
    totem,
    lambda d: (skull(d), rays(d, 16, 13, 13, 16, 9, YELLOW)),
    lambda d: (puffs(d, ((9, 20, 7), (17, 13, 8), (24, 21, 6), (16, 24, 6)), GREEN, LIME), d.ellipse((13, 13, 15, 16), fill=INK), d.ellipse((19, 13, 21, 16), fill=INK)),
    lambda d: (d.polygon([(4, 29), (6, 10), (12, 3), (18, 10), (20, 29)], fill=VIOLET), d.rectangle((9, 11, 10, 13), fill=RED), d.rectangle((14, 11, 15, 13), fill=RED), dagger(d, 19, 22, False, STEEL)),
    lambda d: (puffs(d, ((8, 21, 6), (24, 21, 6), (16, 24, 7)), STONE[1], STONE[2]), d.ellipse((8, 7, 24, 23), fill=INK), d.ellipse((11, 9, 16, 14), fill=STONE[1]), star(d, 24, 6, 5, YELLOW)),
    moon,
    lambda d: (d.polygon([(16, 2), (25, 16), (24, 24), (16, 30), (8, 24), (7, 16)], fill=RED), d.ellipse((10, 16, 15, 24), fill=ORANGE), star(d, 22, 9, 6, WHITE)),
    lambda d: (d.ellipse((4, 4, 28, 28), outline=CYAN, width=3), d.line((16, 7, 16, 25), fill=CYAN, width=2), d.line((16, 8, 22, 13, 16, 17, 10, 12), fill=WHITE, width=2)),
    lambda d: (rays(d, 16, 16, 9, 15, 10, ORANGE, 3), rune(d, YELLOW, STONE[1])),
    anchor,
    lambda d: (rock(d, 19, 12, 9), [d.line((2 + i, 20 + i * 3, 10 + i, 16 + i * 3), fill=WHITE, width=2) for i in (0, 1, 2)]),
    lambda d: (d.polygon([(1, 29), (12, 6), (18, 14), (22, 9), (31, 29)], fill=STONE[1]), d.polygon([(12, 6), (15, 11), (8, 14)], fill=WHITE), rock(d, 9, 24, 4), rock(d, 22, 23, 5), d.line((16, 14, 13, 20, 18, 25), fill=ORANGE, width=2)),
]
for i, paint in enumerate(MORE_SKILLS):
    sprite(i % 8 * 32, 792 + i // 8 * 32, (32, 32), paint)



# --- Mesterségek: 16x16, a sorrend az ICON_ lista a source/craft.h-ban ------

CORK, GLASS = (184, 128, 64), (216, 232, 240)


def ore(d):
    d.polygon([(1, 13), (3, 6), (8, 3), (13, 6), (14, 13)], fill=STONE[1])
    d.polygon([(3, 6), (8, 3), (7, 8), (2, 11)], fill=STONE[2])
    for x, y in ((5, 9), (10, 6), (10, 11)):
        d.rectangle((x - 1, y - 1, x + 1, y + 1), fill=P[2])
        d.point((x - 1, y - 1), fill=P[3])


def herb(d):
    d.line((8, 14, 8, 5), fill=GREEN)
    for x, y in ((4, 11), (12, 10)):
        d.ellipse((x - 3, y - 2, x + 2, y + 1), fill=GREEN)
    d.ellipse((4, 1, 12, 8), fill=P[2])
    d.rectangle((6, 3, 8, 5), fill=P[3])


def crystal(d):
    d.polygon([(8, 1), (12, 6), (10, 14), (5, 14), (4, 6)], fill=P[2])
    d.polygon([(8, 1), (7, 14), (5, 14), (4, 6)], fill=P[3])
    d.polygon([(12, 6), (15, 10), (13, 14), (10, 14)], fill=P[1])


def mushroom(d):
    d.rectangle((6, 8, 9, 14), fill=(240, 216, 160))
    d.pieslice((1, 1, 14, 15), 180, 360, fill=P[2])
    d.line((3, 5, 6, 3), fill=P[3])
    for x, y in ((6, 5), (10, 4), (12, 7)):
        d.point((x, y), fill=WHITE)


def root(d):
    d.polygon([(3, 6), (12, 6), (11, 11), (8, 15), (5, 11)], fill=P[2])
    d.line((5, 7, 6, 11), fill=P[3])
    for x in (5, 8, 11):
        d.line((8, 6, x, 1), fill=GREEN)


def dust(d):
    d.polygon([(1, 14), (8, 7), (15, 14)], fill=P[2])
    d.polygon([(8, 7), (3, 13), (6, 13)], fill=P[3])
    for x, y in ((3, 6), (8, 3), (12, 7)):
        d.point((x, y), fill=P[3])


def fiber(d):
    d.ellipse((2, 3, 13, 14), fill=P[2])
    for i in range(3):
        d.arc((2 - i, 1 + i * 3, 15, 13 + i * 3), 200, 330, fill=P[3])
        d.arc((2, 3 + i * 3, 13, 12 + i * 3), 20, 150, fill=P[1])


def hide(d):
    d.polygon([(1, 2), (5, 4), (10, 4), (14, 2), (12, 8), (14, 14), (10, 12), (5, 12), (1, 14), (3, 8)], fill=P[2])
    d.polygon([(4, 5), (7, 5), (6, 11), (4, 11)], fill=P[3])


def slime_drop(d):
    d.ellipse((1, 5, 14, 14), fill=P[2])
    d.ellipse((4, 2, 9, 8), fill=P[2])
    d.rectangle((4, 6, 6, 7), fill=P[3])


def bone(d):
    d.line((4, 11, 11, 4), fill=P[2], width=3)
    for x, y in ((3, 10), (5, 12), (10, 3), (12, 5)):
        d.ellipse((x - 1, y - 1, x + 1, y + 1), fill=P[3])


def feather(d):
    d.polygon([(13, 1), (14, 5), (7, 12), (4, 12), (5, 8)], fill=P[2])
    d.line((13, 2, 2, 14), fill=P[0])
    d.line((12, 1, 6, 7), fill=P[3])


def heart(d):
    d.ellipse((1, 2, 8, 9), fill=P[2])
    d.ellipse((7, 2, 14, 9), fill=P[2])
    d.polygon([(1, 7), (14, 7), (8, 14)], fill=P[2])
    d.rectangle((3, 4, 4, 5), fill=P[3])


def small_scroll(d):
    d.rectangle((3, 3, 12, 12), fill=P[3])
    d.rectangle((1, 1, 14, 3), fill=P[1])
    d.rectangle((1, 12, 14, 14), fill=P[1])
    for y in (6, 8, 10):
        d.line((5, y, 10, y), fill=P[0])


def book(d):
    d.rectangle((2, 2, 13, 14), fill=P[2])
    d.rectangle((2, 2, 4, 14), fill=P[1])
    d.rectangle((7, 5, 11, 8), fill=GOLD[2])


def bottle(d):
    d.rectangle((6, 1, 9, 2), fill=CORK)
    d.rectangle((6, 3, 9, 5), fill=GLASS)
    d.rectangle((4, 6, 11, 14), fill=P[2])
    d.line((5, 7, 5, 12), fill=P[3])


def flask(d):
    d.rectangle((6, 0, 9, 1), fill=CORK)
    d.rectangle((6, 2, 9, 6), fill=GLASS)
    d.polygon([(6, 6), (9, 6), (14, 14), (1, 14)], fill=P[2])
    d.line((6, 8, 3, 13), fill=P[3])


def drop(d):
    d.polygon([(8, 0), (12, 8), (3, 8)], fill=P[2])
    d.ellipse((2, 5, 13, 14), fill=P[2])
    d.line((5, 8, 5, 11), fill=P[3])


def bowl(d):
    d.ellipse((1, 4, 14, 9), fill=P[2])
    d.line((4, 6, 8, 5), fill=P[3])
    d.pieslice((1, 1, 14, 14), 0, 180, fill=CORK)
    d.line((5, 1, 5, 2), fill=WHITE)
    d.line((9, 0, 9, 2), fill=WHITE)


def leg(d):
    d.ellipse((5, 1, 14, 10), fill=P[2])
    d.rectangle((8, 3, 9, 5), fill=P[3])
    d.line((6, 9, 2, 13), fill=WHITE, width=2)


def bomb(d):
    d.ellipse((1, 4, 12, 15), fill=P[1])
    d.rectangle((4, 6, 5, 8), fill=P[3])
    d.rectangle((8, 3, 10, 5), fill=P[0])
    d.line((10, 3, 13, 1), fill=CORK)
    d.rectangle((13, 0, 14, 1), fill=ORANGE)


def jaws(d):
    d.arc((1, 3, 14, 14), 0, 360, fill=P[2], width=2)
    for x in (4, 7, 10):
        d.line((x, 4, x + 1, 7), fill=P[3])
        d.line((x, 13, x + 1, 10), fill=P[3])


def cannon(d):
    d.line((4, 9, 13, 3), fill=P[2], width=5)
    d.line((4, 7, 11, 2), fill=P[3])
    d.ellipse((3, 8, 9, 14), fill=CORK)
    d.point((6, 11), fill=GOLD[3])


def cut(d):
    gem(d, 8, 8, 7)


def tablet(d):
    d.rectangle((3, 1, 12, 14), fill=STONE[1])
    d.line((3, 1, 3, 14), fill=STONE[2])
    d.line((8, 3, 8, 12), fill=P[3])
    d.line((8, 4, 11, 7), fill=P[2])
    d.line((8, 8, 5, 11), fill=P[2])


def anvil_icon(d):
    d.polygon([(0, 4), (13, 4), (13, 7), (9, 8), (9, 11), (12, 14), (3, 14), (6, 11), (6, 8), (3, 7)], fill=STEEL[1])
    d.line((1, 4, 13, 4), fill=STEEL[3])


def needle(d):
    d.line((3, 13, 12, 3), fill=STEEL[3], width=2)
    d.arc((1, 0, 14, 12), 90, 260, fill=RED)


def chisel(d):
    tablet(d)
    d.line((8, 8, 14, 1), fill=CORK, width=2)


def ring_icon(d):
    d.ellipse((3, 5, 12, 14), outline=GOLD[2], width=2)
    d.polygon([(8, 0), (11, 3), (8, 6), (5, 3)], fill=CYAN)


def pot(d):
    d.pieslice((1, -1, 14, 14), 0, 180, fill=STEEL[0])
    d.rectangle((1, 5, 14, 7), fill=STEEL[1])
    d.line((8, 4, 12, 0), fill=CORK, width=2)


def cog(d):
    for i in range(8):
        a = i * math.pi / 4
        d.line((8, 8, 8 + 6 * math.cos(a), 8 + 6 * math.sin(a)), fill=GOLD[2], width=2)
    d.ellipse((4, 4, 11, 11), fill=GOLD[2])
    d.rectangle((7, 7, 8, 8), fill=GOLD[0])


def purse(d):
    d.ellipse((2, 4, 13, 14), fill=RAMPS[2][1])
    d.rectangle((5, 1, 10, 4), fill=RAMPS[2][2])
    d.rectangle((6, 7, 9, 10), fill=GOLD[2])


def hopstone(d):
    d.ellipse((2, 7, 13, 15), fill=P[1])
    d.ellipse((4, 8, 9, 11), fill=P[2])
    d.polygon([(8, 0), (12, 5), (9, 5), (9, 7), (7, 7), (7, 5), (4, 5)], fill=CYAN)


def cloak_icon(d):
    d.polygon([(6, 1), (9, 1), (14, 14), (1, 14)], fill=P[1])
    d.line((8, 5, 8, 14), fill=P[0])
    d.line((4, 7, 2, 14), fill=P[2])
    d.rectangle((6, 2, 9, 5), fill=P[0])
    d.point((8, 5), fill=GOLD[3])


def frostclock(d):
    d.ellipse((1, 1, 14, 14), fill=P[1])
    d.ellipse((3, 3, 12, 12), fill=P[3])
    d.line((8, 8, 8, 4), fill=P[0])
    d.line((8, 8, 11, 8), fill=P[0])


def magnet(d):
    d.arc((2, 1, 13, 13), 180, 360, fill=RED, width=4)
    d.rectangle((2, 7, 5, 11), fill=RED)
    d.rectangle((10, 7, 13, 11), fill=RED)
    d.rectangle((2, 12, 5, 14), fill=STEEL[3])
    d.rectangle((10, 12, 13, 14), fill=STEEL[3])


def mirror(d):
    d.ellipse((2, 0, 13, 11), fill=GOLD[2])
    d.ellipse((4, 2, 11, 9), fill=CYAN)
    d.line((6, 6, 9, 3), fill=P[3])
    d.rectangle((7, 11, 8, 15), fill=GOLD[1])


def dowser(d):
    d.line((3, 1, 12, 1), fill=GOLD[1])
    d.line((8, 1, 8, 8), fill=STEEL[2])
    d.polygon([(8, 7), (12, 11), (8, 15), (4, 11)], fill=GOLD[2])
    d.line((8, 8, 5, 11), fill=GOLD[3])


CRAFT = [ore, herb, crystal, mushroom, root, dust, fiber, hide, slime_drop, bone, feather, heart, small_scroll, book,
         bottle, flask, drop, bowl, leg, bomb, jaws, cannon, cut, tablet,
         flask, anvil_icon, needle, chisel, ring_icon, pot, cog, purse,
         hopstone, cloak_icon, frostclock, magnet, mirror, dowser]
for i, paint in enumerate(CRAFT):
    # A mesterség jele nem festhető át: a főzeté itt kap színt.
    sprite(i % 16 * 16, 920 + i // 16 * 16, (16, 16), paint)


# --- Paletta: 0 átlátszó, 1-4 festhető, 5 betű, 8-tól színsorok, 96-tól nevesített --

palette = [(0, 0, 0)] * 256
palette[0] = KEY
for i in range(4):
    palette[1 + i] = P[i]
palette[5] = INK_TEXT
for i, ramp in enumerate(RAMPS):
    palette[8 + i * 4:12 + i * 4] = ramp
palette[96:96 + len(NAMED)] = NAMED
assert 8 + len(RAMPS) * 4 <= 96 and 96 + len(NAMED) <= 128

lookup = {c: i for i, c in reversed(list(enumerate(palette))) if i < 128 and (i in range(6) or any(c))}
free = 128
for color in sorted(set(sheet.getdata())):
    if color not in lookup:
        assert free < 256, "Túl sok szín"
        palette[free] = color
        lookup[color] = free
        free += 1
out = Image.new("P", sheet.size)
out.putpalette([c for color in palette for c in color])
out.putdata([lookup[p] for p in sheet.getdata()])
out.save(os.path.join(os.path.dirname(__file__), "..", "graphics", "uisheet.png"), optimize=False)
print("szabad színek:", 256 - free)
