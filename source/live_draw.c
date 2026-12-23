#include "live_draw.h"

#include "effects.h"
#include "floor_draw.h"
#include "regions.h"
#include "sfx.h"
#include "world.h"

#define DANGER RGB15(31, 6, 3)
#define SAFE   RGB15(6, 28, 14)
#define GOLD   RGB15(31, 25, 7)

static int left; // A trükk hátralévő ideje, két csomag között is fogy
static uint8_t trick;
static uint8_t zone_age[ZONES], zone_kind[ZONES];
static int16_t zone_x[ZONES];

static const rgb zone_colors[] = {
    [ZONE_FIRE] = RGB15(31, 13, 3), [ZONE_ICE] = RGB15(15, 26, 31), [ZONE_BOOM] = RGB15(31, 20, 5),
    [ZONE_BOLT] = RGB15(31, 30, 16), [ZONE_VENOM] = RGB15(12, 28, 6), [ZONE_SHOCK] = RGB15(24, 20, 14),
    [ZONE_SOUL] = RGB15(22, 14, 31), [ZONE_FUSE] = DANGER,
};

void live_update(const HostPacket *v)
{
    const TrickView *t = &v->live.trick;
    int off = left - t->left;
    if (t->kind != trick || off > 12 || off < -12)
        left = t->left;
    else if (left)
        left--;
    trick = t->kind;

    for (int k = 0; k < ZONES; k++)
    {
        const Zone *z = &v->live.zones[k];
        if (z->kind != zone_kind[k] || z->x != zone_x[k])
        {
            zone_age[k] = 0;
            zone_kind[k] = z->kind;
            zone_x[k] = z->x;
            if (z->kind > ZONE_ICE && z->kind != ZONE_FUSE)
            {
                int32_t x = z->x * 256, y = z->y * 256;
                if (gfx_visible(x, y, FX(3)))
                    effects_burst(x, world_height(x, y) + FX(0.5), y, zone_colors[z->kind]);
                sfx_play(z->kind == ZONE_BOLT ? SFX_ZAP : z->kind == ZONE_SOUL ? SFX_BLESS : SFX_BOOM,
                         fx_length(x - gfx_origin[0], y - gfx_origin[2]));
            }
        }
        else if (zone_age[k] < 255)
            zone_age[k]++;
    }
}

static void draw_zone(const Zone *z, int age, int frame)
{
    int32_t x = z->x * 256, y = z->y * 256, h = world_height(x, y);
    if (z->kind >= sizeof(zone_colors) / sizeof(zone_colors[0]) || !gfx_visible(x, y, FX(4)))
        return;
    rgb color = zone_colors[z->kind];
    glPushMatrix();
    gfx_translate(x, h, y);
    if (z->kind <= ZONE_ICE)
    {
        glPolyFmt(FLOOR_FLAT(z->left < 8 ? 4 + z->left : 13, 47));
        floor_ring(0, 0, 0, z->radius, 60, color);
    }
    else if (z->kind == ZONE_FUSE)
    {
        glPolyFmt(FLOOR_FLAT(z->left < 5 && frame & 4 ? 26 : 14, 47));
        floor_ring(0, 0, 0, z->radius, 60, color);
    }
    else if (age < 24)
    {
        // Kifutó gyűrű.
        int r = z->radius * (age + 6) / 30;
        glPolyFmt(FLOOR_FLAT(26 - age, 47));
        floor_ring(0, 0, r > 6 ? r - 6 : 0, r, 70, color);
        if (z->kind == ZONE_BOLT && age < 12)
            floor_pillar(0, 0, 0, 2, TILE_PLAIN, WHITE);
    }
    glPopMatrix(1);
    if (z->kind == ZONE_FIRE && frame % 5 == 0)
        effects_fire(x, h, y, z->radius * 200, 1);
}

// A Kering a gazdája körül röpködő pengéje.
static void draw_blade(const Hero *hero, int frame)
{
    for (int k = 0; k < 3; k++)
    {
        int turn = (frame * 420 + k * 10923) & 32767;
        glPushMatrix();
        gfx_translate(hero->x + fx_mul(sinLerp(turn), FX(1.7)), hero->y + FX(0.6),
                      hero->z + fx_mul(cosLerp(turn), FX(1.7)));
        glRotateYi(turn);
        gfx_box(&(Box){ 0, 0, 0, 9, 1, 3, 4, TILE_BLADE, TILE_BLADE, TILE_BLADE }, WHITE);
        glPopMatrix(1);
    }
}

void live_draw(const HostPacket *v, const Hero heroes[], int frame)
{
    gfx_glow(true);
    for (int k = 0; k < ZONES; k++)
        if (v->live.zones[k].kind)
            draw_zone(&v->live.zones[k], zone_age[k], frame);
    glPolyFmt(FLOOR_SOLID);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (v->players[i].id && v->rewards[i].hp && item_power(&v->players[i].hand) == POWER_BLADE
            && gfx_visible(heroes[i].x, heroes[i].z, FX(3)))
            draw_blade(&heroes[i], frame);
    gfx_glow(false);
}

static void egg(int x, int z, int wobble)
{
    glPushMatrix();
    glTranslatef32(x * FLOOR_STEP, 0, z * FLOOR_STEP);
    gfx_box(&(Box){ wobble, 0, 0, 9, 14, 9, 26, TILE_CAP, TILE_CAP, TILE_CAP }, RGB15(29, 17, 30));
    gfx_box(&(Box){ wobble, 14, 0, 7, 7, 7, 10, TILE_CAP, TILE_CAP, TILE_CAP }, RGB15(31, 24, 31));
    glPopMatrix(1);
}

static void goose_run(int x, int z, int frame)
{
    int hop = frame / 4 & 1;
    glPushMatrix();
    glTranslatef32(x * FLOOR_STEP, hop * 2 * UNIT, z * FLOOR_STEP);
    gfx_box(&(Box){ 0, 4, 0, 11, 11, 7, 24, TILE_SNOW, TILE_SNOW, TILE_SNOW }, WHITE);
    gfx_box(&(Box){ 10, 11, 0, 3, 13, 3, 26, TILE_SNOW, TILE_SNOW, TILE_SNOW }, WHITE);
    gfx_box(&(Box){ 15, 20, 0, 4, 3, 2, 20, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, RGB15(31, 16, 3));
    glPopMatrix(1);
}

void live_trick_draw(const HostPacket *v, int cx, int frame)
{
    const TrickView *t = &v->live.trick;
    const ArenaMob *boss = &v->mobs[0];
    int bx = boss->x - cx * 16, bz = boss->y - HALL_Z * 16, edge = 189, age = t->span - left;
    if (!t->kind || !left)
        return;
    int pulse = 14 + sinLerp(frame * 500 & 32767) * 6 / FX_ONE;
    switch (t->kind)
    {
        case TRICK_EGGS:
            for (int k = 0; k < TRICK_SPOTS; k++)
                if (!(t->taken & 1 << k))
                {
                    int x = t->spots[k][0] * 2, z = t->spots[k][1] * 2;
                    glPolyFmt(FLOOR_FLAT(pulse, 48));
                    floor_ring(x, z, EGG_R - 4, EGG_R, 60, DANGER);
                    glPolyFmt(FLOOR_SOLID);
                    egg(x, z, left < 120 ? (frame >> 1 & 1) * 2 - 1 : 0);
                }
            break;
        case TRICK_TOLL:
            for (int k = 0; k < 3; k++)
            {
                int x = t->spots[k][0] * 2, z = t->spots[k][1] * 2;
                bool paid = t->taken & 1 << k;
                glPolyFmt(FLOOR_FLAT(24, 48));
                floor_ring(x, z, 0, EGG_R, 60, paid ? SAFE : RGB15(15, 15, 18));
                glPolyFmt(FLOOR_SOLID);
                floor_pillar(x, z, paid ? 2 : pulse, 5, TILE_GEM, paid ? SAFE : GOLD);
            }
            break;
        case TRICK_BASIN:
        {
            int x = t->spots[t->turn & 3][0] * 2, z = t->spots[t->turn & 3][1] * 2;
            glPolyFmt(FLOOR_FLAT(26, 48));
            floor_ring(x, z, 0, EGG_R + 6, 60, RGB15(8, 20, 31));
            floor_ring(x, z, EGG_R + 4, EGG_R + 7, 90, WHITE);
            break;
        }
        case TRICK_POOLS:
            glPolyFmt(FLOOR_FLAT(age < 60 ? 8 : 24, 48));
            for (int k = 0; k < TRICK_SPOTS; k++)
            {
                bool twice = k && t->spots[k][0] == t->spots[0][0] && t->spots[k][1] == t->spots[0][1];
                if (!twice)
                    floor_ring(t->spots[k][0] * 2, t->spots[k][1] * 2, 0, age < 60 ? POOL_R * age / 60 : POOL_R,
                               60 + k * 6, age < 60 ? DANGER : RGB15(31, 16, 3));
            }
            break;
        case TRICK_HUSH:
            // A gyűrű összeér, amikor beáll a csend.
            glPolyFmt(FLOOR_FLAT(20, 48));
            if (age < HUSH_WARN)
                floor_ring(bx, bz, 180 - age * 3 / 2, 188 - age * 3 / 2, 60, RGB15(18, 27, 31));
            else
                floor_area(-edge, -edge, edge, edge, 60, RGB15(10, 18, 26));
            break;
        case TRICK_CURRENT:
        {
            int dx = t->spots[0][0], dz = t->spots[0][1];
            glPolyFmt(FLOOR_FLAT(pulse, 48));
            if (dx)
                floor_area(dx > 0 ? CURRENT_EDGE : -edge, -edge, dx > 0 ? edge : -CURRENT_EDGE, edge, 60, DANGER);
            else
                floor_area(-edge, dz > 0 ? CURRENT_EDGE : -edge, edge, dz > 0 ? edge : -CURRENT_EDGE, 60, DANGER);
            for (int k = 0; k < 8; k++)
            {
                int run = (frame * 2 + k * 47) % 380 - 190, side = k * 48 - 168;
                int x = dx ? run * dx : side, z = dx ? side : run * dz;
                floor_area(x - (dx ? 14 : 2), z - (dx ? 2 : 14), x + (dx ? 14 : 2), z + (dx ? 2 : 14), 80,
                           RGB15(12, 24, 31));
            }
            break;
        }
        case TRICK_BOMB:
            if (t->who < NET_MAX_PLAYERS)
            {
                int x = v->players[t->who].x - cx * 16, z = v->players[t->who].y - HALL_Z * 16;
                glPolyFmt(FLOOR_FLAT(left < 90 && frame & 4 ? 26 : 12, 48));
                floor_ring(x, z, 0, BOMB_R, 60, DANGER);
                glPolyFmt(FLOOR_SOLID);
                floor_pillar(x, z, 38, left < 90 && frame & 4 ? 8 : 6, TILE_LAVA, WHITE);
            }
            break;
        case TRICK_BEAM:
        {
            int x, z;
            trick_beam(t, left, &x, &z);
            glPolyFmt(FLOOR_FLAT(20, 48));
            floor_ring(x, z, 0, BEAM_R, 60, RGB15(24, 24, 31));
            glPolyFmt(FLOOR_FLAT(29, 49));
            floor_ring(x, z, BEAM_R - 3, BEAM_R, 90, WHITE);
            break;
        }
        case TRICK_GEESE:
            for (int k = 0; k < LANES; k++)
            {
                int z = k * LANE_W - LANES * LANE_W / 2, x = trick_goose(t, left);
                if (!(t->taken & 1 << k))
                    continue;
                glPolyFmt(FLOOR_FLAT(x == -999 ? pulse : 8, 48));
                floor_area(-edge, z + 2, edge, z + LANE_W - 2, 60, DANGER);
                glPolyFmt(FLOOR_SOLID);
                if (x > -190 && x < 190)
                    for (int g = 0; g < 3; g++)
                        goose_run(x - (g & 1) * 8, z + 14 + g * 22, frame + g * 3);
            }
            break;
        case TRICK_SHRINK:
        {
            int r = trick_shrink(t, left);
            glPolyFmt(FLOOR_FLAT(12, 48));
            floor_ring(0, 0, r, 240, 60, DANGER);
            glPolyFmt(FLOOR_FLAT(29, 49));
            floor_ring(0, 0, r - 3, r, 80, SAFE);
            break;
        }
        case TRICK_RINGS:
        {
            int r = trick_ring(t, left);
            glPolyFmt(FLOOR_FLAT(26, 48));
            if (r >= 0)
                floor_ring(bx, bz, r > 6 ? r - 6 : 0, r + 6, 60, GOLD);
            break;
        }
        case TRICK_RAY:
        {
            int turn = trick_ray(t, left);
            int32_t s = sinLerp(turn), c = cosLerp(turn);
            glPolyFmt(FLOOR_FLAT(age < 60 ? 8 : 25, 48));
            gfx_color(age < 60 ? DANGER : RGB15(29, 18, 31), 31);
            gfx_uv(TILE_PLAIN, 8, 8);
            glBegin(GL_QUADS);
            for (int side = -1; side <= 1; side += 2)
            {
                int ax = s * RAY_INNER * side >> 12, az = c * RAY_INNER * side >> 12;
                int ox = s * 240 * side >> 12, oz = c * 240 * side >> 12;
                int wx = c * RAY_R >> 12, wz = -(s * RAY_R) >> 12;
                floor_point(ax - wx, az - wz, 70);
                floor_point(ax + wx, az + wz, 70);
                floor_point(ox + wx, oz + wz, 70);
                floor_point(ox - wx, oz - wz, 70);
            }
            glEnd();
            break;
        }
        default:
            break;
    }
}
