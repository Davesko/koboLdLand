// Festék és festett páncél. Egy tárgynak öt oldala van, mindegyik 16x16
// képpont, képpontonként 4 bit: 0 a festetlen, 1-15 egy festék. A rajzok a kobold
// saját festődobozában vannak, a tárgy csak a helyük számát viszi (item_paint).
// Csak adat és szabály, a rajzasztal képernyője a paint_ui.

#ifndef PAINT_H
#define PAINT_H

#include "loot.h"

#define PAINT_COLORS 16
#define PAINT_SIDE   16
#define PAINT_ROW    (PAINT_SIDE / 2)
#define PAINT_FACE   (PAINT_SIDE * PAINT_ROW)
#define PAINT_FACES  5
#define PAINT_BYTES  (PAINT_FACES * PAINT_FACE)
#define PAINT_JAR    64  // Ennyi képpontra elég egy tégely
#define PAINT_MAX    9999

// Amit festeni lehet, a kobold koordinátáiban megegyezik a rajzoló sorrendjével.
enum { PAINT_HEAD, PAINT_BODY, PAINT_HANDS, PAINT_LEGS, PAINT_SHIELD, PAINT_PLACES };
enum { FACE_FRONT, FACE_BACK, FACE_RIGHT, FACE_LEFT, FACE_EXTRA }; // Az utolsó tárgyanként más

typedef struct
{
    const char *name;
    uint16_t color;  // RGB15
    uint8_t rarity;  // RARITY_
    uint8_t price;   // Egy tégely ára, 0: nem kapható, csak zsákmány
} PaintDef;
extern const PaintDef paint_defs[PAINT_COLORS]; // A 0. a festetlen

// A mentés része.
typedef struct
{
    uint16_t stock[PAINT_COLORS]; // Képpontban
    uint8_t art[ITEM_ART_MAX][PAINT_BYTES];
} PaintBox;
_Static_assert(sizeof(PaintBox) == 32 + 12 * 640, "A PaintBox mérete a mentés része");
extern PaintBox paint_mine;

int paint_place(const Item *item);              // PAINT_ vagy -1
SlotId paint_slot(int place);
const char *paint_face_name(int place, int face);

const uint8_t *paint_art(const Item *item);     // A saját tárgyam rajza, vagy NULL
const uint8_t *paint_art_in(const PaintBox *box, const Item *item);
// Szabad rajzhely sorszáma 1-től, vagy 0. Amelyik rajzra egy tárgy sem mutat, az szabad.
int paint_free(const Item *worn, const Item *bag, int bag_size);
int paint_get(const uint8_t *art, int face, int x, int y);
void paint_put(uint8_t *art, int face, int x, int y, int color);
bool paint_blank(const uint8_t *art);

// Ennyi festék kell a before állapotból a now állapothoz. A lekapart nem jár vissza.
void paint_cost(const uint8_t *before, const uint8_t *now, uint16_t cost[PAINT_COLORS]);
bool paint_enough(const uint8_t *before, const uint8_t *now, int color);
// Összefüggő folt kiöntése, amíg futja a festékből.
void paint_fill(const uint8_t *before, uint8_t *now, int face, int x, int y, int color);
// Elhasználja a festéket, és a tárgyhoz köti a rajzot. A gazdátlan rajzok helyét
// újra kiadja, ehhez kell minden tárgya. Hamis, ha nincs hely vagy festék.
bool paint_commit(Item *item, const uint8_t *now, const Item *worn, const Item *bag, int bag_size);

int paint_add(int color, int amount);           // Amennyi belefért
void paint_starter(PaintBox *box);              // Az új kobold tégelyei
// Egy megölt ellenfél festéke. rank: 0 közönséges, 1 óriás, 2 csarnok ura.
int paint_loot(Rng *rng, int rank);             // Festék vagy 0

#endif
