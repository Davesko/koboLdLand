// A mesterségek ráadása, ami a Craft-ba már nem fért: a bossok rajzai, a fűszerezett
// adagok, a második mesterség és a szakosodás. A mentés vége, a régi mentésben mind 0.

#ifndef TRADES_H
#define TRADES_H

#include "craft.h"

// Az adalékok. A sorrend a mentés és a hálózat része.
typedef enum
{
    SPICE_NONE, SPICE_LONG, SPICE_STRONG, SPICE_MORE, SPICE_FLOAT, SPICE_WOBBLE, SPICE_RAINBOW, SPICE_BURP, SPICE_LORD,
    SPICE_COUNT
} SpiceId;

#define BATCHES 10
typedef struct
{
    uint8_t good, spice, n;
} Batch;

typedef struct
{
    uint16_t lords;      // Melyik dungeonboss rajza van meg, bitenként
    uint16_t side_skill, side_known; // A mellék mesterség
    uint8_t side_prof, side_rank;
    uint8_t tree[2][3];  // Szakosodás: fő és mellék, áganként a pontok
    uint8_t kills[12];   // Hányszor győzte le a bosst rajz nélkül
    Batch batches[BATCHES]; // Fűszerezett adagok, a készletből ennyi ilyen
    uint8_t spare[8];
} Trades;

_Static_assert(sizeof(Trades) == 64, "A Trades mérete a mentés része");

extern Trades trades_mine;
void trades_clean(Trades *trades, const Craft *craft);

int spice_material(int spice);
const char *spice_name(int spice);
const char *spice_text(int spice);
bool spice_fits(int good, int spice); // Van értelme beletenni?
int spice_extra(int spice);           // Ennyivel több adag lesz

void batch_trim(Trades *trades, const Craft *craft); // Ami közben elfogyott vagy elkelt
void batch_add(Trades *trades, int good, int spice, int n);
int batch_next(const Trades *trades, const Craft *craft, int good); // A következő adag adaléka
void batch_use(Trades *trades, int good, int spice);

bool lord_known(const Trades *trades, int hall);
bool lord_beaten(Trades *trades, int hall, Rng *rng); // Igaz, ha most esett le a rajza

// Szétszedés: a táskából egy tárgy anyagokká. A mats 0-val zárul.
#define SALVAGE_KINDS 5
typedef struct
{
    uint8_t mats[SALVAGE_KINDS + 1], counts[SALVAGE_KINDS + 1];
    int recipe; // Amit közben kitalált, vagy -1
} Salvage;
void craft_salvage(Rng *rng, Craft *craft, const Item *item, Salvage *out);

#endif
