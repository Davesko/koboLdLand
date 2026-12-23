#!/usr/bin/env python3
"""A játék zenéi: hangszerek, dallamok és hangszerelés, a kész modul az audio/zene.xm.

Futtatás: python3 tools/make_music.py   (csak alap Python kell hozzá)
Meghallgatás: cc -O2 -o build/xm tools/xm_render.c -lm && build/xm audio/zene.xm ki.wav 1
A végén a szám a zene első része a source/music_parts.def-ből.

Minden dallam és hangszer saját, nincs bennük átvett anyag vagy hangminta.
A kotta sorokban számol, egy negyed négy sor. "d5/4" egy negyed hosszú D, az r szünet.
Egy zenében elöl a nappali, mögötte az éjszakai változat áll, mindkettő magában
ismétlődik. Hogy az éjszakai hol kezdődik, a source/music_parts.def mondja meg.
"""
import cmath, math, os, random, struct

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
RATE = 16384
CHANNELS = 10  # A DS 16 hangcsatornájából hat a harci hangoké
NOTES = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}


def midi(name):
    n = NOTES[name[0]]
    for c in name[1:-1]:
        n += {"#": 1, "b": -1}[c]
    return n + 12 * (int(name[-1]) + 1)


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


# --- Hangszerek --------------------------------------------------------------

def fft(a):
    n = len(a)
    j = 0
    for i in range(1, n):
        bit = n >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j |= bit
        if i < j:
            a[i], a[j] = a[j], a[i]
    size = 2
    while size <= n:
        half = size // 2
        w = [cmath.exp(2j * math.pi * k / size) for k in range(half)]
        for start in range(0, n, size):
            for k in range(half):
                u, v = a[start + k], a[start + k + half] * w[k]
                a[start + k], a[start + k + half] = u + v, u - v
        size *= 2
    return a


def level(data, rms, peak=0.94):
    now = math.sqrt(sum(x * x for x in data) / len(data)) or 1
    top = max(abs(x) for x in data) or 1
    k = min(rms / now, peak / top)
    return [x * k for x in data]


def ensemble(root, partials, spread, formants=None, breath=0, size=16384, rms=0.24):
    """Sok hangszer együtt: minden felhang egy keskeny sáv, így varrat nélkül ismétlődik."""
    rng = random.Random(root * 31 + int(spread * 10))
    if root >= 72:
        size //= 2
    f0 = round(hz(root) * size / RATE)
    bins = [0.0] * (size // 2)
    for n in range(1, 60):
        f = f0 * n
        if f * RATE / size > 7600:
            break
        amp = partials(n)
        real = f * RATE / size
        if formants:
            amp *= sum(g * math.exp(-((real - c) / w) ** 2) for c, w, g in formants) + 0.03
        width = max(0.6, f * (2 ** (spread / 1200) - 1))
        for k in range(max(1, int(f - 3 * width)), min(size // 2 - 1, int(f + 3 * width) + 2)):
            bins[k] += amp * math.exp(-((k - f) / width) ** 2) / math.sqrt(width)
    if breath:
        for k in range(100, size // 2):
            bins[k] += breath * math.exp(-((k * RATE / size - f0 * 2) / 1800) ** 2) * rng.random() / 8
    spectrum = [0j] * size
    for k in range(1, size // 2):
        if bins[k] > 1e-7:
            spectrum[k] = bins[k] * cmath.exp(2j * math.pi * rng.random())
            spectrum[size - k] = spectrum[k].conjugate()
    data = level([z.real for z in fft(spectrum)], rms)
    return data, 0, f0 * RATE / size


def solo(root, partials, vibrato=0.0, tremble=0.0, noise=0.0, size=16384, rms=0.26):
    """Egyetlen fúvós: tiszta felhangok, a rezgése egész számú a hurokban."""
    rng = random.Random(root)
    f0 = round(hz(root) * size / RATE)
    amps = [(n, partials(n)) for n in range(1, 40) if f0 * n * RATE / size < 7400]
    data, air = [], 0
    for i in range(size):
        t = i / size
        wave = math.sin(2 * math.pi * 5 * t)
        phase = 2 * math.pi * f0 * t + vibrato * f0 / 5 * math.sin(2 * math.pi * 5 * t)
        x = sum(a * math.sin(n * phase + n * n) for n, a in amps)
        air += (rng.random() * 2 - 1 - air) * 0.35
        edge = min(1, i / 300, (size - 1 - i) / 300)
        data.append(x * (1 + tremble * wave) + noise * air * edge)
    return level(data, rms), 0, f0 * RATE / size


def pluck(root, length, bright, damp, body=0.0, rms=0.2):
    """Megpendített húr."""
    rng = random.Random(root + 7)
    period = RATE / hz(root)
    n = int(period)
    line, last = [], 0
    for _ in range(n):
        last += (rng.random() * 2 - 1 - last) * bright
        line.append(last)
    mean = sum(line) / n
    line = [x - mean for x in line]
    out, at = [], 0
    for i in range(int(length * RATE)):
        x = line[at]
        y = line[(at + 1) % n]
        line[at] = (x * 0.5 + y * 0.5) * damp
        at = (at + 1) % n
        out.append(x + body * math.sin(2 * math.pi * 190 * i / RATE) * math.exp(-i / 700))
    fade = len(out) // 4
    for i in range(fade):
        out[-1 - i] *= i / fade
    return level(out, rms), None, RATE / (n - 0.5)  # Az átlagolás fél mintát siet


def struck(root, length, partials, rms=0.2, click=0.0):
    """Megütött hangszer: (arány, erő, lecsengés) hármasok."""
    rng = random.Random(root + 3)
    f0 = hz(root)
    out = []
    for i in range(int(length * RATE)):
        t = i / RATE
        x = sum(a * math.sin(2 * math.pi * f0 * r * t) * math.exp(-t / d)
                for r, a, d in partials if f0 * r < 7600)
        out.append(x * min(1, i / 12) + click * (rng.random() * 2 - 1) * math.exp(-i / 60))
    fade = len(out) // 5
    for i in range(fade):
        out[-1 - i] *= i / fade
    return level(out, rms), None, f0


def drum(length, start, end, drop, noise, smooth, decay, rms=0.22, attack=8):
    rng = random.Random(int(start * 3 + decay * 1000))
    out, phase, air = [], 0, 0
    for i in range(int(length * RATE)):
        t = i / RATE
        f = end + (start - end) * math.exp(-t / drop)
        phase += 2 * math.pi * f / RATE
        air += (rng.random() * 2 - 1 - air) * smooth
        out.append((math.sin(phase) * (1 - noise) + air * noise / smooth ** 0.5)
                   * math.exp(-t / decay) * min(1, i / attack))
    fade = len(out) // 6
    for i in range(fade):
        out[-1 - i] *= i / fade
    return level(out, rms), None, hz(60)


def swell(length, low, high, rms=0.16):
    """Szél, hullám, cintányér: szűrt zaj, amely megnő és elhal."""
    rng = random.Random(int(low + high))
    out, a, b = [], 0, 0
    n = int(length * RATE)
    for i in range(n):
        x = rng.random() * 2 - 1
        shape = math.sin(math.pi * i / n) ** 2
        cut = low + (high - low) * shape
        a += (x - a) * cut
        b += (a - b) * cut
        out.append((a - b * 0.6) * shape)
    return level(out, rms), None, hz(60)


def whale(length):
    out, phase = [], 0
    n = int(length * RATE)
    for i in range(n):
        t = i / n
        f = 170 + 90 * math.sin(math.pi * t) - 60 * t + 5 * math.sin(2 * math.pi * 9 * t)
        phase += 2 * math.pi * f / RATE
        out.append((math.sin(phase) + 0.3 * math.sin(2 * phase + 1)) * math.sin(math.pi * t) ** 1.5)
    return level(out, 0.2), None, hz(60)


saw = lambda p: (lambda n: 1 / n ** p)
odd = lambda p, even: (lambda n: (1 if n % 2 else even) / n ** p)
brass = lambda soft: (lambda n: math.exp(-((n - 2.2) / soft) ** 2) + 0.35 / n ** 1.4)
AAH = [(780, 260, 1.0), (1180, 260, 0.6), (2800, 500, 0.18), (300, 200, 0.5)]
OOH = [(360, 170, 1.0), (760, 200, 0.4), (2500, 400, 0.05)]


def each(roots, make):
    return [(midi(r), make) for r in roots]


# név: (zónák, burkoló [(tick, 0-64)...], lecsengés elengedés után)
SLOW = [(0, 0), (14, 48), (30, 64)]
SOFT = [(0, 0), (5, 52), (12, 64)]
FAST = [(0, 24), (2, 64), (8, 56)]
INSTRUMENTS = {
    "vonos": (each(["c3", "c4", "c5"], lambda r: ensemble(r, saw(1.35), 22)), SOFT, 2600),
    "vonosmely": (each(["c2", "c3"], lambda r: ensemble(r, saw(1.5), 16)), SOFT, 2600),
    "lebeges": (each(["c3", "c4", "c5"], lambda r: ensemble(r, saw(2.3), 34, breath=.4)), SLOW, 1200),
    "korus": (each(["c3", "c4", "c5"], lambda r: ensemble(r, saw(.8), 26, AAH)), SOFT, 2200),
    "korushuu": (each(["c3", "c4", "c5"], lambda r: ensemble(r, saw(1.0), 24, OOH)), SLOW, 1600),
    "kurt": (each(["c3", "c4"], lambda r: ensemble(r, brass(2.6), 7)), SOFT, 4000),
    "trombita": (each(["c4", "c5"], lambda r: ensemble(r, brass(4.2), 5)), FAST, 5000),
    "tuba": (each(["c2", "c3"], lambda r: solo(r, brass(2.0), noise=.05)), FAST, 7000),
    "fuvola": (each(["c5", "c6"], lambda r: solo(r, lambda n: [0, 1, .34, .16, .05, .02][n] if n < 6 else 0,
                                                 .004, .14, .22)), SOFT, 3500),
    "oboa": (each(["c4", "c5"], lambda r: solo(r, lambda n: [0, .6, 1, .75, .4, .28, .2, .1][n] if n < 8 else .3 / n,
                                               .0035, .08, .04)), SOFT, 4000),
    "klarinet": (each(["c4", "c5"], lambda r: solo(r, odd(1.3, .06), .002, .04, .05)), SOFT, 4000),
    "duduk": (each(["c4", "c5"], lambda r: solo(r, lambda n: 1 / n ** 1.1 if n % 2 else .5 / n, .006, .12, .16)), SOFT, 2600),
    "harmonika": (each(["c4", "c5"], lambda r: ensemble(r, odd(.9, .7), 9)), FAST, 6000),
    "uveg": (each(["c5", "c6"], lambda r: ensemble(r, lambda n: [0, 1, .1, .22, .02, .06][n] if n < 6 else 0, 9)), SLOW, 1200),
    "harfa": (each(["c3", "c4", "c5"], lambda r: pluck(r, 1.5, .45, .998)), None, 0),
    "lant": (each(["c3", "c4", "c5"], lambda r: pluck(r, 1.0, .8, .994, .1)), None, 0),
    "oud": (each(["c3", "c4"], lambda r: pluck(r, 1.0, .6, .990, .25)), None, 0),
    "csengo": (each(["c5", "c6"], lambda r: struck(r, 1.4, [(1, 1, .7), (3, .35, .3), (6.2, .12, .12)])), None, 0),
    "doboz": (each(["c5", "c6"], lambda r: struck(r, 1.1, [(1, 1, .45), (4.1, .3, .15), (8.9, .1, .05)], click=.1)), None, 0),
    "marimba": (each(["c4", "c5"], lambda r: struck(r, .6, [(1, 1, .16), (3.9, .3, .05), (9.2, .08, .02)], click=.12)), None, 0),
    "kalimba": (each(["c4", "c5"], lambda r: struck(r, .9, [(1, 1, .3), (2.02, .16, .2), (5.4, .2, .06)], click=.08)), None, 0),
    "ust": (each(["c2"], lambda r: struck(r, 1.2, [(1, 1, .4), (1.5, .5, .25), (1.99, .3, .2), (.5, .3, .1)], click=.3)), None, 0),
    "bogo": (each(["c2"], lambda r: struck(r, 1.0, [(1, 1, .5), (2, .7, .3), (3, .35, .2), (4, .15, .1)])), None, 0),
    "nagydob": ([(60, lambda r: drum(.8, 150, 48, .05, .12, .2, .22))], None, 0),
    "pergo": ([(60, lambda r: drum(.3, 260, 190, .03, .8, .7, .07))], None, 0),
    "kezidob": ([(60, lambda r: drum(.5, 210, 120, .03, .22, .3, .13))], None, 0),
    "kezidobmagas": ([(60, lambda r: drum(.25, 420, 330, .02, .45, .5, .05))], None, 0),
    "fadob": ([(60, lambda r: drum(.3, 460, 300, .02, .06, .5, .07))], None, 0),
    "csorgo": ([(60, lambda r: drum(.16, 900, 900, .1, 1, .95, .035, .12, 60))], None, 0),
    "ullo": ([(60, lambda r: struck(84, .8, [(1, 1, .25), (2.76, .7, .18), (5.4, .5, .1), (.51, .3, .1)], .16, .25))], None, 0),
    "bogre": ([(60, lambda r: struck(88, .2, [(1, 1, .04), (1.7, .6, .03), (3.1, .4, .02)], .14, .5))], None, 0),
    "gong": ([(60, lambda r: struck(41, 2.4, [(1, 1, 1.1), (1.48, .8, .8), (2.13, .7, .6), (2.9, .5, .5), (4.2, .4, .3), (5.7, .3, .2)], .2))], None, 0),
    "cintanyer": ([(60, lambda r: swell(1.6, .5, .98, .1))], None, 0),
    "szel": ([(60, lambda r: swell(3.0, .05, .2))], None, 0),
    "hullam": ([(60, lambda r: swell(3.2, .02, .35, .14))], None, 0),
    "balna": ([(60, lambda r: whale(2.6))], None, 0),
    "csepp": ([(60, lambda r: struck(91, .5, [(1, 1, .09), (1.51, .3, .05)], .12))], None, 0),
    "bagoly": ([(60, lambda r: struck(67, .5, [(1, 1, .3), (2, .1, .1)], .1))], None, 0),
}
cache = {}


def samples(name):
    if name not in cache:
        cache[name] = [(root,) + make(root) for root, make in INSTRUMENTS[name][0]]
    return cache[name]


# --- Kotta -------------------------------------------------------------------

def bars(text, size):
    """'d5/4 r/4 | ...' -> [(sor, hossz, hang)]. A rossz hosszúságú ütemre szól."""
    out, at = [], 0
    for number, bar in enumerate(text.split("|")):
        used = 0
        for token in bar.split():
            name, length = token.split("/")
            if name != "r":
                out.append((at + used, int(length), midi(name)))
            used += int(length)
        assert used == size, f"{number + 1}. ütem: {used} sor {size} helyett: {bar}"
        at += size
    return out


QUALITY = {"": (0, 4, 7), "m": (0, 3, 7), "sus": (0, 5, 7), "dim": (0, 3, 6)}


def chords(text, size):
    """'D | Bm,A | G' -> [(sor, hossz, alap, hangok)]"""
    out, at = [], 0
    for bar in text.split("|"):
        parts = bar.strip().split(",")
        for i, part in enumerate(parts):
            cut = 2 if part[1:2] in ("#", "b") else 1
            root = midi(part[:cut].lower() + "0") % 12
            out.append((at + i * size // len(parts), size // len(parts), root,
                        tuple((root + k) % 12 for k in QUALITY[part[cut:]])))
        at += size
    return out


class Sheet:
    def __init__(self, channels):
        self.cells = {}  # (sor, csatorna): [hang, hangszer, hangerő, balansz]
        self.channels = channels

    def note(self, row, channel, note, inst, volume, pan):
        self.cells[row, channel] = (note, inst, max(1, min(64, round(volume))), pan)

    def off(self, row, channel):
        self.cells.setdefault((row, channel), ("off", None, None, None))


def near(tone, center):
    return min(range(tone, 128, 12), key=lambda n: abs(n - center))


class Layer:
    def __init__(self, first, count):
        self.first, self.count = first, count


class Line(Layer):
    """Dallam, kívánságra halk visszhanggal egy másik csatornán."""
    def __init__(self, ch, inst, vol, pan=128, voice="mel", shift=0, echo=None, delay=3):
        super().__init__(ch, 2 if echo else 1)
        self.inst, self.vol, self.pan, self.voice, self.shift = inst, vol, pan, voice, shift
        self.echo, self.delay = echo, delay

    def play(self, sheet, at, part, rows):
        for row, length, note in part.get(self.voice, []):
            strong = 1.0 if row % part["bar"] == 0 else .9
            self.one(sheet, at + row, length, note, self.first, self.vol * strong, self.pan)
            if self.echo:
                self.one(sheet, at + row + self.delay, length, note, self.first + 1,
                         self.vol * self.echo, 255 - self.pan if self.pan != 128 else 200)

    def one(self, sheet, row, length, note, ch, vol, pan):
        sheet.note(row, ch, note + self.shift, self.inst, vol, pan)
        sheet.off(row + length, ch)


class Pad(Layer):
    """Akkordok három szólamban. A közös hangokat nem üti meg újra."""
    def __init__(self, ch, inst, vol, center=60, voices=3, wide=50):
        super().__init__(ch, voices)
        self.inst, self.vol, self.center, self.wide = inst, vol, center, wide

    def play(self, sheet, at, part, rows):
        held = [None] * self.count
        changes = part["chords"]
        for index, (row, length, root, tones) in enumerate(changes):
            want = [near(t, self.center) for t in tones][:self.count]
            keep = {}
            for v, note in enumerate(held):
                if note in want and index % 4:
                    keep[v] = note
                    want.remove(note)
            for v in sorted((v for v in range(self.count) if v not in keep), key=lambda v: held[v] or v):
                note = min(want, key=lambda n: abs(n - (held[v] or n)))
                want.remove(note)
                keep[v] = note
                pan = 128 + (v - 1) * self.wide
                sheet.note(at + row, self.first + v, note, self.inst, self.vol, pan)
            following = changes[index + 1][3] if index + 1 < len(changes) else ()
            for v in range(self.count):
                held[v] = keep[v]
                if keep[v] % 12 not in following or (index + 1) % 4 == 0:
                    sheet.off(at + row + length - 1, self.first + v)
                    held[v] = keep[v]


class Bass(Layer):
    """Ütemminta: R alap, 5 kvint, 8 oktáv, 3 terc, . folytat, x elhallgat."""
    def __init__(self, ch, inst, vol, pattern, center=40, pan=128):
        super().__init__(ch, 1)
        self.inst, self.vol, self.pattern, self.center, self.pan = inst, vol, pattern, center, pan

    def play(self, sheet, at, part, rows):
        for row in range(rows):
            mark = self.pattern[row % len(self.pattern)]
            chord = [c for c in part["chords"] if c[0] <= row][-1]
            if mark == "." and row != chord[0]:
                continue
            if mark == "x":
                sheet.off(at + row, self.first)
                continue
            root = near(chord[2], self.center)
            step = {"5": 7 if (chord[2] + 7) % 12 in chord[3] else 6, "8": 12, "3": (chord[3][1] - chord[2]) % 12}.get(mark, 0)
            loud = 1 if row % part["bar"] == 0 else .84
            sheet.note(at + row, self.first, root + step, self.inst, self.vol * loud, self.pan)
        sheet.off(at + rows - 1, self.first)


class Arp(Layer):
    """Akkordbontás: a számok az akkord hangjai alulról, felváltva két csatornán szólnak."""
    def __init__(self, ch, inst, vol, pattern, base=55, count=2, wide=44):
        super().__init__(ch, count)
        self.inst, self.vol, self.pattern, self.base, self.wide = inst, vol, pattern, base, wide

    def play(self, sheet, at, part, rows):
        turn = 0
        for row in range(rows):
            mark = self.pattern[row % len(self.pattern)]
            if mark == ".":
                continue
            chord = [c for c in part["chords"] if c[0] <= row][-1]
            ladder = [n for n in range(self.base, self.base + 40) if n % 12 in chord[3]]
            loud = 1 if row % part["bar"] == 0 else .72 + .16 * (row % 4 == 0)
            # Hogy ne legyen gépies
            loud *= .92 + .08 * math.sin(row * 2.3)
            sheet.note(at + row, self.first + turn, ladder[int(mark)], self.inst, self.vol * loud,
                       128 + (self.wide if turn else -self.wide))
            turn = (turn + 1) % self.count


class Beat(Layer):
    """Ütős minta, betűnként egy hang: {'n': ('nagydob', hangerő, hang)}"""
    def __init__(self, ch, kit, pattern, pan=128):
        super().__init__(ch, 1)
        self.kit, self.pattern, self.pan = kit, pattern.replace(" ", ""), pan

    def play(self, sheet, at, part, rows):
        for row in range(rows):
            mark = self.pattern[row % len(self.pattern)]
            if mark != ".":
                inst, vol, note = self.kit[mark]
                sheet.note(at + row, self.first, midi(note), inst, vol, self.pan)


class Root(Beat):
    """Hangolt üstdob: az akkord alaphangján szól. A minta számai az erő."""
    def __init__(self, ch, inst, vol, pattern, pan=128):
        super().__init__(ch, inst, pattern, pan)
        self.vol = vol

    def play(self, sheet, at, part, rows):
        for row in range(rows):
            mark = self.pattern[row % len(self.pattern)]
            if mark != ".":
                chord = [c for c in part["chords"] if c[0] <= row][-1]
                sheet.note(at + row, self.first, near(chord[2], 38), self.kit, int(mark) * 6 * self.vol, self.pan)


class Drone(Layer):
    def __init__(self, ch, inst, vol, note, pan=128):
        super().__init__(ch, 1)
        self.inst, self.vol, self.tone, self.pan = inst, vol, midi(note), pan

    def play(self, sheet, at, part, rows):
        sheet.note(at, self.first, self.tone, self.inst, self.vol, self.pan)
        sheet.off(at + rows - 1, self.first)


# --- A zenék -----------------------------------------------------------------

SONGS = {}


def song(name, title, bpm, parts, layers, day, night=None, bar=16, slow=.92):
    SONGS[name] = dict(title=title, bpm=bpm, parts=parts, layers=layers, day=day, night=night, bar=bar, slow=slow)


exec(open(os.path.join(ROOT, "tools", "zenek.py"), encoding="utf-8").read())


# --- XM fájl -----------------------------------------------------------------

def arrange(s, form):
    assert max(l.first + l.count for l in s["layers"].values()) <= CHANNELS
    sheet, at, cuts = Sheet(CHANNELS), 0, [0]
    sheet.intro = form[0][0] == "I"  # Csak egyszer szól, utána a mögötte lévő rész ismétlődik
    for name, letters in form:
        source = s["parts"][name]
        size = s["bar"]
        part = {"bar": size, "chords": chords(source["ch"], size)}
        rows = part["chords"][-1][0] + part["chords"][-1][1]
        for key, text in source.items():
            if key != "ch":
                part[key] = bars(text, size)
                assert part[key] == [] or part[key][-1][0] < rows
        taken = [c for l in letters for c in range(s["layers"][l].first, s["layers"][l].first + s["layers"][l].count)]
        assert len(taken) == len(set(taken)), f"{name} {letters}: két szólam egy csatornán"
        for letter in letters:
            s["layers"][letter].play(sheet, at, part, rows)
        # Ami a következő részben hallgat, az ne lógjon át
        at += rows
        cuts.append(at)
        for c in taken:
            sheet.off(at, c)
    # Ami a végén túllóg, az a kör elején hallgat el, különben örökre szólna
    start = len(chords(s["parts"]["I"]["ch"], s["bar"])) * s["bar"] if sheet.intro else 0
    for (row, c), cell in list(sheet.cells.items()):
        if row >= at and cell[0] == "off":
            sheet.off(start + row - at, c)
    return sheet, cuts


def patterns(sheet, cuts, tempo, first, numbers):
    """Részenként egy minta. Az első sor a tempó, az utolsó visszaugrik a kör elejére."""
    out, rows = [], cuts[-1]
    back = first + (sheet.intro and 1)
    for start, end in zip(cuts, cuts[1:]):
        data, pans = bytearray(), {}
        for row in range(start, end):
            for c in range(sheet.channels):
                note, inst, vol, pan = sheet.cells.get((row, c), (None,) * 4)
                effect = None
                if row == rows - 1 and c == 0:
                    effect = (0x0B, back)
                elif row == 0 and c == 0:
                    effect = (0x0F, tempo)
                elif pan is not None and pans.get(c) != pan:
                    effect = (0x08, max(1, min(255, int(pan))))
                    pans[c] = pan
                body, mask = bytearray(), 0x80
                if note == "off":
                    mask |= 1
                    body.append(97)
                elif note is not None:
                    mask |= 7
                    body += bytes((note - 11, numbers[inst], 0x10 + vol))
                if effect:
                    mask |= 0x18
                    body += bytes(effect)
                data.append(mask)
                data += body
        out.append((end - start, bytes(data)))
    return out


def instrument(name):
    zones = samples(name)
    _, envelope, fade = INSTRUMENTS[name]
    keymap = []
    for n in range(96):
        note = n + 12
        keymap.append(min(range(len(zones)), key=lambda z: abs(zones[z][0] - note)))
    points = envelope or []
    volume = b"".join(struct.pack("<HH", *(points[i] if i < len(points) else (0, 0))) for i in range(12))
    head = struct.pack("<I22sBH", 263, name.encode()[:22], 0, len(zones))
    head += struct.pack("<I", 40) + bytes(keymap) + volume + bytes(48)
    head += bytes((len(points), 0, max(0, len(points) - 1), 0, 0, 0, 0, 0, 3 if points else 0, 0, 0, 0, 0, 0))
    head += struct.pack("<H", fade) + bytes(22)
    head = head[:263].ljust(263, b"\0")
    heads, body = b"", b""
    for root, data, loop, tone in zones:
        # Az a hang, amelyen a minta eredeti sebességgel szól
        semis = 12 * math.log2(RATE / 8363) - 12 * math.log2(tone / hz(60))
        relative = round(semis)
        fine = max(-128, min(127, round((semis - relative) * 128)))
        size = len(data) * 2
        heads += struct.pack("<IIIBbBBbB22s", size, 0, size if loop is not None else 0, 64, fine,
                             0x10 | (1 if loop is not None else 0), 128, relative, 0, f"%c {name}".encode())
        last = 0
        words = []
        for x in data:
            value = round(x * 2047) * 16  # 12 bit: tömörebb, és a DS-en úgyis ennyi marad
            words.append((value - last) & 0xFFFF)
            last = value
        body += struct.pack(f"<{len(words)}H", *words)
    return head + heads + body


def main():
    # Minden zene egyetlen modulban van: így egy hangszer csak egyszer foglal helyet a
    # memóriában. A 0. rész csend, onnan ugrik a játék a kívánt zenére.
    numbers, order, starts = {}, [(64, bytes([0x80] * (64 * CHANNELS - CHANNELS) + [0x98, 0x0B, 0] + [0x80] * (CHANNELS - 1)))], {}
    for name, s in SONGS.items():
        starts[name] = []
        for form, tempo in ((s["day"], s["bpm"]), (s["night"], round(s["bpm"] * s["slow"]))):
            if not form:
                starts[name].append(0)
                continue
            for _, letters in form:
                for letter in letters:
                    layer = s["layers"][letter]
                    kit = getattr(layer, "kit", None)
                    for inst in ([v[0] for v in kit.values()] if isinstance(kit, dict) else [kit or layer.inst]):
                        numbers.setdefault(inst, len(numbers) + 1)
            sheet, cuts = arrange(s, form)
            starts[name].append(len(order))
            order += patterns(sheet, cuts, tempo, len(order), numbers)
            print(f"{name:12} {len(starts[name]) == 1 and 'nappal' or 'éjjel '} {cuts[-1] * 15 / tempo:4.0f} mp")
    assert len(order) < 200, "Betelt a modul, a következő zenének új kell"
    out = b"Extended Module: " + b"koboLdLand".ljust(20) + b"\x1a" + b"make_music.py".ljust(20) + struct.pack("<H", 0x104)
    out += struct.pack("<IHHHHHHHH", 276, len(order), 0, CHANNELS, len(order), len(numbers), 1, 6, 100)
    out += bytes(range(len(order))).ljust(256, b"\0")
    for count, data in order:
        out += struct.pack("<IBHH", 9, 0, count, len(data)) + data
    print(f"{len(order)} rész, {len(numbers)} hangszer, kotta {len(out) // 1024} KB")
    for n in numbers:
        out += instrument(n)
    with open(os.path.join(ROOT, "audio", "zene.xm"), "wb") as f:
        f.write(out)
    with open(os.path.join(ROOT, "source", "music_parts.def"), "w", encoding="utf-8") as f:
        f.write("// A tools/make_music.py írja: hányadik résznél kezdődik a nappali és az éjszakai változat.\n")
        for n, (day, night) in starts.items():
            f.write(f"PARTS({n.upper()}, {day}, {night})\n")


if __name__ == "__main__":
    main()
