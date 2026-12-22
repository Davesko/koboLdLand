#include "dialog.h"

#include <stddef.h>

#include "content.h"
#include "fx.h"

#define TALK_RANGE FX(1.5)
#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

// A dialogs.def háromszor olvasódik be, mindig más sorai kellenek belőle.
#define RESIDENT(id, key, ...) RESIDENT_##key = id,
#define SCENE(...)
#define SAY(...)
#define STAGE(...)
enum
{
#include "dialogs.def"
};
#undef RESIDENT

const Resident residents[] = {
#define RESIDENT(id, key, name, x, z, body, breed, hair, skin, coat, clothes) \
    { id, name, x, z, BODY_##body, breed, hair, skin, coat, ITEM_##clothes },
#include "dialogs.def"
#undef RESIDENT
};
const int resident_count = COUNT(residents);
#undef SCENE
#undef SAY
#undef STAGE

const DialogLine dialog_lines[] = {
#define RESIDENT(...)
#define SCENE(id, who, first, last) { id, RESIDENT_##who, first, last, NULL, NULL },
#define SAY(speaker, text) { 0, 0, 0, 0, speaker, text },
#define STAGE(text) { 0, 0, 0, 0, NULL, text },
#include "dialogs.def"
#undef RESIDENT
#undef SCENE
#undef SAY
#undef STAGE
};
const int dialog_line_count = COUNT(dialog_lines);

static int matches(const DialogLine *line, const Resident *who, int stage)
{
    return line->scene && line->resident == who->id && stage >= line->first
           && stage <= line->last;
}

static int scene_count(const Resident *who, int stage)
{
    int count = 0;
    for (int i = 0; i < dialog_line_count; i++)
        count += matches(&dialog_lines[i], who, stage);
    return count;
}

int dialog_present(const Resident *who, int stage)
{
    return who->body == BODY_EXTRA || scene_count(who, stage) > 0;
}

const Resident *dialog_near(int32_t x, int32_t z, int stage)
{
    const Resident *best = NULL;
    int32_t range = TALK_RANGE;
    for (int i = 0; i < resident_count; i++)
    {
        const Resident *who = &residents[i];
        int32_t dx = who->x * FX_ONE + FX_ONE / 2 - x;
        int32_t dz = who->z * FX_ONE + FX_ONE / 2 - z;
        if (dx > range || dx < -range || dz > range || dz < -range)
            continue;
        int32_t distance = fx_length(dx, dz);
        if (distance < range && who->body != BODY_EXTRA && dialog_present(who, stage))
        {
            range = distance;
            best = who;
        }
    }
    return best;
}

int dialog_start(const Resident *who, int stage, int turn)
{
    int count = scene_count(who, stage);
    if (!count)
        return -1;
    turn %= count;
    for (int i = 0; i < dialog_line_count; i++)
        if (matches(&dialog_lines[i], who, stage) && turn-- == 0)
            return dialog_next(i);
    return -1;
}

int dialog_next(int line)
{
    line++;
    return line < dialog_line_count && !dialog_lines[line].scene ? line : -1;
}
