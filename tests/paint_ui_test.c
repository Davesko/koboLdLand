// A festőasztal kezelése: ujjal rajzolva, a képernyő helyein kopogva.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "gear.h"
#include "gfx.h"
#include "menu_style.h"
#include "paint.h"
#include "paint_ui.h"
#include "world.h"

static char said[96]; // Az utoljára kiírt állapotsor
static uint8_t pixels[UI_WIDTH];

void bag_icon_small(const Item *item, int x, int y) { (void)item; (void)x; (void)y; }
void card(int x, int y, int w, int h, int edge) { (void)x; (void)y; (void)w; (void)h; (void)edge; }
void wood(int y, int h) { (void)y; (void)h; }
void label(int x, int y, int color, const char *text)
{
    (void)color;
    if (x == 6 && y == 155)
        snprintf(said, sizeof(said), "%s", text);
}
void ui_color(int index, uint16_t color) { (void)index; (void)color; }
void ui_fill(int x, int y, int w, int h, int color) { (void)x; (void)y; (void)w; (void)h; (void)color; }
void ui_outline(int x, int y, int w, int h, int color) { (void)x; (void)y; (void)w; (void)h; (void)color; }
uint8_t *ui_row(int y) { (void)y; return pixels; }
void ui_text_center(int x, int y, const char *text, int color, bool bold)
{ (void)x; (void)y; (void)text; (void)color; (void)bold; }
int32_t world_clear_view(int32_t x, int32_t z, int32_t dx, int32_t dz, int32_t want)
{ (void)x; (void)z; (void)dx; (void)dz; return want; }

static Hero hero;

static void press(unsigned keys) { paint_ui_update(&hero, &(Input){ .pressed = keys, .held = keys }); }
static void down(int x, int y)
{
    paint_ui_update(&hero, &(Input){ .pressed = KEY_TOUCH, .held = KEY_TOUCH, .touching = true, .touch_x = x, .touch_y = y });
}
static void drag(int x, int y)
{
    paint_ui_update(&hero, &(Input){ .held = KEY_TOUCH, .touching = true, .touch_x = x, .touch_y = y });
}
static void up(void) { paint_ui_update(&hero, &(Input){ 0 }); }
static void tap(int x, int y) { down(x, y); up(); }
// A vászon egy kockájának közepe
static int cx(int x) { return 4 + x * 8 + 4; }
static int cy(int y) { return 25 + y * 8 + 4; }
static int dots(void)
{
    int n = 0;
    for (int f = 0; f < PAINT_FACES; f++)
        for (int k = 0; k < 256; k++)
            n += paint_get(paint_ui_art(PAINT_BODY), f, k % 16, k / 16) != 0;
    return n;
}

static void open_table(void)
{
    memset(&hero, 0, sizeof(hero));
    memset(&paint_mine, 0, sizeof(paint_mine));
    hero.bag_size = 1;
    hero.equipment[SLOT_BODY] = (Item){ .base_id = ITEM_LEATHER_BODY, .level = 1 };
    hero.equipment[SLOT_LEGS] = (Item){ .base_id = ITEM_LEATHER_LEGS, .level = 1 };
    paint_mine.stock[1] = 200;
    paint_mine.stock[2] = 3;
    assert(paint_ui_open(&hero) && paint_ui_art(PAINT_BODY));
}

// Összevissza nyomkodva: festék nem keletkezik és nem fordul át, két tárgy nem osztozik egy rajzon.
static void test_mess(void)
{
    Rng rng;
    rng_init(&rng, 77);
    open_table();
    hero.equipment[SLOT_HEAD] = (Item){ .base_id = ITEM_LEATHER_HEAD, .level = 1 };
    hero.equipment[SLOT_HANDS] = (Item){ .base_id = ITEM_LEATHER_HANDS, .level = 1 };
    hero.equipment[SLOT_OFFHAND] = (Item){ .base_id = ITEM_SHIELD, .level = 1 };
    for (int i = 1; i < PAINT_COLORS; i++)
        paint_mine.stock[i] = 3000 / i;
    PaintBox was = paint_mine;
    int kept = 0;
    bool touching = false;
    int x = 0, y = 0;
    for (int n = 0; n < 200000; n++)
    {
        if (!paint_ui_shown())
        {
            for (int i = 1; i < PAINT_COLORS; i++)
                assert(paint_mine.stock[i] <= was.stock[i]);
            for (int a = 0; a < SLOT_COUNT; a++)
                for (int b = 0; b < a; b++)
                    assert(!item_paint(&hero.equipment[a]) || item_paint(&hero.equipment[a]) != item_paint(&hero.equipment[b]));
            was = paint_mine;
            kept++;
            if (rng_chance(&rng, 1, 20)) // Utántöltés, hogy legyen mivel
                for (int i = 1; i < PAINT_COLORS; i++)
                    was.stock[i] += paint_add(i, 500);
            assert(paint_ui_open(&hero));
        }
        bool first = !touching && rng_chance(&rng, 1, 3);
        touching = first || (touching && !rng_chance(&rng, 1, 6));
        x = first ? rng_range(&rng, 0, 255) : fx_clamp(x + rng_range(&rng, -40, 40), 0, 255);
        y = first ? rng_range(&rng, rng_chance(&rng, 1, 8) ? 0 : 22, 191) : fx_clamp(y + rng_range(&rng, -40, 40), 0, 191);
        static const unsigned keys[] = { KEY_X, KEY_Y, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_L, KEY_A, KEY_B };
        unsigned k = rng_chance(&rng, 1, 5) ? keys[rng_range(&rng, 0, rng_chance(&rng, 1, 20) ? 8 : 6)] : 0;
        paint_ui_update(&hero, &(Input){ .pressed = k | (first ? KEY_TOUCH : 0), .held = k | (touching ? KEY_TOUCH : 0),
                                         .touching = touching, .touch_x = x, .touch_y = y });
        paint_ui_draw(&hero);
    }
    assert(kept > 100);
}

int main(void)
{
    test_mess();
    // A vászonról kihúzott toll nem fest végig a szélén.
    open_table();
    down(cx(14), cy(3));
    drag(cx(17), cy(3));
    drag(cx(17), cy(10));
    up();
    assert(dots() == 2);
    // Balra és fölfelé sem.
    down(cx(1), cy(1));
    drag(0, 0);
    drag(0, cy(8));
    up();
    assert(paint_get(paint_ui_art(PAINT_BODY), 0, 0, 5) == 0);

    // A Vissza mindig látható lépést vesz vissza, a semmit nem változtató érintést nem.
    open_table();
    tap(cx(5), cy(5));
    for (int i = 0; i < 4; i++)
        tap(cx(5), cy(5));
    assert(dots() == 1);
    press(KEY_X);
    assert(dots() == 0);

    // A kiválasztott tárgy fülére kopogva a Mégse még mindent elvet.
    open_table();
    tap(cx(5), cy(5));
    tap(2 + PAINT_BODY * 22 + 5, 8);
    press(KEY_B);
    assert(!paint_ui_shown() && !paint_art(&hero.equipment[SLOT_BODY]) && paint_mine.stock[1] == 200);

    // Húzás közben is szól, ha elfogyott a festék.
    open_table();
    press(KEY_RIGHT);
    down(cx(2), cy(2));
    paint_ui_draw(&hero);
    drag(cx(9), cy(2));
    paint_ui_draw(&hero);
    assert(dots() == 3 && !strcmp(said, "Elfogyott ez a festék."));

    // Ha minden rajzhely foglalt, az már az elején kiderül.
    open_table();
    static Item full[ITEM_ART_MAX];
    hero.bag_size = 0;
    for (int i = 0; i < ITEM_ART_MAX && i < BAG_MAX; i++)
    {
        full[i] = (Item){ .base_id = ITEM_LEATHER_BODY, .level = 1, .affixes[EXTRA_PAINT].extra = i + 1 };
        hero.bag[i] = full[i];
        hero.bag_size = i + 1;
    }
    paint_ui_close(&hero, false);
    assert(paint_ui_open(&hero));
    paint_ui_draw(&hero);
    assert(!strncmp(said, "Betelt", 6));

    // Kész: a rajz a tárgyhoz kerül.
    open_table();
    tap(cx(5), cy(5));
    press(KEY_A);
    assert(!paint_ui_shown() && paint_art(&hero.equipment[SLOT_BODY]) && paint_mine.stock[1] == 199);
    puts("A festőasztal jó.");
    return 0;
}
