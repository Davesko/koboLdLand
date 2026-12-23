#include "tavern_ui.h"

#include <nds.h>
#include <stdio.h>

#include "choice.h"
#include "menu_style.h"
#include "panel.h"
#include "regions.h"
#include "sfx.h"

#define BUTTON_Y 131
#define ROW_Y    27
#define ROW_H    21
#define BAR_X    20
#define BAR_W    216

static bool shown;
static int me, needle; // needle: az ivóverseny mutatójának órája
static uint8_t seen_round, seen_phase, seen_game;
static bool moved;     // Ebben a körben már léptem

static const TavernView *table(void) { return &net_party()->live.tavern; }
static bool seated(void) { return table()->game && table()->humans >> me & 1; }

static void say(int op, int value) { net_craft_action(TAVERN, op, value); }

bool tavern_shown(void) { return shown; }

bool tavern_close(void)
{
    bool was = shown;
    if (was && seated() && table()->phase != ROUND_SHOW)
        say(TABLE_LEAVE, 0);
    shown = false;
    return was;
}

bool tavern_offer(const Hero *hero) { return tavern_table(hero->x >> 12, hero->z >> 12); }

const char *tavern_hint(const Hero *hero)
{
    const TavernView *t = table();
    int room = room_index(hero->x >> 12, hero->z >> 12);
    if (t->game && t->phase == ROUND_JOIN && room == t->room && !seated())
        return tavern_offer(hero) ? "A: beülsz a játékba" : "Kocsmai játék indul, menj egy asztalhoz!";
    return tavern_offer(hero) ? "A: kocsmai játékok" : NULL;
}

void tavern_update(const Hero *hero, const HostPacket *v, int local)
{
    static char text[64];
    const TavernView *t = &v->live.tavern;
    me = local;
    needle++;
    if (t->game != seen_game || t->phase != seen_phase || t->round != seen_round)
    {
        bool mine = t->humans >> local & 1;
        if (t->game && t->game != seen_game && !mine && room_index(hero->x >> 12, hero->z >> 12) == t->room)
        {
            snprintf(text, sizeof(text), "%s, a tét %d garas. Ülj le!", tavern_name(t->game), t->stake * 10);
            panel_notice(text);
        }
        if (mine && t->phase == ROUND_SHOW && seen_phase != ROUND_SHOW)
            sfx_play(t->winners >> local & 1 ? SFX_BLESS : SFX_HURT, 0);
        if (mine && !shown)
        {
            choice_close();
            shown = true;
        }
        if (!t->game)
            shown = false;
        seen_game = t->game;
        seen_phase = t->phase;
        seen_round = t->round;
        moved = false;
        needle = 0;
        panel_changed();
    }
    if (shown && !seated())
        shown = false;
}

// --- Asztalnyitás --------------------------------------------------------------

static void pick(Hero *hero, int id)
{
    (void)hero;
    if (net_craft_busy())
        return;
    if (id == 255)
        say(TABLE_JOIN, table()->stake);
    else
        say(TABLE_OPEN, id);
    choice_close();
}

void tavern_open(void)
{
    static const char *const hints[GAMES] = { "", "Dobj, amíg mersz! 21 fölött kiestél.", "Állítsd meg a mutatót a zöldben!",
                                              "Biztasd a libádat, de ne fáraszd ki!" };
    const TavernView *t = table();
    int garas = net_party()->rewards[me].garas;
    char side[20];
    choice_open("Kocsmai játékok, négy főre", pick);
    if (t->game)
    {
        snprintf(side, sizeof(side), "tét: %d", t->stake * 10);
        choice_row(255, tavern_name(t->game), side, t->phase == ROUND_JOIN ? "Beülsz egy törzsvendég helyére." : "Már játszanak, várd meg a végét.",
                   t->phase == ROUND_JOIN && garas >= t->stake * 10);
        return;
    }
    for (int game = GAME_DICE; game < GAMES; game++)
        for (int k = 0; tavern_stake(k); k++)
        {
            snprintf(side, sizeof(side), "tét: %d", tavern_stake(k));
            choice_row(game | k << 4, tavern_name(game), side, hints[game], garas >= tavern_stake(k));
        }
}

// --- Játék -----------------------------------------------------------------------

// A mutató 0-255 közt jár oda-vissza, részegen gyorsabban.
static int pointer(void)
{
    const TavernView *t = table();
    int at = needle * (5 + t->round / 2 + t->seats[me].value / 20) & 511;
    return at < 256 ? at : 511 - at;
}

static int zone_half(void)
{
    int half = 44 - table()->round * 3;
    return half < 16 ? 16 : half;
}

static int zone_middle(void) { return 70 + table()->round * 67 % 120; }

static void act(int value)
{
    const TavernView *t = table();
    const TavernSeat *s = &t->seats[me];
    if (t->phase == ROUND_JOIN)
    {
        say(TABLE_START, 0);
        return;
    }
    if (t->phase != ROUND_PLAY)
        return;
    if (t->game == GAME_RACE)
    {
        if (!net_craft_busy())
        {
            say(TABLE_MOVE, 0);
            sfx_play(SFX_READY, 0);
        }
        return;
    }
    if (moved || s->state != SEAT_IN || s->done)
        return;
    moved = true;
    if (t->game == GAME_DRINK)
    {
        int off = pointer() - zone_middle();
        off = off < 0 ? -off : off;
        value = off <= zone_half() / 3 ? DRINK_PERFECT : off <= zone_half() ? DRINK_GOOD : DRINK_SPILL;
        panel_notice(value == DRINK_PERFECT ? "Egy csepp se veszett el!" : value ? "Lecsúszott." : "Félrenyelted!");
    }
    sfx_play(value ? SFX_READY : SFX_HIT, 0);
    say(TABLE_MOVE, value);
}

void tavern_key(const Input *input)
{
    if (input->pressed & KEY_A)
        act(1);
    if (input->pressed & KEY_X && table()->game == GAME_DICE && table()->phase == ROUND_PLAY)
        act(0);
}

void tavern_touch(int x, int y)
{
    if (y < BUTTON_Y)
        return;
    bool dice = table()->game == GAME_DICE && table()->phase == ROUND_PLAY;
    if (x < 76)
        tavern_close();
    else
        act(!dice || x >= 166);
    panel_changed();
}

static void die(int x, int y, int n)
{
    static const uint8_t dots[7][7][2] = {
        { { 0 } }, { { 7, 7 } }, { { 3, 3 }, { 11, 11 } }, { { 3, 3 }, { 7, 7 }, { 11, 11 } },
        { { 3, 3 }, { 11, 3 }, { 3, 11 }, { 11, 11 } }, { { 3, 3 }, { 11, 3 }, { 7, 7 }, { 3, 11 }, { 11, 11 } },
        { { 3, 3 }, { 11, 3 }, { 3, 7 }, { 11, 7 }, { 3, 11 }, { 11, 11 } },
    };
    ui_fill(x, y, 16, 16, PAPER);
    for (int k = 0; k < n && n < 7; k++)
        ui_fill(x + dots[n][k][0] - 1, y + dots[n][k][1] - 1, 3, 3, NIGHT);
}

static void goose(int x, int y, int state, int color)
{
    int nod = state == GOOSE_PECK ? 6 : needle >> (state == GOOSE_FAST ? 1 : 2) & 1;
    ui_fill(x, y + 7, 11, 6, color);       // Test
    ui_fill(x + 9, y + 1 + nod, 2, 8 - nod / 2, color);
    ui_fill(x + 9, y + nod, 4, 3, color);  // Fej
    ui_fill(x + 13, y + 1 + nod, 2, 1, GOLD);
    int step = state == GOOSE_PECK ? 0 : needle >> 2 & 1;
    ui_fill(x + 3 + step, y + 13, 1, 3, GOLD);
    ui_fill(x + 7 - step, y + 13, 1, 3, GOLD);
}

static void seat_row(const TavernView *t, int i)
{
    static const char *const regulars[SEATS] = { "Pernye Bódog", "Gőzös Gida", "Lyukas Lenke", "Zsebes Zoli" };
    static const char *const sips[] = { "félrenyelte", "lecsúszott", "tökéletes" };
    static const int colors[SEATS] = { PAPER, MINT, BLUE, PLUM };
    const TavernSeat *s = &t->seats[i];
    int y = ROW_Y + i * ROW_H;
    char text[40];
    bool won = t->phase == ROUND_SHOW && t->winners >> i & 1;
    ui_fill(8, y, 240, ROW_H - 1, won ? DEEP : i == me ? SLATE : INK);
    if (t->humans >> i & 1)
        snprintf(text, sizeof(text), i == me ? "Te" : "%d. társ", i + 1);
    else
        snprintf(text, sizeof(text), "%s", regulars[i]);
    label(12, y + 5, won ? GOLD : i == me ? MINT : PAPER, text);
    if (t->phase == ROUND_JOIN)
    {
        const char *state = t->humans >> i & 1 ? "beült" : "törzsvendég";
        label(242 - ui_text_width(state), y + 5, MUTE, state);
        return;
    }
    if (t->game == GAME_DICE)
    {
        die(104, y + 2, s->extra);
        const char *state = s->state == SEAT_OUT ? "besokallt" : s->state == SEAT_STAND ? "megállt" : s->done ? "dobott" : "...";
        label(130, y + 5, s->state == SEAT_OUT ? ROSE : MUTE, state);
        snprintf(text, sizeof(text), "%d", s->value);
        label(242 - ui_text_width(text), y + 5, s->state == SEAT_OUT ? ROSE : GOLD, text);
    }
    else if (t->game == GAME_DRINK)
    {
        ui_fill(104, y + 6, 70, 8, NIGHT);
        ui_fill(105, y + 7, s->value * 68 / DRUNK, 6, s->value > 70 ? ROSE : s->value > 40 ? GOLD : MINT);
        const char *state = s->state == SEAT_OUT ? "asztal alatt" : t->round || s->done ? sips[s->extra % 3] : "...";
        label(242 - ui_text_width(state), y + 5, s->state == SEAT_OUT ? ROSE : MUTE, state);
    }
    else
    {
        ui_fill(98, y + ROW_H - 3, 146, 1, MUTE);
        ui_fill(243, y + 1, 2, ROW_H - 3, GOLD);
        goose(98 + s->value * 130 / TRACK, y + 1, s->state, colors[i]);
    }
}

void tavern_draw(void)
{
    const TavernView *t = table();
    const TavernSeat *mine = &t->seats[me];
    char text[64];
    wood(0, 156);
    label(9, 8, GOLD, tavern_name(t->game));
    snprintf(text, sizeof(text), "A kassza: %d", t->stake * 10 * SEATS);
    label(246 - ui_text_width(text), 8, PAPER, text);
    card(5, 24, 246, 4 * ROW_H + 5, NIGHT);
    for (int i = 0; i < SEATS; i++)
        seat_row(t, i);

    const char *button = NULL;
    text[0] = 0;
    if (t->phase == ROUND_JOIN)
    {
        snprintf(text, sizeof(text), "Várunk még játékosra: %d mp", t->left / 15);
        button = "A   Kezdjük!";
    }
    else if (t->phase == ROUND_SHOW)
        snprintf(text, sizeof(text), t->winners >> me & 1 ? "Nyertél! A kassza a tiéd." : "Most nem jött össze.");
    else if (t->game == GAME_RACE)
    {
        ui_fill(BAR_X, 119, 102, 7, NIGHT);
        ui_fill(BAR_X + 1, 120, mine->extra, 5, mine->extra >= CHEER_COST ? MINT : ROSE);
        label(130, 117, MUTE, mine->state == GOOSE_PECK ? "Csipeget! Riaszd fel!" : "A libád ereje");
        button = "A   Hajrá!";
    }
    else if (mine->state == SEAT_OUT)
        snprintf(text, sizeof(text), "Kiestél. Nézd, ki viszi el!");
    else if (t->game == GAME_DRINK && !moved)
    {
        int half = zone_half(), middle = zone_middle();
        ui_fill(BAR_X, 117, BAR_W, 11, NIGHT);
        ui_fill(BAR_X + (middle - half) * BAR_W / 256, 118, half * 2 * BAR_W / 256, 9, DEEP);
        ui_fill(BAR_X + (middle - half / 3) * BAR_W / 256, 118, half * 2 / 3 * BAR_W / 256, 9, MINT);
        ui_fill(BAR_X + pointer() * (BAR_W - 3) / 256, 115, 3, 15, GOLD);
        button = "A   Fenékig!";
    }
    else if (moved || mine->state == SEAT_STAND)
        snprintf(text, sizeof(text), "Várjuk a többieket...");
    else
        snprintf(text, sizeof(text), "%d-nél tartasz. Még %d mp", mine->value, t->left / 15);
    label(12, 117, MINT, text);

    card(5, BUTTON_Y, 68, 23, SLATE);
    ui_text_center(39, BUTTON_Y + 6, "B Kiszállok", PAPER, false);
    if (t->game == GAME_DICE && t->phase == ROUND_PLAY)
    {
        bool able = mine->state == SEAT_IN && !moved;
        card(76, BUTTON_Y, 87, 23, able ? BLUE : SLATE);
        ui_text_center(119, BUTTON_Y + 6, "X  Megállok", able ? NIGHT : MUTE, false);
        card(166, BUTTON_Y, 85, 23, able ? GOLD : SLATE);
        ui_text_center(208, BUTTON_Y + 6, "A  Dobok", able ? NIGHT : MUTE, false);
    }
    else if (button)
    {
        card(76, BUTTON_Y, 175, 23, GOLD);
        ui_text_center(163, BUTTON_Y + 6, button, NIGHT, false);
    }
}
