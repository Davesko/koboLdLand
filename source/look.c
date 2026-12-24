#include "look.h"

#define RGB(r, g, b) ((r) | (g) << 5 | (b) << 10)
#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const uint16_t skins[] = {
    // Az első hat a régi mentések sorrendje
    RGB(15, 23, 9), RGB(26, 12, 8), RGB(24, 17, 9), RGB(9, 20, 21), RGB(19, 12, 24), RGB(27, 23, 12),
    RGB(8, 14, 7), RGB(22, 27, 16), RGB(17, 17, 18), RGB(9, 9, 11), RGB(28, 28, 29), RGB(29, 17, 20),
    RGB(10, 13, 25), RGB(17, 23, 30), RGB(25, 6, 9), RGB(14, 9, 6), RGB(30, 20, 6), RGB(8, 24, 16),
};
static const char *const skin_names[] = {
    "Moha", "Rozsda", "Bőrönd", "Jég", "Bodza", "Hamu", "Mocsár", "Savó", "Szürke", "Szurok", "Kísértet", "Malac",
    "Tinta", "Fagyott", "Leégett", "Tőzeg", "Sárgarépa", "Békalé",
};
static const char *const pattern_names[] = {
    "Sima", "Foltos", "Csíkos", "Pettyes", "Pikkelyes", "Ragyás", "Világos has", "Sötét fej",
};
static const char *const build_names[] = { "Átlagos", "Cingár", "Pufók", "Nagydarab", "Aprócska" };
static const char *const tail_names[] = {
    "Sima", "Vastag", "Tüskés", "Bojtos", "Csonk", "Ördögi", "Rókafarok", "Leharapták",
};
static const char *const hair_names[] = {
    "Kopasz", "Rövid", "Tüskés", "Taraj", "Raszta", "Loboncos", "Lófarok", "Két copf", "Konty", "Afro",
    "Bilifrizura", "Lenyalt", "Fonat", "Barát", "Bánatos", "Göndör", "Punk", "Sörény", "Szamuráj", "Ágyból kelt",
};
static const uint16_t hair_colors[] = {
    RGB(4, 3, 4), RGB(13, 8, 4), RGB(20, 12, 5), RGB(28, 22, 9), RGB(30, 28, 18), RGB(25, 9, 3), RGB(20, 20, 21),
    RGB(30, 30, 31), RGB(31, 8, 20), RGB(26, 4, 5), RGB(8, 24, 8), RGB(6, 14, 30), RGB(8, 27, 28), RGB(19, 8, 28),
    RGB(31, 16, 2), RGB(31, 20, 26),
};
static const char *const hair_color_names[] = {
    "Korom", "Barna", "Mogyoró", "Szalma", "Szőke", "Vörös", "Ősz", "Hófehér", "Pink", "Vér", "Penész", "Tinta",
    "Türkiz", "Lila", "Narancs", "Vattacukor",
};
static const char *const beard_names[] = {
    "Nincs", "Kecske", "Teljes", "Bajusz", "Fonott", "Pofaszakáll", "Harcsa", "Varázslós",
};
static const char *const eye_names[] = {
    "Álmos", "Kerek", "Dühös", "Bús", "Résnyi", "Óriás", "Mandula", "Karikás", "Ravasz", "Pillás", "Üveges",
    "Véreres", "Félszemű", "Kialvatlan",
};
static const char *const size_names[] = { "Közepes", "Pici", "Kicsi", "Nagy", "Hatalmas" };
static const uint16_t eye_colors[] = {
    RGB(12, 7, 3), RGB(8, 20, 6), RGB(8, 16, 29), RGB(20, 20, 21), RGB(30, 22, 4), RGB(29, 6, 5), RGB(20, 8, 28),
    RGB(8, 27, 26), RGB(31, 15, 2), RGB(31, 14, 24), RGB(5, 5, 6), RGB(24, 30, 6),
};
static const char *const eye_color_names[] = {
    "Barna", "Zöld", "Kék", "Szürke", "Borostyán", "Vörös", "Lila", "Türkiz", "Parázs", "Rózsa", "Fekete", "Mérges",
};
static const char *const pupil_names[] = {
    "Sima", "Hasított", "Csillag", "Kecske", "Szív", "Rombusz", "Bamba", "Bandzsa",
};
static const char *const brow_names[] = {
    "Vékony", "Vastag", "Mérges", "Aggódó", "Meglepett", "Összenőtt", "Bozontos", "Leégett",
};
static const char *const nose_names[] = {
    "Pisze", "Gombóc", "Krumpli", "Hosszú", "Horgas", "Malac", "Csőr", "Kutya", "Szarv", "Ormány", "Lapos", "Nincs",
};
static const char *const mouth_names[] = {
    "Nyelves", "Vigyor", "Sértett", "Fogsor", "Agyar", "Nyúlfog", "Ordító", "Lefittyedt", "Félmosoly", "Aranyfog",
    "Bevarrt", "Pici",
};
static const char *const ear_names[] = {
    "Nincs", "Nagy", "Lógó", "Macska", "Egér", "Tünde", "Denevér", "Uszony", "Tépett", "Nyúl",
};
static const char *const horn_names[] = {
    "Nincs", "Rövid", "Ívelt", "Kos", "Ördög", "Egyszarvú", "Agancs", "Tüskesor", "Letört", "Bika", "Korona",
};
static const uint16_t horn_colors[] = {
    RGB(30, 27, 20), RGB(8, 7, 8), RGB(18, 12, 7), RGB(22, 5, 5), RGB(28, 21, 6), RGB(11, 20, 26), RGB(20, 10, 25),
    RGB(20, 20, 21),
};
static const char *const horn_color_names[] = {
    "Csont", "Fekete", "Barna", "Vörös", "Arany", "Jég", "Ametiszt", "Kő",
};
static const char *const mark_names[] = {
    "Nincs", "Sebhely", "Álarc", "Pirosító", "Könny", "Harmadik szem", "Szemkötő", "Harci csík", "X az arcon",
    "Homlokpánt", "Két sáv", "Virág", "Tigris", "Félarc",
};
static const uint16_t mark_colors[] = {
    RGB(27, 5, 5), RGB(4, 4, 5), RGB(30, 30, 30), RGB(5, 13, 28), RGB(7, 22, 7), RGB(30, 24, 5), RGB(19, 7, 26),
    RGB(30, 15, 3), RGB(30, 17, 22), RGB(7, 25, 26), RGB(15, 9, 5), RGB(18, 18, 19),
};
static const char *const mark_color_names[] = {
    "Vörös", "Fekete", "Fehér", "Kék", "Zöld", "Sárga", "Lila", "Narancs", "Rózsa", "Türkiz", "Barna", "Szürke",
};

#define NAMES(title, names) { title, COUNT(names), names, 0 }
#define COLORS(title, names, colors) { title, COUNT(colors), names, colors }
#define SAME(names, count) _Static_assert(COUNT(names) == (count), #names)

SAME(skin_names, COUNT(skins));
SAME(hair_color_names, COUNT(hair_colors));
SAME(eye_color_names, COUNT(eye_colors));
SAME(horn_color_names, COUNT(horn_colors));
SAME(mark_color_names, COUNT(mark_colors));
SAME(pattern_names, SKINS_COUNT);
SAME(build_names, BUILD_COUNT);
SAME(tail_names, TAIL_COUNT);
SAME(hair_names, HAIR_COUNT);
SAME(beard_names, BEARD_COUNT);
SAME(eye_names, EYES_COUNT);
SAME(size_names, SIZES);
SAME(pupil_names, PUPIL_COUNT);
SAME(brow_names, BROWS_COUNT);
SAME(nose_names, NOSE_COUNT);
SAME(mouth_names, MOUTH_COUNT);
SAME(ear_names, EARS_COUNT);
SAME(horn_names, HORNS_COUNT);
SAME(mark_names, MARKS_COUNT);

const LookOption look_options[LOOK_OPTIONS] = {
    COLORS("Bőrszín", skin_names, skins), NAMES("Mintázat", pattern_names), NAMES("Alkat", build_names),
    NAMES("Farok", tail_names),
    NAMES("Frizura", hair_names), COLORS("Hajszín", hair_color_names, hair_colors), NAMES("Szakáll", beard_names),
    NAMES("Szemforma", eye_names), NAMES("Méret", size_names), COLORS("Szemszín", eye_color_names, eye_colors),
    NAMES("Pupilla", pupil_names), NAMES("Szemöldök", brow_names),
    NAMES("Orrforma", nose_names), NAMES("Méret", size_names), NAMES("Száj", mouth_names),
    NAMES("Fül", ear_names), NAMES("Szarv", horn_names), COLORS("Szarvszín", horn_color_names, horn_colors),
    NAMES("Arcdísz", mark_names), COLORS("Díszszín", mark_color_names, mark_colors),
};

uint16_t look_color(const KoboldLook *look, int option)
{
    const LookOption *o = &look_options[option];
    int value = look_value(look, option);
    return o->colors[value < o->count ? value : 0];
}

int look_scale(int size)
{
    static const uint8_t percent[SIZES] = { 100, 70, 85, 120, 145 };
    return percent[size < SIZES ? size : 0];
}

void look_clean(KoboldLook *look)
{
    for (int i = 0; i < LOOK_OPTIONS; i++)
        if (*look_field(look, i) >= look_options[i].count)
            *look_field(look, i) = 0;
}

KoboldLook look_first(void)
{
    return (KoboldLook){ .hair = HAIR_MESSY, .hair_color = 1, .ears = EARS_BIG, .mouth = 1, .eye_color = 4 };
}

KoboldLook look_random(Rng *rng)
{
    KoboldLook look;
    for (int i = 0; i < LOOK_OPTIONS; i++)
        *look_field(&look, i) = rng_range(rng, 0, look_options[i].count - 1);
    // A feltűnő díszekből ne jusson mindenkire mindegyik.
    if (rng_chance(rng, 1, 2))
        look.marks = 0;
    if (rng_chance(rng, 1, 2))
        look.beard = BEARD_NONE;
    if (rng_chance(rng, 1, 3))
        look.horns = HORNS_NONE;
    if (rng_chance(rng, 1, 2))
        look.pattern = 0;
    return look;
}

static bool big_ears(int ears) { return ears == EARS_BIG || ears == EARS_ELF || ears == EARS_BAT || ears == EARS_RABBIT; }

BreedId look_breed(const KoboldLook *look)
{
    return look->horns ? BREED_HORNED : big_ears(look->ears) ? BREED_EARED : BREED_SHAGGY;
}

bool look_fits(int kind, int option, int value)
{
    if (option == LOOK_HORNS)
        return (kind == BREED_HORNED) == (value != HORNS_NONE);
    return option != LOOK_EARS || (kind == BREED_EARED) == big_ears(value);
}

void look_set_breed(KoboldLook *look, int kind)
{
    static const uint8_t horns[] = { HORNS_ANTLER, HORNS_NONE, HORNS_NONE }, ears[] = { EARS_NONE, EARS_FLOPPY, EARS_BIG };
    if (!look_fits(kind, LOOK_HORNS, look->horns))
        look->horns = horns[kind];
    if (!look_fits(kind, LOOK_EARS, look->ears))
        look->ears = ears[kind];
}

void look_step(KoboldLook *look, int option, int d)
{
    int kind = look_breed(look), count = look_options[option].count;
    uint8_t *value = look_field(look, option);
    do
        *value = (*value + count + d) % count;
    while (!look_fits(kind, option, *value));
}

static void breed(KoboldLook *look, int kind)
{
    look->horns = kind == BREED_HORNED ? HORNS_SHORT : HORNS_NONE;
    look->ears = kind == BREED_HORNED ? EARS_NONE : kind == BREED_SHAGGY ? EARS_FLOPPY : EARS_BIG;
    look->nose = kind == BREED_SHAGGY ? NOSE_DOG : NOSE_SNUB;
    if (kind == BREED_SHAGGY)
        look->tail = TAIL_TUFT;
}

KoboldLook look_legacy(int old)
{
    static const uint8_t hairs[] = { HAIR_SHORT, HAIR_DREADS, HAIR_MOHAWK };
    KoboldLook look = { .skin = old % 6, .hair = hairs[old / 6 % 3], .hair_color = old / 6 % 3 == 2 ? 8 : 1 };
    breed(&look, old / 72 % 3);
    return look;
}

KoboldLook look_folk(int kind, int style, int skin, int number)
{
    static const uint8_t hairs[STYLE_COUNT][4] = {
        { HAIR_MONK, HAIR_SHORT, HAIR_SWEPT, HAIR_BALD },
        { HAIR_DREADS, HAIR_LONG, HAIR_BRAID, HAIR_PIGTAILS },
        { HAIR_MOHAWK, HAIR_BUN, HAIR_AFRO, HAIR_SPIKY },
    };
    Rng rng;
    rng_init(&rng, 77 + number * 7919);
    KoboldLook look = look_random(&rng);
    look.skin = skin;
    look.hair = hairs[style % STYLE_COUNT][number & 3];
    look.build = number % 5 == 4 ? BUILD_ROUND : BUILD_NORMAL;
    if (look.marks && number % 4)
        look.marks = 0;
    int nose = look.nose;
    breed(&look, kind);
    if (kind != BREED_SHAGGY)
        look.nose = nose;
    return look;
}
