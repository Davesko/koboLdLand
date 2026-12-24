#include "quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "craft_work.h"
#include "daily.h"
#include "effects.h"
#include "fx.h"
#include "gfx.h"
#include "jobs_ui.h"
#include "net_party.h"
#include "packs.h"
#include "panel.h"
#include "pets.h"
#include "prizes.h"
#include "regions.h"
#include "renown.h"
#include "sfx.h"
#include "town.h"
#include "ui.h"
#include "world.h"

#define SHARE     400          // Ennyin belül közös a haladás, 16 egység egy mező
#define GRAB      FX(1.5)
#define NEAR_SPOT 7            // Mező: itt lehet elindítani, amit a helyen kell
#define LEAVE     30           // Ennyire távolodva abbamarad
#define LULL      150          // Képkocka két hullám közt
#define BATCH     3

static char message[96];
static struct { int id, kind, left; int32_t x, z; } body;
static struct { int kind; int32_t x, z; } dead[4];
static int dead_next;
static int renewed; // Hányadik betöltés: más kobold rangjai nem számítanak rangváltásnak
static uint16_t alive[MOB_COUNT];
static int lull, ambush;       // A következő hullámig, és a kíséret rajtaütése megvolt
static struct { int slot; int32_t x, z; int16_t yaw; bool walks; int32_t was_x, was_z; } guest; // Akit kísérek
static uint16_t mates[NET_MAX_PLAYERS][LOG_ROOM];

void quests_reset(void)
{
    memset(&body, 0, sizeof(body));
    memset(dead, 0, sizeof(dead));
    memset(alive, 0, sizeof(alive));
    memset(mates, 0, sizeof(mates));
    lull = ambush = 0;
    guest.slot = -1;
    renewed++;
}

static int level(void) { return net_party()->rewards[net_local_slot()].progress.level; }
static bool living(void) { return net_party()->rewards[net_local_slot()].hp; }
static int32_t middle(int cell) { return cell * FX_ONE + FX_ONE / 2; }

static bool within(const Hero *h, int x, int z, int reach)
{
    int dx = (h->x >> 12) - x, dz = (h->z >> 12) - z;
    return dx * dx + dz * dz <= reach * reach;
}

static void progress(int slot)
{
    const Quest *q = journal_at(&journal_mine, slot);
    if (!q)
        return;
    if (journal_ready(&journal_mine, slot))
    {
        snprintf(message, sizeof(message), "Kész: %s", q->title);
        sfx_play(SFX_BLESS, 0);
    }
    else if (journal_game(&journal_mine, slot) && q->kind == Q_SKIN)
        snprintf(message, sizeof(message), "Megvan! Keresd meg a tetemet");
    else if (q->kind == Q_TRAIL)
        snprintf(message, sizeof(message), "Friss nyom! %d / %d", journal_mine.log[slot].count, q->count);
    else
        snprintf(message, sizeof(message), "%s: %d / %d", q->thing ? q->thing : q->title, journal_mine.log[slot].count, q->count);
    panel_notice(message);
    panel_changed();
}

static void progress_all(int bits)
{
    for (int i = 0; i < LOG_ROOM; i++)
        if (bits >> i & 1)
            progress(i);
}

// --- Események ------------------------------------------------------------------------

void quests_kill(int kind)
{
    daily_kill(kind);
    kind = mob_base(kind);
    progress_all(journal_kill(&journal_mine, kind, rng_next(&craft_rng)));
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        if (!q || q->kind != Q_SKIN || q->mob != kind || !journal_game(&journal_mine, i) || (body.id && body.kind == kind))
            continue;
        for (int k = 0; k < 4; k++)
            if (dead[k].kind == kind)
            {
                body.id = q->id;
                body.kind = kind;
                body.x = dead[k].x;
                body.z = dead[k].z;
                body.left = 150 * 60;
            }
    }
}

void quests_note(int kind)
{
    int bits = journal_note(&journal_mine, kind);
    // Harc közben elég minden ötödiknél szólni.
    for (int i = 0; i < LOG_ROOM; i++)
        if (bits >> i & 1 && kind != Q_EVENT && !journal_ready(&journal_mine, i) && journal_mine.log[i].count % 5)
            bits &= ~(1 << i);
    progress_all(bits);
}

void quests_fought(int event)
{
    if (event == EVENT_COMBO || event == EVENT_TEAM || event == EVENT_FUSE)
        quests_note(Q_COMBO);
    else if (event == EVENT_DODGE)
        quests_note(Q_DODGE);
    else if (event == EVENT_BREAK)
        quests_note(Q_BREAK);
}

void quests_solve(int slot)
{
    const Quest *q = journal_at(&journal_mine, slot);
    if (!q || !journal_solve(&journal_mine, slot))
        return;
    if (body.id == q->id)
        body.id = 0;
    progress(slot);
}

int quests_take(int id)
{
    if (journal_used(&journal_mine) >= LOG_ROOM)
    {
        panel_notice("Tele a naplód. Adj le vagy dobj el valamit!");
        return -1;
    }
    int slot = journal_take(&journal_mine, id, level());
    if (slot < 0)
        return -1;
    journal_mine.log[slot].count = journal_head(id, net_party()->rewards[net_local_slot()].breed);
    const Quest *q = quest_def(id);
    snprintf(message, sizeof(message), "Új küldetés: %s", q->title);
    panel_notice(message);
    panel_changed();
    sfx_play(SFX_READY, 0);
    return slot;
}

static int daily_rank(const Quest *q)
{
    int rank = renown_rank(renown_land(q->id));
    return rank ? rank - 1 : 0;
}

void quests_reward(const Quest *q, char *out, int size)
{
    if (journal_daily(&journal_mine, q->id))
        snprintf(out, size, "+%d garas   +hírnév   napi", prize_daily_garas(daily_rank(q)));
    else
        snprintf(out, size, "+%d XP   +%d garas%s", prize_xp(q), prize_garas(q),
                 q->prize == PRIZE_CHOICE ? "   választható tárgy" : q->prize == PRIZE_GIFT ? "   kaszttárgy" : q->prize == PRIZE_DRINKS ? "   +2 ital" : "");
}

// A vidékek: rangváltás, a mai napi küldetések, és ha egy vidék kész, a jutalma.
static void renown_update(void)
{
    static uint8_t ranks[REALMS];
    static int clock, known = -1;
    if (++clock % 16)
        return;
    const NetReward *r = &net_party()->rewards[net_local_slot()];
    if (!r->progress.level || !renown_count(&journal_mine, r->progress.level, r->breed, daily_today()))
    {
        int land = renown_due();
        if (land < 0 || !r->progress.level || !craft_bag_room || !living() || net_craft_busy())
            return;
        renown_mine.paid |= 1u << land;
        if (!renown_mine.title)
            renown_mine.title = land + 1;
        net_craft_action(QUEST, land, PRIZE_LAND);
        snprintf(message, sizeof(message), "%s 100%%! Új címed: %s", region_title(land), renown_title(land + 1));
        panel_notice(message);
        panel_changed();
        sfx_play(SFX_BLESS, 0);
        return;
    }
    for (int land = 0; land < REALMS; land++)
    {
        int rank = renown_rank(land);
        if (known == renewed && rank > ranks[land])
        {
            snprintf(message, sizeof(message), "%s: mostantól %s vagy", region_title(land), renown_rank_name(rank));
            panel_notice(message);
        }
        ranks[land] = rank;
    }
    known = renewed;
}

bool quests_claim(int slot, int pick)
{
    if (net_craft_busy() || !journal_ready(&journal_mine, slot))
        return false;
    Item item;
    // A választott tárgy ne a földre essen.
    if (prize_item(journal_at(&journal_mine, slot), net_party()->rewards[net_local_slot()].progress.class_id, pick, &item) && !craft_bag_room)
    {
        panel_notice("Tele a táskád, a jutalom nem fér bele");
        return false;
    }
    bool daily = journal_mine.log[slot].state & LOG_DAILY;
    const Quest *q = journal_claim(&journal_mine, slot);
    if (guest.slot == slot)
        guest.slot = -1;
    if (daily)
    {
        net_craft_action(QUEST, q->id & 255, q->id >> 8 | daily_rank(q) << 1 | PRIZE_DAILY);
        renown_daily(renown_land(q->id), daily_today());
    }
    else
        net_craft_action(QUEST, q->id & 255, q->id >> 8 | pick << 1);
    sfx_play(SFX_BLESS, 0);
    panel_changed();
    return true;
}

// --- Társak ---------------------------------------------------------------------------

static bool mate_near(int k, int range)
{
    const HostPacket *v = net_party();
    const PlayerPacket *a = &v->players[net_local_slot()], *b = &v->players[k];
    return k != net_local_slot() && a->id && b->id && a->zone == b->zone && fx_span2(a->x, a->y, b->x, b->y) <= range * range;
}

// Ha egy közeli társ megoldotta, nekem is megvan. Az ölés és az út magától közös.
static void follow_mates(void)
{
    uint16_t mine[LOG_ROOM];
    for (int i = 0; i < LOG_ROOM; i++)
        mine[i] = journal_mine.log[i].id | (journal_ready(&journal_mine, i) ? OUTFIT_READY : 0);
    if (renown_owned(renown_mine.title))
        mine[0] |= renown_mine.title << 9;
    net_quests(mine);
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        const uint16_t *now = net_outfit(k)->quests;
        if (!mate_near(k, SHARE))
        {
            for (int i = 0; i < LOG_ROOM; i++)
                mates[k][i] = now[i] & (OUTFIT_ID | OUTFIT_READY);
            continue;
        }
        for (int i = 0; i < LOG_ROOM; i++)
        {
            int id = now[i] & OUTFIT_ID, slot = journal_slot(&journal_mine, id);
            const Quest *q = quest_def(id);
            bool fresh = now[i] & OUTFIT_READY && mates[k][i] == id;
            mates[k][i] = now[i] & (OUTFIT_ID | OUTFIT_READY);
            if (!fresh || !q || slot < 0 || q->kind == Q_KILL || q->kind == Q_DROP || q->kind == Q_RUSH || quest_class(id)
                || journal_mine.log[slot].count >= journal_need(q))
                continue;
            journal_add(&journal_mine, slot, q->count);
            if (body.id == id)
                body.id = 0;
            progress(slot);
        }
    }
}

int quests_shared(void)
{
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        for (int i = 0; i < LOG_ROOM && mate_near(k, SHARE); i++)
        {
            int id = net_outfit(k)->quests[i] & OUTFIT_ID;
            if (id && journal_offered(&journal_mine, id, LEVEL_MAX) && journal_used(&journal_mine) < LOG_ROOM)
                return id;
        }
    return 0;
}

const char *quests_share_hint(void)
{
    static char text[64];
    const Quest *q = quest_def(quests_shared());
    if (!q)
        return NULL;
    snprintf(text, sizeof(text), "Én is: %s", q->title);
    return text;
}

// --- Kísérés, védekezés, idézés ----------------------------------------------------------

static int living_near(const Hero *h, int kind)
{
    const HostPacket *v = net_party();
    int n = 0;
    for (int i = 0; i < MOB_COUNT; i++)
        n += v->mobs[i].hp && mob_base(v->mobs[i].kind) == kind && !fx_beyond(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z, FX(20));
    return n;
}

static void call(int kind, int count, bool elite)
{
    if (!net_craft_busy())
        net_craft_action(SWARM, kind, count | (elite ? WAVE_ELITE : 0));
}

static void stop(int slot, const char *why)
{
    LogEntry *e = &journal_mine.log[slot];
    const Quest *q = journal_at(&journal_mine, slot);
    e->state &= ~LOG_BUSY;
    if (q->kind == Q_DEFEND)
        e->count = 0;
    if (guest.slot == slot)
        guest.slot = -1;
    panel_notice(why);
    panel_changed();
}

static void escort(Hero *h, int slot, const Quest *q)
{
    LogEntry *e = &journal_mine.log[slot];
    int x, z;
    if (!(e->state & LOG_BUSY))
    {
        // Aki mellé odalépsz, az veled indul. Egyszerre csak egy.
        const Npc *npc = town_find(q->giver);
        if (guest.slot >= 0 || !npc || !within(h, npc->x, npc->z, 3) || town_talking() || !living())
            return;
        e->state |= LOG_BUSY;
        guest.slot = slot;
        guest.x = guest.was_x = middle(npc->x);
        guest.z = guest.was_z = middle(npc->z);
        ambush = 0;
        snprintf(message, sizeof(message), "%s veled tart", q->giver);
        panel_notice(message);
        return;
    }
    if (guest.slot != slot)
    {
        e->state &= ~LOG_BUSY;
        return;
    }
    if (!living())
    {
        stop(slot, "Elestél, a kísérted hazaszaladt");
        return;
    }
    int32_t dx = h->x - guest.x, dz = h->z - guest.z, far = fx_length(dx, dz);
    // Kapun át és hajón is velünk jön, ha addig mellettünk volt.
    if (far > FX(24) && !fx_beyond(guest.was_x - guest.x, guest.was_z - guest.z, FX(12)) && fx_beyond(h->x - guest.was_x, h->z - guest.was_z, FX(12)))
    {
        guest.x = h->x + FX(0.8);
        guest.z = h->z;
        far = 0;
    }
    guest.was_x = h->x;
    guest.was_z = h->z;
    guest.walks = far > FX(1.8) && far < FX(24) && !h->aloft;
    if (guest.walks)
    {
        int32_t step = far > FX(5) ? FX(0.2) : FX(0.09);
        guest.x += (int64_t)dx * step / far;
        guest.z += (int64_t)dz * step / far;
        world_push_out(&guest.x, &guest.z, FX(0.25));
        guest.yaw = fx_heading(dx, dz);
    }
    if (far > FX(60))
    {
        stop(slot, "Otthagytad a kísérted. Hazament sértődni");
        return;
    }
    quest_spot(q, 0, &x, &z);
    const Npc *from = town_find(q->giver);
    int32_t whole = from ? fx_length(middle(from->x) - middle(x), middle(from->z) - middle(z)) : 0;
    int32_t left = fx_length(guest.x - middle(x), guest.z - middle(z));
    if (!ambush && q->mob && left < whole / 2 && far < FX(8) && !indoor(h->z >> 12))
    {
        ambush = 1;
        call(q->mob, 2 + (q->level > 5), false);
        panel_notice("Rajtaütés! Védd meg!");
    }
    if (left < FX(5) && far < FX(12) && !panel_fighting())
    {
        e->state &= ~LOG_BUSY;
        guest.slot = -1;
        journal_add(&journal_mine, slot, 1);
        progress(slot);
    }
}

static void siege(const Hero *h, int slot, const Quest *q)
{
    LogEntry *e = &journal_mine.log[slot];
    int x, z;
    if (!(e->state & LOG_BUSY))
        return;
    quest_spot(q, 0, &x, &z);
    if (!living() || !within(h, x, z, LEAVE))
    {
        stop(slot, "Ezt feladtad. Kezdheted elölről");
        return;
    }
    if (living_near(h, q->mob))
        lull = 0;
    else if (++lull >= LULL)
    {
        int left = q->count - e->count;
        lull = 0;
        call(q->mob, left < BATCH ? left : BATCH, q->kind == Q_SUMMON);
        if (q->kind == Q_DEFEND)
            panel_notice("Jönnek!");
    }
}

// --- Holmik --------------------------------------------------------------------------

static bool item_here(const Hero *h, int *slot, int *index)
{
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        int x, z;
        if (!q || q->kind != Q_PICK || journal_ready(&journal_mine, i))
            continue;
        quest_spot(q, 0, &x, &z);
        if (!within(h, x, z, 24))
            continue;
        for (int k = 0; k < PICK_SPOTS(q); k++)
        {
            if (journal_mine.log[i].left >> k & 1)
                continue;
            quest_item_spot(q, k, &x, &z);
            if (fx_beyond(middle(x) - h->x, middle(z) - h->z, GRAB))
                continue;
            *slot = i;
            *index = k;
            return true;
        }
    }
    return false;
}

static int start_here(const Hero *h)
{
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        int x, z;
        if (!q || (q->kind != Q_DEFEND && q->kind != Q_SUMMON) || journal_ready(&journal_mine, i) || journal_mine.log[i].state & LOG_BUSY)
            continue;
        quest_spot(q, 0, &x, &z);
        if (within(h, x, z, NEAR_SPOT))
            return i;
    }
    return -1;
}

static bool free_hands(const Hero *h) { return !h->mount && !h->aloft && !h->pose.swimming && !h->pose.charge && living(); }

bool quests_input(const Hero *h, const Input *input)
{
    int slot, k;
    if (!(input->pressed & KEY_A) || !free_hands(h))
        return false;
    if (item_here(h, &slot, &k))
    {
        int x, z;
        quest_item_spot(journal_at(&journal_mine, slot), k, &x, &z);
        journal_mine.log[slot].left |= 1 << k;
        journal_add(&journal_mine, slot, 1);
        effects_burst(middle(x), world_height(middle(x), middle(z)) + FX(0.4), middle(z), RGB15(31, 27, 9));
        sfx_play(SFX_CRIT, 0);
        progress(slot);
        return true;
    }
    if (panel_fighting() || (slot = start_here(h)) < 0)
        return false;
    journal_mine.log[slot].state |= LOG_BUSY;
    lull = LULL - 40;
    panel_notice(journal_at(&journal_mine, slot)->goal);
    sfx_play(SFX_READY, 0);
    return true;
}

const char *quests_hint(const Hero *h)
{
    static char text[64];
    int slot, k;
    if (!free_hands(h))
        return NULL;
    if (item_here(h, &slot, &k))
        snprintf(text, sizeof(text), "A: %s", journal_at(&journal_mine, slot)->thing);
    else if (!panel_fighting() && (slot = start_here(h)) >= 0)
        snprintf(text, sizeof(text), journal_at(&journal_mine, slot)->kind == Q_DEFEND ? "A: Jöhetnek!" : "A: Előhívom");
    else
        return NULL;
    return text;
}

// --- Képkocka ------------------------------------------------------------------------

void quests_update(Hero *h)
{
    static uint8_t clock, second;
    const HostPacket *v = net_party();
    daily_update();
    renown_update();
    journal_be(v->rewards[net_local_slot()].progress.class_id);
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &v->mobs[i];
        if (!m->hp && alive[i] && !(m->state & MOB_LEAVING))
        {
            dead[dead_next].kind = mob_base(alive[i]);
            dead[dead_next].x = m->x * 256;
            dead[dead_next].z = m->y * 256;
            dead_next = (dead_next + 1) % 4;
        }
        alive[i] = m->hp ? m->kind : 0;
    }
    if (body.id && (!--body.left || journal_slot(&journal_mine, body.id) < 0))
        body.id = 0;
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        if (!q || journal_ready(&journal_mine, i))
            continue;
        if (q->kind == Q_ESCORT)
            escort(h, i, q);
        if (q->kind == Q_DEFEND || q->kind == Q_SUMMON)
            siege(h, i, q);
    }
    if (++second >= 60)
    {
        second = 0;
        for (int late = journal_second(&journal_mine), i = 0; i < LOG_ROOM; i++)
            if (late >> i & 1)
            {
                snprintf(message, sizeof(message), "Lejárt az idő! Vissza: %s", journal_at(&journal_mine, i)->giver);
                panel_notice(message);
                panel_changed();
            }
    }
    if (++clock < 12)
        return;
    clock = 0;
    follow_mates();
    if (h->aloft || !living())
        return;
    progress_all(journal_visit(&journal_mine, h->x >> 12, h->z >> 12));
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (mate_near(k, SHARE) && !(v->players[k].pose & POSE_ALOFT))
            progress_all(journal_visit(&journal_mine, v->players[k].x / 16, v->players[k].y / 16));
}

bool quests_away(const char *name)
{
    const Quest *q = guest.slot < 0 ? NULL : journal_at(&journal_mine, guest.slot);
    return q && !strcmp(q->giver, name);
}

bool quests_body(QuestBody *out)
{
    int slot = body.id ? journal_slot(&journal_mine, body.id) : -1;
    if (slot < 0 || !journal_game(&journal_mine, slot))
        return false;
    *out = (QuestBody){ slot, body.kind, body.x, body.z };
    return true;
}

bool quests_goal(int slot, int *x, int *z)
{
    const Quest *q = journal_at(&journal_mine, slot);
    if (!q || q->kind == Q_TALK || q->kind == Q_RUSH)
        return false;
    if (q->kind == Q_ESCORT && !(journal_mine.log[slot].state & LOG_BUSY))
        return false;
    if (q->kind > Q_EVENT)
        return false;
    if (q->kind == Q_EVENT)
    {
        const HappenView *event = &net_party()->live.happen;
        *x = event->x / 16;
        *z = event->y / 16;
        return event->kind && event->kind != HAPPEN_MERCHANT;
    }
    QuestBody found;
    if (quests_body(&found) && found.slot == slot)
    {
        *x = found.x >> 12;
        *z = found.z >> 12;
        return true;
    }
    quest_spot(q, journal_mine.log[slot].count, x, z);
    return true;
}

// --- Rajz ----------------------------------------------------------------------------

static void draw_item(int shape, int32_t x, int32_t z, int frame)
{
    static const Box parts[][2] = {
        { { 0, 0, 0, 8, 10, 7, 20, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH }, { 0, 10, 0, 3, 4, 3, 26, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH } },
        { { 0, 0, 0, 4, 10, 4, 30, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, { 0, 10, 0, 2, 5, 2, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN } },
        { { 0, 0, 0, 6, 5, 6, 30, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, { 0, 5, 0, 5, 4, 5, 16, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN } },
        { { 0, 1, 0, 7, 1, 9, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, { 0, 2, 0, 5, 1, 6, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN } },
        { { -2, 0, 0, 2, 12, 2, 6, TILE_MOSS, TILE_MOSS, TILE_MOSS }, { 3, 0, 1, 3, 9, 3, 4, TILE_MOSS, TILE_MOSS, TILE_MOSS } },
        { { 0, 0, 0, 9, 9, 8, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, { 0, 9, 0, 10, 2, 9, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS } },
    };
    static const rgb colors[][2] = {
        { RGB15(23, 17, 10), RGB15(27, 21, 13) }, { RGB15(8, 22, 11), RGB15(24, 17, 9) }, { RGB15(30, 14, 9), RGB15(31, 23, 12) },
        { RGB15(29, 27, 21), RGB15(31, 31, 27) }, { RGB15(10, 26, 9), RGB15(16, 30, 11) }, { RGB15(26, 18, 9), RGB15(30, 22, 12) },
    };
    int32_t y = world_height(x, z);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi((x + z) & 32767);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
    for (int i = 0; i < 2; i++)
        gfx_box(&parts[shape][i], colors[shape][i]);
    glPopMatrix(1);
    if (((frame + (x >> 8)) & 31) == 0)
        effects_rise(x, y + FX(0.5), z, FX(0.3), 1, RGB15(31, 27, 10));
}

void quests_draw(const Hero *h, int frame)
{
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        int x, z;
        if (!q || journal_ready(&journal_mine, i))
            continue;
        if (q->kind != Q_PICK && q->kind != Q_DEFEND && q->kind != Q_SUMMON && q->kind != Q_TRAIL)
            continue;
        quest_spot(q, journal_mine.log[i].count, &x, &z);
        if (!within(h, x, z, 36))
            continue;
        if (q->kind == Q_PICK)
        {
            for (int k = 0; k < PICK_SPOTS(q); k++)
            {
                if (journal_mine.log[i].left >> k & 1)
                    continue;
                quest_item_spot(q, k, &x, &z);
                if (!fx_beyond(middle(x) - h->x, middle(z) - h->z, gfx_sight) && gfx_visible(middle(x), middle(z), FX(1)))
                    draw_item(q->shape, middle(x), middle(z), frame);
            }
        }
        else if (frame % 10 == 0 && !(journal_mine.log[i].state & LOG_BUSY) && !fx_beyond(middle(x) - h->x, middle(z) - h->z, gfx_sight))
            effects_rise(middle(x), world_height(middle(x), middle(z)) + FX(0.2), middle(z), FX(0.6), 2, RGB15(31, 26, 8));
    }
    const Quest *q = guest.slot < 0 ? NULL : journal_at(&journal_mine, guest.slot);
    const Npc *npc = q ? town_find(q->giver) : NULL;
    if (npc && !fx_beyond(guest.x - h->x, guest.z - h->z, gfx_sight) && gfx_visible(guest.x, guest.z, FX(2)))
        town_draw_one(npc, guest.x, guest.z, h->x, h->z, frame);
}
