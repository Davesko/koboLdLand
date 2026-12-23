#include <nds.h>
#include "overlay.h"
#include "explore.h"
#include "panel.h"
#include "menu_style.h"
#include "gfx.h"

int main(void)
{
    // Végzetes hibánál kiírja az adatait, különben csak lefagyna a kép.
    defaultExceptionHandler();
    lcdMainOnTop();
    videoSetMode(MODE_0_3D);
    panel_init();
    menu_colors();
    if (!gfx_init())
    {
        panel_begin("Betöltési hiba","3D");
        label(12,65,ROSE,"A textúrák nem fértek el.");
        ui_flush();
        for (;;) cothread_yield_irq(IRQ_VBLANK);
    }
    overlay_init();
    explore_run();
    return 0;
}
