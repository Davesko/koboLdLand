#include "talk.h"

#include <string.h>

#include "boss.h"
#include "fx.h"
#include "menu_style.h"
#include "net_party.h"
#include "panel.h"
#include "regions.h"

#define CALM_RANGE FX(5)
#define LINE_H    13
#define TEXT_W    222
#define BUTTON_Y  160
#define CLOSE_W   84

static const Resident *partner;
static int line, previous; // Sorszám a dialog_lines-ban, -1: nincs
static uint8_t turns[256]; // Lakónként a következő jelenet
static bool changed;

int talk_stage(void)
{
    return net_party()->rewards[net_local_slot()].journal.stage[0];
}

const Resident *talk_near(const Hero *hero)
{
    if (near_gate(hero->x >> 12, hero->z >> 12))
        return NULL;
    return dialog_near(hero->x, hero->z, talk_stage());
}

bool talk_calm(const Hero *hero)
{
    const HostPacket *party = net_party();
    if (boss_fighting(&party->boss))
        return false;
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *mob = &party->mobs[i];
        if (mob->hp && fx_length(mob->x * 256 - hero->x, mob->y * 256 - hero->z) < CALM_RANGE)
            return false;
    }
    return true;
}

void talk_open(const Resident *who)
{
    line = dialog_start(who, talk_stage(), turns[who->id]);
    if (line < 0)
        return;
    previous = -1;
    partner = who;
    changed = true;
}

bool talk_active(void)
{
    return partner != NULL;
}

bool talk_close(void)
{
    if (!partner)
        return false;
    turns[partner->id]++;
    partner = NULL;
    panel_changed();
    return true;
}

void talk_update(const Input *input)
{
    bool touch = input->pressed & KEY_TOUCH;
    if ((input->pressed & KEY_B)
        || (touch && input->touch_y >= BUTTON_Y && input->touch_x < CLOSE_W))
    {
        talk_close();
        return;
    }
    if (!touch && !(input->pressed & KEY_A))
        return;
    int next = dialog_next(line);
    if (next < 0)
    {
        talk_close();
        return;
    }
    previous = line;
    line = next;
    changed = true;
}

// Szóközöknél tördelt szöveg.
static void paragraph(int x, int y, int color, const char *text)
{
    char row[128] = "";
    int length = 0;
    while (*text)
    {
        int word = strcspn(text, " "), start = length;
        if (length + word + 2 > (int)sizeof(row))
            break;
        if (length)
            row[length++] = ' ';
        memcpy(row + length, text, word);
        length += word;
        row[length] = 0;
        if (start && ui_text_width(row) > TEXT_W)
        {
            row[start] = 0;
            label(x, y, color, row);
            y += LINE_H;
            length = 0;
            continue; // Ugyanez a szó kezdi a következő sort
        }
        text += word;
        text += strspn(text, " ");
    }
    if (length)
        label(x, y, color, row);
}

static void bubble(int y, int h, const DialogLine *said, bool now)
{
    card(6, y, 244, h, now ? INK : NIGHT);
    if (!said->speaker)
    {
        paragraph(17, y + 12, MUTE, said->text);
        return;
    }
    int color = strcmp(said->speaker, "Te") ? GOLD : MINT;
    label(17, y + 10, now ? color : MUTE, said->speaker);
    paragraph(17, y + 25, now ? PAPER : MUTE, said->text);
}

void talk_draw(void)
{
    if (changed)
    {
        panel_begin(partner->name, "");
        if (previous >= 0)
            bubble(28, 62, &dialog_lines[previous], false);
        bubble(92, 64, &dialog_lines[line], true);
        card(6, BUTTON_Y, CLOSE_W - 8, 28, SLATE);
        ui_text_center(6 + (CLOSE_W - 8) / 2, BUTTON_Y + 8, "B   Elég", PAPER, true);
        card(CLOSE_W + 2, BUTTON_Y, 250 - CLOSE_W - 2, 28, GOLD);
        ui_text_center((CLOSE_W + 252) / 2, BUTTON_Y + 8,
                       dialog_next(line) < 0 ? "A   Na, szia" : "A   Tovább", NIGHT, false);
        changed = false;
    }
    ui_flush();
}
