#include "errands.h"

#include <stddef.h>

Errand errand_mine;

// A lines a JOB_HUNT, JOB_CARRY, JOB_SCOUT lépések mondatai. Egy sor legfeljebb 46 betű.
static const struct { const char *who, *title, *plea, *lines[3], *end; } themes[] = {
    { "Kutyaütő Kálmán", "A végtelen hétvége", "Hétfő óta nem ment haza. Fedezd!",
      { "Azt mondtam otthon, vadászom. Hozz bizonyítékot.", "Vidd el a levelem. Ne olvasd el. Vagy de.", "Nézd meg, ott keres-e még a feleségem." },
      "Hazamentem. Kilenc éve elköltöztek." },
    { "Zálogos Zelma", "A lyukas zálog", "Elzálogosította a saját boltját. Magának.",
      { "Ezek ették meg a leltárt. Kérem vissza.", "Vidd ezt oda. Ha ketyeg, menj gyorsabban.", "Ott ástam el a kulcsot. Vagy a férjem." },
      "Megvan minden! Csak a férjem nem. Hagyjuk." },
    { "Bajszos Bella", "A legszebb bajusz", "Versenyre készül. A zsűri él, egyelőre.",
      { "A szőrük kell. Ne kérdezd, hova.", "Vidd a nevezésem. Meg a kenőpénzt.", "A tavalyi győztes ott bujkál. Nézz utána." },
      "Második lettem. Egy kecske mögött." },
    { "Szomorú Szilveszter", "Temetés, ráadással", "Elveszett a halottja. Az urna nem.",
      { "Ezek zavarták meg a tort. Háromszor.", "Vidd el a részvétet. Csomagban olcsóbb.", "Állítólag ott látták sétálni. A halottat." },
      "Megkerült. Azt mondja, csak pisilni ment." },
    { "Csavaros Csaba", "Az önműködő feleség", "Gépet épít. Rosszul, de lelkesen.",
      { "Ezekben van rugó. Szerintem. Nézd meg.", "Vidd el a tervrajzot. Fejjel lefelé jó.", "Ott pottyant le a harmadik próba." },
      "Működik! Elhagyott, és vitte a kaszát." },
    { "Részeges Remig", "Az utolsó hordó", "Mindenhol hagyott egy hordót. Állítólag.",
      { "Ezek itták meg a sörömet. Verd ki belőlük.", "Vidd el a korsót. Tele volt, amikor adtam.", "Ott ébredtem egyszer. Nézd, ott a nadrágom?" },
      "Üres volt mind. Én voltam az. Egészség!" },
    { "Pletyka Paula", "Mindenki tudja", "Titkot árul. Kettőt egy áráért.",
      { "Ezek hallották. Ne legyen kinek továbbadni.", "Súgd meg nekik. Jó hangosan.", "Nézd meg, igaz-e. Nekem mindegy." },
      "Kiderült, hogy rólam szólt. Remek volt!" },
    { "Jós Jeromos", "A rossz jóslat", "Megjósolta, hogy jössz. Mást nem.",
      { "Láttam, hogy legyőzöd őket. Félig csukott szemmel.", "A csillagok szerint ezt oda kell vinni.", "Ott vár a sorsod. Vagy egy gödör." },
      "Pontosan így láttam. Csak te voltál magasabb." },
    { "Kopasz Kata", "Parókák háborúja", "Ellopták a haját. Mind a hármat.",
      { "Ezek hordják a fürtjeimet. Szedd le róluk.", "Vidd el a számlát. És nézz csúnyán.", "Ott látták a szőkét. Magában járt." },
      "Megvannak! A göndör közben megszült." },
    { "Adós Adorján", "Kamatos kamat", "Mindenkinek tartozik. Neked is fog.",
      { "Ők a hitelezőim. Beszélj velük. Bottal.", "Vidd a törlesztést. Félút után ne számold.", "Ott dugtam el a pénzt. Más is." },
      "Tiszta vagyok! Mától új adósságok jönnek." },
    { "Suttyó Sarolta", "Úri modor", "Nemesi címet vett. Használtan.",
      { "Ezek nem hajoltak meg. Most majd fognak.", "Kézbesítsd a meghívót. Rúgd be az ajtót.", "Szemléld meg a birtokom. Ha még megvan." },
      "Elvették a címem. A böfögés miatt." },
    { "Horgász Huba", "A nagy fogás", "Akkora volt. Senki sem hiszi.",
      { "Ezek látták a halat. Vagy ők ették meg.", "Vidd el a halszagot. A dobozban van.", "Ott szakadt el a damilom. És a házasságom." },
      "Kifogtam! Csizma volt. De akkora!" },
};
enum { THEMES = sizeof(themes) / sizeof(themes[0]) };

int errand_themes(void) { return THEMES; }

static bool next_job(Rng *rng, int x, int z, int level, int story, Errand *e)
{
    // Ugyanaz a fajta kétszer egymás után unalmas.
    int type = rng_range(rng, JOB_HUNT, JOB_SCOUT);
    if (type == e->job.type)
        type = type % JOB_SCOUT + 1;
    return job_roll(rng, type, x, z, level, story, &e->job);
}

bool errand_roll(Rng *rng, int x, int z, int level, int story, Errand *out)
{
    Errand e = { .theme = 1 + rng_range(rng, 0, THEMES - 1), .steps = rng_range(rng, 3, 5), .finished = out->finished };
    if (!next_job(rng, x, z, level, story, &e))
        return false;
    *out = e;
    return true;
}

bool errand_next(Rng *rng, int x, int z, int level, int story, Errand *e)
{
    if (++e->step < e->steps && next_job(rng, x, z, level, story, e))
        return true;
    e->finished += e->finished < 65535;
    e->theme = e->step = e->steps = 0;
    e->job = (Job){ 0 };
    return false;
}

void errand_clean(Errand *e)
{
    job_clean(&e->job);
    if (!e->theme || e->theme > THEMES || !e->job.type || e->step >= e->steps || e->steps > 5)
        *e = (Errand){ .finished = e->finished };
}

static int of(const Errand *e) { return e->theme && e->theme <= THEMES ? e->theme - 1 : 0; }
const char *errand_who(const Errand *e) { return themes[of(e)].who; }
const char *errand_title(const Errand *e) { return themes[of(e)].title; }
const char *errand_plea(const Errand *e) { return themes[of(e)].plea; }
const char *errand_end(const Errand *e) { return themes[of(e)].end; }
const char *errand_line(const Errand *e)
{
    return e->job.type >= JOB_HUNT && e->job.type <= JOB_SCOUT ? themes[of(e)].lines[e->job.type - JOB_HUNT] : "";
}
