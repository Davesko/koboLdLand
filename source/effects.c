#include "effects.h"

#include "finale.h"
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
        const Chunk *chunk = NULL;
        for (int cx = cell_x - 9; cx <= cell_x + 9; cx++)
        {
            // Darabonként egyszer keresi ki, nem mezőnként.
            if (cx == cell_x - 9 || (cx & 7) == 0)
                chunk = world_chunk(cx >> 3, cz >> 3);
            if (!chunk)
                continue;
            int prop = chunk->prop[cz & 7][cx & 7];
            if (prop == PROP_NONE)
                continue;
            int32_t px = cx * FX_ONE + FX_ONE / 2, pz = cz * FX_ONE + FX_ONE / 2;
            int turn = frame + cx * 5 + cz * 3;

            if (prop == PROP_PILLAR && turn % 3 == 0 && finale_done())
            {
                // A főszál végén újra ég a Lángoszlop.
                int32_t top = world_height(px, pz) + 124 * FX_ONE / 32 * world_prop_height(prop, cz) / 16;
                spawn((Particle){ px + spread(900), top, pz + spread(900), spread(12), 70, spread(12),
                                  3400, -70, 40, 0, FLAME, WHITE });
                if (turn % 9 == 0)
                    spawn((Particle){ px + spread(1200), top, pz + spread(1200), spread(50), 110, spread(50),
                                      260, -3, 70, 0, SPARK, RGB15(31, 22, 6) });
            }
            if (prop == PROP_CAMPFIRE)
            {
                if (turn % 6 == 0)
                    spawn((Particle){ px + spread(500), world_height(px, pz) + FX(0.35), pz + spread(500), 0, 45, 0,
                                      1500, -35, 28, 0, FLAME, WHITE });
                if (turn % 14 == 0)
                    smoke(px, world_height(px, pz) + FX(1), pz, RGB15(21, 26, 21), 900);
            }
            else if (prop == PROP_VENT && turn % 5 == 0)
            {
                // Időnként kitör.
                bool burst = (turn & 255) < 50;
                spawn((Particle){ px + spread(400), world_height(px, pz) + FX(1.3), pz + spread(400), spread(20), burst ? 130 : 45,
                                  spread(20), burst ? 1500 : 800, 6, 40, 0, burst ? FLAME : SMOKE,
                                  burst ? WHITE : RGB15(20, 17, 17) });
            }
            else if (prop == PROP_HEARTH && turn % 9 == 0)
                spawn((Particle){ px + spread(900), FX(0.35), pz + FX(0.3), 0, 40, 6, 900, -28, 26, 0, FLAME, WHITE });
            else if (prop == PROP_LAVAFALL && turn % 7 == 0)
                spawn((Particle){ px + spread(1800), world_height(px, pz) + FX(0.3), pz + FX(0.4), spread(30), 90, 20, 240, -2, 40, 0,
                                  SPARK, RGB15(31, 17, 4) });
            else if (prop == PROP_BUTT && turn % 40 == 0)
                smoke(px, world_height(px, pz) + FX(5.6), pz, RGB15(23, 22, 22), 700);
            else if (prop == PROP_CATHEDRAL && turn % 18 == 0)
                smoke(px + (frame & 16 ? FX(6.6) : -FX(6.6)), world_height(px, pz) + FX(17), pz + FX(5.6), RGB15(24, 22, 22), 1800);
            else if (prop == PROP_TALL_HOUSE && turn % 32 == 0)
                smoke(px + FX(1.4), world_height(px, pz) + FX(8), pz - FX(0.6), RGB15(22, 24, 25), 700);
            else if ((prop == PROP_SMOKE_GATE || prop == PROP_EMBER_GATE) && turn % 6 == 0)
                spawn((Particle){ px + spread(4000), world_height(px, pz) + FX(3.2) + spread(4000), pz, 0, 25, 30,
                                  260, -3, 60, 0, SPARK,
                                  prop == PROP_EMBER_GATE ? RGB15(31, 16, 4) : RGB15(22, 15, 31) });
            else if (prop == PROP_HOUSE && turn % 24 == 0)
                smoke(px + FX(1.24), world_height(px, pz) + FX(4.8), pz - FX(0.74), RGB15(22, 24, 25), 700);
            else if (prop == PROP_BIG_MUSHROOM && turn % 40 == 0)
                spawn((Particle){ px + spread(3000), world_height(px, pz) + FX(2.5),
                                  pz + spread(3000), spread(10), 10, spread(10), 300, 0, 80, 0,
                                  SPARK, RGB15(14, 31, 26) });
        }
    }
}

void effects_update(int32_t x, int32_t z, int frame)
{
    int at=mood(x>>12,z>>12);
    if(frame%5==0 && at!=MOOD_CLEAR && at<MOOD_ROOM)
    {
        int px=x+spread(FX(5)),pz=z+spread(FX(5));
        int y=world_height(px,pz);
        switch(at)
        {
            case MOOD_ICE: case MOOD_BLACK: // Hó
                spawn((Particle){px,y+FX(3.2),pz,31,-121,17,185,0,96,0,SPARK,RGB15(25,29,31)});
                break;
            case MOOD_NIGHT: // Szentjánosbogár
                spawn((Particle){px,y+FX(0.8)+spread(FX(0.5)),pz,spread(30),spread(12),spread(30),190,0,90,0,
                                 SPARK,RGB15(20,31,9)});
                break;
            case MOOD_SMOKE: // Felfelé szálló, elfelejtett füst
                if(frame%15==0) smoke(px,y+200,pz,RGB15(24,19,29),900);
                else spawn((Particle){px,y+FX(0.4),pz,0,40,0,170,0,110,0,SPARK,RGB15(25,17,31)});
                break;
            case MOOD_GOLD: // Hulló levél
                spawn((Particle){px,y+FX(3),pz,40+spread(30),-70,spread(40),330,0,130,0,SPARK,frame&8?RGB15(31,17,3):RGB15(31,25,5)});
                break;
            case MOOD_DESERT: // Homokfúvás
                spawn((Particle){px,y+FX(0.3)+spread(FX(0.3)),pz,190,8,30,230,0,60,0,SPARK,RGB15(31,27,18)});
                break;
            case MOOD_JUNGLE: case MOOD_DEEP: // Lebegő spóra
                spawn((Particle){px,y+FX(1)+spread(FX(0.8)),pz,spread(20),14,spread(20),200,0,120,0,SPARK,
                                 at==MOOD_DEEP?RGB15(10,27,28):RGB15(18,31,17)});
                break;
            case MOOD_ABYSS: // Buborék
                spawn((Particle){px,y+FX(0.2),pz,spread(20),75,spread(20),250,0,110,0,SPARK,RGB15(21,30,31)});
                break;
            case MOOD_ASHTRAY: // Hulló hamu
                if(frame%10) spawn((Particle){px,y+FX(3.2),pz,18,-70,9,210,0,130,0,SPARK,RGB15(17,15,15)});
                // fallthrough
            default: // Szikra
                spawn((Particle){px,y+240,pz,19,78,15,205,-1,96,0,SPARK,RGB15(31,13,3)});
                break;
        }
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
    // A ráhagyás a lap mérete, és hogy lefelé nézve kicsit szélesebben látni.
    return p->life && dx > -FX(14) && dx < FX(14) && dz > -FX(14) && dz < FX(14)
        && gfx_visible(p->x, p->z, p->size + FX(2));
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
