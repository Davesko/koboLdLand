#include "choice.h"

#include <nds.h>
#include <stdio.h>

#include "fx.h"
#include "menu_style.h"
#include "panel.h"
#include "sfx.h"

#define LIST_Y   24
#define ROW_H    15
#define SHOWN    6
#define BUTTON_Y 131

static struct
{
    char text[64], side[48], hint[104];
    int16_t id;
    bool enabled;
} rows[CHOICE_ROWS];
static int count, chosen, top;
static bool fresh; // Most nyílt: az első választható sor lesz a kijelölt
static const char *title;
static ChoicePick on_pick;

void choice_again(const char *name, ChoicePick pick)
{
    title = name;
    on_pick = pick;
    count = 0;
    panel_changed();
}

void choice_open(const char *name, ChoicePick pick)
{
    choice_again(name, pick);
    chosen = top = 0;
    fresh = true;
}

void choice_row(int id, const char *text, const char *side, const char *hint, bool enabled)
{
    if (count == CHOICE_ROWS)
        return;
    snprintf(rows[count].text, sizeof(rows[0].text), "%s", text);
    snprintf(rows[count].side, sizeof(rows[0].side), "%s", side ? side : "");
    snprintf(rows[count].hint, sizeof(rows[0].hint), "%s", hint ? hint : "");
    rows[count].id = id;
    if (enabled && fresh)
    {
        chosen = count;
        fresh = false;
    }
    rows[count++].enabled = enabled;
}

bool choice_shown(void) { return title; }

bool choice_close(void)
{
    bool was = title;
    title = NULL;
    return was;
}

static void follow(void)
{
    chosen = fx_clamp(chosen, 0, count ? count - 1 : 0);
    if (chosen < top)
        top = chosen;
    if (chosen >= top + SHOWN)
        top = chosen - SHOWN + 1;
}

int choice_current(void)
{
    follow();
    return title && count ? rows[chosen].id : -1;
}

static void press(Hero *hero)
{
    follow();
    if (!count || !rows[chosen].enabled)
    {
        panel_notice("Ez most nem megy");
        return;
    }
    sfx_play(SFX_READY, 0);
    on_pick(hero, rows[chosen].id);
    panel_changed();
}

void choice_key(Hero *hero, const Input *input)
{
    int step = !!(input->pressed & KEY_DOWN) - !!(input->pressed & KEY_UP);
    if (step && count)
    {
        chosen = (chosen + step + count) % count;
        panel_changed();
    }
    if (input->pressed & KEY_A)
        press(hero);
}

void choice_touch(Hero *hero, int x, int y)
{
    panel_changed();
    follow();
    if (y >= BUTTON_Y)
    {
        if (x < 82)
            choice_close();
        else
            press(hero);
    }
    else if (y >= LIST_Y && y < LIST_Y + SHOWN * ROW_H)
    {
        int row = top + (y - LIST_Y) / ROW_H;
        if (row < count)
            chosen = row;
        // A lista szélére bökve továbbgördül.
        if (row == top + SHOWN - 1 && row + 1 < count)
            top++;
        else if (row == top && top)
            top--;
    }
}

void choice_draw(void)
{
    char text[32];
    follow();
    wood(0, 156);
    label(9, 8, GOLD, title);
    snprintf(text, sizeof(text), "%d garas", net_party()->rewards[net_local_slot()].garas);
    label(246 - ui_text_width(text), 8, PAPER, text);
    card(5, 21, 246, 95, INK);
    for (int i = top; i < count && i < top + SHOWN; i++)
    {
        int y = LIST_Y + 1 + (i - top) * ROW_H;
        if (i == chosen)
            ui_fill(9, y, 238, ROW_H - 1, SLATE);
        label(13, y + 4, !rows[i].enabled ? MUTE : i == chosen ? GOLD : PAPER, rows[i].text);
        label(240 - ui_text_width(rows[i].side), y + 4, rows[i].enabled ? MINT : MUTE, rows[i].side);
    }
    if (top)
        ui_text_center(248, 24, "^", GOLD, true);
    if (top + SHOWN < count)
        ui_text_center(248, 103, "v", GOLD, true);
    if (count)
        label(11, 121, MINT, rows[chosen].hint);
    card(5, BUTTON_Y, 74, 23, SLATE);
    ui_text_center(42, BUTTON_Y + 6, "B   Vissza", PAPER, false);
    bool able = count && rows[chosen].enabled;
    card(82, BUTTON_Y, 169, 23, able ? GOLD : SLATE);
    ui_text_center(166, BUTTON_Y + 6, "A   Ezt", able ? NIGHT : MUTE, false);
}
