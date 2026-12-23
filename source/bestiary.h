// Szörnykönyv: fajonként hányat győztél le, három csillag és egy rövid leírás.
// A játékos gépe vezeti a gazda HAUL_KILL híreiből. A képernyője a Guide része.

#ifndef BESTIARY_H
#define BESTIARY_H

#include <stdbool.h>
#include <stdint.h>

#define BOOK_SPECIES 96 // Szörnyazonosítók helye a mentésben, jóval több, mint most kell
#define BOOK_STARS   3

typedef struct
{
    uint16_t kills[BOOK_SPECIES];
} Bestiary;
#define BOOK_MORE 64 // A 96. fajtól: a mentés végére került
_Static_assert(sizeof(Bestiary) == 192, "A Bestiary mérete a mentés része");

extern Bestiary book_mine;
extern uint16_t book_more[BOOK_MORE];

void book_clean(Bestiary *b, uint16_t more[BOOK_MORE]);
int book_note(int mob);           // Legyőztünk egyet. Az új csillag sorszáma, vagy 0
int book_kills(int mob);
int book_need(int mob, int star); // Az 1-3. csillaghoz ennyi kell
int book_stars(int mob);
int book_garas(int star);         // Az új csillag jutalma
int book_total(void);             // Minden csillagom
int book_max(void);
const char *book_text(int mob);   // Leírás, vagy NULL
const char *book_title(int stars);

#endif
