// Az éneklés képernyője: a hangok jobbról jönnek, a karikában kell koppintani.
#include "sing.h"

#include <nds.h>

#include "menu_style.h"

#define RING_X 52
#define LANE_Y 82
#define SPEED  2 // Képpont képkockánként

static void disc(int x, int y, int r, int color)
{
    for (int k = -r; k <= r; k++)
    {
        int w = 0;
        while ((w + 1) * (w + 1) + k * k <= r * r)
            w++;
        int from = x - w, to = x + w + 1;
        if (from < 8)
            from = 8;
        if (to > 248)
            to = 248;
        if (from < to)
            ui_fill(from, y + k, to - from, 1, color);
    }
}

void sing_draw(void)
{
    static const char *const lines[] = {
        "Kilenc napja nincs cigi...", "Kilenc napja nincs álom...", "Csille, csille, hozz haza...", "BÓ-DOG VA-GYOK, BÓ-DOG!",
    };
    int clock = sing_clock(), beat = (clock - SING_LEAD + SING_BEAT / 2) / SING_BEAT;
    wood(0, 156);
    card(4, 4, 248, 40, INK);
    ui_text_center(128, 10, "Énekelj a Bányarémnek!", GOLD, true);
    ui_text_center(128, 27, lines[(beat < 0 ? 0 : beat) >> 3 & 3], PAPER, false);
    card(4, 48, 248, 68, NIGHT);
    ui_fill(8, LANE_Y, 240, 1, SLATE);
    int off = clock - SING_LEAD - beat * SING_BEAT;
    bool now = beat >= 0 && sing_note(beat) && off >= -SING_WINDOW && off <= SING_WINDOW;
    disc(RING_X, LANE_Y, 19, now ? MINT : GOLD);
    disc(RING_X, LANE_Y, 16, NIGHT);
    for (int k = beat < 0 ? 0 : beat; k < beat + 5; k++)
    {
        int x = RING_X + (SING_LEAD + k * SING_BEAT - clock) * SPEED;
        if (sing_note(k) && x > 8 && x < 246)
            disc(x, LANE_Y, 9, k & 3 ? PLUM : ROSE);
    }
    for (int i = 0; i < SING_FAULTS; i++)
        disc(16 + i * 14, 136, 5, i < SING_FAULTS - sing_faults() ? MINT : SLATE);
    label(62, 124, PAPER, "Bökj, amikor a hang a karikába ér!");
    label(62, 138, MUTE, "START: abbahagyod, baj nélkül");
}
