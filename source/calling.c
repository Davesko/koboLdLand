#include "calling.h"

#include <stdio.h>

#include "content.h"
#include "net_party.h"

static const CallingDef callings[] = {
#define CALLING(cls, type, what, count, title, a, b) { CLASS_##cls, CALLING_##type, what, count, title, { a, b } },
#include "callings.def"
#undef CALLING
};

#define COUNT ((int)(sizeof(callings) / sizeof(callings[0])))

static const struct
{
    int16_t level, garas, xp;
} steps[CALLING_STEPS] = {
    { 5, 40, 15 }, { 12, 80, 20 }, { 18, 150, 20 }, { 25, 220, 25 }, { 32, 300, 25 }, { 40, 600, 50 },
};

Calling calling_mine;
bool calling_room = true;

const CallingDef *calling_def(int class_id, int step)
{
    if (step < 0 || step >= CALLING_STEPS)
        return NULL;
    for (int i = 0; i + step < COUNT; i++)
        if (callings[i].class_id == class_id)
            return &callings[i + step];
    return NULL;
}

static int row(int step) { return step < 0 ? 0 : step < CALLING_STEPS ? step : CALLING_STEPS - 1; }
int calling_level(int step) { return steps[row(step)].level; }
int calling_garas(int step) { return steps[row(step)].garas; }
int calling_xp_pct(int step) { return steps[row(step)].xp; }

int calling_prize(int class_id, int step)
{
    if (!content_class(class_id))
        return 0;
    return step == 2 ? ITEM_CALL_WARRIOR_JEWEL + class_id - 1
           : step == CALLING_STEPS - 1 ? ITEM_CALL_WARRIOR + class_id - 1 : 0;
}

int calling_rarity(int step)
{
    return step == CALLING_STEPS - 1 ? RARITY_LEGENDARY : RARITY_HEROIC;
}

void calling_clean(Calling *c, int class_id)
{
    const CallingDef *def = calling_def(class_id, c->step);
    if (c->step > CALLING_STEPS)
        *c = (Calling){ 0 };
    else if (!def || c->taken > 1)
        c->taken = c->count = 0;
    else if (c->count > def->count)
        c->count = def->count;
}

void calling_note(int class_id, int type, int what)
{
    const CallingDef *def = calling_def(class_id, calling_mine.step);
    if (calling_mine.taken && def && def->type == type && def->what == what && calling_mine.count < def->count)
        calling_mine.count++;
}

void calling_event(int class_id, int event)
{
    if (event == EVENT_COMBO || event == EVENT_TEAM || event == EVENT_FUSE)
        calling_note(class_id, CALLING_COMBO, 0);
    else if (event == EVENT_DODGE)
        calling_note(class_id, CALLING_DODGE, 0);
    else if (event == EVENT_BREAK)
        calling_note(class_id, CALLING_BREAK, 0);
}

bool calling_ready(const Calling *c, int class_id)
{
    const CallingDef *def = calling_def(class_id, c->step);
    return def && c->taken && c->count >= def->count;
}

bool calling_offered(const Calling *c, int class_id, int level)
{
    return calling_def(class_id, c->step) && !c->taken && level >= calling_level(c->step);
}

void calling_finish(Calling *c, int class_id)
{
    if (calling_ready(c, class_id))
        *c = (Calling){ .step = c->step + 1 };
}

void calling_goal(const CallingDef *def, char *out, int size)
{
    static const char *verbs[] = { "Győzz le: %d", "Használd harcban: %d", "Kombózz: %d", "Térj ki az ütés elől: %d",
                                   "Szakíts félbe nagy ütést: %d" };
    snprintf(out, size, verbs[def->type], def->count);
}

const char *calling_target(const CallingDef *def)
{
    return def->type == CALLING_KILL ? content_mob(def->what)->name
           : def->type == CALLING_CAST ? content_skill(def->what)->name : "";
}

void calling_reward(int class_id, int step, char *out, int size)
{
    int prize = calling_prize(class_id, step);
    int n = snprintf(out, size, "+%d garas  XP", calling_garas(step));
    if (n < size && prize)
        snprintf(out + n, size - n, "  %s", content_item(prize)->name);
}
