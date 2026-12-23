#include "casino_door.h"

#include <nds.h>
#include <stdio.h>

#include "casino_draw.h"
#include "casino_ui.h"
#include "slots.h"

uint16_t casino_day;

void casino_init(void)
{
    if (isDSiMode())
        casino_draw_init();
}

void casino_update(const HostPacket *view, int local)
{
    if (isDSiMode())
        casino_window_update(view, local);
}

int casino_near(const Hero *hero) { return casino_spot(hero->x >> 12, hero->z >> 12); }
bool casino_offer(const Hero *hero) { return isDSiMode() && casino_near(hero) >= 0; }
bool casino_shown(void) { return isDSiMode() && casino_window_shown(); }
bool casino_close(void) { return isDSiMode() && casino_window_close(); }
int casino_stage(void) { return isDSiMode() ? casino_window_stage() : STAGE_NONE; }

const char *casino_hint(const Hero *hero)
{
    static const char *const tables[] = { "A: rulett", "A: blackjack", "A: póker" };
    static char text[40];
    int spot = casino_near(hero);
    if (spot < 0)
        return NULL;
    if (!isDSiMode())
        return "A kaszinóhoz DSi mód kell";
    if (spot == SPOT_CASH)
        return "A: zsetonpénztár";
    if (spot < SPOT_SLOT)
        return tables[spot];
    snprintf(text, sizeof(text), "A: %s", slot_name(spot - SPOT_SLOT));
    return text;
}
