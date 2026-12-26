#include "orders.h"

Orders orders_mine;

Order order_at(int city, int day, const Craft *c)
{
    // A sorszám csak a mesterségtől, a naptól és a várostól függ, a lista a tudástól.
    Order pool[RECIPES_EACH * 2];
    int n = 0, skills[RECIPES_EACH * 2];
    if (!c->prof)
        return (Order){ 0 };
    for (int i = 0; i < craft_recipe_count(c->prof); i++)
    {
        const RecipeDef *r = craft_recipe(c->prof, i);
        // Amit rég kinőtt, azt már nem kérik tőle.
        if (!craft_knows(c, i) || r->skill > c->skill || r->skill + 120 < c->skill)
            continue;
        if (r->out == OUT_GOOD && craft_good(r->id) && craft_good(r->id)->kind != GOOD_MAGIC)
        {
            skills[n] = r->skill;
            pool[n++] = (Order){ GOOD_BASE + r->id, 2 + r->count };
        }
        skills[n] = r->skill;
        pool[n++] = (Order){ r->need[0].mat, 4 + 2 * r->need[0].n };
    }
    if (!n)
        return (Order){ 0 };
    Rng rng;
    rng_init(&rng, day * 7919u + city * 131u + c->prof * 17u);
    int pick = rng_range(&rng, 0, n - 1);
    Order o = pool[pick];
    // Annyit kér, amennyit a bére is megér: a drága holmiból kevesebbet.
    int most = order_garas(skills[pick]) / craft_worth(o.kind);
    if (most < 1)
        most = 1;
    if (most > craft_stack(o.kind))
        most = craft_stack(o.kind);
    if (o.count > most)
        o.count = most;
    return o;
}

bool order_done(int city, int day) { return orders_mine.day == day && orders_mine.done >> city & 1; }

bool order_ready(int city, int day, const Craft *c)
{
    Order o = order_at(city, day, c);
    return o.count && !order_done(city, day) && craft_have(c, o.kind) >= o.count;
}

bool order_finish(int city, int day, Craft *c)
{
    Order o = order_at(city, day, c);
    if (!order_ready(city, day, c) || !craft_take(c, o.kind, o.count))
        return false;
    if (orders_mine.day != day)
        orders_mine = (Orders){ .day = day };
    orders_mine.done |= 1 << city;
    if (c->skill < craft_skill_cap(c))
        c->skill++;
    return true;
}

int order_garas(int skill) { return 30 + (skill > SKILL_CAP ? SKILL_CAP : skill) * 3 / 5; }
