// Az élő világ: időnként történik valami a játékosok közelében. Kocsmai verekedés,
// karavántámadás, kóborló óriás, az éjféli kereskedő, libahad vagy kincsvakond.
// A karavánt két hullám után el is kell kísérni, félúton lesben állnak. Egyszerre egy esemény
// van, a gazda számolja, a szörnyei egy lefoglalt táborhelyen élnek.

#ifndef EVENTS_H
#define EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#define HAPPEN_PACK 3 // Ennyi szörnye lehet egyszerre

typedef enum { HAPPEN_NONE, HAPPEN_BRAWL, HAPPEN_CARAVAN, HAPPEN_GIANT, HAPPEN_MERCHANT, HAPPEN_GEESE,
               HAPPEN_MOLE, HAPPENS } HappenKind;
typedef enum { HAPPEN_CALL, HAPPEN_RUN, HAPPEN_ROLL, HAPPEN_WON, HAPPEN_LOST } HappenState;

typedef struct
{
    uint8_t kind, state;
    uint8_t wave;    // Ennyi hullám van meg
    uint8_t life;    // A karaván állapota, százalék
    uint8_t left;    // Másodperc / 2
    uint8_t serial;  // Minden eseménnyel nő, a kereskedő kínálata is ebből jön
    uint16_t x, y;   // 16 egység egy mező
} HappenView;

// Nem megy át a hálózaton.
typedef struct
{
    uint8_t first;  // Az első lefoglalt szörnyhely, 0: egyik sem
    uint8_t clock;
    uint16_t wait;  // Másodperc a következőig
    uint16_t left;  // Másodperc a végéig
    uint16_t goal_x, goal_y;
    // A karaván útja és ami megvan belőle egységben. 0: nem fér el, egy helyben marad.
    uint16_t road, done;
    uint16_t from_x, from_y;
    int8_t way_x, way_y;
    uint8_t step;
    uint8_t sold[4]; // Játékosonként a már megvett sorok bitjei
} HappenBrain;

#define HAPPEN_WAVES  3
#define HAPPEN_ESCORT (7 * 16) // A karaván csak akkor indul, ha van mellette valaki
#define MERCHANT_ROWS 4
#define MERCHANT_NEAR 40 // Ennyin belül lehet nála vásárolni

struct NetParty;

void events_reset(struct NetParty *p);
void events_tick(struct NetParty *p);
bool events_start(struct NetParty *p, HappenKind kind, int who); // Hamis, ha most nincs rá hely
void events_buy(struct NetParty *p, int i, int row);
int merchant_price(int row);
int merchant_paint(int serial); // A mai ritka festék
const char *happen_name(int kind);

#endif
