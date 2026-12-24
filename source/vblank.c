#include "vblank.h"

#include <nds.h>

#include "gfx.h"
#include "map_pins.h"
#include "minimap.h"
#include "nameplate.h"

// A képernyő a 192. sorig tart, a 3D chip a 214.-ben kezdi a következő képet.
#define FIRST 192
#define LAST  204 // Ennél később már nem indul új másolás

static volatile bool fresh;

static bool time_left(void) { int line = REG_VCOUNT; return line >= FIRST && line < LAST; }

// Itt nincs DMA: a rajzparancsokat épp küldheti egy, és kettő egyszerre hibázhat.
static void vblank(void)
{
    if (fresh && time_left())
    {
        fresh = false;
        minimap_commit();
        map_pins_commit();
    }
    if (time_left())
        gfx_paint_upload();
    if (time_left())
        nameplate_upload();
}

void vblank_init(void) { irqSet(IRQ_VBLANK, vblank); }

void vblank_hold(void)
{
    fresh = false;
    COMPILER_MEMORY_BARRIER();
}

void vblank_release(void)
{
    COMPILER_MEMORY_BARRIER();
    fresh = true;
}
