#define GFX_LISTS
#include "craft_draw.h"

#include "baked.h"

#include "net_party.h"
#include "craft_work.h"
#include "effects.h"
#include "gfx.h"
#include "ground.h"
#include "world.h"

#define LIVE  FX(9)  // Eddig mozog és csillog, messzebb egy kész lista
#define PLAIN FX(22) // Innen az apró részei kimaradnak

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void lit(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_glow(true);
    part(x, y, z, w, h, d, top, tile, color);
    gfx_glow(false);
}

static bool begin(int cell_x, int cell_z, int32_t from_x, int32_t from_z, int16_t yaw)
{
    int32_t x = cell_x * FX_ONE + FX_ONE / 2, z = cell_z * FX_ONE + FX_ONE / 2;
    if (fx_beyond(x - from_x, z - from_z, gfx_sight)
        || (indoor(cell_z) && area_at(cell_x, cell_z).x != area_at(from_x >> 12, from_z >> 12).x)
        || !gfx_visible(x, z, FX(2)))
        return false;
    glPushMatrix();
    gfx_translate(x, world_height(x, z), z);
    glRotateYi(yaw);
    return true;
}

// Szintenként más szín: zöld, liget, hamu, fagy.
static const rgb ore_color[TIERS] = { RGB15(30, 17, 7), RGB15(21, 23, 27), RGB15(31, 11, 3), RGB15(11, 24, 31) };
static const rgb herb_color[TIERS] = { RGB15(18, 30, 8), RGB15(23, 11, 27), RGB15(31, 13, 5), RGB15(16, 28, 31) };
static const rgb gem_color[TIERS] = { RGB15(28, 28, 31), RGB15(8, 27, 12), RGB15(31, 9, 6), RGB15(10, 21, 31) };
static const rgb food_color[TIERS] = { RGB15(30, 8, 8), RGB15(29, 25, 17), RGB15(31, 6, 3), RGB15(14, 24, 31) };
static const rgb rune_color[TIERS] = { RGB15(22, 22, 26), RGB15(12, 30, 14), RGB15(31, 17, 5), RGB15(24, 13, 31) };
static const rgb fiber_color[TIERS] = { RGB15(30, 28, 20), RGB15(25, 27, 31), RGB15(31, 18, 10), RGB15(20, 28, 31) };

static void draw_node(const Node *n, bool taken, int frame)
{
    rgb stone = RGB15(20, 19, 19), leaf = RGB15(9, 20, 7);
    int t = n->tier;
    if (n->group == GROUP_CHEST)
    {
        static const rgb metal[TIERS] = { RGB15(22, 22, 25), RGB15(28, 23, 8), RGB15(31, 17, 5), RGB15(12, 27, 31) };
        gfx_box(&(Box){ 0, -2, 0, 15, 13, 10, 32, TILE_PLANKS, TILE_LOG, TILE_LOG }, RGB15(28, 20, 13));
        for (int k = -1; k <= 1; k += 2)
            part(k * 10, -2, 0, 2, 14, 11, 32, TILE_PLATE, metal[t]);
        glPushMatrix();
        glTranslatef32(0, 11 * UNIT, -10 * UNIT);
        glRotateXi(taken ? -3600 : 0);
        gfx_box(&(Box){ 0, 0, 10, 16, 7, 11, 24, TILE_PLANKS, TILE_LOG, TILE_LOG }, RGB15(31, 22, 13));
        part(0, -4, 21, 3, 6, 1, 32, TILE_PLATE, metal[t]);
        glPopMatrix(1);
        if (!taken) // Résnyire kiszűrődik belőle a fény
            lit(0, 10, 0, 15, 1 + (frame >> 4 & 1), 11, 32, TILE_PLAIN, RGB15(31, 27, 9));
        return;
    }
    if (taken) // Csak a csonkja maradt
    {
        part(0, -1, 0, 8, 4, 8, 20, TILE_ROCK, RGB15(14, 13, 12));
        return;
    }
    switch (n->group)
    {
        case GROUP_ORE:
            part(0, -2, 0, 14, 17, 12, 18, TILE_ROCK, stone);
            lit(6, 6, 8, 4, 7, 4, 14, TILE_GEM, ore_color[t]);
            lit(-7, 3, 7, 5, 6, 4, 14, TILE_GEM, ore_color[t]);
            lit(1, 13, 0, 5, 6, 5, 8, TILE_GEM, ore_color[t]);
            break;
        case GROUP_HERB:
            for (int k = -1; k <= 1; k++)
            {
                part(k * 7, -1, k * k * 5 - 2, 1, 15 - k * k * 4, 1, 28, TILE_LEAVES, leaf);
                lit(k * 7, 13 - k * k * 4, k * k * 5 - 2, 5, 6, 5, 10, TILE_CAP, herb_color[t]);
            }
            part(0, 0, 0, 10, 4, 8, 14, TILE_LEAVES, leaf);
            break;
        case GROUP_GEM:
            lit(0, -3, 0, 6, 27, 6, 4, TILE_GEM, gem_color[t]);
            lit(8, -3, 3, 4, 16, 4, 4, TILE_GEM, gem_color[t]);
            lit(-7, -3, 4, 4, 13, 4, 4, TILE_GEM, gem_color[t]);
            break;
        case GROUP_FOOD:
            for (int k = 0; k < 3; k++)
            {
                int x = k * 9 - 9, h = 7 + (k & 1) * 6;
                part(x, -1, k * 3 - 3, 2, h, 2, 28, TILE_STEM, WHITE);
                part(x, h - 1, k * 3 - 3, 6, 6, 6, 12, TILE_CAP, food_color[t]);
            }
            break;
        case GROUP_RUNE:
            part(0, -2, 0, 9, 32, 4, 22, TILE_ROCK, stone);
            lit(0, 6, 4, 2, 18, 1, 30, TILE_PLAIN, rune_color[t]);
            lit(3, 16, 4, 4, 3, 1, 30, TILE_PLAIN, rune_color[t]);
            lit(0, 34 + sinLerp(frame * 260 & 32767) / 1600, 0, 3, 6, 3, 2, TILE_GEM, rune_color[t]);
            break;
        case GROUP_FIBER:
            part(0, -1, 0, 11, 13, 10, 20, TILE_LEAVES, leaf);
            for (int k = 0; k < 4; k++)
                part((k & 1) * 14 - 7, 8 + k, (k >> 1) * 12 - 6, 4, 6, 4, 20, TILE_SNOW, fiber_color[t]);
            break;
        default: // Kövek közé rejtett könyv
            part(-9, -2, -3, 8, 12, 8, 18, TILE_ROCK, stone);
            part(9, -2, 0, 7, 9, 7, 18, TILE_ROCK, stone);
            glRotateYi(1800);
            part(0, 1, 4, 6, 3, 8, 32, TILE_LEATHER, RGB15(20, 8, 7));
            part(0, 4, 4, 5, 1, 7, 32, TILE_PLAIN, RGB15(30, 28, 21));
            break;
    }
}

static void draw_station(int prof, int frame)
{
    rgb wood = WHITE;
    int glow = sinLerp(frame * 500 & 32767) / 1400;
    switch (prof)
    {
        case PROF_SMITH:
            part(-4, 0, 0, 8, 10, 7, 26, TILE_LOG, wood);
            part(-4, 10, 0, 13, 8, 6, 34, TILE_PLATE, RGB15(17, 17, 20));
            part(16, 0, -6, 10, 22, 10, 26, TILE_ROCK, RGB15(23, 20, 19));
            lit(16, 17, -6, 6, 7, 6, 20, TILE_PLAIN, RGB15(31, 12 + glow, 3));
            break;
        case PROF_ALCHEMIST:
            part(0, 0, 0, 13, 15, 13, 34, TILE_PLATE, RGB15(12, 13, 15));
            lit(0, 14, 0, 11, 2, 11, 32, TILE_WATER, RGB15(12, 31, 10));
            lit(4, 16 + glow, 3, 2, 3, 2, 16, TILE_PLAIN, RGB15(20, 31, 16));
            part(20, 0, -4, 6, 17, 5, 32, TILE_PLANKS, wood);
            lit(20, 17, -4, 3, 7, 3, 12, TILE_GEM, RGB15(31, 8, 14));
            break;
        case PROF_TAILOR:
            part(-13, 0, 0, 2, 34, 3, 32, TILE_LOG, wood);
            part(13, 0, 0, 2, 34, 3, 32, TILE_LOG, wood);
            part(0, 31, 0, 15, 3, 3, 32, TILE_LOG, wood);
            part(0, 6, 0, 11, 24, 1, 32, TILE_CLOTH, RGB15(26, 9, 14));
            part(0, 2, 8, 9, 7, 5, 28, TILE_PLANKS, wood);
            break;
        case PROF_RUNECARVER:
            part(0, 0, 0, 16, 13, 10, 32, TILE_ROCK, RGB15(20, 19, 23));
            lit(0, 13, 0, 7, 1, 6, 32, TILE_PLAIN, RGB15(22 + glow, 12, 31));
            part(-11, 13, -3, 3, 13, 2, 22, TILE_ROCK, RGB15(24, 23, 27));
            lit(11, 16 + glow, -2, 3, 7, 3, 3, TILE_GEM, RGB15(24, 13, 31));
            break;
        case PROF_JEWELER:
            gfx_box(&(Box){ 0, 0, 0, 15, 15, 9, 33, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, RGB15(27, 21, 19));
            lit(-6, 15, 1, 3, 5, 3, 6, TILE_GEM, RGB15(31, 8, 10));
            lit(1, 15, 3, 3, 4, 3, 6, TILE_GEM, RGB15(9, 22, 31));
            part(10, 15, -3, 1, 13, 1, 32, TILE_LOG, wood);
            lit(10, 26, -3, 3, 5, 3, 16, TILE_PLAIN, RGB15(31, 26, 11));
            break;
        case PROF_COOK:
            lit(0, 0, 0, 7, 9 + glow, 7, 4, TILE_FLAME, RGB15(31, 20, 5));
            part(-14, 0, 0, 2, 26, 2, 32, TILE_LOG, wood);
            part(14, 0, 0, 2, 26, 2, 32, TILE_LOG, wood);
            part(0, 24, 0, 16, 2, 1, 32, TILE_LOG, wood);
            part(0, 11, 0, 9, 10, 9, 36, TILE_PLATE, RGB15(12, 12, 14));
            break;
        case PROF_TINKER:
            gfx_box(&(Box){ 0, 0, 0, 16, 14, 9, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, wood);
            glPushMatrix();
            glTranslatef32(-5 * UNIT, 20 * UNIT, 0);
            glRotateZi(frame * 150 & 32767);
            part(0, -7, 0, 7, 14, 1, 32, TILE_PLATE, RGB15(29, 21, 8));
            glPopMatrix(1);
            part(9, 14, 1, 4, 8, 4, 30, TILE_PLATE, RGB15(20, 8, 7));
            break;
        default: // Vándorműhely: szekér mindenféle szerszámmal
            gfx_box(&(Box){ 0, 7, 0, 19, 11, 11, 34, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, wood);
            part(-13, 0, 11, 5, 11, 1, 30, TILE_LOG, wood);
            part(13, 0, 11, 5, 11, 1, 30, TILE_LOG, wood);
            part(0, 34, 0, 21, 9, 14, 6, TILE_CANVAS, RGB15(28, 20, 8));
            part(-17, 18, 0, 1, 17, 1, 32, TILE_LOG, wood);
            part(17, 18, 0, 1, 17, 1, 32, TILE_LOG, wood);
            lit(5, 18, 2, 3, 6, 3, 8, TILE_GEM, RGB15(24, 13, 31));
            part(-6, 18, 1, 6, 5, 4, 34, TILE_PLATE, RGB15(18, 18, 21));
            break;
    }
}

static void draw_gadget(const CraftSeat *seat, int32_t from_x, int32_t from_z, int frame)
{
    int32_t x = seat->gadget_x * 256, z = seat->gadget_y * 256;
    if (!seat->gadget || fx_beyond(x - from_x, z - from_z, gfx_sight) || !gfx_visible(x, z, FX(2)))
        return;
    int32_t y = world_height(x, z);
    glPushMatrix();
    gfx_translate(x, y, z);
    switch (seat->gadget)
    {
        case G_TRAP:
            part(0, 0, 0, 10, 2, 10, 30, TILE_PLATE, RGB15(17, 17, 19));
            for (int k = -1; k <= 1; k++)
            {
                part(k * 6, 1, 9, 2, 7, 1, 2, TILE_BLADE, WHITE);
                part(k * 6, 1, -9, 2, 7, 1, 2, TILE_BLADE, WHITE);
            }
            break;
        case G_STOVE:
            part(0, 0, 0, 9, 13, 9, 30, TILE_PLATE, RGB15(18, 11, 9));
            lit(0, 4, 8, 5, 5, 2, 30, TILE_PLAIN, RGB15(31, 17, 4));
            part(4, 13, -4, 2, 11, 2, 32, TILE_PLATE, RGB15(13, 13, 14));
            if (frame % 12 == 0)
                effects_rise(x, y + FX(0.4), z, FX(1.6), 2, RGB15(17, 31, 16));
            break;
        default:
        {
            bool big = seat->gadget == G_TURRET2;
            glRotateYi(frame * 90 & 32767);
            for (int k = -1; k <= 1; k += 2)
                part(k * 7, 0, 0, 1, 13, 6, 10, TILE_LOG, WHITE);
            part(0, 12, 0, 8, 8, 8, 26, TILE_PLATE, big ? RGB15(30, 22, 8) : RGB15(20, 21, 25));
            for (int k = 0; k < 1 + big; k++)
                part(big ? k * 8 - 4 : 0, 14, 13, 2, 4, 7, 32, TILE_PLATE, RGB15(11, 11, 13));
            lit(0, 20, 0, 2, 3, 2, 16, TILE_GEM, frame & 16 ? RGB15(31, 6, 5) : RGB15(14, 4, 4));
            break;
        }
    }
    glPopMatrix(1);
}

// Messziről minden egyforma tárgynak közös a listája. Hamis, ha élőben kell rajzolni.
static bool from_list(GfxList looks[2], int32_t x, int32_t z, int32_t from_x, int32_t from_z, bool *record)
{
    int32_t away = fx_length(x - from_x, z - from_z);
    *record = false;
    if (away < LIVE || !list_works())
        return false;
    GfxList *list = &looks[away > PLAIN];
    if (!list_ready(list) || list->light != gfx_light())
    {
        *record = true;
        gfx_smallest(away > PLAIN ? 3 : 0);
        list_begin();
        return false;
    }
    list_draw(list);
    return true;
}

static void finish(GfxList looks[2], int32_t x, int32_t z, int32_t from_x, int32_t from_z)
{
    GfxList *list = &looks[fx_length(x - from_x, z - from_z) > PLAIN];
    gfx_detail_all();
    if (list_end(list))
        list_draw(list);
}

void craft_draw_world(int32_t x, int32_t z, const CraftView *view, int frame)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG);
    for (int k = 0; k < station_count; k++)
        if (begin(stations[k].x, stations[k].z, x, z, 0))
        {
            static GfxList looks[PROF_COUNT + 1][2];
            GfxList *look = looks[stations[k].prof % (PROF_COUNT + 1)];
            int32_t sx = stations[k].x * FX_ONE + FX_ONE / 2, sz = stations[k].z * FX_ONE + FX_ONE / 2;
            bool record;
            if (!from_list(look, sx, sz, x, z, &record))
                draw_station(stations[k].prof, frame);
            if (record)
                finish(look, sx, sz, x, z);
            glPopMatrix(1);
        }
    const Node *nodes = baked_nodes();
    BAKED_NEAR(k, baked()->node_first, x >> 12, z >> 12, (gfx_sight >> 12) + 1)
    {
        const Node *n = &nodes[k];
        if (!begin(n->x, n->z, x, z, k * 5000 & 32767))
            continue;
        bool taken = craft_node_taken(view, k);
        glScalef32(FX(1.35), FX(1.35), FX(1.35));
        static GfxList looks[GROUP_CHEST + 1][TIERS][2][2];
        GfxList *look = looks[n->group & 15][n->tier & 3][taken];
        int32_t nx = n->x * FX_ONE + FX_ONE / 2, nz = n->z * FX_ONE + FX_ONE / 2;
        bool record;
        if (!from_list(look, nx, nz, x, z, &record))
            draw_node(n, taken, frame);
        if (record)
            finish(look, nx, nz, x, z);
        glPopMatrix(1);
        // Csillan egyet, hogy messziről is feltűnjön.
        if (!taken && (frame + k * 17) % 90 == 0 && !fx_beyond(nx - x, nz - z, FX(16)))
        {
            effects_rise(nx, world_height(nx, nz) + FX(0.5), nz, FX(0.3), 2, RGB15(31, 30, 18));
        }
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        draw_gadget(&view->seats[i], x, z, frame);
}

// Lapos test, felfelé néző lábakkal: messziről is látszik, hogy ebből még jöhet valami.
void craft_draw_corpses(int32_t from_x, int32_t from_z, const Corpse corpses[CORPSE_MAX], int frame)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG);
    for (int i = 0; i < CORPSE_MAX; i++)
    {
        const Corpse *c = &corpses[i];
        int32_t x = c->x * 256, z = c->y * 256;
        if (!c->kind || fx_beyond(x - from_x, z - from_z, gfx_sight) || !gfx_visible(x, z, FX(2)))
            continue;
        const CraftSeat *mine = &net_party()->craft.seats[net_local_slot()];
        if (mine->body && mine->body_x == c->x && mine->body_y == c->y)
            continue; // Ezt a quest_work rajzolja, teljes alakban
        bool stone = c->kind == MOB_LAVA_GIANT || c->kind == MOB_WARDEN_ICE || c->kind == MOB_STUB;
        int32_t y = world_height(x, z);
        glPushMatrix();
        gfx_translate(x, y, z);
        glRotateYi(c->serial * 5000 & 32767);
        part(0, 0, 0, 13, 5, 8, 22, stone ? TILE_ROCK : TILE_LEATHER, stone ? RGB15(15, 14, 15) : RGB15(15, 11, 9));
        for (int k = 0; k < 4; k++)
            part((k & 1) * 14 - 7, 4, (k >> 1) * 8 - 4, 2, 6, 2, 24, TILE_PLAIN, RGB15(22, 19, 14));
        glPopMatrix(1);
        if ((frame + i * 11) % 40 == 0)
            effects_rise(x, y + FX(0.4), z, FX(0.3), 2, RGB15(31, 28, 14));
    }
}

// --- A koboldon --------------------------------------------------------------

static const rgb badge[PROF_COUNT] = { 0, RGB15(10, 27, 9), RGB15(29, 13, 5), RGB15(26, 8, 20), RGB15(19, 10, 31),
                                       RGB15(8, 24, 31), RGB15(31, 27, 21), RGB15(30, 22, 6) };

static void tool(int prof)
{
    rgb steel = RGB15(24, 25, 28);
    switch (prof)
    {
        case PROF_ALCHEMIST: // Merőkanál
            part(0, 0, 0, 1, 15, 1, 32, TILE_LOG, WHITE);
            part(0, 14, 0, 4, 4, 4, 36, TILE_PLATE, badge[prof]);
            break;
        case PROF_TAILOR: // Tű
            part(0, 0, 0, 1, 18, 1, 6, TILE_BLADE, steel);
            part(0, -2, 0, 2, 4, 2, 32, TILE_CLOTH, badge[prof]);
            break;
        case PROF_RUNECARVER: // Véső
            part(0, 0, 0, 2, 7, 2, 32, TILE_LOG, WHITE);
            part(0, 7, 0, 2, 9, 1, 12, TILE_BLADE, badge[prof]);
            break;
        case PROF_JEWELER: // Nagyító
            part(0, 0, 0, 1, 9, 1, 32, TILE_LOG, WHITE);
            part(0, 9, 0, 5, 9, 1, 30, TILE_GEM, badge[prof]);
            break;
        case PROF_COOK: // Fakanál
            part(0, 0, 0, 1, 14, 1, 32, TILE_LOG, WHITE);
            part(0, 13, 0, 3, 6, 2, 22, TILE_LOG, RGB15(31, 25, 17));
            break;
        case PROF_TINKER: // Csavarkulcs
            part(0, 0, 0, 1, 13, 1, 32, TILE_PLATE, steel);
            part(-3, 12, 0, 1, 6, 1, 28, TILE_PLATE, badge[prof]);
            part(3, 12, 0, 1, 6, 1, 28, TILE_PLATE, badge[prof]);
            break;
        default: // Kalapács. Akinek nincs mestersége, az is ezzel gyűjt.
            part(0, 0, 0, 1, 13, 1, 32, TILE_LOG, WHITE);
            part(0, 11, 0, 6, 5, 3, 32, TILE_PLATE, steel);
            break;
    }
}

void craft_draw_worker(const Hero *h, int craft, int work, int frame)
{
    int prof = badge_prof(craft), rank = badge_rank(craft);
    if (prof >= PROF_COUNT || h->pose.roll || h->pose.swimming || h->pose.fallen || (!prof && !work))
        return;
    bool singing = work == WORK_SING || work == WORK_SING_BAD;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
    glPushMatrix();
    gfx_translate(h->x, h->y, h->z);
    glRotateYi(h->yaw);
    if (h->trip == G_GIANT)
        glScalef32(FX(1.5), FX(1.5), FX(1.5));
    if (prof)
    {
        part(6, 4, 3, 2, 5, 2, 28, TILE_LEATHER, badge[prof]); // Övtáska
        if (rank >= 1) // Kötény
            part(0, 2, 4, 5, 9, 1, 26, TILE_CLOTH, badge[prof]);
    }
    if (rank >= 2 && !work) // A mester szerszáma a hátán, a nagymesteré lebeg mellette
    {
        glPushMatrix();
        if (rank == 2)
        {
            glTranslatef32(4 * UNIT, 6 * UNIT, -8 * UNIT);
            glRotateZi(4500);
        }
        else
        {
            glTranslatef32(-15 * UNIT, 20 * UNIT + sinLerp(frame * 220 & 32767) / 24, -3 * UNIT);
            glRotateYi(frame * 200 & 32767);
            gfx_glow(true);
        }
        tool(prof);
        gfx_glow(false);
        glPopMatrix(1);
    }
    if (singing) // Felszálló hangjegyek, rontásnál pirosak
        for (int k = 0; k < 3; k++)
        {
            int up = (frame + k * 16) % 48, side = sinLerp((frame * 500 + k * 11000) & 32767) * 3 / FX_ONE;
            rgb color = work == WORK_SING_BAD ? RGB15(31, 6, 6) : k & 1 ? RGB15(31, 26, 8) : RGB15(14, 28, 31);
            lit(side + 7, 24 + up / 2, 2, 3, 2, 2, 32, TILE_SNOW, color);
            lit(side + 8, 26 + up / 2, 2, 1, 5, 1, 32, TILE_SNOW, color);
        }
    else if (work && work < WORK_SING)
    {
        int beat = frame * 900 & 32767, swing = sinLerp(beat);
        glPushMatrix();
        glTranslatef32(-6 * UNIT, 11 * UNIT, 9 * UNIT);
        glRotateXi(4000 + swing);
        tool(prof);
        glPopMatrix(1);
        if (frame % 36 == 18)
            effects_burst(h->x + sinLerp(h->yaw) * 3 / 4, h->y + FX(0.4), h->z + cosLerp(h->yaw) * 3 / 4,
                          prof ? badge[prof] : RGB15(31, 26, 8));
    }
    glPopMatrix(1);
}

void craft_draw_trip(const Hero *h, int frame)
{
    static const rgb rainbow[6] = { RGB15(31, 6, 6), RGB15(31, 18, 4), RGB15(31, 30, 6), RGB15(8, 29, 9),
                                    RGB15(8, 18, 31), RGB15(22, 8, 31) };
    if (h->trip == G_RAINBOW && h->pose.moving > 8 && frame % 2 == 0)
        for (int k = 0; k < 6; k += 2)
        {
            int band = (k + (frame >> 1 & 1)) % 6;
            effects_trail(h->x - sinLerp(h->yaw) / 3, h->y + FX(0.15) + band * 330, h->z - cosLerp(h->yaw) / 3,
                          rainbow[5 - band], 420);
        }
    else if (h->trip == G_FLOAT && frame % 10 == 0)
        effects_cloud(h->x, h->y, h->z, FX(0.25), 1, RGB15(20, 27, 31));
    else if ((h->trip == G_WOBBLE || h->trip == G_PALINKA) && frame % 24 == 0)
        effects_rise(h->x, h->y + FX(1.2), h->z, FX(0.3), 1, RGB15(24, 31, 12));
}

void craft_draw_gather(int frame)
{
    if (craft_gather.node < 0 || !craft_gather.length)
        return;
    int32_t x = craft_gather.x, z = craft_gather.z;
    int from, to;
    gather_window(&from, &to);
    // A gyűrű 2 mezőről szűkül, a zöld sávban kell megállítani.
    int32_t outer = FX(2) - FX(1.6) * from / 1000, inner = FX(2) - FX(1.6) * to / 1000;
    int32_t ring = FX(2) - FX(1.6) * craft_gather.frame / craft_gather.length;
    bool now = gather_now();
    gfx_glow(true);
    glPolyFmt(POLY_ALPHA(18) | POLY_CULL_NONE | POLY_ID(61) | POLY_FOG);
    ground_ring(x, z, inner, outer, 260, now ? RGB15(18, 31, 12) : RGB15(9, 24, 8));
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(8) | POLY_FOG);
    ground_ring(x, z, ring - FX(0.06), ring + FX(0.06), 340, now && frame & 2 ? WHITE : RGB15(31, 25, 7));
    gfx_glow(false);
}
