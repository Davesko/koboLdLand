// A mesterségek szabályai: táblák, szintezés, készítés. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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
            for (int i = 0; i < craft_recipe_count(p); i++)
            {
                const RecipeDef *r = craft_recipe(p, i);
                if (craft_teachable(&c, i))
                {
                    craft_learn(&c, i);
                    price += craft_price(r);
                }
                if (craft_knows(&c, i) && (int)craft_hue(&c, r) >= hue)
                {
                    best = i;
                    hue = craft_hue(&c, r);
                }
            }
            assert(best >= 0 && hue > HUE_GREY);
            CraftResult out;
            assert(craft_make(&rng, &c, best, 60, 10, &out));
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
    assert(!craft_make(&rng, &c, 0, 50, 10, &out));
    craft_choose(&c, PROF_SMITH);
    assert(!craft_make(&rng, &c, 0, 50, 10, &out)); // Nincs anyag
    c.mats[MAT_COPPER] = 9;
    assert(craft_make(&rng, &c, 0, 95, 10, &out) && c.mats[MAT_COPPER] == 5);
    assert(out.item.base_id == ITEM_PLATE_HANDS && out.item.rarity == RARITY_RARE && item_valid(&out.item));
    assert(craft_make(&rng, &c, 0, 10, 10, &out) && out.item.rarity == RARITY_COMMON);
    assert(!craft_make(&rng, &c, 0, 50, 10, &out));

    // Kísérlet: közel, túl korai, eltalálta
    uint8_t wrong[NEEDS] = { MAT_COPPER, MAT_FLAX, 0 }, right[NEEDS] = { MAT_BONE, MAT_COPPER, 0 };
    stock(&c);
    c.skill = 10;
    assert(craft_try(&c, wrong, &index) == TRY_WARM && c.mats[MAT_FLAX] == 89);
    assert(craft_try(&c, right, &index) == TRY_EARLY && c.mats[MAT_BONE] == 90);
    c.skill = 50;
    assert(craft_try(&c, right, &index) == TRY_FOUND && craft_knows(&c, index));

    // Tekercs és jegyzet: amíg van mit tanulni
    int read = 0;
    while (craft_read(&rng, &c, MAT_SCROLL) >= 0)
        read++;
    assert(read == 2 && c.mats[MAT_SCROLL] == 88);

    // A rang megállítja a fejlődést, amíg a mester nem emeli.
    c.skill = 75;
    stock(&c);
    for (int i = 0; i < 20; i++)
        craft_make(&rng, &c, 0, 95, 10, &out);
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

    int count;
    c.mats[MAT_DUST1] = 0;
    sword.rarity = RARITY_FINE;
    assert(craft_crush(&rng, &c, &sword, &count) == MAT_DUST1 && count >= 2 && c.mats[MAT_DUST1] == count);
    c.quick = G_STEW;
    c.goods[G_STEW] = 1;
    assert(craft_take(&c, GOOD_BASE + G_STEW, 1) && !c.quick);
}

int main(void)
{
    rng_init(&rng, 5);
    test_tables();
    test_making();
    test_duties();
    test_games();
    test_levelling();
    puts("A mesterségek próbája sikerült.");
}
