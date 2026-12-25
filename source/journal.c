#include "journal.h"

#include <stddef.h>
#include <string.h>

#include "baked.h"
#include "camps.h"
#include "content.h"
#include "fx.h"
#include "land.h"
#include "look.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

#define REACH 6 // Ennyi mezőre kell megközelíteni a helyet

Journal journal_mine;

// --- A content/quests táblázatai ----------------------------------------------

#define AT(px, pz) .x = px, .z = pz
#define VISIT(px, pz) .kind = Q_VISIT, .count = 1, AT(px, pz)
#define TRAIL(points) .kind = Q_TRAIL, .count = sizeof(points) / sizeof(points[0]), .trail = points
#define KILL(kind_, n, px, pz) .kind = Q_KILL, .mob = MOB_##kind_, .count = n, AT(px, pz)
#define DROP(kind_, n, what, px, pz) .kind = Q_DROP, .mob = MOB_##kind_, .count = n, .thing = what, AT(px, pz)
#define SKIN(kind_, n, play, px, pz) .kind = Q_SKIN, .mob = MOB_##kind_, .count = (n) + 1, .game = TASK_##play, AT(px, pz)
#define PICK(form, n, what, px, pz) .kind = Q_PICK, .prop = THING_##form, .count = n, .thing = what, AT(px, pz)
#define PLAY(play, px, pz) .kind = Q_PLAY, .count = 1, .game = TASK_##play, AT(px, pz)
#define TALK(what) .kind = Q_TALK, .thing = what
#define RUSH(what, tens) .kind = Q_RUSH, .count = tens, .thing = what
#define ESCORT(kind_, px, pz) .kind = Q_ESCORT, .mob = MOB_##kind_, .count = 1, AT(px, pz)
#define DEFEND(kind_, n, px, pz) .kind = Q_DEFEND, .mob = MOB_##kind_, .count = n, AT(px, pz)
#define SUMMONS(kind_, n, px, pz) .kind = Q_SUMMON, .mob = MOB_##kind_, .count = n, AT(px, pz)
#define SUMMON(kind_, px, pz) .kind = Q_SUMMON, .mob = MOB_##kind_, .count = 1, AT(px, pz)
#define EVENT() .kind = Q_EVENT, .count = 1
#define CAST(n) .kind = Q_CAST, .count = n
#define COMBO(n) .kind = Q_COMBO, .count = n
#define DODGE(n) .kind = Q_DODGE, .count = n
#define BREAK(n) .kind = Q_BREAK, .count = n
#define THING(what, name) .prop = THING_##what, .thing = name
#define GROUP .group = true
#define HALL(n) .hall = (n) + 1

#define SAY(who, text)
#define KIN(breed, who, text)
#define STAGE(text)
#define DONE()
#define QUEST(id_, level_, giver_, taker_, after_, title_, story_, goal_, prize_, ...) \
    { .id = id_, .level = level_, .giver = giver_, .taker = taker_, .after = after_, .title = title_, \
      .story = story_, .goal = goal_, .prize = PRIZE_##prize_, __VA_ARGS__ },

// Kampó tollai a tótól a Libatelepig.
static const int16_t feathers[][2] = { { 44, 120 }, { 40, 126 }, { 45, 133 }, { 40, 140 }, { 44, 148 } };
// Ahol a kecske járt a főváros körül.
static const int16_t goat_tracks[][2] = { { 69, 47 }, { 60, 58 }, { 75, 70 }, { 66, 84 } };
// A sértett fák sora Szarvasligetben.
static const int16_t angry_trees[][2] = { { 96, 170 }, { 92, 181 }, { 109, 184 }, { 114, 173 } };
// A leglassabb verseny bójái Dérfalvától.
static const int16_t slow_race[][2] = { { 251, 124 }, { 257, 130 }, { 262, 122 }, { 254, 116 } };

// A leves útja a Borostyánlépcsőn.
static const int16_t soup_trail[][2] = { { 109, 242 }, { 112, 236 }, { 104, 240 }, { 108, 246 } };
// A turista sétája a szultáni palota körül.
static const int16_t heist_walk[][2] = { { 178, 366 }, { 188, 374 }, { 171, 377 }, { 159, 371 } };
// Az expedíció táborhelyei Pöfetegfalvától keletre.
static const int16_t lost_party[][2] = { { 282, 452 }, { 288, 442 }, { 288, 428 }, { 274, 424 } };
// A Hamutál mérőpontjai Csikkperem körül.
static const int16_t butt_walk[][2] = { { 347, 220 }, { 364, 236 }, { 348, 254 }, { 330, 236 } };

// Merre repült Celeszta nyila a várostól délre.
static const int16_t arrow_path[][2] = { { 66, 90 }, { 72, 72 }, { 84, 78 }, { 82, 86 } };

static Quest quests[] = {
#include "quests/all.def"
};
#undef SAY
#undef KIN
#undef STAGE
#undef DONE
#undef QUEST

const int quest_count = sizeof(quests) / sizeof(quests[0]);
_Static_assert(sizeof(quests) / sizeof(quests[0]) < 512, "A sorszámok kilenc biten férnek el");

const Quest *quest_at(int index) { return (unsigned)index < (unsigned)quest_count ? &quests[index] : NULL; }

const Quest *quest_def(int id)
{
    static uint16_t index[QUEST_MAX];
    static bool ready;
    if (!ready)
        for (int i = 0; i < quest_count; i++)
            index[quests[i].id] = i + 1;
    ready = true;
    return id > 0 && id < QUEST_MAX && index[id] ? &quests[index[id] - 1] : NULL;
}

int quest_class(int id) { return id >= QUEST_CLASSES ? (id - QUEST_CLASSES) / CLASS_STEPS + 1 : 0; }
int quest_region(int id) { return id >= QUEST_CLASSES ? REGIO_CLASS : id >= QUEST_GROUPS ? REGIO_GROUP : id >= QUEST_HALLS ? REGIO_HALLS : (id - 1) / QUEST_BLOCK; }

const char *region_title(int region)
{
    static const char *const names[REGIOS] = {
        "Zöldhon", "Szarvasliget", "Dérfalva", "Éjerdő", "Aranyerdő", "Zsebváros", "Hamuföld", "Alvilág",
        "Borostyánlépcső", "Szomjas-sivatag", "Lángtorok", "Túlfüst", "Pöfetegdzsungel", "Tengerfenék",
        "Fagyperem", "Feketejég", "Hamutál", [REGIO_HALLS] = "Dungeon", [REGIO_GROUP] = "Kemény",
        [REGIO_CLASS] = "Kaszt",
    };
    return (unsigned)region < REGIOS && names[region] ? names[region] : "";
}

static int apart(int x, int z, int a, int b) { return (x - a) * (x - a) + (z - b) * (z - b); }

// A legközelebbi tábor, ahol ez a faj lakik.
static void nearest_camp(int kind, int *x, int *z)
{
    int best = 1 << 30, from_x = *x, from_z = *z;
    for (int c = 0; c < baked()->camp_count; c++)
    {
        const Camp *camp = &baked_camps()[c];
        int d = camp->kind == kind ? apart(from_x, from_z, camp->x, camp->z) : best;
        if (d < best)
        {
            best = d;
            *x = camp->x;
            *z = camp->z;
        }
    }
}

static bool open_ground(int x, int z);
static void place(Quest *q);

// A lakók helye: a town modul mondja meg. Mellettük az A gomb a beszélgetésé.
static bool (*folk_near)(int x, int z, int reach);
void journal_folk(bool (*near)(int x, int z, int reach)) { folk_near = near; }

static bool standing(const Quest *q) { return !q->hall && (q->kind == Q_PLAY || q->kind == Q_DEFEND || q->kind == Q_SUMMON); }

// Egy korábbi küldetés tárgya áll itt. Csak a közeliek helyét számolja ki.
static bool crowded(const Quest *q, int x, int z)
{
    for (Quest *other = quests; other < q; other++)
    {
        int a = other->x, b = other->z;
        if (!standing(other))
            continue;
        if (!other->placed)
        {
            land_from_plan(other->x, other->z, &a, &b);
            if (apart(a, b, x, z) > 18 * 18)
                continue;
            place(other);
        }
        if (apart(other->x, other->z, x, z) < 5 * 5)
            return true;
    }
    return false;
}

// Elfér-e itt egy nagyobb tárgy, és körbe lehet-e járni.
static bool roomy(const Quest *q, int x, int z)
{
    int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2, wx = px, wz = pz;
    if ((folk_near && folk_near(x, z, 5)) || crowded(q, x, z))
        return false;
    world_push_out(&px, &pz, FX(1.1));
    if (px != wx || pz != wz)
        return false;
    for (int b = -1; b <= 1; b++)
        for (int a = -1; a <= 1; a++)
            if (!open_ground(x + a, z + b))
                return false;
    return true;
}

// A tervrajz pontja körül a legközelebbi hely, ahol a tárgya nem lóg bele semmibe.
#define SHIFT 9
static void make_room(const Quest *q, int *x, int *z)
{
    int best = 1 << 30, from_x = *x, from_z = *z;
    for (int ring = 0; ring <= SHIFT && ring * ring <= best; ring++) // Kifelé haladva, amíg lehet jobb
        for (int b = -ring; b <= ring; b++)
            for (int a = -ring; a <= ring; a += b == -ring || b == ring ? 1 : ring ? 2 * ring : 1)
                if (a * a + b * b < best && roomy(q, from_x + a, from_z + b))
                {
                    best = a * a + b * b;
                    *x = from_x + a;
                    *z = from_z + b;
                }
}

// A táborokat végignézni drága: csak akkor teszi a helyére, amikor először kell.
static void place(Quest *q)
{
    if (q->placed || q->trail)
        return;
    int x, z;
    land_from_plan(q->x, q->z, &x, &z);
    if (q->hall)
    {
        x = gates[HALL_GATE + 2 * (q->hall - 1)].x;
        z = gates[HALL_GATE + 2 * (q->hall - 1)].z;
    }
    else if (q->kind == Q_KILL || q->kind == Q_DROP || q->kind == Q_SKIN)
        nearest_camp(q->mob, &x, &z);
    else if (q->kind != Q_PICK)
        make_room(q, &x, &z);
    q->x = x;
    q->z = z;
    q->placed = true;
}

void quest_spot(const Quest *q, int step, int *x, int *z)
{
    if (q->trail)
    {
        step = step < q->count ? step : q->count - 1;
        land_from_plan(q->trail[step][0], q->trail[step][1], x, z);
        return;
    }
    place(&quests[q - quests]);
    *x = q->x;
    *z = q->z;
}

static bool open_ground(int x, int z)
{
    GroundId g = world_ground(x, z);
    int32_t wx = x * FX_ONE + FX_ONE / 2, wz = z * FX_ONE + FX_ONE / 2, px = wx, pz = wz;
    world_push_out(&px, &pz, FX(0.3)); // Ház falában ne legyen
    return px == wx && pz == wz && g != GROUND_WATER && g != GROUND_LAVA && world_prop(x, z) == PROP_NONE && !near_gate(x, z);
}

static void find_item(const Quest *q, int k, int *x, int *z)
{
    // Aranymetszés szerint körben: sosem egymáson, és mindig ugyanott.
    static const int8_t round[16][2] = { { 10, 0 }, { -7, 7 }, { 1, -10 }, { 6, 8 }, { -10, -2 }, { 8, -5 }, { -3, 9 }, { -4, -9 },
                                         { 9, 4 }, { -9, 3 }, { 4, -9 }, { 3, 10 }, { -8, -6 }, { 10, -2 }, { -5, 8 }, { -1, -10 } };
    int at_x, at_z, far = 5 + k * 7 % 10;
    quest_spot(q, 0, &at_x, &at_z);
    for (int turn = 0; turn < 16; turn++)
    {
        const int8_t *way = round[(k + turn * 3) & 15];
        *x = at_x + way[0] * far / 10;
        *z = at_z + way[1] * far / 10;
        if (open_ground(*x, *z) && !(folk_near && folk_near(*x, *z, 3)))
            return;
    }
    *x = at_x;
    *z = at_z;
}

// Képkockánként kérik, ezért a legutóbbi pár küldetését megjegyzi.
void quest_item_spot(const Quest *q, int k, int *x, int *z)
{
    static struct { uint16_t id, known; int16_t at[16][2]; } seen[4];
    static int next;
    int i = 0;
    while (i < 4 && seen[i].id != q->id)
        i++;
    if (i == 4)
    {
        i = next;
        next = (next + 1) % 4;
        seen[i].id = q->id;
        seen[i].known = 0;
    }
    k &= 15;
    if (!(seen[i].known >> k & 1))
    {
        find_item(q, k, x, z);
        seen[i].at[k][0] = *x;
        seen[i].at[k][1] = *z;
        seen[i].known |= 1 << k;
    }
    *x = seen[i].at[k][0];
    *z = seen[i].at[k][1];
}

// --- A napló -------------------------------------------------------------------

const Quest *journal_at(const Journal *j, int slot)
{
    return (unsigned)slot < LOG_ROOM ? quest_def(j->log[slot].id) : NULL;
}

int journal_slot(const Journal *j, int id)
{
    for (int i = 0; i < LOG_ROOM && id; i++)
        if (j->log[i].id == id)
            return i;
    return -1;
}

int journal_busy(const Journal *j)
{
    for (int i = 0; i < LOG_ROOM; i++)
        if (journal_at(j, i) && j->log[i].state & LOG_BUSY && !journal_ready(j, i))
            return i;
    return -1;
}

int journal_used(const Journal *j)
{
    int n = 0;
    for (int i = 0; i < LOG_ROOM; i++)
        n += j->log[i].id != 0;
    return n;
}

bool journal_done(const Journal *j, int id) { return id > 0 && id < QUEST_MAX && j->done[id >> 5] >> (id & 31) & 1; }

static int owner;
void journal_be(int class_id) { owner = class_id; }

static uint16_t repeats[REGIOS];
void journal_repeat(const uint16_t *ids, int count) { memcpy(repeats, ids, count * sizeof(*ids)); }

static bool repeated(int id)
{
    int region = quest_region(id);
    return id > 0 && region < REGIOS && repeats[region] == id;
}

bool journal_daily(const Journal *j, int id)
{
    int slot = journal_slot(j, id);
    return slot >= 0 ? j->log[slot].state & LOG_DAILY : journal_done(j, id) && repeated(id);
}

int journal_calling(const Journal *j, int class_id)
{
    int first = QUEST_CLASSES + (class_id - 1) * CLASS_STEPS;
    for (int id = first; class_id > 0 && id < first + CLASS_STEPS; id++)
        if (quest_def(id) && !journal_done(j, id))
            return id;
    return 0;
}

bool journal_offered(const Journal *j, int id, int level)
{
    const Quest *q = quest_def(id);
    if (q && quest_class(id) && owner && quest_class(id) != owner)
        return false;
    if (q && id >= QUEST_GROUPS && level < q->level)
        return false;
    return q && level + 4 >= q->level && (!journal_done(j, id) || repeated(id)) && journal_slot(j, id) < 0 && (!q->after || journal_done(j, q->after));
}

void journal_part(int id, int *part, int *whole)
{
    const Quest *q = quest_def(id);
    *part = *whole = 1;
    for (const Quest *was = q; was && was->after; was = quest_def(was->after))
        ++*part;
    *whole = *part;
    for (int i = 0; q && i < quest_count; i++)
        if (quest_at(i)->after == id)
        {
            ++*whole;
            id = quest_at(i)->id;
            i = -1; // A folytatása bárhol lehet a táblában
        }
}

int journal_need(const Quest *q) { return q->kind == Q_TALK || q->kind == Q_RUSH ? 0 : q->count; }

bool journal_ready(const Journal *j, int slot)
{
    const Quest *q = journal_at(j, slot);
    return q && !(j->log[slot].state & LOG_FAILED) && j->log[slot].count >= journal_need(q);
}

int journal_head(int id, int breed)
{
    // A párbeszédben a KIN() sor mondja el, miért.
    static const uint8_t knack[][2] = {
        { 39, BREED_HORNED }, { 34, BREED_HORNED }, { 29, BREED_HORNED }, { 2, BREED_SHAGGY }, { 49, BREED_SHAGGY },
        { 64, BREED_SHAGGY }, { 6, BREED_EARED }, { 3, BREED_EARED }, { 59, BREED_EARED },
    };
    for (unsigned i = 0; i < sizeof(knack) / sizeof(knack[0]); i++)
        if (knack[i][0] == id && knack[i][1] == breed)
            return quest_def(id)->count / 2;
    return 0;
}

int journal_take(Journal *j, int id, int level)
{
    if (!journal_offered(j, id, level))
        return -1;
    for (int i = 0; i < LOG_ROOM; i++)
        if (!j->log[i].id)
        {
            j->log[i] = (LogEntry){ .id = id, .state = journal_done(j, id) ? LOG_DAILY : 0 };
            journal_again(j, i);
            return i;
        }
    return -1;
}

void journal_again(Journal *j, int slot)
{
    const Quest *q = journal_at(j, slot);
    if (q)
        j->log[slot] = (LogEntry){ .id = q->id, .state = j->log[slot].state & LOG_DAILY, .left = q->kind == Q_RUSH ? q->count * 10 : 0 };
}

void journal_drop(Journal *j, int slot)
{
    if ((unsigned)slot < LOG_ROOM)
        j->log[slot] = (LogEntry){ 0 };
}

const Quest *journal_claim(Journal *j, int slot)
{
    if (!journal_ready(j, slot))
        return NULL;
    const Quest *q = journal_at(j, slot);
    j->done[q->id >> 5] |= 1u << (q->id & 31);
    journal_drop(j, slot);
    return q;
}

const char *journal_host(const Journal *j, int slot)
{
    const Quest *q = journal_at(j, slot);
    return !q ? "" : j->log[slot].state & LOG_FAILED ? q->giver : q->taker;
}

bool journal_add(Journal *j, int slot, int n)
{
    const Quest *q = journal_at(j, slot);
    if (!q || j->log[slot].count >= journal_need(q))
        return false;
    int count = j->log[slot].count + n;
    j->log[slot].count = count > journal_need(q) ? journal_need(q) : count;
    return true;
}

bool quest_wants(const Quest *q, int kind, int hall)
{
    return q->mob == mob_base(kind) || (q->hall && q->hall == hall && q->count > 1);
}

int journal_kill(Journal *j, int kind, int hall, uint32_t dice)
{
    int changed = 0;
    kind = mob_base(kind);
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(j, i);
        if (!q || !q->mob || !quest_wants(q, kind, hall) || journal_ready(j, i))
            continue;
        if ((q->kind == Q_DEFEND || q->kind == Q_SUMMON) && !(j->log[i].state & LOG_BUSY))
            continue;
        if (q->kind == Q_ESCORT || (q->kind == Q_SKIN && journal_game(j, i)))
            continue;
        // Harmadszorra biztosan esik. Csarnokban mindig: ott összesen hét szörny van, nem fogyhatnak el előbb.
        if (q->kind == Q_DROP && !q->hall && (dice >> i * 2 & 3) == 0 && ++j->log[i].left < 3)
            continue;
        j->log[i].left = 0;
        if (journal_add(j, i, 1))
            changed |= 1 << i;
    }
    return changed;
}

int journal_visit(Journal *j, int x, int z)
{
    int changed = 0;
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(j, i);
        if (!q || (q->kind != Q_VISIT && q->kind != Q_TRAIL) || journal_ready(j, i))
            continue;
        int to_x, to_z;
        quest_spot(q, j->log[i].count, &to_x, &to_z);
        if (apart(x, z, to_x, to_z) <= REACH * REACH && journal_add(j, i, 1))
            changed |= 1 << i;
    }
    return changed;
}

int journal_note(Journal *j, int kind)
{
    int changed = 0;
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(j, i);
        if (q && q->kind == kind && journal_add(j, i, 1))
            changed |= 1 << i;
    }
    return changed;
}

int journal_second(Journal *j)
{
    int late = 0;
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(j, i);
        if (!q || q->kind != Q_RUSH || !j->log[i].left || --j->log[i].left)
            continue;
        j->log[i].state |= LOG_FAILED;
        late |= 1 << i;
    }
    return late;
}

int journal_game(const Journal *j, int slot)
{
    const Quest *q = journal_at(j, slot);
    return q && q->game && j->log[slot].count == q->count - 1 ? q->game : TASK_NONE;
}

bool journal_solve(Journal *j, int slot) { return journal_game(j, slot) && journal_add(j, slot, 1); }

void journal_clean(Journal *j)
{
    for (int i = 0; i < LOG_ROOM; i++)
    {
        LogEntry *e = &j->log[i];
        const Quest *q = quest_def(e->id);
        bool twice = false;
        for (int k = 0; k < i; k++)
            twice |= e->id && j->log[k].id == e->id;
        if (!q || twice || (journal_done(j, e->id) && !(e->state & LOG_DAILY)))
        {
            *e = (LogEntry){ 0 };
            continue;
        }
        if (e->count > journal_need(q))
            e->count = journal_need(q);
        e->state &= LOG_FAILED | LOG_DAILY; // Ami folyamatban volt, az elölről indul
        if (q->kind == Q_RUSH && !e->left)
            e->state |= LOG_FAILED;
        if (q->kind == Q_DEFEND && e->count < q->count)
            e->count = 0;
    }
}
