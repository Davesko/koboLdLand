#include "craft_net.h"

#include <string.h>

#include "net_party.h"
#include "pets.h"
#include "shops.h"

static int near2(int x, int y, int a, int b)
{
    return (x - a) * (x - a) + (y - b) * (y - b);
}

static void set_taken(NetParty *p, int node, bool taken)
{
    uint8_t *byte = &p->view.craft.taken[node >> 3];
    *byte = taken ? *byte | 1 << (node & 7) : *byte & ~(1 << (node & 7));
}

// --- Amit a játékos kap ------------------------------------------------------

void craft_haul(NetParty *p, int i, int kind, int n)
{
    Haul *queue = p->craft.queue[i];
    for (int k = 0; k < HAUL_QUEUE; k++)
    {
        if (queue[k].kind == kind && queue[k].n && n && queue[k].n + n <= STACK_MAX)
        {
            queue[k].n += n;
            return;
        }
        if (!queue[k].kind)
        {
            queue[k] = (Haul){ kind, n };
            return;
        }
    }
}

// Egyenként adja át, mert a csomag csak másodpercenként néhányszor megy el.
static void deliver(NetParty *p, int i)
{
    CraftSeat *seat = &p->view.craft.seats[i];
    Haul *queue = p->craft.queue[i];
    if (p->craft.queue_wait[i])
    {
        p->craft.queue_wait[i]--;
        return;
    }
    if (!queue[0].kind)
        return;
    seat->haul[seat->hauls % HAULS] = queue[0];
    seat->hauls++;
    memmove(queue, queue + 1, (HAUL_QUEUE - 1) * sizeof(Haul));
    queue[HAUL_QUEUE - 1] = (Haul){ 0 };
    p->craft.queue_wait[i] = 16;
}

void craft_loot(NetParty *p, int i, int kind)
{
    static const struct { uint8_t mob, mat, pct; } drops[] = {
        { MOB_WOLF, MAT_HIDE, 70 }, { MOB_SLIME, MAT_SLIME, 65 }, { MOB_SPORE, MAT_SLIME, 45 },
        { MOB_SPORE, MAT_SPOTCAP, 40 }, { MOB_REEF_CRAB, MAT_BONE, 45 }, { MOB_REEF_CRAB, MAT_HIDE, 45 },
        { MOB_EMBER, MAT_EMBER_ORE, 40 }, { MOB_LAVA_GIANT, MAT_LAVAEYE, 100 }, { MOB_LAVA_GIANT, MAT_THICKHIDE, 80 },
        { MOB_LYNX, MAT_THICKHIDE, 70 }, { MOB_WARDEN_ICE, MAT_FROSTGLASS, 100 }, { MOB_GOOSE, MAT_FEATHER, 90 },
        { MOB_BONES, MAT_BONE, 90 }, { MOB_MINE_BRUTE, MAT_GOLDNUGGET, 100 },
        { MOB_SHADE, MAT_DUST2, 60 }, { MOB_MAGMA, MAT_THICKHIDE, 60 }, { MOB_MAGMA, MAT_EMBER_ORE, 30 },
        { MOB_FROST, MAT_FROSTGLASS, 45 }, { MOB_WISP, MAT_DUST3, 60 }, { MOB_WILD_PIANO, MAT_GOLDNUGGET, 40 },
        { MOB_WILD_PIANO, MAT_BONE, 100 }, { MOB_STUB, MAT_DUST4, 100 }, { MOB_STUB, MAT_ASHBLOOM, 80 },
        { MOB_STUMP, MAT_SPOTCAP, 45 }, { MOB_STUMP, MAT_HIDE, 35 }, { MOB_SCORPION, MAT_THICKHIDE, 65 },
        { MOB_PUFFER, MAT_SLIME, 80 }, { MOB_PUFFER, MAT_DUST2, 35 }, { MOB_BAT, MAT_HIDE, 60 },
        { MOB_BAT, MAT_EMBER_ORE, 25 }, { MOB_ANGLER, MAT_FROSTGLASS, 30 }, { MOB_ANGLER, MAT_BONE, 60 },
    };
    int prof = p->view.players[i].craft & 15;
    for (unsigned k = 0; k < sizeof(drops) / sizeof(drops[0]); k++)
        if (drops[k].mob == kind && rng_chance(&p->rng, drops[k].pct, 100))
            craft_haul(p, i, drops[k].mat, craft_master_of(prof, craft_material(drops[k].mat)->group) ? 2 : 1);
    bool great = boss_kind(kind) || kind == MOB_MINE_BRUTE;
    if (great)
        craft_haul(p, i, MAT_BOSSHEART, 1);
    if (rng_chance(&p->rng, great ? 50 : 4, 100))
        craft_haul(p, i, MAT_SCROLL, 1);
}

static void gather(NetParty *p, int i, int index, int hits)
{
    const Node *node = node_at(index);
    const PlayerPacket *a = &p->view.players[i];
    if (!node || near2(a->x, a->y, node->x * 16 + 8, node->z * 16 + 8) > 48 * 48)
        return;
    if (node->group == GROUP_CHEST)
    {
        // Láda: garas, egy biztos tárgy, és némi anyag a tájról.
        if (craft_node_taken(&p->view.craft, index))
            return;
        set_taken(p, index, true);
        p->craft.node_rest[index] = CHEST_REST;
        NetReward *r = &p->view.rewards[i];
        int coins = r->garas + 60 + r->progress.level * 8 + rng_range(&p->rng, 0, 90);
        r->garas = coins > GARAS_MAX ? GARAS_MAX : coins;
        Item item = { 0 };
        for (int k = 0; k < 40 && !item.base_id; k++)
            loot_roll(&p->rng, content_mob(node->tier > 1 ? MOB_WARDEN_ICE : MOB_LAVA_GIANT), r->progress.level,
                      r->progress.class_id, &item);
        if (item.base_id)
            party_give(p, i, &item);
        craft_haul(p, i, craft_gathered(rng_range(&p->rng, 0, GATHER_GROUPS - 1), node->tier), 2);
        return;
    }
    bool chest = node->group == GROUP_NONE;
    int kind = chest ? MAT_NOTE : craft_gathered(node->group, node->tier);
    if (craft_node_taken(&p->view.craft, index))
    {
        craft_haul(p, i, kind, 0); // Más gyorsabb volt
        return;
    }
    set_taken(p, index, true);
    p->craft.node_rest[index] = chest ? CHEST_REST : NODE_REST;
    if (hits > 3) hits = 3;
    int n = chest ? 1 : 1 + (hits + 1) / 2;
    if (!chest && craft_master_of(a->craft & 15, node->group))
    {
        n *= 2;
        if (hits == 3 && rng_chance(&p->rng, 1, 5))
            craft_haul(p, i, craft_rare(node->group), 1);
    }
    craft_haul(p, i, kind, n);
}

// --- Készletek ---------------------------------------------------------------

int craft_blast_radius(int good)
{
    return good == G_PETARD ? 36 : good == G_ROCKET ? 72 : 56;
}

void craft_boost(const CraftSeat *seat, Stats *stats)
{
    const uint8_t active[] = { seat->brew, seat->meal, seat->trip };
    static const uint8_t all[] = { STAT_ATTACK, STAT_ARMOR, STAT_HP, STAT_MANA };
    Stats base = *stats;
    for (int k = 0; k < 3; k++)
    {
        const GoodDef *g = craft_good(active[k]);
        if (!g)
            continue;
        if (g->effect == STAT_CRIT)
            stats->value[STAT_CRIT] += g->value;
        else if (g->effect != STAT_COUNT)
            stats->value[g->effect] += base.value[g->effect] * g->value / 100;
        else
            for (unsigned s = 0; s < sizeof(all); s++)
                stats->value[all[s]] += base.value[all[s]] * g->value / 100;
    }
}

static void feed(NetParty *p, int i, int good)
{
    p->view.craft.seats[i].meal = good;
    p->craft.meal[i] = craft_good(good)->seconds * 60;
    party_refresh(p, i);
}

static void use(NetParty *p, int i, int good)
{
    const GoodDef *g = craft_good(good);
    NetReward *r = &p->view.rewards[i];
    CraftSeat *seat = &p->view.craft.seats[i];
    const PlayerPacket *a = &p->view.players[i];
    Fighter *hero = &p->heroes[i];
    if (!g || g->kind >= GOOD_GEM || !fighter_alive(hero) || r->potion_wait)
        return;
    switch (g->kind)
    {
        case GOOD_HEAL:
            fighter_heal(hero, hero->stats.value[STAT_HP] * g->value / 100);
            break;
        case GOOD_SMOKE:
            party_mana(p, i, g->value);
            break;
        case GOOD_BREW:
            seat->brew = good;
            p->craft.brew[i] = g->seconds * 60;
            party_refresh(p, i);
            break;
        case GOOD_TRIP:
            seat->trip = good;
            p->craft.trip[i] = g->seconds * 60;
            party_refresh(p, i);
            break;
        case GOOD_MEAL:
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
            {
                const PlayerPacket *b = &p->view.players[k];
                if (b->id && b->zone == p->view.zone && fighter_alive(&p->heroes[k])
                    && near2(a->x, a->y, b->x, b->y) <= 160 * 160)
                    feed(p, k, good);
            }
            break;
        case GOOD_OIL:
            seat->oil = good;
            p->craft.oil[i] = g->seconds * 60;
            break;
        case GOOD_BOMB:
            party_throw(p, i, CAST_GOOD + good, craft_blast_radius(good), g->value);
            break;
        case GOOD_GADGET:
            seat->gadget = good;
            seat->gadget_x = a->x;
            seat->gadget_y = a->y;
            p->craft.gadget[i] = g->seconds * 60;
            break;
    }
    r->potion_wait = craft_bomb_wait(good);
}

static int nearest_mob(const NetParty *p, int x, int y, int range)
{
    int best = range * range + 1, found = -1;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        int d = near2(x, y, m->x, m->y);
        if (fighter_alive(&p->enemy[j]) && d < best)
        {
            best = d;
            found = j;
        }
    }
    return found;
}

static void gadget_tick(NetParty *p, int i)
{
    CraftSeat *seat = &p->view.craft.seats[i];
    const GoodDef *g = craft_good(seat->gadget);
    if (!g)
        return;
    int x = seat->gadget_x, y = seat->gadget_y, left = --p->craft.gadget[i];
    bool spent = !left;
    if (seat->gadget == G_TRAP)
    {
        if (nearest_mob(p, x, y, 18) >= 0)
        {
            party_blast(p, i, x, y, 24, 60, STATUS_STUN, 0, g->value);
            spent = true;
        }
    }
    else if (seat->gadget == G_STOVE)
    {
        if (left % 60 == 0)
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
                if (p->view.players[k].id && near2(x, y, p->view.players[k].x, p->view.players[k].y) <= 72 * 72)
                    fighter_heal(&p->heroes[k], p->heroes[k].stats.value[STAT_HP] * g->value / 100);
    }
    else if (left % 50 == 0)
    {
        int j = nearest_mob(p, x, y, 104);
        if (j >= 0)
            party_blast(p, i, p->view.mobs[j].x, p->view.mobs[j].y, 6, g->value, STATUS_NONE, 0, 0);
    }
    if (spent)
    {
        seat->gadget = 0;
        p->craft.gadget[i] = 0;
    }
}

// --- Csere és fizetés --------------------------------------------------------

static bool friend_near(const NetParty *p, int i, int to)
{
    return to < NET_MAX_PLAYERS && to != i && p->view.players[to].id;
}

bool craft_act(NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    NetReward *r = &p->view.rewards[i];
    int to = a->arg2 & 3;
    switch (a->action)
    {
        case USE:
            use(p, i, a->arg);
            return true;
        case GATHER:
            gather(p, i, a->arg | a->arg2 >> 2 << 8, a->arg2 & 3);
            return true;
        case PAY:
        {
            int price = a->arg | a->arg2 << 8;
            r->garas = r->garas > price ? r->garas - price : 0;
            return true;
        }
        case GIFT:
            // Üres kézzel nem ajándékoz: a feladó gépe már levonta.
            if (friend_near(p, i, to) && (craft_material(a->arg) || craft_good(a->arg - GOOD_BASE)) && a->arg2 >> 2)
                craft_haul(p, to, a->arg, a->arg2 >> 2);
            return true;
        case GIVE:
            if (friend_near(p, i, to) && item_valid(&a->hand))
                party_give(p, to, &a->hand);
            return true;
        case BUY:
        {
            Item item = shop_item(a->arg, a->arg2);
            int price = item.base_id ? shop_price(&item) : 0;
            if (price && r->garas >= price && r->progress.level >= item.level && party_give(p, i, &item))
                r->garas -= price;
            return true;
        }
        case ADOPT:
        {
            // A szintet a vevő gépe nézi, mert az tudja, próbán vagyunk-e.
            const MountDef *mount = mount_def(a->arg >> 4);
            const PetDef *pet = pet_def(a->arg & 15);
            int price = mount ? mount->price : pet ? pet->price : 0;
            if (r->garas >= price)
                r->garas -= price;
            return true;
        }
        default:
            return false;
    }
}

void craft_leave(NetParty *p, int i)
{
    p->view.craft.seats[i] = (CraftSeat){ 0 };
    memset(p->craft.queue[i], 0, sizeof(p->craft.queue[i]));
    p->craft.brew[i] = p->craft.meal[i] = p->craft.trip[i] = p->craft.oil[i] = 0;
    p->craft.gadget[i] = 0;
    p->craft.queue_wait[i] = 0;
}

static uint8_t steps(uint32_t frames)
{
    uint32_t n = (frames + CRAFT_UNIT - 1) / CRAFT_UNIT;
    return n > 255 ? 255 : n;
}

// Igaz, ha most járt le.
static bool wear_off(uint32_t *frames, uint8_t *good, uint8_t *left)
{
    bool over = *frames && --*frames == 0;
    if (over)
        *good = 0;
    *left = steps(*frames);
    return over;
}

void craft_tick(NetParty *p)
{
    CraftHost *h = &p->craft;
    if (++h->clock >= 60)
    {
        h->clock = 0;
        for (int n = 0; n < NODE_MAX; n++)
            if (h->node_rest[n] && --h->node_rest[n] == 0)
                set_taken(p, n, false);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        CraftSeat *seat = &p->view.craft.seats[i];
        if (!p->view.players[i].id)
            continue;
        deliver(p, i);
        bool over = wear_off(&h->brew[i], &seat->brew, &seat->brew_left);
        over |= wear_off(&h->meal[i], &seat->meal, &seat->meal_left);
        over |= wear_off(&h->trip[i], &seat->trip, &seat->trip_left);
        wear_off(&h->oil[i], &seat->oil, &seat->oil_left);
        if (over)
            party_refresh(p, i);
        gadget_tick(p, i);
        seat->gadget_left = steps(h->gadget[i]);
    }
}
