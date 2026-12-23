#include "casino_felt.h"

#include <stdio.h>

#include "roulette.h"

// Legfelül a hármas oszlop (3, 6, 9...), alul az egyes, balról jobbra nőnek a számok.
#define RIGHT  (FELT_X + 12 * FELT_W)
#define BOTTOM (FELT_Y + 3 * FELT_H)
#define EDGE   4 // Ennyi képpontra a vonaltól még a két szám közé esik

int felt_at(int x, int y)
{
    int gx = x - FELT_X, gy = y - FELT_Y;
    if (y >= FELT_DOZEN && y < FELT_EVEN)
        return gx >= 0 && x < RIGHT ? SPOT_DOZEN + gx / (4 * FELT_W) : -1;
    if (y >= FELT_EVEN && y < FELT_END)
        return gx >= 0 && x < RIGHT ? SPOT_LOW + gx / (2 * FELT_W) : -1;
    if (gy < -3 || y >= FELT_DOZEN || gx < -FELT_W)
        return -1;
    gy = gy < 0 ? 0 : gy;
    int band = gy / FELT_H > 2 ? 2 : gy / FELT_H, oy = gy - band * FELT_H, r = 2 - band;
    bool foot = gy >= 3 * FELT_H - EDGE;
    // Két sor közötti vonal: az alsó szám oszlopa, vagy -1.
    int line = foot ? -1 : oy < EDGE && band > 0 ? r : oy >= FELT_H - EDGE && band < 2 ? r - 1 : -1;
    if (gx < -EDGE)
        return 0;
    if (gx <= EDGE)
        return foot ? SPOT_FIRST : line >= 0 ? SPOT_TRIO + line : SPOT_ZERO + r;
    if (x >= RIGHT)
        return x < RIGHT + 27 ? SPOT_COLUMN + r : -1;
    int c = gx / FELT_W, ox = gx % FELT_W;
    int side = ox < EDGE && c > 0 ? c - 1 : ox >= FELT_W - EDGE && c < 11 ? c : -1;
    if (foot)
        return side >= 0 ? SPOT_SIX + side : SPOT_STREET + c;
    if (side >= 0)
        return line >= 0 ? SPOT_CORNER + side * 2 + line : SPOT_SPLIT_H + side * 3 + r;
    return line >= 0 ? SPOT_SPLIT_V + c * 2 + line : c * 3 + r + 1;
}

static int middle(int c) { return FELT_X + c * FELT_W + FELT_W / 2; }
static int edge(int c) { return FELT_X + (c + 1) * FELT_W; }
static int level(int r) { return FELT_Y + (2 - r) * FELT_H + FELT_H / 2; }
static int between(int r) { return FELT_Y + (2 - r) * FELT_H; }

void felt_place(int s, int *x, int *y)
{
    if (s == 0)                 *x = FELT_X - 9, *y = level(1);
    else if (s < SPOT_SPLIT_H)  *x = middle((s - 1) / 3), *y = level((s - 1) % 3);
    else if (s < SPOT_SPLIT_V)  s -= SPOT_SPLIT_H, *x = edge(s / 3), *y = level(s % 3);
    else if (s < SPOT_ZERO)     s -= SPOT_SPLIT_V, *x = middle(s / 2), *y = between(s % 2);
    else if (s < SPOT_TRIO)     *x = FELT_X, *y = level(s - SPOT_ZERO);
    else if (s < SPOT_STREET)   *x = FELT_X, *y = between(s - SPOT_TRIO);
    else if (s < SPOT_FIRST)    *x = middle(s - SPOT_STREET), *y = BOTTOM - 1;
    else if (s == SPOT_FIRST)   *x = FELT_X, *y = BOTTOM - 1;
    else if (s < SPOT_SIX)      s -= SPOT_CORNER, *x = edge(s / 2), *y = between(s % 2);
    else if (s < SPOT_DOZEN)    *x = edge(s - SPOT_SIX), *y = BOTTOM - 1;
    else if (s < SPOT_COLUMN)   *x = FELT_X + (s - SPOT_DOZEN) * 4 * FELT_W + 2 * FELT_W, *y = (FELT_DOZEN + FELT_EVEN) / 2;
    else if (s < SPOT_LOW)      *x = RIGHT + 13, *y = level(s - SPOT_COLUMN);
    else                        *x = FELT_X + (s - SPOT_LOW) * 2 * FELT_W + FELT_W, *y = (FELT_EVEN + FELT_END) / 2;
}

const char *felt_name(int s)
{
    static char text[40];
    static const char *const outside[] = { "1-18", "Páros", "Piros", "Fekete", "Páratlan", "19-36" };
    if (s < SPOT_SPLIT_H)
        snprintf(text, sizeof(text), "%d telitalálat", s);
    else if (s >= SPOT_LOW)
        return outside[(s - SPOT_LOW) % 6];
    else if (s >= SPOT_COLUMN)
        snprintf(text, sizeof(text), "%d. oszlop", s - SPOT_COLUMN + 1);
    else if (s >= SPOT_DOZEN)
        snprintf(text, sizeof(text), "%d. tucat", s - SPOT_DOZEN + 1);
    else
    {
        int at = 0;
        for (int n = 0, first = 1; n < 37; n++)
            if (roulette_covers(s, n))
            {
                at += snprintf(text + at, sizeof(text) - at, first ? "%d" : "-%d", n);
                first = 0;
            }
    }
    return text;
}
