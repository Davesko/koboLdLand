// A pult és az istálló az alsó képernyőn: tárgyak, hátasok és kísérők vétele,
// illetve a meglévő állatok kiválasztása.

#ifndef MARKET_H
#define MARKET_H

#include "hero.h"
#include "shops.h"

enum { MARKET_PETS = SHOP_COUNT, MARKET_STABLE, MARKET_PAINT, MARKET_BAGS, MARKET_TOOLS }; // Előttük a SHOP_ azonosítók

void market_open(int kind);
bool market_shown(void);
bool market_close(void);  // Igaz, ha nyitva volt
void market_back(void);   // B: az eladásból a boltba, onnan ki
int market_preview(void); // A kijelölt állat (PET_BYTE) a felső képernyőre, vagy 0
void market_touch(Hero *hero, int x, int y);
void market_key(Hero *hero, const Input *input); // A: vétel, nyilak: válogatás
void market_draw(const Hero *hero);

#endif
