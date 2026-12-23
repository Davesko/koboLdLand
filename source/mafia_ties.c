#include "mafia_ties.h"

MafiaTies ties_mine;

void ties_clean(MafiaTies *t)
{
    for (int i = 0; i < 4; i++)
        t->trust[i] = i >= FAMILIES ? 0 : t->trust[i] < -100 ? -100 : t->trust[i] > 100 ? 100 : t->trust[i];
    if (t->job_of >= FAMILIES || t->job > 32)
        t->job = t->job_of = t->job_got = 0;
    if (t->guard_of >= FAMILIES || t->guard > 240)
        t->guard = t->guard_of = 0;
}
