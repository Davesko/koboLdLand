#include "prefs.h"

#include <string.h>

#include "craft.h"

#define CHOICES 4

Prefs prefs_mine;
static uint32_t fresh; // A címképernyőn, még a betöltés előtt állította át

static const struct
{
    const char *name, *hint, *value[CHOICES]; // Az első az alapállás
} rows[PREF_COUNT] = {
    [PREF_PACE] = { "Tempó", "Futás, ütés, szörnyek. Csapatban a gazdáé számít.", { "Közepes", "Gyors", "Nyugodt" } },
    [PREF_FOES] = { "Ellenfelek", "Életük és ütésük. Az újonnan jövőkre hat, a gazdáé.", { "Rendes", "Kemény", "Könnyű" } },
    [PREF_GATHER] = { "Gyűjtés", "Időzítéssel több jut, magától mindig közepes.", { "Időzítve", "Magától" } },
    [PREF_LOCK] = { "Célzás", "Ütéskor magától befogja a legközelebbit.", { "X gombbal", "Magától is" } },
    [PREF_HOME] = { "Harc kezdete", "Az első ütés bezárja a menüt.", { "Harci kép", "Marad a menü" } },
    [PREF_VIEW] = { "Kamera távolsága", "Milyen messziről látod a koboldot.", { "Rendes", "Távoli", "Közeli" } },
    [PREF_TURN] = { "Kamera iránya", "Merre forgat az L és az R.", { "Normál", "Fordított" } },
    [PREF_MUSIC] = { "Zene", "Milyen hangos.", { "Közepes", "Hangos", "Ki", "Halk" } },
    [PREF_RING] = { "Élet íve", "A térkép melyik oldalán van az élet, a másik a füst.", { "Bal oldal", "Jobb oldal" } },
    [PREF_NUMBERS] = { "Számok az ívnél", "Az élet és a füst kiírva.", { "HP és MP", "Százalék", "Semmi" } },
    [PREF_ROVERS] = { "Kalandorok", "Milyen gyakran futsz össze velük. A gazda dönt.", { "Néha", "Gyakran", "Soha" } },
};

int prefs_pick(PrefId id)
{
    int pick = prefs_mine.pick[id];
    return pick < CHOICES && rows[id].value[pick] ? pick : 0;
}

void prefs_next(PrefId id, int step)
{
    int count = 0;
    while (count < CHOICES && rows[id].value[count])
        count++;
    prefs_mine.pick[id] = (prefs_pick(id) + step + count) % count;
}

void prefs_keep(PrefId id) { fresh |= 1u << id; }

const char *prefs_name(PrefId id) { return rows[id].name; }
const char *prefs_value(PrefId id) { return rows[id].value[prefs_pick(id)]; }
const char *prefs_hint(PrefId id) { return rows[id].hint; }

void prefs_load(const Prefs *saved)
{
    Prefs now = *saved;
    for (int i = 0; i < PREF_COUNT; i++)
        if (fresh >> i & 1)
            now.pick[i] = prefs_mine.pick[i];
    fresh = 0;
    prefs_mine = now;
}

void prefs_reset(void) { memset(&prefs_mine, 0, sizeof(prefs_mine)); }

int prefs_pace(void)
{
    static const uint8_t pace[] = { 92, 100, 85 };
    return pace[prefs_pick(PREF_PACE)];
}

int prefs_foes(void)
{
    static const uint8_t foes[] = { 100, 130, 75 };
    return foes[prefs_pick(PREF_FOES)];
}

int prefs_rovers(void)
{
    static const uint8_t pace[] = { 1, 2, 0 };
    return pace[prefs_pick(PREF_ROVERS)];
}

int prefs_music(void)
{
    static const uint8_t volume[] = { 2, 3, 0, 1 };
    return volume[prefs_pick(PREF_MUSIC)];
}

int prefs_place(int place)
{
    static const uint8_t usual[PREF_PLACES] = { PUT_SKILL, PUT_SKILL + 1, PUT_SKILL + 2, PUT_SKILL + 3, PUT_POTION, PUT_BOTH };
    int what = prefs_mine.place[place];
    bool known = what >= PUT_GOOD ? craft_good(what - PUT_GOOD) && craft_good(what - PUT_GOOD)->kind < GOOD_GEM
                                  : what && what <= PUT_EMPTY;
    return known ? what : usual[place];
}

void prefs_put(int place, int what) { prefs_mine.place[place] = what; }
