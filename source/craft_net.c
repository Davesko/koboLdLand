#include "craft_net.h"
#include "vows.h"
#include "breeds.h"
#include "fx.h"
#include "knacks.h"

#include <string.h>

#include "duties.h"
#include "orders.h"
#include "net_party.h"
#include "pets.h"
#include "shops.h"
#include "trades.h"
#include "wages.h"

static int near2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

static void set_taken(NetParty *p, int node, int rest)
{
    int at = 0;
    for (int k = 1; k < TAKEN_MAX; k++)
        if (p->craft.node_rest[k] < p->craft.node_rest[at])
            at = k;
    p->view.craft.taken[at] = node + 1;
    p->craft.node_rest[at] = rest;
}

// --- Amit a játékos kap ------------------------------------------------------

void craft_haul(NetParty *p, int i, int kind, int n)
{
    Haul *queue = p->craft.queue[i];
    for (int k = 0; k < HAUL_QUEUE; k++)
    {
        if (queue[k].kind == kind && kind < HAUL_MAP && queue[k].n && n && queue[k].n + n <= STACK_MAX)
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
        set_taken(p, index, CHEST_REST);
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
        if (rng_chance(&p->rng, 1, 15)) // Néha egy varázstárgy is lapul az alján
            craft_haul(p, i, GOOD_BASE + rng_range(&p->rng, GOOD_MAGIC_FIRST, GOOD_END - 1), 1);
        return;
    }
    bool chest = node->group == GROUP_NONE;
    int kind = chest ? MAT_NOTE : craft_gathered(node->group, node->tier);
    if (craft_node_taken(&p->view.craft, index))
    {
        craft_haul(p, i, kind, 0); // Más gyorsabb volt
        return;
    }
    set_taken(p, index, chest ? CHEST_REST : NODE_REST);
    if (hits > 3) hits = 3;
    int n = chest ? 1 : 1 + (hits + 1) / 2;
    if (!chest && badge_master(a->craft, node->group))
    {
        n *= 2;
        if (hits == 3 && rng_chance(&p->rng, 1, 5))
            craft_haul(p, i, craft_rare(node->group), 1);
    }
    // A Szarvas rábeszéli a növényt a dupla adagra.
    if (!chest && node->group == GROUP_HERB && p->view.rewards[i].breed == BREED_HORNED && rng_chance(&p->rng, 1, BREED_LUCK))
        n *= 2;
    craft_haul(p, i, kind, chest ? n : knacks_haul(p, i, n));
}

// --- Készletek ---------------------------------------------------------------

int craft_blast_radius(int good)
{
    return good == G_PETARD ? 36 : good == G_ROCKET ? 72 : 56;
}

void craft_boost(const CraftSeat *seat, int strong, Stats *stats)
{
    const uint8_t active[] = { seat->brew, seat->meal, seat->trip };
    static const uint8_t all[] = { STAT_ATTACK, STAT_ARMOR, STAT_HP, STAT_MANA };
    Stats base = *stats;
    for (int k = 0; k < 3; k++)
    {
        const GoodDef *g = craft_good(active[k]);
        if (!g)
            continue;
        int value = g->value * (strong >> k & 1 ? 125 : 100) / 100;
        if (g->effect == STAT_CRIT)
            stats->value[STAT_CRIT] += value;
        else if (g->effect != STAT_COUNT)
            stats->value[g->effect] += base.value[g->effect] * value / 100;
        else
            for (unsigned s = 0; s < sizeof(all); s++)
                stats->value[all[s]] += base.value[all[s]] * value / 100;
    }
}

static bool strong_spice(int spice) { return spice == SPICE_STRONG || spice == SPICE_LORD; }

static uint32_t lasting(const GoodDef *g, int spice)
{
    return g->seconds * (spice == SPICE_LONG || spice == SPICE_LORD ? 90 : 60);
}

static void drunk(NetParty *p, int i, int k, int spice) // k: 0 ital, 1 étel, 2 mellékhatásos
{
    p->craft.strong[i] = (p->craft.strong[i] & ~(1 << k)) | strong_spice(spice) << k;
    party_refresh(p, i);
}

static void feed(NetParty *p, int i, int good, int spice)
{
    p->view.craft.seats[i].meal = good;
    p->craft.meal[i] = lasting(craft_good(good), spice);
    drunk(p, i, 1, spice);
}

// A bolondos adalék: egy percig rajta is van, amit különben külön ital ad.
static void side_effect(NetParty *p, int i, int spice)
{
    int trip = spice == SPICE_FLOAT ? G_FLOAT : spice == SPICE_WOBBLE ? G_WOBBLE : spice == SPICE_RAINBOW ? G_RAINBOW : 0;
    if (spice == SPICE_BURP)
        knacks_burp(p, i);
    if (!trip)
        return;
    p->view.craft.seats[i].trip = trip;
    p->craft.trip[i] = 60 * 60;
    drunk(p, i, 2, spice);
}

// A varázstárgyak közül azok, amelyek a szörnyekre hatnak. A többit a játékos gépe intézi.
static void magic(NetParty *p, int i, int good)
{
    enum { FREEZE = 96, PULL = 128 }; // Képpont
    const PlayerPacket *a = &p->view.players[i];
    int value = craft_good(good)->value;
    if (good == G_CLOAK)
        p->craft.hidden[i] = value * 60;
    else if (good == G_MIRROR)
        fighter_add_status(&p->heroes[i], STATUS_GUARD, value, 6 * 60);
    else if (good == G_FROSTCLOCK)
        party_blast(p, i, a->x, a->y, FREEZE, 5, STATUS_STUN, 0, value * 60);
    else if (good == G_MAGNET)
    {
        for (int j = 0; j < MOB_COUNT; j++)
        {
            ArenaMob *m = &p->view.mobs[j];
            if (j == BOSS || lord_kind(m->kind) || !fighter_alive(&p->enemy[j]) || mafia_peace(&p->view.live.mafia, j)
                || near2(a->x, a->y, m->x, m->y) > PULL * PULL)
                continue;
            m->x = a->x + (m->x - a->x) / 4;
            m->y = a->y + (m->y - a->y) / 4;
        }
        party_blast(p, i, a->x, a->y, PULL / 4 + 8, 20, STATUS_SLOW, value, 120);
    }
}

static void use(NetParty *p, int i, int good, int spice)
{
    const GoodDef *g = craft_good(good);
    if (!spice_fits(good, spice))
        spice = SPICE_NONE;
    int strength = strong_spice(spice) ? 125 : 100;
    NetReward *r = &p->view.rewards[i];
    CraftSeat *seat = &p->view.craft.seats[i];
    const PlayerPacket *a = &p->view.players[i];
    Fighter *hero = &p->heroes[i];
    if (!g || g->kind >= GOOD_GEM || !fighter_alive(hero) || r->potion_wait || (g->kind == GOOD_HEAL && vow_dry(p, i)))
        return;
    switch (g->kind)
    {
        case GOOD_HEAL:
            fighter_heal(hero, hero->stats.value[STAT_HP] * g->value / 100 * strength / 100);
            knacks_drink(p, i);
            break;
        case GOOD_SMOKE:
            party_mana(p, i, g->value * strength / 100);
            break;
        case GOOD_BREW:
            seat->brew = good;
            p->craft.brew[i] = lasting(g, spice);
            drunk(p, i, 0, spice);
            break;
        case GOOD_TRIP:
            seat->trip = good;
            p->craft.trip[i] = lasting(g, spice);
            drunk(p, i, 2, spice);
            break;
        case GOOD_MEAL:
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
            {
                const PlayerPacket *b = &p->view.players[k];
                if (b->id && b->zone == p->view.zone && fighter_alive(&p->heroes[k])
                    && near2(a->x, a->y, b->x, b->y) <= 160 * 160)
                    feed(p, k, good, spice);
            }
            break;
        case GOOD_OIL:
            seat->oil = good;
            p->craft.oil[i] = lasting(g, spice);
            break;
        case GOOD_BOMB:
            party_throw(p, i, CAST_GOOD + good, craft_blast_radius(good), g->value * strength / 100);
            break;
        case GOOD_GADGET:
            seat->gadget = good;
            seat->gadget_x = a->x;
            seat->gadget_y = a->y;
            p->craft.gadget[i] = lasting(g, spice);
            break;
        case GOOD_MAGIC:
            magic(p, i, good);
            break;
    }
    if (g->kind <= GOOD_TRIP)
        side_effect(p, i, spice);
    r->potion_wait = craft_bomb_wait(good);
}

static int nearest_mob(const NetParty *p, int x, int y, int range)
{
    int best = range * range + 1, found = -1;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        int d = near2(x, y, m->x, m->y);
        if (fighter_alive(&p->enemy[j]) && d < best && !mafia_peace(&p->view.live.mafia, j))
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
                if (p->view.players[k].id && !vow_dry(p, k) && near2(x, y, p->view.players[k].x, p->view.players[k].y) <= 72 * 72)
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
            use(p, i, a->arg, a->arg2);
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
        case SELL:
        {
            int price = r->garas + (a->arg | a->arg2 << 8);
            r->garas = price > GARAS_MAX ? GARAS_MAX : price;
            return true;
        }
        case DUTY:
            if (!duty_def(a->arg, a->arg2))
                return true;
            party_gain(p, i, xp_to_next(r->progress.level) * duty_xp_pct(a->arg2) / 100, duty_garas(a->arg2));
            if (duty_prize(a->arg, a->arg2))
            {
                Item item;
                item_make(&p->rng, duty_prize(a->arg, a->arg2), RARITY_HEROIC, r->progress.level, &item);
                party_give(p, i, &item);
            }
            return true;
        case ORDER:
            party_gain(p, i, xp_to_next(r->progress.level) * ORDER_XP / 100, order_garas(a->arg * 10));
            return true;
        case SKIN:
            corpse_skin(p, i, a->arg, a->arg2 >> 2, a->arg2 & 3);
            return true;
        case GIFT:
            // Üres kézzel nem ajándékoz: a feladó gépe már levonta.
            // Akinek szánta, közben elmehetett: akkor a feladóé marad.
            if ((craft_material(a->arg) || craft_good(a->arg - GOOD_BASE)) && a->arg2 >> 2)
                craft_haul(p, friend_near(p, i, to) ? to : i, a->arg, a->arg2 >> 2);
            return true;
        case GIVE:
            if (item_valid(&a->hand) && !(friend_near(p, i, to) && party_give(p, to, &a->hand)))
                party_give(p, i, &a->hand); // Elment, vagy már sok vár rá: visszajár
            return true;
        case BUY:
        {
            Item item = shop_item(a->arg, a->arg2 & 15); // Felette a hírnév foka
            int price = item.base_id ? shop_cost(a->arg, r->breed, a->arg2 >> 4, &item) : 0;
            if (price && r->garas >= price && r->progress.level >= item.level && party_give(p, i, &item))
                r->garas -= price;
            return true;
        }
        case TIES:
            mafia_ties(p, i, a->arg, a->arg2);
            return true;
        case ROVER:
            if (rovers_live(p))
                rovers_act(p, i, a->arg, a->arg2);
            return true;
        case ERRAND:
            errand_pay(p, i, a->arg);
            return true;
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
    p->craft.strong[i] = 0;
    p->craft.hidden[i] = 0;
    p->craft.body[i] = 0;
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
        for (int k = 0; k < TAKEN_MAX; k++)
            if (h->node_rest[k] && --h->node_rest[k] == 0)
                p->view.craft.taken[k] = 0;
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
        if (h->hidden[i])
            h->hidden[i]--;
        seat->gadget_left = steps(h->gadget[i]);
    }
}
