// Elemek: a legtöbb képességnek eleme van, és nyomot hagy azon, akit eltalál. Ha egy
// másik elem éri, a kettő reagál. Vizet a természet is ad: aki esőben vagy vízparton áll,
// az vizes. A gazda számol, a nyomokat a LiveView.aura viszi.

#ifndef ELEMENTS_H
#define ELEMENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "content.h"
#include "camps.h"
#include "net.h"

typedef enum
{
    EL_NONE, EL_FIRE, EL_ICE, EL_STORM, EL_VENOM, EL_STONE, EL_WATER, ELEMENTS
} ElementId;

typedef enum
{
    REACT_NONE,
    REACT_STEAM,    // tűz + jég
    REACT_OVERLOAD, // tűz + villám
    REACT_FLARE,    // tűz + méreg
    REACT_LAVA,     // tűz + kő
    REACT_MIST,     // tűz + víz
    REACT_CONDUCT,  // jég + villám
    REACT_BITTER,   // jég + méreg
    REACT_SHATTER,  // jég + kő
    REACT_FREEZE,   // jég + víz
    REACT_NERVE,    // villám + méreg
    REACT_GROUND,   // villám + kő
    REACT_SHOCK,    // villám + víz
    REACT_DUST,     // méreg + kő
    REACT_SPILL,    // méreg + víz
    REACT_MUD,      // kő + víz
    REACTIONS
} ReactionId;

#define AURA_FRAMES 480 // Ennyi ideig marad rajta az elem
#define REACT_REST  150 // Ugyanazon a szörnyön két reakció közt
#define NATURE_REST 330 // Ha a vizet az eső vagy a part adta: az ingyen van, ezért ritkább
#define REACT_PAUSE 30  // Egy játékos két reakciója közt: egy körbe csapás ne robbanjon ötször

typedef struct
{
    uint16_t left[MOB_COUNT];
    uint16_t rest[MOB_COUNT];
    uint8_t kind[MOB_COUNT];
    uint8_t pause[NET_MAX_PLAYERS];
} ElementBrain;

struct NetParty;
struct HostPacket;

ElementId skill_element(int skill);
ReactionId element_pair(int a, int b);
const char *element_name(int element);
const char *element_mark(int element);   // Ami a célpont tábláján áll: "Vizes"
const char *reaction_name(int reaction);
const char *reaction_text(int reaction);

int element_on(const struct HostPacket *v, int mob); // Minden gépen: a szörnyön lévő elem
void element_hit(struct NetParty *p, int i, int j, ElementId element);
void element_area(struct NetParty *p, int i, int x, int y, int radius, ElementId element);
void element_forget(struct NetParty *p, int j);
void elements_tick(struct NetParty *p);

#endif
