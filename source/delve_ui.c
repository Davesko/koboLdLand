#include "delve_ui.h"

#include <nds.h>
#include <stdio.h>

#include "banner.h"
#include "chart.h"
#include "content.h"
#include "creature.h"
#include "delve.h"
#include "delve_text.h"
#include "effects.h"
#include "hall.h"
#include "minimap.h"
#include "net_party.h"
#include "packs.h"
#include "panel.h"
#include "ui.h"
#include "world.h"

#define REACH FX(2.3)
#define GATE_SIGHT FX(5.5) // Ennyiről szól, mi nyitja a zárt kaput
#define FAIRY "Füstike, a tündér"

static bool close_to(const Hero *h, int32_t x, int32_t z) { return !fx_beyond(h->x - x, h->z - z, REACH); }

static void bark(int kind, int when)
{
    const MobDef *mob = content_mob(kind);
    const char *text = isDSiMode() ? delve_bark(kind, when) : NULL;
    if (mob && text)
        banner_bark(ui_name(mob->name), text);
    else if (mob && when == BARK_START)
        banner_show(ui_name(mob->name), NULL);
}

// A gyógyító társa zölden felragyog.
static void healing(const HostPacket *v)
{
    static uint16_t was[DELVE_SLOTS];
    static uint8_t kinds[DELVE_SLOTS];
    for (int m = 0; m < DELVE_SLOTS; m++)
    {
        const ArenaMob *a = &v->mobs[m];
        if (a->hp && a->kind == kinds[m] && a->state & MOB_ANGRY && a->hp > was[m] + a->max_hp / 20)
        {
            int32_t x, z;
            creature_place(m, &x, &z);
            effects_rise(x, world_height(x, z) + FX(0.3), z, FX(0.5), 8, RGB15(8, 31, 12));
        }
        was[m] = a->hp;
        kinds[m] = a->kind;
    }
}

// --- Zárt kapuk ----------------------------------------------------------------

// A zárt rács, ami előtt állok, vagy -1. A repedt falnak saját felirata van.
static int shut_gate(const Hero *h, const HostPacket *v)
{
    const DelveView *d = &v->live.delve;
    int hall = delve_hall(h->x >> 12, h->z >> 12);
    const DelveRoom *r;
    for (int i = 1; hall >= 0 && d->hall == hall + 1 && (r = delve_room(hall, i)); i++)
    {
        int x, z;
        bool across;
        if (!r->key || r->key == DELVE_CRACK || d->open >> i & 1)
            continue;
        delve_gate(hall, i, &x, &z, &across);
        if (!fx_beyond(h->x - x * FX_ONE, h->z - z * FX_ONE, GATE_SIGHT))
            return i;
    }
    return -1;
}

// Mi nyitja. Röviden az alsó szalagra, hosszan a felső képernyőre.
static const char *gate_need(const HostPacket *v, int room, bool brief)
{
    static const char *const tasks[][2] = {
        [GOAL_NONE] = { "tisztítsd ki a termet", "Tisztítsd ki az előtte lévő termet!" },
        [GOAL_RUNES] = { "lépj a 4 rúnára", "Lépj a négy színes rúnára, a lent kiírt sorrendben!" },
        [GOAL_HOLD] = { "12 mp a sárga körben", "Állj összesen 12 másodpercig a terem közepén, a sárga körben!" },
        [GOAL_GATHER] = { "szedj fel 6 kristályt", "Fuss át a teremben lebegő mind a 6 sárga kristályon!" },
        [GOAL_PLATES] = { "5 kör a két kövön", "Lépj ötször felváltva a két kőre! Társsal egyszerre álljatok rájuk." },
    };
    static char text[120];
    const DelveView *d = &v->live.delve;
    int hall = d->hall - 1, key = delve_room(hall, room)->key, n;
    const DelveRoom *r;
    if (key != DELVE_ALL && delve_room(hall, key)->kind == DELVE_GOAL)
        return tasks[delve_goal(v, hall, key)][!brief];
    n = snprintf(text, sizeof(text), brief ? "él még: " : "Előbb győzd le: ");
    bool more = false;
    for (int i = 0; (r = delve_room(hall, i)); i++)
        if (r->kind == DELVE_MINI && !(d->done >> i & 1) && (key == DELVE_ALL || key == i) && n < (int)sizeof(text))
        {
            n += snprintf(text + n, sizeof(text) - n, "%s%s", more ? ", " : "", ui_name(content_mob(mini_boss(hall, delve_mini(hall, i)))->name));
            more = true;
        }
    return text;
}

bool delve_fairy_near(const Hero *h, const HostPacket *v)
{
    int x, z, hall = delve_hall(h->x >> 12, h->z >> 12);
    return hall >= 0 && v->live.delve.hall == hall + 1 && delve_fairy(hall, &x, &z)
           && close_to(h, x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2);
}

// Kapuhoz vagy a tündérhez érve a felső képernyőn is megjelenik, mi a teendő.
static void explain(const Hero *h, const HostPacket *v)
{
    static int told;
    int gate = v->live.delve.boss ? -1 : shut_gate(h, v), now = delve_fairy_near(h, v) ? DELVE_ROOMS : gate < 0 ? 0 : gate;
    if (now && now != told)
    {
        if (now == DELVE_ROOMS)
            banner_bark(FAIRY, "Szép volt! Gyere, kiviszlek, mielőtt elfelejtem, merre van a kifelé.");
        else
            banner_bark("Zárt kapu", gate_need(v, gate, false));
    }
    told = now;
}

void delve_ui_update(const Hero *hero, const HostPacket *v)
{
    static uint16_t seen, done, open;
    static uint8_t hall, boss, phase, kind;
    const DelveView *d = &v->live.delve;
    delve_open(d->hall - 1, d->open);
    delve_know(d->seen, d->done);
    if (d->hall != hall || d->seen != seen || d->open != open || d->done != done)
    {
        if (d->hall && (d->hall != hall || d->seen != seen || d->open != open))
        {
            minimap_forget();
            chart_forget();
        }
        panel_changed();
    }
    bool here = d->hall && d->hall == delve_hall(hero->x >> 12, hero->z >> 12) + 1;
    if (d->hall != hall)
        boss = phase = kind = 0;
    if (boss && here && !d->boss && d->done >> (boss - 1) & 1 && !(done >> (boss - 1) & 1))
        bark(kind, BARK_DEATH);
    if (!d->boss)
        boss = phase = kind = 0;
    else if (v->mobs[0].hp && lord_kind(v->mobs[0].kind)) // A szörnyek másik csomagban jönnek
    {
        if (boss != d->boss && here)
            bark(v->mobs[0].kind, BARK_START);
        else if (d->phase > phase && here)
            bark(v->mobs[0].kind, d->phase == 2 ? BARK_LAST : BARK_HALF);
        boss = d->boss;
        phase = d->phase;
        kind = v->mobs[0].kind;
    }
    hall = d->hall;
    seen = d->seen;
    done = d->done;
    open = d->open;
    if (here)
        healing(v);
    explain(hero, v);
}

// Ami előtt állok: DELVE_CHEST vagy DELVE_BREAK, és a terme. Hamis, ha semmi.
static bool facing(const Hero *h, const HostPacket *v, int *op, int *room)
{
    const DelveView *d = &v->live.delve;
    int hall = delve_hall(h->x >> 12, h->z >> 12);
    const DelveRoom *r;
    if (hall < 0 || d->hall != hall + 1)
        return false;
    for (int i = 0; (r = delve_room(hall, i)); i++)
    {
        int x, z;
        bool across;
        *room = i;
        delve_chest(hall, i, &x, &z);
        *op = DELVE_CHEST;
        if (delve_has_chest(r) && !(d->looted >> i & 1) && close_to(h, x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2))
            return true;
        delve_gate(hall, i, &x, &z, &across);
        *op = DELVE_BREAK;
        if (r->key == DELVE_CRACK && !(d->open >> i & 1) && close_to(h, x * FX_ONE, z * FX_ONE))
            return true;
    }
    return false;
}

static bool locked(const HostPacket *v, int op, int room)
{
    const DelveView *d = &v->live.delve;
    return op == DELVE_CHEST && delve_room(d->hall - 1, room)->kind != DELVE_SECRET
           && !(d->state[d->hall - 1] & (DELVE_BOSSES | DELVE_WON));
}

// Amíg ellenség van a közelben, az A üt (explore.c, enemy_near). A falon túli nem számít.
static bool hunted(const Hero *h, const HostPacket *v)
{
    for (int i = 0; i < MOB_COUNT; i++)
        if (v->mobs[i].hp && (v->mobs[i].state & MOB_ANGRY || !mob_peaceful(v->mobs[i].kind))
            && fx_length(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z) < FX(6)
            && delve_clear(h->x >> 8, h->z >> 8, v->mobs[i].x, v->mobs[i].y))
            return true;
    return false;
}

const char *delve_hint(const Hero *h, const HostPacket *v)
{
    static char text[96];
    int op, room;
    if (delve_fairy_near(h, v))
        return hunted(h, v) ? "Előbb győzd le, ami még mozog!" : "A: a tündér kivisz";
    if (!facing(h, v, &op, &room))
    {
        int gate = shut_gate(h, v);
        if (gate < 0)
            return NULL;
        snprintf(text, sizeof(text), "Zárva: %s", gate_need(v, gate, true));
        return text;
    }
    return op == DELVE_BREAK ? "A: áttöröd a repedt falat" : locked(v, op, room) ? "Zárt láda: a kulcs egy kisbossnál van" : "A: kinyitod a ládát";
}

bool delve_offer(const Hero *h, const HostPacket *v)
{
    int op, room;
    return delve_fairy_near(h, v) || (facing(h, v, &op, &room) && !locked(v, op, room));
}

void delve_use(const Hero *h, const HostPacket *v)
{
    int op, room;
    if (facing(h, v, &op, &room) && !locked(v, op, room))
        net_craft_action(DELVE, op, room);
}

const char *delve_ui_status(const HostPacket *v)
{
    static char text[64];
    const DelveView *d = &v->live.delve;
    if (d->hall && d->state[d->hall - 1] & DELVE_WON)
        return "Kész! Tündér visz ki a főboss terméből";
    int next = d->hall ? delve_next(d->hall - 1) : -1;
    if (next < 0)
        return NULL;
    const DelveRoom *r = delve_room(d->hall - 1, next);
    int minis = d->state[d->hall - 1] & DELVE_BOSSES;
    if (r->kind == DELVE_MAIN)
        return "Nyitva a főboss terme!";
    snprintf(text, sizeof(text), "Kisboss: %d/%d, %s", minis, mini_count(d->hall - 1),
             r->kind == DELVE_GOAL ? "egy feladat nyitja a kaput" : "a következő vár rád");
    return text;
}

bool delve_wake(const HostPacket *v, int x, int z, int *to_x, int *to_z)
{
    const DelveView *d = &v->live.delve;
    if (!d->hall || delve_hall(x, z) + 1 != d->hall)
        return false;
    delve_center(d->hall - 1, d->check, to_x, to_z);
    return true;
}
