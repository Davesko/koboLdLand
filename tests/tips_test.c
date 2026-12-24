// Az első lépések: minden tanács egyszer jön, a maga idejében, és a tudót nem zavarja.

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "net_party.h"
#include "tips.h"

static uint8_t seen;

// Hány képkockáig látszik a tanács a következő n-ben.
static int shown(TipView v, int n, int tip)
{
    int count = 0;
    while (n-- > 0)
    {
        const char *text = tips_update(&v, &seen);
        count += text && !strcmp(text, tips_text(tip));
    }
    return count;
}

int main(void)
{
    const TipView calm = { .level = 1, .action = -1, .quiet = true };
    TipView v = calm;
    tips_reset();
    // Aki áll, annak elmondja, hogyan induljon el. Egyszer.
    assert(shown(v, 600, TIP_WALK) == TIP_FRAMES + 1);
    assert(shown(v, 2000, TIP_WALK) == 0);
    // Harcban a sebzés és a kitérés jön, a teli életűnek az ital nem.
    v.fight = v.potion = true;
    assert(shown(v, 700, TIP_STRIKE) > TIP_FRAMES);
    v.weak = v.danger = true;
    assert(shown(v, TIP_GAP + TIP_FRAMES + 2, TIP_DRINK) > 0);
    assert(shown(v, 2 * TIP_GAP + TIP_FRAMES, TIP_ROLL) > 0);
    // Betöltés után sem kezdi elölről.
    tips_reset();
    v = calm;
    assert(shown(v, 2000, TIP_WALK) == 0);

    // Aki magától is tudja, annak nem szól.
    seen = 0;
    tips_reset();
    v = calm;
    v.action = PERFECT;
    tips_update(&v, &seen);
    v.action = EVADE;
    tips_update(&v, &seen);
    v = calm;
    v.fight = v.danger = true;
    assert(shown(v, 3000, TIP_STRIKE) == 0 && shown(v, 3000, TIP_ROLL) == 0);

    // Más üzenetet nem ír felül, és a régi karaktert békén hagyja.
    seen = 0;
    tips_reset();
    v = calm;
    v.quiet = false;
    assert(shown(v, 2000, TIP_WALK) == 0 && !seen);
    v = calm;
    v.level = TIPS_LEVEL + 1;
    assert(shown(v, 2000, TIP_WALK) == 0 && !seen);
    puts("Tanácsok: rendben");
    return 0;
}
