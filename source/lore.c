#include "lore.h"

#include "elements.h"

uint32_t lore_mine;

uint32_t lore_clean(uint32_t saved) { return saved & ((1u << REACTIONS) - 1) & ~1u; }
bool lore_known(int r) { return r > 0 && r < REACTIONS && lore_mine >> r & 1; }
int lore_count(void) { return __builtin_popcount(lore_mine); }

int lore_note(int r)
{
    if (r <= 0 || r >= REACTIONS || lore_known(r))
        return 0;
    lore_mine |= 1u << r;
    return LORE_GARAS + (lore_count() == REACTIONS - 1 ? LORE_ALL : 0);
}
