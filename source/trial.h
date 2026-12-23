// A főellenség két változata és a csapat próbái. Történet: egyedül is
// végigvihető, de a nevesített zsákmánya nem jár érte. Csapat: legalább ketten
// kellenek, mert foglyot ejt, közösen megszakítandó varázslatba kezd, és egy
// idő után bőszül. Csak a gazda számol, a TrialView a csomag része.

#ifndef TRIAL_H
#define TRIAL_H

#include <stdbool.h>
#include <stdint.h>

enum { TRIAL_NONE, TRIAL_STORY, TRIAL_GROUP };

#define TRIAL_RAGE  240 // Másodperc a bőszülésig
#define TRIAL_WAKE  90  // Képkocka, amíg egy társ kiszabadít
#define TRIAL_HOLD  28  // Ennyire kell mellé állni, 1/16 mező
#define TRIAL_CAST  6   // Másodperc a varázslat végéig
#define TRIAL_HANDS 2   // Ennyi különböző játékos képessége kell a megtöréséhez
#define TRIAL_DOOM  15  // Másodperc, ennyi alatt fogy el a fogoly élete

typedef struct
{
    uint8_t mode;    // TRIAL_, a belépő választotta
    uint8_t captive; // A fogoly játékos + 1, 0: nincs
    uint8_t wake;    // A szabadítás állása, TRIAL_WAKE-ig
    uint8_t cast;    // Hátralévő negyedmásodpercek, 0: nem varázsol
    uint8_t hands;   // Akik már megtörték: a játékosok bitjei
    uint8_t rage;    // Másodperc a bőszülésig, 0: már bőszült (csak harc közben él)
    uint8_t fight;   // A csapatharc folyik
    uint8_t spare;
} TrialView;

typedef struct
{
    uint16_t clock, grab, chant, left; // Képkockák
} TrialHost;

struct NetParty;

void trial_begin(struct NetParty *party); // Új hullám
int trial_size(const struct NetParty *party); // Ennyi emberre van szabva a főellenség
int trial_health(const struct NetParty *party, int hall); // A főellenség élete, %. hall: 0-tól
bool trial_tick(struct NetParty *party); // Képkockánként. Igaz, ha most varázsol, és nem üt
void trial_struck(struct NetParty *party, int player); // Képesség vagy bomba érte
bool trial_held(const struct NetParty *party, int player); // Fogoly: nem tehet semmit
// A legfontosabb tennivaló a szalagra, vagy NULL.
const char *trial_text(const TrialView *trial, int local);

#endif
