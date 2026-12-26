#include <assert.h>
#include "gear.h"
#include "paint.h"
#include "paint_ui.h"
#include "trades.h"
#include "prefs.h"
#include "packs.h"
#include "skill_text.h"
#include "tree_panel.h"
#include "menu_style.h"
// Az élő világ képei: csarnokfokozat, társak, esemény, odú, kocsma.

#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "casino_felt.h"
#include "banner.h"
#include "feed.h"
#include "overlay.h"
#include "target.h"
#include "chart.h"
#include "blackjack.h"
#include "casino_draw.h"
#include "casino_ui.h"
#include "poker.h"
#include "roulette.h"
#include "bridges.h"
#include "camera.h"
#include "effects.h"
#include "chest.h"
#include "choice.h"
#include "craft_work.h"
#include "craft_panel.h"
#include "parts.h"
#include "creature.h"
#include "den_ui.h"
#include "flock.h"
#include "gfx.h"
#include "bestiary.h"
#include "guide.h"
#include "lore.h"
#include "kobold.h"
#include "town.h"
#include "talk.h"
#include "folk.h"
#include "nameplate.h"
#include "chart.h"
#include "delve.h"
#include "delve_draw.h"
#include "delve_ui.h"
#include "doors.h"
#include "hall_draw.h"
#include "hall_gate.h"
#include "journal.h"
#include "land.h"
#include "happen_ui.h"
#include "jobs_ui.h"
#include "mafia_ui.h"
#include "rovers_ui.h"
#include "rover_text.h"
#include "errands.h"
#include "rests.h"
#include "wayhouse.h"
#include "vows.h"
#include "boons.h"
#include "fates.h"
#include "fates_ui.h"
#include "live_draw.h"
#include "ink.h"
#include "maps.h"
#include "net.h"
#include "names.h"
#include "map_pins.h"
#include "minimap.h"
#include "panel.h"
#include "save.h"
#include "tips.h"
#include "ui.h"
#include "menu_style.h"
#include "quest_guide.h"
#include "quests.h"
#include "regions.h"
#include "renown.h"
#include "repute.h"
#include "ride.h"
#include "route.h"
#include "footing.h"
#include "trail.h"
#include "sing.h"
#include "tavern_ui.h"
#include "world.h"
#include "world_draw.h"

// --- Amit a játék többi részétől kapnának ----------------------------------

bool talk_start(int quest, bool done) { (void)quest; (void)done; return false; }
bool talk_active(void) { return false; }
const DialogLine *talk_line(void) { return NULL; }
void voice_say(const char *who, const char *text) { (void)who; (void)text; }
bool talk_next(void) { return false; }
void talk_end(void) { }
void talk_draw(const char *title) { (void)title; }
int spells_flash(int mob) { (void)mob; return 0; }
const Outfit *net_outfit(int slot) { static Outfit none; (void)slot; return &none; }
void net_den(int host, const DenLook *look) { (void)host; (void)look; }
void net_quests(const uint16_t *list) { (void)list; }
void net_mate(int species, int hue, int level) { (void)species; (void)hue; (void)level; }

const char *drops_hint(void) { return NULL; }
const char *quest_work_hint(const Hero *hero) { (void)hero; return NULL; }
const char *quest_work_name(int game) { (void)game; return "Munka"; }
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

extern HostPacket packet;
extern void preview_overlay(void);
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

// Ugyanez tetszőleges irányból: a kamera dx, dz-re áll a helytől.
static void look_from(int32_t dx, int32_t dz, int32_t up)
{
    preview_clear(512, 384, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_light(27, 27, 27);
    gfx_set_origin(hero.x, hero.y, hero.z);
    Camera camera = { .x = hero.x + dx, .y = hero.y + up, .z = hero.z + dz, .yaw = lround(atan2(-dx, -dz) / M_PI * 16384) };
    camera_apply(&camera, hero.x, hero.y + FX(0.6), hero.z);
    world_draw(&camera);
    world_draw_water(&camera, 20);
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

static void vows(void)
{
    for (int i = 0; i < rest_count(); i++)
        if (rest_at(i)->town < 0)
        {
            stand(rest_at(i)->x, rest_at(i)->z + 1);
            break;
        }
    wayhouse_open(&hero);
    choice_draw();
    sub("fogado_lista");
    for (int k = 0; k < 3; k++)
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    choice_draw();
    sub("fogadalmak");
    for (int k = 0; k < VOWS; k++)
        assert(ui_text_width(vow_text(k)) <= 236);
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    wayhouse_open(&hero);
    for (int k = 0; k < 3; k++)
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    choice_key(&hero, &(Input){ .pressed = KEY_UP });
    choice_key(&hero, &(Input){ .pressed = KEY_UP });
    choice_draw();
    sub("fogadalom_zarva");
    choice_close();
    vow_mine = vow_level = 0;
}

static bool narrow(const char *text, int width)
{
    if (ui_text_width(text) > width)
        printf("Kilóg (%d/%d): %s\n", ui_text_width(text), width, text);
    return ui_text_width(text) <= width;
}

// Minden döntés kérdése és következménye, aztán a Döntéseim lap és a tárgyaik.
static void fates(void)
{
    char name[32];
    bool all = true;
    uint64_t old = fates_mine;
    Journal log = journal_mine;
    static HostPacket before;
    before = packet;
    memset(packet.mobs, 0, sizeof(packet.mobs)); // Harc közben nem jön elő
    memset(&packet.boss, 0, sizeof(packet.boss));
    town_close();
    int sack = hero.bag_size;
    hero.bag_size = 20;
    Item weapon = hero.equipment[SLOT_WEAPON], first = hero.bag[0];
    for (int f = 0; f < FATES; f++)
    {
        fates_mine = f == 8 ? 2ull << 7 * FATE_BITS : 0;
        fates_ui_claimed(fate_defs[f].quest);
        choice_draw();
        snprintf(name, sizeof(name), "dontes_%d", f);
        sub(name);
        for (int k = 0; k < FATE_OPTIONS; k++)
            if (fate_defs[f].options[k].label)
            {
                const FateOption *o = &fate_defs[f].options[k];
                bool fits = narrow(o->hint, 238) & narrow(o->item ? boon_text(o->item) : "", 238);
                for (int i = 0; i < 3; i++)
                    fits &= narrow(o->echo[i], 228);
                for (int i = 0; i < 2; i++)
                    fits &= narrow(o->greet[i], 236) & narrow(fate_defs[f].ask[i], 228);
                all &= fits;
            }
        choice_close();
        fate_decide(f, f == 8 ? 3 : 1);
        journal_mine.done[fate_defs[f].echo >> 5] |= 1u << (fate_defs[f].echo & 31);
        hero.bag[0] = (Item){ 0 };
        for (int t = 0; t < 16; t++)
            fates_ui_update(&hero);
        assert(choice_shown());
        choice_draw();
        snprintf(name, sizeof(name), "dontes_%d_utana", f);
        sub(name);
        choice_close();
    }
    assert(all);
    fates_mine = 0;
    for (int f = 0; f < 6; f++)
    {
        fate_decide(f, f == 1 || f == 4 ? 2 : 1);
        if (f < 4)
            fate_settle(f);
    }
    journal_mine.done[99 >> 5] |= 1u << (99 & 31);
    for (int r = 0; r < SOUL_RUNES; r++)
        assert(narrow(soul_rune_text(r), 238));
    fates_ui_open();
    choice_draw();
    sub("donteseim");
    for (int k = 0; k < 9; k++)
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_draw();
    sub("donteseim_runak");
    choice_close();
    fates_mine = 0;
    for (int f = 0; f < FATES; f++)
        fate_decide(f, f < 3 ? 2 : 1);
    fates_ui_open();
    for (int k = 0; k < 4; k++)
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_draw();
    sub("donteseim_rejtett");
    choice_key(&hero, &(Input){ .pressed = KEY_B });
    choice_close();
    fates_ui_open(); // Az első választható sor a híred
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_draw();
    sub("hired");
    for (int k = 0; k < 8; k++)
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_draw();
    sub("hired_videkek");
    choice_close();
    for (int s = 0; s < SOULS; s++)
    {
        static const uint8_t picks[SOULS][3] = { { 1, 1, 1 }, { 2, 2, 2 }, { 0, 0, 3 } };
        fates_mine = 0;
        for (int f = 0; f < 3; f++)
            fate_decide(f, picks[s][f]);
        if (s == SOUL_TRICK)
            fate_decide(3, 2);
        assert(fates_soul() == s);
        for (int n = 0; n < 6; n++)
            for (int i = 0; i < 2; i++)
                all &= narrow(repute_gossip(n / 3, n)[i], 236);
    }
    assert(all);
    for (int f = 0; f < FAMILIES; f++)
        assert(narrow(boon_text(ITEM_FATE_HAND + f), 238));
    MafiaTies ties = ties_mine;
    ties_mine = (MafiaTies){ .trust = { 60, 10, 0 } };
    int garas = packet.rewards[0].garas;
    packet.rewards[0].garas = 900;
    for (int f = 0; f < 2; f++) // A Csel a Csendes Kéznek tetszik, az Olajos Kanálnak nem
    {
        mafia_ui_open(f, true);
        for (int k = 0; k < 4; k++)
            choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
        choice_draw();
        sub(f ? "csalad_nem_bir" : "csalad_befogad");
    }
    mafia_ui_open(FAMILY_HAND, true);
    while (choice_current() != 7) // ROW_OATH
        choice_key(&hero, &(Input){ .pressed = KEY_DOWN });
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    choice_draw();
    sub("csalad_esku");
    hero.bag[0] = (Item){ 0 };
    choice_key(&hero, &(Input){ .pressed = KEY_A });
    assert(repute_sworn() == FAMILY_HAND && hero.bag[0].base_id == ITEM_FATE_HAND && !choice_shown());
    mafia_ui_open(FAMILY_HAND, true);
    choice_draw();
    sub("csalad_utana");
    choice_close();
    ties_mine = ties;
    packet.rewards[0].garas = garas;
    hero.bag_size = sack;
    packet = before;
    fates_mine = old;
    journal_mine = log;
    hero.equipment[SLOT_WEAPON] = weapon;
    hero.bag[0] = first;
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

// A városi mester ablaka, és a hat kaszt a küldetéssor fegyverével.
static void callings(void)
{
    const Npc *hugo = npcs;
    while (hugo->trade != TRADE_ORDERS)
        hugo++;
    craft_mine = (Craft){ 0 };
    craft_choose(&craft_mine, PROF_COOK);
    packet.rewards[0].progress = (Progress){ CLASS_ROGUE, 41, 0 };
    town_open(hugo);
    town_panel(0);
    sub("megrendeles");
    town_close();
    hugo = town_find("Pofon Piusz");
    stand(hugo->x, hugo->z + 1);
    look_at(hero.x, hero.z, FX(4), FX(6));
    town_draw(hero.x, hero.z, 20);
    save("kaszt_mester");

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
    guide_touch(150, 145);
    lore_mine = 1 << REACT_SHATTER | 1 << REACT_STEAM | 1 << REACT_SHOCK;
    guide_touch(212, 67);
    guide_draw(&hero);
    sub("reakciotan");
    guide_touch(150, 145);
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
    gfx_set_view(0, 0, 16384);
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



// A felső képernyő feliratai: célpont, helynév, zsákmány.
static void hud(void)
{
    at(68, 48);
    look_at(hero.x, hero.z, FX(2), FX(5));
    hero.fighter.hp = 100;
    overlay_init();
    overlay_show(true);
    memset(packet.mobs, 0, sizeof(packet.mobs));
    packet.mobs[2] = (ArenaMob){ .hp = 137, .max_hp = 480, .x = hero.x >> 8, .y = (hero.z >> 8) - 30, .kind = MOB_WOLF, .level = 12 | MOB_ELITE,
                                 .state = MOB_ANGRY | MOB_POISONED | MOB_SLOWED | MOB_MARKED };
    packet.live.aura[1] = EL_WATER;
    target_update(&hero, &packet, 2);
    banner_show("Alsókorty", "A Nagyfüst fővárosa");
    feed_init();
    feed_from("Láda");
    feed_add("garas", 84, OVER_GOLD);
    feed_add("Kovácsolt páncéling", 1, OVER_RARITY + 2);
    feed_from("Dérfarkas");
    feed_add("Rézérc", 1, OVER_GREEN);
    feed_add("Rézérc", 2, OVER_GREEN);
    feed_update();
    overlay_flush();
    town_draw(hero.x, hero.z, 20);
    preview_overlay();
    save("felso_kiiras");
    packet.live.aura[1] = 0;
    memset(packet.mobs, 0, sizeof(packet.mobs));
    target_update(&hero, &packet, -1);
    overlay_show(false);
}

// Küldetések helyszínei úgy, ahogy játék közben látszanak: messziről, odaérve, vadászaton.
static void guide_picture(int16_t yaw, const char *file)
{
    for (int pass = 0; pass < 6; pass++)
    {
        preview_clear(512, 384, 0x9ab4d8);
        gfx_begin_frame();
        gfx_set_light(27, 27, 27);
        gfx_set_origin(hero.x, hero.y, hero.z);
        Camera camera = { .x = hero.x - fx_mul(sinLerp(yaw), FX(4)), .y = hero.y + FX(2.2), .z = hero.z - fx_mul(cosLerp(yaw), FX(4)), .yaw = yaw };
        gfx_set_view(camera.x, camera.z, yaw);
        camera_apply(&camera, hero.x + fx_mul(sinLerp(yaw), FX(1)), hero.y + FX(0.9), hero.z + fx_mul(cosLerp(yaw), FX(1)));
        world_draw(&camera);
        town_draw(hero.x, hero.z, 20);
        hero_draw(&hero, 20);
        quests_draw(&hero, 20);
        quest_guide_draw(&hero, 20);
        nameplate_draw(20, true);
        nameplate_upload();
    }
    preview_overlay();
    save(file);
    overlay_show(false);
}

static void guided(int id, int back, const char *file, int phase)
{
    int x, z;
    memset(&journal_mine, 0, sizeof(journal_mine));
    journal_mine.log[0] = (LogEntry){ .id = id };
    panel_track(0);
    quest_spot(quest_def(id), 0, &x, &z);
    if (!phase)
        for (int a = 0; a < 16; a++) // Szabad helyről nézzük
        {
            int tx = x + (sinLerp(a * 2048) * back >> 12), tz = z + (cosLerp(a * 2048) * back >> 12);
            if (world_ground(tx, tz) != GROUND_WATER && world_prop(tx, tz) == PROP_NONE)
            {
                stand(tx, tz);
                break;
            }
        }
    else
        stand(x, z + back);
    hero.x += FX(0.3);
    hero.y = world_height(hero.x, hero.z);
    hero.fighter.hp = 100;
    overlay_init();
    overlay_show(true);
    quest_guide_reset();
    for (int i = 0; i < 8; i++)
        quest_guide_update(&hero, false);
    overlay_flush();
    int32_t gx = x * FX_ONE + FX_ONE / 2, gz = z * FX_ONE + FX_ONE / 2;
    int16_t yaw = fx_heading(gx - hero.x, gz - hero.z);
    guide_picture(yaw, file);
}

// Követett küldetés a nyomon: x, z-ből indul, és ahead mezőt halad rajta.
static void guided_way(int id, int x, int z, int ahead, const char *file)
{
    int tx, tz;
    const TrailPoint *p;
    memset(&journal_mine, 0, sizeof(journal_mine));
    journal_mine.log[0] = (LogEntry){ .id = id };
    panel_track(0);
    stand(x, z);
    hero.fighter.hp = 100;
    trail_reset();
    for (int i = 0; i < 6000; i++)
    {
        if (!town_goal(0, hero.x >> 12, hero.z >> 12, &tx, &tz))
            return;
        route_update(hero.x >> 12, hero.z >> 12, tx, tz);
        trail_update(hero.x, hero.z, tx, tz);
        int count = trail_points(&p);
        if (i < 2000 || !count || ahead <= 0 || i % 8)
            continue;
        int32_t dx = p->x - hero.x, dz = p->z - hero.z, far = fx_length(dx, dz);
        if (far < 64)
            continue;
        hero.x += dx / 2 * 1 / (far / FX_ONE + 1);
        hero.z += dz / 2 * 1 / (far / FX_ONE + 1);
        ahead -= i % 16 == 0;
        while (world_stream(hero.x, hero.z, WORLD_ALL)) { }
    }
    hero.y = world_height(hero.x, hero.z);
    overlay_init();
    overlay_show(true);
    quest_guide_reset();
    for (int i = 0; i < 8; i++)
        quest_guide_update(&hero, false);
    overlay_flush();
    int32_t bx, bz;
    trail_bend(&bx, &bz);
    int count = trail_points(&p);
    printf("%s: %d pont, táv %d, kanyar %.1f %.1f, én %.1f %.1f\n", file, count, trail_far(), bx / 4096., bz / 4096., hero.x / 4096., hero.z / 4096.);
    if (count)
        guide_picture(fx_heading(p[0].x - hero.x, p[0].z - hero.z), file);
}

// Minden rév: a kikötő a hajóval.
static void harbours(void)
{
    char name[24];
    for (int i = 0, n = 0; i < gate_count; i++)
    {
        const Passage *g = &gates[i];
        if (g->kind != PASS_FERRY)
            continue;
        stand(g->x, g->z);
        while (world_stream(hero.x, hero.z, WORLD_ALL)) { }
        hero.y = world_height(hero.x, hero.z);
        look_from(FX(3), FX(13), FX(9));
        snprintf(name, sizeof(name), "rev_%02d", n++);
        save(name);
    }
}

static void guide_ways(void)
{
    route_init();
    footing_reset();
    guided_way(56, 825, 283, 0, "ut_1");
    guided_way(56, 825, 283, 14, "ut_2");
    guided_way(56, 825, 283, 45, "ut_3");
    guided_way(439, 3251, 477, 20, "ut_4");
    guided_way(303, 666, 1906, 0, "ut_5");
    guided_way(7, 606, 1030, 25, "ut_6");
    guided_way(231, 1822, 1662, 40, "ut_7");
    guided_way(270, 2889, 244, 20, "ut_8");
    memset(&journal_mine, 0, sizeof(journal_mine));
}

static void guide_views(void)
{
    guided(107, 2, "vezet_kad", 1);
    guided(128, 2, "vezet_szef", 1);
    guided(15, 6, "vezet_gong", 1);
    guided(27, 34, "vezet_messze", 0);
    guided(97, 5, "vezet_makk", 1);
    guided(60, 2, "vezet_jeg", 1);
    guided(317, 6, "vezet_szinpad", 1);
    guided(1, 4, "vezet_nyom", 1);
    memset(&journal_mine, 0, sizeof(journal_mine));
}

// A karakterkészítő felső képe: a három nép a saját kapuja előtt.
static void stage_views(void)
{
    static const char *const names[] = { "keszito_fent_szarvas", "keszito_fent_bozontos", "keszito_fent_nagyfulu" };
    int32_t x, z;
    for (int i = 0; i < BREED_COUNT; i++)
    {
        world_home(i, &x, &z);
        stand(x >> 12, z >> 12);
        look_at(hero.x, hero.z, FX(1.05), FX(2.15));
        KoboldLook look = look_folk(i, i, i * 2, i);
        kobold_draw(&look, (Item[SLOT_COUNT]){ [SLOT_WEAPON] = { .base_id = ITEM_AXE } }, &(KoboldPose){ 0 }, hero.x, world_height(hero.x, hero.z), hero.z, 0, 0);
        save(names[i]);
    }
}

// Egy vidék megbízója, a hirdetőtábla és a tele napló.
static void quests_shown(void)
{
    sing_update(&packet.boss, false);
    static Hero heroes[NET_MAX_PLAYERS];
    packet.rewards[0].progress = (Progress){ CLASS_ROGUE, 5, 0 };
    packet.rewards[0].hp = packet.rewards[0].max_hp = 200;
    journal_mine = (Journal){ 0 };
    at(68, 48);
    hero.bag_size = 20;
    heroes[0] = hero;
    bool board = false, folk = false;
    for (int i = 0; i < town_count && !(board && folk); i++)
    {
        bool *done = npcs[i].trade == TRADE_BOARD ? &board : &folk;
        if (*done || !town_task(&npcs[i]))
            continue;
        *done = true;
        town_open(&npcs[i]);
        town_panel(0);
        sub(done == &board ? "kuldetes_tabla" : "kuldetes_ablak");
        town_close();
    }
    for (int i = 0, n = 0; i < quest_count && n < 9; i++)
        n += journal_take(&journal_mine, quest_at(i)->id, 5) >= 0;
    panel_changed();
    panel_draw(heroes, 1, 0, 0);
    sub("kuldetes_korong");
    journal_mine = (Journal){ 0 };
}

// Futás és fordulás közben a kerek térkép rétege végig ugyanaz, mint ha frissen készülne.
static void turning_map(void)
{
    static Hero heroes[NET_MAX_PLAYERS];
    static uint8_t seen[104][104];
    at(68, 60);
    hero.bag_size = 20;
    heroes[0] = hero;
    panel_changed();
    int32_t from_x = hero.x, from_z = hero.z;
    int wrong = 0;
    for (int i = 1; i <= 600; i++)
    {
        heroes[0].x = from_x + (i < 400 ? i : 800 - i) * 420;
        heroes[0].z = from_z - i * 260;
        panel_draw(heroes, 1, 0, i * 300);
        minimap_commit();
        map_pins_commit();
        if (i % 50)
            continue;
        if (i == 300)
        {
            panel_draw(heroes, 1, 0, i * 300);
            sub("terkep_fordul");
        }
        // A láthatótól pár képponttal beljebb: a jelek a kerekítés miatt lehetnek a szélén
        int px = heroes[0].x >> 10, pz = heroes[0].z >> 10;
        const uint8_t *sheet = (const uint8_t *)preview_sheet;
        for (int y = -51; y <= 51; y++)
            for (int x = -51; x <= 51; x++)
                seen[y + 51][x + 51] = sheet[((pz + y) & 255) * 256 + ((px + x) & 255)];
        bool built = chart_plan_here(heroes[0].x >> 12, heroes[0].z >> 12);
        minimap_look(heroes[0].x + FX(100), heroes[0].z, 0, built); // Messzire és vissza: teljesen új
        minimap_look(heroes[0].x, heroes[0].z, 0, built);
        for (int y = -51; y <= 51; y++)
            for (int x = -51; x <= 51; x++)
                wrong += on_map(x, y) && seen[y + 51][x + 51] != sheet[((pz + y) & 255) * 256 + ((px + x) & 255)];
    }
    printf("Kerek térkép futás közben: %d eltérő képpont\n", wrong);
    assert(!wrong);
}

// Az alsó képernyő: Napló, a kasztküldetés lapja, Menü, térképtok, rajz a térképen.
static void panels(void)
{
    static Hero heroes[NET_MAX_PLAYERS];
    at(68, 48);
    packet.rewards[0].progress = (Progress){ CLASS_ROGUE, 26, 0 };
    packet.rewards[0].hp = packet.rewards[0].max_hp = 500;
    craft_mine.prof = PROF_SMITH;
    hero.bag_size = 20;
    heroes[0] = hero;
    panel_changed();
    panel_draw(heroes, 1, 0, 0);
    sub("panel_jatek");
    for (int i = 0; i < TIP_COUNT; i++) // Egyik tanács se lógjon ki a szalagból
    {
        assert(ui_text_width(tips_text(i)) <= 136);
        panel_notice(tips_text(i));
        panel_changed();
        panel_draw(heroes, 1, 0, 0);
    }
    sub("tanacs");
    for (int i = 0; i < 120; i++)
        panel_draw(heroes, 1, 0, 0);
    touch(110, 170);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo");
    touch(100, 30);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo_kaszt");
    // A vidékek lapja: két kész vidék, egy viselt cím, napi küldetések.
    Journal was = journal_mine;
    Progress before = packet.rewards[0].progress;
    packet.rewards[0].progress.level = 50;
    for (int i = 0; i < quest_count; i++)
        if (quest_region(quest_at(i)->id) < 2 || (quest_region(quest_at(i)->id) < REALMS && i % 3))
            journal_mine.done[quest_at(i)->id >> 5] |= 1u << (quest_at(i)->id & 31);
    renown_mine.title = 1;
    renown_count(&journal_mine, 50, BREED_EARED, 7);
    touch(40, 130);
    touch(100, 45);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo_videkek");
    touch(40, 130);
    const Quest *again = quest_def(renown_today(REGIO_GREEN));
    town_open(town_find(again->giver));
    for (int page = 0; page < 9 && (town_panel(0), !journal_daily(&journal_mine, again->id)); page++)
        town_skip();
    town_panel(0);
    sub("napi_ablak");
    town_close();
    // Tele napló: a gomb szürke, és kiírja, mi a baj.
    journal_mine = (Journal){ 0 };
    packet.rewards[0].progress.level = 9;
    for (int i = 0, n = 0; i < quest_count && n < LOG_ROOM; i++)
        if (strcmp(quest_at(i)->giver, "Dagadt Dömötör") && journal_offered(&journal_mine, quest_at(i)->id, 9))
            journal_take(&journal_mine, quest_at(i)->id, 9), n++;
    // Teli napló: leadható elöl, aztán ami közel van.
    journal_mine.log[3].count = journal_at(&journal_mine, 3)->count;
    journal_mine.log[7].count = journal_at(&journal_mine, 7)->count;
    panel_close();
    touch(120, 170);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo_sorok");
    touch(100, 60);
    panel_draw(heroes, 1, 0, 0);
    sub("naplo_kuldetes");
    panel_close();
    chart_show(&hero);
    chart_touch(&hero, 225, 8);
    chart_draw(heroes, 1, 0, panel_tracked());
    sub("terkep_kuldetesek");
    chart_close();
    town_open(town_find("Dagadt Dömötör"));
    while (town_skip()) { }
    town_panel(0);
    sub("tele_naplo");
    town_close();
    journal_mine = was;
    renown_mine = (Renown){ 0 };
    renown_count(&journal_mine, 26, BREED_EARED, 7);
    packet.rewards[0].progress = before;
    touch(110, 170);
    touch(210, 170);
    panel_draw(heroes, 1, 0, 0);
    sub("menu");
    touch(110,110); panel_draw(heroes,1,0,0); sub("beallitas");
    touch(235,34);
    assert(prefs_pace()==100);
    touch(112,34);
    assert(prefs_pace()==92);
    touch(220,10); panel_draw(heroes,1,0,0); sub("gombok");
    for (int i=0; i<4; i++) touch(235,34);
    assert(prefs_place(0)==PUT_POTION);
    touch(112,122);
    assert(prefs_place(4)==PUT_SKILL+3);
    touch(210,170);
    touch(18,18);
    assert(panel_quick(false));
    panel_draw(heroes,1,0,0);
    sub("gombcsere");
    prefs_put(0,PUT_DEFAULT);
    prefs_put(4,PUT_DEFAULT);
    touch(210,170);
    touch(160, 10);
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
    route_init();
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
    TAP(68, 58);
    SHOT("terkep_kartya");
    TAP(60, 120);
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
    for (int i = 0; i < 3000; i++)
        panel_drag(&(Input){ 0 }); // Kiélesedik
    SHOT("terkep_vilag_2");
    TAP(60, 100);
    SHOT("terkep_cel");
    TAP(143, 24 + 4 * 18 + 8);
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

// Repülés: egymás utáni képkockák emelkedve, fordulva. A kamera a játéké.
// Minden tárgy látható kiterjedése a kobold magasságában, és hogy hol állítja meg.
extern bool preview_measure;
extern double preview_reach[4];
static void solids(void)
{
    static const char *const names[] = { "NONE", "TREE", "MUSHROOM", "BIG_MUSHROOM", "ROCK", "HOUSE", "TENT", "CAMPFIRE", "DUMMY", "MINE", "BEACON", "TABLE", "SHELF", "HALL", "BOAT", "TOWER", "WALL", "LAMP", "STALL", "WELL", "PILLAR", "BOARD", "BARREL", "CROP", "FENCE", "GRAVE", "CRYSTAL", "PRIVY", "PIANO", "SOLID", "CATHEDRAL", "ARCH", "STATUE", "FOUNTAIN", "TALL_HOUSE", "BARREL_HOUSE", "BOOT_HOUSE", "AQUEDUCT", "SHIP", "WINDMILL", "CRANE", "DEAD_TREE", "EYE_FLOWER", "RIBS", "SPIRE", "VENT", "LAVAFALL", "BUTT", "DRIFT", "SMOKE_GATE", "EMBER_GATE", "BAR", "BOOKS", "HEARTH", "CHANDELIER", "ALTAR", "PEW", "COLUMN", "ROULETTE", "SLOTS", "CURTAIN", "STOOL", "PLANT", "ANVIL", "TELESCOPE", "CART", "BED", "RUG", "TUB", "CAVE_WALL", "PALM", "CACTUS", "GOLD_TREE", "GIANT_TREE", "PYRAMID", "GLOW_SHROOM", "STALAGMITE", "CAVE_MOUTH", "TEMPLE", "PALACE", "MUD_HOUSE", "MENHIR", "COLOSSUS", "TRAP_FLOWER", "CHEST", "CORAL", "KELP", "ELDER_TREE", "PINE", "BIRCH", "MANGROVE", "BOULDER", "CRAG", "BUSH", "FERN", "LOG", "STUMP", "FLOWERS", "REEDS", "PEBBLES", "THORNS", "ICICLES", "WATERFALL", "ROCK_ARCH", "SIGNPOST" };
    int x = 700, z = 700;
    while (world_ground(x, z) == GROUND_WATER || indoor(z))
        x++;
    int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2;
    gfx_set_origin(px, world_height(px, pz), pz);
    glMatrixMode(GL_MODELVIEW);
    for (int prop = 1; prop < PROP_COUNT; prop++)
    {
        glLoadIdentity();
        memset(preview_reach, 0, sizeof(preview_reach));
        preview_measure = true;
        world_draw_prop(prop, x, z);
        preview_measure = false;
        int32_t rx, rz;
        world_prop_solid(prop, z, &rx, &rz);
        printf("%-14s látszik x %.2f/%.2f z %.2f/%.2f   megállít %.2f %.2f\n", names[prop], preview_reach[0] * 2, preview_reach[1] * 2,
               preview_reach[2] * 2, preview_reach[3] * 2, rx / 4096.0, rz / 4096.0);
    }
}

// Minden világtárgy egyenként, akkora távolságból, hogy kitöltse a képet.
static void portraits(void)
{
    int x = 700, z = 700;
    while (world_ground(x, z) == GROUND_WATER || indoor(z))
        x++;
    int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2, y = world_height(px, pz);
    for (int prop = 1; prop < PROP_COUNT; prop++)
    {
        glLoadIdentity();
        gfx_set_origin(px, y, pz);
        memset(preview_reach, 0, sizeof(preview_reach));
        preview_measure = true;
        world_draw_prop(prop, x, z);
        preview_measure = false;
        float wide = 0;
        for (int i = 0; i < 4; i++)
            wide = wide < fabsf(preview_reach[i]) ? fabsf(preview_reach[i]) : wide;
        int32_t high = FX_ONE * world_prop_height(prop, z) / 16, back = (int32_t)(wide * 2 * 4096) * 2 + high * 2 + FX(1);
        preview_clear(256, 192, 0x4c5a6c);
        gfx_begin_frame();
        gfx_set_light(29, 29, 29);
        gfx_set_origin(px, y, pz);
        Camera camera = { .x = px + back / 2, .y = y + back * 6 / 10, .z = pz + back * 9 / 10, .yaw = 16384 };
        gfx_set_view(camera.x, camera.z, fx_heading(px - camera.x, pz - camera.z));
        camera_apply(&camera, px, y + high, pz);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3));
        world_draw_prop(prop, x, z);
        char name[32];
        snprintf(name, sizeof(name), "targy_%03d", prop);
        save(name);
    }
}

static void flights(void)
{
    static Hero h;
    int x, z;
    land_from_plan(68, 60, &x, &z);
    h = (Hero){ .x = x * FX_ONE, .z = z * FX_ONE };
    world_stream(h.x, h.z, 200);
    h.y = world_height(h.x, h.z);
    h.look = look_folk(1, 2, 3, 1);
    ride_mount(&h, 6);
    Camera camera;
    camera_init(&camera, h.x, h.y, h.z, 0);
    int32_t before = h.y, worst = 0;
    int most = 0;
    for (int f = 0; f < 900; f++)
    {
        ride_update(&h, &(Input){ .held = KEY_UP | (f < 420 ? KEY_B : 0), .pressed = f == 5 ? KEY_B : 0 }, &camera);
        world_stream(h.x, h.z, 1);
        camera.aloft = h.aloft;
        camera_update(&camera, h.x, h.y, h.z, f % 300 > 220);
        if (abs(h.y - before) > worst)
            worst = abs(h.y - before);
        before = h.y;
        preview_clear(512, 384, 0x9ab4d8);
        gfx_begin_frame();
        gfx_set_light(29, 29, 29);
        gfx_set_origin(h.x, h.y, h.z);
        camera_apply(&camera, h.x, h.y, h.z);
        world_draw(&camera);
        hero_draw(&h, f);
        world_draw_water(&camera, f);
        most = gfx_count > most ? gfx_count : most;
        gfx_end_frame();
        if (f == 60 || f == 150 || f == 300 || (f >= 600 && f < 604) || f == 800)
        {
            char name[32];
            snprintf(name, sizeof(name), "repules_%03d", f);
            save(name);
            printf("%s: magasság %d, lapok %d\n", name, (int)(h.y - world_rough(h.x, h.z)) >> 12, gfx_count);
        }
    }
    printf("Repülés: legnagyobb függőleges lépés %d, legtöbb lap %d\n", (int)worst, most);
}

// A képességfa: a lap és a teljes magyarázatok. A hosszukat mindegyiknél megméri.
static void lessons(void)
{
    static HostPacket packet;
    NetReward *r = &packet.rewards[0];
    r->progress = (Progress){ .class_id = CLASS_WARRIOR, .level = 30 };
    r->max_mana = 120;
    int longest = 0;
    for (int cls = CLASS_WARRIOR; cls <= CLASS_WARDEN; cls++)
        for (int node = 0; node < TREE_NODES; node++)
        {
            char text[LESSON_SIZE], name[32];
            const SkillDef *k = tree_skill(cls, node);
            const Talent *t = talent_at(cls, node);
            if (k)
                skill_lesson(k, 3, 200, text, sizeof(text));
            else
                snprintf(text, sizeof(text), "%s", talent_lesson(t));
            int width = ui_text_width(text), room = k ? 236 * 5 - 60 : 236 * 2 - 30;
            if (width > longest)
                longest = width;
            if (width > room)
                printf("HOSSZÚ %s: %d\n", k ? k->name : t->name, width);
            if (cls != CLASS_WARRIOR || node % TREE_SPOTS > SPOT_P2)
                continue;
            r->progress.class_id = cls;
            tree_panel_touch(r, 20 + 46 * (node / TREE_SPOTS), 28); // Ág
            static const uint8_t spots[][2] = { [SPOT_S1] = { 1, 0 }, [SPOT_S2] = { 1, 1 }, [SPOT_S3] = { 1, 2 },
                                                [SPOT_P1] = { 0, 0 }, [SPOT_P2] = { 2, 0 } };
            tree_panel_touch(r, 20 + 46 * spots[node % TREE_SPOTS][0], 45 + 23 * spots[node % TREE_SPOTS][1]);
            ui_fill(0, 0, 256, 192, SLATE);
            tree_panel_draw(r, false);
            snprintf(name, sizeof(name), "fa_%02d_a", node);
            sub(name);
            tree_panel_touch(r, 200, 60);
            ui_fill(0, 0, 256, 192, SLATE);
            tree_panel_draw(r, false);
            snprintf(name, sizeof(name), "fa_%02d_b", node);
            sub(name);
            tree_panel_touch(r, 200, 60);
        }
    printf("leghosszabb magyarázat: %d képpont\n", longest);
}

// Minden új faj egymás mellett: nyugodtan és ütés előtt.
static void species(void)
{
    int first = atoi(getenv("CSAK_FAJOK"));
    at(68, 60);
    for (int page = 0; page < 6; page++)
    {
        look_at(hero.x, hero.z, FX(3.2), FX(6.5));
        for (int i = 0; i < 6; i++)
        {
            int kind = first + page * 6 + i;
            int32_t x = hero.x + (i % 3 - 1) * FX(2.6), z = hero.z + (i / 3 ? FX(1.6) : -FX(1.8));
            if (content_mob(kind))
                creature_still(kind, false, x, z, 0, 40 + page * 13);
        }
        char name[32];
        snprintf(name, sizeof(name), "faj_%d", page);
        save(name);
    }
}

// Véletlen helyek a világból, hogy szemmel is kiderüljön, ami furcsa.
static void random_places(void)
{
    int first = atoi(getenv("CSAK_HELYEK"));
    for (int k = first, n = 0; n < 24; k++)
    {
        unsigned r = k * 2654435761u;
        int x = 40 + (r >> 4) % (REGION_WIDTH - 80), z = 40 + (r >> 17) * 7919u % (OUTDOOR_DEPTH - 80);
        if (world_ground(x, z) == GROUND_WATER || !region_name(habitat(x, z)))
            continue;
        stand(x, z);
        look_at(hero.x, hero.z, FX(6), FX(11));
        town_draw(hero.x, hero.z, 20);
        Camera camera = { .x = hero.x, .y = world_height(hero.x, hero.z) + FX(6), .z = hero.z + FX(11), .yaw = 16384 };
        world_draw_water(&camera, 20);
        char name[32];
        snprintf(name, sizeof(name), "hely_%02d", n++);
        save(name);
        printf("%s (%d,%d) %s, %s\n", name, x, z, world_place_name(x, z), region_name(habitat(x, z)));
    }
}

// Minden híd ferdén, és a két végéről nézve.
static void bridge_places(void)
{
    for (int i = 0; i < bridges_count(); i++)
        for (int k = 0; k < 3; k++)
        {
            const BridgeSpan *s = bridges_span(i);
            int32_t along = k == 1 ? FX(-1) : k == 2 ? s->length + FX(1) : s->length / 2, way = k == 2 ? 1 : -1;
            int32_t x = s->x + fx_mul(along, s->ux), z = s->z + fx_mul(along, s->uz);
            stand(x >> 12, z >> 12);
            hero.x = x;
            hero.z = z;
            hero.y = world_height(x, z);
            int32_t dx = k ? way * fx_mul(FX(8), s->ux) : FX(7), dz = k ? way * fx_mul(FX(8), s->uz) : FX(12);
            look_from(dx, dz, k ? FX(4) : FX(8));
            char name[32];
            snprintf(name, sizeof(name), "hid_%02d_%d", i, k);
            save(name);
        }
}

// Kihez nem lehet rendesen odaállni: falban, bokorban vagy meredeken áll.
static void cramped_folk(void)
{
    for (int i = 0; i < town_count; i++)
    {
        const Npc *n = &npcs[i];
        stand(n->x, n->z + 2);
        int32_t x = n->x * FX_ONE + FX(0.5), z = n->z * FX_ONE + FX(0.5);
        int room = 0;
        for (int k = 0; k < 49; k++)
            room += world_free(x + (k % 7 - 3) * FX(0.5), z + (k / 7 - 3) * FX(0.5), FX(0.25));
        if (room >= 24)
            continue;
        look_at(x, z, FX(4), FX(7));
        town_draw(hero.x, hero.z, 20);
        char name[32];
        snprintf(name, sizeof(name), "lako_%03d", i);
        save(name);
        printf("%s %s (%d,%d) hely %d/49, tárgy %d\n", name, n->name, n->x, n->z, room, world_prop(n->x, n->z));
    }
}

// Zsebváros, a banda, az üzlet és a fogadói megbízások.
static void families(void)
{
    at(91, 126);
    look_at(hero.x, hero.z, FX(7), FX(12));
    town_draw(hero.x, hero.z, 20);
    save("maffia_varos");
    static const uint8_t bosses[5][2] = { { 86, 117 }, { 84, 130 }, { 97, 117 }, { 97, 130 }, { 90, 121 } };
    for (int i = 0; i < 5; i++)
    {
        char name[32];
        at(bosses[i][0], bosses[i][1]);
        hero.z += FX(1);
        look_at(hero.x, hero.z, FX(2.4), FX(3.4));
        town_draw(hero.x, hero.z, 20);
        snprintf(name, sizeof(name), "maffia_lako_%d", i);
        save(name);
    }
    at(86, 117);
    packet.rewards[0].garas = 900;
    ties_mine = (MafiaTies){ .trust = { 32, -48, 61 }, .guard = 14, .guard_of = FAMILY_SOCK };
    errand_mine = (Errand){ 0 };
    for (int f = 0; f < FAMILIES; f++)
    {
        char name[32];
        mafia_ui_open(f, true);
        choice_draw();
        snprintf(name, sizeof(name), "maffia_ablak_%d", f);
        sub(name);
    }
    Rng rng;
    rng_init(&rng, 8);
    const int at_x = hero.x >> 12, at_z = hero.z >> 12;
    jobs_ui_offer(&hero);
    choice_draw();
    sub("megbizas_ajanlat");
    errand_roll(&rng, at_x, at_z, 20, &errand_mine);
    job_roll(&rng, JOB_CARRY, at_x, at_z, 20, &ties_mine.job);
    jobs_ui_open();
    choice_draw();
    sub("megbizas_munkaim");
    mafia_ui_open(FAMILY_HAND, false);
    choice_draw();
    sub("maffia_ablak_munka");
    choice_close();
    // A bandák a világtérképen, és a felirat, ha mellettük állunk.
    for (int g = 0; g < GANGS; g++)
    {
        packet.live.mafia = (MafiaView){ .show = g, .at = mafia_route(g)->length / 2 };
        mafia_ui_update(&packet, 0);
    }
    panel_world();
    panel_draw(&hero, 1, 0, 0);
    sub("maffia_terkep");
    panel_world();
    town_open(town_near(hero.x >> 12, hero.z >> 12) ? town_near(hero.x >> 12, hero.z >> 12) : &npcs[0]);
    town_panel(0);
    sub("maffia_beszed");
    town_close();
}

// A Főtér a történet végén: ég a Lángoszlop.
// Vándorló kalandorok: mind a tizenhat, harc, tűz, kidőlve, és az ablakaik.
static void rovers(void)
{
    RoverView *r = packet.live.rovers;
    packet.rewards[0].hp = packet.rewards[0].max_hp = 100;
    char name[32];
    // Minden sor kifér-e.
    for (int who = 0; who < ROVERS; who++)
        for (int tone = 0; tone < TONES; tone++)
            for (int k = 0; k < 2; k++)
                if (ui_text_width(rover_greets(who, tone)->line[k]) > 234)
                    printf("HOSSZU %d: %s\n", ui_text_width(rover_greets(who, tone)->line[k]), rover_greets(who, tone)->line[k]);
    for (int d = DEED_AIDED; d < DEEDS; d++)
        for (int k = 0; k < 4; k++)
            if (ui_text_width(rover_recalls(d, k / 2)->line[k & 1]) > 234)
                printf("HOSSZU: %s\n", rover_recalls(d, k / 2)->line[k & 1]);
    for (int a = ROVE_FIGHT; a < ROVE_ACTS; a++)
        for (int n = 0; n < 3; n++)
            if (ui_text_width(rover_busy(a, n)) > 124)
                printf("HOSSZU TABLA: %s\n", rover_busy(a, n));
    for (int n = 0; n < ROVER_NEWS; n++)
        if (ui_text_width(rover_news(n)->line[0]) > 150 || ui_text_width(rover_news(n)->line[1]) > 234)
            printf("HOSSZU HIR: %s\n", rover_news(n)->line[0]);
    stand(hero.x >> 12, hero.z >> 12);
    int32_t x = hero.x, z = hero.z;
    static const uint8_t acts[8] = { ROVE_REST, ROVE_SMOKE, ROVE_WALK, ROVE_DOWN, ROVE_FIGHT, ROVE_GATHER, ROVE_REST, ROVE_SMOKE };
    for (int k = 0; k < 8; k++)
    {
        for (int s = 0; s < 2; s++)
            r[s] = (RoverView){ .x = (x >> 8) + (s ? 18 : -18), .y = (z >> 8) - 20, .who = k * 2 + s + 1, .act = acts[(k + s * 3) % 8],
                                .hp = 9, .level = 4 + k * 6, .serial = 10 + k * 2 + s };
        if (r[0].act == ROVE_FIGHT || r[1].act == ROVE_FIGHT)
            packet.mobs[3] = (ArenaMob){ .kind = MOB_WOLF, .hp = 30, .max_hp = 60, .level = 9, .x = (x >> 8), .y = (z >> 8) - 40 };
        for (int s = 0; s < 2; s++)
            r[s].foe = r[s].act == ROVE_FIGHT ? 4 : 0;
        for (int t = 0; t < 130; t++)
        {
            if (t == 122)
                for (int s = 0; s < 2; s++)
                    r[s].blow += r[s].foe ? 4 : 0;
            creature_update(&packet);
            rovers_ui_update(&packet, &hero, 0);
        }
        look_from(0, FX(3.2), FX(1.6));
        rovers_ui_draw(&hero, 130 + k * 40);
        snprintf(name, sizeof(name), "kalandor_%d", k);
        save(name);
        packet.mobs[3].hp = 0;
    }
    // Beszélgetés: idegen, elterült, haver, tolvaj.
    static const struct { uint8_t who, act; RoverTie tie; } talks[] = {
        { 0, ROVE_SMOKE, { 0, 0, 0, 0 } }, { 9, ROVE_DOWN, { 0, 0, 0, 0 } }, { 5, ROVE_REST, { 45, 6, DEED_SMOKED, 9 } },
        { 4, ROVE_REST, { -8, 2, DEED_STOLEN, 9 } }, { 10, ROVE_REST, { 14, 2, DEED_LENT, 9 } }, { 6, ROVE_SMOKE, { -60, 4, DEED_LOOTED, 9 } },
    };
    for (unsigned k = 0; k < sizeof(talks) / sizeof(talks[0]); k++)
    {
        r[1] = (RoverView){ 0 };
        r[0] = (RoverView){ .x = x >> 8, .y = (z >> 8) - 20, .who = talks[k].who + 1, .act = talks[k].act, .hp = 9, .level = 9, .serial = 60 + k };
        rovers_mine.tie[talks[k].who] = talks[k].tie;
        rovers_ui_update(&packet, &hero, 0);
        rovers_ui_talk(&hero);
        choice_draw();
        snprintf(name, sizeof(name), "kalandor_beszed_%d", k);
        sub(name);
        choice_close();
    }
    rovers_ui_book();
    choice_draw();
    sub("kalandor_ismerosok");
    choice_close();
    memset(r, 0, sizeof(packet.live.rovers));
    rovers_ui_update(&packet, &hero, 0);
    memset(&rovers_mine, 0, sizeof(rovers_mine));
}

static void pillar(void)
{
    packet.players[0].id = 1;
    at(70, 43); // Az oszlop mellett
    for (int f = 0; f < 200; f++)
        effects_update(hero.x, hero.z, f);
    look_at(hero.x, hero.z, FX(7), FX(13));
    effects_draw();
    save("langoszlop");
}

// A dungeonök: bejárat, csapdák, kapuk, repedt falak, ládák, bossok, és a térképük.
static void delves(void)
{
    int first = atoi(getenv("CSAK_DUNGEON")), last = first < 0 ? HALL_COUNT : first + 1;
    char name[48];
    for (int hall = first < 0 ? 0 : first; hall < last; hall++)
    {
        const DelveRoom *r;
        DelveView *d = &packet.live.delve;
        packet.players[0].id = 1;
        for (int i = 0; (r = delve_room(hall, i)); i++)
        {
            int x, z, mini = delve_mini(hall, i);
            *d = (DelveView){ .hall = hall + 1, .seen = (2 << i) - 1 };
            delve_open(hall, 0);
            delve_know(d->seen, 0);
            delve_center(hall, i, &x, &z);
            bool lord = mini >= 0 || r->kind == DELVE_MAIN;
            if (lord)
            {
                d->room = d->boss = i + 1;
                packet.mobs[0] = (ArenaMob){ .x = x * 16, .y = z * 16 - 40, .hp = 500, .max_hp = 900, .kind = mini >= 0 ? mini_boss(hall, mini) : hall_boss(hall), .state = MOB_ANGRY };
                z += 3;
            }
            else
                packet.mobs[0].hp = 0;
            packet.sequence = 60 + i * 9;
            stand(x, z);
            for (int f = 0; f < 6; f++)
                creature_update(&packet);
            look_at(hero.x, hero.z, FX(5), FX(9));
            Camera camera = { .x = hero.x, .y = world_height(hero.x, hero.z) + FX(5), .z = hero.z + FX(9), .yaw = 16384 };
            glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(1) | POLY_FOG);
            if (lord)
                creature_draw(&packet, 0, &camera, false, 40);
            doors_draw(hero.x, hero.z, 40);
            hall_draw(&packet, 40);
            delve_draw(&packet, hero.x, hero.z, 40);
            snprintf(name, sizeof(name), "dungeon_%02d_%02d_%d", hall, i, r->kind);
            save(name);
            if (r->key) // A kapuja, a terem felől nézve
            {
                bool across;
                delve_gate(hall, i, &x, &z, &across);
                stand(x, z);
                look_from(across ? FX(1) : FX(8), across ? FX(8) : FX(1), FX(4));
                delve_draw(&packet, hero.x, hero.z, 40);
                overlay_init();
                overlay_show(true);
                d->boss = packet.mobs[0].hp = 0;
                delve_ui_update(&hero, &packet); // Fent és lent is kiírja, mi nyitja
                overlay_flush();
                preview_overlay();
                snprintf(name, sizeof(name), "dungeon_%02d_%02d_kapu", hall, i);
                save(name);
                overlay_show(false);
                packet.mobs[0].hp = 0;
                panel_changed();
                panel_draw(&hero, 1, 0, 0);
                snprintf(name, sizeof(name), "dungeon_%02d_%02d_felirat", hall, i);
                sub(name);
            }
        }
        packet.mobs[0].hp = 0;
        int fairy_x, fairy_z;
        delve_know(0xfff, 0xfff); // A kivezető tündér a főboss termében
        delve_fairy(hall, &fairy_x, &fairy_z);
        *d = (DelveView){ .hall = hall + 1, .seen = 0xfff, .done = 0xfff };
        d->state[hall] = DELVE_WON;
        stand(fairy_x, fairy_z + 1);
        look_at(hero.x, hero.z, FX(2), FX(4));
        delve_draw(&packet, hero.x, hero.z, 40);
        snprintf(name, sizeof(name), "dungeon_%02d_tunder", hall);
        save(name);
        d->seen = 0x7f;
        d->done = 6;
        delve_know(d->seen, d->done);
        stand(hall * HALL_PITCH + delve_room(hall, 3)->x + 3, HALL_TOP + delve_room(hall, 3)->z + 3);
        chart_forget();
        chart_show(&hero);
        chart_draw(&hero, 1, 0, -1);
        snprintf(name, sizeof(name), "dungeon_%02d_terkep", hall);
        sub(name);
        chart_close();
        for (int k = 0; k < 3; k++) // A kapuja: új, félbehagyott és kész menettel
        {
            d->state[hall] = k == 0 ? 0 : DELVE_BEGUN | (k == 2 ? DELVE_WON | delve_minis(hall) : 1);
            hall_gate_open(&gates[HALL_GATE + 2 * hall]);
            hall_gate_draw();
            snprintf(name, sizeof(name), "dungeon_%02d_ajto_%d", hall, k);
            sub(name);
            hall_gate_close();
        }
    }
    *(&packet.live.delve) = (DelveView){ 0 };
}

// A műhely: az építés lapja más-más tárggyal és anyaggal, meg ahogy a kész darab kézben mutat.
static void workshop(void)
{
    static Hero heroes[NET_MAX_PLAYERS];
    static const struct { uint8_t prof, recipe; } works[] = {
        { PROF_SMITH, 0 }, { PROF_SMITH, 11 }, { PROF_TAILOR, 7 }, { PROF_RUNECARVER, 6 }, { PROF_JEWELER, 1 }, { PROF_TINKER, 9 } };
    char name[32];
    at(68, 48);
    packet.rewards[0].progress = hero.progress = (Progress){ CLASS_WARRIOR, 40, 0 };
    packet.rewards[0].hp = packet.rewards[0].max_hp = 500;
    for (unsigned w = 0; w < sizeof(works) / sizeof(works[0]); w++)
    {
        craft_mine = (Craft){ .prof = works[w].prof, .rank = 3, .skill = w ? 260 : 70, .known = 0xffff };
        for (int id = 1; id < MAT_END; id++)
            craft_mine.mats[id] = w ? 12 : id % 5;
        heroes[0] = hero;
        panel_craft(PAGE_RECIPES);
        #define PAGE_SHOT(...) (snprintf(name, sizeof(name), __VA_ARGS__), panel_changed(), panel_draw(heroes, 1, 0, 0), sub(name))
        PAGE_SHOT("muhely_lista_%d", w);
        for (int k = 0; k < works[w].recipe / 6; k++)
            craft_panel_touch(&hero, 240, 120);
        craft_panel_touch(&hero, 60, 45 + works[w].recipe % 6 * 19);
        PAGE_SHOT("muhely_nyers_%d", w);
        craft_panel_touch(&hero, 50 + 18 * 3 + 5, 90);
        craft_panel_touch(&hero, 50 + 18 * (9 - w) + 5, 108);
        if (w)
            craft_panel_touch(&hero, 238, 50);
        PAGE_SHOT("muhely_epites_%d", w);
        craft_panel_touch(&hero, 50 + 18 * (9 - w) + 5, 108);
        PAGE_SHOT("muhely_disz_%d", w);
        trades_mine.lords = 0x5ff;
        craft_panel_touch(&hero, 20, 104);
        craft_panel_touch(&hero, 50 + 16 * w + 5, 104);
        PAGE_SHOT("muhely_boss_%d", w);
    }
    static const struct { uint8_t prof, recipe, spice; } brews[] = { { PROF_ALCHEMIST, 0, 5 }, { PROF_COOK, 1, 8 }, { PROF_TINKER, 0, 2 }, { PROF_ALCHEMIST, 5, 4 } };
    for (unsigned w = 0; w < sizeof(brews) / sizeof(brews[0]); w++)
    {
        craft_mine.prof = brews[w].prof;
        panel_craft(PAGE_RECIPES);
        craft_panel_touch(&hero, 60, 45 + brews[w].recipe * 19);
        craft_panel_touch(&hero, 58 + 20 * brews[w].spice + 5, 115);
        PAGE_SHOT("muhely_adalek_%d", w);
    }
    craft_mine = (Craft){ .prof = PROF_SMITH, .rank = 3, .skill = 260, .known = 0xffff };
    trades_side(&trades_mine, &craft_mine, PROF_RUNECARVER);
    trades_mine.side_skill = 74;
    panel_craft(PAGE_ARTS);
    PAGE_SHOT("muhely_szak_%d", 0);
    for (int k = 0; k < 7; k++)
        craft_panel_touch(&hero, 235, 80 + k / 4 * 22);
    PAGE_SHOT("muhely_szak_%d", 1);
    craft_panel_touch(&hero, 180, 50);
    PAGE_SHOT("muhely_szak_%d", 2);
    Rng luck;
    rng_init(&luck, 5);
    for (int k = 0; k < 12; k++)
        item_make(&luck, content_items[k * 7].id, k % 5, 20, &hero.bag[k]);
    hero.bag_size = 20;
    heroes[0] = hero;
    panel_craft(PAGE_CRUSH);
    PAGE_SHOT("muhely_bontas_%d", 0);
    craft_panel_touch(&hero, 60, 50);
    PAGE_SHOT("muhely_bontas_%d", 1);
    // Öt fő anyag és öt dísz karddal, bottal, páncélban.
    static const uint8_t weapons[] = { ITEM_SWORD, ITEM_STAFF, ITEM_AXE };
    Rng dice;
    rng_init(&dice, 3);
    for (unsigned w = 0; w < sizeof(weapons); w++)
        for (int m = 0; m < MAIN_COUNT; m++)
        {
            Item worn[SLOT_COUNT] = { 0 };
            Parts p = { .group = GROUP_ORE, .main = m, .bind = m + 1, .deco = 2 * m + 2 > 10 ? 10 : (uint8_t[]){ 9, 10, 3, 7, 1 }[m] };
            parts_make(&dice, weapons[w], RARITY_RARE, 20, &p, &worn[SLOT_WEAPON]);
            parts_make(&dice, w == 1 ? ITEM_CLOTH_BODY : ITEM_PLATE_BODY, RARITY_RARE, 20, &p, &worn[SLOT_BODY]);
            parts_make(&dice, w == 1 ? ITEM_CLOTH_HEAD : ITEM_PLATE_HEAD, RARITY_RARE, 20, &p, &worn[SLOT_HEAD]);
            parts_make(&dice, w == 1 ? ITEM_CLOTH_LEGS : ITEM_PLATE_LEGS, RARITY_RARE, 20, &p, &worn[SLOT_LEGS]);
            look_at(hero.x, hero.z, FX(1.05), FX(2.6));
            kobold_draw(&hero.look, worn, &(KoboldPose){ 0 }, hero.x, world_height(hero.x, hero.z), hero.z, 2500, 40);
            snprintf(name, sizeof(name), "keszitett_%d_%d", w, m);
            save(name);
        }
}

// Festés: minden festhető tárgy minden oldalából mennyi látszik a festőasztal kamerájából.
static int spin = -1; // Kipróbált nézet a festőasztalé helyett
static void painted(const Item *worn, int place, const uint8_t *art, int face)
{
    Camera camera;
    for (int p = 0; p < PAINT_PLACES; p++)
        gfx_paint_set(0, p, p == place ? art : NULL);
    gfx_paint_upload();
    preview_clear(256, 192, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_light(31, 31, 31);
    gfx_set_origin(hero.x, hero.y, hero.z);
    paint_ui_open(&hero);
    for (int k = 0; k < face; k++)
        paint_ui_update(&hero, &(Input){ .pressed = KEY_DOWN });
    for (int k = 0; k < 120; k++)
        paint_ui_update(&hero, &(Input){ 0 });
    paint_ui_camera(&hero, &camera);
    if (spin >= 0)
    {
        camera.yaw = hero.yaw + 16384 + spin * 2048 - 16384;
        camera.x = hero.x - fx_mul(sinLerp(camera.yaw), FX(2.1));
        camera.z = hero.z - fx_mul(cosLerp(camera.yaw), FX(2.1));
    }
    camera_apply(&camera, hero.x, hero.y, hero.z);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK);
    gfx_paint_use(0);
    kobold_draw(&hero.look, worn, &(KoboldPose){ 0 }, hero.x, hero.y, hero.z, hero.yaw, 0);
    gfx_paint_use(-1);
}

// Melyik irányból látszik legjobban egy oldal: csak a rajz képpontjait számolja.
static void best_view(void)
{
    static const int items[] = { ITEM_LEATHER_BODY, 12, 13, 21, 8, 23 };
    static uint8_t art[2][PAINT_BYTES], plain[256 * 192 * 3];
    at(68, 48);
    hero.y = world_height(hero.x, hero.z);
    for (int i = 0; i < 6; i++)
    {
        Item item = { .base_id = items[i], .level = 20, .rarity = 2 };
        int place = paint_place(&item);
        for (int face = 0; face < (place == PAINT_SHIELD ? 2 : PAINT_FACES); face++)
        {
            memset(art, 0, sizeof(art));
            for (int k = 0; k < PAINT_SIDE * PAINT_SIDE; k++)
                for (int a = 0; a < 2; a++)
                    paint_put(art[a], face, k % 16, k / 16, a ? 14 : 2);
            printf("NEZET %d;%d;%d", items[i], place, face);
            for (spin = 0; spin < 16; spin++)
            {
                int seen = 0;
                for (int seed = 3; seed < 9; seed += 2)
                {
                    item_set_seed(&item, seed);
                    memset(hero.equipment, 0, sizeof(hero.equipment));
                    hero.equipment[paint_slot(place)] = item;
                    painted(hero.equipment, place, art[0], face);
                    memcpy(plain, preview_pixels(), sizeof(plain));
                    painted(hero.equipment, place, art[1], face);
                    for (int k = 0; k < 256 * 192; k++)
                        seen += memcmp(plain + k * 3, preview_pixels() + k * 3, 3) != 0;
                }
                printf(";%d", seen / 3);
            }
            printf("\n");
        }
    }
    spin = -1;
}

static void painting(void)
{
    static uint8_t art[PAINT_BYTES], plain[256 * 192 * 3];
    const char *shot = getenv("CSAK_FESTES");
    at(68, 48);
    hero.y = world_height(hero.x, hero.z);
    for (int i = 0; i < content_item_count; i++)
    {
        Item item = { .base_id = content_items[i].id, .level = 20, .rarity = 2 };
        int place = paint_place(&item);
        if (place < 0)
            continue;
        for (int face = 0; face < (place == PAINT_SHIELD ? 2 : PAINT_FACES); face++)
        {
            int least = 99999, worst = 0;
            for (int seed = 2; seed < 26; seed++)
            {
                item_set_seed(&item, seed);
                look_set_breed(&hero.look, seed % BREED_COUNT);
                memset(hero.equipment, 0, sizeof(hero.equipment));
                hero.equipment[paint_slot(place)] = item;
                painted(hero.equipment, place, NULL, face);
                memcpy(plain, preview_pixels(), sizeof(plain));
                memset(art, 0, sizeof(art));
                for (int k = 0; k < PAINT_SIDE * PAINT_SIDE; k++) // Egy nagy F: a tükrözés is látszik
                {
                    int x = k % 16, y = k / 16;
                    bool f = x >= 3 && y >= 2 && y < 14 && (x < 6 || (y < 5 && x < 13) || (y >= 7 && y < 10 && x < 11));
                    paint_put(art, face, x, y, f ? 2 : 14);
                }
                painted(hero.equipment, place, art, face);
                int seen = 0;
                for (int k = 0; k < 256 * 192; k++)
                    seen += memcmp(plain + k * 3, preview_pixels() + k * 3, 3) != 0;
                if (seen < least)
                    least = seen, worst = seed;
                char pick[16];
                snprintf(pick, sizeof(pick), ",%d,", item.base_id);
                if (strstr(shot, pick) && seed < 8)
                {
                    char name[48];
                    snprintf(name, sizeof(name), "festes_%d_%d_%d", item.base_id, seed, face);
                    save(name);
                }
                printf("RESZ %d;%d;%d;%d;%d\n", place, face, seen, item.base_id, gear_of(&item).shape);
            }
            printf("LATSZIK %d;%d;%d;%d;%d;%s\n", place, face, least, worst, item.base_id, content_items[i].name);
        }
    }
}

void scenes(void)
{
    world_init();
    world_draw_init();
    nodes_init();
    town_init();
    hero.progress = (Progress){ CLASS_WARRIOR, 50, 0 };
    if (getenv("CSAK_DUNGEON"))
    {
        delves();
        return;
    }
    if (getenv("CSAK_NEZET"))
    {
        best_view();
        return;
    }
    if (getenv("CSAK_FESTES"))
    {
        painting();
        return;
    }
    if (getenv("CSAK_MUHELY"))
    {
        workshop();
        return;
    }
    if (getenv("CSAK_FA"))
    {
        lessons();
        return;
    }
    if (getenv("CSAK_MAFFIA"))
    {
        families();
        return;
    }
    if (getenv("CSAK_KALANDOR"))
    {
        at(2000, 60);
        rovers();
        return;
    }
    if (getenv("CSAK_FAJOK"))
    {
        species();
        return;
    }
    if (getenv("CSAK_TARGYAK"))
    {
        portraits();
        return;
    }
    if (getenv("CSAK_UT"))
    {
        guide_ways();
        return;
    }
    if (getenv("CSAK_REVEK"))
    {
        harbours();
        return;
    }
    if (getenv("CSAK_HIDAK"))
    {
        bridge_places();
        return;
    }
    if (getenv("CSAK_LAKOK"))
    {
        cramped_folk();
        return;
    }
    if (getenv("CSAK_HELYEK"))
    {
        random_places();
        return;
    }
    if (!getenv("CSAK_TERKEP") && !getenv("CSAK_HUD"))
        flights();
    if (getenv("CSAK_MERES"))
    {
        solids();
        return;
    }
    if (getenv("CSAK_DONTES"))
        return fates();
    if (getenv("CSAK_TERKEP"))
        return panels();
    hud();
    guide_views();
    if (getenv("CSAK_HUD"))
        return;
    if (getenv("CSAK_REPULES"))
        return;
    pillar();
    plates();
    callings();
    dens();
    vows();
    fates();
    tavern();
    casino();
    beasts();
    events();
    at(2000, 60);
    rovers();
    stage_views();
    quests_shown();
    turning_map();
    panels();
}
void sfx_sing(int beat) { (void)beat; }
