#include "daily.h"

#include <time.h>

#include "craft_work.h"
#include "hall.h"
#include "net_party.h"
#include "panel.h"
#include "prizes.h"
#include "regions.h"

Daily daily_mine;
static uint16_t unpaid;

int daily_today(void) { return (uint16_t)(time(NULL) / (24 * 60 * 60)); }

bool daily_due(int hall)
{
    return (unsigned)hall < HALL_COUNT && (daily_mine.day != daily_today() || !(daily_mine.halls >> hall & 1));
}

void daily_kill(int kind)
{
    int hall = hall_index(kind);
    if (!daily_due(hall))
        return;
    if (daily_mine.day != daily_today())
        daily_mine = (Daily){ .day = daily_today() };
    daily_mine.halls |= 1 << hall;
    unpaid |= 1 << hall;
}

void daily_update(void)
{
    for (int hall = 0; hall < HALL_COUNT && unpaid; hall++)
        if (unpaid >> hall & 1 && !net_craft_busy())
        {
            unpaid &= ~(1 << hall);
            net_craft_action(QUEST, hall, PRIZE_HALL);
            panel_notice("Ma először győztél itt: nagy bónusz!");
            return;
        }
}
