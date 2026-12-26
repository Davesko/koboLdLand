// Robotjátékos: az igazi játékot futtatja a saját gépen, a képernyők, a hang és a rádió
// nélkül, véletlen gombokkal és érintésekkel. Azt keresi, mitől fagy le vagy ragad be.
//   robot mag képkockák mappa [kép minden ennyiedik kockánál]
//   robot mag képkockák mappa kép kuld honnan lépés   A küldetéseket járja végig, lásd quester.c
//   robot mag képkockák mappa kép hely szoba          Egy szobában marad (ROOM_ sorszám), és mindent kipróbál
//   robot mag képkockák mappa kép fonok               A világ ura mellett harcol
//   robot mag képkockák mappa kép csarnok             A dungeonöket járja, térképpel is
//   robot mag képkockák mappa kép munka               Gyűjt, mesterkedik, és világeseményekre jár
//   robot mag képkockák mappa kép bolt               Sorra veszi a boltokat, a hét mesterséget és a megbízásokat
//   robot mag képkockák mappa kép kepes              Teli képességfával harcol, és minden hátast kipróbál
//   robot mag képkockák mappa kép ruha                Ugyanez, közben a kasztja minden tárgyát sorra viseli, és mindent használ
//   CSARNOK=1: a ketten mód a csapatpróbát járja
//   SIMA_DS=1: DS módban, a DSi többletmemóriája nélkül
//   robot mag képkockák mappa kép ketten vesztés      Két konzol, minden n. csomag elvész (0: egy sem)
//   robot mag képkockák mappa kép negyen vesztés      Ugyanez néggyel (harman: hárommal). Negatív vesztés: ennyi kockára időnként elhallgat a rádió
//   robot mag képkockák mappa kép mentes              Sűrűn kilép és visszalép, közben semmi se vesszen el
//   robot mag képkockák mappa kép kalandor            A vándorló kalandorokat keresi, és mindent kipróbál velük
//   robot mag képkockák mappa kép menu                A menükben marad: új kobold, név, törlés, csapat

#include "trades.h"
#include "craft_game.h"
#include "../../source/explore.c"
#include "overlay.h"
#include "ui.h"

#include <execinfo.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "journal.h"
#include "save.h"

bool robot_dsi = true;
extern bool preview_blind;
void radio_pair(int socket, int lost, int side);
void radio_forget(void);
bool radio_tick(void);

static unsigned seed;
static int limit, clock_now, picture, first_turn;
static const char *folder;
static int room = -1;
static bool masters, menus, chief, halls, works, savers, trades, casts, dresses, peers;
static int side;            // Több konzolnál: 1 a gazda, a többi csatlakozó
static int buddy;           // Akivel épp foglalkozik
static pid_t partners[NET_MAX_PLAYERS];
static int together, alone; // Képkockák kapcsolatban és anélkül
static uint32_t keys, before;
static touchPosition finger;

static int hold;
static int dice(int n)
{
    // xorshift: a lineáris kongruencia alsó bitjei egymáshoz igazodtak, egyes esetek sosem jöttek ki
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (int)(seed % (unsigned)n);
}

// --- Pótlékok ---------------------------------------------------------------

static void grow(int slot);
bool disk_open(void)
{
    bool ok = save_open(folder);
    static SaveHero hero;
    for (int slot = save_count(); slot < (menus ? 1 : SAVE_SLOTS); slot++) // Mindegyik helyen más kaszt áll
    {
        Rng rng;
        rng_init(&rng, dice(1 << 20) + 1);
        KoboldLook look = look_random(&rng);
        int kind = content_classes[(slot + seed) % content_class_count].id;
        save_new(&hero, "Robot\0\0", kind, arena_weapon(kind, dice(2)), &look);
        save_write(slot, &hero);
        grow(slot);
    }
    return ok;
}
void vblank_init(void) { }
void vblank_hold(void) { }
void vblank_release(void) { minimap_commit(); map_pins_commit(); gfx_paint_upload(); nameplate_upload(); }
void sfx_init(void) { }
void sfx_play(SfxId id, int32_t distance) { (void)distance; if ((unsigned)id >= SFX_COUNT) abort(); }
void sfx_sing(int beat) { (void)beat; }
void music_init(void) { }
void music_update(SongId song, bool night, int volume) { (void)song; (void)night; (void)volume; }
void voice_say(const char *who, const char *text) { if (!who || !text) abort(); }
void voice_hush(void) { }
void voice_update(void) { }

void scanKeys(void) { }
uint32_t keysHeld(void) { return keys; }
uint32_t keysDown(void) { return keys & ~before; }
void touchRead(touchPosition *out) { *out = finger; }

// --- A robot ----------------------------------------------------------------

static void press(uint32_t k) { keys = k; }

static void tap(int x, int y)
{
    keys = KEY_TOUCH;
    finger.px = x;
    finger.py = y;
}

// Megfog valamit, és elhúzza, gyakran a képernyő legszéléig.
static void drag(void)
{
    static int x, y, to_x, to_y, left;
    if (left-- <= 0)
    {
        left = 20 + dice(50);
        x = dice(256), y = dice(192);
        to_x = dice(3) ? dice(256) : dice(2) * 255;
        to_y = dice(3) ? dice(192) : dice(2) * 191;
        keys = 0; // Előbb felemeli
        return;
    }
    x += fx_clamp(to_x - x, -9, 9);
    y += fx_clamp(to_y - y, -9, 9);
    tap(x, y);
}

// Sorban minden mester, a közös láda és a szelídítés: ami véletlenül ritkán jönne össze.
static bool master_think(void)
{
    static int left, what;
    static const Npc *who;
    Hero *h = &heroes[local];
    NetParty *p = (NetParty *)net_party();
    if (!p->view.rewards[local].progress.level || scene != PLAY)
        return false;
    p->heroes[local].hp = p->heroes[local].stats.value[STAT_HP];
    if (craft_panel_busy() && what == 3) // Ajándékozás
    {
        if (dice(4))
            press(0);
        else
            dice(5) ? tap(dice(250), dice(3) ? 41 + dice(78) : 130) : tap(190, 135);
        if (left-- > 0)
            return true;
    }
    if (left-- <= 0)
    {
        left = 900;
        what = dice(side ? 4 : 3);
        who = NULL;
        craft_panel_leave();
        panel_close();
        for (int tries = 0; what < 2 && tries < 5000 && !who; tries++)
        {
            const Npc *n = &npcs[dice(town_count)];
            if (what ? n->trade == TRADE_CHEST : n->trade > TRADE_MASTER && n->trade < TRADE_MASTER + PROF_COUNT)
                who = n;
        }
        int mate = dice(NET_MAX_PLAYERS);
        if (what == 3 && mate != net_local_slot() && p->view.players[mate].id)
            craft_panel_gift(mate);
        if (who)
        {
            jump(h, who->x, who->z + 1);
            if (!what)
            {
                p->view.rewards[local].garas = dice(4) ? 9000 : dice(200);
                if (dice(3))
                    craft_mine.prof = who->trade - TRADE_MASTER;
                craft_mine.skill = 1 + dice(SKILL_CAP);
                craft_mine.rank = dice((craft_mine.skill - 1) / RANK_STEP + 1);
                craft_mine.known = 1 | dice(65536);
            }
        }
    }
    if (what < 2)
    {
        if (panel_chest())
        {
            clock_now & 512 ? drag() : tap(dice(256), dice(170));
            return true;
        }
        if (dice(200) == 0)
            press(KEY_B);
        else
            clock_now % 12 ? press(0) : dice(5) ? press(KEY_A) : tap(dice(256), 100 + dice(60));
        return true;
    }
    if (choice_shown() || craft_panel_busy() || town_talking() || panel_chest())
        return false;
    // Egy közeli szörny megszelídíthető lesz, és hamar elfárad.
    TameView *t = &p->view.live.tame;
    if (side <= 1)
        for (int j = 0; j < CAMP_SLOTS && !t->slot; j++)
            if (p->view.mobs[j].hp && beast_skill(p->view.mobs[j].kind) && !dice(300))
            {
                t->slot = j + 1;
                t->hue = 1 + dice(TAME_HUES);
                t->tired = 0;
                p->rare_kind = p->view.mobs[j].kind;
            }
    if (!t->slot)
    {
        if (dice(120) == 0)
        {
            const Camp *c = camp_at(dice(camp_count()));
            jump(h, c->x, c->z);
        }
        return false;
    }
    const ArenaMob *m = &p->view.mobs[t->slot - 1];
    if (!t->tired && side <= 1 && !dice(200))
        p->enemy[t->slot - 1].hp = m->max_hp / 4;
    if (fx_beyond(m->x * 256 - h->x, m->y * 256 - h->z, FX(1.5)) && !dice(20))
    {
        h->x = m->x * 256 + FX(0.9);
        h->z = m->y * 256;
        world_stream(h->x, h->z, WORLD_ALL);
        world_push_out(&h->x, &h->z, FX(0.25));
        h->y = world_floor(h->x, h->z, h->y + FX_ONE);
    }
    press(clock_now % 15 ? 0 : KEY_A);
    return dice(8); // Néha csinál mást is
}

static bool inside_world(int x, int z) { return x >= 0 && z >= 0 && x < REGION_WIDTH && z < WORLD_END; }

// Valahová a világban: lakóhoz, küldetés helyére, kapuhoz vagy vaktában.
static void wander(void)
{
    Hero *h = &heroes[local];
    int x, z;
    switch (dice(4))
    {
        case 0:
        {
            const Quest *q = quest_at(dice(quest_count));
            quest_spot(q, 0, &x, &z);
            break;
        }
        case 1:
        {
            const Quest *q = quest_at(dice(quest_count));
            const Npc *npc = town_find(q->giver);
            if (!npc)
                abort();
            x = npc->x, z = npc->z + 1;
            break;
        }
        case 2:
        {
            const Passage *g = &gates[dice(gate_count)];
            x = g->x, z = g->z;
            break;
        }
        default:
        {
            const Settlement *s = &settlements[dice(settlement_count)];
            x = s->x + dice(60) - 30, z = s->z + dice(60) - 30;
        }
    }
    if (inside_world(x, z))
        jump(h, x, z);
}

// Egy szoba véletlen helyére. A kaszinóban többnyire egy asztalhoz.
static void visit(void)
{
    static int visits;
    visits++; // Az asztalokat sorban, hogy egyik se maradjon ki
    for (int tries = 0; tries < 400; tries++)
    {
        int x = ROOM_LEFT(room) + dice(24), z = ROOM_NORTH(room) + dice(24);
        if (room_index(x, z) != room || !world_free(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2, FX(0.25)))
            continue;
        if (casino_room(room) && tries < 300 && (casino_spot(x, z) < 0 || (tries < 200 && casino_spot(x, z) != visits % 5)))
            continue;
        jump(&heroes[local], x, z);
        return;
    }
}

static void grow(int slot)
{
    static const uint8_t levels[] = { 1, 5, 12, 20, 30, 40, 50 };
    SaveHero hero = *save_hero(slot);
    int level = halls ? 50 : levels[dice(7)]; // Lejjebb sosem: a viselt holmija nem illene hozzá
    hero.carry.level = level > hero.carry.level ? level : hero.carry.level;
    if (dice(2))
    {
        hero.craft.prof = 1 + dice(PROF_COUNT - 1);
        hero.craft.skill = 1 + dice(300);
        hero.craft.rank = (hero.craft.skill - 1) / RANK_STEP;
        hero.craft.known = 0xffff;
        hero.trades.lords = dice(1 << 12);
        trades_side(&hero.trades, &hero.craft, 1 + dice(PROF_COUNT - 1));
        if (hero.trades.side_prof)
            hero.trades.side_skill = 1 + dice(75);
        for (int i = 1; i < MAT_END; i++)
            hero.craft.mats[i] = dice(40);
        for (int i = 1; i < GOOD_END; i++)
            craft_add(&hero.craft, GOOD_BASE + i, 1 + dice(8));
    }
    if (casts) // Véletlen, de szabályos képességfa, a megtanultakból négy a gombokon
    {
        SkillBook *book = (SkillBook *)hero.carry.rank;
        Progress progress = { .level = hero.carry.level = 50, .class_id = hero.carry.class_id };
        int id[SKILL_NODES], n = 0;
        memset(hero.carry.rank, 0, sizeof(hero.carry.rank));
        for (int i = 0; i < 3000; i++)
        {
            SkillBook old = *book;
            int node = dice(TREE_NODES);
            tree_set(book, node, tree_rank(book, node) + 1);
            if (tree_rank(book, node) > tree_rank_max(node) || !tree_valid(book, &progress))
                *book = old;
        }
        for (int node = 0; node < TREE_NODES; node++)
            if (tree_rank(book, node) && tree_skill(hero.carry.class_id, node))
                id[n++] = tree_skill(hero.carry.class_id, node)->id;
        for (int k = 0; k < SKILL_SLOTS && n; k++)
        {
            int at = dice(n);
            hero.carry.bar[k] = id[at];
            id[at] = id[--n];
        }
    }
    if (casts) // Legendás fegyver különleges erővel, amit a kasztja is elbír
        for (int i = 0; i < 9000; i++)
        {
            Item item = { .base_id = 1 + dice(1000), .rarity = RARITY_LEGENDARY, .level = 50 };
            const ItemDef *def = content_item(item.base_id);
            if (!def || !item_power(&item) || def->slot != SLOT_WEAPON || !class_can_use(content_class(hero.carry.class_id), def))
                continue;
            static Rng rng;
            rng_init(&rng, dice(1 << 20) + 1);
            item_make(&rng, item.base_id, RARITY_LEGENDARY, 50, &item);
            if (!item_valid(&item))
                abort();
            hero.equipment[SLOT_WEAPON] = item;
            hero.equipment[SLOT_WEAPON + 1] = (Item){ 0 };
            break;
        }
    hero.mounts = hero.pets = 0xfe;
    hero.chips = dice(5000);
    for (int i = hero.bag_size; i-- > 4;)
        if (!hero.bag[i].base_id)
        {
            static Rng rng;
            rng_init(&rng, dice(1 << 20) + 1);
            loot_roll(&rng, content_mob(MOB_WOLF), hero.carry.level, hero.carry.class_id, &hero.bag[i]);
        }
    save_write(slot, &hero);
}

#include "prowl.h"
#include "trail.h"
#include "quester.c"

// Lelőhelyhez, műhelyhez vagy eseményhez áll, és az A a dolga.
static bool work_think(void)
{
    static int stay;
    Hero *h = &heroes[local];
    NetParty *p = (NetParty *)net_party();
    if (!p->view.rewards[local].progress.level)
        return false;
    p->heroes[local].hp = p->heroes[local].stats.value[STAT_HP];
    if (stay-- <= 0)
    {
        stay = 200 + dice(700);
        const HappenView *e = &p->view.live.happen;
        int kind = dice(6);
        if (kind < 2)
        {
            const Node *n = node_at(dice(node_count()));
            jump(h, n->x, n->z + 1);
        }
        else if (kind == 2)
        {
            const Station *t = &stations[dice(station_count)];
            for (int i = 0; i < 200 && craft_mine.prof && t->prof != craft_mine.prof; i++)
                t = &stations[dice(station_count)];
            jump(h, t->x, t->z + 1);
        }
        else if (kind == 5)
        {
            int gang = dice(GANGS), x, z;
            mafia_spot(mafia_route(gang), p->mafia.done[gang], &x, &z);
            jump(h, x + 1, z + 1);
        }
        else if (kind == 3 && town_count)
        {
            const Npc *npc = &npcs[dice(town_count)];
            jump(h, npc->x, npc->z + 1);
        }
        else
        {
            if (!e->kind)
                events_start(p, dice(3) ? 1 + dice(HAPPENS - 1) : HAPPEN_MERCHANT, local);
            if (e->kind)
                jump(h, e->x / 16, e->y / 16 + 1);
            stay += 600;
        }
    }
    if (choice_shown()) // Éjféli kereskedő, mester, vándor
    {
        p->view.rewards[local].garas = dice(4) ? 3000 : dice(400);
        if (dice(2))
            press(dice(2) ? 0 : dice(5) ? KEY_A : KEY_DOWN);
        else
            if (clock_now & 512) drag();
            else tap(dice(256), 24 + dice(132));
        return true;
    }
    if (craft_game_running()) // Hol vaktában bök, hol húzza a tollat
    {
        if (dice(3))
            if (clock_now & 256)
                drag();
            else
            {
                tap(20 + dice(216), 24 + dice(120));
                hold = dice(12);
            }
        return true;
    }
    if (craft_bench_near(h) && !town_talking() && !dice(6))
    {
        static const uint8_t spots[][2] = { { 128, 142 }, { 100, 50 }, { 100, 70 }, { 100, 90 }, { 160, 140 }, { 160, 140 }, { 240, 110 } };
        int k = dice(7);
        tap(spots[k][0], spots[k][1]);
        return true;
    }
    if (!dice(400))
        craft_use(h, 1 + dice(GOOD_END - 1));
    if (mafia_ui_offer(h, net_party()) && !dice(20))
    {
        press(KEY_A);
        return true;
    }
    if (craft_gather.node >= 0 || (craft_work_hint(h) && dice(3)) || (happen_hint(h, net_party()) && dice(2)))
    {
        press(dice(8) ? 0 : KEY_A);
        return true;
    }
    return false;
}

// Sorban: egy bolt, egy mesterség a maga műhelyében, egy megbízás. Semmi sem a véletlenen múlik.
static bool trade_think(void)
{
    static int turn_at = -1, left, shop = -1;
    if (turn_at < 0)
        turn_at = first_turn * 5; // A párhuzamos futások máshol kezdik a sort
    hold = 0;
    Hero *h = &heroes[local];
    NetParty *p = (NetParty *)net_party();
    NetReward *me = &p->view.rewards[local];
    if (!me->progress.level)
        return false;
    p->heroes[local].hp = p->heroes[local].stats.value[STAT_HP];
    if (left-- <= 0)
    {
        int kinds = MARKET_TOOLS + 1, k = turn_at++ % (kinds + PROF_COUNT - 1 + 2);
        left = 500;
        shop = -1;
        market_close();
        choice_close();
        craft_panel_leave();
        me->garas = dice(3) ? 9000 : dice(300);
        if (dice(2))
            stable_mine = (Stable){ 0 };
        if (k < kinds)
            market_open(shop = k);
        else if (k < kinds + PROF_COUNT - 1)
        {
            craft_mine.prof = k - kinds + 1;
            craft_mine.skill = 1 + dice(SKILL_CAP);
            craft_mine.rank = (craft_mine.skill - 1) / RANK_STEP;
            craft_mine.known = 0xffff;
            trades_mine.lords = dice(1 << 12);
            for (int i = 1; i < MAT_END; i++)
                craft_mine.mats[i] = 10 + dice(60);
            bool gems = dice(2); // Csak a felrakhatók: az első lapon legyenek
            for (int i = 1; i < GOOD_END; i++)
            {
                craft_take(&craft_mine, GOOD_BASE + i, craft_have(&craft_mine, GOOD_BASE + i));
                if (craft_good(i) && (!gems || craft_good(i)->kind >= GOOD_GEM))
                    craft_add(&craft_mine, GOOD_BASE + i, 3);
            }
            for (int i = 0; i < station_count; i++)
                if (stations[i].prof == craft_mine.prof)
                    jump(h, stations[i].x, stations[i].z + 1);
            left = 2000;
        }
        else if (k == kinds + PROF_COUNT - 1)
            jobs_ui_board();
        else
            mafia_ui_open(dice(FAMILIES), true);
    }
    if (shop >= 0 && !market_shown() && !choice_shown() && !dice(30)) // Véletlenül bezárta
        market_open(shop);
    // A vállalt munka célja magától teljesül: ölés, odaérés vagy verekedés.
    if (!dice(60))
    {
        const Job *j = dice(2) ? &errand_mine.job : &ties_mine.job;
        if (j->type == JOB_HUNT)
            jobs_ui_kill(j->target);
        else if (j->type == JOB_BEAT)
            jobs_ui_beat(j->target);
        else if (j->type && j->x && !market_shown() && !craft_panel_busy())
            jump(h, j->x, j->z);
    }
    if (craft_game_running())
    {
        if (clock_now & 256)
            drag();
        else
        {
            tap(20 + dice(216), 24 + dice(120));
            hold = dice(12);
        }
        return true;
    }
    if (market_shown() || choice_shown())
    {
        if (dice(3))
            if (clock_now & 512) drag();
            else tap(dice(256), dice(156));
        else
            press(dice(2) ? 0 : dice(2) ? KEY_A : 1u << (4 + dice(4)));
        return true;
    }
    if (craft_bench_near(h) && dice(4))
    {
        press(0);
        if (!dice(3)) // A lapok gombjai sűrűbben, különben ritkán jönnek össze a több lépéses műveletek
        {
            static const uint8_t spots[][2] = { { 160, 140 }, { 200, 140 }, { 60, 143 }, { 215, 142 }, { 100, 50 }, { 100, 85 }, { 100, 105 } };
            int k = dice(7);
            tap(spots[k][0], spots[k][1]);
        }
        else if (dice(2))
            dice(12) ? tap(dice(250), 41 + dice(114)) : tap(dice(250), 24 + dice(16));
        return true;
    }
    return false;
}

// A játék minden tárgya sorban, amit a kasztja elbír, minden ritkaságban, és mellé egy használati tárgy.
static void dress(void)
{
    static int next = -1, wait;
    static Rng rng;
    Hero *h = &heroes[local];
    if (wait-- > 0)
        return;
    wait = 45;
    if (next < 0)
    {
        next = first_turn * content_item_count / 8;
        rng_init(&rng, seed);
    }
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *def = &content_items[next++ % content_item_count];
        Item item;
        item_make(&rng, def->id, dice(3) ? RARITY_LEGENDARY : dice(RARITY_LEGENDARY + 1), 1 + dice(50), &item);
        if (!item_valid(&item))
            abort();
        if (!hero_can_wear(h, &item))
            continue;
        h->equipment[def->slot] = item;
        if (def->slot == SLOT_WEAPON && dice(2))
            h->equipment[SLOT_WEAPON + 1] = (Item){ 0 };
        net_gear(h->equipment, true);
        panel_changed();
        break;
    }
    int good = 1 + dice(GOOD_END - 1);
    if (craft_good(good) && !craft_have(&craft_mine, GOOD_BASE + good))
        craft_add(&craft_mine, GOOD_BASE + good, 1);
    h->potion_wait = 0;
    craft_use(h, good);
}

// Ellenfelek közt áll, és sorra süti el a képességeit, máskor lovagol vagy repül.
static bool cast_think(void)
{
    static int left, ride, way, map_tap;
    static uint32_t used;
    Hero *h = &heroes[local];
    NetParty *p = (NetParty *)net_party();
    Fighter *f = &p->heroes[local];
    if (!p->view.rewards[local].progress.level)
        return false;
    hold = 0;
    f->hp = dice(5) ? f->stats.value[STAT_HP] : f->stats.value[STAT_HP] / 3 + 1;
    f->mana = f->stats.value[STAT_MANA];
    if (dresses)
        dress();
    memset(p->bars[local].cooldown, 0, sizeof(p->bars[local].cooldown));
    if (p->view.rewards[local].cast && !(used & BIT(p->view.rewards[local].cast & 31)))
    {
        used |= BIT(p->view.rewards[local].cast & 31);
        printf("KÉPESSÉG %d (kaszt %d)\n", p->view.rewards[local].cast, h->progress.class_id);
    }
    if (left-- <= 0)
    {
        left = 500;
        ride = 0;
        static int next; // A kaszt kilenc képessége sorban, a fától függetlenül
        for (int k = 0; k < SKILL_SLOTS; k++, next++)
        {
            static const uint8_t spots[SKILL_TIERS] = { SPOT_S1, SPOT_S2, SPOT_S3 };
            int n = next % SKILL_NODES;
            p->bars[local].id[k] = tree_skill(h->progress.class_id, n / SKILL_TIERS * TREE_SPOTS + spots[n % SKILL_TIERS])->id;
        }
        if (!dice(4))
        {
            wander();
            stable_mine.mounts = 0xfe;
            stable_mine.mount = ride = 1 + dice(MOUNT_COUNT);
            ride_mount(h, ride);
            left = 900;
        }
        else
            wander();
    }
    if (ride)
    {
        if (!dice(40))
            way = dice(16);
        press((uint32_t)(way & 3) << 4 | (uint32_t)(way >> 2) << 6 | (dice(3) ? 0 : dice(3) ? KEY_B : KEY_Y));
        return true;
    }
    int near = -1;
    for (int i = 0; i < MOB_COUNT; i++)
        if (p->view.mobs[i].hp && !fx_beyond(p->view.mobs[i].x * 256 - h->x, p->view.mobs[i].y * 256 - h->z, FX(12)))
            near = i;
    if (near < 0)
    {
        for (int i = 0; i < MOB_COUNT && !dice(60); i++)
            if (p->view.mobs[i].hp)
            {
                jump(h, p->view.mobs[i].x / 16 + 2, p->view.mobs[i].y / 16 + 1);
                break;
            }
        return false;
    }
    if (p->enemy[near].hp && p->enemy[near].hp < p->view.mobs[near].max_hp / 2 && dice(3))
        p->enemy[near].hp = p->view.mobs[near].max_hp;
    if (map_tap && !dice(6)) // Földre célzott képesség: a térképen kell megmutatni
    {
        map_tap = 0;
        tap(128 + dice(50) - 25, 70 + dice(50) - 25);
        return true;
    }
    int k = dice(24);
    if (k < 4)
    {
        tap(k & 1 ? 228 : 28, k & 2 ? 80 : 30);
        map_tap = 1;
    }
    else
        press(k < 9 ? 0 : k < 14 ? KEY_A : k == 14 ? KEY_B : k == 15 ? KEY_X : k < 18 ? 1u << (4 + dice(4)) : 0);
    return true;
}

static void lobby_think(void)
{
    press(dice(12) ? 0 : net_state() == NET_ERROR ? KEY_B : side == 1 ? KEY_X : net_state() == NET_OFF ? KEY_Y : KEY_A);
}

// Odamegy a legközelebbi kalandorhoz, megszólítja, és az ablakban mindent megnyom.
static bool peer_think(void)
{
    static int ended, blind, told[DEEDS], talks, last[ROVERS], fee, waited;
    Hero *h = &heroes[local];
    prefs_mine.pick[PREF_ROVERS] = 1; // Gyakran
    // Minden valódi döntés után megnézi, hogy a pénz a gazdánál is annyival változott-e, és az elterült felkelt-e.
    static int kind, purse, want, due, risen, bad, good;
    int now = net_party()->rewards[local].garas + craft_owed();
    if (!purse) // Az első képkocka: a mentésből jött emlék nem döntés
        for (int i = 0; i < ROVERS; i++)
            last[i] = rovers_mine.tie[i].deed;
    for (int i = 0; i < ROVERS; i++)
        if (rovers_mine.tie[i].deed != last[i])
        {
            int d = last[i] = rovers_mine.tie[i].deed, level = 0;
            told[d]++;
            for (int s = 0; s < ROVER_SLOTS; s++)
                if (net_party()->live.rovers[s].who == i + 1)
                    level = net_party()->live.rovers[s].level, risen = d == DEED_LIFTED ? s + 1 : 0;
            want = purse + (d == DEED_LOOTED ? rover_purse(level) : d == DEED_LENT ? -rover_loan(level) : d == DEED_REPAID ? rover_loan(level) * 3 / 2
                            : d == DEED_STOLEN ? -rover_theft(level) : d == DEED_SETTLED ? rover_theft(level) * 3 / 2 : d == DEED_GIFT ? rover_present(level) : 0);
            kind = d;
            due = 90;
        }
    purse = now;
    if (due && !--due)
    {
        if (now != want || (risen && net_party()->live.rovers[risen - 1].act == ROVE_DOWN))
            bad++, printf("KALANDOR: %d. emlek, garas %d helyett %d, elterult %d\n", kind, want, now, risen);
        else
            good++;
    }
    if (++fee % 1500 == 0)
    {
        printf("kalandor: %d nyomas, %d hiaba, %d jo es %d rossz dontes, emlekek:", talks, blind, good, bad);
        for (int d = 1; d < DEEDS; d++)
            printf(" %d", told[d]);
        printf(" | itt: %d %d, hely %d %d, bent %d, gyakorisag %d\n", net_party()->live.rovers[0].act, net_party()->live.rovers[1].act,
               (int)(h->x >> 12), (int)(h->z >> 12), indoor(h->z >> 12), prefs_rovers());
    }
    if (ended && ++ended > 12) // Megnyomta, de nem nyílt ki semmi
        blind++, ended = 0;
    if (choice_shown())
    {
        ended = 0;
        int row = choice_current(); // A hírek, a beszólás és a búcsú túl gyakori lenne
        bool dull = row == 4 || row >= 9;
        press(!dice(40) ? KEY_B : dice(dull ? 12 : 2) ? KEY_DOWN : KEY_A);
        return true;
    }
    if (town_talking() || scene != PLAY)
        return false;
    int32_t x, z;
    bool down;
    int who = dice(ROVER_SLOTS);
    // Fogadó vagy bolt mellett az A nem a kalandoré: kimegy a vadonba.
    static int stuck, opened;
    if (talks > opened + 4 && fee % 300 == 0 && ++stuck)
    {
        const Camp *c = camp_at(dice(1200));
        jump(h, c->x + 14, c->z);
    }
    if (fee % 300 == 0)
        opened = talks;
    if (rovers_door_offer(h) && !dice(2))
    {
        talks++;
        ended = 1;
        press(KEY_A);
        return true;
    }
    if (rovers_door_spot(who, &x, &z, &down) && ++waited > 40)
    {
        waited = 0;
        if (land_ground(x >> 12, (z >> 12) + 1) != GROUND_WATER)
            jump(h, x >> 12, (z >> 12) + 1);
    }
    // A ritkább helyzeteket is látni kell: régi ismeretség, tartozás, és aki épp elterült.
    const PlayerPacket *near = &net_party()->players[side ? dice(NET_MAX_PLAYERS) : local];
    if (side < 2 && near->id && fee % 350 == 200)
        rovers_put((NetParty *)net_party(), dice(ROVER_SLOTS), dice(ROVERS), dice(3) ? ROVE_SMOKE : ROVE_DOWN, near->x + 24, near->y, 8);
    int seen = net_party()->live.rovers[dice(ROVER_SLOTS)].who - 1;
    if (fee % 350 == 215 && seen >= 0)
    {
        static const uint8_t olds[] = { DEED_LENT, DEED_STOLEN, DEED_SMOKED, DEED_MET };
        rovers_mine.tie[seen] = (RoverTie){ .bond = dice(120) - 40, .met = 1 + dice(9), .deed = olds[dice(4)], .level = 5 };
        last[seen] = rovers_mine.tie[seen].deed; // Ez nem döntés volt
        due = 0;
    }
    // A városban nincs kalandor: egy véletlen tábor közelében várja őket.
    if (fee % 4000 == 100 && !rovers_door_spot(0, &x, &z, &down) && !rovers_door_spot(1, &x, &z, &down))
    {
        const Camp *c = camp_at(dice(1200));
        jump(h, c->x + 14, c->z);
    }
    press(dice(3) ? 0 : KEY_UP << dice(2));
    return true;
}

static void think(void)
{
    if (quester_on)
    {
        quester_think();
        return;
    }
    if (hold > 0)
    {
        hold--;
        return;
    }
    hold = dice(3);
    if (room >= 0 || halls || chief || works || savers || trades || casts || peers)
        multiplayer = false;
    if (side)
    {
        multiplayer = true;
        if (scene == LOBBY)
        {
            lobby_think();
            return;
        }
        // A csatlakozó sokszor egy társa mellé áll, különben sosem csinálnak semmit együtt.
        if (buddy == local || !net_party()->players[buddy].id || !dice(900))
            for (int k = 0; k < 8 && (buddy == local || !net_party()->players[buddy].id || !k); k++)
                buddy = dice(NET_MAX_PLAYERS);
        if (buddy == local)
            buddy = !local;
        const PlayerPacket *mate = &net_party()->players[buddy];
        if (scene == PLAY && !dice(400) && mate->id && mate->x)
            jump(&heroes[local], mate->x / 16 + dice(3) - 1, mate->y / 16 + 1);
        if (scene == PLAY && lug_fallen(net_party(), buddy) && lug_reach(net_party(), local) < 0 && !lug_work() && !dice(20))
            jump(&heroes[local], mate->x / 16, mate->y / 16);
        if (scene == PLAY && getenv("CSARNOK"))
        {
            hold = 0;
            if (side == 1 && hall_think())
                return;
            if (side >= 2 && mate->id && in_hall(mate->y / 16))
            {
                Hero *h = &heroes[local];
                if (!in_hall(h->z >> 12) || (fx_beyond(mate->x * 256 - h->x, mate->y * 256 - h->z, FX(3)) && !dice(30)))
                    jump(h, mate->x / 16, mate->y / 16);
                int k = dice(12);
                if (k < 4)
                    tap(k & 1 ? 228 : 28, k & 2 ? 80 : 30);
                else
                    press(k < 8 ? KEY_A : 0);
                return;
            }
        }
        if (scene == PLAY && mate->id && !net_craft_busy() && !dice(500)) // Ajándék: tárgy vagy anyag
        {
            Hero *h = &heroes[local];
            int k = dice(h->bag_size), mat = 1 + dice(MAT_END - 1);
            if (h->bag[k].base_id && dice(2))
            {
                if (!net_give(&h->bag[k], buddy))
                    abort();
                h->bag[k] = (Item){ 0 };
            }
            else if (craft_have(&craft_mine, mat) && craft_take(&craft_mine, mat, 1))
                net_craft_action(GIFT, mat, buddy | 1 << 2);
            craft_panel_gift(buddy);
            craft_panel_draw(h);
            craft_panel_open(PAGE_RECIPES);
        }
        // Néha az egyik elterül: a másik felsegíti, viszi vagy otthagyja.
        if (side == 1 && scene == PLAY && !dice(1500))
        {
            NetParty *p = (NetParty *)net_party();
            int who = dice(NET_MAX_PLAYERS);
            if (p->view.players[who].id)
                p->heroes[who].hp = 0;
        }
        if (scene == PLAY && lug_hint(net_party(), local) && !dice(60))
        {
            tap(128, 142);
            return;
        }
    }
    if (scene != PLAY)
    {
        if (scene == CAMP && !savers && !dice(3))
            grow(campfire_slot());
        if (scene == CAMP && !dice(8))
        {
            press(KEY_SELECT); // Átszabás
            return;
        }
        if (savers && scene == CAMP)
        {
            press(dice(6) ? 0 : dice(3) ? KEY_A : dice(2) ? KEY_LEFT : KEY_RIGHT);
            return;
        }
        switch (dice(6))
        {
            case 0: case 1: press(KEY_A); break;
            case 2: drag(); break;
            case 3: press(1u << (4 + dice(4))); break;
            case 4: tap(128, 175); break;
            default: press(0);
        }
        if (scene == LOBBY && !dice(3))
            press(KEY_B);
        return;
    }
    if (halls && hall_think())
        return;
    if (peers && !(savers && !dice(4)) && peer_think())
        return;
    if (works && work_think())
        return;
    if (trades && trade_think())
        return;
    if (casts && cast_think())
        return;
    if (masters && master_think())
        return;
    if (savers && !dice(300)) // Ahogy a START teszi
    {
        autosave_now(&heroes[local]);
        net_leave();
        go(CAMP);
        return;
    }
    if (menus && !dice(200))
    {
        net_leave();
        go(dice(4) ? CAMP : TITLE);
        campfire_open(dice(save_count() ? save_count() : 1));
        return;
    }
    if (room >= 0 && (room_index(heroes[local].x >> 12, heroes[local].z >> 12) != room || !dice(casino_shown() ? 2500 : 700)))
        visit();
    if (chief) // A világ ura mellett marad, és nem hal meg
    {
        NetParty *p = (NetParty *)net_party();
        Fighter *f = &p->heroes[local];
        f->hp = f->stats.value[STAT_HP];
        if (fx_beyond(heroes[local].x - BOSS_HOME_X * 256, heroes[local].z - BOSS_HOME_Y * 256, FX(9)) || !dice(900))
            jump(&heroes[local], BOSS_HOME_X / 16 + dice(7) - 3, BOSS_HOME_Y / 16 + 2 + dice(3));
        if (p->enemy[BOSS].hp > 40 && !dice(120))
            p->enemy[BOSS].hp = p->enemy[BOSS].hp * 4 / 5;
    }
    if (casino_shown() && dice(400)) // Az asztalnál marad, és a gombjait nyomja
    {
        if (!(clock_now & 0x380))
        {
            drag();
            return;
        }
        static const uint32_t keys[] = { KEY_A, KEY_A, KEY_A, KEY_X, KEY_Y, KEY_R, KEY_LEFT, KEY_RIGHT };
        if (dice(3))
            press(dice(6) ? 0 : keys[dice(8)]);
        else if (dice(4))
            tap(dice(50) ? 62 + dice(194) : dice(62), 105 + dice(50)); // A bal alsó gomb a felállás: azt csak ritkán
        else
            tap(dice(256), dice(105));
        return;
    }
    static int dragging; // Bármelyik lapon megfog valamit, és elhúzza
    if (!dragging && !dice(50))
        dragging = 60;
    if (dragging && dragging--)
    {
        drag();
        return;
    }
    int roll = dice(100);
    if (roll < 22) press(KEY_A);
    else if (roll < 28) press(KEY_B);
    else if (roll < 31) press(KEY_X);
    else if (roll < 34) press(KEY_Y);
    else if (roll < 35) press(KEY_SELECT);
    else if (roll < 36 && !dice(8)) press(KEY_START);
    else if (roll < 60) tap(dice(256), dice(192));
    else if (roll < 75) { press(1u << (4 + dice(4)) | (dice(3) ? 0 : KEY_A)); hold = dice(40); }
    else if (roll < 78) { press(KEY_A); hold = 60 + dice(40); }
    else if (roll < 80) press(KEY_L << 0 | KEY_SELECT);
    else press(0);
    if (room < 0 && !chief && !halls && !works && !peers && !dice(260))
        wander();
}

// Minden felirat és kártya itt megy át: a kilógó és a levágott szöveget kiírja.
int ui_text_real(int x, int y, const char *text, int color, bool shadow);
void card_real(int x, int y, int w, int h, int c);
static struct { int x, y, w, h; } cards[16];
static int card_at;
static void wiped(int x, int y, int w, int h) // Amit lefestettek, az már nem kártya
{
    for (int i = 0; i < 16; i++)
        if ((x <= cards[i].x && y <= cards[i].y && x + w >= cards[i].x + cards[i].w && y + h >= cards[i].y + cards[i].h)
            || (w >= 250 && h > 8 && y < cards[i].y + cards[i].h && cards[i].y < y + h)) // Teljes szélességű sáv: más lap jött
            cards[i].w = 0;
}
void wood_real(int y, int h);
void wood(int y, int h) 
{
    wiped(0, y, 256, h);
    wood_real(y, h);
}
void ui_background_real(int sheet, int x, int y, int w, int h);
void ui_background(int sheet, int x, int y, int w, int h)
{
    wiped(x, y, w, h);
    ui_background_real(sheet, x, y, w, h);
}
void ui_fill_real(int x, int y, int w, int h, int color);
void ui_fill(int x, int y, int w, int h, int color)
{
    wiped(x, y, w, h);
    ui_fill_real(x, y, w, h, color);
}
void card(int x, int y, int w, int h, int c)
{
    if (x < 0 || y < 0 || x + w > 256 || y + h > 192)
        printf("KILÓG kártya %d %d %d %d\n", x, y, w, h);
    cards[card_at++ & 15] = (typeof(cards[0])){ x, y, w, h };
    card_real(x, y, w, h, c);
}
int ui_text(int x, int y, const char *text, int color, bool shadow)
{
    int width = ui_text_width(text), size = strlen(text);
    if (x < 0 || x + width > 257 || y < 0 || y > 184)
        printf("KILÓG szöveg %d+%d %d: %s\n", x, width, y, text);
    else if (size > 2 && !strcmp(text + size - 2, "..") && strcmp(text + size - 3, "..."))
        printf("LEVÁGVA %s\n", text);
    else
        for (int i = 0; i < 16 && i < card_at; i++) // A legutóbbi kártya, amelyiken kezdődik
        {
            int k = (card_at - 1 - i) & 15;
            if (x < cards[k].x || x >= cards[k].x + cards[k].w || y < cards[k].y || y >= cards[k].y + cards[k].h)
                continue;
            if (width > 3 && x + width > cards[k].x + cards[k].w)
                printf("TÚLNYÚLIK %d (%d+%d a %d+%d kártyán) %s\n", x + width - cards[k].x - cards[k].w, x, width, cards[k].x, cards[k].w, text);
            break;
        }
    return ui_text_real(x, y, text, color, shadow);
}
void ui_text_center(int x, int y, const char *text, int color, bool shadow)
{
    ui_text(x - ui_text_width(text) / 2, y, text, color, shadow);
}

// Kilépés és visszalépés után mindennek meg kell lennie.
static int compared;
static void keepsake(void)
{
    static struct { bool known; Item worn[SLOT_COUNT], bag[BAG_MAX]; uint32_t xp, chips; int garas, level, x, z; Craft craft; Journal journal; RoverTies rovers; } memo[SAVE_SLOTS];
    static bool playing;
    static int slot;
    const Hero *h = &heroes[local];
    const NetReward *r = &net_party()->rewards[local];
    if (scene != PLAY)
    {
        playing = false;
        if (scene == CREATE || scene == DELETING || !savers) // Más kobold kerülhet a helyére
            memset(memo, 0, sizeof(memo));
        return;
    }
    if (!r->progress.level)
        return;
    if (!playing)
    {
        slot = campfire_slot();
        typeof(memo[0]) *m = &memo[slot];
        if (m->known)
        {
            compared++;
            #define SAME(what, ok) if (!(ok)) printf("MENTÉS: %s nem egyezik, %d. hely, %d. kocka\n", what, slot, clock_now)
            SAME("viselt tárgy", !memcmp(m->worn, h->equipment, sizeof(m->worn)));
            for (int i = 0; i < h->bag_size; i++)
                SAME("táska", !memcmp(&m->bag[i], &h->bag[i], sizeof(Item)));
            SAME("szint", m->level == r->progress.level && m->xp == r->progress.xp);
            if (m->garas != r->garas) printf("MENTÉS: garas %d helyett %d\n", m->garas, r->garas);
            if (m->chips != net_chips()) printf("MENTÉS: zseton %u helyett %u\n", m->chips, net_chips());
            SAME("kalandorok", !memcmp(&m->rovers, &rovers_mine, sizeof(rovers_mine)));
            SAME("mesterség", !memcmp(&m->craft, &craft_mine, sizeof(Craft)));
            for (int i = 0; i < LOG_ROOM; i++)
                SAME("napló", m->journal.log[i].id == journal_mine.log[i].id);
        }
    }
    playing = true;
    typeof(memo[0]) *m = &memo[slot];
    memcpy(m->worn, h->equipment, sizeof(m->worn));
    memcpy(m->bag, h->bag, sizeof(h->bag));
    m->xp = r->progress.xp;
    m->level = r->progress.level;
    m->garas = r->garas + craft_owed();
    m->chips = net_chips();
    m->craft = craft_mine;
    m->journal = journal_mine;
    m->rovers = rovers_mine;
    m->known = true;
}

static int crowded;
static void check(void)
{
    if (scene != PLAY)
        return;
    const Hero *h = &heroes[local];
    if (!inside_world(h->x >> 12, h->z >> 12))
    {
        printf("KINT A VILÁGBÓL %d %d\n", h->x >> 12, h->z >> 12);
        abort();
    }
    // Egy-két zsúfolt kép belefér, amíg a távoli tárgyak visszavesznek. A tartós nem.
    crowded = gfx_count > 2048 ? crowded + 1 : 0;
    if (crowded == 60) // A következő képet tényleg megrajzolja, és megszámolja, mi látszik
        printf("SOK LAP %d itt: %d %d\n", gfx_count, h->x >> 12, h->z >> 12);
    if (crowded == 61)
        printf("LÁTSZIK %d lap %d csúcs itt: %d %d\n", preview_polygons, preview_corners, h->x >> 12, h->z >> 12);
}

void preview_overlay(void);
void cothread_yield_irq(int irq)
{
    (void)irq;
    check();
    keepsake();
    if (side && scene == PLAY)
        net_state() == NET_HOSTING || net_state() == NET_CONNECTED ? together++ : alone++;
    static NetState was_state;
    static int was_id;
    int mates = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        mates += net_party()->players[i].id != 0;
    if (side && (net_state() != was_state || mates != was_id))
        printf("%d. konzol, %d. kocka: kapcsolat %d, latszik %d jatekos, szin %d\n", side, clock_now, net_state(), mates, scene);
    if (getenv("SZIN")) { static int sc=-1; if (sc!=(int)scene) printf("SZIN %d %d\n", clock_now, sc=scene); }
    was_state = net_state();
    was_id = mates;
    bool gone = !radio_tick();
    if (picture && clock_now && clock_now % picture == 0)
    {
        char path[200];
        snprintf(path, sizeof(path), "%s/%06d_fent.ppm", folder, clock_now);
        preview_overlay();
        preview_save(path);
        snprintf(path, sizeof(path), "%s/%06d_lent.ppm", folder, clock_now);
        preview_save_sub(path);
    }
    if (++clock_now >= limit || gone)
    {
        printf("Kész: mag %u, %d képkocka, szint %d\n", seed, clock_now, heroes[local].progress.level);
        if (savers)
            printf("%d visszalépés összevetve\n", compared);
        if (side)
            printf("%s: %d képkocka kapcsolatban, %d anélkül\n", side == 1 ? "Gazda" : "Csatlakozó", together, alone);
        fflush(stdout);
        radio_forget(); // Aki még rá vár, az is vegye észre, hogy vége
        int status = 0;
        for (int i = 0; i < NET_MAX_PLAYERS && side == 1; i++)
            if (partners[i] && waitpid(partners[i], &status, 0) == partners[i] && status)
            {
                printf("HIBA: a(z) %d. konzol robotja leállt (%d)\n", i + 1, status);
                exit(1);
            }
        if (getenv("MERT") && side && side != atoi(getenv("MERT")))
            _exit(0); // Több konzolnál csak a kért gép mérése íródik ki
        exit(0);
    }
    preview_blind = crowded != 60 && (!picture || clock_now % picture);
    preview_clear(256, 192, 0x9AB4D8);
    before = keys;
    think();
}

// Összeomláskor kiírja, melyik függvényben jártunk.
static void fallen(int sig)
{
    void *trace[40];
    printf("HIBA: jelzés %d, %d. konzol, %d. kocka, itt: %d %d\n", sig, side, clock_now, heroes[local].x >> 12, heroes[local].z >> 12);
    fflush(stdout);
    backtrace_symbols_fd(trace, backtrace(trace, 40), 1);
    _exit(128 + sig);
}

int main(int count, char **words)
{
    signal(SIGSEGV, fallen);
    signal(SIGBUS, fallen);
    signal(SIGABRT, fallen);
    robot_dsi = !getenv("SIMA_DS");
    first_turn = count > 1 ? atoi(words[1]) % 8 : 0;
    seed = (count > 1 ? atoi(words[1]) : 1) * 2654435761u | 1; // Nullából sosem jutna ki
    limit = count > 2 ? atoi(words[2]) : 3000;
    folder = count > 3 ? words[3] : ".";
    picture = count > 4 ? atoi(words[4]) : 0;
    if (count > 7 && !strcmp(words[5], "kuld"))
        quester_start(atoi(words[6]), atoi(words[7]));
    if (count > 6 && !strcmp(words[5], "hely"))
        room = (atoi(words[6]) + ROOM_COUNT) % ROOM_COUNT; // -1: az utolsó
    chief = count > 5 && !strcmp(words[5], "fonok");
    works = count > 5 && !strcmp(words[5], "munka");
    int players = count <= 6 ? 1 : !strcmp(words[5], "ketten") ? 2 : !strcmp(words[5], "harman") ? 3 : !strcmp(words[5], "negyen") ? 4 : 1;
    if (players > 1)
    {
        static char own[200];
        signal(SIGPIPE, SIG_IGN);
        side = 1;
        for (int other = 2; other <= players && side == 1; other++)
        {
            int pair[2];
            if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair))
                return 1;
            if (!(partners[other - 1] = fork()))
                side = other;
            close(pair[side == 1]);
            if (side == 1)
                radio_pair(pair[0], atoi(words[6]), side);
            else
            {
                radio_forget(); // A gazda többi vonala nem az övé
                radio_pair(pair[1], atoi(words[6]), side);
            }
        }
        seed += side * 7919;
        snprintf(own, sizeof(own), "%s/%d", folder, side);
        mkdir(own, 0755);
        folder = own;
    }
    if (side && getenv("KULD")) // Több konzol mellé: a csatlakozók a küldetésrobotok, mindegyik mást csinál máshol
        getenv("EGYUTT") ? quester_start(atoi(getenv("KULD")), 7) // Vagy mind ugyanazt, együtt
                         : quester_start(atoi(getenv("KULD")) + (side > 2 ? 7 * (side - 2) : 0), 7 * (players - 1));
    halls = count > 5 && !strcmp(words[5], "csarnok");
    casts = count > 5 && !strcmp(words[5], "kepes");
    dresses = count > 5 && !strcmp(words[5], "ruha");
    casts |= dresses;
    trades = count > 5 && !strcmp(words[5], "bolt");
    // Több konzolnál a többi mód környezeti változóval kérhető: HELY=szoba, MUNKA=1, RUHA=1
    if (getenv("HELY"))
        room = (atoi(getenv("HELY")) + ROOM_COUNT) % ROOM_COUNT;
    works |= getenv("MUNKA") != NULL;
    casts |= dresses |= getenv("RUHA") != NULL;
    savers = count > 5 && !strcmp(words[5], "mentes");
    peers = (count > 5 && !strcmp(words[5], "kalandor")) || getenv("KALANDOR");
    menus = count > 5 && !strcmp(words[5], "menu");
    masters = getenv("MESTER") || (count > 5 && !strcmp(words[5], "mester"));
    setvbuf(stdout, NULL, _IOLBF, 0);
    preview_blind = true;
    preview_clear(256, 192, 0);
    panel_init();
    menu_colors();
    if (!gfx_init())
        return 1;
    overlay_init();
    explore_run();
}
