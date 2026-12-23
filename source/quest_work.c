#include "quest_work.h"

#include <stdio.h>

#include "creature.h"
#include "effects.h"
#include "fx.h"
#include "gfx.h"
#include "panel.h"
#include "quest_draw.h"
#include "quest_game.h"
#include "regions.h"
#include "search.h"
#include "sfx.h"
#include "world.h"

#define REACH FX(2.4)

// Amivel éppen dolgozik. line: küldetésszál, vagy SEARCH_BODY.
typedef struct
{
    int line, game, kind;
    bool elite;
    int32_t x, z;
} SpotJob;

static SpotJob job;
static struct { int line, score, tries, wait; } report; // Amíg a gazda el nem hiszi

void quest_work_reset(void)
{
    quest_game_close();
    report.tries = 0;
}

static const Journal *journal(void) { return &net_party()->rewards[net_local_slot()].journal; }
static const CraftSeat *seat(void) { return &net_party()->craft.seats[net_local_slot()]; }

static void center(int line, int32_t *x, int32_t *z)
{
    int a = 0, b = 0;
    journal_spot(journal(), line, &a, &b);
    *x = a * FX_ONE + FX_ONE / 2;
    *z = b * FX_ONE + FX_ONE / 2;
}

// A legközelebbi elvégezhető munka. Hamis, ha itt nincs.
static bool job_here(const Hero *h, SpotJob *out)
{
    const CraftSeat *s = seat();
    if (h->mount || h->aloft || h->pose.swimming)
        return false;
    if (s->body && !fx_beyond(s->body_x * 256 - h->x, s->body_y * 256 - h->z, REACH))
    {
        int line = search_line(journal(), s->body);
        *out = (SpotJob){ SEARCH_BODY, line >= 0 ? journal_game(journal(), line) : search_game(s->body), s->body,
                      line < 0, s->body_x * 256, s->body_y * 256 };
        return true;
    }
    for (int line = 0; line < LINES; line++)
    {
        int game = journal_game(journal(), line);
        if (!game || journal_current(journal(), line)->mob)
            continue;
        *out = (SpotJob){ .line = line, .game = game };
        center(line, &out->x, &out->z);
        if (!fx_beyond(out->x - h->x, out->z - h->z, REACH))
            return true;
    }
    return false;
}

static bool enemy_near(const Hero *h)
{
    const HostPacket *v = net_party();
    for (int i = 0; i < MOB_COUNT; i++)
        if (v->mobs[i].hp && !fx_beyond(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z, FX(5)))
            return true;
    return false;
}

bool quest_work_input(const Hero *h, const Input *input)
{
    if (!quest_game_shown())
    {
        SpotJob found;
        if (!(input->pressed & KEY_A) || h->pose.charge || report.tries || !job_here(h, &found))
            return false;
        if (panel_fighting() || enemy_near(h))
        {
            panel_notice("Előbb rázd le a többit");
            return true;
        }
        job = found;
        quest_game_open(job.game, (uint32_t)(h->x ^ h->z << 7) + net_party()->rewards[net_local_slot()].progress.xp,
                        fx_clamp(h->progress.level / 8, 0, 3), job.elite);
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
    if (score >= SEARCH_PASS)
    {
        report.line = job.line;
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
    bool done = report.line == SEARCH_BODY ? !seat()->body : !journal_game(journal(), report.line);
    if (done)
    {
        report.tries = 0;
        panel_notice(job.elite ? "Ez most már a tiéd" : "Megvan! Vidd vissza");
        effects_burst(job.x, world_height(job.x, job.z) + FX(0.7), job.z, RGB15(31, 27, 9));
        return;
    }
    if (report.wait)
        report.wait--;
    else if (!net_craft_busy())
    {
        net_craft_action(SEARCH, report.line, report.score);
        report.wait = 40;
        report.tries--;
    }
}

const char *quest_work_hint(const Hero *h)
{
    static const char *const names[2][TASK_COUNT] = {
        { "", "A: Gatyahalászat", "A: Szív kiolvasztása", "A: Csontok összerakása", "A: Bőrönd felnyitása",
          "A: Megnyúzás", "A: Sorompó festése", "A: Kulcs kicsenése",
          "A: Emlék kirakása", "A: Körbevilágítás", "A: Fantomkép", "A: Dobolás", "A: Hangolás", "A: Csövek bekötése",
          "A: Tálca felvétele", "A: Főzés", "A: Széf feltörése", "A: Rúnavésés", "A: Csillagok kötése", "A: Hamisítás" },
        { "", "A: Mit evett meg?", "A: Fagyott zsebek", "A: Csontleltár", "A: Ládája felnyitása", "A: Megnyúzás" },
    };
    SpotJob found;
    return !report.tries && job_here(h, &found) ? names[found.elite][found.game] : NULL;
}

void quest_work_update(void) { send_report(); }

// --- Rajz ----------------------------------------------------------------------------

// A sorompó a küldetés után festve marad.
static void draw_barrier(const Hero *h)
{
    static int line = -1, stage;
    if (line < 0)
    {
        Journal probe = { 0 };
        for (line = 0; line < LINES; line++)
        {
            for (stage = 0; stage < STAGES; stage++)
            {
                probe.stage[line] = stage;
                const Quest *q = journal_current(&probe, line);
                if (q && q->game == TASK_PAINT)
                    break;
            }
            if (stage < STAGES)
                break;
        }
    }
    if (line >= LINES)
        return;
    Journal then = { 0 };
    then.stage[line] = stage;
    const Quest *q = journal_current(&then, line);
    int32_t x = q->x * FX_ONE + FX_ONE / 2, z = q->z * FX_ONE + FX_ONE / 2;
    const Journal *j = journal();
    if (!fx_beyond(x - h->x, z - h->z, gfx_sight) && gfx_visible(x, z, FX(3)))
        quest_draw_barrier(j->stage[line] > stage || (j->stage[line] == stage && j->count[line]), x, world_height(x, z), z);
}

void quest_work_draw(const Hero *h, const Camera *camera, int frame)
{
    const CraftSeat *s = seat();
    int32_t x = s->body_x * 256, z = s->body_y * 256;
    if (s->body && !fx_beyond(x - h->x, z - h->z, gfx_sight) && gfx_visible(x, z, FX(3)))
    {
        creature_corpse(s->body, s->body_level & MOB_ELITE, x, z, 0);
        if (frame % 24 == 0 && !quest_game_shown())
            effects_rise(x, world_height(x, z) + FX(0.5), z, FX(0.4), 2, RGB15(31, 27, 10));
    }
    for (int line = 0; line < LINES; line++)
    {
        const Quest *q = journal_current(journal(), line);
        if (!q || q->game != TASK_SNEAK || journal_ready(journal(), line))
            continue;
        center(line, &x, &z);
        if (!fx_beyond(x - h->x, z - h->z, gfx_sight) && gfx_visible(x, z, FX(2)))
            quest_draw_sleeper(x, world_height(x, z), z, fx_heading(h->x - x, h->z - z), frame);
    }
    draw_barrier(h);
    if (quest_game_shown())
        quest_draw_clue(quest_game_clue(), job.x, world_height(job.x, job.z), job.z, camera->yaw, frame);
}

void quest_work_camera(const Hero *h, Camera *camera, int32_t *x, int32_t *y, int32_t *z)
{
    // Oldalról nézi, hogy a hős ne takarja el.
    int32_t dx = job.x - h->x, dz = job.z - h->z;
    int16_t yaw = (fx_beyond(dx, dz, FX(0.3)) ? fx_heading(dx, dz) : camera->yaw) + 8192;
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    int32_t back = world_clear_view(job.x, job.z, -s, -c, FX(3.4));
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
