#include "story.h"

#include "net.h"
#include "net_party.h"

// A tájakat a főszál nyitja. Próbához az L + R + SELECT mindent kinyit.
static bool everything;

int story_stage(void)
{
    return everything ? STAGES : party_story(net_party());
}

bool story_open(const Passage *gate)
{
    return story_stage() >= gate->need && story_may_enter(gate->tx, gate->tz);
}

bool story_may_enter(int x, int z)
{
    return story_stage() >= story_need(x, z);
}

bool story_trial(void)
{
    return everything;
}

void story_unlock_all(void)
{
    everything = !everything;
}
