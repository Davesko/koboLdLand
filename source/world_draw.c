#include "world_draw.h"

#include <nds.h>

#include "gfx.h"
#include "world.h"
#include "regions.h"

#define VIEW_CELLS 14

static int32_t view_sin,view_cos;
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
    return forward > -margin && forward < FX(VIEW_CELLS - 0.5)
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
    if(z>=144) tile=TILE_PLANKS;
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

static void draw_house(int x,int seed)
{
    static const Box walls = { 0, -8, 0, 36, 46, 32, 32, TILE_WALL, TILE_DOOR, TILE_WALL };
    static const Box roof = { 0, 36, 0, 46, 34, 42, 8, TILE_ROOF, TILE_ROOF, TILE_ROOF };
    static const Box chimney = { 20, 44, -12, 5, 32, 5, 32, TILE_ROCK, TILE_ROCK, TILE_DARK };
    gfx_box(&walls, WHITE);
    rgb roof_color=x>=224?RGB15(14,24,31):x>=128?RGB15(31,13,6):
        seed%2?RGB15(20,30,23):RGB15(31,23,15);
    gfx_box(&roof, roof_color);
    gfx_glow(true);
    for(int s=-1;s<=1;s+=2)
        gfx_box(&(Box){s*23,14,33,5,10,1,32,TILE_PLAIN,TILE_PLAIN,TILE_PLAIN},RGB15(31,21,6));
    gfx_glow(false);
    gfx_box(&chimney, WHITE);
    if((x==76 || x==148 || x==244) && seed)
    {
        gfx_box(&(Box){0,32,31,33,5,12,24,TILE_PLANKS,TILE_PLANKS,TILE_PLANKS},roof_color);
        gfx_glow(true);
        gfx_box(&(Box){0,38,33,6,12,5,6,TILE_GEM,TILE_GEM,TILE_GEM},RGB15(31,23,7));
        gfx_glow(false);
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
        case PROP_HOUSE:        draw_house(x,seed); break;
        case PROP_TENT:         gfx_box(&tent, WHITE); break;
        case PROP_CAMPFIRE:     DRAW(fire, WHITE); break;
        case PROP_DUMMY:        DRAW(dummy, WHITE); break;
        case PROP_MINE:         draw_mine(); break;
        case PROP_BEACON:
            gfx_box(&(Box){0,-5,0,10,46,10,20,TILE_ROCK,TILE_ORE,TILE_ROCK},WHITE);
            gfx_glow(true);
            gfx_box(&(Box){0,41,0,7,17,7,0,TILE_GEM,TILE_GEM,TILE_GEM},
                    x>=224?RGB15(12,29,31):x>=128?RGB15(31,13,3):RGB15(20,31,16));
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
        default:                break;
    }
    glPopMatrix(1);
}

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG)
#define FADED (POLY_ALPHA(9) | POLY_CULL_BACK | POLY_ID(8) | POLY_FOG)

static const Camera *view;

// Igaz, ha a tárgy a kamera és a karakter (a gazdapont) közé esik.
static bool blocks_view(PropId prop, int x, int z)
{
    if (prop == PROP_MUSHROOM || prop == PROP_CAMPFIRE || prop == PROP_DUMMY)
        return false;
    int32_t dx = x * FX_ONE + FX_ONE / 2 - view->x;
    int32_t dz = z * FX_ONE + FX_ONE / 2 - view->z;
    int32_t s = sinLerp(view->yaw), c = cosLerp(view->yaw);
    int32_t forward = fx_mul(dx, s) + fx_mul(dz, c);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s);
    int32_t reach = prop == PROP_HOUSE || prop == PROP_MINE ? FX(2) : FX(1.1);
    int32_t to_hero = fx_length(gfx_origin[0] - view->x, gfx_origin[2] - view->z);
    return forward < to_hero && side > -reach && side < reach;
}

typedef void (*CellFn)(const Chunk *chunk, int x, int z);

static void each_visible(const Camera *camera, int32_t margin, CellFn fn)
{
    int cx = camera->x >> 12, cz = camera->z >> 12;
    for (int z = cz - VIEW_CELLS; z <= cz + VIEW_CELLS; z++)
    {
        for (int x = cx - VIEW_CELLS; x <= cx + VIEW_CELLS; x++)
        {
            if(gfx_origin[2]>FX(128) && (z<144 || z>=152 || x/8!=(gfx_origin[0]>>15))) continue;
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
    if (prop != PROP_NONE)
    {
        // Ami eltakarná a karaktert, az áttetsző.
        bool faded = blocks_view(prop, x, z);
        if (faded)
            glPolyFmt(FADED);
        draw_prop(prop, x, z, world_height(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2),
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

void world_draw(const Camera *camera)
{
    view_sin=sinLerp(camera->yaw);
    view_cos=cosLerp(camera->yaw);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(2) | POLY_FOG);
    glBegin(GL_QUADS);
    each_visible(camera, FX_ONE, draw_ground);
    glEnd();

    view = camera;
    glPolyFmt(SOLID);
    each_visible(camera, FX(1.5), prop_cell);
    if(gfx_origin[2]>FX(128))
    {
        int cx=room_center(gfx_origin[0]>>12);
        rgb tint=cx<64?RGB15(31,20,12):cx<128?RGB15(31,14,9):cx<192?RGB15(16,25,31):RGB15(18,16,24);
        if(cx==12) tint=RGB15(8,26,26);
        if(cx==44) tint=RGB15(30,10,5);
        if(cx==76) tint=RGB15(19,15,31);
        for(int i=0;i<4;i++)
        {
            int dx=i==1?1:i==3?-1:0,dz=i==2?1:i==0?-1:0;
            if((camera->x-cx*FX_ONE)*dx+(camera->z-FX(148))*dz>FX(3.8)) continue;
            glPushMatrix();
            gfx_translate(cx*FX_ONE,0,FX(148));
            glRotateYi(-i*8192);
            for(int j=-3;j<=3;j+=2)
            {
                glPushMatrix();
                glTranslatef32(j*32*UNIT,0,-126*UNIT);
                gfx_box(&(Box){0,-4,0,32,89,2,32,TILE_WALL,TILE_WALL,TILE_PLANKS},tint);
                gfx_box(&(Box){-30,0,3,3,85,3,32,TILE_LOG,TILE_LOG,TILE_LOG},WHITE);
                glPopMatrix(1);
            }
            if(cx==12 || cx==44 || cx==76) {
                gfx_glow(true);
                gfx_box(&(Box){0,63,-121,7,14,3,14,TILE_GEM,TILE_GEM,TILE_GEM},tint);
                gfx_glow(false);
            }
            if(i==2)
                gfx_box(&(Box){0,0,-120,18,53,2,32,TILE_DOOR,TILE_DOOR,TILE_LOG},WHITE);
            glPopMatrix(1);
        }
    }
}

void world_draw_water(const Camera *camera, int frame)
{
    if(gfx_origin[2]>FX(128)) return;
    glPolyFmt(SOLID);
    for(int i=8;i<gate_count;i++)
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
