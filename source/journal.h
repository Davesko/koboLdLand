// Küldetések: szálanként egy küldetésadó, aki sorban adja a feladatokat.
// Az állást a gazda számolja, játékosonként külön.

#ifndef JOURNAL_H
#define JOURNAL_H
#include <stdint.h>
#include <stdbool.h>

enum { LINE_MAIN, LINE_ROADS, LINE_HUNT, LINE_SQUAD, LINE_VELVET, LINE_GOOSE, LINES };
#define STAGES 14
#define KILL_ANY 255

// Jutalomtárgy: az alábbiak, vagy egy ITEM_ azonosító.
enum { GIFT_NONE, GIFT_GEAR = -1, GIFT_UNIQUE = -2 };

typedef struct {
    uint8_t stage[LINES], count[LINES];
    uint8_t taken; // Bitek: a szál mostani küldetése el van vállalva
} Journal;
typedef struct {
    const char *title, *story, *goal;
    int mob, count, xp, x, z; // mob 0: el kell jutni a helyre
    int garas, gift;
    bool squad; // Csak úgy számít, ha egy társ is a közelben van
} Quest;

const Quest *journal_current(const Journal *j,int line); // NULL: a szálnak vége
bool journal_taken(const Journal *j,int line);
bool journal_ready(const Journal *j,int line); // Kész, jár a jutalom
bool journal_take(Journal *j,int line);
void journal_update(Journal *j,int x,int z,int kill,int mates);
const Quest *journal_claim(Journal *j,int line); // NULL, ha még nincs kész
#endif
