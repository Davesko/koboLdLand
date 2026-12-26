// A nagy térkép: a hely alaprajza vagy egy egész világ. Húzni, nagyítani és
// szűrni lehet, a csapattársak nevükkel látszanak rajta. A saját cél is itt van.

#ifndef CHART_MODULE_H
#define CHART_MODULE_H

#include "hero.h"
#include "input.h"
#include "marks.h"

// Amit külön ki és be lehet kapcsolni. A kerek térkép is ehhez igazodik.
// A sorrend a mentés része: a rejtettek bitjei ezek.
typedef enum { SEE_QUEST, SEE_SHOP, SEE_MASTER, SEE_FOLK, SEE_GATE, SEE_HALL, SEE_MATE, SEE_EVENT, SEE_COUNT } See;


bool chart_sees(See kind);
uint8_t chart_hidden(void);        // A mentésbe. 0: minden látszik
void chart_hide(uint8_t mask);
void chart_filter(int row);        // A szűrő egy sora: 0 a Minden, utána SEE_ + 1

int chart_gate_icon(int gate, int *color, See *kind); // Egy átjáró jele, színe és fajtája
int chart_npc_icon(int npc, int *color, See *kind);   // Egy lakóé. Negatív: nincs jele
void chart_icon(int x, int y, int icon, int color, bool (*inside)(int x, int y)); // 7x7, a közepe x, y
void chart_arrow(int x, int y, int16_t yaw); // Amerre a kobold néz
// Ugyanezek képpontonként, a közepüktől: a szín, vagy 0, ha ott átlátszó.
int chart_icon_ink(int icon, int x, int y, int color);
int chart_arrow_ink(int x, int y, int32_t sin, int32_t cos);

bool chart_open(void);
void chart_forget(void);            // Új alaprajz kell: más látszik a dungeonből
void chart_show(const Hero *hero);  // A helyi alaprajz, a vadonban a világ
bool chart_world(void);             // A világtérkép. Hamis, ha már az volt nyitva
bool chart_close(void);             // Hamis, ha nem volt nyitva
bool chart_touch(const Hero *hero, int x, int y); // Hamis: a Vissza gomb, vagy mellé bökött: be kell zárni
void chart_drag(const Input *input); // Képkockánként: húzás, toll, elengedés
bool chart_dirty(void);              // Azonnal újra kell rajzolni
void chart_draw(const Hero heroes[], int count, int local, int tracked);

bool chart_plan_here(int x, int z); // Alaprajzzal bíró hely-e
void chart_mark(int x, int z);      // Saját cél
bool chart_marked(void);
void chart_unmark(void);      // A saját cél törlése, bárhonnan
bool chart_goal(int local, int tracked, int *x, int *z); // A saját cél vagy a követett küldetésé
bool chart_guide(const Hero *hero, int local, int tracked); // Képkockánként. Igaz, ha most ért a jelhez

#endif
