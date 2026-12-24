#include "ui.h"

#include <nds.h>
#include <string.h>

#include "ui_names.h"
#include "uisheet.h"

#define GLYPHS       113 // 95 ASCII, majd az ékezetes betűk
#define GLYPH_W      8
#define GLYPH_H      11
#define GLYPH_INK    5
#define SPACE_WIDTH  3
#define RAMP_COLORS  4

static uint8_t screen[UI_WIDTH * UI_HEIGHT] ALIGN(32);
static uint16_t *bitmap;
static int dirty_top, dirty_bottom; // Az első változott és az utolsó utáni sor
static uint8_t darker[256];         // Minden szín sötétebb párja
static uint8_t glyph_width[GLYPHS];
static uint8_t glyph_rows[GLYPHS][GLYPH_H]; // Soronként nyolc képpont, a 0. bit a bal szélső

uint8_t ui_sheet(int x, int y)
{
    return ((const uint8_t *)uisheetBitmap)[y * UI_WIDTH + x];
}

static void find_darker(void)
{
    const uint16_t *palette = (const uint16_t *)uisheetPal;
    for (int i = 0; i < 256; i++)
    {
        int r = (palette[i] & 31) * 2 / 5, g = (palette[i] >> 5 & 31) * 2 / 5;
        int b = (palette[i] >> 10 & 31) * 2 / 5;
        int best = 1 << 30;
        // A 8-as alatti helyek nem valódi színek.
        for (int j = 8; j < 256; j++)
        {
            int dr = (palette[j] & 31) - r, dg = (palette[j] >> 5 & 31) - g;
            int db = (palette[j] >> 10 & 31) - b;
            int distance = dr * dr + dg * dg + db * db;
            if (distance < best)
            {
                best = distance;
                darker[i] = j;
            }
        }
    }
}

static void measure_glyphs(void)
{
    for (int i = 0; i < GLYPHS; i++)
    {
        int width = 0;
        for (int y = 0; y < GLYPH_H; y++)
            for (int x = 0; x < GLYPH_W; x++)
                if (ui_sheet(i % 32 * GLYPH_W + x, SHEET_FONT + i / 32 * GLYPH_H + y) == GLYPH_INK)
                {
                    glyph_rows[i][y] |= 1 << x;
                    width = x >= width ? x + 1 : width;
                }
        glyph_width[i] = width ? width : SPACE_WIDTH;
    }
}

void ui_color(int index, uint16_t color) { BG_PALETTE_SUB[index] = SPRITE_PALETTE_SUB[index] = color; } // A térkép jelei sprite-ok

void ui_init(void)
{
    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    int layer = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    bgSetPriority(layer, 0); // Legfelül: a 0. színén át látszik a kerek térkép (minimap.c)
    bitmap = bgGetGfxPtr(layer);

    const uint16_t *palette = (const uint16_t *)uisheetPal;
    for (int i = 1; i < 256; i++)
        ui_color(i, palette[i]);
    BG_PALETTE_SUB[0] = 0; // A lapon ez az átlátszó szín, a képernyőn a háttér

    find_darker();
    measure_glyphs();
    dirty_top = 0;
    dirty_bottom = UI_HEIGHT;
}

void ui_flush(void)
{
    if (dirty_top >= dirty_bottom)
        return;
    int start = dirty_top * UI_WIDTH, size = (dirty_bottom - dirty_top) * UI_WIDTH;
    DC_FlushRange(screen + start, size);
    dmaCopy(screen + start, (uint8_t *)bitmap + start, size);
    dirty_top = UI_HEIGHT;
    dirty_bottom = 0;
}

static void touch_rows(int y, int h)
{
    int end = y + h < UI_HEIGHT ? y + h : UI_HEIGHT;
    if (y < dirty_top)
        dirty_top = y > 0 ? y : 0;
    if (end > dirty_bottom)
        dirty_bottom = end;
}

uint8_t *ui_row(int y)
{
    touch_rows(y, 1);
    return &screen[y * UI_WIDTH];
}

void ui_background(int sheet_y, int x, int y, int w, int h)
{
    touch_rows(y, h);
    for (int row = y; row < y + h; row++)
        memcpy(&screen[row * UI_WIDTH + x],
               (const uint8_t *)uisheetBitmap + (sheet_y + row) * UI_WIDTH + x, w);
}

void ui_tile(int sheet_y, int tile_h, int y, int h)
{
    touch_rows(y, h);
    for (int row = y; row < y + h; row++)
        memcpy(&screen[row * UI_WIDTH],
               (const uint8_t *)uisheetBitmap + (sheet_y + row % tile_h) * UI_WIDTH, UI_WIDTH);
}

static int recolor(int color, int ramp)
{
    return color <= RAMP_COLORS ? UI_RAMP(ramp, color - 1) : color;
}

void ui_sprite(int sheet_x, int sheet_y, int w, int h, int x, int y, int ramp)
{
    touch_rows(y, h);
    for (int v = 0; v < h; v++)
        for (int u = 0; u < w; u++)
        {
            int color = ui_sheet(sheet_x + u, sheet_y + v);
            if (color)
                screen[(y + v) * UI_WIDTH + x + u] = recolor(color, ramp);
        }
}

void ui_sprite_double(int sheet_x, int sheet_y, int w, int h, int x, int y, int ramp)
{
    touch_rows(y, h * 2);
    for (int v = 0; v < h * 2; v++)
        for (int u = 0; u < w * 2; u++)
        {
            int color = ui_sheet(sheet_x + u / 2, sheet_y + v / 2);
            if (color)
                screen[(y + v) * UI_WIDTH + x + u] = recolor(color, ramp);
        }
}

static int skill_row(int icon)
{
    return icon < 24 ? SHEET_SKILLS + icon / 8 * 32 : SHEET_SKILLS_MORE + (icon - 24) / 8 * 32;
}

void ui_skill(int skill_id, int x, int y)
{
    int icon = skill_id - 1;
    ui_sprite(icon % 8 * 32, skill_row(icon), 32, 32, x, y, RAMP_GOLD);
}

void ui_skill_small(int skill_id, int x, int y)
{
    int icon = skill_id - 1;
    for (int v = 0; v < 22; v++)
    {
        const uint8_t *from = (const uint8_t *)uisheetBitmap + (skill_row(icon) + v * 32 / 22) * UI_WIDTH + icon % 8 * 32;
        uint8_t *to = ui_row(y + v) + x;
        for (int u = 0; u < 22; u++)
        {
            int c = from[u * 32 / 22];
            if (c)
                to[u] = recolor(c, RAMP_GOLD);
        }
    }
}

// A tollal húzott dolgok a képernyő szélén kilógnak: ami kívül van, az nem íródhat a memóriába.
void ui_fill(int x, int y, int w, int h, int color)
{
    if (x < 0)
        w += x, x = 0;
    if (y < 0)
        h += y, y = 0;
    if (w > UI_WIDTH - x)
        w = UI_WIDTH - x;
    if (h > UI_HEIGHT - y)
        h = UI_HEIGHT - y;
    if (w <= 0 || h <= 0)
        return;
    touch_rows(y, h);
    for (int row = y; row < y + h; row++)
        memset(&screen[row * UI_WIDTH + x], color, w);
}

void ui_outline(int x, int y, int w, int h, int color)
{
    ui_fill(x, y, w, 1, color);
    ui_fill(x, y + h - 1, w, 1, color);
    ui_fill(x, y, 1, h, color);
    ui_fill(x + w - 1, y, 1, h, color);
}

void ui_darken(int x, int y, int w, int h)
{
    touch_rows(y, h);
    for (int row = y; row < y + h; row++)
        for (int i = row * UI_WIDTH + x; i < row * UI_WIDTH + x + w; i++)
            screen[i] = darker[screen[i]];
}

// A következő betű sorszáma a lapon. A szöveget a betű utánra lépteti.
static int next_glyph(const char **text)
{
    // A két bájtos UTF-8 kódok a lap ékezetes betűinek sorrendjében.
    static const uint16_t accents[] = {
        0xc3a1, 0xc3a9, 0xc3ad, 0xc3b3, 0xc3b6, 0xc591, 0xc3ba, 0xc3bc, 0xc5b1,
        0xc381, 0xc389, 0xc38d, 0xc393, 0xc396, 0xc590, 0xc39a, 0xc39c, 0xc5b0,
    };
    const uint8_t *s = (const uint8_t *)*text;
    if (s[0] < 0x80 || !s[1])
    {
        *text += 1;
        return s[0] >= 32 && s[0] < 127 ? s[0] - 32 : '?' - 32;
    }
    *text += 2;
    for (int i = 0; i < 18; i++)
        if (accents[i] == (s[0] << 8 | s[1]))
            return 95 + i;
    return '?' - 32;
}

static void draw_glyph(int glyph, int x, int y, int color)
{
    if (x <= -GLYPH_W || x >= UI_WIDTH)
        return;
    // Ami a képernyő szélein túl lenne, arra már a maszkban sincs bit.
    int cut = x < 0 ? 0xff << -x : x > UI_WIDTH - GLYPH_W ? 0xff >> (x - UI_WIDTH + GLYPH_W) : 0xff;
    for (int v = y < 0 ? -y : 0; v < GLYPH_H && y + v < UI_HEIGHT; v++)
    {
        uint8_t *to = &screen[(y + v) * UI_WIDTH + x];
        for (int bits = glyph_rows[glyph][v] & cut; bits; bits >>= 1, to++)
            if (bits & 1)
                *to = color;
    }
}

int ui_text(int x, int y, const char *text, int color, bool shadow)
{
    int start = x;
    touch_rows(y, GLYPH_H + 1 > UI_HEIGHT - y ? UI_HEIGHT - y : GLYPH_H + 1);
    while (*text)
    {
        int glyph = next_glyph(&text);
        if (shadow)
        {
            draw_glyph(glyph, x + 1, y, UI_INK);
            draw_glyph(glyph, x, y + 1, UI_INK);
            draw_glyph(glyph, x + 1, y + 1, UI_INK);
        }
        draw_glyph(glyph, x, y, color);
        x += glyph_width[glyph] + 1;
    }
    return x - start;
}

void ui_text_clip(int x, int y, const char *text, int color, int left, int right)
{
    touch_rows(y, GLYPH_H);
    while (*text && x < right)
    {
        int glyph = next_glyph(&text), width = glyph_width[glyph];
        for (int v = 0; v < GLYPH_H && x + width > left; v++)
            for (int u = 0; u < width; u++)
                if (x + u >= left && x + u < right && glyph_rows[glyph][v] >> u & 1)
                    screen[(y + v) * UI_WIDTH + x + u] = color;
        x += width + 1;
    }
}

void ui_text_dots(const char *text, void (*dot)(int x, int y))
{
    int x = 0;
    while (*text)
    {
        int glyph = next_glyph(&text);
        for (int v = 0; v < GLYPH_H; v++)
            for (int u = 0; u < glyph_width[glyph]; u++)
                if (glyph_rows[glyph][v] >> u & 1)
                    dot(x + u, v);
        x += glyph_width[glyph] + 1;
    }
}

int ui_glyph(const char **text, int *width)
{
    int glyph = next_glyph(text);
    *width = glyph_width[glyph];
    return glyph;
}

int ui_text_width(const char *text)
{
    int width = 0;
    while (*text)
        width += glyph_width[next_glyph(&text)] + 1;
    return width;
}

int ui_text_mask(uint8_t *to, int pitch, int max_width, const char *text)
{
    int x = 0;
    while (*text)
    {
        int glyph = next_glyph(&text);
        if (x + glyph_width[glyph] > max_width)
            break;
        for (int v = 0; v < GLYPH_H; v++)
            for (int u = 0; u < glyph_width[glyph]; u++)
                if (glyph_rows[glyph][v] >> u & 1)
                    to[v * pitch + x + u] = 1;
        x += glyph_width[glyph] + 1;
    }
    return x;
}

void ui_text_center(int x, int y, const char *text, int color, bool shadow)
{
    ui_text(x - ui_text_width(text) / 2, y, text, color, shadow);
}

const char *ui_name(const char *name)
{
    for (unsigned i = 0; i < sizeof(ui_names) / sizeof(ui_names[0]); i++)
        if (!strcmp(name, ui_names[i][0]))
            return ui_names[i][1];
    return name;
}
