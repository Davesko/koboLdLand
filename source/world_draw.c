#include "world_draw.h"

#include <nds.h>

#include "gfx.h"
#include "landmarks.h"
#include "world.h"
#include "regions.h"

#define VIEW_CELLS 14

static int32_t view_sin,view_cos;
static int32_t view_far; // Bent messzebb látni
static int now; // Képkocka, a mozgó tárgyakhoz
static bool visible(const Camera *camera, int x, int z, int margin)
{
    int32_t dx = x * FX_ONE + FX_ONE / 2 - camera->x;
    int32_t dz = z * FX_ONE + FX_ONE / 2 - camera->z;
    int32_t s=view_sin,c=view_cos;
    int32_t forward = fx_mul(dx, s) + fx_mul(dz, c);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s);
    if (side < 0)
        side = -side;
    // Vízszintesen kb. 66 fok látszik.
    return forward > -margin && forward < view_far
        && side < fx_mul(forward, FX(0.68)) + margin + FX_ONE;
}

static int ground_tile(GroundId ground, int x, int z)
{
    switch (ground)
    {
        case GROUND_GRASS:
        {
            int pick = (x * 7 + z * 13 + x * z) & 15;
            return pick == 3 ? TILE_FLOWERS : pick & 1 ? TILE_GRASS2 : TILE_GRASS;
        }
        case GROUND_MOSS: return TILE_MOSS;
        case GROUND_ROCK: return TILE_ROCK;
        case GROUND_ASH:  return TILE_ASH;
        case GROUND_SNOW: return TILE_SNOW;
        case GROUND_PATH: return TILE_PATH;
        case GROUND_LAVA: return TILE_LAVA;
        default:          return TILE_SAND;
    }
}

static void draw_ground(const Chunk *chunk, int x, int z)
{
    int lx = x & 7, lz = z & 7;
    GroundId ground = chunk->ground[lz][lx];
    int tile = ground_tile(ground, x, z);
    v16 x0 = VIEW_X(x * FX_ONE), x1 = VIEW_X((x + 1) * FX_ONE);
    v16 z0 = VIEW_Z(z * FX_ONE), z1 = VIEW_Z((z + 1) * FX_ONE);

    gfx_glow(ground == GROUND_LAVA);
    if(indoor(z) && !in_hall(z) && ground==GROUND_PATH) tile=TILE_PLANKS;
    gfx_color(WHITE, chunk->shade[lz + 1][lx]);
    gfx_uv(tile, 0, 16);
    glVertex3v16(x0, VIEW_Y(chunk->height[lz + 1][lx]), z1);
    gfx_color(WHITE, chunk->shade[lz + 1][lx + 1]);
    gfx_uv(tile, 16, 16);
    glVertex3v16(x1, VIEW_Y(chunk->height[lz + 1][lx + 1]), z1);
    gfx_color(WHITE, chunk->shade[lz][lx + 1]);
    gfx_uv(tile, 16, 0);
    glVertex3v16(x1, VIEW_Y(chunk->height[lz][lx + 1]), z0);
    gfx_color(WHITE, chunk->shade[lz][lx]);
    gfx_uv(tile, 0, 0);
    glVertex3v16(x0, VIEW_Y(chunk->height[lz][lx]), z0);
    gfx_glow(false);
}

static void draw_boxes(const Box *boxes, int count, rgb tint)
{
    for (int i = 0; i < count; i++)
        gfx_box(&boxes[i], tint);
}

#define DRAW(boxes, tint) draw_boxes(boxes, sizeof(boxes) / sizeof((boxes)[0]), tint)

static void draw_tree(bool snowy, int seed)
{
    static const Box trunk = { 0, -4, 0, 4, 42, 4, 24, TILE_BARK, TILE_BARK, TILE_BARK };
    static const rgb tints[4] = { RGB15(31, 31, 31), RGB15(27, 31, 22), RGB15(24, 29, 31),
                                  RGB15(31, 28, 20) };
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    Box low = { 0, 34, 0, 26, 34, 26, 8, tile, tile, tile };
    Box high = { 0, 56, 0, 19, 36, 19, 0, tile, tile, tile };
    gfx_box(&trunk, WHITE);
    gfx_box(&low, tints[seed & 3]);
    gfx_box(&high, tints[seed & 3]);
}

static void draw_mushroom(bool big, int seed)
{
    static const Box stem = { 0, -2, 0, 6, 46, 6, 20, TILE_STEM, TILE_STEM, TILE_STEM };
    static const Box cap = { 0, 40, 0, 30, 20, 30, 9, TILE_CAP, TILE_CAP, TILE_CAP };
    static const Box small_stem = { 0, 0, 0, 2, 7, 2, 32, TILE_STEM, TILE_STEM, TILE_STEM };
    static const Box small_cap = { 0, 6, 0, 7, 6, 7, 12, TILE_CAP, TILE_CAP, TILE_CAP };
    static const rgb tints[4] = { WHITE, RGB15(12, 31, 29), RGB15(31, 24, 10), RGB15(22, 18, 31) };

    gfx_box(big ? &stem : &small_stem, WHITE);
    gfx_glow(true); // Éjjel is világít
    gfx_box(big ? &cap : &small_cap, tints[seed & 3]);
    gfx_glow(false);
}

static void draw_house(int x,int seed,bool sign)
{
    static const Box walls = { 0, -8, 0, 36, 46, 32, 32, TILE_WALL, TILE_DOOR, TILE_WALL };
    static const Box roof = { 0, 36, 0, 46, 34, 42, 8, TILE_ROOF, TILE_ROOF, TILE_ROOF };
    static const Box chimney = { 20, 44, -12, 5, 32, 5, 32, TILE_ROCK, TILE_ROCK, TILE_DARK };
    gfx_box(&walls, WHITE);
    rgb roof_color=x>=224 && x<REALM_X?RGB15(14,24,31):x>=128 && x<224?RGB15(31,13,6):
        seed%2?RGB15(20,30,23):RGB15(31,23,15);
    gfx_box(&roof, roof_color);
    gfx_glow(true);
    for(int s=-1;s<=1;s+=2)
        gfx_box(&(Box){s*23,14,33,5,10,1,32,TILE_PLAIN,TILE_PLAIN,TILE_PLAIN},RGB15(31,21,6));
    gfx_glow(false);
    gfx_box(&chimney, WHITE);
    if(sign)
    {
        gfx_box(&(Box){0,32,31,33,5,12,24,TILE_PLANKS,TILE_PLANKS,TILE_PLANKS},roof_color);
        gfx_glow(true);
        gfx_box(&(Box){0,38,33,6,12,5,6,TILE_GEM,TILE_GEM,TILE_GEM},RGB15(31,23,7));
        gfx_glow(false);
    }
}

// Aminek a bejárata délen van, annak cégér jár.
static bool has_door(int x,int z,int south)
{
    for(int i=0;i<gate_count;i+=2)
        if(gates[i].x==x && gates[i].z==z+south) return true;
    return false;
}

static void lit(int x,int y,int z,int w,int h,int d,int top,int tile,rgb color)
{
    gfx_glow(true);
    gfx_box(&(Box){x,y,z,w,h,d,top,tile,tile,tile},color);
    gfx_glow(false);
}

static void plain_box(int x,int y,int z,int w,int h,int d,int top,int tile,rgb color)
{
    gfx_box(&(Box){x,y,z,w,h,d,top,tile,tile,tile},color);
}

static void draw_hall_house(int x)
{
    bool office=x<70 || x==90; // Az Elöljáróság és a levéltár fehér és egyenes, a többi fából van
    gfx_box(&(Box){0,-8,0,70,72,62,32,office?TILE_PLATE:TILE_WALL,office?TILE_WALL:TILE_PLANKS,TILE_WALL},
            office?RGB15(30,31,28):RGB15(31,26,20));
    plain_box(0,62,0,82,46,74,5,TILE_ROOF,office?RGB15(17,20,28):RGB15(31,17,9));
    gfx_box(&(Box){0,-8,64,16,52,4,26,TILE_DOOR,TILE_DOOR,TILE_LOG},WHITE);
    for(int s=-1;s<=1;s+=2)
    {
        plain_box(s*52,-8,66,6,72,6,28,office?TILE_ROCK:TILE_LOG,WHITE);
        lit(s*36,22,63,8,16,1,32,TILE_PLAIN,RGB15(31,21,6));
    }
    lit(0,62,72,12,20,3,6,TILE_GEM,office?RGB15(12,24,31):RGB15(31,23,7));
}

static void draw_town(PropId prop,int x,int z,int seed)
{
    switch(prop)
    {
        case PROP_HALL: draw_hall_house(x); break;
        case PROP_BOAT:
            plain_box(0,-6,0,40,24,24,30,TILE_WALL,WHITE);
            plain_box(0,16,0,46,34,30,9,TILE_PLANKS,RGB15(26,18,12)); // A hajó feneke a tető
            plain_box(0,48,0,40,5,3,26,TILE_LOG,WHITE);
            lit(14,4,25,5,8,1,32,TILE_PLAIN,RGB15(31,21,6));
            break;
        case PROP_TOWER:
            plain_box(0,-6,0,25,92,25,26,TILE_ROCK,RGB15(29,27,25));
            plain_box(0,84,0,27,38,27,0,TILE_ROOF,RGB15(28,14,9));
            lit(0,60,22,5,9,2,32,TILE_PLAIN,RGB15(31,21,6));
            break;
        case PROP_WALL: plain_box(0,-6,0,16,48+(x+z&1)*6,16,32,TILE_ROCK,RGB15(27,26,25)); break;
        case PROP_LAMP:
            plain_box(0,-2,0,2,44,2,28,TILE_LOG,WHITE);
            lit(0,40,0,5,11,5,16,TILE_GEM,indoor(z) && x/32==ROOM_VELVET?RGB15(31,5,8):
                mood(x,z)==MOOD_NIGHT || mood(x,z)==MOOD_SMOKE?RGB15(18,13,31):RGB15(31,24,9));
            break;
        case PROP_STALL:
            gfx_box(&(Box){0,0,0,20,14,10,32,TILE_LOG,TILE_PLANKS,TILE_PLANKS},WHITE);
            plain_box(-18,0,-8,2,40,2,32,TILE_LOG,WHITE);
            plain_box(18,0,-8,2,40,2,32,TILE_LOG,WHITE);
            plain_box(0,38,-1,24,12,17,4,TILE_CANVAS,seed&1?RGB15(31,13,9):RGB15(15,26,14));
            break;
        case PROP_WELL:
            plain_box(0,-4,0,15,20,15,28,TILE_ROCK,WHITE);
            plain_box(0,16,0,11,1,11,32,TILE_WATER,WHITE);
            plain_box(0,38,0,18,14,14,2,TILE_ROOF,RGB15(20,28,20));
            plain_box(14,8,0,2,34,2,32,TILE_LOG,WHITE);
            break;
        case PROP_PILLAR: // A Lángoszlop: kihűlt, csak a pereme dereng
            plain_box(0,-4,0,24,14,24,26,TILE_ROCK,WHITE);
            plain_box(0,8,0,11,104,11,22,TILE_ORE,RGB15(27,25,28));
            plain_box(0,110,0,17,12,17,30,TILE_ROCK,RGB15(24,22,24));
            lit(0,122,0,8,5,8,10,TILE_GEM,RGB15(9,13,18));
            break;
        case PROP_BOARD:
            plain_box(-14,0,0,2,36,2,32,TILE_LOG,WHITE);
            plain_box(14,0,0,2,36,2,32,TILE_LOG,WHITE);
            plain_box(0,14,0,19,20,1,32,TILE_PLANKS,WHITE);
            plain_box(-5,19,2,6,10,1,32,TILE_PLAIN,RGB15(30,28,21));
            break;
        case PROP_BARREL:
            plain_box(0,-1,0,9,20,9,29,TILE_PLANKS,WHITE);
            plain_box(0,7,0,10,3,10,32,TILE_PLATE,RGB15(15,14,14));
            break;
        case PROP_CROP: plain_box(0,-1,0,11,9+seed%5,7,14,TILE_STRAW,seed&1?RGB15(20,29,9):RGB15(29,26,10)); break;
        case PROP_FENCE:
            plain_box(0,-2,0,3,24,3,24,TILE_LOG,WHITE);
            plain_box(0,12,0,16,4,1,32,TILE_PLANKS,WHITE);
            break;
        case PROP_GRAVE:
            plain_box(0,-2,0,9,22+seed%7,3,24,TILE_ROCK,RGB15(24,25,27));
            plain_box(0,-1,14,9,3,12,26,TILE_PATH,WHITE);
            break;
        case PROP_CRYSTAL:
        {
            bool cold=mood(x,z)==MOOD_ICE || mood(x,z)==MOOD_BLACK || x/32==ROOM_OBSERVATORY;
            lit(0,-4,0,8,34+seed%16,8,0,TILE_GEM,cold?RGB15(13,27,31):RGB15(31,12,6));
            lit(9,-4,5,5,20,5,0,TILE_GEM,cold?RGB15(18,20,31):RGB15(28,8,14));
        }
            break;
        case PROP_PRIVY:
            gfx_box(&(Box){0,-4,0,13,46,13,31,TILE_PLANKS,TILE_DOOR,TILE_PLANKS},WHITE);
            plain_box(0,40,1,17,8,17,20,TILE_ROOF,RGB15(20,28,14));
            break;
        case PROP_PIANO:
            glRotateZi(x&1?1900:-1300); // Ahogy az ablakból érkezett
            plain_box(0,0,0,22,24,9,32,TILE_BARK,RGB15(15,8,6));
            plain_box(0,14,11,20,3,5,32,TILE_PLAIN,RGB15(31,30,26));
            plain_box(0,24,-3,23,3,8,30,TILE_PLANKS,RGB15(17,9,6));
            break;
        default: break;
    }
}

static void draw_mine(void)
{
    static const Box hill[] = {
        { 0, -4, -18, 48, 62, 26, 18, TILE_ROCK, TILE_ORE, TILE_ROCK },
        { -36, -4, 0, 16, 34, 18, 18, TILE_ORE, TILE_ORE, TILE_ROCK },
        { 36, -4, 0, 16, 28, 18, 18, TILE_ORE, TILE_ORE, TILE_ROCK },
    };
    static const Box frame[] = {
        { 0, 0, 12, 14, 32, 1, 32, TILE_DARK, TILE_DARK, TILE_DARK },
        { -16, 0, 14, 3, 34, 3, 32, TILE_LOG, TILE_LOG, TILE_LOG },
        { 16, 0, 14, 3, 34, 3, 32, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 33, 14, 23, 6, 4, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS },
    };
    DRAW(hill, WHITE);
    DRAW(frame, WHITE);
}

static void draw_prop(PropId prop, int x, int z, int32_t y, bool snowy)
{
    static const Box rock = { 0, -4, 0, 17, 22, 14, 18, TILE_ROCK, TILE_ROCK, TILE_ROCK };
    static const Box tent = { 0, -2, 0, 28, 42, 28, 0, TILE_CANVAS, TILE_TENT_DOOR, TILE_CANVAS };
    static const Box fire[] = {
        { 0, 0, 0, 11, 4, 3, 32, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 1, 0, 3, 4, 11, 32, TILE_LOG, TILE_LOG, TILE_LOG },
    };
    static const Box dummy[] = {
        { 0, 0, 0, 2, 30, 2, 32, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 10, 0, 7, 15, 5, 28, TILE_STRAW, TILE_STRAW, TILE_STRAW },
        { 0, 20, 0, 15, 3, 2, 32, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 26, 0, 6, 10, 6, 26, TILE_STRAW, TILE_EYES, TILE_STRAW },
        { 0, 26, 0, 5, 10, 5, 28, TILE_STRAW, TILE_STRAW, TILE_STRAW },
    };
    int seed = (x * 31 + z * 17) & 255;

    glPushMatrix();
    gfx_translate(x * FX_ONE + FX_ONE / 2, y, z * FX_ONE + FX_ONE / 2);

    if (prop == PROP_TREE || prop == PROP_ROCK || prop == PROP_BIG_MUSHROOM)
    {
        int size = FX_ONE * (80 + seed % 45) / 100;
        glRotateYi(seed * 128);
        glScalef32(size, size, size);
    }

    switch (prop)
    {
        case PROP_TREE:         draw_tree(snowy, seed); break;
        case PROP_MUSHROOM:     draw_mushroom(false, seed); break;
        case PROP_BIG_MUSHROOM: draw_mushroom(true, seed); break;
        case PROP_ROCK:         gfx_box(&rock, WHITE); break;
        case PROP_HOUSE:        draw_house(x,seed,has_door(x,z,2)); break;
        case PROP_TENT:         gfx_box(&tent, WHITE); break;
        case PROP_CAMPFIRE:     DRAW(fire, WHITE); break;
        case PROP_DUMMY:        DRAW(dummy, WHITE); break;
        case PROP_MINE:         draw_mine(); break;
        case PROP_BEACON:
            gfx_box(&(Box){0,-5,0,10,46,10,20,TILE_ROCK,TILE_ORE,TILE_ROCK},WHITE);
            gfx_glow(true);
            gfx_box(&(Box){0,41,0,7,17,7,0,TILE_GEM,TILE_GEM,TILE_GEM},
                    mood(x,z)==MOOD_ICE || mood(x,z)==MOOD_BLACK?RGB15(12,29,31):
                    mood(x,z)==MOOD_CLEAR || mood(x,z)==MOOD_NIGHT || mood(x,z)==MOOD_SMOKE?RGB15(20,31,16):RGB15(31,13,3));
            gfx_glow(false);
            break;
        case PROP_TABLE:
            gfx_box(&(Box){0,0,0,6,12,6,32,TILE_LOG,TILE_LOG,TILE_LOG},WHITE);
            gfx_box(&(Box){0,12,0,21,3,11,32,TILE_LOG,TILE_LOG,TILE_PLANKS},WHITE);
            gfx_box(&(Box){5,15,0,3,6,3,32,TILE_ORE,TILE_ORE,TILE_DARK},WHITE);
            break;
        case PROP_SHELF:
            gfx_box(&(Box){0,0,0,14,36,6,32,TILE_LOG,TILE_PLANKS,TILE_LOG},WHITE);
            for(int j=0;j<3;j++)
                gfx_box(&(Box){j*7-7,36,0,2,6+j*2,2,20,TILE_GEM,TILE_GEM,TILE_GEM},
                        j?RGB15(12,27,24):RGB15(31,15,9));
            break;
        default:
            if(!landmark_draw(prop,x,z,seed,now)) draw_town(prop,x,z,seed);
            break;
    }
    glPopMatrix(1);
}

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG)
#define FADED (POLY_ALPHA(9) | POLY_CULL_BACK | POLY_ID(8) | POLY_FOG)

static const Camera *view;

// Igaz, ha a tárgy a kamera és a karakter (a gazdapont) közé esik.
static bool blocks_view(PropId prop, int x, int z)
{
    switch (prop)
    {
        case PROP_MUSHROOM: case PROP_CAMPFIRE: case PROP_DUMMY: case PROP_LAMP: case PROP_CROP:
        case PROP_FENCE: case PROP_BARREL: case PROP_GRAVE: case PROP_RUG: case PROP_STOOL:
        case PROP_PEW: case PROP_EYE_FLOWER: case PROP_BAR: case PROP_BED: case PROP_SOLID:
        case PROP_SMOKE_GATE: case PROP_EMBER_GATE:
            return false;
        default:
            break;
    }
    int32_t dx = x * FX_ONE + FX_ONE / 2 - view->x;
    int32_t dz = z * FX_ONE + FX_ONE / 2 - view->z;
    int32_t s = sinLerp(view->yaw), c = cosLerp(view->yaw);
    int32_t forward = fx_mul(dx, s) + fx_mul(dz, c);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s);
    int32_t reach = prop == PROP_CATHEDRAL ? FX(5) : prop == PROP_HALL ? FX(3)
                    : world_prop_half(prop) || prop == PROP_ARCH || prop == PROP_AQUEDUCT ? FX(2) : FX(1.1);
    int32_t to_hero = fx_length(gfx_origin[0] - view->x, gfx_origin[2] - view->z);
    return forward < to_hero && side > -reach && side < reach;
}

// A szoba vagy csarnok, amelyikben a játékos van. Más ilyenkor nem látszik.
static bool inside;
static Area room;

typedef void (*CellFn)(const Chunk *chunk, int x, int z);

static void each_visible(const Camera *camera, int32_t margin, CellFn fn)
{
    int cx = camera->x >> 12, cz = camera->z >> 12;
    int cells = (view_far >> 12) + 1;
    for (int z = cz - cells; z <= cz + cells; z++)
    {
        for (int x = cx - cells; x <= cx + cells; x++)
        {
            if(inside && ((unsigned)(x-room.x)>=(unsigned)room.w ||
                          (unsigned)(z-room.z)>=(unsigned)room.h)) continue;
            if (!visible(camera, x, z, margin))
                continue;
            const Chunk *chunk = world_chunk(x >> 3, z >> 3);
            if (chunk)
                fn(chunk, x, z);
        }
    }
}

static void prop_cell(const Chunk *chunk, int x, int z)
{
    int lx = x & 7, lz = z & 7;
    PropId prop = chunk->prop[lz][lx];
    // A nagy épületek széle már akkor is látszhat, amikor a közepük még nem.
    bool wide = world_prop_half(prop) > 1 || prop == PROP_AQUEDUCT || prop == PROP_SHIP;
    if (prop == PROP_CATHEDRAL && fx_length(x * FX_ONE + FX_ONE / 2 - gfx_origin[0],
                                            z * FX_ONE + FX_ONE / 2 - gfx_origin[2]) > CATHEDRAL_NEAR)
        return;
    if (prop != PROP_NONE && prop != PROP_SOLID && (wide || visible(view, x, z, FX(1.5))))
    {
        // Ami eltakarná a karaktert, az áttetsző.
        bool faded = blocks_view(prop, x, z);
        if (faded)
            glPolyFmt(FADED);
        draw_prop(prop, x, z, prop == PROP_SHIP ? WATER_Y
                  : world_height(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2),
                  chunk->ground[lz][lx] == GROUND_SNOW);
        if (faded)
            glPolyFmt(SOLID);
    }

    if (chunk->ground[lz][lx] == GROUND_BRIDGE)
    {
        static const Box deck = { 0, -4, 0, 16, 8, 16, 32, TILE_LOG, TILE_LOG, TILE_PLANKS };
        glPushMatrix();
        gfx_translate(x * FX_ONE + FX_ONE / 2, 0, z * FX_ONE + FX_ONE / 2);
        gfx_box(&deck, WHITE);
        glPopMatrix(1);
    }
}

static int water_shift;

static void water_cell(const Chunk *chunk, int x, int z)
{
    GroundId ground = chunk->ground[z & 7][x & 7];
    if (ground != GROUND_WATER && ground != GROUND_BRIDGE)
        return;

    v16 x0 = VIEW_X(x * FX_ONE), x1 = VIEW_X((x + 1) * FX_ONE);
    v16 z0 = VIEW_Z(z * FX_ONE), z1 = VIEW_Z((z + 1) * FX_ONE);
    v16 y = VIEW_Y(WATER_Y);
    // Két mező fedi le a 16 képpontos mintát, így elcsúszva is a csempén belül marad.
    int v = water_shift;
    gfx_uv(TILE_WATER, 0, v + 8);
    glVertex3v16(x0, y, z1);
    gfx_uv(TILE_WATER, 16, v + 8);
    glVertex3v16(x1, y, z1);
    gfx_uv(TILE_WATER, 16, v);
    glVertex3v16(x1, y, z0);
    gfx_uv(TILE_WATER, 0, v);
    glVertex3v16(x0, y, z0);
}

// Csarnokonként és szobánként más falak. A szobák sorrendje a ROOM_LIST-é.
static void draw_walls(const Camera *camera,bool hall)
{
    static const rgb hall_tints[HALL_COUNT]={RGB15(16,26,14),RGB15(30,16,8),RGB15(16,24,31),
        RGB15(8,24,25),RGB15(30,10,5),RGB15(19,15,31),RGB15(20,27,9),RGB15(27,25,20),RGB15(25,8,12)};
    static const struct { rgb tint; uint8_t wall,beam,h; } looks[ROOM_COUNT]={
        [ROOM_TAVERN]={RGB15(31,21,13),TILE_WALL,TILE_LOG,112},
        [ROOM_FORGE]={RGB15(27,14,10),TILE_ROCK,TILE_ORE,140},
        [ROOM_OBSERVATORY]={RGB15(12,17,29),TILE_ROCK,TILE_PLATE,170},
        [ROOM_MINE]={RGB15(19,17,18),TILE_ROCK,TILE_LOG,130},
        [ROOM_OFFICE]={RGB15(29,31,28),TILE_WALL,TILE_LOG,120},
        [ROOM_VELVET]={RGB15(27,8,13),TILE_CLOTH,TILE_LOG,112},
        [ROOM_TOBACCO]={RGB15(25,22,15),TILE_PLANKS,TILE_LOG,100},
        [ROOM_GUILD]={RGB15(28,20,12),TILE_PLANKS,TILE_LOG,130},
        [ROOM_SMITHY]={RGB15(22,17,16),TILE_ROCK,TILE_LOG,110},
        [ROOM_CATHEDRAL]={RGB15(28,25,23),TILE_ROCK,TILE_ROCK,220},
        [ROOM_CASINO]={RGB15(28,6,7),TILE_CLOTH,TILE_PLATE,130},
        [ROOM_ARCHIVE]={RGB15(24,23,18),TILE_WALL,TILE_LOG,140},
        [ROOM_SEWER]={RGB15(14,21,14),TILE_ROCK,TILE_ROCK,100},
        [ROOM_BALLROOM]={RGB15(17,25,31),TILE_WALL,TILE_PLATE,160},
        [ROOM_SHIPBAR]={RGB15(24,17,11),TILE_PLANKS,TILE_LOG,96},
    };
    int k=room.x/32;
    rgb tint=hall?hall_tints[k]:looks[k].tint;
    int tile=hall?TILE_ROCK:looks[k].wall,beam=hall?TILE_ORE:looks[k].beam,high=hall?130:looks[k].h;
    int32_t cx=room.x*FX_ONE+room.w*FX_ONE/2,cz=room.z*FX_ONE+room.h*FX_ONE/2;
    for(int i=0;i<4;i++)
    {
        int dx=i==1?1:i==3?-1:0,dz=i==2?1:i==0?-1:0;
        int away=(dx?room.w:room.h)/2,half=(dx?room.h:room.w)/2;
        // A kamera és a játékos közti fal nem kell.
        if(fx_mul(camera->x-cx,dx*FX_ONE)+fx_mul(camera->z-cz,dz*FX_ONE)>away*FX_ONE-FX(0.2)) continue;
        glPushMatrix();
        gfx_translate(cx,0,cz);
        glRotateYi(-i*8192);
        int panels=half/3,wide=half*32/panels; // Egy falmező fél szélessége
        for(int j=1-panels;j<panels;j+=2)
        {
            glPushMatrix();
            glTranslatef32(j*wide*UNIT,0,-(away*32-2)*UNIT);
            gfx_box(&(Box){0,-4,0,wide,high,2,32,tile,tile,TILE_PLANKS},tint);
            gfx_box(&(Box){2-wide,0,3,hall?7:4,high-5,hall?7:4,hall?26:32,beam,beam,TILE_LOG},hall?tint:WHITE);
            if(hall || k==ROOM_CATHEDRAL)
            {
                gfx_glow(true);
                if(hall) gfx_box(&(Box){2-wide,58,11,4,13,3,8,TILE_GEM,TILE_GEM,TILE_GEM},gfx_mix(tint,WHITE,10));
                else gfx_box(&(Box){0,64,3,15,96,1,14,TILE_GEM,TILE_GEM,TILE_GEM},
                             j&2?RGB15(31,14,6):RGB15(10,21,31));
                gfx_glow(false);
            }
            glPopMatrix(1);
        }
        if(i==2)
        {
            glTranslatef32(0,0,-(away*32-8)*UNIT);
            gfx_box(&(Box){0,0,0,18,53,2,32,TILE_DOOR,TILE_DOOR,TILE_LOG},WHITE);
        }
        glPopMatrix(1);
    }
}

void world_draw(const Camera *camera)
{
    view_sin=sinLerp(camera->yaw);
    view_cos=cosLerp(camera->yaw);
    int at_x=gfx_origin[0]>>12,at_z=gfx_origin[2]>>12;
    inside=indoor(at_z);
    room=area_at(at_x,at_z);
    now++;
    view_far=inside?FX(17.5):FX(VIEW_CELLS-0.5);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(2) | POLY_FOG);
    glBegin(GL_QUADS);
    each_visible(camera, FX_ONE, draw_ground);
    glEnd();

    view = camera;
    glPolyFmt(SOLID);
    each_visible(camera, FX(5), prop_cell);
    if(!inside) return;
    draw_walls(camera,in_hall(at_z));
}

void world_draw_water(const Camera *camera, int frame)
{
    glPolyFmt(SOLID);
    for(int i=8;i<12 && !inside;i++)
    {
        int32_t x=gates[i].x*FX_ONE+FX(0.5),z=FX(42.35);
        if(fx_length(x-gfx_origin[0],z-gfx_origin[2])>FX(10)) continue;
        glPushMatrix();
        gfx_translate(x,WATER_Y+sinLerp(frame*163)/18,z);
        gfx_box(&(Box){0,-5,0,38,12,16,39,TILE_LOG,TILE_PLANKS,TILE_PLANKS},WHITE);
        gfx_box(&(Box){0,6,0,2,57,2,32,TILE_LOG,TILE_LOG,TILE_LOG},WHITE);
        gfx_box(&(Box){0,16,0,23,41,2,5,TILE_CANVAS,TILE_CANVAS,TILE_CANVAS},
                i%2?RGB15(15,27,31):RGB15(31,20,8));
        glPopMatrix(1);
    }
    water_shift = (frame / 8) & 7;
    glPolyFmt(POLY_ALPHA(22) | POLY_CULL_NONE | POLY_ID(10) | POLY_FOG);
    glBegin(GL_QUADS);
    gfx_color(WHITE, 31);
    each_visible(camera, FX_ONE, water_cell);
    glEnd();
}
