#include "shape.h"

#include <stdlib.h>

#include "fx.h"
#include "noise.h"

#define P(n) ((int16_t)((n) * 256))
typedef struct { uint8_t region; Oval o; } Part;
static const Part parts[] = {
    { LAND_SNOW, { P(28), P(8), P(10.5), P(5.2) } }, { LAND_BLACK, { P(45), P(8.8), P(10), P(5.6) } },
    { LAND_GREEN, { P(17.5), P(26.5), P(10.6), P(8.2) } }, { LAND_NIGHT, { P(9.5), P(38.5), P(7.4), P(7.4) } },
    { LAND_GOLD, { P(21.5), P(41.5), P(8.5), P(8) } }, { LAND_JUNGLE, { P(15.5), P(53), P(9), P(5.8) } },
    { LAND_ASH, { P(52), P(27), P(8.8), P(7.2) } }, { LAND_LAVA, { P(61), P(37.5), P(7), P(8.6) } },
    { LAND_SAND, { P(51.5), P(48.5), P(10.8), P(8.4) } },
    { LAND_SMOKE, { P(79), P(8.5), P(5.4), P(5.8) } }, { LAND_SMOKE, { P(85.5), P(13), P(4.6), P(4.4) } },
    { LAND_SMOKE, { P(85), P(5), P(4.4), P(3) } },
    { LAND_EMBER, { P(78.5), P(28), P(4.6), P(5.6) } }, { LAND_EMBER, { P(85.5), P(30.5), P(5), P(5) } },
    { LAND_EMBER, { P(81.5), P(35.5), P(5.4), P(3.2) } },
};
#define PARTS ((int)(sizeof(parts) / sizeof(parts[0])))
#define HOME_PARTS 9

// Szarvasliget szigete a főváros öble előtt. Az öböl nem marja el.
static const Oval hart = { P(36), P(25), P(3.9), P(3.9) };

// e^(-1,6 d) 4096-szorosa, d 1/16-onként
static const uint16_t fade[] = {
    4096, 3706, 3354, 3034, 2746, 2484, 2248, 2034, 1840, 1665, 1507, 1363,
    1234, 1116, 1010, 914, 827, 748, 677, 613, 554, 502, 454, 411,
    372, 336, 304, 275, 249, 225, 204, 185, 167, 151, 137, 124,
    112, 101, 92, 83, 75, 68, 61, 56, 50, 46, 41, 37,
    34, 31, 28, 25, 23, 20, 18, 17, 15, 14, 12, 11,
    10, 9, 8, 8, 7, 6, 6, 5, 5, 4, 4, 3,
    3, 3, 3, 2, 2, 2, 2, 2, 1,
};

// Két táj közt hegylánc, folyó vagy lassú átmenet van.
enum { OPEN, CHAIN, RIVER };
static int border(int a, int b)
{
    if (a > b) { int c = a; a = b; b = c; }
    switch (a * 16 + b)
    {
        case LAND_GREEN * 16 + LAND_NIGHT: case LAND_SNOW * 16 + LAND_BLACK: case LAND_ASH * 16 + LAND_LAVA:
        case LAND_LAVA * 16 + LAND_SAND: case LAND_GOLD * 16 + LAND_JUNGLE:
            return CHAIN;
        case LAND_NIGHT * 16 + LAND_GOLD: case LAND_ASH * 16 + LAND_SAND:
            return RIVER;
        default:
            return OPEN;
    }
}

Shape shape_at(int u, int v)
{
    Shape out = { -8000, LAND_NONE, 0, SHAPE_FAR };
    int px = u >> 3, pz = v >> 3, nx = u >> 5, nz = v >> 5; // 1/256 és 1/64 darab
    bool home = px < 72 * 256;
    int first = home ? 0 : pz < 20 * 256 ? HOME_PARTS : HOME_PARTS + 3, last = home ? HOME_PARTS : first + 3;
    // Az ellipszisek nagy léptékben is elhajlanak.
    int swing = home ? 2700 : 1300;
    px += (noise_turned(nx + 900, nz + 40, 760) - FX_ONE / 2) * swing / FX_ONE + (noise_turned(nx + 77, nz + 5010, 330) - FX_ONE / 2) * swing / 2 / FX_ONE;
    pz += (noise_turned(nx + 4100, nz + 990, 760) - FX_ONE / 2) * swing / FX_ONE + (noise_turned(nx + 3300, nz + 13, 330) - FX_ONE / 2) * swing / 2 / FX_ONE;
    int sum = 0, near = 1 << 28, next = 1 << 28, other = 0;
    for (int i = first; i < last; i++)
    {
        const Part *p = &parts[i];
        int x = clamp_to((px - p->o.x) * 256 / p->o.w, 2000), z = clamp_to((pz - p->o.z) * 256 / p->o.h, 2000);
        int d = (x * x + z * z) >> 8;
        if (d < 80 * 16)
            sum += fade[d >> 4] + (fade[(d >> 4) + 1] - fade[d >> 4]) * (d & 15) / 16;
        if (d < near)
        {
            if (p->region != out.region)
            {
                next = near;
                other = out.region;
            }
            near = d;
            out.region = p->region;
        }
        else if (d < next && p->region != out.region)
        {
            next = d;
            other = p->region;
        }
    }
    if (home)
    {
        // A főváros öble a nyílt tengerre néz. A helye pontos, nem hajlik el.
        int x = (u >> 3) - P(31.5), z = (v >> 3) - P(26), d = ((x * 256 / P(5.6)) * (x * 256 / P(5.6)) + (z * 256 / P(4.4)) * (z * 256 / P(4.4))) >> 8;
        if (d < 80 * 16)
            sum -= fade[d >> 4] * 5 / 2;
    }
    if (home)
    {
        int x = clamp_to((px - hart.x) * 256 / hart.w, 2000), z = clamp_to((pz - hart.z) * 256 / hart.h, 2000), d = (x * x + z * z) >> 8;
        if (d < 80 * 16)
            sum = (sum > 0 ? sum : 0) + fade[d >> 4];
        if (d < near)
        {
            out.region = LAND_HART;
            next = 1 << 28;
        }
    }
    int rough = (noise_turned(nx + 210, nz + 1200, 300) * 8 + noise_turned(nx + 5, nz + 640, 130) * 5 + noise_turned(nx + 1700, nz + 88, 58) * 3) / 16 - FX_ONE / 2;
    int level = sum - 868 - rough * 2 / 5;
    out.land = 2048 + level * 5;
    if (next < 1 << 20 && other)
    {
        int gap = (int)fx_sqrt_int(next * 256) - (int)fx_sqrt_int(near * 256), kind = border(out.region, other);
        if (kind == CHAIN && gap < 100)
        {
            int gate = clamp((noise_turned(nx + 61, nz + 2900, 260) - FX(0.3)) / 10, 0, 96); // Helyenként hágó
            out.hills = (100 - gap) * gate / 82;
        }
        if (kind == RIVER)
            out.river = gap > 220 ? SHAPE_FAR : gap * 135;
    }
    return out;
}

Oval shape_oval(LandId region)
{
    if (region == LAND_SMOKE)
        return (Oval){ P(82), P(9.5), P(8), P(7.5) };
    if (region == LAND_EMBER)
        return (Oval){ P(82), P(30.5), P(8), P(7.5) };
    if (region == LAND_HART)
        return hart;
    for (int i = 0; i < PARTS; i++)
        if (parts[i].region == region)
            return parts[i].o;
    return (Oval){ 0, 0, P(1), P(1) };
}

int shape_continent(LandId region)
{
    switch (region)
    {
        case LAND_GREEN: case LAND_NIGHT: case LAND_GOLD: case LAND_JUNGLE: return 1;
        case LAND_ASH: case LAND_LAVA: case LAND_SAND: return 2;
        case LAND_SNOW: case LAND_BLACK: return 3;
        case LAND_HART: return 4;
        default: return 0;
    }
}
