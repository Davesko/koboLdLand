// A kasztok küldetéssora: hat lépés Hatszoros Hugónál, kasztonként más. A
// játékos gépe vezeti, a jutalmat a gazda adja, lásd craft_net.c. A harmadik és
// a hatodik lépés tárgya máshonnan nem szerezhető meg.

#ifndef CALLING_H
#define CALLING_H

#include <stdbool.h>
#include <stdint.h>

#define CALLING_STEPS 6
#define CALLING_RANGE 200 // Ennyin belül kell ellenfél, hogy a képesség számítson

typedef enum
{
    CALLING_KILL,  // what: MOB_
    CALLING_CAST,  // what: SKILL_, csak ellenfél közelében
    CALLING_COMBO, // A többinél a what 0
    CALLING_DODGE,
    CALLING_BREAK,
} CallingType;

typedef struct
{
    uint8_t class_id, type, what, count;
    const char *title, *story[2];
} CallingDef;

// A mentés része.
typedef struct
{
    uint8_t step;  // Ennyi van készen
    uint8_t taken; // 1: a következőt elvállalta
    uint8_t count;
    uint8_t spare;
} Calling;

extern Calling calling_mine;
extern bool calling_room; // Van szabad hely a táskában

const CallingDef *calling_def(int class_id, int step); // NULL: nincs több
int calling_level(int step); // Ettől a szinttől kapható
int calling_garas(int step);
int calling_xp_pct(int step); // A következő szinthez kellő XP százaléka
int calling_prize(int class_id, int step); // Ezt a tárgyat adja, vagy 0
int calling_rarity(int step);

void calling_clean(Calling *c, int class_id);
void calling_note(int class_id, int type, int what); // Történt valami
void calling_event(int class_id, int event);         // EVENT_ a net_party.h-ból
bool calling_ready(const Calling *c, int class_id);
bool calling_offered(const Calling *c, int class_id, int level);
void calling_finish(Calling *c, int class_id);
void calling_goal(const CallingDef *def, char *out, int size);
const char *calling_target(const CallingDef *def); // A képernyőre ui_name() kell köré, vagy ""
void calling_reward(int class_id, int step, char *out, int size);

#endif
