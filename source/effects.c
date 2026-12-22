#include "effects.h"

#include "gfx.h"
#include "regions.h"
#include "rng.h"
#include "world.h"

typedef enum { SMOKE, FLAME, SPARK } ParticleKind;

typedef struct
{
    int32_t x, y, z;
    int16_t vx, vy, vz;
    int16_t size, grow;
    uint8_t life, life_max; // life 0: szabad
    uint8_t kind;
    rgb color;
} Particle;

#define PARTICLES 120

static Particle particles[PARTICLES];
static int cursor;
static Rng rng;

void effects_init(void)
{
    for (int i = 0; i < PARTICLES; i++)
        particles[i].life = 0;
    rng_init(&rng, 4242);
}

static int spread(int range)
{
    return (int)rng_range(&rng, 0, range * 2) - range;
}

// Ha betelt, a legrégebbit írja felül.
static void spawn(Particle particle)
{
    particle.life_max = particle.life;
    particles[cursor] = particle;
    cursor = (cursor + 1) % PARTICLES;
}

static void smoke(int32_t x, int32_t y, int32_t z, rgb color, int size)
{
    spawn((Particle){ x + spread(200), y, z + spread(200), spread(12), 32, spread(12),
                      size, 12, 90, 0, SMOKE, color });
}

void effects_puff(int32_t x, int32_t y, int32_t z)
{
    static const rgb colors[4] = { RGB15(20, 31, 20), RGB15(29, 19, 31), RGB15(18, 28, 31),
                                   RGB15(31, 27, 18) };
    for (int i = 0; i < 6; i++)
        smoke(x, y + i * 120, z, colors[i & 3], 500);
}

void effects_dust(int32_t x, int32_t y, int32_t z)
{
    spawn((Particle){ x, y + 200, z, spread(20), 12, spread(20), 350, 14, 24, 0, SMOKE,
                      RGB15(27, 24, 18) });
}

void effects_burst(int32_t x, int32_t y, int32_t z, rgb color)
{
    for (int i = 0; i < 14; i++)
        spawn((Particle){ x, y, z, spread(150), 60 + spread(110), spread(150), 620, -14, 36, 0,
                          SPARK, color });
}

void effects_trail(int32_t x, int32_t y, int32_t z, rgb color, int size)
{
    spawn((Particle){ x + spread(90), y + spread(90), z + spread(90), spread(14), spread(14),
                      spread(14), size, -size / 14 - 4, 14, 0, SPARK, color });
}

void effects_fire(int32_t x, int32_t y, int32_t z, int32_t area, int count)
{
    for (int i = 0; i < count; i++)
        spawn((Particle){ x + spread(area), y + spread(300), z + spread(area), spread(30),
                          50 + spread(35), spread(30), 1500 + spread(500), -45, 30, 0, FLAME, WHITE });
}

void effects_cloud(int32_t x, int32_t y, int32_t z, int32_t area, int count, rgb color)
{
    for (int i = 0; i < count; i++)
        spawn((Particle){ x + spread(area), y + 300 + spread(300), z + spread(area), spread(24),
                          14 + spread(12), spread(24), 1100 + spread(400), 26, 55, 0, SMOKE, color });
}

void effects_rise(int32_t x, int32_t y, int32_t z, int32_t area, int count, rgb color)
{
    for (int i = 0; i < count; i++)
        spawn((Particle){ x + spread(area), y + spread(500), z + spread(area), 0, 60 + spread(30), 0,
                          480, -9, 42, 0, SPARK, color });
}

static void emit_from_props(int32_t x, int32_t z, int frame)
{
    int cell_x = x >> 12, cell_z = z >> 12;
    for (int cz = cell_z - 9; cz <= cell_z + 9; cz++)
    {
        for (int cx = cell_x - 9; cx <= cell_x + 9; cx++)
        {
            const Chunk *chunk = world_chunk(cx >> 3, cz >> 3);
            if (!chunk)
                continue;
            int prop = chunk->prop[cz & 7][cx & 7];
            int32_t px = cx * FX_ONE + FX_ONE / 2, pz = cz * FX_ONE + FX_ONE / 2;
            int turn = frame + cx * 5 + cz * 3;

            if (prop == PROP_CAMPFIRE)
            {
                if (turn % 6 == 0)
                    spawn((Particle){ px + spread(500), FX(0.3), pz + spread(500), 0, 45, 0,
                                      1500, -35, 28, 0, FLAME, WHITE });
                if (turn % 14 == 0)
                    smoke(px, FX(0.9), pz, RGB15(21, 26, 21), 900);
            }
            else if (prop == PROP_HOUSE && turn % 24 == 0)
                smoke(px + FX(0.62), FX(2.4), pz - FX(0.37), RGB15(22, 24, 25), 700);
            else if (prop == PROP_BIG_MUSHROOM && turn % 40 == 0)
                spawn((Particle){ px + spread(3000), world_height(px, pz) + FX(1.2),
                                  pz + spread(3000), spread(10), 10, spread(10), 300, 0, 80, 0,
                                  SPARK, RGB15(14, 31, 26) });
        }
    }
}

void effects_update(int32_t x, int32_t z, int frame)
{
    if(!indoor(z>>12) && frame%5==0 && x>=FX(128))
    {
        int px=x+spread(FX(5)),pz=z+spread(FX(5));
        int y=world_height(px,pz);
        if(x>=FX(224))
            spawn((Particle){px,y+FX(3.2),pz,31,-121,17,185,0,96,0,SPARK,RGB15(25,29,31)});
        else if(x<FX(200))
            spawn((Particle){px,y+240,pz,19,78,15,205,-1,96,0,SPARK,RGB15(31,13,3)});
    }
    // Két képkockánként elég átnézni a környéket.
    if (frame % 2 == 0)
        emit_from_props(x, z, frame);

    for (int i = 0; i < PARTICLES; i++)
    {
        Particle *p = &particles[i];
        if (p->life == 0)
            continue;
        p->life--;
        p->x += p->vx;
        p->y += p->vy;
        p->z += p->vz;
        p->size += p->grow;
        if (p->size < 60)
            p->life = 0;
    }
}

static bool drawable(const Particle *p)
{
    int32_t dx = p->x - gfx_origin[0], dz = p->z - gfx_origin[2];
    return p->life && dx > -FX(14) && dx < FX(14) && dz > -FX(14) && dz < FX(14);
}

void effects_draw(void)
{
    static const uint8_t tiles[] = { TILE_SMOKE, TILE_FLAME, TILE_SPARK };

    for (int i = 0; i < PARTICLES; i++)
    {
        const Particle *p = &particles[i];
        if (!drawable(p))
            continue;
        // Az eltérő azonosítójú átlátszó lapok egymáson is átlátszanak.
        int alpha = p->kind == SMOKE ? 1 + p->life * 17 / p->life_max : 31;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(11 + i % 50) | POLY_FOG);
        gfx_glow(p->kind != SMOKE);
        gfx_color(p->color, 31);
        gfx_billboard(p->x, p->y, p->z, p->size, tiles[p->kind]);
    }
    gfx_glow(false);
}
