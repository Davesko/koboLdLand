// A Bányarém harca: színes előjelek, megtörhető tartás, három szakasz.
// Csak a gazda számolja. A BossView a csomag része, ebből rajzol mindenki.

#ifndef BOSS_H
#define BOSS_H

#include <stdbool.h>
#include <stdint.h>

#include "net.h"

// Hely és távolság: 16 egység egy mező.
extern int boss_home_x, boss_home_y; // A regions_init állítja be
#define BOSS_HOME_X   boss_home_x // Az út közepe a bánya szája előtt
#define BOSS_HOME_Y   boss_home_y
#define BOSS_POISE    1000
#define BOSS_BROKEN   300  // Képkocka: ennyi ideig fekszik kiütve
#define BOSS_HIT_R    26   // Sárga: a csákány köre
#define BOSS_SHARE_R  40   // Lila: ebben a körben oszlik meg a sebzés

#define CART_WARNING  90   // Remegő sínek
#define CART_RUN      72
#define CART_TOP      (BOSS_HOME_Y - 112)  // A csille útja a bányából délre
#define CART_BOTTOM   (BOSS_HOME_Y + 112)
#define CART_BOSS     128  // A BossBrain.cart_hit bitje
#define CART_HALF     14   // A sáv fél szélessége

typedef enum
{
    BOSS_SLEEP,
    BOSS_CHASE,
    BOSS_WINDUP,  // attack: melyik, timer: mennyi van hátra
    BOSS_RECOVER, // Ütés után kifújja magát, a tartása kétszer annyit veszít
    BOSS_DOWN,    // Megtört a tartása
} BossState;

typedef enum
{
    ATTACK_NONE,
    ATTACK_YELLOW, // Kitérni
    ATTACK_RED,    // Félbeszakítani: kábítással vagy képességgel
    ATTACK_PURPLE, // Összeállni
} BossAttack;

typedef struct
{
    uint8_t state, attack, phase, target;
    uint16_t timer, span; // Hátralévő és teljes idő
    uint16_t mark_x, mark_y;
    uint16_t poise;
    uint16_t cart;        // 0: nincs. CART_RUN felett még csak a sín remeg.
    uint8_t need;         // Hány játékos képessége kell még a félbeszakításhoz
    uint8_t broken;       // Számlálók: a változásukból látja a kliens az eseményt
    uint8_t landed;
    uint8_t dodged[NET_MAX_PLAYERS]; // Tökéletes kitérések játékosonként
} BossView;

// A gazda saját állapota, nem megy át a hálózaton.
typedef struct
{
    uint16_t red_wait, purple_wait, cart_wait, idle, respawn;
    uint16_t fury;     // Ennyi ideig vad a rontott ének után
    uint8_t ashamed;   // Akiknek a rontása már számított
    uint16_t alone;    // Ennyi ideje nincs élő játékos a közelben
    uint8_t chain;     // Hátralévő gyors ütések
    uint8_t players;   // Hányan vannak harcban
    uint8_t hitters;   // Kik szakították már félbe a pirosat
    uint8_t cart_hit;  // Kit ütött el már ez a csille. A CART_BOSS a Bányarém.
} BossBrain;

struct NetParty;

void boss_spawn(struct NetParty *party);
void boss_tick(struct NetParty *party);
// Az i. játékos eltalálta. skill: képességgel, nem alaptámadással.
void boss_struck(struct NetParty *party, int i, bool skill);
bool boss_fighting(const BossView *boss);
int boss_cart_y(int cart); // A csille helye a sávon

#endif
