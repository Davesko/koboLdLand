#include "hall_gate.h"

#include "craft_work.h"
#include "daily.h"
#include "delve.h"

#include <nds.h>
#include <stdio.h>

#include "menu_style.h"
#include "panel.h"
#include "trial.h"

#define CARD_Y 43
#define CARD_H 84
#define CARD_W 121
#define DOWN_Y 131

static const Passage *shown;
static bool group;

void hall_gate_open(const Passage *gate)
{
    shown = gate;
    panel_changed();
}

bool hall_gate_shown(void) { return shown; }
bool hall_gate_wish(void) { return group; }

bool hall_gate_close(void)
{
    bool was = shown;
    shown = NULL;
    return was;
}

static int hall(void) { return (int)(shown - gates - HALL_GATE) / 2; }

static int state(void) { return net_party()->live.delve.state[hall()]; }

// Bent van-e most valaki rajtam kívül.
static bool busy(void)
{
    const HostPacket *v = net_party();
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &v->players[i];
        if (i != net_local_slot() && a->id && a->zone == v->zone && delve_hall(a->x / 16, a->y / 16) == hall())
            return true;
    }
    return false;
}

// A megkezdett menet változata nem cserélhető.
static int decided(void)
{
    return !(state() & DELVE_BEGUN) ? TRIAL_NONE : state() & DELVE_GROUP ? TRIAL_GROUP : TRIAL_STORY;
}

// Tiszta lappal kezdi: minden újra él bent.
static void renew(void)
{
    if (!decided() || busy())
        return;
    net_craft_action(DELVE, DELVE_NEW, hall());
    panel_notice("Új menet: bent minden újra él");
}

bool hall_gate_touch(int x, int y)
{
    panel_changed();
    if (y >= CARD_Y && y < CARD_Y + CARD_H && !decided())
        group = x >= 128;
    else if (y >= DOWN_Y && x < (decided() ? 62 : 88))
        shown = NULL;
    else if (y >= DOWN_Y && decided() && x < 146)
        renew();
    else if (y >= DOWN_Y)
        return true;
    return false;
}

bool hall_gate_key(const Input *input)
{
    if (input->pressed & (KEY_LEFT | KEY_RIGHT) && !decided())
    {
        group = (input->pressed & KEY_RIGHT) != 0;
        panel_changed();
    }
    if (input->pressed & KEY_Y)
    {
        renew();
        panel_changed();
    }
    if (input->pressed & KEY_B)
    {
        shown = NULL;
        panel_changed();
    }
    return input->pressed & KEY_A;
}

void hall_gate_draw(void)
{
    static const char *lines[2][4] = {
        { "Egyedül is megy.", "Gyengébb ellenfelek,", "bármikor folytatható.", "Nincs boss-zsákmány." },
        { "Kettőtől négy főig.", "Foglyot ejt, varázsol,", "négy perc után bőszül.", "Nevesített tárgyak!" },
    };
    const MobDef *boss = content_mob(hall_boss(hall()));
    int fixed = decided(), mode = fixed ? fixed : group ? TRIAL_GROUP : TRIAL_STORY;
    char text[64];
    wood(0, 156);
    label(10, 6, GOLD, shown->label);
    snprintf(text, sizeof(text), "%s, %d. szinttől", ui_name(boss->name), boss->min_level);
    label(10, 18, PAPER, text);
    if (!fixed && daily_due(hall()))
        label(10, 30, GOLD, "Mai első győzelem: nagy bónusz jár érte!");
    else
    {
        if (!fixed)
            snprintf(text, sizeof(text), "Melyikkel akartok megküzdeni?");
        else if (state() & DELVE_WON)
            snprintf(text, sizeof(text), "Kitakarítva. Az Y új menetet kezd.");
        else
            snprintf(text, sizeof(text), "Megkezdett menet, kisboss: %d/%d", state() & DELVE_BOSSES, mini_count(hall()));
        label(10, 30, fixed ? MINT : MUTE, text);
    }
    for (int i = 0; i < 2; i++)
    {
        int x = 5 + i * 125;
        bool on = mode == i + TRIAL_STORY;
        card(x, CARD_Y, CARD_W, CARD_H, on ? DEEP : INK);
        if (on)
            ui_outline(x, CARD_Y, CARD_W, CARD_H, GOLD);
        ui_text_center(x + CARD_W / 2, CARD_Y + 6, i ? "Csapat" : "Egyéni", on ? MINT : PAPER, false);
        for (int k = 0; k < 4; k++)
            label(x + 7, CARD_Y + 24 + k * 14, k == 3 ? (i ? GOLD : ROSE) : on ? PAPER : MUTE, lines[i][k]);
    }
    int left = fixed ? 147 : 89, middle = (left + 251) / 2;
    card(5, DOWN_Y, fixed ? 54 : 80, 22, SLATE);
    ui_text_center(fixed ? 32 : 45, DOWN_Y + 6, "B  Mégse", PAPER, false);
    if (fixed)
    {
        bool may = !busy();
        card(62, DOWN_Y, 82, 22, may ? DEEP : INK);
        ui_text_center(103, DOWN_Y + 6, "Y  Új menet", may ? MINT : MUTE, false);
    }
    card(left, DOWN_Y, 251 - left, 22, GOLD);
    int here = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        here += net_party()->players[i].id != 0;
    ui_text_center(middle, DOWN_Y + 6, fixed ? "A  Folytatás" : mode == TRIAL_GROUP && here < 2 ? "A  Egyedül? Hát jó..." : "A  Belépés", NIGHT, false);
}
