#include "jobs.h"

#include <stdio.h>
#include <string.h>

#include "baked.h"
#include "content.h"
#include "land.h"
#include "mafia_ties.h"
#include "packs.h"
#include "plan.h"
#include "regions.h"

static int apart(int x, int z, int a, int b) { return (x - a) * (x - a) + (z - b) * (z - b); }

static int zone_at(int x, int z)
{
    int px, pz;
    land_to_layout(x, z, &px, &pz);
    return plan_zone(px >> 3, pz >> 3);
}

static const char *zone_name(int zone)
{
    int kind, low, high;
    return plan_zone_lord(zone, &kind, &low, &high);
}

static bool roll_camp(Rng *rng, bool scout, int x, int z, int level, int story, Job *out)
{
    // Körönként távolabb és engedékenyebben keres. Mindegyik megfelelő tábor egyforma eséllyel.
    for (int turn = 1; turn <= 4; turn++)
    {
        int found = 0, reach = 130 * turn;
        BAKED_NEAR(c, baked()->camp_first, x, z, reach)
        {
            const Camp *camp = &baked_camps()[c];
            int d = apart(x, z, camp->x, camp->z);
            if (d < 25 * 25 || d > reach * reach || indoor(camp->z) || realm(camp->x, camp->z) != realm(x, z)
                || continent(camp->x, camp->z) != continent(x, z) || story_need(camp->x, camp->z) > story)
                continue;
            if (scout ? !zone_name(zone_at(camp->x, camp->z)) || d < 60 * 60
                      : mob_peaceful(camp->kind) || giant_kind(camp->kind) || camp->chief || (turn < 4 && camp->level > level + 3 * turn))
                continue;
            if (rng_range(rng, 0, found++))
                continue;
            *out = (Job){ .type = scout ? JOB_SCOUT : JOB_HUNT, .x = camp->x, .z = camp->z,
                          .target = scout ? zone_at(camp->x, camp->z) : camp->kind,
                          .need = scout ? 1 : 3 + rng_range(rng, 0, 2) + (camp->count > 2) };
        }
        if (found)
            return true;
    }
    return false;
}

static bool roll_town(Rng *rng, int x, int z, int story, Job *out)
{
    int found = 0;
    for (int i = 0; i < baked()->rest_count; i++)
    {
        const Rest *r = &baked_rests()[i];
        if (r->town < 0 || apart(x, z, r->x, r->z) < 90 * 90 || realm(r->x, r->z) != realm(x, z)
            || continent(r->x, r->z) != continent(x, z) || story_need(r->x, r->z) > story || rng_range(rng, 0, found++))
            continue;
        *out = (Job){ .type = JOB_CARRY, .target = r->town, .need = 1, .x = r->x, .z = r->z };
    }
    return found > 0;
}

bool job_roll(Rng *rng, JobType type, int x, int z, int level, int story, Job *out)
{
    *out = (Job){ 0 };
    if (type == JOB_BEAT)
    {
        *out = (Job){ .type = JOB_BEAT, .target = rng_range(rng, 0, FAMILIES - 1), .need = 1 };
        return true;
    }
    // Ahol nincs másik település, ott felderítés lesz belőle, végső soron vadászat.
    if (type == JOB_CARRY && roll_town(rng, x, z, story, out))
        return true;
    if (type != JOB_HUNT && roll_camp(rng, true, x, z, level, story, out))
        return true;
    return roll_camp(rng, false, x, z, level, story, out);
}

bool job_done(const Job *j) { return j->type && j->got >= j->need; }

static bool step(Job *j, JobType type, int target)
{
    if (j->type != type || j->target != target || job_done(j))
        return false;
    j->got++;
    return job_done(j);
}

bool job_kill(Job *j, int kind) { return step(j, JOB_HUNT, mob_base(kind)); }
bool job_beat(Job *j, int family) { return step(j, JOB_BEAT, family); }

bool job_at(Job *j, int x, int z)
{
    int reach = j->type == JOB_CARRY ? 6 : 14;
    if ((j->type != JOB_CARRY && j->type != JOB_SCOUT) || indoor(z) || apart(x, z, j->x, j->z) > reach * reach)
        return false;
    return step(j, j->type, j->target);
}

void job_clean(Job *j)
{
    bool good = j->type < JOBS && j->need && j->got <= j->need && j->x < REGION_WIDTH && j->z < OUTDOOR_DEPTH;
    good &= j->type != JOB_HUNT || content_mob(j->target);
    good &= j->type != JOB_CARRY || j->target < settlement_count;
    good &= j->type != JOB_SCOUT || (j->target && zone_name(j->target));
    good &= j->type != JOB_BEAT || j->target < FAMILIES;
    if (!good)
        *j = (Job){ 0 };
}

void job_text(const Job *j, char *out, int size)
{
    out[0] = 0;
    switch (j->type)
    {
        case JOB_HUNT: snprintf(out, size, "Győzd le: %s, %d/%d", content_mob(j->target)->name, j->got, j->need); break;
        case JOB_CARRY: snprintf(out, size, "Vidd el ide: %s", settlements[j->target].name); break;
        case JOB_SCOUT: snprintf(out, size, "Nézz körül itt: %s", zone_name(j->target)); break;
        case JOB_BEAT: snprintf(out, size, "Verd meg őket: %s", family_name(j->target)); break;
        default: break;
    }
}
