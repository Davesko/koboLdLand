#include "vows.h"

#include "air.h"
#include "net_party.h"
#include "regions.h"

uint8_t vow_mine, vow_level;

static const struct { const char *name, *text, *oath; } vows[VOWS] = {
    [VOW_NONE]  = { "Semmi fogadalom", "Iszol, eszel, élsz, mint a többi.", "Feloldozva. A tüdőm nevében." },
    [VOW_DRY]   = { "Száraz torok", "Ital és kaja nem gyógyít. Ölésért +15%.", "Megesküdtél. A májad sír örömében." },
    [VOW_PAPER] = { "Papírbőr", "Az életed 65%-a marad. Ölésért +25%.", "Megesküdtél. Huzatba ne állj." },
    [VOW_NIGHT] = { "Éjjeli műszak", "Ölésért éjjel +15%, nappal -50%.", "Megesküdtél. Anyádnak ne mondd el." },
};

const char *vow_name(int vow) { return vows[vow_clean(vow)].name; }
const char *vow_text(int vow) { return vows[vow_clean(vow)].text; }
const char *vow_oath(int vow) { return vows[vow_clean(vow)].oath; }

int vow_of(const NetParty *p, int i) { return vow_clean(p->view.players[i].vow); }
bool vow_dry(const NetParty *p, int i) { return vow_of(p, i) == VOW_DRY; }

// Különben alkonyatkor megesküdne, hajnalban letenné, és ingyen volna a jutalom.
bool vow_free(int vow, int level) { return vow == VOW_NONE || level > vow_level || level >= LEVEL_MAX; }

void vow_stats(int vow, Stats *stats)
{
    if (vow == VOW_PAPER)
        stats->value[STAT_HP] = stats->value[STAT_HP] * VOW_PAPER_HP / 100;
}

int vow_pct(const NetParty *p, int i, int y)
{
    switch (vow_of(p, i))
    {
        case VOW_DRY:   return VOW_DRY_PCT;
        case VOW_PAPER: return VOW_PAPER_PCT;
        case VOW_NIGHT: return air_night(p, y) ? VOW_NIGHT_PCT : indoor(y >> 4) ? 0 : -VOW_DAY_PCT;
    }
    return 0;
}

int vow_garas(NetParty *p, int i, int y, int garas)
{
    int pct = vow_pct(p, i, y);
    if (!pct)
        return garas;
    int all = garas * (100 + pct);
    return all / 100 + rng_chance(&p->rng, all % 100, 100);
}
