#include "rovers_door.h"

#include <nds.h>

#include "prefs.h"
#include "rovers_ui.h"

void rovers_door_reset(void)
{
    if (isDSiMode())
        rovers_ui_reset();
}

void rovers_door_update(const HostPacket *view, const Hero *hero, int local)
{
    if (isDSiMode())
        rovers_ui_update(view, hero, local);
}

void rovers_door_draw(const Hero *hero, int frame)
{
    if (isDSiMode())
        rovers_ui_draw(hero, frame);
}

bool rovers_door_offer(const Hero *hero) { return isDSiMode() && rovers_ui_offer(hero); }
const char *rovers_door_hint(const Hero *hero) { return isDSiMode() ? rovers_ui_hint(hero) : NULL; }

void rovers_door_talk(const Hero *hero)
{
    if (isDSiMode())
        rovers_ui_talk(hero);
}

bool rovers_door_spot(int slot, int32_t *x, int32_t *z, bool *down) { return isDSiMode() && rovers_ui_spot(slot, x, z, down); }

bool rovers_door_row(char *out, int size)
{
    if (isDSiMode())
        rovers_ui_row(out, size);
    return isDSiMode();
}

void rovers_door_book(void)
{
    if (isDSiMode())
        rovers_ui_book();
}

int rovers_door_pace(void) { return isDSiMode() ? prefs_rovers() : ROVERS_OFF; }
