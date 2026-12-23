# A zenék kottái. A tools/make_music.py olvassa be, a jelöléseket az magyarázza.
#
# song(fájlnév, cím, tempó, részek, szólamok, nappali felépítés, éjszakai felépítés)
# A részekben "ch" az akkordmenet, "mel" a dallam, "cnt" a második dallam. A
# felépítés minden sora egy rész, és a betűk, hogy mely szólamok szólnak benne.
# Az "I" rész bevezető: csak a legelső körben hallatszik. A szólamok első száma
# a csatorna. Legfeljebb tíz csatorna van, a többi a harci hangoké.

# --- Alsókorty: fenséges himnusz, tubával és kissé részeg harmonikával ----------
song("varos", "Alsokorty", 88, {
    "I": {"ch": "D | D | G | A", "mel": "r/16 | r/16 | r/16 | r/8 a4/4 c#5/4"},
    "A": {"ch": "D | A | Bm | G | D | G | Em | A",
          "mel": "d4/4 a4/6 g4/2 f#4/4 | e4/6 f#4/2 a4/8 | b4/4 d5/6 c#5/2 b4/4 | a4/4 g4/4 b4/8 |"
                 "a4/4 d5/6 e5/2 f#5/4 | g5/6 f#5/2 d5/4 b4/4 | e5/6 d5/2 b4/4 g4/4 | a4/12 r/4",
          "cnt": "r/8 d5/8 | c#5/8 e5/8 | f#5/8 d5/8 | b4/8 d5/8 | f#5/8 a5/8 | b5/8 g5/8 | g5/8 e5/8 | e5/4 d5/4 c#5/8"},
    "B": {"ch": "D | A | Bm | G | D | G | A | D",
          "mel": "d4/4 a4/6 g4/2 f#4/4 | e4/6 f#4/2 a4/8 | b4/4 d5/6 c#5/2 b4/4 | a4/4 g4/4 d5/8 |"
                 "f#5/4 a5/6 g5/2 f#5/4 | g5/6 f#5/2 e5/4 d5/4 | c#5/6 d5/2 e5/8 | d5/12 r/4",
          "cnt": "f#5/8 d5/8 | c#5/8 e5/8 | d5/8 f#5/8 | g5/8 b4/8 | a5/8 d5/8 | b5/8 g5/8 | e5/8 c#5/8 | f#5/12 r/4"},
    "K": {"ch": "G | D | G | A | Bm | F#m | G | A",
          "mel": "b4/3 d5/1 b4/2 g4/2 a4/4 b4/4 | a4/3 f#4/1 d4/2 f#4/2 a4/8 | b4/3 d5/1 g5/2 f#5/2 e5/4 d5/4 | c#5/6 b4/2 a4/8 |"
                 "d5/3 c#5/1 b4/2 c#5/2 d5/4 f#5/4 | c#5/3 b4/1 a4/2 c#5/2 f#5/8 | g5/4 f#5/2 e5/2 d5/4 b4/4 | c#5/4 d5/2 e5/2 a4/8"},
    "C": {"ch": "Bm | G | D | A | Bm | G | Em | A",
          "mel": "f#5/8 d5/4 f#5/4 | g5/12 f#5/2 e5/2 | f#5/8 a4/4 d5/4 | e5/12 r/4 | f#5/8 b5/4 a5/4 | g5/8 d5/8 | e5/4 f#5/4 g5/4 b5/4 | a5/12 r/4",
          "cnt": "d4/8 b3/8 | b3/12 d4/4 | a3/8 d4/8 | c#4/12 r/4 | b3/8 d4/8 | d4/8 g4/8 | g4/8 e4/8 | e4/12 r/4"},
}, {
    "h": Line(0, "kurt", 50, 116, echo=.3, delay=2), "t": Line(0, "trombita", 44, 116, echo=.3, delay=2),
    "a": Line(0, "harmonika", 34, 96, echo=.25, delay=3), "k": Line(0, "korus", 44, 128, echo=.35, delay=2),
    "f": Line(0, "fuvola", 34, 110, echo=.4, delay=3), "l": Line(0, "lant", 44, 110, echo=.35, delay=3),
    "p": Pad(2, "vonos", 25), "o": Pad(2, "korushuu", 20),
    "c": Line(5, "vonos", 26, 176, "cnt"), "e": Line(5, "kurt", 34, 176, "cnt"), "x": Arp(5, "harfa", 22, "0.1.2.3.4.3.2.1.", 50, 1, 0),
    "b": Bass(6, "tuba", 44, "R...5...8...5..."), "u": Bass(6, "tuba", 46, "R.x.5.x.R.x.5.x."), "d": Bass(6, "vonosmely", 34, "R.......5......."),
    "m": Beat(7, {"s": ("pergo", 20, "c4"), "g": ("pergo", 9, "c4")}, "s..gs.s.s..gs.gg", 150),
    "j": Beat(7, {"c": ("csorgo", 16, "c4"), "b": ("bogre", 22, "e6")}, "..c...c...c...cb", 170),
    "i": Root(8, "ust", 1, "6.......3.....45"), "n": Beat(9, {"c": ("cintanyer", 26, "c4"), "g": ("nagydob", 40, "c4")}, "g" + "." * 31 + "g" + "." * 87 + "c......."),
}, [("I", "pibm"), ("A", "hpbmi"), ("B", "tpcbmin"), ("K", "apuj"), ("A", "hpebmin"), ("C", "kpedin"), ("K", "apxuj"), ("B", "tpcbmin")],
   [("A", "lod"), ("B", "loxd"), ("C", "foxd"), ("B", "fod"), ("K", "lod"), ("B", "loxd")])

# --- Kocsma: a harmonika itt végre otthon van -----------------------------------
song("kocsma", "Reszeg Vakond", 116, {
    "A": {"ch": "G | G | C | G | D | D | C | D,G",
          "mel": "g4/2 b4/2 d5/2 b4/2 g5/4 d5/4 | e5/2 d5/2 b4/2 g4/2 a4/2 b4/2 g4/4 | c5/2 e5/2 g5/2 e5/2 c5/4 e5/4 | d5/2 b4/2 g4/2 b4/2 d5/8 |"
                 "f#5/3 e5/1 d5/2 c5/2 a4/4 d5/4 | c5/2 a4/2 f#4/2 a4/2 d4/8 | e4/2 g4/2 c5/2 e5/2 d5/4 c5/4 | b4/2 a4/2 f#4/2 a4/2 g4/8"},
    "B": {"ch": "Em | Bm | C | G | Am | Em | D | D",
          "mel": "e5/3 d5/1 b4/2 e5/2 g5/4 e5/4 | f#5/3 d5/1 b4/2 d5/2 f#5/8 | e5/2 c5/2 g4/2 c5/2 e5/4 g5/4 | d5/2 b4/2 g4/2 b4/2 d5/8 |"
                 "c5/3 b4/1 a4/2 c5/2 e5/4 a5/4 | g5/2 f#5/2 e5/2 d5/2 b4/8 | a4/2 b4/2 c5/2 d5/2 e5/2 f#5/2 g5/2 e5/2 | f#5/4 d5/4 d5/8"},
    "C": {"ch": "C | G | D | G | C | G | A | D",
          "mel": "e5/4 c5/2 e5/2 g5/8 | d5/4 b4/2 d5/2 g5/8 | f#5/2 e5/2 d5/2 c5/2 a4/4 f#4/4 | g4/4 b4/4 d5/8 |"
                 "e5/4 g5/2 e5/2 c5/8 | b4/4 d5/2 b4/2 g4/8 | c#5/2 e5/2 a5/2 g5/2 e5/4 c#5/4 | d5/12 r/4"},
}, {
    "a": Line(0, "harmonika", 38, 104, echo=.25, delay=2), "l": Line(0, "lant", 42, 104, echo=.3, delay=3),
    "f": Line(0, "fuvola", 34, 100, echo=.3, delay=2), "v": Line(2, "lant", 30, 190),
    "c": Arp(3, "lant", 24, "..13..24..13..24", 55), "p": Pad(5, "vonos", 13),
    "u": Bass(8, "tuba", 44, "R.x.5.x.R.x.5.x."), "h": Bass(8, "bogo", 50, "R.....5.R...5..."),
    "b": Beat(9, {"b": ("bogre", 26, "e6"), "k": ("kezidob", 28, "c4"), "c": ("csorgo", 14, "c4")}, "k.c.b.c.k.k.b.cc", 160),
}, [("A", "acu"), ("A", "avcub"), ("B", "fcpub"), ("A", "avcub"), ("C", "lch"), ("C", "lphb"), ("B", "avcub"), ("A", "avcub")],
   [("A", "lch"), ("C", "fch"), ("B", "lph"), ("A", "fcp"), ("C", "lch"), ("B", "fph"), ("A", "ach")])

# --- Zöldhon: napos dombok, fuvola és hárfa -------------------------------------
song("zoldhon", "Zoldhon", 72, {
    "I": {"ch": "G | C | G | D"},
    "A": {"ch": "G | D | Em | C | G | C | Am | D",
          "mel": "r/4 d5/4 g5/6 f#5/2 | e5/4 d5/12 | r/4 b4/4 e5/6 d5/2 | c5/4 g4/12 | r/4 b4/4 d5/6 e5/2 | g5/4 e5/12 | c5/4 b4/4 a4/4 c5/4 | b4/2 a4/14"},
    "B": {"ch": "Em | Bm | C | G | Am | Em | C | D",
          "mel": "b4/8 g4/4 b4/4 | d5/6 c5/2 b4/8 | e5/8 d5/4 c5/4 | b4/12 r/4 | c5/4 e5/4 a5/8 | g5/6 f#5/2 e5/8 | e5/4 d5/4 c5/4 e5/4 | d5/16"},
    "C": {"ch": "C | G | D | Em | C | G | Am | D",
          "mel": "g5/16 | r/8 d5/8 | f#5/16 | r/8 e5/4 b4/4 | c5/12 d5/4 | b4/16 | c5/8 e5/8 | d5/12 r/4"},
}, {
    "f": Line(0, "fuvola", 38, 112, echo=.4), "o": Line(0, "oboa", 30, 112, echo=.4), "v": Line(0, "vonos", 34, 128, echo=.4),
    "p": Pad(2, "vonos", 20), "w": Pad(2, "lebeges", 26),
    "h": Arp(5, "harfa", 30, "0.2.3.4.5.4.3.2.", 43), "s": Arp(5, "harfa", 24, "0...3...4...2...", 43),
    "b": Bass(7, "vonosmely", 26, "R..............."), "k": Line(8, "kurt", 20, 170, shift=-12),
}, [("I", "ph"), ("A", "fph"), ("B", "ophb"), ("C", "vwsb"), ("A", "fphbk"), ("B", "vphbk")],
   [("A", "ws"), ("C", "fws"), ("B", "ows"), ("C", "vw"), ("A", "fws")])

# --- Hamuföld: a munkakedv földje, üllő és mély kürt ----------------------------
song("hamufold", "Hamufold", 76, {
    "I": {"ch": "Am | Am | Bb | Am"},
    "A": {"ch": "Am | Am | Bb | Am | Gm | Dm | Bb | Am",
          "mel": "a3/8 c4/4 e4/4 | d4/6 c4/2 a3/8 | bb3/8 d4/4 f4/4 | e4/12 r/4 | g4/6 f4/2 d4/4 bb3/4 | a3/8 f4/4 d4/4 | d4/6 c4/2 bb3/4 d4/4 | a3/12 r/4"},
    "B": {"ch": "Dm | Am | Bb | F | Dm | Am | Bb | Am",
          "mel": "a4/10 bb4/2 a4/4 | e4/12 r/4 | f4/6 g4/2 a4/4 bb4/4 | c5/8 a4/8 | d5/8 c5/4 a4/4 | c5/6 bb4/2 a4/8 | bb4/4 a4/4 f4/4 g4/4 | a4/16"},
}, {
    "k": Line(0, "kurt", 42, 118, echo=.35), "d": Line(0, "duduk", 32, 118, echo=.4), "m": Line(2, "vonosmely", 26, 170),
    "p": Pad(3, "vonos", 18, 56), "w": Pad(3, "lebeges", 22, 56),
    "b": Bass(6, "vonosmely", 32, "R..R..R...R.5..."), "l": Bass(6, "vonosmely", 28, "R..............."),
    "g": Beat(7, {"n": ("nagydob", 36, "c4"), "k": ("kezidob", 18, "g3")}, "n.....k.n...k.k."),
    "u": Beat(8, {"u": ("ullo", 15, "c6"), "v": ("ullo", 8, "e6")}, "....u.......u.v." * 1, 190),
    "a": Arp(9, "oud", 26, "0.....2.....1...", 45, 1, 0),
}, [("I", "lg"), ("A", "kpbgu"), ("B", "dwlga"), ("A", "kmpbgu"), ("B", "dpbgua"), ("A", "kwla")],
   [("B", "dwl"), ("A", "dwla"), ("B", "kwl"), ("A", "wla"), ("B", "dwla")])

# --- Fagyperem: hó, celeszta és távoli kórus ------------------------------------
song("fagyperem", "Fagyperem", 66, {
    "I": {"ch": "Em | C | Em | C"},
    "A": {"ch": "Em | C | G | D | Em | C | Am | B",
          "mel": "b5/6 a5/2 g5/8 | e5/12 g5/4 | d5/6 e5/2 g5/8 | a5/12 r/4 | b5/6 d6/2 b5/8 | g5/8 e5/8 | c5/4 e5/4 a5/8 | f#5/12 r/4"},
    "B": {"ch": "C | D | Bm | Em | C | D | G | B",
          "mel": "e5/8 g5/8 | f#5/12 e5/4 | d5/8 f#5/8 | e5/12 r/4 | g5/8 e5/8 | a5/8 f#5/8 | b5/8 g5/4 d5/4 | d#5/12 r/4"},
}, {
    "c": Line(0, "csengo", 34, 112, echo=.45, delay=6), "v": Line(0, "vonos", 32, 128, echo=.4), "f": Line(0, "fuvola", 30, 120, echo=.45),
    "o": Pad(2, "korushuu", 26), "p": Pad(2, "vonos", 18),
    "h": Arp(5, "harfa", 22, "0..2..4..3..5...", 52), "x": Arp(5, "csengo", 11, "4.....5.....3...", 64),
    "b": Bass(7, "vonosmely", 26, "R..............."), "s": Beat(8, {"s": ("szel", 22, "c4")}, "s" + "." * 63, 90),
}, [("I", "os"), ("A", "cohs"), ("B", "vpxb"), ("A", "cphbs"), ("B", "fohb"), ("A", "voxbs")],
   [("A", "cos"), ("B", "fox"), ("A", "ohs"), ("B", "co"), ("A", "fohs")])

# --- Éjerdő: zenedoboz a sötétben, baglyokkal -----------------------------------
song("ejerdo", "Ejerdo", 60, {
    "I": {"ch": "Dm | Dm | Gm | A"},
    "A": {"ch": "Dm | Bb | Gm | A | Dm | Eb | Gm | A",
          "mel": "r/4 d4/4 f4/4 a4/4 | bb4/12 a4/4 | g4/6 f4/2 d4/8 | c#4/12 r/4 | r/4 a4/4 d5/6 c5/2 | bb4/8 g4/8 | g4/4 bb4/4 a4/4 g4/4 | a4/12 r/4"},
    "B": {"ch": "Gm | Dm | Eb | A | Gm | Bb | Eb | A",
          "mel": "d6/2 r/2 bb5/2 r/2 g5/8 | f5/2 r/2 a5/2 r/2 d6/8 | eb6/4 d6/4 bb5/8 | a5/12 c#6/4 | d6/4 bb5/4 g5/8 | f5/4 bb5/4 d6/8 | eb6/6 d6/2 bb5/4 g5/4 | a5/16"},
}, {
    "k": Line(0, "klarinet", 34, 116, echo=.4), "d": Line(0, "doboz", 32, 140, echo=.5, delay=5), "m": Line(0, "vonosmely", 34, 116, shift=-12, echo=.35),
    "o": Pad(2, "korushuu", 24, 55), "p": Pad(2, "vonos", 16, 55),
    "b": Bass(5, "vonosmely", 28, "R..............."), "h": Arp(6, "harfa", 18, "0.....1.....2...", 45),
    "u": Beat(8, {"u": ("bagoly", 13, "g4"), "v": ("bagoly", 10, "f4")}, "." * 20 + "u.v" + "." * 73 + "u..v" + "." * 28, 200),
    "s": Beat(9, {"s": ("szel", 18, "c4")}, "." * 32 + "s" + "." * 63, 80),
}, [("I", "obs"), ("A", "kobus"), ("B", "dphb"), ("A", "mohbu"), ("B", "dobs"), ("A", "kphbu")],
   [("B", "dos"), ("A", "mous"), ("B", "dobu"), ("A", "ohu"), ("B", "kos")])

# --- Lángtorok: vulkán, nagydobok és mély rezek ---------------------------------
song("langtorok", "Langtorok", 80, {
    "I": {"ch": "Cm | Db | Cm | Cm"},
    "A": {"ch": "Cm | Db | Cm | Bbm | Cm | Ab | Db | Cm",
          "mel": "c4/12 db4/2 c4/2 | ab3/8 f3/4 ab3/4 | g3/12 r/4 | bb3/6 c4/2 db4/8 | c4/4 eb4/4 g4/8 | eb4/6 db4/2 c4/8 | db4/6 c4/2 ab3/4 f3/4 | g3/12 r/4"},
    "B": {"ch": "Fm | Cm | Db | G | Fm | Ab | Db | G",
          "mel": "ab4/8 c5/8 | g4/12 r/4 | f4/8 ab4/8 | g4/8 b4/8 | c5/8 ab4/8 | eb5/12 c5/4 | db5/8 f4/8 | g4/12 r/4"},
}, {
    "k": Line(0, "kurt", 48, 118, echo=.3), "c": Line(0, "korus", 40, 128, echo=.35), "v": Line(0, "vonos", 36, 118, echo=.35),
    "p": Pad(2, "vonos", 18, 55), "o": Pad(2, "korushuu", 22, 55),
    "b": Bass(5, "tuba", 34, "R.....R...R.x..."), "l": Bass(5, "vonosmely", 30, "R..............."),
    "q": Bass(6, "vonosmely", 22, "R.RRR.R.R.RRR.5.", 48, 90),
    "g": Beat(7, {"n": ("nagydob", 46, "c4"), "m": ("nagydob", 26, "f4")}, "n..m..n...m.n.mm"),
    "h": Beat(7, {"n": ("nagydob", 34, "c4")}, "n......." * 2 + "n...n..." * 2),
    "z": Beat(8, {"g": ("gong", 26, "f2"), "s": ("szel", 24, "c4")}, "g" + "." * 47 + "s" + "." * 79, 160),
}, [("I", "lhz"), ("A", "kobgz"), ("B", "cphl"), ("A", "kpqbg"), ("B", "voqgl"), ("A", "kpbgz")],
   [("A", "olz"), ("B", "colh"), ("A", "kolz"), ("B", "ol"), ("A", "volh")])

# --- Feketejég: a befagyott flotta keringője ------------------------------------
song("feketejeg", "Feketejeg", 72, {
    "I": {"ch": "Gm | Gm | Eb | D"},
    "A": {"ch": "Gm | Gm | Eb | D | Gm | Cm | D | Gm",
          "mel": "d5/8 bb4/4 | a4/4 g4/8 | g4/4 bb4/4 eb5/4 | d5/12 | d5/8 g5/4 | eb5/4 c5/8 | a4/4 c5/4 f#4/4 | g4/12"},
    "B": {"ch": "Eb | Bb | Cm | Gm | Eb | F | D | D",
          "mel": "g4/8 bb4/4 | f4/12 | eb4/4 g4/4 c5/4 | bb4/8 a4/2 g4/2 | bb4/8 eb5/4 | c5/4 a4/4 f4/4 | f#4/12 | a4/8 r/4"},
}, {
    "u": Line(0, "uveg", 34, 124, echo=.45, delay=4), "v": Line(0, "vonos", 32, 118, echo=.4), "k": Line(0, "klarinet", 32, 118, echo=.4),
    "o": Pad(2, "korushuu", 24, 57), "p": Pad(2, "vonos", 16, 57),
    "h": Arp(5, "harfa", 24, "0...3...4...", 43), "x": Arp(5, "csengo", 11, "3...4...5...", 60),
    "b": Bass(7, "vonosmely", 28, "R..........."), "s": Beat(8, {"s": ("szel", 26, "c4")}, "s" + "." * 47, 100),
}, [("I", "obs"), ("A", "uohs"), ("B", "vphb"), ("A", "kpxbs"), ("B", "vohb"), ("A", "uphbs"), ("B", "koxb")],
   [("A", "uos"), ("B", "kos"), ("A", "uoxs"), ("B", "oxs"), ("A", "kos"), ("B", "uox")], bar=12)

# --- Túlfüst: ahová minden füst felszáll ----------------------------------------
song("tulfust", "Tulfust", 64, {
    "I": {"ch": "F | G | F | G"},
    "A": {"ch": "F | G | F | Em | F | G | Am | G",
          "mel": "c5/6 e5/2 b5/8 | a5/8 g5/8 | e5/8 c5/8 | b4/12 r/4 | c5/6 e5/2 a5/8 | b5/8 g5/4 d5/4 | e5/16 | d5/12 r/4"},
    "B": {"ch": "Dm | Em | F | C | Dm | Em | F | G",
          "mel": "a5/8 f5/8 | g5/8 b4/8 | c5/8 a5/4 g5/4 | e5/16 | f5/8 a5/8 | g5/8 e5/8 | c6/8 b5/4 a5/4 | g5/12 r/4"},
}, {
    "u": Line(0, "uveg", 34, 120, echo=.5, delay=6), "f": Line(0, "fuvola", 32, 116, echo=.5, delay=5), "k": Line(0, "kalimba", 40, 116, echo=.5, delay=3),
    "w": Pad(2, "lebeges", 30, 60, wide=80), "o": Pad(2, "korushuu", 22, 60, wide=80),
    "a": Arp(5, "kalimba", 20, "0...2..3..5..4..", 53, wide=70), "h": Arp(5, "harfa", 20, "0.1.2.4.........", 53, wide=70),
    "b": Bass(7, "vonosmely", 22, "R..............."), "s": Beat(8, {"s": ("szel", 18, "c4")}, "." * 16 + "s" + "." * 47, 60),
}, [("I", "was"), ("A", "uwas"), ("B", "fohb"), ("A", "kwhbs"), ("B", "uoab"), ("A", "fwas")],
   [("A", "uws"), ("B", "kws"), ("A", "ohs"), ("B", "uws"), ("A", "fos")])

# --- Hamutál: kialudt világ, duduk a parázs fölött ------------------------------
song("hamutal", "Hamutal", 62, {
    "I": {"ch": "Em | Em | F | Em"},
    "A": {"ch": "Em | F | Em | Dm | Em | F | G | Em",
          "mel": "e4/12 f4/2 e4/2 | c4/12 r/4 | b3/4 e4/4 g4/8 | f4/6 e4/2 d4/8 | e4/8 b4/8 | a4/6 g4/2 f4/8 | g4/4 f4/4 d4/8 | e4/16"},
    "B": {"ch": "Am | Em | F | Em | Am | G | F | Em",
          "mel": "c5/8 b4/4 a4/4 | b4/12 r/4 | a4/6 g4/2 f4/8 | e4/16 | c5/8 e5/8 | d5/6 c5/2 b4/8 | a4/4 c5/4 b4/4 f4/4 | e4/16"},
}, {
    "d": Line(0, "duduk", 36, 118, echo=.4, delay=4), "m": Line(0, "vonosmely", 36, 118, shift=-12, echo=.35), "c": Line(0, "korus", 30, 128, echo=.4),
    "o": Pad(2, "korushuu", 22, 52), "w": Pad(2, "lebeges", 24, 52),
    "e": Drone(5, "vonosmely", 26, "e2"), "b": Bass(5, "vonosmely", 28, "R..............."),
    "g": Beat(6, {"n": ("nagydob", 30, "a3"), "k": ("kezidob", 14, "e3")}, "n.........k.k..." + "n..............."),
    "a": Arp(7, "oud", 20, "0.........2.....", 40, 1, 0),
    "s": Beat(8, {"s": ("szel", 26, "c4"), "g": ("gong", 12, "f2")}, "s" + "." * 63 + "g" + "." * 63, 90),
}, [("I", "oes"), ("A", "doegs"), ("B", "mwba"), ("A", "dwgabs"), ("B", "cobg"), ("A", "doeas")],
   [("A", "wes"), ("B", "dwbs"), ("A", "mos"), ("B", "wbs"), ("A", "doe")])

# --- Aranyerdő: örök ősz, hárfa és oboa -----------------------------------------
song("aranyerdo", "Aranyerdo", 70, {
    "I": {"ch": "Am | F | Am | F"},
    "A": {"ch": "Am | F | C | G | Am | F | Dm | E",
          "mel": "e5/8 c5/4 a4/4 | c5/12 a4/4 | g4/4 c5/4 e5/8 | d5/12 r/4 | e5/6 f5/2 e5/4 c5/4 | a5/8 f5/8 | f5/4 e5/4 d5/4 a4/4 | b4/12 r/4"},
    "B": {"ch": "F | G | C | Am | F | G | Em | Am",
          "mel": "a4/4 c5/4 f5/8 | g5/6 f5/2 d5/8 | e5/8 g5/8 | c5/12 r/4 | a5/6 g5/2 f5/8 | d5/4 g5/4 b5/8 | b5/4 g5/4 e5/8 | a5/12 r/4"},
}, {
    "o": Line(0, "oboa", 32, 114, echo=.4), "v": Line(0, "vonos", 34, 128, echo=.4), "f": Line(0, "fuvola", 32, 114, echo=.45),
    "p": Pad(2, "vonos", 18), "k": Pad(2, "korushuu", 23),
    "h": Arp(5, "harfa", 30, "0.1.2.3.4.3.2.1.", 45), "s": Arp(5, "harfa", 24, "0.....3.....4...", 45),
    "b": Bass(7, "vonosmely", 26, "R..............."), "x": Arp(8, "csengo", 9, "......5.........", 64, 1, 0),
}, [("I", "kh"), ("A", "okh"), ("B", "vphb"), ("A", "fkhbx"), ("B", "oksb"), ("A", "vphbx")],
   [("A", "ks"), ("B", "fks"), ("A", "okx"), ("B", "ks"), ("A", "fksx")])

# --- Szomjas-sivatag: nád, oud és kézidob ---------------------------------------
song("sivatag", "Szomjas-sivatag", 84, {
    "I": {"ch": "D | D | Eb | D"},
    "A": {"ch": "D | D | Eb | D | Gm | Cm | Eb | D",
          "mel": "a4/6 bb4/1 a4/1 g4/4 f#4/4 | g4/2 f#4/2 eb4/4 d4/8 | eb4/4 g4/4 bb4/8 | a4/12 r/4 |"
                 "d5/6 c5/1 bb4/1 a4/4 g4/4 | c5/4 bb4/2 a4/2 g4/8 | g4/2 f#4/2 eb4/4 g4/4 f#4/2 eb4/2 | d4/12 r/4"},
    "B": {"ch": "Gm | Gm | D | D | Cm | Gm | Eb | D",
          "mel": "bb4/4 a4/2 g4/2 d5/8 | c5/2 bb4/2 a4/2 bb4/2 g4/8 | f#4/4 a4/4 d5/8 | eb5/2 d5/2 c5/2 bb4/2 a4/8 |"
                 "c5/6 d5/2 eb5/8 | d5/6 c5/2 bb4/8 | bb4/2 a4/2 g4/4 eb4/8 | d4/12 r/4"},
}, {
    "d": Line(0, "duduk", 38, 114, echo=.4), "f": Line(0, "fuvola", 32, 114, echo=.4), "o": Line(0, "oud", 40, 114, echo=.35), "v": Line(0, "vonos", 32, 128, echo=.35),
    "w": Pad(2, "lebeges", 22, 55), "p": Pad(2, "vonos", 15, 55),
    "e": Drone(5, "vonosmely", 24, "d2"), "b": Bass(5, "bogo", 48, "R.....R...5....."),
    "k": Beat(6, {"d": ("kezidob", 34, "c4"), "t": ("kezidobmagas", 20, "c4"), "g": ("kezidobmagas", 9, "c4")}, "d..t.gd.d..tg.tg", 140),
    "h": Beat(6, {"d": ("kezidob", 24, "c4"), "t": ("kezidobmagas", 12, "c4")}, "d.....t.d...t...", 140),
    "a": Arp(7, "oud", 24, "0.0.2.0.1.0.2.1.", 50, 1, 0), "c": Beat(8, {"c": ("csorgo", 12, "c4")}, "..c...c...c.c.c.", 180),
}, [("I", "eh"), ("A", "dweh"), ("B", "opbkc"), ("A", "dpbkac"), ("B", "vwbka"), ("A", "fweka"), ("B", "dpbkac")],
   [("A", "dwe"), ("B", "oweh"), ("A", "fwe"), ("B", "weh"), ("A", "dwe"), ("B", "fweh")])

# --- Pöfetegdzsungel: marimba, fadob, nádsíp ------------------------------------
song("dzsungel", "Pofetegdzsungel", 92, {
    "I": {"ch": "Em | Em | G | A"},
    "A": {"ch": "Em | Em | G | A | Em | Em | D | Em",
          "mel": "r/4 e5/2 g5/2 b5/8 | a5/2 g5/2 e5/12 | r/4 d5/2 e5/2 g5/8 | e5/12 r/4 | r/4 b4/2 d5/2 e5/8 | g5/2 a5/2 b5/4 g5/8 | f#5/4 e5/4 d5/8 | e5/12 r/4"},
    "B": {"ch": "C | D | Em | Em | C | D | G | Bm",
          "mel": "g5/4 e5/4 c5/8 | f#5/4 d5/4 a4/8 | b4/4 e5/4 g5/8 | r/16 | e5/4 g5/4 c6/8 | a5/4 f#5/4 d5/8 | b5/6 a5/2 g5/8 | f#5/12 r/4"},
}, {
    "f": Line(0, "fuvola", 36, 114, echo=.45), "k": Line(0, "kalimba", 38, 114, echo=.4), "v": Line(0, "vonos", 30, 128, echo=.4),
    "w": Pad(2, "lebeges", 24), "p": Pad(2, "vonos", 14),
    "m": Arp(5, "marimba", 26, "0.3.2.3.4.3.2.3.", 47, wide=56), "n": Arp(5, "marimba", 26, "0..3..2...4..2..", 47, wide=56),
    "b": Bass(7, "bogo", 48, "R.....5...R....."),
    "d": Beat(8, {"d": ("kezidob", 30, "a3"), "f": ("fadob", 20, "c4"), "g": ("fadob", 13, "f4")}, "d..f..g.d.f...gf", 150),
    "h": Beat(8, {"f": ("fadob", 16, "c4"), "g": ("fadob", 10, "g4")}, "f.....g...f.....", 150),
    "c": Beat(9, {"c": ("csorgo", 11, "c4"), "p": ("csepp", 12, "g6")}, "c.c.c.c.c.c.c.c." * 3 + "c.c.c.c.c.c.p.c.", 90),
}, [("I", "nh"), ("A", "fwmd"), ("B", "vpnbdc"), ("A", "kwmbdc"), ("B", "fpmbdc"), ("A", "fwnbh"), ("B", "kpmbdc")],
   [("A", "wnh"), ("B", "kwn"), ("A", "fwnh"), ("B", "wn"), ("A", "kwh"), ("B", "fwn")])

# --- Alvilág: csepegő gombabarlangok --------------------------------------------
song("alvilag", "Alvilag", 58, {
    "I": {"ch": "Cm | Ab | Cm | Gm"},
    "A": {"ch": "Cm | Ab | Cm | Gm | Fm | Cm | Ab | G",
          "mel": "g5/16 | r/8 eb5/4 c5/4 | d5/4 eb5/12 | r/4 bb4/12 | ab4/8 c5/8 | g4/12 r/4 | c5/4 eb5/4 ab5/8 | g5/12 r/4"},
    "B": {"ch": "Fm | Bb | Eb | Ab | Fm | Cm | Db | G",
          "mel": "c5/8 ab4/8 | d5/12 bb4/4 | g4/8 bb4/8 | c5/16 | ab5/8 f5/8 | eb5/12 r/4 | f5/8 db5/8 | b4/12 r/4"},
}, {
    "c": Line(0, "csengo", 30, 118, echo=.5, delay=6), "u": Line(0, "uveg", 30, 118, echo=.5, delay=5), "k": Line(0, "klarinet", 28, 118, echo=.45, delay=4),
    "w": Pad(2, "lebeges", 28, 53, wide=70), "o": Pad(2, "korushuu", 24, 53, wide=70),
    "b": Bass(5, "vonosmely", 28, "R..............."), "a": Arp(6, "kalimba", 17, "0.....3...2.....", 48),
    "p": Beat(8, {"p": ("csepp", 18, "g6"), "q": ("csepp", 11, "d6")}, "......p.........q.....p.......q." + "...q............p..............." , 190),
    "g": Beat(9, {"g": ("gong", 14, "f2"), "n": ("nagydob", 18, "f3")}, "g" + "." * 63 + "n" + "." * 63),
}, [("I", "wpg"), ("A", "cwbp"), ("B", "uoab"), ("A", "kwabpg"), ("B", "cobp"), ("A", "uwabp")])

# --- Tengerfenék: hárfahullámok és egy magányos bálna ---------------------------
song("tengerfenek", "Tengerfenek", 58, {
    "I": {"ch": "Bb | C | Bb | C"},
    "A": {"ch": "Bb | C | Bb | Am | Gm | F | Eb | F",
          "mel": "d5/12 e5/4 | g5/16 | f5/8 d5/8 | c5/16 | bb4/8 d5/8 | a5/12 g5/4 | g5/8 bb4/8 | c5/16"},
    "B": {"ch": "Eb | F | Dm | Gm | Eb | F | Bb | F",
          "mel": "g5/8 f5/8 | a5/12 c5/4 | d5/8 f5/8 | bb4/16 | eb5/8 g5/8 | f5/8 c6/8 | bb5/8 f5/4 d5/4 | c5/12 r/4"},
}, {
    "u": Line(0, "uveg", 32, 118, echo=.5, delay=5), "f": Line(0, "fuvola", 28, 118, echo=.5, delay=6), "v": Line(0, "vonos", 28, 128, echo=.45, delay=4),
    "w": Pad(2, "lebeges", 30, 58, wide=80), "o": Pad(2, "korushuu", 22, 58, wide=80),
    "h": Arp(5, "harfa", 24, "0.1.2.3.4.5.4.3.", 46, wide=70), "s": Arp(5, "harfa", 20, "0.1.2.4.........", 46, wide=70),
    "b": Bass(7, "vonosmely", 24, "R..............."),
    "z": Beat(8, {"h": ("hullam", 26, "c4")}, "h" + "." * 63, 80),
    "q": Beat(9, {"b": ("balna", 20, "c4"), "c": ("balna", 13, "f4")}, "." * 40 + "b" + "." * 55 + "c" + "." * 31, 190),
}, [("I", "wzs"), ("A", "uwhz"), ("B", "fosbq"), ("A", "vwhbz"), ("B", "uohbq"), ("A", "fwszq")])

# --- Csarnokok és kazamaták -----------------------------------------------------
song("csarnok", "Csarnokok", 72, {
    "I": {"ch": "Em | Em | C | B"},
    "A": {"ch": "Em | Em | C | B | Em | G | Am | B",
          "mel": "e4/12 f#4/2 g4/2 | b4/12 a4/4 | g4/8 e4/8 | d#4/12 r/4 | b4/8 e5/8 | d5/6 b4/2 g4/8 | c5/4 b4/4 a4/4 c5/4 | b4/12 r/4"},
    "B": {"ch": "Am | Em | F | B | Am | C | F | B",
          "mel": "c5/8 a4/8 | b4/12 g4/4 | a4/8 c5/8 | b4/8 d#5/8 | e5/8 c5/8 | g5/12 e5/4 | f5/8 a4/8 | b4/12 r/4"},
}, {
    "k": Line(0, "korus", 36, 128, echo=.4), "h": Line(0, "kurt", 40, 118, echo=.35), "v": Line(0, "vonos", 32, 118, echo=.4),
    "o": Pad(2, "korushuu", 23, 55), "p": Pad(2, "vonos", 16, 55),
    "q": Bass(5, "vonosmely", 26, "R...R.R.R...5...", 40, 100), "l": Bass(5, "vonosmely", 28, "R..............."),
    "g": Beat(6, {"n": ("nagydob", 38, "c4"), "m": ("nagydob", 20, "f4")}, "n.....m.n......."), "u": Root(7, "ust", 1, "4...............3.....2.2......."),
    "z": Beat(8, {"g": ("gong", 18, "f2"), "p": ("csepp", 14, "g6")}, "g" + "." * 29 + "p" + "." * 40 + "p" + "." * 56, 180),
}, [("I", "lgz"), ("A", "koqgz"), ("B", "vplu"), ("A", "hpqgu"), ("B", "kolgz"), ("A", "vpqgu")])

# --- Főellenség: csatazene ------------------------------------------------------
song("foellenseg", "Foellenseg", 144, {
    "I": {"ch": "Dm | Dm | Bb | A"},
    "A": {"ch": "Dm | Dm | Bb | C | Dm | Gm | Bb | A",
          "mel": "d5/4 a4/4 f5/6 e5/2 | d5/8 a4/8 | bb4/4 d5/4 f5/6 d5/2 | e5/12 r/4 | f5/4 e5/4 d5/4 a5/4 | g5/6 f5/2 d5/8 | d5/4 c5/4 bb4/4 d5/4 | c#5/12 r/4"},
    "B": {"ch": "Gm | Dm | Eb | Bb | Gm | Dm | Eb | A",
          "mel": "bb5/8 g5/4 d5/4 | a5/8 f5/8 | g5/6 f5/2 eb5/4 bb4/4 | d5/16 | g5/4 a5/4 bb5/8 | a5/4 f5/4 d5/8 | eb5/4 f5/4 g5/4 bb5/4 | a5/16"},
    "C": {"ch": "Dm | C | Bb | A | Dm | C | Bb | A",
          "mel": "d4/16 | e4/16 | f4/8 d4/8 | e4/8 c#4/8 | a4/16 | g4/16 | f4/8 bb4/8 | a4/16"},
}, {
    "t": Line(0, "trombita", 42, 116, echo=.25, delay=2), "h": Line(0, "kurt", 48, 116, echo=.3, delay=2), "k": Line(0, "korus", 42, 128, echo=.35),
    "v": Line(2, "vonos", 28, 176), "x": Line(2, "kurt", 34, 176, shift=-12), "p": Pad(3, "korus", 16, 57),
    "q": Bass(6, "vonosmely", 40, "R.RRR.R.R.RR8.5.", 45, 100), "b": Bass(7, "tuba", 38, "R.......R...5..."),
    "g": Beat(8, {"n": ("nagydob", 42, "c4"), "p": ("pergo", 26, "c4"), "g": ("pergo", 11, "c4")}, "n..gp..nn.g.p.gg"),
    "m": Beat(8, {"n": ("nagydob", 44, "c4"), "m": ("nagydob", 26, "f4")}, "n.....m.n..m..m."),
    "u": Root(9, "ust", 1, "7.......4...4.5."), "c": Beat(9, {"g": ("gong", 26, "f2"), "c": ("cintanyer", 30, "c4")}, "g" + "." * 103 + "c" + "." * 23),
}, [("I", "qmu"), ("A", "hqbmu"), ("A", "tvqbgu"), ("B", "tpqbgu"), ("C", "kqmc"), ("A", "hxpqbgu"), ("B", "tvpqbgu"), ("C", "kpqbmc"), ("B", "kvqbmu"), ("A", "txpqbgu")])

# --- Tábortűz: a menü zenéje ----------------------------------------------------
song("tabortuz", "Tabortuz", 68, {
    "A": {"ch": "Dm | C | Dm | Am | F | C | G | Dm",
          "mel": "r/4 a4/4 d5/6 e5/2 | c5/4 g4/12 | f4/4 a4/4 d5/4 c5/4 | a4/12 r/4 | c5/6 d5/2 f5/8 | e5/4 c5/4 g4/8 | b4/6 a4/2 g4/4 b4/4 | a4/16"},
    "B": {"ch": "F | G | Am | Dm | F | G | Am | Am",
          "mel": "f5/8 c5/8 | d5/6 e5/2 g5/8 | e5/8 c5/4 a4/4 | d5/16 | a5/6 g5/2 f5/8 | g5/4 d5/4 b4/8 | c5/6 b4/2 a4/8 | e5/12 r/4"},
}, {
    "l": Line(0, "lant", 38, 112, echo=.35), "f": Line(0, "fuvola", 34, 112, echo=.45), "o": Line(0, "oboa", 28, 112, echo=.4),
    "p": Pad(2, "vonos", 18, 57), "w": Pad(2, "lebeges", 24, 57),
    "h": Arp(5, "harfa", 28, "0.2.3.4.3.2.1.2.", 45), "s": Arp(5, "lant", 20, "0...2...3...2...", 45),
    "b": Bass(7, "vonosmely", 26, "R..............."),
    "k": Beat(8, {"k": ("kezidob", 18, "a3"), "f": ("fadob", 7, "c4")}, "k.....f.k...f...", 150),
}, [("A", "lwh"), ("A", "fphb"), ("B", "opsbk"), ("A", "lwhbk"), ("B", "fphbk")])
