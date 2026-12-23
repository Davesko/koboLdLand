#include "overlay.h"

#include <nds.h>
#include <string.h>

#include "kobold.h"
#include "ui.h"

// Mindegyik sáv teljes szélességű, saját csempékkel. top: a képernyő csempesora.
static const struct { uint8_t top, rows, first; } strips[STRIPS] = {
    [STRIP_TARGET] = { 0, 4, 0 }, [STRIP_PLACE] = { 5, 5, 4 }, [STRIP_LOOT] = { 17, 7, 9 },
};
enum { ALL_ROWS = 16, WIDTH = 256, RARITIES = 5 };

static int layer = -1;
static uint32_t tiles[ALL_ROWS * 32 * 8]; // 4 bit képpontonként
static uint32_t dirty; // Csempesoronként egy bit
static bool shown;

static void dot(StripId strip, int x, int y, int color)
{
    if ((unsigned)x >= WIDTH || (unsigned)y >= strips[strip].rows * 8u)
        return;
    int line = strips[strip].first + y / 8, shift = x % 8 * 4;
    uint32_t *row = &tiles[(line * 32 + x / 8) * 8 + y % 8];
    *row = (*row & ~(15u << shift)) | (uint32_t)color << shift;
    dirty |= 1u << line;
}

static struct { StripId strip; int x, y, zoom, color, edge; } pen;
static void draw(int u, int v)
{
    for (int b = -pen.edge; b < pen.zoom + pen.edge; b++)
        for (int a = -pen.edge; a < pen.zoom + pen.edge; a++)
            dot(pen.strip, pen.x + u * pen.zoom + a, pen.y + v * pen.zoom + b, pen.color);
}

void overlay_init(void)
{
    vramSetBankE(VRAM_E_MAIN_BG);
    layer = bgInit(1, BgType_Text4bpp, BgSize_T_256x256, 0, 1);
    bgHide(layer);
    bgSetPriority(0, 1); // A 3D kép mögé kerül
    bgSetPriority(layer, 0);
    static const uint16_t colors[OVER_RARITY] = {
        0, RGB15(3, 2, 4), RGB15(31, 27, 12), RGB15(29, 28, 25), RGB15(31, 9, 8), RGB15(11, 28, 9), RGB15(12, 21, 31),
        RGB15(23, 13, 31), RGB15(9, 8, 11),
    };
    for (int i = 1; i < OVER_RARITY; i++)
        BG_PALETTE[i] = colors[i];
    for (int i = 0; i < RARITIES; i++)
        BG_PALETTE[OVER_RARITY + i] = rarity_color(i);
    uint16_t *map = bgGetMapPtr(layer);
    memset(tiles, 0, sizeof(tiles));
    dmaCopy(tiles, bgGetGfxPtr(layer), 32); // A 0. csempe üres
    for (int i = 0; i < 32 * 32; i++)
        map[i] = 0;
    for (int s = 0; s < STRIPS; s++)
        for (int i = 0; i < strips[s].rows * 32; i++)
            map[strips[s].top * 32 + i] = strips[s].first * 32 + i + 1;
    dirty = (1u << ALL_ROWS) - 1;
}

void overlay_show(bool on)
{
    if (layer < 0 || on == shown)
        return;
    shown = on;
    if (on)
        bgShow(layer);
    else
        bgHide(layer);
}

int overlay_height(StripId strip) { return strips[strip].rows * 8; }

void overlay_clear(StripId strip, int y, int h) { overlay_fill(strip, 0, y, WIDTH, h, OVER_CLEAR); }

void overlay_fill(StripId strip, int x, int y, int w, int h, int color)
{
    for (int v = y; v < y + h; v++)
        for (int u = x; u < x + w;)
        {
            // Egész csempesorokat egyben: a törlés így nem kerül semmibe.
            if (u % 8 == 0 && u + 8 <= x + w && u >= 0 && u < WIDTH && v >= 0 && v < strips[strip].rows * 8)
            {
                int line = strips[strip].first + v / 8;
                tiles[(line * 32 + u / 8) * 8 + v % 8] = color * 0x11111111u;
                dirty |= 1u << line;
                u += 8;
            }
            else
                dot(strip, u++, v, color);
        }
}

void overlay_text(StripId strip, int x, int y, int zoom, int color, const char *text)
{
    pen.strip = strip;
    pen.x = x;
    pen.y = y;
    pen.zoom = zoom;
    pen.color = OVER_INK;
    pen.edge = 1;
    ui_text_dots(text, draw);
    pen.color = color;
    pen.edge = 0;
    ui_text_dots(text, draw);
}

void overlay_flush(void)
{
    if (layer < 0 || !dirty)
        return;
    for (int line = 0; line < ALL_ROWS; line++)
        if (dirty >> line & 1)
        {
            uint32_t *from = &tiles[line * 32 * 8];
            DC_FlushRange(from, 32 * 32);
            dmaCopy(from, (uint8_t *)bgGetGfxPtr(layer) + 32 + line * 32 * 32, 32 * 32);
        }
    dirty = 0;
}
