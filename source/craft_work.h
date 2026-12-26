// A saját mesterségem a saját gépemen: gyűjtés, a kapott anyagok, a készletek
// elhasználása és a mesterek ajánlata. A képernyője: craft_panel.

#ifndef CRAFT_WORK_H
#define CRAFT_WORK_H

#include "craft.h"
#include "craft_net.h"
#include "duties.h"
#include "hero.h"

extern Craft craft_mine;
extern Rng craft_rng;
extern bool craft_bag_room; // Van szabad hely a táskában

typedef struct
{
    int node;            // -1: nem gyűjt
    int round, hits;     // Három kör, tetemnél egy
    int rounds;
    int32_t x, z;
    uint8_t serial;      // A tetem sorszáma
    int frame, length;   // A kör állása
    int flash;           // Az utolsó nyomás visszajelzése
    bool good;
} Gather;
extern Gather craft_gather;
#define GATHER_ROUNDS 3
#define GATHER_CORPSE (1 << 16) // + a tetem helye: ekkor nem lelőhely. A lelőhely sorszáma 16 bites, ezt sosem éri el
bool gather_now(void);         // Most kell nyomni
void gather_window(int *from, int *to); // A kör ezredében

void craft_work_init(void);
// Az A gomb lelőhelynél. Igaz, ha elvette a gombokat.
#define CRAFT_BENCH_HINT "Bökj ide: Műhely"
bool craft_work_input(const Hero *hero, Input *input);
void craft_work_update(Hero *hero, int local); // A gazda csomagja után
const char *craft_work_hint(const Hero *hero); // Mit lehet itt az A gombbal, vagy NULL
void craft_bench_pick(const Hero *hero); // Amelyik mesterség műhelyénél áll, az kerül elő
bool craft_bench_near(const Hero *hero);
bool craft_place_ok(const Hero *hero, const RecipeDef *recipe);
const char *craft_place_name(const RecipeDef *recipe);

extern int craft_magic; // Most elsütött varázstárgy, amit a relics visz végbe, vagy 0
int craft_magic_wait(int good); // Képkocka a varázstárgy pihenéséből
void craft_magic_ready(int good); // Mégsem sikerült: azonnal újra használható
void craft_owe(int garas);      // Eladásért járó garas: a gazda sorban megkapja
int craft_owed(void);
bool craft_use(const Hero *hero, int good); // Hamis, ha most nem megy
int craft_free_slot(const Hero *hero);      // Üres táskahely, vagy -1
const char *craft_title(int prof, int rank);

// A mester ajánlata két sorban és a gombja. accept: mit tesz a gomb.
void craft_master_offer(int prof, char *first, char *second, char *button, int size);
void craft_master_accept(int prof);
bool craft_master_duty(int prof); // A lépés van soron: a town_panel a történetét is kiírja
void craft_master_leave(void);

#endif
