#include "creature.h"

#include "effects.h"
#include "gfx.h"
#include "ground.h"
#include "regions.h"
#include "spells.h"
#include "world.h"

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG)

#define FADED (POLY_ALPHA(9) | POLY_CULL_BACK | POLY_ID(10) | POLY_FOG)

#define YELLOW RGB15(31, 27, 4)
#define RED    RGB15(31, 4, 3)
#define PURPLE RGB15(24, 8, 31)

static rgb signal_color(int attack)
{
    return attack == ATTACK_RED ? RED : attack == ATTACK_PURPLE ? PURPLE : YELLOW;
}

// A rajta lévő hatás színe: találatkor fehér, lassítva kék, mérgezve zöld.
static rgb tint;
static int tinted;

static void plain(int x, int y, int z, int w, int h, int d, int top, rgb color)
{
    if (tinted)
        color = gfx_mix(color, tint, tinted);
    gfx_box(&(Box){ x, y, z, w, h, d, top, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, color);
}

static void eyes(int side, int y, int z, int size, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        plain(i * side, y, z, size, size + 1, 1, 32, color);
    gfx_glow(false);
}

static void slime(bool warning, int frame)
{
    // Lélegzik, ütés előtt összehúzza magát.
    int wave = sinLerp((frame * 500) & 32767) * 2 / FX_ONE;
    int flat = warning ? 4 : wave;
    rgb color = warning ? RGB15(28, 24, 6) : RGB15(12, 28, 12);
    plain(0, 0, 0, 13 + flat, 9 - flat, 13 + flat, 28, color);
    plain(0, 9 - flat, 0, 11 + flat, 6, 11 + flat, 14, gfx_mix(color, WHITE, 6));
    eyes(5, 6 - flat / 2, 13 + flat, 2, warning ? RED : RGB15(3, 5, 3));
}

static void wolf(rgb coat, bool warning, int frame)
{
    int step = sinLerp((frame * 1600) & 32767) * 4 / FX_ONE;
    rgb fur = warning ? RGB15(28, 20, 8) : coat;
    rgb dark = gfx_mix(fur, 0, 11);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 4, 0, 9 + i * step, 2, 9, 2, 32, dark);
        plain(i * 4, 0, -9 - i * step, 2, 9, 2, 32, dark);
        plain(i * 4, 25, 13, 2, 6, 2, 0, dark); // Fül
    }
    plain(0, 8, 0, 6, 10, 13, 26, fur);
    plain(0, 14, 14, 6, 11, 6, 26, fur);
    plain(0, 14, 22, 3, 5, 4, 26, dark);
    plain(0, 14, -16, 2, 4, 6, 20, dark);
    eyes(3, 20, 20, 1, warning ? RED : YELLOW);
}

static void crab(rgb color)
{
    plain(0, 3, 0, 14, 9, 11, 22, color);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 15, 5, 10, 5, 9, 6, 17, color);
        plain(i * 12, 0, -5, 3, 5, 3, 32, gfx_mix(color, 0, 10));
    }
    eyes(4, 11, 9, 2, RGB15(4, 3, 4));
}

static void spore(rgb color)
{
    plain(0, 0, 0, 8, 12, 8, 26, color);
    gfx_box(&(Box){ 0, 12, 0, 15, 11, 15, 9, TILE_CAP, TILE_CAP, TILE_CAP }, WHITE);
    eyes(4, 5, 8, 2, WHITE);
}

static void ember(rgb color)
{
    gfx_glow(true);
    plain(0, 0, 0, 10, 13, 10, 24, color);
    gfx_box(&(Box){ 0, 13, 0, 8, 18, 8, 0, TILE_LAVA, TILE_LAVA, TILE_LAVA }, WHITE);
    gfx_glow(false);
    eyes(4, 6, 10, 2, RGB15(5, 2, 1));
}

// Kohótitán és Jégőr.
static void giant(rgb color)
{
    plain(0, 0, 0, 16, 38, 16, 24, color);
    gfx_box(&(Box){ 0, 6, 16, 7, 12, 2, 16, TILE_GEM, TILE_GEM, TILE_GEM }, WHITE);
    for (int i = -1; i <= 1; i += 2)
        gfx_box(&(Box){ i * 14, 36, 0, 4, 10, 5, 0, TILE_BLADE, TILE_BLADE, TILE_BLADE }, WHITE);
    eyes(5, 29, 15, 2, WHITE);
}

// A hat kazamata főellensége.
static void relic(int kind, rgb color)
{
    plain(0, 0, 0, 16, 38, 16, 24, color);
    if (kind == MOB_MOTHER)
        gfx_box(&(Box){ 0, 38, 0, 24, 14, 24, 12, TILE_CAP, TILE_CAP, TILE_CAP }, color);
    else if (kind == MOB_MOON || kind == MOB_TIDE)
        gfx_box(&(Box){ 0, 38, 0, kind == MOB_MOON ? 9 : 21, 18, 9, kind == MOB_MOON ? 4 : 20, TILE_GEM,
                        TILE_GEM, TILE_GEM }, color);
    else
        for (int i = -1; i <= 1; i += 2)
            gfx_box(&(Box){ i * 20, 13, 0, 7, kind == MOB_ANVIL ? 18 : 32, 8, 7, TILE_GEM, TILE_GEM,
                            TILE_GEM }, color);
    gfx_box(&(Box){ 0, 6, 16, 7, 12, 2, 16, TILE_GEM, TILE_GEM, TILE_GEM }, WHITE);
    for (int i = -1; i <= 1; i += 2)
        gfx_box(&(Box){ i * 14, 36, 0, 4, 10, 5, 0, TILE_BLADE, TILE_BLADE, TILE_BLADE }, WHITE);
    eyes(4, 32, 16, 2, RGB15(4, 3, 4));
}

// Az életcsíkja magassága.
static int bar_height(int kind)
{
    switch (kind)
    {
        case MOB_WOLF: case MOB_LYNX: return 37;
        case MOB_SPORE: return 32;
        case MOB_EMBER: return 38;
        case MOB_LAVA_GIANT: case MOB_WARDEN_ICE: return 54;
        case MOB_MOTHER: case MOB_ANVIL: case MOB_CANTOR:
        case MOB_TIDE: case MOB_CINDER: case MOB_MOON: return 60;
        case MOB_MINE_BRUTE: return 76;
        default: return 24;
    }
}

static void resident_draw(int kind, bool warning, int frame)
{
    rgb alert = RGB15(31, 20, 4);
    switch (kind)
    {
        case MOB_WOLF:       wolf(RGB15(17, 18, 22), warning, frame); break;
        case MOB_LYNX:       wolf(RGB15(12, 24, 30), warning, frame); break;
        case MOB_REEF_CRAB:  crab(warning ? alert : RGB15(30, 8, 13)); break;
        case MOB_SPORE:      spore(warning ? alert : RGB15(24, 9, 29)); break;
        case MOB_EMBER:      ember(warning ? WHITE : RGB15(31, 12, 3)); break;
        case MOB_LAVA_GIANT: giant(warning ? alert : RGB15(31, 12, 3)); break;
        case MOB_WARDEN_ICE: giant(warning ? alert : RGB15(10, 25, 31)); break;
        case MOB_MOTHER:     relic(kind, warning ? alert : RGB15(24, 9, 29)); break;
        case MOB_ANVIL:      relic(kind, warning ? alert : RGB15(31, 12, 3)); break;
        case MOB_CANTOR:     relic(kind, warning ? alert : RGB15(10, 25, 31)); break;
        case MOB_TIDE:       relic(kind, warning ? alert : RGB15(6, 22, 24)); break;
        case MOB_CINDER:     relic(kind, warning ? alert : RGB15(31, 12, 3)); break;
        case MOB_MOON:       relic(kind, warning ? alert : RGB15(20, 16, 31)); break;
        default:             slime(warning, frame); break;
    }
}

static void brute(const BossView *b, int frame)
{
    bool windup = b->state == BOSS_WINDUP;
    rgb skin = RGB15(17, 20, 13), cloth = RGB15(14, 9, 6);
    if (windup && (frame & 8))
        skin = cloth = gfx_mix(skin, signal_color(b->attack), 20);
    else if (b->phase == 3)
        skin = RGB15(24, 13, 9);

    int step = b->state == BOSS_CHASE ? sinLerp((frame * 900) & 32767) * 5 / FX_ONE : 0;
    if (b->state == BOSS_DOWN)
    {
        // A hátán fekszik.
        glTranslatef32(0, 14 * UNIT, 24 * UNIT);
        glRotateXi(-7600);
    }
    else if (b->state == BOSS_SLEEP)
        glRotateXi(600);

    for (int i = -1; i <= 1; i += 2)
        gfx_box(&(Box){ i * 9, 0, i * step, 6, 14, 7, 32, TILE_LEATHER, TILE_LEATHER,
                        TILE_LEATHER }, WHITE);
    gfx_box(&(Box){ 0, 13, 0, 18, 24, 13, 27, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH }, cloth);
    gfx_box(&(Box){ 0, 15, 1, 19, 4, 14, 32, TILE_LEATHER, TILE_LEATHER, TILE_LEATHER }, WHITE);
    plain(0, 36, 3, 13, 16, 12, 28, skin);                 // Fej
    plain(0, 38, 17, 7, 6, 4, 26, gfx_mix(skin, 0, 5));    // Orr
    for (int i = -1; i <= 1; i += 2)
        plain(i * 17, 43, 2, 5, 5, 2, 12, skin);           // Fül
    gfx_box(&(Box){ 0, 50, 3, 15, 8, 14, 20, TILE_PLATE, TILE_PLATE, TILE_PLATE },
            RGB15(31, 25, 9));                             // Sisak
    gfx_glow(true);
    plain(0, 52, 16, 4, 5, 3, 32, b->state == BOSS_DOWN ? RGB15(9, 9, 7) : RGB15(31, 31, 22));
    gfx_glow(false);
    if (b->state != BOSS_DOWN && b->state != BOSS_SLEEP)
        eyes(6, 44, 15, 2, windup ? WHITE : RGB15(31, 9, 3));

    // A bal karja lóg, a jobban a csákány. A nyíl felé lendül fel, aztán lecsap.
    plain(-22, 14 , step, 5, 21, 6, 32, skin);
    glPushMatrix();
    glTranslatef32(22 * UNIT, 34 * UNIT, 0);
    int angle = -3500;
    if (windup)
        angle = -3500 - 11500 * (b->span - b->timer) / (b->span ? b->span : 1);
    else if (b->state == BOSS_RECOVER)
        angle = -2400;
    glRotateXi(angle);
    plain(0, -20, 0, 5, 22, 5, 32, skin);
    gfx_box(&(Box){ 0, -48, 0, 2, 44, 2, 32, TILE_LOG, TILE_LOG, TILE_LOG }, WHITE);
    gfx_box(&(Box){ 0, -50, 0, 5, 7, 18, 24, TILE_BLADE, TILE_BLADE, TILE_BLADE },
            windup ? signal_color(b->attack) : WHITE);
    glPopMatrix(1);
}

static void bar(int y, int half, int height, int value, int max, rgb color)
{
    int w = max > 0 ? half * value / max : 0;
    plain(0, y - 1, -1, half + 1, height + 2, 1, 32, RGB15(4, 3, 3));
    if (value > 0)
    {
        if (w < 1)
            w = 1;
        plain(w - half, y, 1, w, height, 1, 32, color);
    }
}

// --- Hely és irány -----------------------------------------------------------

static struct
{
    int32_t x, z;
    int16_t yaw;
    uint8_t kind;
} spots[MOB_COUNT];

void creature_place(int index, int32_t *x, int32_t *z)
{
    *x = spots[index].x;
    *z = spots[index].z;
}

int32_t creature_height(int kind) { return bar_height(kind) * UNIT * 2; }

// A gazda 1/16 mezőnként lépteti őket, itt lesz belőle folyamatos mozgás.
void creature_update(const HostPacket *view)
{
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &view->mobs[i];
        int32_t x = m->x * 256, z = m->y * 256;
        int32_t dx = x - spots[i].x, dz = z - spots[i].z;
        if (spots[i].kind != m->kind || dx > FX(4) || dx < -FX(4) || dz > FX(4) || dz < -FX(4))
        {
            spots[i].x = x;
            spots[i].z = z;
            spots[i].kind = m->kind;
            continue;
        }
        spots[i].x += dx / 6;
        spots[i].z += dz / 6;
        if (!m->hp || m->state & MOB_STUNNED)
            continue;

        int16_t wanted = spots[i].yaw;
        if (i == BOSS ? view->boss.state != BOSS_SLEEP : m->state & MOB_ANGRY)
        {
            // A legközelebbi játékosra néz, a főellenség a kiválasztottra.
            int best = INT32_MAX;
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
            {
                const PlayerPacket *a = &view->players[k];
                int32_t px = a->x * 256 - spots[i].x, pz = a->y * 256 - spots[i].z;
                int d = i == BOSS && view->boss.target == k ? 0 : fx_length(px, pz);
                if (a->id && d < best)
                {
                    best = d;
                    wanted = fx_heading(px, pz);
                }
            }
        }
        else if (i == BOSS)
            wanted = 0; // Alszik, délnek fordulva
        else if (dx > 200 || dx < -200 || dz > 200 || dz < -200)
            wanted = fx_heading(dx, dz);
        spots[i].yaw += (int16_t)(wanted - spots[i].yaw) / 8;
    }
}

static void badges(const ArenaMob *m, int32_t x, int32_t y, int32_t z, int frame)
{
    gfx_glow(true);
    if (m->state & MOB_MARKED)
    {
        gfx_color(RED, 31);
        gfx_billboard(x, y + FX(0.35) + sinLerp((frame * 500) & 32767) / 24, z, 520, TILE_GEM);
    }
    if (m->state & MOB_STUNNED)
        for (int i = 0; i < 3; i++)
        {
            int turn = (frame * 700 + i * 10923) & 32767;
            gfx_color(YELLOW, 31);
            gfx_billboard(x + sinLerp(turn) / 3, y + 200, z + cosLerp(turn) / 3, 420, TILE_SPARK);
        }
    gfx_glow(false);
}

static void warn(const ArenaMob *m, int32_t x, int32_t z)
{
    int done = (m->span - m->warning) * 256 / (m->span ? m->span : 1);
    if (m->kind != MOB_TIDE && m->kind != MOB_CINDER)
    {
        ground_warning(x, z, mob_reach(m->kind) * 256, done, YELLOW);
        return;
    }
    gfx_glow(true);
    if (m->kind == MOB_TIDE)
    {
        // Csak mellette nem ér a hullám: a zöld körben biztonságos.
        int32_t safe = TIDE_SAFE * 256;
        glPolyFmt(POLY_ALPHA(12) | POLY_CULL_NONE | POLY_ID(62) | POLY_FOG);
        ground_ring(x, z, safe, safe + FX(6) * done / 256, 260, RGB15(6, 17, 31));
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(7) | POLY_FOG);
        ground_ring(x, z, safe - FX(0.12), safe, 340, RGB15(8, 31, 10));
    }
    else
    {
        int cx = room_center(m->x / 16) * 16, cz = ROOM_Z * 16, reach = 100 * done / 256;
        glPolyFmt(POLY_ALPHA(12) | POLY_CULL_NONE | POLY_ID(62) | POLY_FOG);
        ground_strip(cx - CINDER_ROAD, cx + CINDER_ROAD, cz - 100, cz + 100, 260, RGB15(31, 10, 2));
        ground_strip(cx - 100, cx + 100, cz - CINDER_ROAD, cz + CINDER_ROAD, 270, RGB15(31, 10, 2));
        glPolyFmt(POLY_ALPHA(18) | POLY_CULL_NONE | POLY_ID(63) | POLY_FOG);
        ground_strip(cx - CINDER_ROAD, cx + CINDER_ROAD, cz - reach, cz + reach, 300, YELLOW);
        ground_strip(cx - reach, cx + reach, cz - CINDER_ROAD, cz + CINDER_ROAD, 310, YELLOW);
    }
    gfx_glow(false);
}

void creature_draw(const HostPacket *view, int index, const Camera *camera, bool target, int frame)
{
    const ArenaMob *m = &view->mobs[index];
    if (!m->hp)
        return;
    const BossView *b = &view->boss;
    int32_t x = spots[index].x, z = spots[index].z;
    bool boss = index == BOSS;
    int flash = spells_flash(index);

    // Az előjel: mekkora körben üt, és mikor.
    if (m->warning && !boss)
        warn(m, x, z);
    if (target)
    {
        gfx_glow(true);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(11) | POLY_FOG);
        int32_t r = (boss ? FX(1.2) : FX(0.7)) + sinLerp((frame * 600) & 32767) / 24;
        ground_ring(x, z, r - 360, r, 350, RGB15(31, 24, 5));
        gfx_glow(false);
    }

    // Találatkor hátrahőköl.
    if (flash && !boss)
    {
        x -= sinLerp(spots[index].yaw) * flash / 40;
        z -= cosLerp(spots[index].yaw) * flash / 40;
    }
    int32_t y = world_height(x, z);
    if (m->kind == MOB_SPORE || m->kind == MOB_EMBER)
        y += FX(0.4) + sinLerp((frame * 320) & 32767) / 7; // Lebeg

    tint = flash > 2 ? WHITE : m->state & MOB_SLOWED ? RGB15(8, 20, 31) : RGB15(8, 29, 4);
    tinted = flash > 2 ? 26 : m->state & (MOB_SLOWED | MOB_POISONED) ? 14 : 0;

    // A kamera és a játékos (a gazdapont) közé kerülve átlátszó.
    int32_t dx = x - camera->x, dz = z - camera->z;
    int32_t s = sinLerp(camera->yaw), c = cosLerp(camera->yaw);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s), reach = boss ? FX(1.3) : FX(0.5);
    bool blocks = side > -reach && side < reach
                  && fx_mul(dx, s) + fx_mul(dz, c)
                         < fx_length(gfx_origin[0] - camera->x, gfx_origin[2] - camera->z) - FX(0.2);
    glPolyFmt(blocks ? FADED : SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(spots[index].yaw);
    if (boss)
        brute(b, frame);
    else
        resident_draw(m->kind, m->warning, m->state & MOB_STUNNED ? index * 19 : frame + index * 19);
    glPopMatrix(1);
    tinted = 0;

    glPolyFmt(SOLID);
    badges(m, x, y + creature_height(m->kind) + FX(0.15), z, frame);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(camera->yaw + 16384); // A kamera felé fordul
    gfx_glow(true);
    rgb life = target ? RGB15(31, 26, 6) : RGB15(30, 6, 6);
    if (!boss)
    {
        // A nyugodt, ép ellenfél fölött nincs csík.
        if (target || m->hp < m->max_hp || m->state & MOB_ANGRY)
            bar(bar_height(m->kind), 12, 3, m->hp, m->max_hp, life);
    }
    else if (b->state != BOSS_SLEEP)
    {
        bar(76, 30, 4, m->hp, m->max_hp, life);
        // Alatta a tartása. Kiütve a hátralévő idő fogy vissza.
        if (b->state == BOSS_DOWN)
            bar(69, 30, 3, b->timer, BOSS_BROKEN, frame & 4 ? WHITE : RGB15(8, 28, 31));
        else
            bar(69, 30, 3, b->poise, BOSS_POISE, RGB15(8, 24, 31));
    }
    gfx_glow(false);
    glPopMatrix(1);
}

// --- Talaj -----------------------------------------------------------------

static void rails(const BossView *b, int frame)
{
    bool coming = b->cart > 0;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(6) | POLY_FOG);
    for (int y = CART_TOP + 16; y < CART_BOTTOM; y += 12)
        ground_strip(BOSS_HOME_X - 9, BOSS_HOME_X + 9, y, y + 4, 70, RGB15(13, 8, 4));
    gfx_glow(coming);
    rgb steel = coming && (frame & 8) ? RGB15(31, 14, 3) : RGB15(20, 21, 23);
    for (int i = -1; i <= 1; i += 2)
        ground_strip(BOSS_HOME_X + i * 6 - 1, BOSS_HOME_X + i * 6 + 1, CART_TOP + 8, CART_BOTTOM,
                     150, steel);
    if (coming)
    {
        glPolyFmt(POLY_ALPHA(10) | POLY_CULL_NONE | POLY_ID(61) | POLY_FOG);
        ground_strip(BOSS_HOME_X - CART_HALF, BOSS_HOME_X + CART_HALF, CART_TOP, CART_BOTTOM, 210,
              RGB15(31, 13, 2));
    }
    gfx_glow(false);
}

static void cart(const BossView *b, int frame)
{
    if (!b->cart || b->cart >= CART_RUN)
        return;
    int32_t x = BOSS_HOME_X * 256, z = boss_cart_y(b->cart) * 256;
    int32_t y = world_height(x, z);
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    gfx_box(&(Box){ 0, 7, 0, 15, 20, 20, 32, TILE_PLANKS, TILE_PLANKS, TILE_ORE }, WHITE);
    gfx_box(&(Box){ 0, 9, 0, 16, 3, 21, 32, TILE_PLATE, TILE_PLATE, TILE_PLATE }, WHITE);
    gfx_box(&(Box){ 0, 27, 0, 12, 9, 16, 12, TILE_ORE, TILE_ORE, TILE_ORE }, WHITE);
    for (int i = 0; i < 4; i++)
        plain(i & 1 ? 12 : -12, 0, i & 2 ? 12 : -12, 2, 9, 4, 32, RGB15(8, 8, 9));
    glPopMatrix(1);
    if (frame % 3 == 0)
        effects_dust(x, y, z - FX(0.6));
}

void creature_ground(const BossView *b, int frame)
{
    // Csak akkor kell, ha a pálya környéke be van töltve és látszik.
    int32_t dx = gfx_origin[0] - BOSS_HOME_X * 256;
    int32_t dz = gfx_origin[2] - (CART_TOP + CART_BOTTOM) * 128;
    if (dx < -FX(12) || dx > FX(12) || dz < -FX(16) || dz > FX(16))
        return;
    rails(b, frame);
    cart(b, frame);
    if (b->state != BOSS_WINDUP)
        return;

    // A belső kör nő: amikor kitölti a külsőt, lecsap.
    int32_t x = b->mark_x * 256, z = b->mark_y * 256;
    int32_t radius = (b->attack == ATTACK_PURPLE ? BOSS_SHARE_R
                      : b->attack == ATTACK_RED ? 30 : BOSS_HIT_R) * 256;
    ground_warning(x, z, radius, (b->span - b->timer) * 256 / (b->span ? b->span : 1),
                   signal_color(b->attack));
}

// --- Események --------------------------------------------------------------

static void blast(int mx, int my, rgb color)
{
    int32_t x = mx * 256, z = my * 256, y = world_height(x, z);
    effects_burst(x, y + FX(0.3), z, color);
    for (int i = 0; i < 6; i++)
        effects_dust(x, y, z);
}

const char *creature_events(const HostPacket *view, int local)
{
    static uint8_t landed, broken, dodged[NET_MAX_PLAYERS], last_attack;
    static int dodge_left;
    const BossView *b = &view->boss;
    const ArenaMob *m = &view->mobs[BOSS];
    const PlayerPacket *me = &view->players[local];

    if (b->landed != landed && m->hp)
        blast(b->mark_x, b->mark_y, signal_color(last_attack));
    if (b->broken != broken && m->hp)
    {
        blast(m->x, m->y, RGB15(10, 28, 31));
        blast(m->x, m->y, WHITE);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &view->players[i];
        if (a->id && b->dodged[i] != dodged[i])
        {
            int32_t x = a->x * 256, z = a->y * 256;
            effects_puff(x, world_height(x, z), z);
            if (i == local)
                dodge_left = 45;
        }
        dodged[i] = b->dodged[i];
    }
    landed = b->landed;
    broken = b->broken;
    if (b->attack)
        last_attack = b->attack;
    if (dodge_left)
        dodge_left--;

    int dx = me->x - m->x, dy = me->y - m->y;
    if (!m->hp || b->state == BOSS_SLEEP || dx * dx + dy * dy > 176 * 176)
        return NULL;
    if (b->state == BOSS_DOWN)
        return "Kiütve! Üssétek!";
    if (b->attack == ATTACK_RED)
        return b->need > 1 ? "PIROS: két képesség kell" : "PIROS: képességet rá!";
    if (b->attack == ATTACK_PURPLE)
        return "LILA: álljatok össze!";
    if (dodge_left)
        return "Szép kitérés, +füst";
    if (b->attack == ATTACK_YELLOW)
        return "SÁRGA: gurulj el!";
    if (b->cart)
        return "Csille! Le a sínről!";
    return "Bányarém";
}
