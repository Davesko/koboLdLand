#include "elements.h"

#include <stddef.h>

#include "fx.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

ElementId skill_element(int skill)
{
    switch (skill)
    {
        case SKILL_CHARGE: case SKILL_POWDER_KEG: case SKILL_FIREBALL: case SKILL_FLAME_WAVE: case SKILL_METEOR:
        case SKILL_FIRE_TOTEM: case SKILL_SMOKE_BOMB: case SKILL_RUNE_BURST:
            return EL_FIRE;
        case SKILL_BACKSTEP: case SKILL_ICE_LANCE: case SKILL_FROST_NOVA: case SKILL_BLIZZARD: case SKILL_MIDNIGHT:
        case SKILL_RUNE_BLOW:
            return EL_ICE;
        case SKILL_SKYBREAKER: case SKILL_PIERCE: case SKILL_VORTEX: case SKILL_LIGHTNING: case SKILL_CHAIN_BOLT:
        case SKILL_STORM: case SKILL_FAN: case SKILL_RUNE_MARK:
            return EL_STORM;
        case SKILL_POISON_ARROW: case SKILL_VENOM_EDGE: case SKILL_TOXIC_CLOUD:
            return EL_VENOM;
        case SKILL_HEAVY_STRIKE: case SKILL_SHIELD_BASH: case SKILL_SNARE_TRAP: case SKILL_SAP: case SKILL_STONE_THROW:
        case SKILL_QUAKE: case SKILL_LANDSLIDE:
            return EL_STONE;
        case SKILL_ARROW_RAIN: case SKILL_TIDE: case SKILL_ANCHOR:
            return EL_WATER;
        default:
            return EL_NONE;
    }
}

ReactionId element_pair(int a, int b)
{
    static const uint8_t pairs[ELEMENTS][ELEMENTS] = {
        [EL_FIRE] = { [EL_ICE] = REACT_STEAM, [EL_STORM] = REACT_OVERLOAD, [EL_VENOM] = REACT_FLARE,
                      [EL_STONE] = REACT_LAVA, [EL_WATER] = REACT_MIST },
        [EL_ICE] = { [EL_STORM] = REACT_CONDUCT, [EL_VENOM] = REACT_BITTER, [EL_STONE] = REACT_SHATTER,
                     [EL_WATER] = REACT_FREEZE },
        [EL_STORM] = { [EL_VENOM] = REACT_NERVE, [EL_STONE] = REACT_GROUND, [EL_WATER] = REACT_SHOCK },
        [EL_VENOM] = { [EL_STONE] = REACT_DUST, [EL_WATER] = REACT_SPILL },
        [EL_STONE] = { [EL_WATER] = REACT_MUD },
    };
    if (a <= EL_NONE || b <= EL_NONE || a >= ELEMENTS || b >= ELEMENTS)
        return REACT_NONE;
    return a < b ? pairs[a][b] : pairs[b][a];
}

const char *element_name(int element)
{
    static const char *const names[ELEMENTS] = { "", "tűz", "jég", "villám", "méreg", "kő", "víz" };
    return names[element > 0 && element < ELEMENTS ? element : 0];
}

const char *element_mark(int element)
{
    static const char *const marks[ELEMENTS] = { "", "Parázslik", "Dermedt", "Szikrázik", "Nyálkás", "Poros", "Vizes" };
    return marks[element > 0 && element < ELEMENTS ? element : 0];
}

// power: a támadás %-a. radius 0: csak őt éri. A hatás idejét és értékét is ez adja.
static const struct
{
    const char *name, *text;
    uint16_t power, frames;
    uint8_t radius, status, value, zone;
} reactions[REACTIONS] = {
    [REACT_STEAM]    = { "Gőzrobbanás!", "nagy robbanás", 130, 0, 48, STATUS_NONE, 0, ZONE_BOOM },
    [REACT_OVERLOAD] = { "Túltöltés!", "robban és kábít", 90, 40, 44, STATUS_STUN, 0, ZONE_BOOM },
    [REACT_FLARE]    = { "Lángoló méreg!", "egy célpontnak nagyon fáj", 210, 0, 0, STATUS_NONE, 0, ZONE_VENOM },
    [REACT_LAVA]     = { "Láva!", "égő folt marad utána", 50, 0, 32, STATUS_NONE, 0, ZONE_FIRE },
    [REACT_MIST]     = { "Forró gőz!", "lassít mindenkit körötte", 60, 240, 56, STATUS_SLOW, 50, ZONE_SOUL },
    [REACT_CONDUCT]  = { "Szupravezetés!", "többet sebződnek", 40, 360, 56, STATUS_MARK, 30, ZONE_BOLT },
    [REACT_BITTER]   = { "Fagyott méreg!", "alig mozdulnak", 40, 300, 48, STATUS_SLOW, 70, ZONE_VENOM },
    [REACT_SHATTER]  = { "Szilánkok!", "egy célpontnak nagyon fáj", 200, 0, 0, STATUS_NONE, 0, ZONE_SHOCK },
    [REACT_FREEZE]   = { "Jégbe fagyott!", "hosszan kábít", 30, 100, 0, STATUS_STUN, 0, ZONE_SHOCK },
    [REACT_NERVE]    = { "Idegméreg!", "kábít a közelben", 40, 60, 36, STATUS_STUN, 0, ZONE_VENOM },
    [REACT_GROUND]   = { "Földelés!", "füstöt és védelmet ad", 60, 0, 0, STATUS_NONE, 0, ZONE_SHOCK },
    [REACT_SHOCK]    = { "Áramütés!", "messzire átugrik", 95, 0, 80, STATUS_NONE, 0, ZONE_BOLT },
    [REACT_DUST]     = { "Méregpor!", "a falkát is megmérgezi", 20, 300, 64, STATUS_POISON, 0, ZONE_VENOM },
    [REACT_SPILL]    = { "Mérgezett tócsa!", "lassan ölő méreg", 20, 480, 48, STATUS_POISON, 0, ZONE_VENOM },
    [REACT_MUD]      = { "Sár!", "mindenki beleragad", 30, 300, 56, STATUS_SLOW, 65, ZONE_SHOCK },
};

const char *reaction_name(int r) { return r > 0 && r < REACTIONS ? reactions[r].name : ""; }
const char *reaction_text(int r) { return r > 0 && r < REACTIONS ? reactions[r].text : ""; }

int element_on(const HostPacket *v, int j) { return v->live.aura[j / 2] >> j % 2 * 4 & 15; }

// Vízparton vagy esőben mindenki vizes, amíg más elem nincs rajta.
static bool wet(const NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    if (air_rain(p->view.live.air, m->x, m->y))
        return true;
    if (indoor(m->y >> 4))
        return false;
    for (int k = 0; k < 4; k++)
        if (world_ground((m->x >> 4) + (k == 0) - (k == 1), (m->y >> 4) + (k == 2) - (k == 3)) == GROUND_WATER)
            return true;
    return false;
}

static void react(NetParty *p, int i, int j, ReactionId r)
{
    const ArenaMob *m = &p->view.mobs[j];
    int x = m->x, y = m->y, value = reactions[r].value;
    if (reactions[r].status == STATUS_POISON) // Pont másodpercenként
        value = fighter_attack(&p->heroes[i]) * (r == REACT_SPILL ? 30 : 22) / 100 + 1;
    p->elements.rest[j] = p->elements.kind[j] ? REACT_REST : NATURE_REST;
    p->elements.pause[i] = REACT_PAUSE;
    element_forget(p, j);
    party_event(p, i, EVENT_REACT + r);
    if (r == REACT_LAVA)
        zone_add(p, ZONE_FIRE, x, y, 32, 4 * COMBAT_FPS, i);
    else
        zone_add(p, reactions[r].zone, x, y, reactions[r].radius ? reactions[r].radius : 16, 24, i);
    if (r == REACT_GROUND)
    {
        party_mana(p, i, 15);
        fighter_add_status(&p->heroes[i], STATUS_GUARD, 35, 240);
    }
    trait_crack(p, i, j);
    if (reactions[r].radius)
        party_blast(p, i, x, y, reactions[r].radius, reactions[r].power, reactions[r].status, value, reactions[r].frames);
    else if (fighter_alive(&p->enemy[j]))
        party_blast(p, i, x, y, 1, reactions[r].power, reactions[r].status, value, reactions[r].frames);
}

void element_hit(NetParty *p, int i, int j, ElementId element)
{
    ElementBrain *b = &p->elements;
    if (element == EL_NONE || !p->view.mobs[j].kind || mob_peaceful(p->view.mobs[j].kind))
        return;
    int on = b->kind[j] ? b->kind[j] : wet(p, j) ? EL_WATER : EL_NONE;
    ReactionId r = element_pair(on, element);
    if (r && !b->rest[j] && !b->pause[i])
    {
        react(p, i, j, r);
        return;
    }
    if (r && b->kind[j])
        return; // Most nem reagálhat, de a nyom megmarad a következőnek
    b->kind[j] = element;
    b->left[j] = AURA_FRAMES;
}

void element_area(NetParty *p, int i, int x, int y, int radius, ElementId element)
{
    for (int j = 0; j < MOB_COUNT; j++)
        if (fighter_alive(&p->enemy[j]) && !mafia_calm(p, j)
            && fx_span2(x, y, p->view.mobs[j].x, p->view.mobs[j].y) <= radius * radius)
            element_hit(p, i, j, element);
}

void element_forget(NetParty *p, int j)
{
    p->elements.kind[j] = 0;
    p->elements.left[j] = 0;
}

void elements_tick(NetParty *p)
{
    ElementBrain *b = &p->elements;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        b->pause[i] -= b->pause[i] > 0;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        b->rest[j] -= b->rest[j] > 0;
        if (b->left[j] && !--b->left[j])
            b->kind[j] = 0;
        if ((p->view.sequence + j) % 8)
            continue;
        const ArenaMob *m = &p->view.mobs[j];
        int on = !m->hp || mob_peaceful(m->kind) ? 0 : b->kind[j] ? b->kind[j] : !b->rest[j] && wet(p, j) ? EL_WATER : 0;
        uint8_t *aura = &p->view.live.aura[j / 2];
        *aura = (*aura & (j % 2 ? 15 : 240)) | on << j % 2 * 4;
    }
}
