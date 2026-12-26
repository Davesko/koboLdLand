#include "delve_text.h"

#include <stddef.h>

#include "content.h"

static const struct { unsigned char kind; const char *text[BARKS]; } barks[] = {
#define LORD(key, start, half, last, death) { MOB_##key, { start, half, last, death } },
#define MINI(key, start, death) { MOB_##key, { start, NULL, NULL, death } },
#include "barks.def"
};

const char *delve_bark(int kind, int when)
{
    for (size_t i = 0; i < sizeof(barks) / sizeof(barks[0]); i++)
        if (barks[i].kind == kind)
            return barks[i].text[when];
    return NULL;
}
