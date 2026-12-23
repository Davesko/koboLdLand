#include "boot.h"

#include <stdio.h>

#include "menu_style.h"

#define STEPS 4

static int step;

void boot_percent(int percent)
{
    ui_fill(29, 105, 198 * percent / 100, 8, GOLD);
    ui_flush();
}

void boot_step(const char *what)
{
    char count[16];
    snprintf(count, sizeof(count), "%d / %d", ++step, STEPS);
    panel_begin("Betöltés", count);
    card(12, 62, 232, 66, INK);
    label(28, 78, PAPER, what);
    card(27, 103, 202, 12, EDGE);
    ui_fill(29, 105, 198, 8, UI_INK);
    ui_flush();
}
