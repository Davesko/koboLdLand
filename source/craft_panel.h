// A mesterség lapjai az alsó képernyőn: receptek, anyagok, készletek, kísérlet,
// zúzás, készítés és ajándékozás. A panel modul rajzoltatja a fülek fölé.

#ifndef CRAFT_PANEL_H
#define CRAFT_PANEL_H

#include "hero.h"

typedef enum { PAGE_RECIPES, PAGE_MATS, PAGE_GOODS, PAGE_TRY, PAGE_CRUSH, PAGE_TABS,
               PAGE_DETAIL = PAGE_TABS, PAGE_SLOTS, PAGE_GAME, PAGE_RESULT, PAGE_GIFT,
               PAGE_ARTS } // Két mesterség és a szakosodás
               CraftPage;

void craft_panel_reset(void);            // Másik karakter ült le játszani
void craft_panel_open(int page);
void craft_panel_gift(int to);          // Ajándék ennek a társnak
int craft_panel_friend(void);
int craft_panel_page(void);
void craft_star(int x, int y);          // Elkölthető pont
void craft_panel_leave(void);           // Bezárták, a félbehagyott munka elvész, az anyag nem
bool craft_panel_busy(void);            // Tart a kis játék
bool craft_panel_whole(void);           // Az egész nézetet kitölti, fejléc nélkül
void craft_panel_touch(Hero *hero, int x, int y);
void craft_panel_update(Hero *hero, const Input *input); // Képkockánként
void craft_panel_draw(const Hero *hero);
void craft_sack_icon(int x, int y);
void craft_icon(int kind, int x, int y, bool big);       // Közös számozás, 16 vagy 32 képpont

#endif
