#include "folk.h"

#include <stddef.h>
#include <string.h>

const Folk folk_list[] = {
#define FOLK(tongue, name, job, cry, pitch, tract, pace, rasp, shake) { name, job, { cry, pitch, tract, pace, rasp, shake, TONGUE_##tongue } },
#include "folk.def"
#undef FOLK
};
const int folk_count = sizeof(folk_list) / sizeof(folk_list[0]);

static const Folk *find(const char *name)
{
    for (int i = 0; i < folk_count; i++)
        if (!strcmp(folk_list[i].name, name))
            return &folk_list[i];
    return NULL;
}

const char *folk_job(const char *name)
{
    const Folk *f = find(name);
    return f ? f->job : NULL;
}

Voice folk_voice(const char *name)
{
    const Folk *f = find(name);
    if (f)
        return f->voice;
    uint32_t h = 2166136261u;
    while (*name)
        h = (h ^ (uint8_t)*name++) * 16777619u;
    return (Voice){ NULL, 85 + h % 180, 88 + (h >> 8) % 44, 76 + (h >> 14) % 60, (h >> 20) % 26, (h >> 26) % 14, (h >> 5) % TONGUES };
}
