// A csarnokok urainak saját trükkje. A csapásaik (hall.h) között jön, mindegyiké
// más, és mindegyikre más a jó válasz. Csak a gazda számol.
// A helyek a csarnok közepétől mérve, 16 egység egy mező.

#ifndef TRICKS_H
#define TRICKS_H

#include <stdbool.h>
#include <stdint.h>

#include "net.h"

typedef enum
{
    TRICK_NONE,
    TRICK_EGGS,    // Spóraanya: taposd el, különben őt gyógyítják
    TRICK_POOLS,   // Üllőkirály: olvadt vas a talpad alatt
    TRICK_HUSH,    // Dérkántor: a csendben ne mozdulj
    TRICK_CURRENT, // Zúgó: a víz a fal felé sodor
    TRICK_BOMB,    // Izzóőr: vidd hozzá, vagy vidd távol a többiektől
    TRICK_BEAM,    // Holdfaló: maradj a vándorló holdfényben
    TRICK_TOLL,    // Fővámos: fizess a köveknél, különben behajtja
    TRICK_GEESE,   // Gúnár: libafutam, állj üres sávba
    TRICK_SHRINK,  // Záróra: szűkül a kör
    TRICK_RINGS,   // Kongó: gurulj át a hangon
    TRICK_BASIN,   // Sómaró: mindenki mossa le a sót
    TRICK_RAY,     // Szilánkúr: forgó fénysugár
    TRICK_COUNT,
} TrickId;

#define TRICK_SPOTS   4
#define EGG_R         16
#define POOL_R        26
#define BOMB_R        52
#define BEAM_R        44
#define SHRINK_FROM   170
#define SHRINK_TO     52
#define RING_SPEED    2   // Egység képkockánként
#define RAY_R         11
#define RAY_INNER     26
#define LANES         5
#define LANE_W        72
#define GOOSE_WARN    84  // Ennyi ideig csak a sáv látszik
#define HUSH_WARN     100
#define CURRENT_EDGE  104 // Ezen túl éget a fal

typedef struct
{
    uint8_t kind;
    uint8_t taken;  // Bitek: kész helyek, kész játékosok vagy veszélyes sávok
    uint8_t who;    // A bomba vivője
    uint8_t turn;   // A sugár és a fénykör kezdő szöge, 256 a teljes kör
    uint16_t left, span;
    int8_t spots[TRICK_SPOTS][2]; // 2 egységenként
} TrickView;

typedef struct
{
    uint16_t wait;
    uint16_t hit;   // Akiket ez a gyűrű vagy liba már eltalált
    int16_t still[NET_MAX_PLAYERS][2]; // Hol állt, amikor csend lett
} TrickBrain;

struct NetParty;

TrickId trick_of(int kind);           // A csarnok urának trükkje
void tricks_reset(struct NetParty *p);
void tricks_tick(struct NetParty *p); // Amíg a főellenség él
bool trick_quiet(const TrickView *t); // A főellenség is kivár
const char *trick_text(const TrickView *t, int local); // Teendő, vagy NULL

// A mozgó részek helye a hátralévő időből: a gazda és a rajz ugyanezt számolja.
void trick_beam(const TrickView *t, int left, int *x, int *z);
int trick_shrink(const TrickView *t, int left);
int trick_ring(const TrickView *t, int left);  // Sugár, vagy -1
int trick_goose(const TrickView *t, int left); // A libasor x helye, vagy a jelzés alatt -999
int trick_ray(const TrickView *t, int left);   // Szög, 32768 a teljes kör
// Ennyivel tolja a helyi játékost képkockánként, 20.12-es mezőben.
bool trick_push(const TrickView *t, int32_t *x, int32_t *z);

#endif
