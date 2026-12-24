#include "talk.h"

#include <nds.h>
#include <string.h>

#include "menu_style.h"

#define LINE_H 12
#define TEXT_W 222

static int line = -1, previous = -1; // Sorszám a dialog_lines-ban, -1: nincs

bool talk_start(int quest, bool done)
{
    // A szöveg csak DSi módban van a memóriában (dialog_text.twl.c). DS módban a küldetés
    // ablaka a történetet és a célt írja ki, párbeszéd nélkül is játszható.
    line = isDSiMode() ? dialog_find(quest, done) : -1;
    previous = -1;
    return line >= 0;
}

bool talk_active(void)
{
    return line >= 0;
}

const DialogLine *talk_line(void)
{
    return line < 0 ? NULL : &dialog_lines[line];
}

bool talk_next(void)
{
    int next = dialog_next(line);
    if (next < 0)
        return false;
    previous = line;
    line = next;
    return true;
}

void talk_end(void)
{
    line = -1;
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

static void bubble(int y, const DialogLine *said, bool now)
{
    card(4, y, 248, 46, now ? INK : NIGHT);
    if (!said->speaker)
    {
        paragraph(14, y + 13, MUTE, said->text);
        return;
    }
    int color = strcmp(said->speaker, "Te") ? GOLD : MINT;
    label(14, y + 8, now ? color : MUTE, said->speaker);
    paragraph(14, y + 20, now ? PAPER : MUTE, said->text);
}

void talk_draw(const char *title)
{
    wood(0, 156);
    label(10, 10, GOLD, title);
    if (previous >= 0)
        bubble(22, &dialog_lines[previous], false);
    bubble(70, &dialog_lines[line], true);
    card(7, 119, 72, 31, SLATE);
    ui_text_center(43, 129, "B   Elég", PAPER, false);
    card(85, 119, 164, 31, GOLD);
    ui_text_center(167, 129, dialog_next(line) < 0 ? "A   Na, szia" : "A   Tovább", NIGHT, false);
}
