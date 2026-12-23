#include "banner.h"

#include <nds.h>
#include <string.h>

#include "packs.h"
#include "regions.h"
#include "ui.h"
#include "world.h"

// Szöveges háttér a 3D kép előtt, saját képpontokkal: a csempéi egy 256x40-es képet adnak.
enum { ROWS = 5, TOP = 3, WIDTH = 256, HEIGHT = ROWS * 8, STAY = 170, SETTLE = 45 };
enum { CLEAR, INK, TITLE, UNDER };

static int layer = -1, left;
static uint32_t tiles[ROWS * 32 * 8]; // 4 bit képpontonként

static void dot(int x, int y, int color)
{
    if ((unsigned)x >= WIDTH || (unsigned)y >= HEIGHT)
        return;
    uint32_t *row = &tiles[(y / 8 * 32 + x / 8) * 8 + y % 8];
    int shift = x % 8 * 4;
    *row = (*row & ~(15u << shift)) | (uint32_t)color << shift;
}

static int pen_x, pen_y, pen_zoom, pen_color, pen_edge;
static void pen(int u, int v)
{
    for (int b = -pen_edge; b < pen_zoom + pen_edge; b++)
        for (int a = -pen_edge; a < pen_zoom + pen_edge; a++)
            dot(pen_x + u * pen_zoom + a, pen_y + v * pen_zoom + b, pen_color);
}

static void line(const char *text, int y, int zoom, int color)
{
    if (ui_text_width(text) * zoom > WIDTH - 8)
        zoom = 1;
    pen_x = (WIDTH - ui_text_width(text) * zoom) / 2;
    pen_y = y;
    pen_zoom = zoom;
    pen_color = INK;
    pen_edge = 1;
    ui_text_dots(text, pen);
    pen_color = color;
    pen_edge = 0;
    ui_text_dots(text, pen);
}

void banner_init(void)
{
    vramSetBankE(VRAM_E_MAIN_BG);
    layer = bgInit(1, BgType_Text4bpp, BgSize_T_256x256, 0, 1);
    bgHide(layer);
    bgSetPriority(0, 1); // A 3D kép mögé kerül
    bgSetPriority(layer, 0);
    BG_PALETTE[INK] = RGB15(3, 2, 4);
    BG_PALETTE[TITLE] = RGB15(31, 27, 12);
    BG_PALETTE[UNDER] = RGB15(29, 28, 25);
    uint16_t *map = bgGetMapPtr(layer);
    for (int i = 0; i < 32 * 32; i++)
        map[i] = i >= TOP * 32 && i < (TOP + ROWS) * 32 ? i - TOP * 32 + 1 : 0;
    memset(tiles, 0, sizeof(tiles));
    dmaCopy(tiles, bgGetGfxPtr(layer), 32); // A 0. csempe üres
}

void banner_show(const char *title, const char *under)
{
    memset(tiles, 0, sizeof(tiles));
    line(title, 2, 2, TITLE);
    if (under && strcmp(under, title))
        line(under, 28, 1, UNDER);
    DC_FlushRange(tiles, sizeof(tiles));
    dmaCopy(tiles, (uint8_t *)bgGetGfxPtr(layer) + 32, sizeof(tiles));
    bgShow(layer);
    left = STAY;
}

void banner_place(int32_t x, int32_t z)
{
    static const char *shown, *seen;
    static int steady;
    const char *name = world_place_name(x >> 12, z >> 12);
    // Határon sétálva ne villogjon: csak ha már egy ideje ott jár.
    steady = name == seen ? steady + 1 : 0;
    seen = name;
    if (name == shown || steady < SETTLE)
        return;
    shown = name;
    if (indoor(z >> 12))
        return;
    banner_show(name, region_name(habitat(x >> 12, z >> 12)));
}

void banner_update(void)
{
    if (left && --left == 0)
        banner_hide();
}

void banner_hide(void)
{
    left = 0;
    if (layer >= 0)
        bgHide(layer);
}
