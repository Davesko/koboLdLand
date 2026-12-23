// Rajzok a térképen: a Toll gombbal saját jegyzeteket lehet a világ- és a helyi
// térképre írni. Világkoordinátás töréspontok, ezért minden nagyításban a
// helyükön maradnak. A karakterrel mentődnek. Ha betelik, a legrégebbi vonal tűnik el.
// A csapattársak is látják: a rajz pontonként utazik a csomagok piece mezőjében, a
// karakter darabjai közt. A friss pont megy előre, a többi körbe-körbe ismétlődik,
// így az elveszett és a később csatlakozó társ is megkap mindent.

#ifndef INK_H
#define INK_H

#include <stdbool.h>
#include <stdint.h>

#define INK_POINTS 191
#define INK_COLORS 3

typedef struct
{
    uint16_t x; // 0-11. bit: mező, 12-13.: szín, 14.: új vonal kezdete
    uint16_t z;
} InkPoint;

typedef struct
{
    uint16_t count, spare;
    InkPoint list[INK_POINTS];
} Ink;
_Static_assert(sizeof(Ink) == 768, "Az Ink mérete a mentés része");

extern Ink ink_mine;

void ink_clean(Ink *ink);
void ink_begin(int color, int x, int z);
bool ink_to(int x, int z, int step); // Folytatja, ha legalább step mezővel arrébb ért
void ink_undo(void);                 // Az utolsó vonalat törli
void ink_renew(void);                // Az ink_mine-t kívülről cserélték ki (betöltés)

#define INK_MATES 4
#define INK_ME    -1
// Az i. szakasz két vége és színe. Az első pontnál a két vége ugyanaz. Hamis, ha a
// társ rajzának ez a darabja még úton van.
bool ink_line(int who, int i, int from[2], int to[2], int *color);
int ink_count(int who);

// --- Hálózat: csak a net modul hívja ---
#define INK_PAGE 240 // A PlayerPacket.page innen kezdve rajz: + a rajz változata
bool ink_wants(void);  // Van mit küldeni
bool ink_fresh(void);  // Olyan pont is vár, amit még senki sem látott
bool ink_next(uint8_t *page, uint8_t *part, uint8_t piece[4]);
void ink_take(int mate, int page, int part, const uint8_t piece[4]);
void ink_forget(int mate);
int ink_news(void);    // Aki az előző kérdés óta új vonalat kezdett, vagy -1

#endif
