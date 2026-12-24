// A napi első győzelem bónusza: dungeononként egyszer jár. Futtatás: make test

#include <assert.h>
#include <stdio.h>

#include "content.h"
#include "craft_work.h"
#include "daily.h"
#include "hall.h"
#include "net_party.h"
#include "prizes.h"
#include "regions.h"

static bool busy;
static int sent, last_hall, last_flags;
bool net_craft_busy(void) { return busy; }
void net_craft_action(int action, int arg, int arg2) { assert(action == QUEST); sent++; last_hall = arg; last_flags = arg2; }
void panel_notice(const char *text) { (void)text; }

int main(void)
{
    for (int hall = 0; hall < HALL_COUNT; hall++)
        assert(daily_due(hall));
    assert(!daily_due(-1) && !daily_due(HALL_COUNT));
    daily_kill(MOB_WOLF);
    daily_update();
    assert(!sent);
    // Amíg a gazda mással foglalkozik, vár, de nem vész el.
    busy = true;
    daily_kill(MOB_TOLLMAN);
    daily_kill(MOB_MOON);
    daily_update();
    assert(!sent && !daily_due(6) && !daily_due(5) && daily_due(4));
    busy = false;
    for (int i = 0; i < 5; i++)
        daily_update();
    assert(sent == 2 && last_hall == 6 && last_flags == PRIZE_HALL);
    daily_kill(MOB_TOLLMAN);
    daily_update();
    assert(sent == 2);
    // Másnap újra jár.
    daily_mine.day--;
    assert(daily_due(6));
    daily_kill(MOB_TOLLMAN);
    daily_update();
    assert(sent == 3 && !daily_due(6) && daily_due(5));
    puts("A napi első győzelem rendben.");
    return 0;
}
