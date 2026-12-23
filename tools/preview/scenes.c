// Az élő világ képei: csarnokfokozat, társak, esemény, odú, kocsma.

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "casino_felt.h"
#include "chart.h"
#include "blackjack.h"
#include "calling.h"
#include "casino_draw.h"
#include "casino_ui.h"
#include "poker.h"
#include "roulette.h"
#include "camera.h"
#include "chest.h"
#include "choice.h"
#include "craft_work.h"
#include "creature.h"
#include "den_ui.h"
#include "flock.h"
#include "gfx.h"
#include "bestiary.h"
#include "guide.h"
#include "kobold.h"
#include "town.h"
#include "talk.h"
#include "folk.h"
#include "nameplate.h"
#include "hall_gate.h"
#include "journal.h"
#include "land.h"
#include "happen_ui.h"
#include "live_draw.h"
#include "ink.h"
#include "maps.h"
#include "net.h"
#include "names.h"
#include "panel.h"
#include "save.h"
#include "story.h"
#include "menu_style.h"
#include "regions.h"
#include "sing.h"
#include "tavern_ui.h"
#include "world.h"
#include "world_draw.h"

// --- Amit a játék többi részétől kapnának ----------------------------------

bool dialog_present(const char *who, int stage) { (void)who; (void)stage; return false; }
bool talk_start(const char *who, int stage, bool again) { (void)who; (void)stage; (void)again; return false; }
bool talk_active(void) { return false; }
const DialogLine *talk_line(void) { return NULL; }
void voice_say(const char *who, const char *text) { (void)who; (void)text; }
bool talk_next(void) { return false; }
void talk_end(void) { }
void talk_draw(const char *title) { (void)title; }
int load_ease(void) { return 0; }
int load_line(void) { return 0; }
int load_since(void) { return 0; }
int spells_flash(int mob) { (void)mob; return 0; }
bool story_open(const Passage *gate) { (void)gate; return true; }
const Outfit *net_outfit(int slot) { static Outfit none; (void)slot; return &none; }
void net_den(int host, const DenLook *look) { (void)host; (void)look; }
void net_mate(int species, int hue, int level) { (void)species; (void)hue; (void)level; }

const Passage *doors_here(int32_t x, int32_t z) { (void)x; (void)z; return NULL; }
const char *drops_hint(void) { return NULL; }
const char *quest_work_hint(const Hero *hero) { (void)hero; return NULL; }
NetState net_state(void) { return NET_OFF; }
bool net_give(const Item *item, int to) { (void)item; (void)to; return false; }
bool autosave_now(const Hero *hero) { (void)hero; return true; }
bool save_ready(void) { return true; }
bool net_bid(int op, int a, int b, int sum) { (void)op; (void)a; (void)b; (void)sum; return true; }
bool net_bid_busy(void) { return false; }
Item *save_chest(void) { static Item chest[CHEST_SIZE]; return chest; }
uint8_t *save_chest_art(int index) { static uint8_t art[4096]; (void)index; return art; }
bool save_chest_ok(void) { return true; }
bool save_chest_write(void) { return true; }
int sky_phase(void) { return 1; }
int story_stage(void) { return STAGES; }
bool story_may_enter(int x, int z) { (void)x; (void)z; return true; }

extern HostPacket packet;
void save(const char *name);
void sub(const char *name);

static Hero hero;

static void look_at(int32_t x, int32_t z, int32_t up, int32_t back)
{
    preview_clear(512, 384, 0x0b0d14);
    gfx_begin_frame();
    gfx_set_light(27, 27, 27);
    int32_t y = world_height(x, z);
    gfx_set_origin(x, y, z);
    Camera camera = { .x = x, .y = y + up, .z = z + back, .yaw = 16384 };
    camera_apply(&camera, x, y + FX(0.6), z);
    world_draw(&camera);
}

static void stand(int x, int z)
{
    hero.x = x * FX_ONE + FX_ONE / 2;
    hero.z = z * FX_ONE + FX_ONE / 2;
    hero.y = 0;
    world_stream(hero.x, hero.z, 200);
    packet.players[0] = (PlayerPacket){ .id = 1, .x = hero.x >> 8, .y = hero.z >> 8, .class_id = CLASS_WARRIOR };
}

// Kültéren a rajz (content/) mezője, bent a szobáé.
static void at(int x, int z)
{
    land_from_plan(x, z, &x, &z);
    stand(x, z);
}

static void dens(void)
{
    static const uint8_t set[DEN_PLACES] = { 7, 9, 16, 3, 9, 17, 12, 6, 5, 21, 1, 14, 18, 20, 4, 15 };
    at(ROOM_LEFT(ROOM_DEN) + 8, ROOM_NORTH(ROOM_DEN) + 8);
    for (int k = 0; k < DEN_PLACES; k++)
        den_mine.look.place[k] = set[k];
    den_mine.look.trophies = 0x17b7;
    den_mine.owned = ~0u;
    Rng rng;
    rng_init(&rng, 3);
    static const uint8_t worn[] = { ITEM_SHIELD, ITEM_PLATE_HEAD, ITEM_PLATE_BODY, ITEM_PLATE_HANDS, ITEM_PLATE_LEGS };
    for (unsigned i = 0; i < sizeof(worn); i++)
        item_make(&rng, worn[i], 3, 10, &hero.equipment[content_item(worn[i])->slot]);
    den_update(&hero, &packet, 0);
    look_at(hero.x, hero.z, FX(6), FX(9));
    den_draw(&hero, 0, 40);
    save("odu");
    printf("Lapok az odúban: %d\n", gfx_count);
    at(ROOM_LEFT(ROOM_DEN) + 7, ROOM_NORTH(ROOM_DEN) + 9);
    den_open(&hero);
    choice_draw();
    sub("odu_ablak");
    choice_close();
}

static void tavern(void)
{
    at(ROOM_LEFT(ROOM_TAVERN) + 2, ROOM_NORTH(ROOM_TAVERN) + 8);
    packet.rewards[0].garas = 640;
    tavern_open();
    choice_draw();
    sub("kocsma_valaszto");
    choice_close();
    TavernView *t = &packet.live.tavern;
    *t = (TavernView){ .game = GAME_DICE, .phase = ROUND_PLAY, .room = ROOM_TAVERN, .left = 60, .round = 2, .stake = 10, .humans = 7,
                       .seats = { { 14, 5, SEAT_IN, 0 }, { 18, 6, SEAT_STAND, 0 }, { 23, 6, SEAT_OUT, 0 }, { 12, 3, SEAT_IN, 1 } } };
    tavern_update(&hero, &packet, 0);
    tavern_draw();
    sub("kocsma_kocka");
    *t = (TavernView){ .game = GAME_DRINK, .phase = ROUND_PLAY, .room = ROOM_TAVERN, .left = 60, .round = 3, .stake = 10, .humans = 15,
                       .seats = { { 48, 2, SEAT_IN, 0 }, { 82, 0, SEAT_IN, 1 }, { 100, 0, SEAT_OUT, 0 }, { 30, 1, SEAT_IN, 0 } } };
    for (int k = 0; k < 18; k++)
        tavern_update(&hero, &packet, 0);
    tavern_draw();
    sub("kocsma_ivas");
    *t = (TavernView){ .game = GAME_RACE, .phase = ROUND_PLAY, .room = ROOM_TAVERN, .left = 60, .stake = 50, .humans = 5,
                       .seats = { { 120, 64, GOOSE_PECK, 0 }, { 96, 20, GOOSE_RUN, 0 }, { 150, 10, GOOSE_FAST, 0 }, { 60, 90, GOOSE_RUN, 0 } } };
    tavern_update(&hero, &packet, 0);
    tavern_draw();
    sub("kocsma_liba");
    *t = (TavernView){ 0 };
    tavern_update(&hero, &packet, 0);
}

// --- Kaszinó -------------------------------------------------------------------

static Hero punters[NET_MAX_PLAYERS];
static int most_quads;

static void casino_run(int frames)
{
    while (frames-- > 0)
    {
        casino_update(&packet, 0);
        preview_clear(256, 192, 0);
        gfx_begin_frame();
        casino_draw_stage(punters, &packet, 0, 0);
    }
    if (preview_polygons > most_quads)
        most_quads = preview_polygons;
}

static void casino_shot(const char *name)
{
    char low[40];
    save(name);
    snprintf(low, sizeof(low), "%s_lent", name);
    casino_draw();
    sub(low);
}

static void casino_at(int spot)
{
    casino_close();
    int left = ROOM_LEFT(ROOM_GOLDBUTT), top = ROOM_NORTH(ROOM_GOLDBUTT);
    for (int z = 0; z < 24; z++)
        for (int x = 0; x < 24; x++)
            if (casino_spot(left + x, top + z) == spot)
            {
                stand(left + x, top + z);
                casino_open(&hero);
                casino_update(&packet, 0);
                return;
            }
}

static void casino(void)
{
    static const char *const names[] = { "Bogyó", "Morzsa", "Pamacs", "Bika" };
    CasinoView *c = &packet.casino;
    casino_draw_init();
    for (int i = 0; i < 4; i++)
    {
        punters[i] = hero;
        punters[i].look = look_folk(i, i + 1, i * 3, i * 7);
        punters[i].equipment[SLOT_BODY] = (Item){ .base_id = i & 1 ? ITEM_PLATE_BODY : ITEM_CLOTH_BODY, .level = 5 };
        packet.players[i].id = i + 1;
        name_from(names[i], packet.players[i].name);
        c->chips[i] = 12340 + i * 1000;
    }
    stand(ROOM_LEFT(ROOM_GOLDBUTT) + 12, ROOM_NORTH(ROOM_GOLDBUTT) + 12);
    look_at(ROOM_LEFT(ROOM_GOLDBUTT) * FX_ONE + FX(12), ROOM_NORTH(ROOM_GOLDBUTT) * FX_ONE + FX(12), FX(9), FX(11));
    town_draw(hero.x, hero.z, 40);
    save("kaszino_terem");
    packet.rewards[0].garas = 3400;
    casino_at(SPOT_CASH);
    casino_draw();
    sub("kaszino_penztar");

    c->seats[TABLE_ROULETTE] = 15;
    c->roulette = (RouletteView){ .phase = RT_BET, .left = 90, .history = { 17, 0, 32, 5, 20, 36, 1, 22 }, .ready = 2,
        .spot = { { 17, SPOT_RED, SPOT_CORNER + 7, SPOT_SPLIT_H + 4 }, { SPOT_RED, SPOT_STREET + 3, 17 }, { SPOT_DOZEN, 0 }, { SPOT_COLUMN + 1, SPOT_SIX + 8 } },
        .sum = { { 5, 20, 2, 1 }, { 10, 5, 5 }, { 50, 2 }, { 25, 10 } } };
    casino_at(TABLE_ROULETTE);
    casino_touch(FELT_X + 5 * FELT_W + 8, FELT_Y + 27);
    casino_run(60);
    casino_shot("kaszino_rulett");
    c->roulette.phase = RT_SPIN;
    c->roulette.result = 17;
    casino_run(340);
    casino_shot("kaszino_rulett_porog");
    casino_run(90);
    c->roulette.phase = RT_PAY;
    casino_run(60);
    casino_shot("kaszino_rulett_fizet");

    c->seats[TABLE_BLACKJACK] = 7;
    c->blackjack = (BlackjackView){ .phase = BJ_BET, .turn = NO_CARD, .left = 100, .seats = { { .bet = { 10 } } } };
    casino_at(TABLE_BLACKJACK);
    casino_run(30);
    casino_shot("kaszino_blackjack_tet");
    c->blackjack = (BlackjackView){ .phase = BJ_PLAY, .turn = 0, .left = 100, .dealer = { 12, NO_CARD }, .n = 2, .seats = {
        { .card = { { 6, 19, 2 }, { 32, 48 } }, .bet = { 10, 10 }, .n = { 3, 2 }, .state = { HAND_OPEN, HAND_OPEN } },
        { .card = { { 25, 9 } }, .bet = { 100 }, .n = { 2 }, .state = { HAND_NATURAL } },
        { .card = { { 9, 22, 35, 3 } }, .bet = { 5 }, .n = { 4 }, .state = { HAND_BUST } } } };
    casino_run(60);
    casino_shot("kaszino_blackjack");

    c->seats[TABLE_POKER] = 0;
    casino_at(TABLE_POKER);
    casino_draw();
    sub("kaszino_poker_vak");
    casino_touch(60, 60);
    c->seats[TABLE_POKER] = 3;
    c->poker = (PokerView){ .phase = PK_TURN, .left = 200, .humans = 3, .bots = 1, .button = 2, .turn = 0, .board = { 3, 16, 41, 12, NO_CARD },
        .hole = { { 25, 38 }, { 1, 2 }, { 3, 4 }, { 5, 6 } }, .state = { SEAT_LIVE, SEAT_LIVE, SEAT_FOLDED, SEAT_LIVE },
        .did = { DID_CHECK, DID_CALL, DID_FOLD, DID_RAISE }, .stack = { 88, 120, 95, 60 }, .bet = { 0, 0, 0, 12 }, .total = { 8, 8, 4, 20 }, .raise = 12 };
    casino_run(60);
    casino_shot("kaszino_poker");
    c->poker.phase = PK_SHOW;
    c->poker.turn = NO_CARD;
    c->poker.board[4] = 51;
    c->poker.winners = 1;
    c->poker.won[0] = 40;
    c->poker.rank[0] = POKER_HOUSE;
    c->poker.rank[1] = c->poker.rank[3] = POKER_PAIR;
    casino_run(60);
    casino_shot("kaszino_poker_terites");

    static const char *const files[] = { "kaszino_olimposz", "kaszino_banda", "kaszino_konyv" };
    for (int m = 0; m < SLOTS; m++)
    {
        char name[40];
        c->slots[0] = (SlotView){ .seed = 77 + m, .stake = 5, .machine = m + 1, .count = 0 };
        casino_at(SPOT_SLOT + m);
        casino_run(3);
        c->slots[0].count++;
        c->slots[1] = (SlotView){ .watch = 1, .ride = 5 };
        casino_run(16);
        snprintf(name, sizeof(name), "%s_1", files[m]);
        casino_shot(name);
        casino_run(28);
        snprintf(name, sizeof(name), "%s_2", files[m]);
        casino_shot(name);
        for (int k = 0; k < 4000; k++) // Az első segítő erőig
        {
            int t, frames, owner;
            const SlotGame *g = casino_slot(&t, &frames, &owner);
            if (g->event == EV_POWER && t == 20)
                break;
            if (g->event == EV_DONE)
                c->slots[0].seed++, c->slots[0].count++;
            casino_update(&packet, 0);
        }
        casino_run(1);
        snprintf(name, sizeof(name), "%s_3", files[m]);
        casino_shot(name);
        // Bónusz: a hétszer hetes tábla és a választó is.
        c->slots[0].mode = 1;
        c->slots[0].count++;
        for (int k = 0; k < 20000; k++)
        {
            int t, frames, owner;
            const SlotGame *g = casino_slot(&t, &frames, &owner);
            if (g->event == EV_DONE && g->win >= 1000 && k > 3)
                break;
            if (g->event == EV_DONE && k > 3)
                c->slots[0].seed++, c->slots[0].count++;
            casino_update(&packet, 0);
        }
        c->slots[0].pending = 1;
        casino_run(4);
        snprintf(name, sizeof(name), "%s_4", files[m]);
        casino_shot(name);
        c->slots[0] = (SlotView){ 0 };
    }
    c->slots[1] = (SlotView){ .seed = 9, .stake = 25, .machine = 2, .count = 3 };
    casino_at(SPOT_SLOT);
    casino_draw();
    sub("kaszino_ki_jatszik");
    casino_touch(60, 50);
    c->slots[0] = (SlotView){ .watch = 2, .ride = 5 };
    casino_run(3);
    casino_shot("kaszino_nezo");
    c->slots[0] = c->slots[1] = (SlotView){ 0 };
    casino_run(1);
    printf("Lapok a kaszinóban legfeljebb: %d\n", most_quads);
    for (int i = 1; i < 4; i++)
        packet.players[i] = (PlayerPacket){ 0 };
}

static void beasts(void)
{
    static const uint8_t kinds[] = { MOB_SLIME, MOB_WOLF, MOB_REEF_CRAB, MOB_EMBER, MOB_SPORE, MOB_GOOSE, MOB_SHADE, MOB_SCORPION,
                                     MOB_BAT, MOB_HART, MOB_LANTERN, MOB_SCARAB };
    preview_clear(768, 384, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_origin(0, 0, 0);
    gfx_set_light(31, 31, 31);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(900, 2 * FX_ONE, FX(1), FX(100));
    glMatrixMode(GL_MODELVIEW);
    gluLookAtf32(0, FX(1.6), FX(9), 0, 0, 0, 0, FX_ONE, 0);
    for (int i = 0; i < 12; i++)
        creature_beast(kinds[i], beast_color(1 + i % TAME_HUES), i < 6 ? 560 : 720, (i % 6 * 2 - 5) * FX(0.72), i < 6 ? FX(0.4) : FX(-1.2), 0,
                       2600, 20);
    save("tarsak");
    flock_mine = (Flock){ .list = { { MOB_WOLF, 1, 14, 0, 20 }, { MOB_SPORE, 5, 6, 0, 3 }, { MOB_BAT, 7, 21, 0, 40 } }, .active = 1 };
    flock_open();
    choice_draw();
    sub("tarsak_ablak");
    choice_close();
}

static void events(void)
{
    int camp = 40;
    while (camp_at(camp)->area)
        camp++;
    const Camp *c = camp_at(camp);
    stand(c->x, c->z + 2);
    for (int kind = HAPPEN_CARAVAN; kind <= HAPPEN_MERCHANT; kind += 2)
    {
        packet.live.happen = (HappenView){ .kind = kind, .life = 80, .serial = kind, .x = c->x * 16 + 8, .y = c->z * 16 + 8 };
        look_at(c->x * FX_ONE, c->z * FX_ONE, FX(2.6), FX(5));
        happen_update(&packet);
        happen_draw(&packet, &hero, 30);
        save(kind == HAPPEN_CARAVAN ? "karavan" : "kereskedo");
    }
    packet.rewards[0].garas = 300;
    happen_update(&packet);
    happen_open();
    choice_draw();
    sub("kereskedo_ablak");
    choice_close();
    packet.live.happen = (HappenView){ 0 };
    hall_gate_open(&gates[HALL_GATE]);
    hall_gate_draw();
    sub("csarnokkapu");
    hall_gate_close();
}

// A kasztmester ablaka, és a hat kaszt a küldetéssor fegyverével.
static void callings(void)
{
    const Npc *hugo = npcs;
    while (hugo->trade != TRADE_CALLING)
        hugo++;
    packet.rewards[0].progress = (Progress){ CLASS_ROGUE, 41, 0 };
    calling_mine = (Calling){ .step = CALLING_STEPS - 1 };
    town_open(hugo);
    town_panel(0);
    sub("kaszt_ablak");
    town_close();
    calling_mine = (Calling){ 0 };
    stand(hugo->x, hugo->z + 1);
    look_at(hero.x, hero.z, FX(4), FX(6));
    town_draw(hero.x, hero.z, 20);
    save("kaszt_hugo");

    // A Szörnykönyv lapja és a zsákmánylista.
    at(68, 48);
    book_mine.kills[MOB_WOLF] = 31;
    book_mine.kills[MOB_OLD_WOLF] = 9;
    guide_open(&hero);
    guide_draw(&hero);
    sub("guide");
    guide_touch(150, 80);
    guide_draw(&hero);
    sub("szornykonyv");
    guide_touch(150, 80);
    guide_close();

    // Egy csarnokkapu választója kincses térképekkel, ahogy az explore.c kitölti.
    maps_mine = (Maps){ .list = { { 41, 3 }, { 47, 90 }, { 58, 201 } } };
    choice_open("Kincses térképek", NULL);
    for (int k = 0; k < 3; k++)
    {
        const TreasureMap *m = &maps_mine.list[k];
        char name[40], side[20], hint[64];
        map_name(m->seed, name, sizeof(name));
        snprintf(side, sizeof(side), "%d. szint", m->level);
        snprintf(hint, sizeof(hint), "%s, %s", gates[HALL_GATE + 2 * map_hall(m->seed)].label, content_mob(map_boss(m->seed))->name);
        choice_row(k, name, side, hint, true);
    }
    choice_draw();
    sub("terkepek");
    choice_close();

    // Éneklés a Bányarémnek.
    BossView boss = { .state = BOSS_CHASE, .phase = 3 };
    sing_update(&boss, true);
    sing_start();
    for (int f = 0; f < 62; f++)
        sing_update(&boss, true);
    sing_draw();
    sub("enekles");
    sing_close();

    static const uint8_t body[] = { ITEM_PLATE_BODY, ITEM_LEATHER_BODY, ITEM_CLOTH_BODY, ITEM_MAIL_BODY, ITEM_LEATHER_BODY, ITEM_PLATE_BODY };
    preview_clear(768, 256, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_origin(0, 0, 0);
    gfx_set_light(31, 31, 31);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(500, 3 * FX_ONE, FX(1), FX(100));
    glMatrixMode(GL_MODELVIEW);
    gluLookAtf32(0, FX(2), FX(14), 0, FX(0.5), 0, 0, FX_ONE, 0);
    Rng rng;
    rng_init(&rng, 8);
    // Az első sor fölött: aki elterült, és akit épp visznek.
    Hero down = { .look = { .skin = 3, .ears = 4, .hair = 2 }, .x = FX(-1.2), .y = FX(0.75), .yaw = 8192, .pose = { .fallen = true } };
    hero_draw(&down, 0);
    down.x = FX(1.2);
    down.y = FX(0.75) + FX(0.95);
    hero_draw(&down, 0);
    down = (Hero){ .look = { .skin = 1, .ears = 2, .hair = 5 }, .x = FX(1.2), .y = FX(0.75) };
    hero_draw(&down, 0);
    for (int i = 0; i < 6; i++)
    {
        Item worn[SLOT_COUNT] = { 0 };
        KoboldLook look = { .skin = i, .ears = 1 + i, .hair = i, .hair_color = i };
        item_make(&rng, body[i], RARITY_RARE, 30, &worn[SLOT_BODY]);
        item_make(&rng, ITEM_CALL_WARRIOR + i, RARITY_LEGENDARY, 40, &worn[SLOT_WEAPON]);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK);
        kobold_draw(&look, worn, &(KoboldPose){ 0 }, (2 * i - 5) * FX(0.6), 0, 0, 2600, 10);
    }
    save("kaszt_fegyverek");
}

// Névtáblák: hátulról nézve, ahogy a játékos látja a főteret és egy boltot.
static void plates(void)
{
    for (int i = 0; i < folk_count; i++)
        if (ui_text_width(folk_list[i].job) > 126 || ui_text_width(folk_list[i].name) > 126)
            printf("TÚL SZÉLES: %s, %s\n", folk_list[i].name, folk_list[i].job), exit(1);
    static const struct { const char *file; int x, z, back; } views[] = {
        { "nevtabla_oszlop", 71, 47, 4 }, { "nevtabla_kampo", 66, 49, 4 }, { "nevtabla_kocsma", ROOM_LEFT(ROOM_TAVERN) + 7, ROOM_NORTH(ROOM_TAVERN) + 5, 3 },
        { "nevtabla_kovacs", ROOM_LEFT(ROOM_SMITHY) + 9, ROOM_NORTH(ROOM_SMITHY) + 9, 3 } };
    for (unsigned v = 0; v < sizeof(views) / sizeof(views[0]); v++)
        for (int pass = 0; pass < 9; pass++) // Előbb elkészülnek a feliratok, képenként egy
        {
            at(views[v].x, views[v].z);
            look_at(hero.x, hero.z, FX(2), views[v].back * FX_ONE);
            town_draw(hero.x, hero.z, 20);
            if (v == 0)
                nameplate_add("Morzsa", "Harcos 12.", hero.x - FX(1.6), world_height(hero.x, hero.z) + FX(1.7), hero.z - FX(1), RGB15(16, 31, 22), RGB15(20, 25, 22), 0, false);
            nameplate_draw(20, true);
            nameplate_upload();
            if (pass == 8)
                save(views[v].file);
        }
}

static void touch(int x, int y)
{
    int index = 0;
    panel_touch(&hero, x, y, &index);
}

// Az alsó képernyő: Napló, a kasztküldetés lapja, Menü, térképtok, rajz a térképen.
static void panels(void)
{
    static Hero heroes[NET_MAX_PLAYERS];
    at(68, 48);
    packet.rewards[0].progress = (Progress){ CLASS_ROGUE, 26, 0 };
    packet.rewards[0].hp = packet.rewards[0].max_hp = 500;
    calling_mine = (Calling){ .step = 2, .taken = 1, .count = 3 };
    craft_mine.prof = PROF_SMITH;
    heroes[0] = hero;
    panel_changed();
    panel_draw(heroes, 1, 0, 0);
    sub("panel_jatek");
    touch(110, 170);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo");
    touch(100, 26 + 16 * LINES + 5);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo_kaszt");
    touch(110, 170);
    touch(210, 170);
    panel_draw(heroes, 1, 0, 0);
    sub("menu");
    touch(200, 10);
    panel_draw(heroes, 1, 0, 0);
    sub("menu_terkepek");
    panel_close();
    panel_close();
    panel_world();
    panel_changed();
    panel_draw(heroes, 1, 0, 0);
    touch(125, 8); // Toll
    static const uint8_t path[][2] = { { 40, 60 }, { 60, 50 }, { 80, 62 }, { 84, 90 }, { 60, 100 }, { 42, 88 }, { 40, 61 } };
    touch(path[0][0], path[0][1]);
    for (int k = 0; k < 6; k++)
        for (int f = 0; f <= 10; f++)
            panel_drag(&(Input){ .held = KEY_TOUCH, .touching = true, .touch_x = path[k][0] + (path[k + 1][0] - path[k][0]) * f / 10,
                                      .touch_y = path[k][1] + (path[k + 1][1] - path[k][1]) * f / 10 });
    printf("Töréspontok: %d\n", ink_mine.count);
    panel_changed();
    panel_draw(heroes, 1, 0, 0);
    sub("terkep_rajz");
    panel_close();
    ink_mine = (Ink){ 0 };
    // A térkép: helyi és világ, szűrve, nagyítva, társakkal.
    static const struct { int x, z; } mates[] = { { 0, 0 }, { 58, 40 }, { ROOM_LEFT(ROOM_TAVERN) + 7, ROOM_NORTH(ROOM_TAVERN) + 5 }, { 172, 372 } };
    static const char *const names[] = { "", "Morzsa", "Pamacs", "Bika" };
    for (int i = 1; i < 4; i++)
    {
        heroes[i] = hero;
        int x, z;
        land_from_plan(mates[i].x, mates[i].z, &x, &z);
        heroes[i].x = x * FX_ONE;
        heroes[i].z = z * FX_ONE;
        heroes[i].look = look_folk(i, i, i, i);
        packet.players[i].id = i + 1;
        packet.rewards[i].hp = 100;
        strncpy(packet.players[i].name, names[i], NAME_LEN);
    }
    #define SHOT(name) (panel_changed(), panel_draw(heroes, 4, 0, 0), sub(name))
    #define TAP(x, y) (touch(x, y), panel_drag(&(Input){ 0 }))
    SHOT("terkep_korong");
    TAP(128, 70);
    SHOT("terkep_varos");
    TAP(200, 37 + 13 * 2 + 5);
    SHOT("terkep_boltok");
    TAP(230, 27);
    TAP(200, 37 + 13 * 2 + 5);
    SHOT("terkep_helyek");
    TAP(180, 27);
    TAP(200, 37 + 5);
    TAP(225, 8);
    SHOT("terkep_vilag");
    TAP(200, 37 + 13 * 2 + 5);
    SHOT("terkep_vilag_bolt");
    TAP(200, 37 + 5);
    TAP(143, 30);
    TAP(143, 30);
    SHOT("terkep_vilag_2");
    touch(80, 80);
    panel_drag(&(Input){ .held = KEY_TOUCH, .touching = true, .touch_x = 50, .touch_y = 60 });
    panel_draw(heroes, 4, 0, 0);
    sub("terkep_huzas");
    panel_drag(&(Input){ 0 });
    TAP(230, 27);
    SHOT("terkep_vilag_huzva");
    panel_close();
    chart_hide(0);
    for (int i = 1; i < 4; i++)
        packet.players[i].id = 0;
    ink_mine = (Ink){ 0 };
    craft_mine.prof = 0;
}

void scenes(void)
{
    world_init();
    nodes_init();
    journal_init();
    town_init();
    world_draw_init();
    hero.progress = (Progress){ CLASS_WARRIOR, 50, 0 };
    plates();
    callings();
    dens();
    tavern();
    casino();
    beasts();
    events();
    panels();
}
void sfx_sing(int beat) { (void)beat; }
