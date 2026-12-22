#include <nds.h>
#include "explore.h"
#include "panel.h"
#include "gfx.h"

int main(void)
{
    lcdMainOnTop();
    videoSetMode(MODE_0_3D);
    panel_init();
    if (!gfx_init())
    {
        panel_begin("Betöltési hiba","3D");
        label(12,65,ROSE,"A textúrák nem fértek el.");
        panel_end();
        for (;;) cothread_yield_irq(IRQ_VBLANK);
    }
    explore_run();
    return 0;
}
