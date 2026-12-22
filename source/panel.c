#include "panel.h"

#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "sky.h"
#include "world.h"

#define MAP_SIZE   128 // Képpont, 4 képpont egy mező
#define SLOT_X     132
#define SLOT_Y     16
#define SKILL_Y    144

// A konzol minden 16. palettahelyet használja, ezért 16-tól indulunk 30-ig.
enum
{
    C_BACK = 16, C_FRAME, C_BUTTON, C_HERO, C_FRIEND, C_PROP,
    C_GRASS, C_MOSS, C_ROCK, C_ASH, C_SNOW, C_SAND, C_PATH, C_LAVA, C_WATER,
};

static uint8_t screen[256 * 192] ALIGN(32);
static uint16_t *bitmap;
static bool changed;
static int last_x, last_z;
static const char *last_place, *last_sky;

void panel_init(void)
{
    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    consoleInit(NULL, 0, BgType_Text4bpp, BgSize_T_256x256, 7, 0, false, true);
    int bg = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 1, 0);
    bgSetPriority(bg, 3);
    bitmap = bgGetGfxPtr(bg);

    static const uint16_t colors[] = {
        RGB15(4, 3, 6), RGB15(16, 11, 6), RGB15(9, 6, 11), RGB15(31, 31, 31), RGB15(31, 24, 4),
        RGB15(6, 12, 5), RGB15(12, 22, 9), RGB15(15, 10, 19), RGB15(17, 16, 15),
        RGB15(10, 8, 8), RGB15(29, 30, 31), RGB15(28, 25, 17), RGB15(24, 20, 13),
        RGB15(29, 10, 3), RGB15(8, 18, 26),
    };
    for (unsigned i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
        BG_PALETTE_SUB[C_BACK + i] = colors[i];

    last_place = last_sky = NULL;
    last_x = last_z = -1;
    changed = true;
}

void panel_changed(void)
{
    changed = true;
}

const SkillDef *panel_skill(int class_id, int index)
{
    for (int i = 0; i < content_skill_count; i++)
        if (content_skills[i].class_id == class_id && index-- == 0)
            return &content_skills[i];
    return NULL;
}

PanelAction panel_touch(int x, int y, int *index)
{
    if (y >= SKILL_Y)
    {
        *index = (y - SKILL_Y) / 24 * 2 + x / 128;
        return PANEL_SKILL;
    }
    if (x < MAP_SIZE)
        return PANEL_LOOK;
    if (y < SLOT_Y)
        return PANEL_CLASS;
    *index = (y - SLOT_Y) / 16;
    return PANEL_SLOT;
}

static void fill(int x, int y, int w, int h, int color)
{
    for (int row = y; row < y + h; row++)
        memset(&screen[row * 256 + x], color, w);
}

static void button(int x, int y, int w, int h)
{
    fill(x, y, w, h, C_FRAME);
    fill(x + 1, y + 1, w - 2, h - 2, C_BUTTON);
}

static int map_color(int x, int z)
{
    static const uint8_t colors[] = { C_GRASS, C_MOSS, C_ROCK, C_ASH, C_SNOW, C_SAND, C_PATH,
                                      C_LAVA, C_WATER, C_PATH };
    PropId prop = world_prop(x, z);
    if (prop == PROP_HOUSE || prop == PROP_TENT || prop == PROP_MINE || prop == PROP_CAMPFIRE)
        return C_LAVA;
    return prop == PROP_TREE || prop == PROP_BIG_MUSHROOM ? C_PROP : colors[world_ground(x, z)];
}

static void draw_map(const Hero heroes[], int count, int local)
{
    int cx = heroes[local].x >> 12, cz = heroes[local].z >> 12;
    for (int z = 0; z < MAP_SIZE / 4; z++)
        for (int x = 0; x < MAP_SIZE / 4; x++)
            fill(x * 4, z * 4, 4, 4, map_color(cx - 16 + x, cz - 16 + z));

    for (int i = 0; i < count; i++)
    {
        int x = 64 + (((heroes[i].x >> 12) - cx) * 4), y = 64 + (((heroes[i].z >> 12) - cz) * 4);
        if (x >= 1 && y >= 1 && x < MAP_SIZE - 5 && y < MAP_SIZE - 5)
        {
            fill(x - 1, y - 1, 6, 6, C_BACK);
            fill(x, y, 4, 4, i == local ? C_HERO : C_FRIEND);
        }
    }
}

static void draw_text(const Hero *hero)
{
    static const char *const empty[SLOT_COUNT] = {
        "fegyver", "masodkez", "fej", "test", "kez", "lab", "gyuru", "amulett",
    };
    static const int ansi[] = { 37, 32, 36, 35, 33 };

    consoleClear();
    printf("\x1b[0;17H\x1b[37m%s", content_class(hero->class_id)->name);
    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        const Item *item = &hero->equipment[slot];
        const ItemDef *def = content_item(item->base_id);
        if (def)
            printf("\x1b[%d;17H\x1b[%dm%.14s", 2 + slot * 2, ansi[item->rarity], def->name);
        else
            printf("\x1b[%d;17H\x1b[37m- %s", 2 + slot * 2, empty[slot]);
    }
    printf("\x1b[37m");
    for (int i = 0; i < 4; i++)
    {
        const SkillDef *skill = panel_skill(hero->class_id, i);
        if (skill)
            printf("\x1b[%d;%dH%.14s", 19 + i / 2 * 3, 1 + i % 2 * 16, skill->name);
    }
    printf("\x1b[16;0H%.16s", last_place);
    printf("\x1b[17;0H%s", last_sky);
}

void panel_draw(const Hero heroes[], int count, int local)
{
    const Hero *hero = &heroes[local];
    int x = hero->x >> 12, z = hero->z >> 12;
    const char *place = world_place_name(x, z);
    const char *sky = sky_name();
    bool moved = x != last_x || z != last_z;

    if (place != last_place || sky != last_sky)
        changed = true;
    if (!moved && !changed)
        return;
    last_x = x;
    last_z = z;
    last_place = place;
    last_sky = sky;

    if (changed)
    {
        memset(screen, C_BACK, sizeof(screen));
        for (int slot = 0; slot < SLOT_COUNT; slot++)
            button(SLOT_X, SLOT_Y + slot * 16 - 3, 256 - SLOT_X, 15);
        for (int i = 0; i < 4; i++)
            button(i % 2 * 128 + 1, SKILL_Y + i / 2 * 24 + 1, 126, 22);
        draw_text(hero);
        changed = false;
    }
    draw_map(heroes, count, local);
    DC_FlushRange(screen, sizeof(screen));
    dmaCopy(screen, bitmap, sizeof(screen));
}
