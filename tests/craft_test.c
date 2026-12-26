// A mesterségek szabályai: táblák, szintezés, készítés. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "trades.h"
#include "craft.h"
#include "craft_game.h"
#include "duties.h"
#include "fx.h"
#include "menu_style.h"

static Rng rng;

// A rajzolás itt nem kell.
static uint8_t row[UI_WIDTH];
uint8_t *ui_row(int y) { (void)y; return row; }
void ui_fill(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void ui_outline(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void ui_sprite_double(int a, int b, int w, int h, int x, int y, int r)
{
    (void)a; (void)b; (void)w; (void)h; (void)x; (void)y; (void)r;
}
void card(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void label(int x, int y, int c, const char *text) { (void)x; (void)y; (void)c; (void)text; }
void wood(int y, int h) { (void)y; (void)h; }

// Aki hozzá sem ér, annak rossz, és minden játék véget ér.
static void test_game(int p)
{
    for (int hard = 0; hard < 4; hard++)
        for (int seed = 1; seed < 40; seed++)
        {
            for (int mode = 0; mode < 2; mode++) // Semmit, illetve össze-vissza
            {
                craft_game_start(p, seed, hard);
                int score = -1, frames = 0;
                for (; score < 0; frames++)
                {
                    assert(craft_game_running() && frames < 900);
                    bool press = mode && frames % 5 == 0;
                    score = craft_game_update(press, press, rng_range(&rng, 0, 255), rng_range(&rng, 24, 150));
                    craft_game_draw();
                }
                assert(!craft_game_running() && score <= 100);
                assert(score < SCORE_PERFECT || p == PROF_TINKER); // Négy kapcsolót vakon is el lehet találni
                assert(mode || score < SCORE_GOOD);
            }
        }
}

// A hét játék egymástól független, ezért egyszerre futnak, mindegyik saját folyamatban.
static void test_games(void)
{
    pid_t child[PROF_COUNT];
    fflush(stdout);
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
    {
        child[p] = fork();
        assert(child[p] >= 0);
        if (!child[p])
        {
            rng_init(&rng, 5 + p);
            test_game(p);
            _exit(0);
        }
    }
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
    {
        int status;
        assert(waitpid(child[p], &status, 0) == child[p] && WIFEXITED(status) && !WEXITSTATUS(status));
    }
    // A jó üstkeverő mestermunkát ad.
    static const int8_t circle[8][2] = { { 0, 40 }, { 28, 28 }, { 40, 0 }, { 28, -28 }, { 0, -40 }, { -28, -28 },
                                         { -40, 0 }, { -28, 28 } };
    craft_game_start(PROF_ALCHEMIST, 1, 0);
    int score = -1;
    for (int f = 0; score < 0; f++)
        score = craft_game_update(true, f == 0, 128 + circle[f / 6 % 8][0], 92 + circle[f / 6 % 8][1]);
    assert(score >= SCORE_PERFECT);
}

static void test_tables(void)
{
    for (int id = 1; id < MAT_END; id++)
        assert(craft_material(id));
    for (int g = 0; g < GATHER_GROUPS; g++)
    {
        for (int t = 0; t < TIERS; t++)
        {
            const MaterialDef *m = craft_material(craft_gathered(g, t));
            assert(m->group == g && m->tier == t + 1);
        }
        assert(craft_material(craft_rare(g))->group == g);
        int masters = 0;
        for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
            masters += craft_master_of(p, g);
        assert(masters);
    }
    uint8_t made[GOOD_END] = { 0 };
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
    {
        int n = craft_recipe_count(p), sources[5] = { 0 }, taught = 1;
        assert(n >= 12 && n <= RECIPES_EACH);
        assert(craft_recipe(p, 0)->skill == 1 && craft_recipe(p, 0)->source == FROM_TEACH);
        for (int i = 0; i < n; i++)
        {
            const RecipeDef *r = craft_recipe(p, i);
            sources[r->source]++;
            assert(r->source == FROM_QUEST || i == 0 || r->skill >= craft_recipe(p, i - 1)->skill);
            assert(r->out != OUT_GOOD || craft_good(r->id));
            assert(r->out != OUT_ITEM || (content_item(r->id) && content_item(r->id)->min_level <= 10));
            if (r->out == OUT_GOOD)
                made[r->id] = 1;
            // A tanított receptek hézag nélkül elvisznek a 300. szintig.
            if (r->source == FROM_TEACH)
            {
                assert(r->skill - taught < 65);
                taught = r->skill;
            }
            for (int k = 0; k < NEEDS; k++)
                assert(!r->need[k].n || craft_material(r->need[k].mat));
        }
        assert(SKILL_CAP - taught < 65);
        assert(sources[FROM_DROP] && sources[FROM_HIDDEN] && sources[FROM_TRY] && sources[FROM_QUEST] == 2);
    }
    for (int id = 1; id < GOOD_END; id++)
        assert(!craft_good(id) || made[id] || craft_good(id)->kind == GOOD_MAGIC);
}

static void stock(Craft *c)
{
    for (int id = 1; id < MAT_END; id++)
        c->mats[id] = 90;
}

// Mindig a legjobb ismert receptet készíti. Mennyi munka a 300. szint?
static void test_levelling(void)
{
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
    {
        Craft c = { 0 };
        craft_choose(&c, p);
        int crafts = 0, mats = 0, price = 0;
        while (c.skill < SKILL_CAP)
        {
            stock(&c);
            price += craft_rank_price(&c);
            craft_rank_up(&c);
            int best = -1, hue = 0;
            Parts parts = craft_plain(p); // A legjobb érc, amihez már ért
            for (int m = 0; m < TIERS; m++)
            {
                Parts next = parts;
                next.main = m;
                if (parts_skill(&next) <= c.skill)
                    parts = next;
            }
            for (int i = 0; i < craft_recipe_count(p); i++)
            {
                const RecipeDef *r = craft_recipe(p, i);
                if (craft_teachable(&c, i))
                {
                    craft_learn(&c, i);
                    price += craft_price(r);
                }
                if (craft_knows(&c, i) && (int)craft_hue(&c, r, &parts) >= hue)
                {
                    best = i;
                    hue = craft_hue(&c, r, &parts);
                }
            }
            assert(best >= 0 && hue > HUE_GREY);
            CraftResult out;
            assert(craft_make(&rng, &c, best, &parts, 60, 10, &out));
            for (int k = 0; k < NEEDS; k++)
                mats += craft_recipe(p, best)->need[k].n;
            assert(++crafts < 2000);
        }
        printf("%-16s %3d munka, %4d anyag, %4d garas a 300. szintig\n", craft_prof_name(p), crafts, mats, price);
        assert(crafts > 330 && crafts < 600);
    }
}

// A küldetéssor: nyolc lépés, mindegyik teljesíthető azon a szinten, amikor kapható.
static void test_duties(void)
{
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
    {
        Craft c = { 0 };
        craft_choose(&c, p);
        duty_mine = (Duty){ 0 };
        assert(!duty_def(p, DUTY_STEPS));
        for (int s = 0; s < DUTY_STEPS; s++)
        {
            const DutyDef *d = duty_def(p, s);
            char text[96];
            assert(d && d->prof == p && d->count > 0 && d->count < STACK_MAX);
            assert(s == 0 || duty_skill(s) > duty_skill(s - 1));
            assert(d->type != DUTY_KILL || content_mob(d->what));
            assert((d->type != DUTY_GATHER && d->type != DUTY_DELIVER) || strcmp(craft_kind_name(d->what), "?"));
            if (d->type == DUTY_CRAFT)
            {
                const RecipeDef *r = craft_recipe(p, d->what);
                assert(r && r->source == FROM_TEACH && r->skill <= duty_skill(s));
            }
            if (d->type == DUTY_DELIVER && d->what >= GOOD_BASE)
            {
                bool can = false;
                for (int i = 0; i < craft_recipe_count(p); i++)
                {
                    const RecipeDef *r = craft_recipe(p, i);
                    can |= r->out == OUT_GOOD && r->id == d->what - GOOD_BASE && r->source == FROM_TEACH
                           && r->skill <= duty_skill(s);
                }
                assert(can);
            }
            assert(strlen(duty_target(d)) + strlen(duty_verb(d)) < 45);
            duty_reward(p, s, text, sizeof(text));
            assert(strlen(text) < 64);
            c.rank = duty_skill(s) / RANK_STEP; // Ennyi rang kell hozzá, és annyi lépés már megvan
            assert(s >= duty_rank_steps(c.rank));
            c.skill = duty_skill(s) - 1;
            assert(!s || !duty_offered(&duty_mine, &c));
            c.skill = duty_skill(s);
            assert(duty_offered(&duty_mine, &c) && !duty_ready(&duty_mine, &c));
            duty_note(&c, d->type, d->what, 99); // Elvállalás előtt nem számít
            duty_mine.taken = 1;
            assert(!duty_ready(&duty_mine, &c));
            if (d->type == DUTY_DELIVER)
                craft_add(&c, d->what, d->count);
            else
            {
                duty_note(&c, d->type, d->what + 1, 1);
                assert(!duty_mine.count);
                duty_note(&c, d->type, d->what, d->count);
            }
            assert(duty_ready(&duty_mine, &c));
            duty_finish(&duty_mine, &c);
            assert(duty_mine.step == s + 1 && !duty_mine.taken && c.skill > duty_skill(s));
            assert(d->type != DUTY_DELIVER || !craft_have(&c, d->what));
            assert(duty_recipe(p, s) < 0 || craft_knows(&c, duty_recipe(p, s)));
        }
        assert(content_item(duty_prize(p, DUTY_STEPS - 1)) && !duty_offered(&duty_mine, &c));
    }
}

static void test_making(void)
{
    Craft c = { 0 };
    CraftResult out;
    int index = -1;
    assert(!craft_make(&rng, &c, 0, NULL, 50, 10, &out));
    craft_choose(&c, PROF_SMITH);
    assert(!craft_make(&rng, &c, 0, NULL, 50, 10, &out)); // Nincs anyag
    c.mats[MAT_COPPER] = 9;
    assert(craft_make(&rng, &c, 0, NULL, 95, 10, &out) && c.mats[MAT_COPPER] == 5);
    assert(out.item.base_id == ITEM_PLATE_HANDS && out.item.rarity == RARITY_RARE && item_valid(&out.item));
    assert(craft_make(&rng, &c, 0, NULL, 10, 10, &out) && out.item.rarity == RARITY_COMMON);
    assert(!craft_make(&rng, &c, 0, NULL, 50, 10, &out));

    // Kísérlet: közel, túl korai, eltalálta
    uint8_t wrong[NEEDS] = { MAT_COPPER, MAT_FLAX, 0 }, right[NEEDS] = { MAT_BONE, MAT_COPPER, 0 };
    stock(&c);
    c.skill = 10;
    assert(craft_try(&c, wrong, &index) == TRY_WARM && c.mats[MAT_FLAX] == 89);
    assert(craft_try(&c, right, &index) == TRY_EARLY && c.mats[MAT_BONE] == 90);
    c.skill = 50;
    assert(craft_try(&c, right, &index) == TRY_FOUND && craft_knows(&c, index));

    // Tekercs és jegyzet: amíg van mit tanulni
    int read = 0, tricks = 0, got;
    while ((got = craft_read(&rng, &c, MAT_SCROLL)) != READ_NOTHING)
        got >= 0 ? read++ : tricks++;
    assert(read >= 2 && tricks == 13 && c.skill == 75 && c.mats[MAT_SCROLL] == 90 - read - tricks);

    // A rang megállítja a fejlődést, amíg a mester nem emeli.
    c.skill = 75;
    stock(&c);
    for (int i = 0; i < 20; i++)
        craft_make(&rng, &c, 0, NULL, 95, 10, &out);
    assert(c.skill == 75 && craft_rank_price(&c) && craft_rank_up(&c) && !craft_rank_price(&c));

    // Váltás: nulláról, de az anyag marad.
    craft_choose(&c, PROF_COOK);
    assert(c.skill == 1 && c.rank == 0 && c.known == 1 && c.mats[MAT_IRON] == 90);

    // Rúna és kő: erősít, lecserélhető, a kovács után is megmarad.
    Item sword, better;
    Stats plain = { 0 }, strong = { 0 };
    item_make(&rng, ITEM_SWORD, RARITY_FINE, 10, &sword);
    item_add_stats(&sword, &plain);
    assert(craft_enchant(&sword, G_RUNE_CLAW) && craft_enchant(&sword, G_GEM_GOLD) && !craft_enchant(&sword, G_STEW));
    assert(item_valid(&sword));
    item_add_stats(&sword, &strong);
    assert(strong.value[STAT_ATTACK] == plain.value[STAT_ATTACK] + scale_by_level(2, 10));
    assert(strong.value[STAT_CRIT] == plain.value[STAT_CRIT] + 18);
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 10, &better);
    item_keep_extras(&better, &sword);
    assert(item_valid(&better) && better.affixes[EXTRA_RUNE].extra == G_RUNE_CLAW);
    better.affixes[EXTRA_RUNE].extra = 200; // Hibás csomag
    assert(!item_valid(&better));

    c.quick = G_STEW;
    c.goods[G_STEW] = 1;
    assert(craft_take(&c, GOOD_BASE + G_STEW, 1) && !c.quick);
}

// Alkatrészek: minden anyag másmilyen tárgyat ad, a jele végigkíséri mindenhová.
static void test_parts(void)
{
    static const uint8_t items[] = { ITEM_SWORD, ITEM_SHIELD, ITEM_PLATE_BODY, ITEM_CLOTH_HEAD, ITEM_LEATHER_LEGS, ITEM_RING, ITEM_AMULET };
    unsigned seen = 0;
    int looks[256] = { 0 };
    for (unsigned t = 0; t < sizeof(items); t++)
        for (int m = 0; m < MAIN_COUNT; m++)
            for (int b = 0; b < BIND_COUNT; b++)
                for (int d = 0; d < DECO_ALL; d++)
                    for (int rarity = RARITY_COMMON; rarity <= RARITY_LEGENDARY; rarity++)
                    {
                        Parts p = { GROUP_ORE + b % GATHER_GROUPS, m, b, d, rarity == RARITY_LEGENDARY, 0, 0 }, back;
                        Item item, again;
                        parts_make(&rng, items[t], rarity, 20, &p, &item);
                        assert(item_valid(&item) && item_crafted(&item) && parts_of(&item, &back));
                        assert(back.main == m && back.bind == b && back.deco == d && back.group == p.group && back.heart == p.heart);
                        assert(item_knack(&item) == parts_knack(&p, items[t]) && (d > 0) == (item_knack(&item) != KNACK_NONE));
                        assert(strlen(knack_name(item_knack(&item))) < 12 && item_seed(&item) >= SEED_FIRST);
                        int own = rarity < 3 ? rarity : 3;
                        for (int i = 0; i < own; i++)
                            for (int k = 0; k < i; k++)
                                assert(item.affixes[i].id && item.affixes[i].id != item.affixes[k].id);
                        seen |= item_knacks(&item) | (item_knack(&item) == KNACK_NONE);
                        looks[item_seed(&item)]++;
                        // A kovács fokozata megtartja, a társ gépe a magból ugyanazt látja.
                        item_make(&rng, items[t], RARITY_LEGENDARY, 30, &again);
                        item_keep_extras(&again, &item);
                        assert(item_valid(&again) && item_knack(&again) == item_knack(&item) && item_seed(&again) == item_seed(&item));
                        Item far = { .base_id = items[t], .rarity = rarity, .level = 1 };
                        far.affixes[EXTRA_SEED].extra = item_seed(&item);
                        parts_show(&far);
                        assert(item_knack(&far) == item_knack(&item));
                    }
    assert(seen == (1u << KNACK_COUNT) - 1);
    int kinds = 0;
    for (int i = 0; i < 256; i++)
        kinds += looks[i] > 0;
    assert(kinds == MAIN_COUNT * DECO_ALL * 2);

    Item bad;
    item_make(&rng, ITEM_SWORD, RARITY_LEGENDARY, 20, &bad);
    assert(!item_crafted(&bad) && item_valid(&bad));
    bad.affixes[3].id = ITEM_CRAFTED + KNACK_TALK; // Hamis jel
    assert(!item_valid(&bad));

    // Az anyag megfogy, ugyanabból kettő összeadódik, a szív egy fokot emel.
    Craft c = { 0 };
    CraftResult out;
    craft_choose(&c, PROF_SMITH);
    c.skill = 300; c.rank = 3; c.known = 0xffff;
    Parts p = { .group = GROUP_ORE, .main = 0, .bind = 1, .deco = 1 };
    c.mats[MAT_COPPER] = 5; c.mats[MAT_HIDE] = 2;
    assert(!craft_affordable(&c, craft_recipe(PROF_SMITH, 0), &p)); // 4 + 2 réz kell
    c.mats[MAT_COPPER] = 6;
    assert(craft_make(&rng, &c, 0, &p, 60, 40, &out) && !c.mats[MAT_COPPER] && !c.mats[MAT_HIDE]);
    assert(out.item.level == 15 && item_knack(&out.item) == KNACK_GREED);
    stock(&c);
    p = (Parts){ .group = GROUP_ORE, .main = 3, .bind = 9, .deco = 9, .heart = true };
    assert(craft_make(&rng, &c, 11, &p, 95, 40, &out) && out.item.rarity == RARITY_LEGENDARY && out.item.level == 40);
    assert(c.mats[MAT_BOSSHEART] == 89 && item_knack(&out.item) == KNACK_FIRE);
    // Annyit ér, mint a legjobb legendás bosskard: se sokkal kevesebbet, se sokkal többet.
    int64_t loot = 0;
    Stats mine = { 0 };
    item_add_stats(&out.item, &mine);
    for (int k = 0; k < 400; k++)
    {
        Item drop;
        Stats s = { 0 };
        item_make(&rng, ITEM_SUNEDGE, RARITY_LEGENDARY, 40, &drop);
        item_add_stats(&drop, &s);
        loot += s.value[STAT_ATTACK];
    }
    printf("Legendás kard támadása: zsákmány %d, készített %d\n", (int)(loot / 400), mine.value[STAT_ATTACK]);
    assert(mine.value[STAT_ATTACK] * 100 > loot / 400 * 90 && mine.value[STAT_ATTACK] * 100 < loot / 400 * 130);
    c.skill = 200;
    assert(!craft_make(&rng, &c, 0, &p, 95, 40, &out)); // A szívhez kevés
}

// Bossrajzok, adalékok, szétszedés.
static void test_trades(void)
{
    Trades t = { 0 };
    int first = 0;
    for (int n = 0; n < 200; n++)
        for (int hall = 0; hall < LORD_COUNT; hall++)
        {
            t = (Trades){ 0 };
            int wins = 1;
            while (!lord_beaten(&t, hall, &rng))
                wins++;
            assert(wins <= 3 && lord_known(&t, hall) && !lord_beaten(&t, hall, &rng));
            first += wins == 1;
        }
    assert(first > 1000 && first < 1400);

    // Bossrajzos kard: szív kell hozzá, és két fogást tud.
    Craft c = { .prof = PROF_SMITH, .rank = 3, .skill = 300, .known = 0xffff };
    stock(&c);
    CraftResult out;
    int sword = 0, stew = 0;
    while (craft_recipe(PROF_SMITH, sword)->id != ITEM_SWORD)
        sword++;
    for (int hall = 0; hall < LORD_COUNT; hall++)
    {
        Parts p = { GROUP_ORE, 3, 1, DECO_COUNT + hall, true, 0, 0 };
        stock(&c);
        assert(parts_lord(&p) == hall + 1 && lord_skill(hall) <= SKILL_CAP);
        assert(craft_make(&rng, &c, sword, &p, 95, 50, &out) && c.mats[MAT_BOSSHEART] == 88);
        unsigned mask = item_knacks(&out.item);
        assert(item_valid(&out.item) && out.item.rarity == RARITY_LEGENDARY && __builtin_popcount(mask) == 2);
        assert(strlen(knack_name(item_knack(&out.item))) && strlen(knack_text(item_knack(&out.item))));
        c.skill = lord_skill(hall) - 1;
        p.main = 0;
        p.heart = false;
        assert(!craft_make(&rng, &c, sword, &p, 95, 50, &out));
        c.skill = 300;
    }

    // Adalék: egy anyaggal több, és a készletből is úgy fogy, ahogy készült.
    craft_choose(&c, PROF_COOK);
    c.skill = 300;
    c.rank = 3;
    c.known = 0xffff;
    while (craft_recipe(PROF_COOK, stew)->out != OUT_GOOD)
        stew++;
    const RecipeDef *r = craft_recipe(PROF_COOK, stew);
    for (int spice = 0; spice < SPICE_COUNT; spice++)
    {
        if (!spice_fits(r->id, spice))
            continue;
        stock(&c);
        c.goods[r->id] = 0;
        t = (Trades){ 0 };
        Parts p = { .spice = spice };
        assert(craft_make(&rng, &c, stew, &p, 70, 10, &out) && out.count == r->count + spice_extra(spice));
        batch_add(&t, r->id, spice, out.count);
        int all = 0, before = 0;
        for (int k = 0; k < NEEDS; k++)
            before += r->need[k].n;
        for (int m = 1; m < MAT_END; m++)
            all += craft_material(m) ? 90 - c.mats[m] : 0;
        assert(all == before + (spice > 0));
        int kept = spice == SPICE_MORE ? SPICE_NONE : spice;
        assert(batch_next(&t, &c, r->id) == kept);
        c.goods[r->id] = 1; // A többit eladta
        trades_clean(&t, &c);
        batch_use(&t, r->id, kept);
        assert(!batch_next(&t, &c, r->id));
    }
    for (int k = 0; k < 200; k++) // Tele a lista: nem ír ki belőle
        batch_add(&t, 1 + k % (GOOD_END - 1), 1 + k % (SPICE_COUNT - 1), 5);
    memset(&t, 255, sizeof(t));
    trades_clean(&t, &c);
    assert(!t.side_prof && !batch_next(&t, &c, r->id) && t.lords == (1 << LORD_COUNT) - 1);

    // Szétszedés: mindig ad valamit, és nem ad többet a készítettért, mint amibe került.
    int learned = 0;
    for (int n = 0; n < 4000; n++)
    {
        Item item;
        Salvage got;
        craft_choose(&c, 1 + n % (PROF_COUNT - 1));
        memset(c.mats, 0, sizeof(c.mats));
        const ItemDef *def = &content_items[n % content_item_count];
        item_make(&rng, def->id, n % 5, 1 + n % 50, &item);
        craft_salvage(&rng, &c, &item, &got);
        assert(got.mats[0] && got.counts[0]);
        for (int k = 0; got.mats[k]; k++)
            assert(k < SALVAGE_KINDS && craft_material(got.mats[k]) && c.mats[got.mats[k]] == got.counts[k]);
        if (got.recipe >= 0)
        {
            assert(craft_knows(&c, got.recipe));
            learned++;
        }
        Parts p = { GROUP_ORE, n % MAIN_COUNT, n % BIND_COUNT, n % DECO_ALL, n & 1, 0, 0 };
        parts_make(&rng, ITEM_SWORD, RARITY_RARE, 20, &p, &item);
        memset(c.mats, 0, sizeof(c.mats));
        craft_salvage(&rng, &c, &item, &got);
        assert(c.mats[parts_material(&p, PART_MAIN)] < parts_need(&p, PART_MAIN, ITEM_SWORD));
        assert(c.mats[MAT_BOSSHEART] <= 1 && got.recipe < 0);
    }
    assert(learned > 40);
}

// Két mesterség és a szakosodás.
static void test_two(void)
{
    Craft c = { 0 };
    Trades t = { 0 };
    trades_side(&t, &c, PROF_COOK);
    assert(!t.side_prof); // Fő nélkül nincs mellék
    craft_choose(&c, PROF_SMITH);
    trades_side(&t, &c, PROF_SMITH);
    assert(!t.side_prof);
    c.skill = 260;
    c.rank = 3;
    c.known = 0x1ff;
    trades_side(&t, &c, PROF_COOK);
    for (int k = 0; k < 6; k++)
        assert(tree_add(&t, &c, k / 5));
    assert(tree_free(&t, &c) == 4 && !tree_add(&t, &c, 0) && tree_points(&t, &c, ART_WEAPON) == 5);
    int badge = trades_badge(&t, &c);
    assert(badge_prof(badge) == PROF_SMITH && badge_rank(badge) == 3 && badge_side(badge) == PROF_COOK);
    assert(badge_master(badge, GROUP_ORE) && badge_master(badge, GROUP_FOOD) && !badge_master(badge, GROUP_GEM));
    for (int a = 0; a < PROF_COUNT; a++)
        for (int b = 0; b < PROF_COUNT; b++)
            for (int rank = 0; rank < 4; rank++)
            {
                int n = craft_badge(a, rank, b);
                assert(n < 256 && badge_prof(n) == a && badge_rank(n) == rank && badge_side(n) == b);
            }

    // A mellék 150-ig nő, két ranggal.
    trades_swap(&t, &c);
    assert(c.prof == PROF_COOK && c.side && c.skill == 1 && trades_badge(&t, &c) == badge && tree_free(&t, &c) == 0);
    c.skill = 75;
    assert(craft_rank_price(&c) && craft_rank_up(&c) && craft_skill_cap(&c) == SIDE_CAP);
    c.skill = 150;
    assert(!craft_rank_price(&c) && !craft_rank_up(&c) && craft_skill_cap(&c) == SIDE_CAP);
    for (int k = 0; k < 6; k++)
        assert(tree_add(&t, &c, 0) == (k < 5));
    Trades kept = t;
    Craft was = c;
    trades_main(&t, &c);
    trades_clean(&t, &c);
    assert(c.prof == PROF_SMITH && c.skill == 260 && c.known == 0x1ff && !c.side && t.side_skill == 150 && t.tree[1][0] == 5);
    trades_swap(&t, &c);
    assert(!memcmp(&kept, &t, sizeof(t)) && !memcmp(&was, &c, sizeof(c)));

    // Ráadás adag és takarékosság
    const RecipeDef *r = craft_recipe(PROF_COOK, 0);
    assert(tree_art(PROF_COOK, 0) == ART_PORTION && tree_score(&t, &c, r, 99) <= 100);
    int more = 0;
    for (int n = 0; n < 400; n++)
    {
        CraftResult out = { .count = 1 };
        memset(c.goods, 0, sizeof(c.goods));
        tree_after(&t, &c, &rng, r, &(Parts){ 0 }, &out);
        more += out.count - 1;
    }
    assert(more > 150 && more < 250);
    tree_reset(&t, &c);
    assert(tree_free(&t, &c) == 6 && t.tree[0][0] == 5);

    // Csere: a mellékből fő lesz, a régi fő 150-re esik, a pontjai elvesznek.
    assert(trades_promote(&t, &c) && c.prof == PROF_COOK && !c.side && craft_skill_cap(&c) == 150 && craft_rank_price(&c));
    assert(t.side_prof == PROF_SMITH && t.side_skill == 150 && t.side_rank == 1 && t.side_known == 0x1ff);

    // A szakosodott kovács régi anyagból is magasabb szintűt csinál.
    Parts p = craft_plain(PROF_SMITH);
    p.extra = 5;
    assert(craft_item_level(&p, 50) == parts_level(&p) + 5 && craft_item_level(&p, 7) == 7);
    for (int prof = 1; prof < PROF_COUNT; prof++)
        for (int row = 0; row < TREE_ROWS; row++)
            assert(tree_name(prof, row)[0] && tree_text(prof, row)[0]);
}

static int64_t power(const Item *item)
{
    Stats s = { 0 };
    item_add_stats(item, &s);
    return s.value[STAT_ATTACK] * 5 + s.value[STAT_ARMOR] * 4 + s.value[STAT_CRIT] * 3 + s.value[STAT_MANA] * 2 + s.value[STAT_HP];
}

// Egyensúly: mennyit ér a munka a zsákmányhoz és az anyagához képest.
static void test_balance(void)
{
    int low = 999, high = 0;
    for (int p = PROF_ALCHEMIST; p < PROF_COUNT; p++)
        for (int i = 0; i < craft_recipe_count(p); i++)
        {
            const RecipeDef *r = craft_recipe(p, i);
            int cost = 0;
            for (int k = 0; k < NEEDS; k++)
                cost += r->need[k].n ? r->need[k].n * craft_worth(r->need[k].mat) : 0;
            if (r->out == OUT_GOOD) // Az olcsó holmin lehet nyerni, a drágán nagyot bukni vagy keresni nem
            {
                int all = craft_worth(GOOD_BASE + r->id) * r->count;
                assert(all <= cost * 5 / 4 + 10 && all >= cost / 2);
            }
            if (r->out != OUT_ITEM)
                continue;
            // Szívvel, mestermunkából ugyanolyan jó, mint a legjobb bosszsákmány arra a helyre.
            const ItemDef *def = content_item(r->id);
            int64_t mine = 0, best = 0;
            Parts top = { parts_group(p), 3, 9, 9, true, 0, 0 };
            Item item;
            for (int n = 0; n < 200; n++)
            {
                parts_make(&rng, r->id, RARITY_LEGENDARY, LEVEL_MAX, &top, &item);
                mine += power(&item);
            }
            for (int j = 0; j < content_item_count; j++)
            {
                const ItemDef *e = &content_items[j];
                int64_t sum = 0;
                if (e->slot != def->slot || e->kind != def->kind || (e->id >= ITEM_HOWL_HELM && e->id <= ITEM_POCKET_WATCH))
                    continue;
                for (int n = 0; n < 200; n++)
                {
                    item_make(&rng, e->id, RARITY_LEGENDARY, LEVEL_MAX, &item);
                    sum += power(&item);
                }
                best = sum > best ? sum : best;
            }
            int pct = mine * 100 / best;
            assert(pct > 78 && pct < (r->source == FROM_QUEST ? 145 : 115));
            low = pct < low ? pct : low;
            high = pct > high ? pct : high;

            // Minden anyag legalább olyan jó, mint az előző fok.
            int64_t before = 0;
            for (int m = 0; m < MAIN_COUNT; m++)
            {
                Stats s = { 0 };
                parts_make(&rng, r->id, RARITY_COMMON, 15, &(Parts){ .group = parts_group(p), .main = m }, &item);
                item_add_stats(&item, &s);
                assert(s.value[STAT_ATTACK] * 5 + s.value[STAT_ARMOR] * 4 >= before);
                before = s.value[STAT_ATTACK] * 5 + s.value[STAT_ARMOR] * 4;
            }
            // Az eladása megéri a munkát, de nem pénzverde.
            Parts plain = { .group = parts_group(p), .main = 3 };
            parts_make(&rng, r->id, RARITY_HEROIC, LEVEL_MAX, &plain, &item);
            cost = parts_need(&plain, PART_MAIN, r->id) * craft_worth(parts_material(&plain, PART_MAIN));
            assert(craft_item_worth(&item) > cost && craft_item_worth(&item) < 3 * cost);
        }
    printf("A legendás készített tárgy a legjobb bosszsákmány %d-%d%%-a\n", low, high);

    // Rézből nem lesz nagymester.
    Craft c = { .prof = PROF_SMITH, .rank = 3, .skill = 200, .known = 0xffff };
    Parts copper = craft_plain(PROF_SMITH), ember = copper;
    ember.main = 2;
    assert(craft_hue(&c, craft_recipe(PROF_SMITH, 8), &copper) == HUE_GREY);
    assert(craft_hue(&c, craft_recipe(PROF_SMITH, 8), &ember) == HUE_ORANGE);
    Item drop;
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 20, &drop);
    assert(!craft_item_worth(&drop) && power(&drop) > 0);
}

int main(void)
{
    rng_init(&rng, 5);
    test_tables();
    test_making();
    test_duties();
    test_games();
    test_levelling();
    test_parts();
    test_trades();
    test_two();
    test_balance();
    puts("A mesterségek próbája sikerült.");
}
