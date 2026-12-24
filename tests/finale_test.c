// A történet vége: a záró felirat egyszer fut le, amikor tényleg most lett vége.

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "banner.h"
#include "effects.h"
#include "finale.h"
#include "sfx.h"

static HostPacket packet;
static int cards, bursts;
static char first[64];

const HostPacket *net_party(void) { return &packet; }
int party_story(const HostPacket *v) { return v->rewards[0].journal.stage[LINE_MAIN]; }
void sfx_play(SfxId id, int32_t distance) { (void)id; (void)distance; }
void effects_burst(int32_t x, int32_t y, int32_t z, rgb color) { (void)x; (void)y; (void)z; (void)color; bursts++; }
void banner_show(const char *title, const char *under)
{
    assert(title && under);
    if (!cards++)
        snprintf(first, sizeof(first), "%s", title);
}

static void run(int stage, int frames)
{
    packet.rewards[0].journal.stage[LINE_MAIN] = stage;
    while (frames-- > 0)
        finale_update(stage, 0, 0, 0);
}

int main(void)
{
    // Betöltés egy kész karakterrel: ég az oszlop, de felirat nincs.
    finale_reset();
    run(0, 10);
    run(STAGES, 2000);
    assert(finale_done() && !cards);

    finale_reset();
    run(0, 10);
    run(STAGES - 1, 100);
    assert(!finale_done() && !cards);
    run(STAGES, 2000);
    assert(finale_done() && cards == 3 && bursts > 10 && !strcmp(first, "Ég a Lángoszlop!"));
    run(STAGES, 2000);
    assert(cards == 3);
    puts("Finálé: rendben");
    return 0;
}
