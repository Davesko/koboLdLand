#include "finale.h"

#include <stddef.h>

#include "banner.h"
#include "effects.h"
#include "fx.h"
#include "sfx.h"

enum { FIRST = 60, STEP = 200 };

static const char *const cards[][2] = {
    { "Ég a Lángoszlop!", "A Főtéren mindenki rágyújtott." },
    { "Vége a történetnek", "A buli megy tovább." },
    { "koboLdLand", "Készítette a koboLdLand csapat." },
};

static int last, clock_frames;

void finale_reset(void) { last = clock_frames = 0; }

void finale_update(int stage, int32_t x, int32_t y, int32_t z)
{
    enum { CARDS = sizeof(cards) / sizeof(cards[0]) };
    // Betöltéskor nulláról ugrik a végére: az nem most történt.
    if (stage == STAGES && last == STAGES - 1)
        clock_frames = 1;
    last = stage;
    if (!clock_frames)
        return;
    int at = clock_frames++ - FIRST;
    if (at >= CARDS * STEP)
        clock_frames = 0;
    else if (at >= 0)
    {
        if (at % STEP == 0)
        {
            banner_show(cards[at / STEP][0], cards[at / STEP][1]);
            sfx_play(SFX_BLESS, 0);
        }
        if (at % 25 == 0)
        {
            static const uint16_t colors[] = { RGB15(31, 26, 8), RGB15(31, 13, 6), RGB15(14, 31, 20), RGB15(24, 16, 31) };
            effects_burst(x, y + FX(1.4), z, colors[at / 25 & 3]);
        }
    }
}
