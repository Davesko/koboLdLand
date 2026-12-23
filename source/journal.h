// Küldetések: szálanként egy küldetésadó, aki sorban adja a feladatokat.
// Az állást a gazda számolja, játékosonként külön.

#ifndef JOURNAL_H
#define JOURNAL_H
#include <stdint.h>
#include <stdbool.h>

enum { LINE_MAIN, LINE_ROADS, LINE_HUNT, LINE_SQUAD, LINE_VELVET, LINE_GOOSE, LINES };
// A főszál fejezeteinek első feladata (content/story.def). A tájak és a csarnokok ehhez nyílnak.
enum { CH_GREEN = 0, CH_NIGHT = 9, CH_ASH = 18, CH_SAND = 27, CH_JUNGLE = 36, CH_ICE = 45, STAGES = 55 };
#define KILL_ANY 255
#define KILL_EVENT 254 // Nem szörny: egy megnyert világesemény számít annak

// Érintős kisjáték, a küldetés történetéhez szabva: quest_game.c. A küldetés
// utolsó lépése ez: tetemnél a megölt ellenfélen, különben a küldetés helyén.
enum { TASK_NONE, TASK_SCRUB, TASK_ICE, TASK_BONES, TASK_LOCK, TASK_PEEL, TASK_PAINT, TASK_SNEAK, TASK_COUNT };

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
    uint8_t game; // TASK_
    int16_t (*trail)[2]; // Nyomkövetés: count pont sorban, vagy NULL
} Quest;

void journal_init(void); // A world_init után: a célok a világbeli helyükre kerülnek
const Quest *journal_current(const Journal *j,int line); // NULL: a szálnak vége
bool journal_taken(const Journal *j,int line);
bool journal_ready(const Journal *j,int line); // Kész, jár a jutalom
bool journal_take(Journal *j,int line);
void journal_update(Journal *j,int x,int z,int kill,int mates);
// Hol jár most: nyomkövetésnél a következő pont, különben a küldetés helye.
void journal_spot(const Journal *j,int line,int *x,int *z);
int journal_game(const Journal *j,int line); // Ha már csak a kisjáték van hátra: TASK_
bool journal_solve(Journal *j,int line);     // A kisjáték sikerült
const Quest *journal_claim(Journal *j,int line); // NULL, ha még nincs kész
#endif
