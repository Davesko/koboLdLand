#include "feed.h"

#include <stdio.h>
#include <string.h>

#include "ui.h"

enum { LINES = 5, LINE_H = 11, STAY = 330, SOURCE_STAYS = 400, MERGE = 200 };

typedef struct
{
    char text[44];
    int count, left;
    uint8_t color;
    bool title;
} Line;

static Line lines[LINES]; // Alul a legfrissebb
static char source[36];
static int source_left;
static bool changed, told; // told: a forrás neve már kint van

void feed_init(void)
{
    memset(lines, 0, sizeof(lines));
    source_left = 0;
    changed = true;
}

void feed_from(const char *name)
{
    if (!source_left || strcmp(source, name))
        told = false;
    snprintf(source, sizeof(source), "%s", name);
    source_left = SOURCE_STAYS;
}

static void push(const char *text, int count, int color, bool title)
{
    memmove(lines, lines + 1, (LINES - 1) * sizeof(Line));
    Line *l = &lines[LINES - 1];
    snprintf(l->text, sizeof(l->text), "%s", text);
    l->count = count;
    l->left = STAY;
    l->color = color;
    l->title = title;
    changed = true;
}

void feed_add(const char *text, int count, int color)
{
    if (source_left && !told)
    {
        push(source, 0, OVER_PAPER, true);
        told = true;
    }
    // Csak a forrásáig néz vissza: két szörny zsákmánya nem folyik össze.
    for (int i = LINES - 1; i >= 0 && lines[i].left && !lines[i].title; i--)
        if (lines[i].color == color && lines[i].left > STAY - MERGE && !strcmp(lines[i].text, text))
        {
            lines[i].count += count;
            lines[i].left = STAY;
            changed = true;
            return;
        }
    push(text, count, color, false);
}

void feed_full(const char *text)
{
    char line[44];
    snprintf(line, sizeof(line), "Nem fér el: %s", text);
    feed_add(line, 0, OVER_RED);
}

void feed_update(void)
{
    if (source_left)
        source_left--;
    bool any = false;
    for (int i = 0; i < LINES; i++)
    {
        if (lines[i].left && --lines[i].left == 0)
            changed = true;
        any |= lines[i].left > 0;
    }
    if (!any)
        told = false; // Ha közben eltűnt a neve, a következőnél újra kiírja
    if (!changed)
        return;
    changed = false;
    overlay_clear(STRIP_LOOT, 0, overlay_height(STRIP_LOOT));
    for (int i = 0; i < LINES; i++)
    {
        const Line *l = &lines[i];
        char text[64];
        if (!l->left)
            continue;
        if (l->title)
            snprintf(text, sizeof(text), "%s:", l->text);
        else if (l->count > 0)
            snprintf(text, sizeof(text), "+%d %s", l->count, l->text);
        else
            snprintf(text, sizeof(text), "%s", l->text);
        overlay_text(STRIP_LOOT, l->title ? 5 : 11, i * LINE_H, 1, l->color, text);
    }
}
