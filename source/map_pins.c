#include "map_pins.h"

#include <nds.h>
#include <string.h>

#include "chart.h"
#include "menu_style.h"
#include "minimap.h"
#include "ui.h"

#define SIDE   16
#define ARROW  32              // A nyíl képe, a video memória elején
#define PINS   120
#define SLOTS  ((16 * 1024 - ARROW * ARROW) / (SIDE * SIDE))

// Ennyi különböző jel fér el egyszerre. Ha betelik, a legrégebben látott helyére kerül az új.
static struct { uint8_t shape, color; bool used; uint32_t seen; } slots[SLOTS];
static struct { int16_t x, y; uint8_t slot; } pins[PINS];
static int count, last_count;
static uint32_t frame;
static bool wanted, visible, turned;
static int16_t drawn_arrow;
static uint8_t tiles[ARROW * ARROW] ALIGN(32), arrow[ARROW * ARROW] ALIGN(32);

static uint8_t *slot_gfx(int slot) { return (uint8_t *)SPRITE_GFX_SUB + ARROW * ARROW + slot * SIDE * SIDE; }

// A sprite 8x8-as csempékből áll, soronként balról jobbra.
static void put(uint8_t *to, int side, int x, int y, int color)
{
    to[(y / 8 * (side / 8) + x / 8) * 64 + y % 8 * 8 + x % 8] = color;
}

static int pixel(int shape, int color, int x, int y) // A jel közepétől. 0: átlátszó
{
    int d = x * x + y * y;
    if (shape < MARK_ICONS)
        return chart_icon_ink(shape, x, y, color);
    switch (shape)
    {
        case PIN_DOT:  return d > 10 ? 0 : d <= 5 ? color : UI_INK;
        case PIN_SPOT: return d > 5 ? 0 : d <= 2 ? color : UI_INK;
        case PIN_STEP: return x < -1 || y < -1 || x > 2 || y > 2 ? 0 : x >= 0 && y >= 0 && x < 2 && y < 2 ? color : UI_INK;
        case PIN_LOCK: return d <= 29 && d > 10 ? color : 0;
        case PIN_NODE: return (x < 0 ? -x : x) + (y < 0 ? -y : y) > 2 ? 0 : d ? color : UI_WHITE;
        default: return 0;
    }
}

static void paint(int slot, int shape, int color)
{
    memset(tiles, 0, SIDE * SIDE);
    if (shape == PIN_NORTH)
    {
        static uint8_t ink[11 * SIDE];
        memset(ink, 0, sizeof(ink));
        int left = SIDE / 2 - ui_text_mask(ink, SIDE, SIDE - 1, "É") / 2;
        for (int pass = 0; pass < 4; pass++) // Előbb az árnyék három irányba, a végén a betű
            for (int y = 0; y < 11; y++)
                for (int x = 0; x < SIDE; x++)
                    if (ink[y * SIDE + x] && left + x + 1 < SIDE)
                        put(tiles, SIDE, left + x + (pass < 2), y + 3 + (pass == 0 || pass == 2), pass < 3 ? UI_INK : color);
    }
    else
        for (int y = 0; y < SIDE; y++)
            for (int x = 0; x < SIDE; x++)
                put(tiles, SIDE, x, y, pixel(shape, color, x - SIDE / 2, y - SIDE / 2));
    DC_FlushRange(tiles, SIDE * SIDE);
    dmaCopy(tiles, slot_gfx(slot), SIDE * SIDE);
}

static int find(int shape, int color) // Negatív: ebben a képben már nincs neki hely
{
    int oldest = 0;
    for (int i = 0; i < SLOTS; i++)
    {
        if (slots[i].used && slots[i].shape == shape && slots[i].color == color)
        {
            slots[i].seen = frame;
            return i;
        }
        if (!slots[i].used)
        {
            oldest = i;
            break; // Sorban telnek meg
        }
        if (slots[i].seen < slots[oldest].seen)
            oldest = i;
    }
    // Ami még a kijelzőn lehet, azt nem szabad átrajzolni.
    if (slots[oldest].used && slots[oldest].seen + 1 >= frame)
        return -1;
    slots[oldest].shape = shape;
    slots[oldest].color = color;
    slots[oldest].used = true;
    slots[oldest].seen = frame;
    paint(oldest, shape, color);
    return oldest;
}

void map_pins_init(void)
{
    vramSetBankI(VRAM_I_SUB_SPRITE);
    oamInit(&oamSub, SpriteMapping_1D_32, false);
    frame = 2;
}

void map_pins_begin(void)
{
    count = 0;
    frame++;
}

void map_pin(int shape, int color, int dx, int dy)
{
    enum { OUT = MAP_RADIUS + 6 };
    if (count == PINS || dx < -OUT || dx > OUT || dy < -OUT || dy > OUT || dx * dx + dy * dy > OUT * OUT)
        return;
    int slot = find(shape, color);
    if (slot < 0)
        return;
    pins[count].x = MAP_X + dx - SIDE / 2;
    pins[count].y = MAP_Y + dy - SIDE / 2;
    pins[count++].slot = slot;
}

void map_pins_show(int16_t yaw)
{
    // A nyíl csak akkor rajzolódik újra, ha látszana is a fordulás.
    int16_t turn = yaw - drawn_arrow;
    if (!visible || turn > 200 || turn < -200)
    {
        int32_t fx = sinLerp(yaw), fy = cosLerp(yaw);
        for (int y = -8; y <= 8; y++)
            for (int x = -8; x <= 8; x++)
                put(arrow, ARROW, x + ARROW / 2, y + ARROW / 2, chart_arrow_ink(x, y, fx, fy));
        drawn_arrow = yaw;
        turned = true;
    }
    // A kisebb sorszámú sprite van felül: a nyíl a 0., a többi visszafelé.
    oamSet(&oamSub, 0, MAP_X - ARROW / 2, MAP_Y - ARROW / 2, 1, 0, SpriteSize_32x32, SpriteColorFormat_256Color,
           SPRITE_GFX_SUB, -1, false, false, false, false, false);
    for (int i = 0; i < count; i++)
        oamSet(&oamSub, count - i, pins[i].x, pins[i].y, 1, 0, SpriteSize_16x16, SpriteColorFormat_256Color,
               slot_gfx(pins[i].slot), -1, false, false, false, false, false);
    if (last_count > count)
        oamClear(&oamSub, count + 1, last_count - count);
    last_count = count;
    wanted = true;
}

// Megszakításból hívják, ott nem szabad DMA-t indítani.
static void send(const void *from, void *to, int size)
{
    const uint32_t *a = from;
    volatile uint32_t *b = to;
    for (int i = 0; i < size / 4; i++)
        b[i] = a[i];
}

void map_pins_commit(void)
{
    if (!wanted && !visible)
        return;
    if (!wanted)
    {
        oamClear(&oamSub, 0, last_count + 1);
        last_count = 0;
    }
    else if (turned)
    {
        send(arrow, SPRITE_GFX_SUB, sizeof(arrow));
        turned = false;
    }
#ifdef ARM9
    send(oamSub.oamMemory, OAM_SUB, 128 * sizeof(SpriteEntry));
#endif
    visible = wanted;
    wanted = false;
}
