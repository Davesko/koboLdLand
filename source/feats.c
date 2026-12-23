#include "feats.h"

#include "fx.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

static int near2(int x, int y, int a, int b) { return (x - a) * (x - a) + (y - b) * (y - b); }

bool feat_leaps(int kind) { return mob_habits(kind) == MOB_SLIME || mob_habits(kind) == MOB_LYNX; }
bool feat_howls(int kind) { return mob_habits(kind) == MOB_WOLF || mob_habits(kind) == MOB_RIMEWOLF; }
bool feat_shelled(int kind) { return mob_habits(kind) == MOB_SCARAB; }
bool feat_flees(int kind) { return kind == MOB_MOLE || mob_peaceful(kind); }

bool feat_howling(const ArenaMob *m)
{
    return m->warning && m->span == HOWL_SPAN && feat_howls(m->kind);
}

int feat_radius(const ArenaMob *m)
{
    if (feat_leaps(m->kind) && m->span == LEAP_SPAN)
        return 25;
    if (mob_habits(m->kind) == MOB_PUFFER && m->span == FUSE_SPAN)
        return 46;
    return mob_reach(m->kind);
}

static bool standable(int x, int y)
{
    GroundId g = world_ground(x >> 4, y >> 4);
    return g != GROUND_WATER && g != GROUND_LAVA && !sanctuary(habitat(x >> 4, y >> 4));
}

static void warn(ArenaMob *m, int span) { m->warning = m->span = span; }

// Hova jöhet a hívott társ: kazamatában és eseménynél egy kidőlt helyére, a nyílt
// világban bárhova. Ha nincs hely, nem vonyít.
static int free_place(NetParty *p, int j)
{
    uint8_t slot;
    if (p->camps.camp[j] >= 0)
        return camps_room(p, p->area >= 0 ? WAVE_COUNT : 0, 1, &slot) ? slot : -1;
    // Eseménynél a kölcsönkapott helyek egyike, kazamatában a hullámé.
    int first = p->camps.camp[j] == CAMP_LENT ? p->happen.first : 0;
    for (int k = first; k < first + HAPPEN_PACK; k++)
    {
        if (k != j && !p->view.mobs[k].hp)
            return k;
    }
    return -1;
}

// Öt mezővel odébb bukkan fel, a szabad irányok közül a játékostól legtávolabbin.
static bool blink(NetParty *p, int j, int target)
{
    static const int8_t ways[8][2] = { { 0, 80 }, { 57, 57 }, { 80, 0 }, { 57, -57 },
                                       { 0, -80 }, { -57, -57 }, { -80, 0 }, { -57, 57 } };
    ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[target];
    int best = -1, far = 48 * 48;
    for (int k = 0; k < 8; k++)
    {
        int x = m->x + ways[k][0], y = m->y + ways[k][1], d = near2(x, y, a->x, a->y);
        if (d <= far || !standable(x, y) || near2(x, y, p->minds[j].home_x, p->minds[j].home_y) > 160 * 160)
            continue;
        best = k;
        far = d;
    }
    if (best < 0)
        return false;
    int32_t x = (m->x + ways[best][0]) * 256, z = (m->y + ways[best][1]) * 256;
    world_push_out(&x, &z, FX(0.25));
    m->x = x >> 8;
    m->y = z >> 8;
    return true;
}

bool feat_hunt(NetParty *p, int j, int target, int distance)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    if (mind->rest)
        mind->rest--;
    if (feat_howls(m->kind) && !mind->tricked && m->hp * 2 < m->max_hp && free_place(p, j) >= 0)
    {
        mind->tricked = true;
        warn(m, HOWL_SPAN);
        return true;
    }
    if (mob_habits(m->kind) == MOB_SANDMAGE && !mind->rest && distance < 30 * 30 && blink(p, j, target))
    {
        mind->rest = BLINK_REST; // Közben utol lehet érni
        p->swing[j] = 50;
        return true;
    }
    if (feat_leaps(m->kind) && !p->swing[j] && distance <= LEAP_RANGE * LEAP_RANGE)
    {
        feat_windup(p, j, target);
        return true;
    }
    return false;
}

void feat_windup(NetParty *p, int j, int target)
{
    ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[target];
    p->minds[j].face = fx_heading(a->x - m->x, a->y - m->y);
    if (feat_shelled(m->kind))
        warn(m, SHELL_SPAN);
    else if (feat_leaps(m->kind) && standable(a->x, a->y))
    {
        // Már az érkezési helyén számít, a rajzolón a teste csak a végén ér oda.
        m->x = a->x;
        m->y = a->y;
        warn(m, LEAP_SPAN);
    }
    else
        warn(m, mob_reach(m->kind) > 27 ? 42 : 32);
}

bool feat_finish(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    if (m->span != HOWL_SPAN || !feat_howls(m->kind))
        return false;
    int slot = free_place(p, j);
    if (slot < 0)
        return true;
    const MobBrain old = p->minds[j];
    int target = p->target[j];
    party_place_mob(p, slot, mob_base(m->kind), mob_level(m), old.home_x, old.home_y);
    if (p->camps.camp[j] >= 0) // A táborral együtt alszik el, de nem lakik ott
    {
        p->camps.camp[slot] = p->camps.camp[j];
        p->camps.member[slot] = CAMP_CALLED;
    }
    // Aki hívásra jött, az nem hív tovább.
    p->minds[slot].leashed = old.leashed;
    p->minds[slot].tricked = true;
    p->minds[slot].state = MOB_HUNT;
    p->target[slot] = target;
    return true;
}

void feat_hit(NetParty *p, int j, int i)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    NetReward *r = &p->view.rewards[i];
    if (mob_habits(m->kind) == MOB_SCORPION)
        fighter_add_status(&p->heroes[i], STATUS_POISON, 1 + fighter_attack(&p->enemy[j]) / 8, 240);
    if (mob_habits(m->kind) != MOB_GOOSE)
        return;
    // A behajtó liba szó szerint veszi a munkáját.
    int take = 2 + mob_level(m) / 3;
    if (take > r->garas)
        take = r->garas;
    if (!take || mind->purse + take > 250)
        return;
    r->garas -= take;
    mind->purse += take;
    mind->robbed = i;
    party_event(p, i, EVENT_ROB);
}

void feat_refund(NetParty *p, int j)
{
    MobBrain *mind = &p->minds[j];
    NetReward *r = &p->view.rewards[mind->robbed];
    if (mind->purse && p->view.players[mind->robbed].id)
        r->garas = fx_clamp(r->garas + mind->purse, 0, GARAS_MAX);
    mind->purse = 0;
}

int feat_guard(NetParty *p, int i, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[i];
    if (!feat_shelled(m->kind) || p->enemy[j].statuses[STATUS_STUN].frames_left)
        return 100;
    if (!m->warning)
        return 75;
    int turn = ((fx_heading(a->x - m->x, a->y - m->y) - p->minds[j].face + 16384) & 32767) - 16384;
    bool behind = turn > 8600 || turn < -8600;
    party_event(p, i, behind ? EVENT_BEHIND : EVENT_SHELL);
    return behind ? 220 : 35;
}

bool feat_lit(const NetParty *p, int j)
{
    return mob_habits(p->view.mobs[j].kind) == MOB_PUFFER && p->minds[j].tricked;
}

bool feat_cling(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    Fighter *f = &p->enemy[j];
    if (mob_habits(m->kind) != MOB_PUFFER)
        return false;
    if (!p->minds[j].tricked)
    {
        if (f->hp > 0)
            return false;
        p->minds[j].tricked = true;
        warn(m, FUSE_SPAN);
    }
    // Amíg ég a kanóc, semmi nem oltja el.
    f->hp = 1;
    for (int k = 0; k < STATUS_COUNT; k++)
        f->statuses[k] = (StatusEffect){ 0 };
    return true;
}
