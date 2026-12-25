#include "world_draw.h"

#include "bridge_draw.h"

#define GFX_LISTS
#include "gfx.h"

#include "casino.h"
#include "flora.h"
#include "signs.h"
#include "trims.h"
#include "wilds.h"

#include <nds.h>
#include <stdlib.h>
#include <string.h>

#include "landmarks.h"
#include "load.h"
#include "world.h"
#include "regions.h"

#define COARSE     FX(12) // Innen 2x2 egyforma mező egyetlen lap
#define MERGED     FX(18) // Innen a különbözők is
#define BROAD      FX(27) // Innen 4x4 mező egyetlen lap
// Ami kint van, az egészen a ködig teljes méretben látszik: semmi nem tűnhet fel
// vagy el a szemünk előtt. Csak az alakja lesz messziről egyszerűbb. Ha így sem fér
// el a kép, a köd húzódik lassan közelebb, lásd gfx_sight.
#define SIMPLE     (FX(9) + rich * FX(0.5))    // Innen a tárgyak egyszerűbb alakja kell
#define FLAT       (FX(13) + rich * FX(0.35))  // Innen egy darab apró növényei egyetlen lista
#define SHORTEST   FX(26) // Ennél közelebb nem jön a köd
#define RICH       31

static const Camera *view;
static int32_t view_sin,view_cos;
static int32_t view_far, view_near, view_wide, view_drop; // Repülve lefelé is messze van a táj
#define POOR 10
static int rich;    // -POOR-31: a szabad helytől függően messzebbről is részletes minden
static int now;     // Képkocka, a mozgó tárgyakhoz
static bool spilled; // Az előző képbe nem fért bele minden
static bool simple; // Távoli tárgy: csak a nagy formák kellenek
static int32_t depth; // A legutóbb vizsgált pont távolsága előrefelé

// Távolság a kamerától, gyökvonás nélkül, pár százalék hibával. Forgáskor nem
// változik, ezért ami egyszer látszik, az a kép szélén is ugyanolyan marad.
static inline int32_t away_from(int32_t x, int32_t z)
{
    int32_t dx = abs(x - view->x), dz = abs(z - view->z);
    int32_t flat = dx > dz ? dx + dz * 3 / 8 : dz + dx * 3 / 8;
    return flat > view_drop ? flat + view_drop * 3 / 8 : view_drop + flat * 3 / 8;
}

// A pont a látótérben van-e, margin sugarú körrel. Világkoordináta.
ITCM_CODE static bool in_view(const Camera *camera, int32_t x, int32_t z, int32_t margin)
{
    int32_t dx = x - camera->x, dz = z - camera->z;
    int32_t side = fx_mul(dx, view_cos) - fx_mul(dz, view_sin);
    depth = fx_mul(dx, view_sin) + fx_mul(dz, view_cos);
    if (side < 0)
        side = -side;
    // Vízszintesen kb. 71 fok látszik. A magasból a lenti táj messzebb van, mint a
    // térképen, ezért szélesebb sáv fér a képbe, a közeli pedig a kép alja alatt marad.
    return depth > view_near - margin && depth < view_far + margin
        && side < fx_mul(depth + view_wide, FX(0.73)) + margin * 5 / 4;
}

static int ground_tile(GroundId ground, int x, int z)
{
    switch (ground)
    {
        case GROUND_GRASS:
        {
            // Kétszer két mezőnként egyforma: messziről egyetlen lap lesz belőlük,
            // és közeledve sem cserélődik ki a minta.
            x >>= 1;
            z >>= 1;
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

// A délvidékek ugyanazokat a csempéket más színben kapják.
static int scenery; // MOOD_ az éppen rajzolt darabon
static rgb land(int ground)
{
    if (ground == GROUND_PATH || ground == GROUND_LAVA)
        return WHITE;
    switch (scenery)
    {
        case MOOD_GOLD:   return RGB15(31, 23, 11);
        case MOOD_DESERT: return ground == GROUND_ROCK ? RGB15(31, 20, 13) : RGB15(31, 28, 22);
        case MOOD_JUNGLE: return RGB15(17, 31, 25);
        case MOOD_ABYSS:  return RGB15(17, 26, 31);
        default:          return WHITE;
    }
}

// A csúcsok a darab legmélyebb pontjához képest állnak: a hegytető magassága nem
// férne el a számábrázolásban.
static inline int corner_height(const Chunk *chunk, int x, int z)
{
    int32_t up = (chunk->height[z][x] - chunk->base) >> chunk->tall;
    return (up < FX(15.9) ? up : FX(15.9)) >> 1;
}

// Egy lap a darabon belül, x0..x1 és z0..z1 mező. A mátrix már a darab sarkán áll.
static void ground_quad(const Chunk *chunk, int tile, int x0, int z0, int x1, int z1)
{
    rgb tint = land(chunk->ground[z0][x0]);
    const uint8_t corner[4][4] = { { x0, z1, 0, 16 }, { x1, z1, 16, 16 }, { x1, z0, 16, 0 }, { x0, z0, 0, 0 } };
    for (int i = 0; i < 4; i++)
    {
        int x = corner[i][0], z = corner[i][1];
        gfx_color(tint, chunk->shade[z][x]);
        gfx_uv(tile, corner[i][2], corner[i][3]);
        glVertex3v16(x * FX_ONE / 2, corner_height(chunk, x, z), z * FX_ONE / 2);
    }
    gfx_count++;
}

// Fél mező: a corner sarok (0: ÉK, 1: DK, 2: DNy, 3: ÉNy) háromszöge. Négyszögként
// megy ki, két egybeeső csúccsal, hogy ne kelljen új glBegin.
static void ground_half(const Chunk *chunk, int tile, int lx, int lz, int corner)
{
    static const uint8_t around[4][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { 0, 0 } };
    for (int i = 0; i < 4; i++)
    {
        const uint8_t *at = around[(corner + 1 - (i > 2 ? 2 : i)) & 3];
        int x = lx + at[0], z = lz + at[1];
        gfx_color(land(chunk->ground[lz][lx]), chunk->shade[z][x]);
        gfx_uv(tile, at[0] * 16, at[1] * 16);
        glVertex3v16(x * FX_ONE / 2, corner_height(chunk, x, z), z * FX_ONE / 2);
    }
    gfx_count++;
}

static void draw_ground(const Chunk *chunk, int lx, int lz)
{
    int x = chunk->cx * 8 + lx, z = chunk->cz * 8 + lz;
    GroundId ground = chunk->ground[lz][lx];
    int tile = ground_tile(ground, x, z), cut = chunk->cut[lz][lx];
    if (cut)
    {
        // A sarok háromszöge a szomszéd talajé, a másik fele a sajátja.
        int corner = (cut - 1) & 3;
        ground_half(chunk, tile, lx, lz, corner + 2);
        ground_half(chunk, ground_tile((cut - 1) / 4, x, z), lx, lz, corner);
        return;
    }
    if (indoor(z) && !in_hall(z) && ground == GROUND_PATH)
        tile = TILE_PLANKS;
    gfx_glow(ground == GROUND_LAVA);
    ground_quad(chunk, tile, lx, lz, lx + 1, lz + 1);
}

// Két mező széles, két mező hosszú folt: messze egy lap, közel négy.
// A part csúcsai kilógnak a kétmezős rácsból: ott nem vonható össze a négy mező,
// mert a szomszéd él mellett fekete rés nyílna.
static bool even_edges(const Chunk *chunk, int x, int z)
{
    if (!chunk->water)
        return true;
    int32_t a = chunk->height[z][x], b = chunk->height[z][x + 2], c = chunk->height[z + 2][x], d = chunk->height[z + 2][x + 2];
    return abs(chunk->height[z][x + 1] * 2 - a - b) < 64 && abs(chunk->height[z + 2][x + 1] * 2 - c - d) < 64
           && abs(chunk->height[z + 1][x] * 2 - a - c) < 64 && abs(chunk->height[z + 1][x + 2] * 2 - b - d) < 64;
}

enum { NEAR_GROUND, PLAIN_GROUND, MERGED_GROUND, BROAD_GROUND }; // Egyre durvább
static void draw_block(const Chunk *chunk, int lx, int lz, int coarse)
{
    const uint8_t *a = &chunk->ground[lz][lx], *b = &chunk->ground[lz + 1][lx];
    const uint8_t *p = &chunk->prop[lz][lx], *q = &chunk->prop[lz + 1][lx];
    if (p[0] == PROP_CAVE_WALL && p[1] == PROP_CAVE_WALL && q[0] == PROP_CAVE_WALL && q[1] == PROP_CAVE_WALL)
        return; // A szikla belsejében nincs padló
    if ((coarse || chunk->water == 2) && even_edges(chunk, lx, lz))
    {
        bool wet = chunk->water == 1;
        if ((a[0] == a[1] && a[0] == b[0] && a[0] == b[1]) || (!wet && coarse >= MERGED_GROUND))
        {
            gfx_glow(b[1] == GROUND_LAVA);
            ground_quad(chunk, ground_tile(b[1], chunk->cx * 8 + lx, chunk->cz * 8 + lz), lx, lz, lx + 2, lz + 2);
            return;
        }
    }
    for (int i = 0; i < 4; i++)
        draw_ground(chunk, lx + (i & 1), lz + i / 2);
}

// Elég sima-e, hogy egyetlen lap legyen: különben a gerincén átlátszana az ég.
static bool straight(const Chunk *chunk, int x, int z)
{
    int32_t a = chunk->height[z][x], b = chunk->height[z][x + 4], c = chunk->height[z + 4][x], d = chunk->height[z + 4][x + 4];
    #define BENT(i, j, p, q) (abs(chunk->height[z + (j)][x + (i)] * 2 - (p) - (q)) > FX(0.4))
    return !BENT(2, 0, a, b) && !BENT(2, 4, c, d) && !BENT(0, 2, a, c) && !BENT(4, 2, b, d);
    #undef BENT
}

// Négyszer négy mező. Nagyon messziről egyetlen lap, a darab szélén kicsit túllógva:
// így a szomszéd sűrűbb rácsa mellett sem nyílik rés.
static void draw_patch(const Chunk *chunk, int lx, int lz, int coarse)
{
    bool whole = coarse == BROAD_GROUND && chunk->water != 1;
    for (int z = lz; z < lz + 4 && whole; z++)
        for (int x = lx; x < lx + 4; x++)
            whole &= chunk->prop[z][x] != PROP_CAVE_WALL && chunk->ground[z][x] != GROUND_LAVA;
    if (!whole)
    {
        for (int i = 0; i < 4; i++)
            draw_block(chunk, lx + (i & 1) * 2, lz + (i & 2), coarse);
        return;
    }
    if (!straight(chunk, lx, lz))
    {
        for (int i = 0; i < 4; i++)
            draw_block(chunk, lx + (i & 1) * 2, lz + (i & 2), MERGED_GROUND);
        return;
    }
    int tile = ground_tile(chunk->ground[lz + 2][lx + 1], chunk->cx * 8 + lx, chunk->cz * 8 + lz);
    rgb tint = land(chunk->ground[lz + 2][lx + 1]);
    static const uint8_t corner[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    gfx_glow(false);
    for (int i = 0; i < 4; i++)
    {
        int x = lx + corner[i][0] * 4, z = lz + corner[i][1] * 4;
        gfx_color(tint, chunk->shade[z][x]);
        gfx_uv(tile, corner[i][0] * 16, corner[i][1] * 16);
        glVertex3v16(x * FX_ONE / 2 + (x == 8 ? 700 : x ? 0 : -700), corner_height(chunk, x, z),
                     z * FX_ONE / 2 + (z == 8 ? 700 : z ? 0 : -700));
    }
    gfx_count++;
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
    if (simple)
    {
        Box crown = { 0, 24, 0, 24, 66, 24, 0, tile, tile, tile };
        Box foot = { 0, -4, 0, 4, 34, 4, 0, TILE_BARK, TILE_BARK, TILE_BARK };
        gfx_box(&foot, WHITE);
        gfx_box(&crown, tints[seed & 3]);
        return;
    }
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

// A tűzvidékiek teteje vörös, az északiaké kék.
static bool cold_roof(int mood) { return mood==MOOD_ICE || mood==MOOD_BLACK; }
static bool hot_roof(int mood) { return mood==MOOD_FIRE || mood==MOOD_LAVA; }

static void draw_house(int seed,bool sign)
{
    static const Box walls = { 0, -8, 0, 36, 46, 32, 32, TILE_WALL, TILE_DOOR, TILE_WALL };
    static const Box roof = { 0, 36, 0, 46, 34, 42, 8, TILE_ROOF, TILE_ROOF, TILE_ROOF };
    static const Box chimney = { 20, 44, -12, 5, 32, 5, 32, TILE_ROCK, TILE_ROCK, TILE_DARK };
    gfx_box(&walls, WHITE);
    rgb roof_color=cold_roof(scenery)?RGB15(14,24,31):hot_roof(scenery)?RGB15(31,13,6):
        seed%2?RGB15(20,30,23):RGB15(31,23,15);
    gfx_box(&roof, roof_color);
    if(simple) return;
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

// Az ajtó, ami a ház déli oldalán nyílik, vagy NULL. Aminek van, annak cégér jár.
// Csak a közeli kapuk közt keres, az összeset nézni házanként lassú lenne.
#define DOORS 64
static const Passage *doors[DOORS];
static int door_count,door_x=-999,door_z;
static void find_doors(int x,int z)
{
    enum { AROUND=72 };
    if(abs(x-door_x)<8 && abs(z-door_z)<8) return;
    door_x=x;
    door_z=z;
    door_count=0;
    for(int i=0;i<gate_count && door_count<DOORS;i+=2)
        if(abs(gates[i].x-x)<AROUND && abs(gates[i].z-z)<AROUND) doors[door_count++]=&gates[i];
}
static const Passage *door_of(int x,int z)
{
    for(int i=0;i<door_count;i++)
        if(abs(doors[i]->x-x)<2 && (unsigned)(doors[i]->z-z-2)<5) return doors[i];
    return NULL;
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

static void draw_hall_house(const Passage *door)
{
    int within=door && indoor(door->tz)?room_index(door->tx,door->tz):-1;
    bool gold=within==ROOM_GOLDBUTT; // Az Arany Csikk: bíbor tető, sárga fény
    bool office=within==ROOM_OFFICE || within==ROOM_ARCHIVE; // Fehér és egyenes, a többi fából van
    gfx_box(&(Box){0,-8,0,70,72,62,32,office?TILE_PLATE:TILE_WALL,office?TILE_WALL:TILE_PLANKS,TILE_WALL},
            office?RGB15(30,31,28):RGB15(31,26,20));
    plain_box(0,62,0,82,46,74,5,TILE_ROOF,office?RGB15(17,20,28):gold?RGB15(22,6,18):RGB15(31,17,9));
    if(simple) return;
    gfx_box(&(Box){0,-8,64,16,52,4,26,TILE_DOOR,TILE_DOOR,TILE_LOG},WHITE);
    for(int s=-1;s<=1;s+=2)
    {
        plain_box(s*52,-8,66,6,72,6,28,office?TILE_ROCK:TILE_LOG,WHITE);
        lit(s*36,22,63,8,16,1,32,TILE_PLAIN,RGB15(31,21,6));
    }
    lit(0,62,72,12,20,3,6,TILE_GEM,office?RGB15(12,24,31):RGB15(31,23,7));
    for(int k=-3;gold && k<=3;k++) // Lámpasor az ereszen
        lit(k*20,58,76,4,6,2,32,TILE_PLAIN,k&1?RGB15(31,26,8):RGB15(27,6,12));
}

static void draw_town(PropId prop,int x,int z,int seed)
{
    switch(prop)
    {
        case PROP_HALL: draw_hall_house(door_of(x,z)); break;
        case PROP_BOAT:
            plain_box(0,-6,0,40,24,24,30,TILE_WALL,WHITE);
            plain_box(0,16,0,46,34,30,9,TILE_PLANKS,RGB15(26,18,12)); // A hajó feneke a tető
            plain_box(0,48,0,40,5,3,26,TILE_LOG,WHITE);
            lit(14,4,25,5,8,1,32,TILE_PLAIN,RGB15(31,21,6));
            break;
        case PROP_TOWER:
            if(settlement_at(x,z)==&settlements[0]) // A fővárosé
            {
                plain_box(0,-12,0,27,125,27,29,TILE_ROCK,RGB15(31,30,27));
                plain_box(0,105,0,32,14,32,32,TILE_WALL,WHITE);
                plain_box(0,119,0,34,72,34,0,TILE_ROOF,RGB15(7,15,31));
                if(!simple)
                {
                    lit(0,78,26,4,16,2,32,TILE_PLAIN,RGB15(31,22,6));
                    plain_box(0,30,27,9,38,1,32,TILE_CLOTH,RGB15(5,12,31));
                    plain_box(0,43,29,6,6,1,8,TILE_GEM,RGB15(31,23,5));
                }
                break;
            }
            plain_box(0,-6,0,25,92,25,26,TILE_ROCK,RGB15(29,27,25));
            plain_box(0,84,0,27,38,27,0,TILE_ROOF,RGB15(28,14,9));
            lit(0,60,22,5,9,2,32,TILE_PLAIN,RGB15(31,21,6));
            break;
        case PROP_WALL:
            if(settlement_at(x,z)==&settlements[0])
            {
                plain_box(0,-16,0,16,90,16,32,TILE_ROCK,RGB15(30,29,27));
                if(!simple && ((x+z)&1)) plain_box(0,74,0,15,14,15,32,TILE_WALL,WHITE);
            }
            else plain_box(0,-6,0,16,48+((x+z)&1)*6,16,32,TILE_ROCK,RGB15(27,26,25));
            break;
        case PROP_LAMP:
            plain_box(0,-2,0,2,44,2,28,TILE_LOG,WHITE);
            lit(0,40,0,5,11,5,16,TILE_GEM,room_index(x,z)==ROOM_VELVET?RGB15(31,5,8):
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
            bool cold=mood(x,z)==MOOD_ICE || mood(x,z)==MOOD_BLACK || room_index(x,z)==ROOM_OBSERVATORY;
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

// A tárgy a saját helyén, a mátrix már ott áll.
static void prop_shape(PropId prop, int x, int z, bool snowy)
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
    int wide = world_prop_width(prop, z), high = world_prop_height(prop, z);

    if (wide != 16 || high != 16)
        glScalef32(wide * FX_ONE / 16, high * FX_ONE / 16, wide * FX_ONE / 16);

    if ((prop == PROP_HOUSE || prop == PROP_TALL_HOUSE || prop == PROP_BARREL_HOUSE || prop == PROP_BOOT_HOUSE
         || prop == PROP_BOAT || prop == PROP_MUD_HOUSE || prop == PROP_TENT) && !door_of(x, z))
        glRotateYi((seed % 9 - 4) * 260);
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
        case PROP_ROCK:
            gfx_box(&rock,WHITE);
            break;
        case PROP_HOUSE:        draw_house(seed,door_of(x,z)); break;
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
            if(casino_room(room_index(x,z))) // Zöld posztó, zsetonok
            {
                gfx_box(&(Box){0,12,0,21,3,14,32,TILE_LOG,TILE_LOG,TILE_CLOTH},RGB15(10,25,13));
                gfx_box(&(Box){-8,15,3,2,4,2,32,TILE_PLAIN,TILE_PLAIN,TILE_PLAIN},RGB15(29,6,6));
                gfx_box(&(Box){7,15,-3,2,2,2,32,TILE_PLAIN,TILE_PLAIN,TILE_PLAIN},RGB15(30,25,8));
                break;
            }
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
            if(prop==PROP_SIGNPOST) signs_draw(x,z,simple);
            else if(!flora_draw(prop,seed,scenery,snowy,now,simple) && !wilds_draw(prop,x,z,seed,now,simple) && !landmark_draw(prop,x,z,seed,now,simple)) draw_town(prop,x,z,seed);
            break;
    }
    if(!simple)
        trims_draw(prop,seed,cold_roof(scenery)?RGB15(14,24,31):hot_roof(scenery)?RGB15(31,13,6):seed%2?RGB15(20,30,23):RGB15(31,23,15));
}

static void draw_prop(PropId prop, int x, int z, int32_t y, bool snowy)
{
    glPushMatrix();
    gfx_translate(x * FX_ONE + FX_ONE / 2, y, z * FX_ONE + FX_ONE / 2);
    prop_shape(prop, x, z, snowy);
    glPopMatrix(1);
}

// Amelyik minden képkockában más: ezt nem lehet előre elkészíteni. Ha egy tárgy
// rajza a now-t vagy a gfx_glow villogását használja, ide is fel kell venni.
static bool lively(PropId prop)
{
    switch (prop)
    {
        case PROP_CATHEDRAL: case PROP_FOUNTAIN: case PROP_SHIP: case PROP_WINDMILL: case PROP_EYE_FLOWER:
        case PROP_LAVAFALL: case PROP_BUTT: case PROP_DRIFT: case PROP_SMOKE_GATE: case PROP_EMBER_GATE:
        case PROP_HEARTH: case PROP_ROULETTE: case PROP_SLOTS: case PROP_TELESCOPE:
        case PROP_GIANT_TREE: case PROP_GLOW_SHROOM: case PROP_CAVE_MOUTH: case PROP_TEMPLE: case PROP_PALACE:
        case PROP_TRAP_FLOWER: case PROP_KELP: case PROP_WATERFALL:
            return true;
        default:
            return false;
    }
}

// Ezek messziről mozdulatlanok, ott nekik is elég a kész lista.
static bool rests_afar(PropId prop)
{
    return prop == PROP_EYE_FLOWER || prop == PROP_TRAP_FLOWER || prop == PROP_GLOW_SHROOM || prop == PROP_KELP;
}

void world_draw_prop(PropId prop, int x, int z)
{
    draw_prop(prop, x, z, world_height(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2), false);
}

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG)
#define VEIL  22 // Ennyivel áttetszőbb, ami eltakarná a karaktert
#define FADED(veil) (POLY_ALPHA(31 - (veil)) | POLY_CULL_BACK | POLY_ID(8) | POLY_FOG)

// Igaz, ha a tárgy a kamera és a karakter (a gazdapont) közé esik.
static bool blocks_view(PropId prop, int x, int z)
{
    if (view->air > FX(0.6))
        return false; // Repülve minden a hős alatt van
    switch (prop)
    {
        case PROP_BUSH: case PROP_FERN: case PROP_LOG: case PROP_STUMP: case PROP_FLOWERS: case PROP_REEDS:
        case PROP_PEBBLES: case PROP_THORNS: case PROP_ICICLES: case PROP_ROCK_ARCH:
        case PROP_MUSHROOM: case PROP_CAMPFIRE: case PROP_DUMMY: case PROP_LAMP: case PROP_CROP:
        case PROP_FENCE: case PROP_BARREL: case PROP_GRAVE: case PROP_RUG: case PROP_STOOL:
        case PROP_PEW: case PROP_EYE_FLOWER: case PROP_BAR: case PROP_BED: case PROP_SOLID:
        case PROP_SMOKE_GATE: case PROP_EMBER_GATE:
            return false;
        default:
            if (world_tall(prop))
                return false; // Ezek elé behúzódik a kamera
            break;
    }
    int32_t dx = x * FX_ONE + FX_ONE / 2 - view->x;
    int32_t dz = z * FX_ONE + FX_ONE / 2 - view->z;
    int32_t s = sinLerp(view->yaw), c = cosLerp(view->yaw);
    int32_t forward = fx_mul(dx, s) + fx_mul(dz, c);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s);
    int32_t reach = FX(0.6) + (prop == PROP_ARCH || prop == PROP_AQUEDUCT ? FX(2) : world_prop_width(prop, z) * FX_ONE / 32);
    int32_t to_hero = fx_length(gfx_origin[0] - view->x, gfx_origin[2] - view->z);
    return forward < to_hero && side > -reach && side < reach;
}

// A szoba vagy csarnok, amelyikben a játékos van. Más ilyenkor nem látszik.
static bool inside;
static Area room;

// --- Előre elkészített darabok -------------------------------------------------

// Egy tárgy a darabban. A képe két részletességgel készül el, amikor először kell.
enum { ITEM_PROP, ITEM_LIVELY, ITEM_TUFT };
typedef struct
{
    uint8_t cell, prop, kind; // cell: z * 8 + x
    bool big;                 // A nagy épület zsúfolt képen is marad
    uint16_t wide;            // Sugár a kiszűréshez, 1/16 mező
    uint8_t last;             // Melyik képben látszott utoljára
    uint8_t veil;             // Mennyire áttetsző
    bool rough;               // A távoli alakja van kint
    int32_t y;
    GfxList looks[2];         // Közeli, távoli
} Item;

typedef struct
{
    int16_t cx, cz;
    bool ready;
    uint8_t count, solid; // Az első solid darab magában áll, a többi apró növény
    bool flat;            // Az apró növények most egyetlen közös listából látszanak
    int16_t flat_yaw;     // Erre néznek benne
    GfxList flats;
    GfxList near[4][2];   // Negyedenként: teljes, összevont
    GfxList far[2];       // Az egész darab
    Item *items;
} Sketch;

#define RING  16  // Ennyi darab széles a táblázat, a látható terület elfér benne
#define ITEMS 64
static Sketch *sketches; // NULL: nem jutott rá memória, minden képkocka újraszámol
static int refresh;      // Ennyi elavult színű lista készülhet még újra ebben a képben

void world_draw_init(void)
{
    list_init();
    bridge_draw_init();
    if (!list_works())
        return;
    sketches = calloc(RING * RING, sizeof(*sketches));
    Item *items = malloc(RING * RING * ITEMS * sizeof(*items));
    if (!sketches || !items)
    {
        free(sketches);
        free(items);
        sketches = NULL;
        return;
    }
    for (int i = 0; i < RING * RING; i++)
        sketches[i].items = items + i * ITEMS;
}

static void sketch_items(Sketch *sketch, const Chunk *chunk);

static Sketch *sketch_of(const Chunk *chunk)
{
    if (!sketches)
        return NULL;
    Sketch *s = &sketches[(chunk->cz & (RING - 1)) * RING + (chunk->cx & (RING - 1))];
    if (!s->ready || s->cx != chunk->cx || s->cz != chunk->cz)
    {
        Item *items = s->items;
        *s = (Sketch){ .cx = chunk->cx, .cz = chunk->cz, .ready = true, .items = items };
        sketch_items(s, chunk);
    }
    return s;
}

// Kell-e most (újra) elkészíteni. Ami hiányzik, az mindig, ami csak más fényben
// készült, abból képkockánként néhány: egy árnyalat eltérés nem látszik.
static bool stale(const GfxList *list)
{
    if (!list_ready(list))
        return true;
    if (list->light == gfx_light() || refresh <= 0)
        return false;
    refresh--;
    return true;
}

// A látható darabok, közelről távolra: ha betelik a kép, a messzi marad ki.
#define SEEN 128
static struct { const Chunk *chunk; Sketch *sketch; int32_t depth; } seen[SEEN];
static int seen_count;

static void find_seen(void)
{
    int cx = view->x >> 15, cz = view->z >> 15, reach = (view_far >> 15) + 1;
    seen_count = 0;
    for (int range = 0; range <= reach; range++)
        for (int z = cz - range; z <= cz + range; z++)
            for (int x = cx - range; x <= cx + range; x += z > cz - range && z < cz + range && range ? 2 * range : 1)
            {
                if (inside && ((unsigned)(x * 8 - room.x) >= (unsigned)room.w
                               || (unsigned)(z * 8 - room.z) >= (unsigned)room.h))
                    continue;
                if (seen_count == SEEN || !in_view(view, x * FX(8) + FX(4), z * FX(8) + FX(4), FX(9)))
                    continue;
                const Chunk *chunk = world_chunk(x, z);
                if (!chunk)
                    continue;
                seen[seen_count].chunk = chunk;
                seen[seen_count].depth = depth;
                seen[seen_count++].sketch = sketch_of(chunk);
            }
}

static void ground_part(const Chunk *chunk, int part, int coarse) // part: negyed, vagy -1 az egész
{
    glBegin(GL_QUADS);
    for (int i = 0; i < 4; i++)
        if (part < 0 || part == i)
            draw_patch(chunk, (i & 1) * 4, (i & 2) * 2, coarse);
    glEnd();
    gfx_glow(false);
}

static void ground_list(const Chunk *chunk, GfxList *list, int part, int coarse)
{
    if (list && stale(list))
    {
        list_begin();
        ground_part(chunk, part, coarse);
        list_end(list);
    }
    if (list && list_ready(list))
        list_draw(list);
    else
        ground_part(chunk, part, coarse);
}

static void ground_chunk(const Chunk *chunk, Sketch *sketch)
{
    int32_t away, x0 = chunk->cx * FX(8), z0 = chunk->cz * FX(8);
    scenery = chunk->mood;
    glPushMatrix();
    gfx_translate(x0, chunk->base, z0);
    if (chunk->tall)
        glScalef32(FX_ONE, 2 * FX_ONE, FX_ONE);
    away = away_from(x0 + FX(4), z0 + FX(4));
    if (away > MERGED + FX(4))
    {
        int coarse = away > BROAD + FX(4) ? BROAD_GROUND : MERGED_GROUND;
        ground_list(chunk, sketch ? &sketch->far[coarse - MERGED_GROUND] : NULL, -1, coarse);
    }
    else
        for (int i = 0; i < 4; i++)
            if (in_view(view, x0 + (i & 1 ? FX(6) : FX(2)), z0 + (i & 2 ? FX(6) : FX(2)), FX(2.9)))
            {
                int coarse = away_from(x0 + (i & 1 ? FX(6) : FX(2)), z0 + (i & 2 ? FX(6) : FX(2))) > COARSE + FX(1) ? PLAIN_GROUND : NEAR_GROUND;
                ground_list(chunk, sketch ? &sketch->near[i][coarse] : NULL, i, coarse);
            }
    glPopMatrix(1);
}

// Apró növény: messziről egyetlen lap is elég belőle, lásd flora_flat.
static bool plant(PropId prop)
{
    switch (prop)
    {
        case PROP_MUSHROOM: case PROP_CROP: case PROP_FERN: case PROP_FLOWERS: case PROP_REEDS:
        case PROP_PEBBLES: case PROP_THORNS: case PROP_STUMP: case PROP_BUSH:
            return true;
        default:
            return false;
    }
}

static int32_t prop_wide(PropId prop, int z)
{
    // A nagy épületek széle már akkor is látszhat, amikor a közepük még nem.
    int half = world_prop_half(prop);
    return half || prop == PROP_CAVE_MOUTH ? (world_prop_reach(prop, z) + 2) * FX_ONE : prop == PROP_AQUEDUCT || prop == PROP_SHIP ? FX(8)
           : prop == PROP_ELDER_TREE || prop == PROP_ROCK_ARCH ? FX(4.5) : world_prop_width(prop, z) * FX(1.6) / 24;
}

// Fűcsomó a szabad mezőkön. A seed-et a helye adja.
static unsigned tuft_seed(int x, int z) { return (unsigned)x * 2654435761u ^ (unsigned)z * 2246822519u; }
static bool tuft_here(int ground, int x, int z)
{
    return (ground == GROUND_GRASS || ground == GROUND_MOSS || ground == GROUND_SNOW) && tuft_seed(x, z) >> 28 <= 2;
}

static void tuft_place(int x, int z, int32_t *px, int32_t *pz)
{
    unsigned seed = tuft_seed(x, z);
    *px = x * FX_ONE + FX(0.25) + (seed & 2047);
    *pz = z * FX_ONE + FX(0.25) + ((seed >> 12) & 2047);
}

static void tuft_shape(unsigned seed, bool snowy)
{
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    plain_box(0, -3, 0, 6, 9 + (seed % 7), 5, 4, tile, snowy ? WHITE : RGB15(23, 31, 15));
    if (simple)
        return;
    plain_box(6, -2, 2, 4, 10, 4, 0, tile, WHITE);
    plain_box(-6, -2, -2, 4, 7 + (seed >> 5) % 5, 4, 2, tile, snowy ? WHITE : RGB15(27, 31, 20));
    if (seed & 4 && !snowy)
        plain_box(0, 8 + seed % 7, 0, 3, 4, 3, 23, TILE_PLAIN, seed & 8 ? RGB15(31, 16, 24) : RGB15(31, 27, 8));
}

static void item_shape(const Item *item, int x, int z, int ground)
{
    if (item->kind == ITEM_TUFT)
        tuft_shape(tuft_seed(x, z), ground == GROUND_SNOW);
    else
        prop_shape(item->prop, x, z, ground == GROUND_SNOW);
}

// Összeszedi, mi áll a darabon. Előre a nagyobbak, a végére az apró növények.
static void sketch_items(Sketch *sketch, const Chunk *chunk)
{
    for (int turn = 0; turn < 2; turn++)
    {
        for (int cell = 0; cell < CHUNK_CELLS * CHUNK_CELLS && sketch->count < ITEMS; cell++)
        {
            int lx = cell & 7, lz = cell >> 3, x = chunk->cx * 8 + lx, z = chunk->cz * 8 + lz;
            PropId prop = chunk->prop[lz][lx];
            bool blank = prop == PROP_NONE;
            Item item = { .cell = cell, .prop = prop };
            int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2;
            if (blank && turn && !indoor(z) && tuft_here(chunk->ground[lz][lx], x, z))
            {
                tuft_place(x, z, &px, &pz);
                item.kind = ITEM_TUFT;
                item.wide = 7;
                item.y = world_height(px, pz);
                sketch->items[sketch->count++] = item;
            }
            if (blank || prop == PROP_SOLID || prop == PROP_CAVE_WALL || prop == PROP_CHEST || plant(prop) != (turn == 1))
                continue;
            item.kind = lively(prop) ? ITEM_LIVELY : ITEM_PROP;
            item.big = world_prop_half(prop) >= 2;
            item.wide = prop_wide(prop, z) >> 8;
            item.y = prop == PROP_SHIP ? WATER_Y : world_height(px, pz);
            sketch->items[sketch->count++] = item;
        }
        if (!turn)
            sketch->solid = sketch->count;
    }
}

static void draw_item(const Chunk *chunk, Item *item)
{
    int lx = item->cell & 7, lz = item->cell >> 3, x = chunk->cx * 8 + lx, z = chunk->cz * 8 + lz;
    int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2;
    if (item->kind == ITEM_TUFT)
        tuft_place(x, z, &px, &pz);
    if (!in_view(view, px, pz, item->wide << 8))
        return;
    if (item->prop == PROP_CATHEDRAL && fx_length(px - gfx_origin[0], pz - gfx_origin[2]) > CATHEDRAL_NEAR)
        return;
    int32_t away = away_from(px, pz);
    bool new = !sketches || item->last != (uint8_t)(now - 1); // A kép szélén jön be, vagy most fordultunk felé
    item->last = now;
    if (gfx_count > gfx_room() && away > SHORTEST - FX(6) && !item->big)
    {
        spilled = true;
        return;
    }
    // A két alak közt széles a sáv, hogy a határon ne váltogasson.
    int32_t swap = item->kind == ITEM_TUFT ? FX(8) + rich * FX(0.25) : SIMPLE;
    if (new || away > swap + FX(1.5) || away < swap - FX(1.5))
        item->rough = away > swap;
    simple = item->rough;
    int ground = chunk->ground[lz][lx];
    GfxList *list = !sketches || (item->kind == ITEM_LIVELY && !(simple && rests_afar(item->prop))) ? NULL : &item->looks[simple];
    if (list && stale(list))
    {
        list_begin();
        item_shape(item, x, z, ground);
        list_end(list);
    }
    // Ami eltakarná a karaktert, az áttetsző.
    int veil = item->kind <= ITEM_LIVELY && blocks_view(item->prop, x, z) ? VEIL : 0;
    item->veil = new ? veil : fx_clamp(veil, item->veil - 2, item->veil + 2);
    if (item->veil)
        glPolyFmt(FADED(item->veil));
    glPushMatrix();
    gfx_translate(px, item->y, pz);
    if (list && list_ready(list))
        list_draw(list);
    else
        item_shape(item, x, z, ground);
    glPopMatrix(1);
    if (item->veil)
        glPolyFmt(SOLID);
}

// Egy darab összes apró növénye messziről: mind egy-egy lap, a kamera felé fordulva.
static void flat_shape(const Chunk *chunk, const Sketch *sketch, int16_t yaw)
{
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    glBegin(GL_QUADS);
    for (int i = sketch->solid; i < sketch->count; i++)
    {
        const Item *item = &sketch->items[i];
        int lx = item->cell & 7, lz = item->cell >> 3, x = chunk->cx * 8 + lx, z = chunk->cz * 8 + lz;
        int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2;
        bool snowy = chunk->ground[lz][lx] == GROUND_SNOW;
        Flat f = { 7, 6, 4, TILE_LEAVES, false, RGB15(23, 31, 15) };
        if (item->kind == ITEM_TUFT)
        {
            unsigned seed = tuft_seed(x, z);
            tuft_place(x, z, &px, &pz);
            f.h += seed % 7;
            if (snowy)
            {
                f.tile = TILE_SNOW_LEAVES;
                f.color = WHITE;
            }
        }
        else
            flora_flat(item->prop, (x * 31 + z * 17) & 255, scenery, snowy, &f);
        int mx = (px - chunk->cx * FX(8)) >> 1, mz = (pz - chunk->cz * FX(8)) >> 1, y = (item->y - chunk->base) >> 1;
        if (y > FX(7))
            y = FX(7);
        int wide = f.w * UNIT, top = wide * f.top / 32;
        const int side[4] = { -wide, wide, top, -top };
        gfx_glow(f.glow);
        gfx_color(f.color, 26);
        for (int k = 0; k < 4; k++)
        {
            gfx_uv(f.tile, k == 1 || k == 2 ? 16 : 0, k < 2 ? 16 : 0);
            glVertex3v16(mx + fx_mul(side[k], c), k < 2 ? y - 2 * UNIT : y + f.h * UNIT, mz - fx_mul(side[k], s));
        }
        gfx_count++;
    }
    glEnd();
    gfx_glow(false);
}

static void flat_plants(const Chunk *chunk, Sketch *sketch)
{
    int32_t x0 = chunk->cx * FX(8), z0 = chunk->cz * FX(8);
    int16_t yaw = fx_heading(view->x - x0 - FX(4), view->z - z0 - FX(4));
    // Pár fok eltérés nem látszik, annyiért nem készül új.
    if (abs(fx_turn(sketch->flat_yaw, yaw)) > 1500)
        sketch->flats.at = 0;
    if (stale(&sketch->flats))
    {
        sketch->flat_yaw = yaw;
        list_begin();
        flat_shape(chunk, sketch, yaw);
        list_end(&sketch->flats);
    }
    glPushMatrix();
    gfx_translate(x0, chunk->base, z0);
    if (list_ready(&sketch->flats))
        list_draw(&sketch->flats);
    else
        flat_shape(chunk, sketch, yaw);
    glPopMatrix(1);
}

static void prop_chunk(const Chunk *chunk, Sketch *sketch)
{
    scenery = chunk->mood;
    if (chunk->rocky)
    {
        glPushMatrix();
        gfx_translate(chunk->cx * FX(8), chunk->base, chunk->cz * FX(8));
        wilds_walls(chunk, view->x, view->z);
        glPopMatrix(1);
    }
    static Item spare[ITEMS];
    Sketch now_only = { .items = spare };
    if (!sketch)
        sketch_items(sketch = &now_only, chunk);
    int32_t away = away_from(chunk->cx * FX(8) + FX(4), chunk->cz * FX(8) + FX(4));
    if (away > FLAT + FX(1.5) || away < FLAT - FX(1.5))
        sketch->flat = away > FLAT;
    bool flat = sketch->flat && sketch->count > sketch->solid && !indoor(chunk->cz * 8);
    int count = flat ? sketch->solid : sketch->count;
    for (int i = 0; i < count; i++)
        draw_item(chunk, &sketch->items[i]);
    if (flat)
        flat_plants(chunk, sketch);
}

static int water_shift;

static void water_quad(int x, int z, int size)
{
    int x0 = x * FX_ONE / 2, x1 = (x + size) * FX_ONE / 2, z0 = z * FX_ONE / 2, z1 = (z + size) * FX_ONE / 2;
    // Egy lap a 16 képpontos minta felét kapja, így elcsúszva is a csempén belül marad.
    int v = water_shift;
    gfx_uv(TILE_WATER, 0, v + 8);
    glVertex3v16(x0, 0, z1);
    gfx_uv(TILE_WATER, 16, v + 8);
    glVertex3v16(x1, 0, z1);
    gfx_uv(TILE_WATER, 16, v);
    glVertex3v16(x1, 0, z0);
    gfx_uv(TILE_WATER, 0, v);
    glVertex3v16(x0, 0, z0);
    gfx_count++;
}

static bool is_wet(const Chunk *chunk, int x, int z)
{
    return chunk->wet[z] >> x & 1;
}

static void water_chunk(const Chunk *chunk)
{
    if (!chunk->water)
        return;
    int32_t x0 = chunk->cx * FX(8), z0 = chunk->cz * FX(8);
    glPushMatrix();
    gfx_translate(x0, WATER_Y, z0);
    glBegin(GL_QUADS);
    for (int z = 0; z < CHUNK_CELLS; z += 2)
        for (int x = 0; x < CHUNK_CELLS; x += 2)
        {
            if (!in_view(view, x0 + (x + 1) * FX_ONE, z0 + (z + 1) * FX_ONE, FX(1.5)))
                continue;
            int wet = is_wet(chunk, x, z) + is_wet(chunk, x + 1, z) + is_wet(chunk, x, z + 1)
                      + is_wet(chunk, x + 1, z + 1);
            if (wet == 4 && depth > FX(5))
                water_quad(x, z, 2);
            else
                for (int i = 0; wet && i < 4; i++)
                    if (is_wet(chunk, x + (i & 1), z + i / 2))
                        water_quad(x + (i & 1), z + i / 2, 1);
        }
    glEnd();
    glPopMatrix(1);
}

// Csarnokonként és szobánként más falak. A szobák sorrendje a ROOM_LIST-é.
static void draw_walls(const Camera *camera,bool hall)
{
    static const rgb hall_tints[HALL_COUNT]={RGB15(16,26,14),RGB15(30,16,8),RGB15(16,24,31),
        RGB15(8,24,25),RGB15(30,10,5),RGB15(19,15,31),RGB15(20,27,9),RGB15(27,25,20),RGB15(25,8,12),RGB15(31,19,6),RGB15(10,30,26),RGB15(23,12,31)};
    static const struct { rgb tint; uint8_t wall,beam,h; } looks[ROOM_COUNT]={
        [ROOM_BELLS]={RGB15(29,18,8),TILE_ROCK,TILE_PLATE,152},
        [ROOM_SALTS]={RGB15(15,28,29),TILE_WALL,TILE_LOG,114},
        [ROOM_DEN]={RGB15(29,23,15),TILE_WALL,TILE_LOG,104},
        [ROOM_PRISMS]={RGB15(19,13,29),TILE_PLATE,TILE_ORE,162},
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
        [ROOM_GOLDBUTT]={RGB15(25,9,20),TILE_CLOTH,TILE_PLATE,136},
        [ROOM_CASINO]={RGB15(28,6,7),TILE_CLOTH,TILE_PLATE,130},
        [ROOM_ARCHIVE]={RGB15(24,23,18),TILE_WALL,TILE_LOG,140},
        [ROOM_SEWER]={RGB15(14,21,14),TILE_ROCK,TILE_ROCK,100},
        [ROOM_BALLROOM]={RGB15(17,25,31),TILE_WALL,TILE_PLATE,160},
        [ROOM_SHIPBAR]={RGB15(24,17,11),TILE_PLANKS,TILE_LOG,96},
        [ROOM_TAILOR]={RGB15(29,20,26),TILE_CLOTH,TILE_LOG,108},
        [ROOM_BOWYER]={RGB15(21,26,15),TILE_PLANKS,TILE_LOG,112},
        [ROOM_MAGIC]={RGB15(19,12,28),TILE_CLOTH,TILE_ORE,130},
        [ROOM_BAKERY]={RGB15(31,27,18),TILE_WALL,TILE_LOG,104},
        [ROOM_JEWELER]={RGB15(17,26,30),TILE_WALL,TILE_PLATE,112},
        [ROOM_FLAT]={RGB15(28,24,17),TILE_WALL,TILE_LOG,100},
        [ROOM_SQUAT]={RGB15(20,19,16),TILE_WALL,TILE_LOG,100},
        [ROOM_BATH]={RGB15(20,29,30),TILE_ROCK,TILE_PLATE,130},
        [ROOM_FIRE_TEMPLE]={RGB15(29,13,9),TILE_ROCK,TILE_ROCK,200},
        [ROOM_FIRE_SMITH]={RGB15(25,14,12),TILE_ROCK,TILE_ORE,120},
        [ROOM_FIRE_INN]={RGB15(30,18,10),TILE_PLANKS,TILE_LOG,116},
        [ROOM_FIRE_GOODS]={RGB15(28,19,12),TILE_WALL,TILE_LOG,108},
        [ROOM_ICE_TEMPLE]={RGB15(20,27,31),TILE_ROCK,TILE_PLATE,200},
        [ROOM_ICE_SMITH]={RGB15(19,23,27),TILE_ROCK,TILE_LOG,116},
        [ROOM_ICE_INN]={RGB15(25,22,19),TILE_LOG,TILE_LOG,112},
        [ROOM_FURRIER]={RGB15(27,20,14),TILE_LEATHER,TILE_LOG,104},
        [ROOM_HUT]={RGB15(24,19,14),TILE_LOG,TILE_LOG,96},
        [ROOM_WITCH]={RGB15(15,20,14),TILE_PLANKS,TILE_BARK,104},
        [ROOM_CRYPT]={RGB15(17,16,22),TILE_ROCK,TILE_ROCK,120},
        [ROOM_LAVA_SMITH]={RGB15(24,11,9),TILE_ROCK,TILE_ORE,124},
        [ROOM_GOLD_INN]={RGB15(31,22,9),TILE_PLANKS,TILE_BARK,116},
        [ROOM_GOLD_BOWS]={RGB15(28,21,10),TILE_BARK,TILE_BARK,108},
        [ROOM_OLD_TREE]={RGB15(25,17,11),TILE_BARK,TILE_BARK,210},
        [ROOM_GOLD_SMITH]={RGB15(26,19,13),TILE_ROCK,TILE_LOG,112},
        [ROOM_PALACE]={RGB15(31,26,16),TILE_WALL,TILE_PLATE,210},
        [ROOM_SAND_SMITH]={RGB15(29,21,13),TILE_WALL,TILE_LOG,108},
        [ROOM_SAND_TEMPLE]={RGB15(30,24,14),TILE_ROCK,TILE_ROCK,190},
        [ROOM_BAZAAR]={RGB15(28,12,14),TILE_CLOTH,TILE_LOG,124},
        [ROOM_SAND_INN]={RGB15(31,24,15),TILE_WALL,TILE_LOG,112},
        [ROOM_PYRAMID]={RGB15(25,18,10),TILE_LOG,TILE_PLANKS,160},
        [ROOM_DEEP_INN]={RGB15(16,21,24),TILE_ROCK,TILE_LOG,110},
        [ROOM_DEEP_SMITH]={RGB15(19,17,21),TILE_ROCK,TILE_ORE,112},
        [ROOM_LOST_TEMPLE]={RGB15(15,23,16),TILE_ROCK,TILE_ROCK,190},
        [ROOM_JUNGLE_SHOP]={RGB15(20,25,13),TILE_CAP,TILE_STEM,104},
        [ROOM_SMOKE_SHOP]={RGB15(21,16,27),TILE_CLOTH,TILE_LOG,112},
        [ROOM_EMBER_SHOP]={RGB15(24,13,11),TILE_ROCK,TILE_LOG,112},
    };
    int k=hall?room.x/32:room_index(room.x,room.z);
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
            bool church=!hall && (k==ROOM_CATHEDRAL || k==ROOM_FIRE_TEMPLE || k==ROOM_ICE_TEMPLE || k==ROOM_SAND_TEMPLE || k==ROOM_LOST_TEMPLE || k==ROOM_PALACE);
            if(!hall && !(i==2 && (j==1 || j==-1)))
            {
                plain_box(0,16,3,wide,4,2,32,beam,WHITE);
                if(!church && ((i+j+k)&1))
                {
                    plain_box(0,43,4,18,43,2,32,TILE_LOG,WHITE);
                    lit(0,47,7,14,35,1,32,TILE_PLAIN,gfx_mix(tint,WHITE,9));
                    plain_box(0,47,9,2,35,1,32,beam,WHITE);
                    plain_box(0,64,9,14,2,1,32,beam,WHITE);
                }
            }
            if(hall || church)
            {
                gfx_glow(true);
                if(hall) gfx_box(&(Box){2-wide,58,11,4,13,3,8,TILE_GEM,TILE_GEM,TILE_GEM},gfx_mix(tint,WHITE,10));
                else gfx_box(&(Box){0,64,3,15,96,1,14,TILE_GEM,TILE_GEM,TILE_GEM},
                             k==ROOM_FIRE_TEMPLE?RGB15(31,12,3):k==ROOM_ICE_TEMPLE?RGB15(12,27,31):k==ROOM_LOST_TEMPLE?RGB15(12,30,14):
                             k==ROOM_SAND_TEMPLE || k==ROOM_PALACE?RGB15(31,24,8):j&2?RGB15(31,14,6):RGB15(10,21,31));
                gfx_glow(false);
            }
            glPopMatrix(1);
        }
        if(i==2)
        {
            glTranslatef32(-16*UNIT,0,-(away*32-8)*UNIT); // Az ajtó mezője a középtől keletre esik
            gfx_box(&(Box){0,0,0,18,53,2,32,TILE_DOOR,TILE_DOOR,TILE_LOG},WHITE);
        }
        glPopMatrix(1);
    }
}

void world_draw(const Camera *camera)
{
    view_sin=sinLerp(camera->yaw);
    view_cos=cosLerp(camera->yaw);
    view=camera;
    int at_x=gfx_origin[0]>>12,at_z=gfx_origin[2]>>12;
    inside=indoor(at_z);
    room=area_at(at_x,at_z);
    find_doors(at_x,at_z);
    now++;
    // Ha tele a kép vagy nem bírja a gép, előbb az alakok egyszerűsödnek, aztán a köd
    // jön közelebb. Lassan, és köztük széles a sáv, hogy ne ingadozzon.
    int full=gfx_fullness(), least=SHORTEST+(rich<0?rich*FX(0.5):0); // Végső tartalék: -POOR-nál öt mezővel közelebb a köd
    static int rest; // Csíkozás után ennyi képig nem részletesedik újra
    if(gfx_torn()) { rest=300; if(rich>0) rich--; }
    else if(rest) rest--;
    if(full>93 || spilled || load_ease()>4)
    {
        // Ami nem fér el, az eltűnne: kapu után a zsúfolt helyen sietni kell.
        bool over=full>=99;
        if(rich>0) rich--;
        else if(over && gfx_sight<=least+FX(0.2) && rich>-POOR) rich--;
        if((rich<=0 || over) && gfx_sight>least) gfx_sight-=over && gfx_sight>least+FX(0.5)?FX(0.5):FX(0.15);
    }
    else if(full<84 && !load_ease())
    {
        if(rich<0) rich+=now%16==0;
        else if(gfx_sight<GFX_FAR) gfx_sight+=FX(0.05);
        else if(full<76 && !rest && now%6==0) rich+=rich<RICH;
    }
    spilled=false;
    view_far=gfx_sight;
    view_drop=inside?0:camera->y-world_rough(camera->x,camera->z)-FX(3); // Gyalog nulla
    if(view_drop<0) view_drop=0;
    view_wide=view_drop/3;
    // A kép alja kb. 47 fokkal néz lefelé. A magas tárgyak miatt pár mezőt ráhagy.
    view_near=view_drop>FX(7)?(view_drop-FX(5))*7/8:0;
    gfx_set_drop(view_drop);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(2) | POLY_FOG);
    refresh=12-load_ease()/4;
    find_seen();
    for(int i=0;i<seen_count;i++) ground_chunk(seen[i].chunk,seen[i].sketch);

    glPolyFmt(SOLID);
    for(int i=0;i<seen_count;i++) prop_chunk(seen[i].chunk,seen[i].sketch);
    if(!inside)
    {
        bridge_draw();
        for(int i=0;i<SKY_COUNT;i++)
        {
            SkyIsle p=sky_isles[i];
            if(!in_view(view,p.x*FX_ONE,p.z*FX_ONE,FX(5))) continue;
            glPushMatrix();
            gfx_translate(p.x*FX_ONE,p.y*FX_ONE,p.z*FX_ONE);
            gfx_box(&(Box){0,-64,0,48,64,48,64,TILE_ROCK,TILE_ROCK,TILE_GRASS},WHITE);
            plain_box(0,-114,0,12,50,12,128,TILE_ORE,RGB15(14,24,31));
            // Nyitott pavilon, szabad leszállóhely középen.
            for(int j=0;j<4;j++)
                plain_box(j&1?55:-55,0,j&2?-35:-81,6,86,6,26,TILE_WALL,WHITE);
            plain_box(0,86,-58,69,46,36,4,TILE_ROOF,i==1?RGB15(31,18,6):RGB15(10,18,31));
            glPopMatrix(1);
        }
        return;
    }
    draw_walls(camera,in_hall(at_z));
}

// Hol vár a rév hajója: a kapujához legközelebbi nyílt vízen. Ha nincs víz a közelben,
// akkor léghajó lebeg a kapu fölött.
#define BERTHS 16
#define QUAY   10
typedef enum { UNSEEN_BERTH, AFLOAT, ALOFT } Berth;
static Berth berth(const Passage *g,int i,int32_t *x,int32_t *z)
{
    static int16_t at[BERTHS][2];
    static uint8_t known[BERTHS];
    for(int r=2;r<QUAY && !known[i];r++)
        for(int k=0;k<8*r && !known[i];k++)
        {
            int side=k/(2*r),along=k%(2*r)-r,a=g->x+(side==0?along:side==1?r:side==2?-along:-r),b=g->z+(side==0?-r:side==1?along:side==2?r:-along);
            if(!world_chunk(a>>3,b>>3)) return UNSEEN_BERTH;
            bool open=true;
            for(int j=0;j<9;j++) open&=world_ground(a+j%3*2-2,b+j/3-1)==GROUND_WATER;
            if(!open) continue;
            at[i][0]=a;
            at[i][1]=b;
            known[i]=AFLOAT;
        }
    if(!known[i])
    {
        at[i][0]=g->x;
        at[i][1]=g->z;
        known[i]=ALOFT;
    }
    *x=at[i][0]*FX_ONE+FX(0.5);
    *z=at[i][1]*FX_ONE+FX(0.5);
    return known[i];
}

static void balloon(rgb stripe)
{
    // A kötelek a négy sarkon, fölöttük a foltos léggömb
    for(int k=0;k<4;k++)
        gfx_box(&(Box){k&1?13:-13,7,k&2?6:-6,1,24,1,8,TILE_LOG,TILE_LOG,TILE_LOG},WHITE);
    static const uint8_t rings[5][3]={{26,30,6},{38,36,8},{46,44,14},{38,58,7},{24,65,4}};
    for(int k=0;k<5;k++)
        gfx_box(&(Box){0,rings[k][1],0,rings[k][0],rings[k][2],rings[k][0]*3/4,16,TILE_CANVAS,TILE_CANVAS,TILE_CANVAS},k&1?WHITE:stripe);
    gfx_box(&(Box){0,-48,8,5,44,1,8,TILE_PLANKS,TILE_PLANKS,TILE_PLANKS},WHITE); // Hágcsó
}

void world_draw_water(const Camera *camera, int frame)
{
    glPolyFmt(SOLID);
    for(int i=0,ship=-1;i<gate_count && !inside;i++)
    {
        if(gates[i].kind!=PASS_FERRY || ++ship>=BERTHS) continue;
        int32_t x=gates[i].x*FX_ONE,z=gates[i].z*FX_ONE;
        if(fx_beyond(x-gfx_origin[0],z-gfx_origin[2],gfx_sight+FX(14))) continue;
        Berth kind=berth(&gates[i],ship,&x,&z);
        if(!kind) continue;
        rgb sail=i%2?RGB15(15,27,31):RGB15(31,20,8);
        glPushMatrix();
        gfx_translate(x,(kind==AFLOAT?WATER_Y:world_height(x,z)+FX(3.2))+sinLerp(frame*163)/18,z);
        gfx_box(&(Box){0,-5,0,38,12,16,39,TILE_LOG,TILE_PLANKS,TILE_PLANKS},WHITE);
        if(kind==AFLOAT)
        {
            gfx_box(&(Box){0,6,0,2,57,2,32,TILE_LOG,TILE_LOG,TILE_LOG},WHITE);
            gfx_box(&(Box){0,16,0,23,41,2,5,TILE_CANVAS,TILE_CANVAS,TILE_CANVAS},sail);
        }
        else balloon(sail);
        glPopMatrix(1);
    }
    water_shift = (frame / 8) & 7;
    glPolyFmt(POLY_ALPHA(22) | POLY_CULL_NONE | POLY_ID(10) | POLY_FOG);
    view = camera;
    gfx_color(WHITE, 31);
    for(int i=0;i<seen_count;i++) water_chunk(seen[i].chunk);
}
