#include "name_entry.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "menu_style.h"

#define KEYS_X 8
#define KEYS_Y 72
#define KEY_W  20
#define KEY_H  23
#define PER_ROW 12
#define LETTERS (3 * PER_ROW)

enum { SHIFT = LETTERS, RANDOM, ERASE, BACK, DONE, KEY_COUNT };

static const uint8_t special[][4] = {
    { 8, 143, 60, 20 }, { 71, 143, 104, 20 }, { 178, 143, 70, 20 },
    { 8, 166, 82, 24 }, { 93, 166, 155, 24 },
};

static char name[NAME_LEN], wanted[NAME_LEN];
static bool matching, upper;
static int cursor;
static Rng rng;

static int length(void)
{
    int n = 0;
    while (n < NAME_LEN && name[n])
        n++;
    return n;
}

static bool finished(void)
{
    if (matching)
        return name_same(name, wanted);
    for (int i = 0; i < NAME_LEN; i++)
        if (name[i] && name[i] != '-')
            return true;
    return false;
}

static char key_letter(int key)
{
    static char keys[LETTERS + 1];
    if (!keys[0])
    {
        static const char *const rows[] = { "qwertzui", "opőúasdf", "ghjkléáű", "íyxcvbnm", "öüó-" };
        for (int i = 0; i < 5; i++)
        {
            char part[NAME_LEN];
            name_from(rows[i], part);
            memcpy(keys + i * NAME_LEN, part, i < 4 ? NAME_LEN : 4);
        }
    }
    return upper ? name_upper(keys[key]) : keys[key];
}

void name_open(void)
{
    memset(name, 0, sizeof(name));
    matching = false;
    upper = true;
    cursor = 0;
}

void name_open_match(const char target[NAME_LEN])
{
    name_open();
    memcpy(wanted, target, NAME_LEN);
    matching = true;
}

const char *name_value(void) { return name; }

static NameResult press(int key)
{
    int n = length();
    if (key < LETTERS)
    {
        if (n < NAME_LEN)
        {
            name[n] = key_letter(key);
            upper = false;
        }
    }
    else if (key == SHIFT)
        upper = !upper;
    else if (key == RANDOM && !matching)
    {
        name_random(&rng, name);
        upper = false;
    }
    else if (key == ERASE && n)
    {
        name[n - 1] = 0;
        upper = n == 1;
    }
    else if (key == BACK)
        return NAME_BACK;
    else if (key == DONE && finished())
        return NAME_DONE;
    return NAME_TYPING;
}

// A kijelölés a sorok között a hozzá legközelebbi gombra lép.
static int step(int key, unsigned pressed)
{
    static const uint8_t first[] = { 0, 12, 24, SHIFT, BACK, KEY_COUNT };
    int row = 0;
    while (key >= first[row + 1])
        row++;
    int count = first[row + 1] - first[row], at = key - first[row];
    at = (at + count + !!(pressed & KEY_RIGHT) - !!(pressed & KEY_LEFT)) % count;
    int next = (row + 5 + !!(pressed & KEY_DOWN) - !!(pressed & KEY_UP)) % 5;
    int there = first[next + 1] - first[next];
    if (next != row && there != count)
        at = at * there / count;
    return first[next] + at;
}

static int key_at(int x, int y)
{
    if (y >= KEYS_Y && y < KEYS_Y + 3 * KEY_H && x >= KEYS_X && x < KEYS_X + PER_ROW * KEY_W)
        return (y - KEYS_Y) / KEY_H * PER_ROW + (x - KEYS_X) / KEY_W;
    for (int i = 0; i < KEY_COUNT - LETTERS; i++)
        if (x >= special[i][0] && x < special[i][0] + special[i][2]
            && y >= special[i][1] && y < special[i][1] + special[i][3])
            return LETTERS + i;
    return -1;
}

NameResult name_update(const Input *in)
{
    // A játékos ütemétől függ, melyik név jön ki.
    if (!rng.state)
        rng_init(&rng, 77);
    rng_next(&rng);
    if (in->pressed & KEY_TOUCH)
    {
        int key = key_at(in->touch_x, in->touch_y);
        if (key < 0)
            return NAME_TYPING;
        cursor = key;
        return press(key);
    }
    if (in->pressed & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))
        cursor = step(cursor, in->pressed);
    if (in->pressed & KEY_A)
        return press(cursor);
    if (in->pressed & KEY_B)
        return press(length() ? ERASE : BACK);
    if (in->pressed & KEY_START)
        return press(DONE);
    if (in->pressed & (KEY_L | KEY_R))
        return press(SHIFT);
    return NAME_TYPING;
}

void name_draw(void)
{
    char text[NAME_TEXT + 40], shown[NAME_TEXT];
    snprintf(text, sizeof(text), matching ? "%d / %d" : "%d / %d    03 / 03", length(), NAME_LEN);
    panel_begin(matching ? "Karakter törlése" : "Hogy hívnak?", text);
    card(8, 28, 240, 26, INK);
    name_text(name, shown);
    int width = ui_text_width(shown);
    ui_text(128 - width / 2, 36, shown, finished() ? MINT : PAPER, false);
    if (length() < NAME_LEN)
        ui_fill(130 + width / 2, 45, 6, 1, GOLD);
    if (matching)
    {
        name_text(wanted, shown);
        snprintf(text, sizeof(text), "Végleg eltűnik. Írd be a nevét: %s", shown);
        label(10, 60, ROSE, text);
    }
    else
        label(10, 60, MUTE, "Ezt látják majd a haverok is.");

    for (int i = 0; i < LETTERS; i++)
    {
        int x = KEYS_X + i % PER_ROW * KEY_W, y = KEYS_Y + i / PER_ROW * KEY_H;
        const char one[NAME_LEN] = { key_letter(i) };
        card(x, y, KEY_W - 1, KEY_H - 1, i == cursor ? DEEP : INK);
        name_text(one, shown);
        ui_text_center(x + KEY_W / 2, y + 6, shown, i == cursor ? MINT : PAPER, false);
    }
    static const char *const names[] = { "Shift", "Véletlen név", "Vissza", "Mégse", "Kész" };
    for (int i = 0; i < KEY_COUNT - LETTERS; i++)
    {
        const uint8_t *k = special[i];
        bool on = LETTERS + i == cursor, dim = (LETTERS + i == RANDOM && matching)
                                               || (LETTERS + i == DONE && !finished());
        bool main = LETTERS + i == DONE && !dim;
        card(k[0], k[1], k[2], k[3], main ? GOLD : on ? DEEP : INK);
        const char *title = LETTERS + i == ERASE ? "Radír" : LETTERS + i == DONE && matching ? "Törlöm" : names[i];
        ui_text_center(k[0] + k[2] / 2, k[1] + (k[3] - 11) / 2, title,
                       main ? NIGHT : dim ? MUTE : LETTERS + i == SHIFT && upper ? MINT : PAPER, false);
    }
}
