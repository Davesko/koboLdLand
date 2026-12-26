#include "craft_work.h"
#include "trades.h"
#include "hall.h"

#include <stdio.h>
#include <string.h>

#include "vows.h"
#include "bestiary.h"
#include "effects.h"
#include "feed.h"
#include "knack_show.h"
#include "maps.h"
#include "net_party.h"
#include "packs.h"
#include "jobs_ui.h"
#include "panel.h"
#include "prefs.h"
#include "pocket.h"
#include "quests.h"
#include "regions.h"
#include "sfx.h"
#include "ui.h"
#include "world.h"

Craft craft_mine;
bool craft_bag_room = true;
Rng craft_rng;
Gather craft_gather = { .node = -1 };

static uint8_t seen_hauls;
static bool synced, sure;
static int use_wait, hurt_hp;
static int magic_wait[GOOD_END - GOOD_MAGIC_FIRST];
int craft_magic;
static int owed; // Eladásért és csillagokért járó garas, amiről a gazda még nem tud
static char message[64];

void craft_work_init(void)
{
    craft_mine = (Craft){ 0 };
    craft_gather = (Gather){ .node = -1 };
    rng_init(&craft_rng, 4711);
    synced = sure = false;
    use_wait = hurt_hp = owed = craft_magic = 0;
    memset(magic_wait, 0, sizeof(magic_wait));
}

void craft_owe(int garas) { owed += garas; }
int craft_owed(void) { return owed; }
int craft_magic_wait(int good) { return good >= GOOD_MAGIC_FIRST && good < GOOD_END ? magic_wait[good - GOOD_MAGIC_FIRST] : 0; }
void craft_magic_ready(int good) { magic_wait[good - GOOD_MAGIC_FIRST] = 0; }

static void tell(const char *text)
{
    snprintf(message, sizeof(message), "%s", text);
    panel_notice(message);
}

static int garas(void)
{
    return net_party()->rewards[net_local_slot()].garas;
}

int craft_free_slot(const Hero *h)
{
    for (int i = 0; i < h->bag_size; i++)
        if (!h->bag[i].base_id)
            return i;
    return -1;
}

const char *craft_title(int prof, int rank)
{
    static const char *titles[PROF_COUNT][4] = {
        { "", "", "", "" },
        { "Kotyvasztó", "Főzőlegény", "Főzőmester", "Főbugyborék" },
        { "Fújtató", "Vasverő", "Kovácsmester", "Vasfő" },
        { "Cérnafűző", "Foltozó", "Szabómester", "Aranytű" },
        { "Porfújó", "Jelvéső", "Rúnamester", "Rúnaőrző" },
        { "Kavicsász", "Kőcsiszoló", "Ékszermester", "Gyémántkéz" },
        { "Kukta", "Kondér", "Séf", "Nagy Fakanál" },
        { "Csavarhúzó", "Drótkötő", "Gépmester", "Főrobbantó" },
    };
    return titles[prof < PROF_COUNT ? prof : 0][rank & 3];
}

// --- Gyűjtés -----------------------------------------------------------------

void gather_window(int *from, int *to)
{
    const Node *node = node_at(craft_gather.node);
    int half = node && badge_master(trades_badge(&trades_mine, &craft_mine), node->group) ? 130 : 100;
    *from = 720 - half;
    *to = 720 + half;
}

bool gather_now(void)
{
    int from, to, at = craft_gather.length ? craft_gather.frame * 1000 / craft_gather.length : 0;
    gather_window(&from, &to);
    return craft_gather.node >= 0 && at >= from && at <= to;
}

static bool enemy_near(const Hero *h, int32_t range)
{
    const HostPacket *v = net_party();
    for (int i = 0; i < MOB_COUNT; i++)
        if (v->mobs[i].hp && !mafia_peace(&v->live.mafia, i) && fx_length(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z) < range)
            return true;
    return false;
}

static void next_round(bool hit)
{
    static const uint8_t lengths[GATHER_ROUNDS] = { 60, 50, 42 };
    int32_t x = craft_gather.x, z = craft_gather.z, y = world_height(x, z);
    craft_gather.hits += hit;
    craft_gather.good = hit;
    craft_gather.flash = 14;
    craft_gather.frame = 0;
    sfx_play(hit ? SFX_CRIT : SFX_HIT, 0);
    if (hit)
        effects_burst(x, y + FX(0.5), z, RGB15(31, 26, 8));
    else
        effects_dust(x, y, z);
    if (++craft_gather.round < craft_gather.rounds)
    {
        craft_gather.length = lengths[craft_gather.round];
        return;
    }
    // Tetemnél egy kör van, ott a jó időzítés számít háromnak. Magától: közepes.
    bool corpse = craft_gather.node >= GATHER_CORPSE;
    int skill = prefs_pick(PREF_GATHER) ? 2 : corpse ? craft_gather.hits * 3 : craft_gather.hits;
    if (corpse)
        net_craft_action(SKIN, craft_gather.node - GATHER_CORPSE, skill | craft_gather.serial << 2);
    else
        net_craft_action(GATHER, craft_gather.node & 255, skill | craft_gather.node >> 8 << 2);
    feed_from(craft_gather.node >= GATHER_CORPSE ? "Nyúzás" : "Gyűjtés");
    craft_gather.node = -1;
}

static int node_here(const Hero *h)
{
    int node = h->pose.roll || h->pose.airborne ? -1 : node_near(h->x >> 8, h->z >> 8);
    return node >= 0 && !craft_node_taken(&net_party()->craft, node) ? node : -1;
}

static int corpse_here(const Hero *h)
{
    return h->pose.roll || h->pose.airborne ? -1 : corpse_near(net_party()->corpses, h->x >> 8, h->z >> 8);
}

// Kicsúszott a keze alól: más elvitte, vagy letelt a perce.
static bool gone(const Gather *g)
{
    const HostPacket *v = net_party();
    if (g->node < GATHER_CORPSE)
        return craft_node_taken(&v->craft, g->node);
    const Corpse *c = &v->corpses[g->node - GATHER_CORPSE];
    return !c->kind || c->serial != g->serial;
}

bool craft_work_input(const Hero *h, Input *input)
{
    Gather *g = &craft_gather;
    if (g->flash)
        g->flash--;
    if (g->node < 0)
    {
        if (!(input->pressed & KEY_A) || h->pose.charge || enemy_near(h, FX(3)))
            return false;
        int node = node_here(h), corpse = corpse_here(h);
        if (corpse >= 0 && !net_craft_busy())
        {
            const Corpse *c = &net_party()->corpses[corpse];
            *g = (Gather){ .node = GATHER_CORPSE + corpse, .length = 50, .rounds = 1, .serial = c->serial,
                           .x = c->x * 256, .z = c->y * 256 };
            hurt_hp = h->fighter.hp;
            input->held &= ~KEY_A;
            input->pressed &= ~KEY_A;
            return true;
        }
        if (node < 0 || net_craft_busy()) // Az előző kérés még úton van: az ürítheti ki épp ezt
            return false;
        if (node_at(node)->group == GROUP_CHEST)
        {
            // A ládával nem kell ügyeskedni, csak odatalálni.
            net_craft_action(GATHER, node & 255, node >> 8 << 2);
            int32_t x = node_at(node)->x * FX_ONE + FX_ONE / 2, z = node_at(node)->z * FX_ONE + FX_ONE / 2;
            effects_burst(x, world_height(x, z) + FX(0.6), z, RGB15(31, 25, 6));
            sfx_play(SFX_READY, 0);
            tell("Kincs! Nézd meg a táskád");
            feed_from("Láda");
            knack_say(SAY_CHEST);
            input->held &= ~KEY_A;
            input->pressed &= ~KEY_A;
            return true;
        }
        *g = (Gather){ .node = node, .length = 60, .rounds = prefs_pick(PREF_GATHER) ? 1 : GATHER_ROUNDS,
                       .x = node_at(node)->x * FX_ONE + FX_ONE / 2, .z = node_at(node)->z * FX_ONE + FX_ONE / 2 };
        hurt_hp = h->fighter.hp;
        input->held &= ~KEY_A;
        input->pressed &= ~KEY_A;
        return true;
    }
    bool hurt = h->fighter.hp < hurt_hp;
    if (hurt || (input->pressed & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_B | KEY_Y)))
    {
        g->node = -1;
        tell(hurt ? "Megzavartak" : "Abbahagytad");
        return false;
    }
    hurt_hp = h->fighter.hp;
    if (gone(g))
    {
        g->node = -1;
        tell("Más elvitte előled");
    }
    else if (input->pressed & KEY_A && !prefs_pick(PREF_GATHER))
        next_round(gather_now());
    else if (++g->frame > g->length)
        next_round(prefs_pick(PREF_GATHER));
    input->held &= KEY_TOUCH | KEY_L | KEY_R;
    input->pressed &= KEY_TOUCH;
    return true;
}


static void take_map(int n)
{
    if (n & MAP_DONE)
        maps_done();
    bool fits = maps_add(n & (MAP_DONE - 1), rng_next(&craft_rng) >> 8, NULL);
    feed_add(fits ? "Kincses térkép" : "Tele a térképtok", fits, fits ? OVER_GOLD : OVER_RED);
    if (fits)
        snprintf(message, sizeof(message), "Kincses térkép, %d. szint. Menü: Térképek", n & (MAP_DONE - 1));
    else
        snprintf(message, sizeof(message), "Tele a térképtok, ez nem kellett");
    sfx_play(SFX_READY, 0);
    panel_notice(message);
    panel_changed();
}

static void write_book(int mob)
{
    int star = book_note(mob);
    if (!star)
        return;
    owed += book_garas(star);
    snprintf(message, sizeof(message), star == 1 ? "Új a Szörnykönyvben: %s" : "Szörnykönyv, új csillag: %s",
             ui_name(content_mob(mob)->name));
    panel_notice(message);
}

// --- Csomag ------------------------------------------------------------------

static void receive(const CraftSeat *seat)
{
    if (!synced)
    {
        seen_hauls = seat->hauls;
        synced = true;
    }
    if ((uint8_t)(seat->hauls - seen_hauls) > HAULS)
        seen_hauls = seat->hauls - HAULS;
    while (seen_hauls != seat->hauls)
    {
        Haul haul = seat->haul[seen_hauls++ % HAULS];
        const JunkDef *junk = haul.kind >= JUNK_BASE ? junk_def(haul.kind - JUNK_BASE) : NULL;
        const char *name = junk ? junk->name : craft_kind_name(haul.kind);
        if (haul.kind == HAUL_KILL)
        {
            // A nevesített a fajának is számít, a könyvben külön lapja van.
            duty_note(&craft_mine, DUTY_KILL, mob_base(haul.n), 1);
            write_book(haul.n);
            jobs_ui_kill(haul.n);
            quests_kill(haul.n);
            knack_say(SAY_KILL);
            if (lord_beaten(&trades_mine, hall_index(haul.n), &craft_rng))
            {
                snprintf(message, sizeof(message), "Megvan %s rajza!", ui_name(content_mob(haul.n)->name));
                feed_add(message, 0, OVER_GOLD);
                panel_notice(message);
                sfx_play(SFX_BLESS, 0);
            }
            panel_changed();
            continue;
        }
        if (haul.kind == HAUL_EVENT)
        {
            quests_note(Q_EVENT);
            continue;
        }
        if (haul.kind == HAUL_MAP)
        {
            take_map(haul.n);
            continue;
        }
        if (junk)
        {
            int n = pocket_add(haul.kind - JUNK_BASE, haul.n);
            snprintf(message, sizeof(message), n ? "+ %s" : "Tele a zseb: %s", name);
            n ? feed_add(name, n, OVER_PAPER) : feed_full(name);
        }
        else if (haul.kind >= HAUL_NOTHING)
            snprintf(message, sizeof(message), haul.kind == HAUL_GONE ? "Más elvitte előled" : "Nem értesz hozzá, elrontottad");
        else if (!haul.n)
            snprintf(message, sizeof(message), "Más elvitte: %s", name);
        else
        {
            int n = craft_add(&craft_mine, haul.kind, haul.n);
            duty_note(&craft_mine, DUTY_GATHER, haul.kind, haul.n);
            snprintf(message, sizeof(message), n ? "+%d %s" : "Tele van: %d %s", n ? n : STACK_MAX, name);
            n ? feed_add(name, n, OVER_GREEN) : feed_full(name);
            sfx_play(SFX_READY, 0);
        }
        panel_notice(message);
        panel_changed();
    }
}

void craft_work_update(Hero *h, int local)
{
    const HostPacket *v = net_party();
    if (use_wait)
        use_wait--;
    craft_bag_room = craft_free_slot(h) >= 0;
    for (unsigned i = 0; i < sizeof(magic_wait) / sizeof(magic_wait[0]); i++)
        magic_wait[i] -= magic_wait[i] > 0;
    if (owed && !use_wait && !net_craft_busy() && v->rewards[local].hp)
    {
        int part = owed > 65535 ? 65535 : owed;
        net_craft_action(SELL, part & 255, part >> 8);
        owed -= part;
    }
    rng_range(&craft_rng, 0, 1); // A játékos ütemétől függjön, mi jön ki
    if (v->players[local].id)
    {
        // A küldetések a fő mesterségéi: közben az legyen elöl.
        bool side = craft_mine.side;
        trades_main(&trades_mine, &craft_mine);
        receive(&v->craft.seats[local]);
        if (side && panel_crafting())
            trades_swap(&trades_mine, &craft_mine);
    }
    else if (!panel_crafting())
        trades_main(&trades_mine, &craft_mine);
    if (!h->fighter.hp)
        craft_gather.node = -1;
}

static bool here(const Hero *h, int prof) { return prof && station_near(h->x >> 8, h->z >> 8, prof) >= 0; }

bool craft_bench_near(const Hero *h)
{
    return here(h, craft_mine.prof) || here(h, trades_mine.side_prof);
}

void craft_bench_pick(const Hero *h)
{
    if (!here(h, craft_mine.prof) && here(h, trades_mine.side_prof))
        trades_swap(&trades_mine, &craft_mine);
}

bool craft_place_ok(const Hero *h, const RecipeDef *r)
{
    return r->place == AT_ANYWHERE || here(h, craft_mine.prof) || (r->place == AT_FIRE && fire_near(h->x >> 8, h->z >> 8));
}

const char *craft_place_name(const RecipeDef *r)
{
    return r->place == AT_ANYWHERE ? "Bárhol elkészül" : r->place == AT_FIRE ? "Tábortűznél készül" : "Műhelynél készül";
}

const char *craft_work_hint(const Hero *h)
{
    static char line[64];
    if (craft_gather.node >= 0)
        return gather_now() && !prefs_pick(PREF_GATHER) ? "A: MOST!" : "Várj...";
    int node = node_here(h), corpse = corpse_here(h);
    if (enemy_near(h, FX(3)))
        node = corpse = -1; // Ilyenkor az A üt
    if (corpse >= 0)
    {
        snprintf(line, sizeof(line), "A: Kinyerés (%s)", ui_name(content_mob(net_party()->corpses[corpse].kind)->name));
        return line;
    }
    if (node >= 0)
    {
        const Node *n = node_at(node);
        snprintf(line, sizeof(line), "A: %s",
                 n->group == GROUP_CHEST ? "Láda kinyitása" : n->group == GROUP_NONE ? "Elrejtett jegyzet" : craft_kind_name(craft_gathered(n->group, n->tier)));
        return line;
    }
    return craft_bench_near(h) ? CRAFT_BENCH_HINT : NULL;
}

// --- Készletek ---------------------------------------------------------------

bool craft_use(const Hero *h, int good)
{
    const GoodDef *g = craft_good(good);
    if (!g || g->kind >= GOOD_GEM || !h->fighter.hp)
        return false;
    if (h->potion_wait || use_wait || net_craft_busy())
    {
        tell("Még várni kell");
        return false;
    }
    if (g->kind == GOOD_HEAL && vow_mine == VOW_DRY)
    {
        tell("Száraz torok: megesküdtél");
        return false;
    }
    if (g->kind == GOOD_HEAL && h->fighter.hp >= h->fighter.stats.value[STAT_HP])
    {
        tell("Tele az életed");
        return false;
    }
    if (craft_magic_wait(good))
    {
        tell("Még pihen");
        return false;
    }
    batch_trim(&trades_mine, &craft_mine);
    int spice = batch_next(&trades_mine, &craft_mine, good);
    if (g->kind == GOOD_MAGIC ? !craft_have(&craft_mine, GOOD_BASE + good) : !craft_take(&craft_mine, GOOD_BASE + good, 1))
        return false;
    if (g->kind == GOOD_MAGIC)
    {
        magic_wait[good - GOOD_MAGIC_FIRST] = g->seconds * 60;
        craft_magic = good;
    }
    batch_use(&trades_mine, good, spice);
    net_craft_action(USE, good, spice);
    use_wait = craft_bomb_wait(good);
    if (use_wait > 60) // Amíg a gazda várakozása meg nem érkezik
        use_wait = 60;
    if (spice)
    {
        static char line[64];
        snprintf(line, sizeof(line), "%s: %s", g->name, spice_name(spice));
        tell(line);
    }
    else
        tell(g->name);
    return true;
}

// --- Mesterek ----------------------------------------------------------------

static int lesson(void) // A következő tanulható recept
{
    for (int i = 0; i < craft_recipe_count(craft_mine.prof); i++)
        if (craft_teachable(&craft_mine, i))
            return i;
    return -1;
}

static const char *recipe_title(int index)
{
    return ui_name(craft_recipe_name(craft_recipe(craft_mine.prof, index)));
}

// A rang pénzbe kerül, de előbb a hozzá tartozó küldetéseket kell elvégezni.
static int rank_price(void)
{
    if (craft_mine.side) // A mellékhez nincsenek küldetések
        return craft_rank_price(&craft_mine);
    return duty_mine.step >= duty_rank_steps(craft_mine.rank + 1) ? craft_rank_price(&craft_mine) : 0;
}

bool craft_master_duty(int prof)
{
    return craft_mine.prof == prof && !craft_mine.side && !rank_price()
           && (duty_ready(&duty_mine, &craft_mine) || duty_offered(&duty_mine, &craft_mine));
}

// A mellék mesterénél a mellék legyen elöl, amíg vele beszél.
static bool to_side(int prof)
{
    trades_main(&trades_mine, &craft_mine);
    if (!prof || trades_mine.side_prof != prof)
        return false;
    trades_swap(&trades_mine, &craft_mine);
    return true;
}

static void offer(int prof, char *first, char *second, char *button, int size)
{
    Craft *c = &craft_mine;
    int index = c->prof == prof ? lesson() : -1, rank = rank_price();
    if (c->prof != prof)
    {
        snprintf(first, size, "Mesterség: %s", craft_prof_name(prof));
        if (!c->prof)
        {
            snprintf(second, size, "Ingyen megtanítom az elsőt. Anyagot is adok.");
            snprintf(button, size, "A   Beállok inasnak");
        }
        else
        {
            if (trades_mine.side_prof)
                snprintf(second, size, "Elvész a mellék: %s, %d. szint!", craft_prof_name(trades_mine.side_prof), trades_mine.side_skill);
            else
                snprintf(second, size, "Lehet a mellék mesterséged, %d. szintig.", SIDE_CAP);
            snprintf(button, size, !trades_mine.side_prof ? "A   Tanulom ezt is" : sure ? "A   Biztos! Kezdem elölről" : "A   Váltok");
        }
    }
    else if (craft_master_duty(prof))
    {
        const DutyDef *d = duty_def(prof, duty_mine.step);
        snprintf(first, size, "%s: %d %s", duty_verb(d), d->count, ui_name(duty_target(d)));
        duty_reward(prof, duty_mine.step, second, size);
        snprintf(button, size, duty_mine.taken ? "A   Kész, itt van" : "A   Elvállalom");
    }
    else if (rank)
    {
        snprintf(first, size, "Megértél rá: %s", craft_title(prof, c->rank + 1));
        snprintf(second, size, "%d garas, és %d. szintig fejlődhetsz.", rank, (c->rank + 2) * RANK_STEP);
        snprintf(button, size, garas() < rank ? "Nincs elég garas" : "A   Előlépek");
    }
    else if (index >= 0)
    {
        snprintf(first, size, "Új recept: %s", recipe_title(index));
        snprintf(second, size, "Ára: %d garas", craft_price(craft_recipe(prof, index)));
        snprintf(button, size, garas() < craft_price(craft_recipe(prof, index)) ? "Nincs elég garas" : "A   Megtanulom");
    }
    else if (c->side && c->skill >= SIDE_CAP)
    {
        snprintf(first, size, "Legyen ez a fő mesterséged?");
        snprintf(second, size, "A másik (%s) legfeljebb %d. szintű marad.", craft_prof_name(trades_mine.side_prof), SIDE_CAP);
        snprintf(button, size, sure ? "A   Biztos! Cseréljük meg" : "A   Legyen ez a fő");
    }
    else
    {
        int next = SKILL_CAP + 1;
        for (int i = 0; i < craft_recipe_count(prof); i++)
        {
            const RecipeDef *r = craft_recipe(prof, i);
            if (r->source == FROM_TEACH && !craft_knows(c, i) && r->skill < next)
                next = r->skill;
        }
        snprintf(first, size, "%s   %d / %d", craft_title(prof, c->rank), c->skill, c->side ? SIDE_CAP : SKILL_CAP);
        if (duty_mine.taken && !c->side)
            snprintf(second, size, "Folyamatban: %s", duty_def(prof, duty_mine.step)->title);
        else if (next > (c->side ? SIDE_CAP : SKILL_CAP))
            snprintf(second, size, "Mindent megtanítottam. Ijesztő vagy.");
        else
            snprintf(second, size, "Gyere vissza a %d. szinten.", next);
        snprintf(button, size, "A   Na, szevasz");
    }
}

void craft_master_offer(int prof, char *first, char *second, char *button, int size)
{
    bool side = to_side(prof);
    offer(prof, first, second, button, size);
    if (side)
        trades_swap(&trades_mine, &craft_mine);
}

static void accept(int prof)
{
    Craft *c = &craft_mine;
    if (c->prof != prof)
    {
        if (c->prof && trades_mine.side_prof && !sure)
        {
            sure = true;
            return;
        }
        bool first = !c->prof || !trades_mine.side_prof;
        if (c->prof)
            trades_side(&trades_mine, c, prof);
        else
        {
            craft_choose(c, prof);
            duty_mine = (Duty){ 0 };
        }
        const RecipeDef *r = craft_recipe(prof, 0);
        for (int k = 0; first && k < NEEDS; k++)
            if (r->need[k].n)
                craft_add(c, r->need[k].mat, r->need[k].n * 2);
        sure = false;
        sfx_play(SFX_BLESS, 0);
        return;
    }
    if (net_craft_busy())
        return;
    if (craft_master_duty(prof))
    {
        if (duty_mine.taken)
        {
            net_craft_action(DUTY, prof, duty_mine.step);
            duty_finish(&duty_mine, c);
        }
        else
            duty_mine.taken = 1;
        sfx_play(SFX_BLESS, 0);
        return;
    }
    int price = rank_price(), index = lesson();
    bool rank = price;
    if (!rank)
    {
        if (index < 0 && c->side && c->skill >= SIDE_CAP)
        {
            if (sure && trades_promote(&trades_mine, c))
            {
                duty_mine = (Duty){ 0 };
                sfx_play(SFX_BLESS, 0);
            }
            sure = !sure;
            return;
        }
        if (index < 0)
        {
            panel_close();
            return;
        }
        price = craft_price(craft_recipe(prof, index));
    }
    if (garas() < price)
        return;
    net_craft_action(PAY, price & 255, price >> 8);
    if (rank)
        craft_rank_up(c);
    else
        craft_learn(c, index);
    sfx_play(SFX_BLESS, 0);
}

void craft_master_accept(int prof)
{
    to_side(prof);
    accept(prof);
    trades_main(&trades_mine, &craft_mine);
}

void craft_master_leave(void)
{
    sure = false;
}
