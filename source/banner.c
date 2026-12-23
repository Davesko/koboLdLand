#include "banner.h"

#include <string.h>

#include "overlay.h"
#include "packs.h"
#include "regions.h"
#include "ui.h"
#include "world.h"

enum { WIDTH = 256, STAY = 170, SETTLE = 45 };

static int left;

static void line(const char *text, int y, int zoom, int color)
{
    if (ui_text_width(text) * zoom > WIDTH - 8)
        zoom = 1;
    overlay_text(STRIP_PLACE, (WIDTH - ui_text_width(text) * zoom) / 2, y, zoom, color, text);
}

void banner_show(const char *title, const char *under)
{
    overlay_clear(STRIP_PLACE, 0, overlay_height(STRIP_PLACE));
    line(title, 2, 2, OVER_GOLD);
    if (under && strcmp(under, title))
        line(under, 28, 1, OVER_PAPER);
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
    if (left > 0 && --left == 0)
        banner_hide();
}

void banner_hide(void)
{
    if (left >= 0)
        overlay_clear(STRIP_PLACE, 0, overlay_height(STRIP_PLACE));
    left = -1;
}
