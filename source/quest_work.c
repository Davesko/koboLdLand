#include "quest_work.h"

#include <stdio.h>

#include "creature.h"
#include "effects.h"
#include "fx.h"
#include "gfx.h"
#include "panel.h"
#include "quest_draw.h"
#include "quest_game.h"
#include "quests.h"
#include "regions.h"
#include "search.h"
#include "sfx.h"
#include "world.h"

#define REACH QUEST_REACH

// Amivel éppen dolgozik. slot: hely a naplóban, vagy SEARCH_BODY: egy elit zsebei.
typedef struct
{
    int slot, game, kind;
    bool elite;
    int32_t x, z;
} SpotJob;

static SpotJob job;
static struct { int score, tries, wait; } report; // Amíg a gazda el nem hiszi

void quest_work_reset(void)
{
    quest_game_close();
    report.tries = 0;
}

static const CraftSeat *seat(void) { return &net_party()->craft.seats[net_local_slot()]; }

static void center(int slot, int32_t *x, int32_t *z)
{
    int a = 0, b = 0;
    quest_spot(journal_at(&journal_mine, slot), 0, &a, &b);
    *x = a * FX_ONE + FX_ONE / 2;
    *z = b * FX_ONE + FX_ONE / 2;
}

// Úszva csak azt lehet, ami maga is a vízben van: a parton elesett szörny beleeshet.
static bool in_reach(const Hero *h, int32_t x, int32_t z)
{
    return !fx_beyond(x - h->x, z - h->z, REACH) && (!h->pose.swimming || world_ground(x >> 12, z >> 12) == GROUND_WATER);
}

// A legközelebbi elvégezhető munka. Hamis, ha itt nincs.
static bool job_here(const Hero *h, SpotJob *out)
{
    const CraftSeat *s = seat();
    QuestBody body;
    if (h->mount || h->aloft)
        return false;
    if (quests_body(&body) && in_reach(h, body.x, body.z))
    {
        *out = (SpotJob){ body.slot, journal_game(&journal_mine, body.slot), body.kind, false, body.x, body.z };
        return true;
    }
    if (s->body && in_reach(h, s->body_x * 256, s->body_y * 256))
    {
        *out = (SpotJob){ SEARCH_BODY, search_game(s->body), s->body, true, s->body_x * 256, s->body_y * 256 };
        return true;
    }
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        if (!q || q->kind != Q_PLAY || !journal_game(&journal_mine, slot))
            continue;
        *out = (SpotJob){ .slot = slot, .game = q->game };
        center(slot, &out->x, &out->z);
        if (in_reach(h, out->x, out->z))
            return true;
    }
    return false;
}

bool quest_work_input(const Hero *h, const Input *input)
{
    if (!quest_game_shown())
    {
        SpotJob found;
        if (!(input->pressed & KEY_A) || h->pose.charge || report.tries || !job_here(h, &found))
            return false;
        if (quests_threat(h))
            return false; // Ilyenkor az A üt. A felirat szól, hogy előbb velük kell végezni
        job = found;
        // A küldetésé a vidékével nehezedik, nem velem.
        int level = job.elite ? h->progress.level : journal_at(&journal_mine, job.slot)->level;
        quest_game_open(job.game, (uint32_t)(h->x ^ h->z << 7) + net_party()->rewards[net_local_slot()].progress.xp,
                        fx_clamp(level / 10, 0, 3), job.elite);
        sfx_play(SFX_READY, 0);
        return true;
    }
    if (panel_fighting() || !net_party()->rewards[net_local_slot()].hp)
    {
        quest_game_close();
        panel_notice("Megzavartak. Később folytatod");
        panel_changed();
        return true;
    }
    int score = quest_game_update(input);
    if (score == QG_RUNNING)
        return true;
    quest_game_close();
    panel_changed();
    if (score >= SEARCH_PASS && !job.elite)
    {
        quests_solve(job.slot);
        effects_burst(job.x, world_height(job.x, job.z) + FX(0.7), job.z, RGB15(31, 27, 9));
    }
    else if (score >= SEARCH_PASS)
    {
        report.score = score;
        report.tries = 12;
        report.wait = 0;
    }
    return true;
}

// Akkor is célba ér, ha a gazda épp mással volt elfoglalva.
static void send_report(void)
{
    if (!report.tries)
        return;
    if (!seat()->body)
    {
        report.tries = 0;
        panel_notice("Ez most már a tiéd");
        effects_burst(job.x, world_height(job.x, job.z) + FX(0.7), job.z, RGB15(31, 27, 9));
        return;
    }
    if (report.wait)
        report.wait--;
    else if (!net_craft_busy())
    {
        net_craft_action(SEARCH, SEARCH_BODY, report.score);
        report.wait = 40;
        report.tries--;
    }
}

const char *quest_work_name(int game)
{
    static const char *const names[TASK_COUNT] = {
        "Munka", "Súrolás", "Kiolvasztás", "Csontok összerakása", "Zár felnyitása", "Megnyúzás", "Sorompó festése", "Lopakodás",
        "Összerakás", "Körbevilágítás", "Arc összerakása", "Dobolás", "Hangolás", "Csövek bekötése", "Egyensúlyozás", "Főzés",
        "Széf feltörése", "Rúnavésés", "Csillagok kötése", "Betűfestés" };
    return names[(unsigned)game < TASK_COUNT ? game : 0];
}

const char *quest_work_hint(const Hero *h)
{
    static const char *const pockets[TASK_COUNT] = { "", "Mit evett meg?", "Fagyott zsebek", "Csontleltár", "Ládája felnyitása", "Megnyúzás" };
    static char text[48];
    SpotJob found;
    if (report.tries || !job_here(h, &found))
        return NULL;
    if (quests_threat(h))
        return "Előbb rázd le a szörnyeket!";
    snprintf(text, sizeof(text), "A: %s", found.elite && pockets[found.game] ? pockets[found.game] : quest_work_name(found.game));
    return text;
}

void quest_work_update(void) { send_report(); }

// --- Rajz ----------------------------------------------------------------------------

static bool in_view(const Hero *h, int32_t x, int32_t z) { return !fx_beyond(x - h->x, z - h->z, gfx_sight) && gfx_visible(x, z, FX(3)); }

// A sorompó a küldetés után festve marad.
static void draw_barriers(const Hero *h)
{
    static uint16_t barriers[4];
    static int count = -1;
    for (int i = count < 0 ? count = 0, 0 : quest_count; i < quest_count && count < 4; i++)
        if (quest_at(i)->game == TASK_PAINT && quest_at(i)->kind == Q_PLAY)
            barriers[count++] = quest_at(i)->id;
    for (int i = 0; i < count; i++)
    {
        const Quest *q = quest_def(barriers[i]);
        int a, b, slot = journal_slot(&journal_mine, q->id);
        quest_spot(q, 0, &a, &b);
        int32_t x = a * FX_ONE + FX_ONE / 2, z = b * FX_ONE + FX_ONE / 2;
        if (in_view(h, x, z))
            quest_draw_barrier(journal_done(&journal_mine, q->id) || journal_ready(&journal_mine, slot), x, world_height(x, z), z);
    }
}

static void draw_body(const Hero *h, int kind, bool elite, int32_t x, int32_t z, int frame)
{
    if (!in_view(h, x, z))
        return;
    creature_corpse(kind, elite, x, z, 0);
    if (frame % 24 == 0 && !quest_game_shown())
        effects_rise(x, world_height(x, z) + FX(0.5), z, FX(0.4), 2, RGB15(31, 27, 10));
}

void quest_work_draw(const Hero *h, const Camera *camera, int frame)
{
    const CraftSeat *s = seat();
    QuestBody body;
    if (s->body)
        draw_body(h, s->body, true, s->body_x * 256, s->body_y * 256, frame);
    if (quests_body(&body))
        draw_body(h, body.kind, false, body.x, body.z, frame);
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        int32_t x, z;
        if (!q || q->kind != Q_PLAY || journal_ready(&journal_mine, slot))
            continue;
        center(slot, &x, &z);
        if (!in_view(h, x, z))
            continue;
        if (q->game == TASK_SNEAK && q->prop == THING_SLEEPER)
            quest_draw_sleeper(x, world_height(x, z), z, fx_heading(h->x - x, h->z - z), frame);
    }
    draw_barriers(h);
    if (quest_game_shown())
    {
        // A tárgy elé kerül, hogy ne lógjanak egymásba.
        int32_t near = job.elite || job.kind ? 0 : FX(1.1);
        quest_draw_clue(quest_game_clue(), job.x - fx_mul(sinLerp(camera->yaw), near), world_height(job.x, job.z),
                        job.z - fx_mul(cosLerp(camera->yaw), near), camera->yaw, frame);
    }
}

void quest_work_camera(const Hero *h, Camera *camera, int32_t *x, int32_t *y, int32_t *z)
{
    // Oldalról nézi, hogy a hős ne takarja el.
    int32_t dx = job.x - h->x, dz = job.z - h->z;
    int16_t yaw = (fx_beyond(dx, dz, FX(0.3)) ? fx_heading(dx, dz) : camera->yaw) + 8192;
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    int32_t back = world_clear_view(job.x, job.z, -s, -c, job.kind ? FX(3.4) : FX(4.5));
    if (back < FX(1.6))
        back = FX(1.6);
    *x = job.x;
    *z = job.z;
    *y = world_height(job.x, job.z) + FX(0.5);
    camera->yaw = yaw;
    camera->shift = 0;
    camera->x = job.x - fx_mul(s, back);
    camera->z = job.z - fx_mul(c, back);
    camera->y = *y + FX(1.1);
}
