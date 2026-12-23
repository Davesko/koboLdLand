// A saját állataim: mi van meg, min ülök, ki kísér. A többiekét is ez rajzolja,
// a PlayerPacket.pet alapján.

#ifndef STABLE_H
#define STABLE_H

#include "hero.h"

typedef struct
{
    uint8_t mounts, pets; // Bitenként egy azonosító
    uint8_t mount, pet;   // A kiválasztott, 0: nincs
} Stable;
extern Stable stable_mine;

// Ami a hős mellett jár: kísérő azonosítója, vagy MATE_WALK(faj, szín, szint).
#define MATE_WALK(species, hue, level) (16 + (species) + (hue) * 256 + (level) * 65536)
void stable_init(void);
bool stable_owns(int animal);                    // PET_BYTE
int stable_price(int animal);
int stable_level(int animal);
// Megveszi, ha lehet. A válasz a kiírandó üzenet.
const char *stable_adopt(const Hero *hero, int garas, int animal);
void stable_choose(Hero *hero, int animal);      // Kísérő hívása, elküldése, hátas kijelölése
void stable_toggle(Hero *hero);                  // Fel vagy le a nyeregből
void stable_follow(const Hero *hero, int slot, int pet); // Képkockánként, játékosonként
void stable_draw(const Hero *hero, int slot, int pet, int frame);

#endif
