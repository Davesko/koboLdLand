#include "slope.h"

#include "baked.h"
#include "fx.h"
#include "regions.h"
#include "world.h"

#define SLIDE  FX(0.045) // A legkisebb csúszás képkockánként
#define STEP   FX(0.3)   // Ekkora peremre ugrás nélkül is fellép
#define SAMPLE FX(0.6)
#define TOUCH  FX(0.3)   // Ilyen közel engedi a meredekhez: a mellette lévő fél mező még járható

// A partra mindig ki lehet mászni.
static bool shore(int32_t x, int32_t z)
{
    int cx = x >> 12, cz = z >> 12;
    for (int i = 0; i < 9; i++)
    {
        GroundId g = world_ground(cx + i % 3 - 1, cz + i / 3 - 1);
        if (g == GROUND_WATER || g == GROUND_BRIDGE)
            return true;
    }
    return false;
}

// A lejtő a fél mezős rács pontján mérve. Így a térkép (tools/walk.c), a nyom (footing.c) és a
// mozgás mind ugyanazt tartja járhatónak, és nem marad hajszálvékony, láthatatlan akadály.
static int32_t grade(int32_t x, int32_t z, int32_t *dx, int32_t *dz)
{
    return world_downhill((x & ~2047) + 1024, (z & ~2047) + 1024, dx, dz);
}

bool slope_steep(int32_t x, int32_t z)
{
    int32_t dx, dz;
    return !indoor(z >> 12) && grade(x, z, &dx, &dz) > STEEP && !shore(x, z);
}

// Visszaveszi a lépés felfelé vivő részét, a hegyoldal mentén tovább enged.
static void flatten(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t down_x, int32_t down_z)
{
    int32_t up = -(fx_mul(*x - from_x, down_x) + fx_mul(*z - from_z, down_z));
    if (up <= 0)
        return;
    *x += fx_mul(down_x, up);
    *z += fx_mul(down_z, up);
}

bool slope_hold(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t y)
{
    int32_t down_x, down_z;
    if (indoor(*z >> 12))
        return false;
    int32_t here = world_height(from_x, from_z);
    if (y > here + FX(4) || world_floor(from_x, from_z, y) > here)
        return false; // Magasan repül, vagy lebegő udvaron áll
    int32_t slope = grade(from_x, from_z, &down_x, &down_z);
    bool steep = slope > STEEP && !shore(from_x, from_z);
    if (baked_pit(from_x >> 12, from_z >> 12)) // Innen nincs más kiút: lassan, de felmászik
    {
        int32_t to_x = *x, to_z = *z;
        if (steep)
            flatten(x, z, from_x, from_z, down_x, down_z);
        *x = (*x + to_x) / 2;
        *z = (*z + to_z) / 2;
        return false;
    }
    if (steep)
        flatten(x, z, from_x, from_z, down_x, down_z);
    else
    {
        // Alulról érkezik a falhoz: a lépés irányában néz előre.
        int32_t dx = *x - from_x, dz = *z - from_z, length = fx_length(dx, dz);
        if (length < 8)
            return false;
        dx = dx * 256 / length * 16;
        dz = dz * 256 / length * 16;
        int32_t ahead_x = from_x + fx_mul(dx, SAMPLE), ahead_z = from_z + fx_mul(dz, SAMPLE);
        int32_t there = grade(ahead_x, ahead_z, &down_x, &down_z);
        bool wall = there > STEEP && world_height(ahead_x, ahead_z) > y + STEP && !shore(ahead_x, ahead_z);
        if (wall && slope_steep(from_x + fx_mul(dx, TOUCH), from_z + fx_mul(dz, TOUCH)))
            flatten(x, z, from_x, from_z, down_x, down_z);
        return false;
    }
    if (y > here + FX(0.15))
        return false; // Még a levegőben
    // Minél meredekebb, annál gyorsabban csúszik.
    int32_t slide = SLIDE + fx_clamp((slope - STEEP) / 24, 0, FX(0.06));
    int32_t nx = *x + fx_mul(down_x, slide), nz = *z + fx_mul(down_z, slide);
    world_push_out(&nx, &nz, FX(0.25));
    *x = nx;
    *z = nz;
    return true;
}
