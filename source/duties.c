#include "duties.h"

#include <stdio.h>

static const DutyDef duties[] = {
#define DUTY(prof, type, what, count, title, a, b) { PROF_##prof, DUTY_##type, what, count, title, { a, b } },
#include "duties.def"
#undef DUTY
};

#define COUNT ((int)(sizeof(duties) / sizeof(duties[0])))

static const struct
{
    int16_t skill, garas;
    uint8_t xp, points;
} steps[DUTY_STEPS] = {
    { 1, 20, 15, 2 },    { 30, 30, 15, 3 },   { 75, 50, 20, 3 },   { 110, 70, 20, 4 },
    { 150, 100, 25, 4 }, { 185, 130, 25, 5 }, { 225, 180, 30, 5 }, { 270, 300, 50, 8 },
};

Duty duty_mine;

const DutyDef *duty_def(int prof, int step)
{
    if (step < 0 || step >= DUTY_STEPS)
        return NULL;
    for (int i = 0; i + step < COUNT; i++)
        if (duties[i].prof == prof)
            return &duties[i + step];
    return NULL;
}

static int row(int step) { return step < 0 ? 0 : step < DUTY_STEPS ? step : DUTY_STEPS - 1; }
int duty_skill(int step) { return steps[row(step)].skill; }
int duty_garas(int step) { return steps[row(step)].garas; }
int duty_xp_pct(int step) { return steps[row(step)].xp; }
int duty_points(int step) { return steps[row(step)].points; }
int duty_rank_steps(int rank) { return rank * 2; }

int duty_recipe(int prof, int step)
{
    int nth = step == 4 ? 0 : step == 6 ? 1 : -1;
    for (int i = 0; nth >= 0 && i < craft_recipe_count(prof); i++)
        if (craft_recipe(prof, i)->source == FROM_QUEST && nth-- == 0)
            return i;
    return -1;
}

int duty_prize(int prof, int step)
{
    return step == DUTY_STEPS - 1 && prof > PROF_NONE && prof < PROF_COUNT ? ITEM_FLASK + prof - 1 : 0;
}

void duty_clean(Duty *d, const Craft *c)
{
    const DutyDef *def = duty_def(c->prof, d->step);
    if (d->step > DUTY_STEPS || !c->prof)
        *d = (Duty){ 0 };
    else if (!def || d->taken > 1)
        d->taken = d->count = 0;
    else if (d->count > def->count)
        d->count = def->count;
}

void duty_note(const Craft *c, int type, int what, int n)
{
    const DutyDef *def = duty_def(c->prof, duty_mine.step);
    if (!duty_mine.taken || !def || def->type != type || def->what != what)
        return;
    n += duty_mine.count;
    duty_mine.count = n > def->count ? def->count : n;
}

int duty_progress(const Duty *d, const Craft *c)
{
    const DutyDef *def = duty_def(c->prof, d->step);
    if (!def || !d->taken)
        return 0;
    int n = def->type == DUTY_DELIVER ? craft_have(c, def->what) : d->count;
    return n > def->count ? def->count : n;
}

bool duty_ready(const Duty *d, const Craft *c)
{
    const DutyDef *def = duty_def(c->prof, d->step);
    return def && d->taken && duty_progress(d, c) >= def->count;
}

bool duty_offered(const Duty *d, const Craft *c)
{
    return duty_def(c->prof, d->step) && !d->taken && c->skill >= duty_skill(d->step);
}

void duty_goal(const DutyDef *def, char *out, int size)
{
    static const char *verbs[] = { "Gyűjts", "Készíts", "Győzz le", "Hozz nekem" };
    const char *name = def->type == DUTY_KILL ? content_mob(def->what)->name
                       : def->type == DUTY_CRAFT ? craft_recipe_name(craft_recipe(def->prof, def->what))
                                                 : craft_kind_name(def->what);
    snprintf(out, size, "%s: %d %s", verbs[def->type], def->count, name);
}

void duty_reward(int prof, int step, char *out, int size)
{
    int recipe = duty_recipe(prof, step), prize = duty_prize(prof, step);
    int n = snprintf(out, size, "+%d szint  +%d garas  XP", duty_points(step), duty_garas(step));
    if (n < size && prize)
        snprintf(out + n, size - n, "  %s", content_item(prize)->name);
    else if (n < size && recipe >= 0)
        snprintf(out + n, size - n, "  egyedi recept");
}

void duty_finish(Duty *d, Craft *c)
{
    const DutyDef *def = duty_def(c->prof, d->step);
    if (!duty_ready(d, c))
        return;
    if (def->type == DUTY_DELIVER)
        craft_take(c, def->what, def->count);
    int recipe = duty_recipe(c->prof, d->step), cap = craft_skill_cap(c);
    if (recipe >= 0)
        craft_learn(c, recipe);
    c->skill += duty_points(d->step);
    if (c->skill > cap)
        c->skill = cap;
    *d = (Duty){ .step = d->step + 1 };
}
