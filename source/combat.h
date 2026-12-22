// Harcolók (játékosok és mobok) harci állapota: élet, mana és ideiglenes hatások.
// A gazda konzol számolja. Helyet és távolságot nem ismer, az a világ dolga.

#ifndef COMBAT_H
#define COMBAT_H

#include "content.h"
#include "rng.h"
#include "stats.h"

#define COMBAT_FPS 60

typedef struct
{
    int value;       // %, POISON és REGEN esetén pont másodpercenként
    int frames_left; // 0: nem aktív
} StatusEffect;

typedef struct
{
    Stats stats; // Hatások nélküli értékek
    int level;
    int hp;
    int mana;
    int frame;   // A mana töltődéséhez
    StatusEffect statuses[STATUS_COUNT];
} Fighter;

// Teli élettel és manával, hatások nélkül.
void fighter_init(Fighter *fighter, const Stats *stats, int level);
// Felszerelés vagy szint változásakor: az élet és a mana nem töltődik újra.
void fighter_set_stats(Fighter *fighter, const Stats *stats, int level);
// Képkockánként egyszer: hatások, mérgezés, gyógyulás, mana.
void fighter_update(Fighter *fighter);

bool fighter_alive(const Fighter *fighter);
bool fighter_can_act(const Fighter *fighter);  // Él, és nincs elkábítva
int fighter_speed_pct(const Fighter *fighter); // Mozgási sebesség, alapból 100
int fighter_attack(const Fighter *fighter);    // Támadás a hatásokkal együtt

// Azonos hatásból egy lehet fent: a gyengébb nem írja felül az erősebbet.
void fighter_add_status(Fighter *fighter, StatusId id, int value, int frames);
// A tényleges gyógyulást adja vissza. Halottat nem gyógyít.
int fighter_heal(Fighter *fighter, int amount);
// Alaptámadásnál a skill_pct 100. A visszaadott sebzés már le van vonva.
Hit fighter_hit(Rng *rng, const Fighter *attacker, Fighter *target, int skill_pct);

#endif
