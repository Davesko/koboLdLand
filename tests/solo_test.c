// Egyedül végigjátssza a kezdővidéket az új kobold valódi felszerelésével: a gazda igazi
// menetével harcol, felveszi, ami esik, és elkölti a pontjait. Azt méri, hol akad el
// a játékos. Paraméter nélkül az első tíz küldetést játssza minden kaszttal (make test).
//   ./build/solo_test kaszt ügyesség mag feladatok garas [táborok]
// Az ügyesség százalék: a jelzések és a villanások ekkora részére reagál jól.
// A csarnokurak trükkjeire (tricks.c) nem felel, ezért náluk a kelleténél rosszabb.

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "hall.h"
#include "journal.h"
#include "net_party.h"
#include "nodes.h"
#include "packs.h"
#include "regions.h"
#include "save.h"
#include "sets.h"
#include "talents.h"
#include "vows.h"
#include "world.h"

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[NET_MAX_PLAYERS];
static PlayerPacket *const me = &in[0];
static NetReward *const r = &party.view.rewards[0];
static Fighter *const hero = &party.heroes[0];
static SaveHero body;
static Rng luck;

static int skill;               // Ennyi százalék sikerül
static int air = 1; // Napszak és eső, lásd air.h
static int start = 1; // Kezdő szint a méréshez
static int vow; // VOW_
static int reacts, ambushes, routs, grudged, revenges; // Az új események száma
static int extra = -1;          // Ennyi tábor két feladat közt, -1: a szinttel nő
static double px, pz;           // A helye, 1/16 mező
static int hold, rolling, drops;
static double roll_x, roll_z;
static bool judged[MOB_COUNT], good[MOB_COUNT];
static struct { int x, z; } home;
static int deaths, trips, drinks, frames, calm_frames; // calm: két harc közti várakozás

static bool chance(int pct) { return (int)rng_range(&luck, 0, 99) < pct; }

static void press(int action, int arg, int arg2)
{
    me->action = action;
    me->arg = arg;
    me->arg2 = arg2;
    me->attack++;
}

static void dress(bool swapped)
{
    Stats gear = { 0 };
    for (int i = 1; i < SLOT_COUNT; i++)
        item_add_stats(&body.equipment[i], &gear);
    sets_add(body.equipment, &gear);
    for (int i = 0; i < STAT_COUNT; i++)
        me->gear[i] = gear.value[i];
    me->ring = body.equipment[SLOT_RING].base_id;
    me->amulet = body.equipment[SLOT_AMULET].base_id;
    if (!swapped)
        return;
    me->hand = body.equipment[0];
    me->weapon = me->hand.base_id;
    me->quality = me->hand.rarity;
    me->revision++;
}

static int worth(const Item *item, int slot)
{
    Stats gear = { 0 }, out;
    for (int i = 0; i < SLOT_COUNT; i++)
        item_add_stats(i == slot ? item : &body.equipment[i], &gear);
    stats_for_player(&r->progress, &gear, &out);
    int armor = 100 + 100 * out.value[STAT_ARMOR] / (50 + 10 * r->progress.level);
    return out.value[STAT_ATTACK] * (1000 + out.value[STAT_CRIT] / 2) / 1000 * (out.value[STAT_HP] * armor / 100 / 10);
}

// Ami jobb, azt azonnal felveszi. Ami még magas szintű, azt elteszi későbbre.
static void try_on(void)
{
    for (int k = 0; k < SAVE_BAG; k++)
    {
        Item *item = &body.bag[k];
        const ItemDef *def = content_item(item->base_id);
        if (!item->base_id || !def || !class_can_use(content_class(body.carry.class_id), def))
        {
            *item = (Item){ 0 };
            continue;
        }
        int need = def->min_level > item->level ? def->min_level : item->level;
        if (need > r->progress.level)
            continue;
        if (worth(item, def->slot) > worth(&body.equipment[def->slot], def->slot))
        {
            body.equipment[def->slot] = *item;
            dress(def->slot == SLOT_WEAPON);
        }
        *item = (Item){ 0 };
    }
}

static void tick(void)
{
    me->x = px;
    me->y = pz;
    party.view.live.air = air;
    int events = r->events;
    party_tick(&party, in);
    frames++;
    if (r->events != events)
    {
        reacts += r->event > EVENT_REACT;
        ambushes += r->event == EVENT_AMBUSH;
        routs += r->event == EVENT_ROUT;
        grudged += r->event == EVENT_GRUDGE;
        revenges += r->event == EVENT_REVENGE;
    }
    if (r->drops != drops)
    {
        drops = r->drops;
        for (int k = 0; k < SAVE_BAG; k++)
            if (!body.bag[k].base_id)
            {
                body.bag[k] = r->last_drop;
                break;
            }
    }
    // A Bányarém után a gazda fejleszti a fegyvert.
    if (party.weapons[0].base_id == body.equipment[0].base_id && party.weapons[0].rarity > body.equipment[0].rarity)
    {
        body.equipment[0] = party.weapons[0];
        dress(true);
    }
}

static void stand(int n)
{
    while (n-- > 0)
        tick();
}

static void act(int action, int arg, int arg2)
{
    press(action, arg, arg2);
    stand(2);
}

static void warp(int x, int z)
{
    int32_t a = x * FX_ONE + FX_ONE / 2, b = z * FX_ONE + FX_ONE / 2;
    world_push_out(&a, &b, FX(0.25));
    px = a >> 8;
    pz = b >> 8;
    hold = rolling = 0;
    tick();
}

// Előbb a képességek, aztán a fő ág passzívjai.
static void study(void)
{
    static const uint8_t order[] = { SPOT_S1, SPOT_S2, SPOT_S3, SPOT_P1, SPOT_P2, SPOT_A1, SPOT_P3, SPOT_P4, SPOT_A2, SPOT_P5, SPOT_M };
    for (int guard = 0; guard < 60; guard++)
    {
        SkillBook *book = &party.books[0];
        int pick = -1;
        if (skill_points_left(&r->progress, book) <= 0)
            return;
        for (int b = 0; b < SKILL_BRANCHES && pick < 0; b++)
            if (!tree_rank(book, b * TREE_SPOTS) && skill_can_learn(book, &r->progress, b * TREE_SPOTS))
                pick = b * TREE_SPOTS;
        for (int b = 0; b < SKILL_BRANCHES && pick < 0; b++)
            for (unsigned k = 0; k < sizeof(order) && pick < 0; k++)
                if (skill_can_learn(book, &r->progress, b * TREE_SPOTS + order[k]))
                    pick = b * TREE_SPOTS + order[k];
        if (pick < 0)
            return;
        act(LEARN + pick, 0, 0);
    }
}

// Két harc közt. Ha a pihenés alatt nem jött vissza elég élete, fogadóba kell mennie.
static void recover(void)
{
    int started = frames;
    for (int f = 0; f < 45 * 60 && hero->hp * 10 < hero->stats.value[STAT_HP] * 8; f++)
    {
        int before = hero->hp;
        stand(300);
        f += 300;
        if (hero->hp <= before)
            break;
    }
    if (hero->hp * 10 < hero->stats.value[STAT_HP] * 6)
    {
        trips++;
        hero->hp = hero->stats.value[STAT_HP];
        hero->mana = hero->stats.value[STAT_MANA];
    }
    calm_frames += frames - started;
    study();
    try_on();
    stand(30);
}

static double far(double x, double z) { return fx_length((x - px) * 16, (z - pz) * 16) / 16.0; }

static void walk(double x, double z, double speed)
{
    // Ami útban van, azt egyre nagyobb ívben megkerüli, mint egy ember.
    static double past_x, past_z;
    static int paces, detour, tries;
    double d = far(x, z);
    if (d < 1)
        return;
    if (++paces >= 30)
    {
        paces = 0;
        if (far(past_x, past_z) < 5)
            detour = 20 * (++tries % 6 + 1);
        else if (!detour)
            tries = 0;
        past_x = px;
        past_z = pz;
    }
    if (detour)
    {
        double side = tries & 1 ? 40 / d : -40 / d, to_x = px - (z - pz) * side, to_z = pz + (x - px) * side;
        detour--;
        x = to_x;
        z = to_z;
        d = far(x, z);
    }
    double step = speed < d ? speed : d, nx = px + (x - px) / d * step, nz = pz + (z - pz) / d * step;
    int32_t a = nx * 256, b = nz * 256;
    world_push_out(&a, &b, FX(0.25));
    px = a / 256.0;
    pz = b / 256.0;
}

static int reach(void)
{
    switch (weapon_family(me->weapon))
    {
        case ITEM_BOW: return 110;
        case ITEM_STAFF: case ITEM_WAND: return 90;
        default: return 22;
    }
}

static bool safe(double x, double z, int cx)
{
    const ArenaMob *m = &v->mobs[0];
    bool hit = blow_hits(&v->hall, m->x - cx, m->y - HALL_Z * 16, x - cx, z - HALL_Z * 16);
    return v->hall.blow == BLOW_SOAK ? hit : !hit;
}

// Egy képkocka harc: want a kiszemelt ellenfél, vagy -1. A goal helyre is mehet közben.
static void fight(int want, bool goal, double goal_x, double goal_z)
{
    double speed = 340 / 256.0, slow = 190 / 256.0;
    int cx = inner_x((int)px / 16) * 16;
    if (rolling)
    {
        rolling--;
        walk(px + roll_x * 40, pz + roll_z * 40, 560 / 256.0);
        tick();
        return;
    }
    int max = hero->stats.value[STAT_HP];
    if (vow != VOW_DRY && hero->hp * 100 < max * 45 && r->potions && !r->potion_wait)
    {
        drinks++;
        press(DRINK, 0, 0);
        tick();
        return;
    }
    // Aki támad, azzal foglalkozik először.
    int near = -1;
    double best = 1e9;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &v->mobs[j];
        if (!m->hp || mafia_peace(&v->live.mafia, j))
            continue;
        double d = far(m->x, m->y);
        if ((m->state & MOB_ANGRY || j == want) && d < best && !(v->hall.shield && j == 0))
            best = d, near = j;
        if (!m->warning)
        {
            judged[j] = false;
            continue;
        }
        if (!judged[j])
            judged[j] = true, good[j] = chance(skill);
        if (!good[j])
            continue;
        if (boss_kind(m->kind))
        {
            if (safe(px, pz, cx))
                continue;
            double to_x = px, to_z = pz, least = 1e9;
            for (int a = -10; a <= 10; a++)
                for (int b = -10; b <= 10; b++)
                {
                    double x = cx + a * 14, z = HALL_Z * 16 + b * 14;
                    if (far(x, z) < least && safe(x, z, cx) && world_free((int)x * 256, (int)z * 256, FX(0.25)))
                        least = far(x, z), to_x = x, to_z = z;
                }
            hold = 0;
            if (m->warning < 12 && v->hall.blow != BLOW_SOAK && !party.dodge[0] && hero->hp)
            {
                press(EVADE, 0, 0);
                rolling = 24;
                roll_x = least < 1e9 && least > 1 ? (to_x - px) / least : 0;
                roll_z = least < 1e9 && least > 1 ? (to_z - pz) / least : 0;
            }
            else
                walk(to_x, to_z, speed);
            tick();
            return;
        }
        int range = mob_reach(m->kind) + 6;
        if (m->warning < 11 && d < range && !party.dodge[0])
        {
            press(EVADE, 0, 0);
            rolling = 24;
            hold = 0;
            roll_x = d > 1 ? (px - m->x) / d : 1;
            roll_z = d > 1 ? (pz - m->y) / d : 0;
            tick();
            return;
        }
    }
    int boss = v->mobs[BOSS].hp && boss_fighting(&v->boss) ? BOSS : -1;
    if (boss >= 0 && want == BOSS)
    {
        static int seen;
        static bool ready;
        const BossView *b = &v->boss;
        near = BOSS;
        best = far(v->mobs[BOSS].x, v->mobs[BOSS].y);
        if (b->state == BOSS_WINDUP && seen != b->landed + 1 + 256 * b->attack)
        {
            seen = b->landed + 1 + 256 * b->attack;
            ready = chance(skill);
        }
        if (b->state == BOSS_WINDUP && ready && b->attack == ATTACK_YELLOW && b->timer < 10 && !party.dodge[0]
            && far(b->mark_x, b->mark_y) < BOSS_HIT_R + 4)
        {
            press(EVADE, 0, 0);
            rolling = 24;
            hold = 0;
            roll_x = px < BOSS_HOME_X ? 1 : -1;
            roll_z = 0;
            tick();
            return;
        }
        if (b->state == BOSS_WINDUP && b->attack == ATTACK_RED && ready && frames % 6 == 0 && b->timer < 90)
        {
            me->lock = BOSS + 1;
            me->aim_x = v->mobs[BOSS].x;
            me->aim_y = v->mobs[BOSS].y;
            press(X_SKILL + frames / 6 % 4, 0, 0);
        }
        // A csille sávjából félreáll.
        if (b->cart && abs((int)px - BOSS_HOME_X) < CART_HALF + 8 && ready)
        {
            walk(px + (px < BOSS_HOME_X ? -20 : 20), pz, speed);
            tick();
            return;
        }
    }
    me->lock = near >= 0 ? near + 1 : 0;
    int range = reach();
    if (near >= 0)
    {
        const ArenaMob *m = &v->mobs[near];
        me->aim_x = m->x;
        me->aim_y = m->y;
        hold++;
        if (best <= range)
        {
            static int aim_for; // A villanást elkapja, vagy túltartja
            if (hold == 1 || !aim_for)
                aim_for = chance(skill) ? HOLD_FRAMES + 5 : HOLD_FRAMES + PERFECT_FRAMES + 8;
            if (hold >= aim_for)
            {
                press(aim_for < HOLD_FRAMES + PERFECT_FRAMES ? PERFECT : HEAVY, 0, 0);
                hold = aim_for = 0;
            }
            else if (frames % 40 == 0 && !(near == BOSS && v->boss.phase && hero->mana * 3 < hero->stats.value[STAT_MANA]))
            {
                // A kész képességek közül a következőt.
                for (int k = 0, first = rng_range(&luck, 0, 3); k < SKILL_SLOTS; k++)
                {
                    int slot = (first + k) & 3;
                    const SkillDef *s = content_skill(party.bars[0].id[slot]);
                    if (!s || party.bars[0].cooldown[slot] || skill_mana_cost(s, hero) > hero->mana)
                        continue;
                    if (s->heal_pct && hero->hp * 10 > max * 7)
                        continue;
                    press(X_SKILL + slot, 0, 0);
                    hold = 0;
                    break;
                }
            }
        }
        else if (hold > HOLD_FRAMES + 4)
            hold = HOLD_FRAMES + 4;
    }
    if (goal)
        walk(goal_x, goal_z, hold > 8 ? slow : speed);
    else if (near >= 0 && best > range - 4)
        walk(v->mobs[near].x, v->mobs[near].y, hold > 8 ? slow : speed);
    else if (near >= 0 && range > 60 && best < 34 && chance(skill))
        walk(px * 2 - v->mobs[near].x, pz * 2 - v->mobs[near].y, hold > 8 ? slow : speed);
    tick();
}

// Igaz, ha győzött. A hamis után a játékos a fogadóban ébredne.
static bool died(void)
{
    if (hero->hp)
        return false;
    deaths++;
    while (!hero->hp)
        tick();
    return true;
}

static bool raid(int camp)
{
    const Camp *c = camp_at(camp);
    // Arról az oldalról érkezik, ahonnan szabad az út: építményből ne induljon.
    static const int8_t sides[4][2] = { { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 } };
    int side = 0;
    for (int k = 3; k >= 0; k--)
    {
        bool open = true;
        for (int d = 3; d <= 9; d++)
            open &= world_free((c->x + sides[k][0] * d) * FX_ONE + FX_ONE / 2, (c->z + sides[k][1] * d) * FX_ONE + FX_ONE / 2, FX(0.25));
        if (open)
            side = k;
    }
    warp(c->x + sides[side][0] * 9, c->z + sides[side][1] * 9);
    party.camps.dead[camp] = 0;
    int idle = 0;
    for (int f = 0; f < 60 * 150; f++)
    {
        int want = -1;
        double best = 1e9;
        bool angry = false;
        for (int j = 0; j < CAMP_SLOTS; j++)
            if (v->mobs[j].hp && (party.camps.camp[j] == camp || v->mobs[j].state & MOB_ANGRY))
            {
                angry |= !!(v->mobs[j].state & MOB_ANGRY);
                double d = far(v->mobs[j].x, v->mobs[j].y);
                if (d < best && party.camps.camp[j] == camp)
                    best = d, want = j;
            }
        if (want < 0 && !angry && ++idle > 40)
            return true;
        fight(want, false, 0, 0);
        if (died())
            return false;
    }
    return false; // Beszorult
}

// A feladat helyéhez legközelebbi tábor, a kind faj, vagy bármi a szintjéhez illő.
static int find_camp(int x, int z, int kind, int level, int skip)
{
    int found = -1;
    int64_t best = INT64_MAX;
    static uint8_t used[CAMP_MAX];
    static int turn;
    if (!skip)
        memset(used, 0, sizeof(used)), turn = 0;
    turn++;
    for (int c = 0; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        if (used[c] || (!kind && mob_peaceful(a->kind)) || realm(a->x, a->z) != realm(x, z)
            || (kind ? a->kind != kind : abs(a->level - level) > 2 || giant_kind(a->kind) || a->chief))
            continue;
        int64_t dx = a->x - x, dz = a->z - z, d = dx * dx + dz * dz;
        if (d < best)
            best = d, found = c;
    }
    if (found >= 0)
        used[found] = 1;
    return found;
}

#define TRIES 6

static bool insist(bool (*battle)(int), int arg)
{
    for (int t = 0; t < TRIES; t++)
    {
        recover();
        if (battle(arg))
            return true;
    }
    return false;
}

// A küldetés által hívott támadók: védekezés, kíséret, idézés.
static int swarm_x, swarm_z, swarm_size;
static bool repel(int kind)
{
    warp(swarm_x, swarm_z);
    for (int f = 0; f < 60 * 5 && party.waves.count; f++)
        tick();
    act(SWARM, kind, swarm_size);
    for (int f = 0; f < 60 * 120; f++)
    {
        int want = -1;
        double best = 1e9;
        for (int j = 0; j < CAMP_SLOTS; j++)
            if (v->mobs[j].hp && ((j >= party.waves.first && j < party.waves.first + party.waves.count) || v->mobs[j].state & MOB_ANGRY))
            {
                double d = far(v->mobs[j].x, v->mobs[j].y);
                if (d < best)
                    best = d, want = j;
            }
        if (want < 0)
            return true;
        fight(want, false, 0, 0);
        if (died())
            return false;
    }
    return false;
}

typedef struct { int stuck, worst; } Result;

static Result campaign(int class_id, int ability, int seed, int quests, int garas, bool report)
{
    Result out = { 0 };
    KoboldLook look = { 0 };
    skill = ability;
    rng_init(&luck, seed);
    save_new(&body, "Proba\0\0", class_id, arena_weapon(class_id, 0), &look);
    memset(in, 0, sizeof(in));
    party_init(&party, seed);
    body.carry.garas = garas;
    if (start > 1) // A szintjéhez illő, átlagos holmival
    {
        body.carry.level = start;
        for (int k = 0; k < content_item_count; k++)
        {
            const ItemDef *def = &content_items[k];
            if (item_plain(def->id) && def->min_level <= start && class_can_use(content_class(class_id), def)
                && (!body.equipment[def->slot].base_id || def->min_level >= content_item(body.equipment[def->slot].base_id)->min_level))
                item_make(&luck, def->id, RARITY_FINE, start, &body.equipment[def->slot]);
        }
    }
    party_welcome(&party, 0, &body.carry);
    *me = (PlayerPacket){ .id = 1, .class_id = class_id, .zone = 2, .weapon = body.equipment[0].base_id, .hand = body.equipment[0], .vow = vow };
    dress(false);
    px = home.x * 16 + 8;
    pz = home.z * 16 + 8;
    deaths = trips = drinks = frames = calm_frames = drops = 0;
    tick();
    assert(v->players[0].id && r->progress.level == start);
    int fights = 0, spare = 0;
    static Journal log;
    log = (Journal){ 0 };
    const int region = class_id % 3; // Hogy mindhárom kezdővidék sorra kerüljön
    for (int stage = 0; stage < quests; stage++)
    {
        const Quest *q = NULL;
        for (int k = 0; k < quest_count; k++)
        {
            const Quest *next = quest_at(k);
            if (quest_region(next->id) == region && journal_offered(&log, next->id, r->progress.level) && (!q || next->level < q->level))
                q = next;
        }
        if (!q)
            break;
        int died_before = deaths, trips_before = trips, drinks_before = drinks, started = frames, arrived = r->progress.level;
        int fill = extra >= 0 ? extra : 2, lost = 0, x, z;
        quest_spot(q, 0, &x, &z);
        if (!x)
            x = home.x, z = home.z;
        for (int k = 0; k < fill; k++, fights++)
        {
            int camp = find_camp(x, z, 0, r->progress.level, k);
            if (camp < 0)
                break;
            lost += !insist(raid, camp);
        }
        int filler = deaths - died_before, battle = frames, slot = journal_take(&log, q->id, r->progress.level);
        assert(slot >= 0);
        bool won = true, ready = true;
        if (q->kind == Q_KILL || q->kind == Q_DROP || q->kind == Q_SKIN)
        {
            for (int k = 0, left = q->count; k < 12 && left > 0; k++)
            {
                int camp = find_camp(x, z, q->mob, 0, k);
                ready = camp >= 0;
                if (!ready)
                    break;
                won &= insist(raid, camp);
                left -= camp_at(camp)->count;
            }
        }
        else if (q->kind == Q_SUMMON || q->kind == Q_DEFEND || q->kind == Q_ESCORT)
            for (int left = q->count; left > 0 && won; left -= WAVE_MAX)
            {
                swarm_x = x, swarm_z = z;
                swarm_size = q->kind == Q_SUMMON ? 1 | WAVE_ELITE : left < WAVE_MAX ? left : WAVE_MAX;
                won = q->group || insist(repel, q->mob);
            }
        battle = frames - battle;
        if (report)
            printf("%2d %-26.26s %2d. szint (én %2d)  halál %d+%d  fogadó %2d  ital %2d  %3d mp / %2d perc  garas %5d%s%s\n",
                   stage, q->title, q->level, arrived, filler, deaths - died_before - filler, trips - trips_before,
                   drinks - drinks_before, battle / 60, (frames - started) / 3600, r->garas, lost ? "  ELAKADT útközben" : "",
                   ready && won ? "" : "  ELAKADT");
        out.stuck += !ready || !won || lost;
        if (deaths - died_before > out.worst)
            out.worst = deaths - died_before;
        log.log[slot].count = journal_need(q);
        assert(journal_claim(&log, slot) == q);
        warp(home.x, home.z);
        act(QUEST, q->id & 255, q->id >> 8);
        stand(120);
        study();
        try_on();
        while (vow != VOW_DRY && r->potions < DRINK_MAX && r->garas >= DRINK_PRICE)
        {
            spare += DRINK_PRICE;
            act(BUY_DRINK, 0, 0);
        }
    }
    printf("%-12s ügyesség %2d%%: %2d. szint, %3d harc, %3d halál, %3d fogadó, %3d ital, %4d perc (várakozás %d), italra %d garas, elakadt %d, reakció %d, rajtaütés %d, futás %d, harag %d, bosszú %d\n",
           content_class(class_id)->name, ability, r->progress.level, fights, deaths, trips, drinks, frames / 3600,
           calm_frames / 3600, spare, out.stuck, reacts, ambushes, routs, grudged, revenges);
    return out;
}

int main(int argc, char **argv)
{
    world_init();
    int32_t x, z;
    world_start(&x, &z);
    home.x = x >> 12;
    home.z = z >> 12;
    nodes_init();
    if (argc > 5)
    {
        extra = argc > 6 ? atoi(argv[6]) : -1;
        air = argc > 7 ? atoi(argv[7]) : 1;
        start = argc > 8 ? atoi(argv[8]) : 1;
        vow = argc > 9 ? atoi(argv[9]) : 0;
        campaign(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), true);
        return 0;
    }
    for (int c = CLASS_WARRIOR; c <= CLASS_WARDEN; c++)
    {
        // Közepes játékosnak a kezdővidék eleje nem lehet se fal, se séta a fogadóba.
        // Három menet együtt: egy-egy harcból a hátráló játékos ellenfele néha hazamegy gyógyulni.
        int stuck = 0;
        for (int seed = 7; seed < 10; seed++)
        {
            Result r = campaign(c, 60, seed, 10, 0, false);
            stuck += r.stuck;
            assert(r.worst <= 4 && trips <= 8);
        }
        assert(stuck <= 3);
    }
    return 0;
}
