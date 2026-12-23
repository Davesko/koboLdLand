#include "hall_draw.h"

#include "gfx.h"
#include "regions.h"

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG)
#define FLAT(alpha, id) (POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(id) | POLY_FOG)
#define STEP 128 // Egy hálózati egység a GPU koordinátáiban
#define SIDES 20

#define DANGER RGB15(31, 6, 3)
#define SAFE   RGB15(6, 28, 14)
#define SHARE  RGB15(8, 17, 31)

static void point(int x, int z, int lift)
{
    glVertex3v16(fx_clamp(x, -250, 250) * STEP, lift, fx_clamp(z, -250, 250) * STEP);
}

// Lapos körgyűrű a csarnok közepéhez képest.
static void ring(int x, int z, int inner, int outer, int lift, rgb color)
{
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= SIDES; i++)
    {
        int angle = i % SIDES * 32768 / SIDES;
        int32_t s = sinLerp(angle), c = cosLerp(angle);
        point(x + (s * inner >> 12), z + (c * inner >> 12), lift);
        point(x + (s * outer >> 12), z + (c * outer >> 12), lift);
    }
    glEnd();
}

static void area(int x0, int z0, int x1, int z1, int lift, rgb color)
{
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUADS);
    point(x0, z1, lift);
    point(x1, z1, lift);
    point(x1, z0, lift);
    point(x0, z0, lift);
    glEnd();
}

static void pillar(int x, int z, int height, int size, int tile, rgb color)
{
    glPushMatrix();
    glTranslatef32(x * STEP, 0, z * STEP);
    gfx_box(&(Box){ 0, height, 0, size, size * 3, size, 6, tile, tile, tile }, color);
    glPopMatrix(1);
}

static void draw_goal(const HallView *h, int frame)
{
    static const rgb colors[4] = { RGB15(31, 5, 4), RGB15(5, 13, 31), RGB15(7, 28, 8), RGB15(31, 27, 4) };
    int bob = 12 + sinLerp(frame * 300 & 32767) * 3 / FX_ONE;
    int x, z;
    switch (h->goal)
    {
        case GOAL_RUNES:
            for (int i = 0; i < 4; i++)
            {
                bool lit = h->taken & 1 << i;
                hall_point(GOAL_RUNES, i, &x, &z);
                glPolyFmt(FLAT(lit ? 28 : 15, 40));
                ring(x, z, lit ? 0 : GOAL_R - 4, GOAL_R, 40, colors[i]);
                glPolyFmt(SOLID);
                pillar(x, z, lit ? 30 : bob, 6, TILE_GEM, colors[i]);
            }
            break;
        case GOAL_GATHER:
            glPolyFmt(SOLID);
            for (int i = 0; i < HALL_POINTS; i++)
            {
                if (h->taken & 1 << i)
                    continue;
                hall_point(GOAL_GATHER, i, &x, &z);
                pillar(x, z, bob, 5, TILE_GEM, RGB15(31, 24, 7));
            }
            break;
        case GOAL_HOLD:
            glPolyFmt(FLAT(12, 41));
            ring(0, 0, 0, HOLD_R * h->done / (h->need ? h->need : 1), 40, SAFE);
            glPolyFmt(FLAT(28, 42));
            ring(0, 0, HOLD_R - 3, HOLD_R, 60, RGB15(31, 27, 8));
            break;
        case GOAL_PLATES:
            for (int i = 0; i < 2; i++)
            {
                hall_point(GOAL_PLATES, i, &x, &z);
                glPolyFmt(FLAT(26, 43));
                ring(x, z, 0, GOAL_R + 6, 40, h->taken & 1 << i ? SAFE : RGB15(15, 15, 18));
                glPolyFmt(SOLID);
                pillar(x, z, bob + 8, 4, TILE_GEM, h->taken & 1 << i ? SAFE : RGB15(31, 27, 8));
            }
            break;
        default:
            break;
    }
}

static void draw_blow(const HallView *h, int boss_x, int boss_z, int left)
{
    // Ahogy közeledik a csapás, úgy telik meg színnel.
    int alpha = 6 + 16 * (h->span - left) / (h->span ? h->span : 1);
    int edge = 12 * 16 - 3;
    glPolyFmt(FLAT(alpha, 44));
    switch (h->blow)
    {
        case BLOW_NEAR:
            ring(boss_x, boss_z, 0, BLOW_NEAR_R, 80, DANGER);
            break;
        case BLOW_DONUT:
            area(-edge, -edge, edge, edge, 70, DANGER);
            glPolyFmt(FLAT(28, 45));
            ring(boss_x, boss_z, 0, BLOW_DONUT_R, 100, SAFE);
            break;
        case BLOW_CROSS:
            area(-edge, -BLOW_CROSS_R, edge, BLOW_CROSS_R, 80, DANGER);
            area(-BLOW_CROSS_R, -edge, BLOW_CROSS_R, -BLOW_CROSS_R, 80, DANGER);
            area(-BLOW_CROSS_R, BLOW_CROSS_R, BLOW_CROSS_R, edge, 80, DANGER);
            break;
        case BLOW_HALF:
        {
            int x = h->spots[0][0], z = h->spots[0][1];
            area(x > 0 ? 0 : -edge, z > 0 ? 0 : -edge, x < 0 ? 0 : edge, z < 0 ? 0 : edge, 80, DANGER);
            break;
        }
        case BLOW_BELT:
            ring(boss_x,boss_z,40,88,80,DANGER);
            break;
        case BLOW_MARKS:
            for (int i = 0; i < 3; i++)
            {
                bool twice = i && h->spots[i][0] == h->spots[0][0] && h->spots[i][1] == h->spots[0][1];
                if (!twice)
                    ring(h->spots[i][0] * 2, h->spots[i][1] * 2, 0, BLOW_MARK_R, 80 + i * 8, DANGER);
            }
            break;
        case BLOW_SOAK:
            ring(h->spots[0][0] * 2, h->spots[0][1] * 2, 0, BLOW_SOAK_R, 80, SHARE);
            glPolyFmt(FLAT(31, 45));
            ring(h->spots[0][0] * 2, h->spots[0][1] * 2, BLOW_SOAK_R - 4, BLOW_SOAK_R, 100, WHITE);
            break;
    }
}

// A fogoly rácsai, a készülő nagy varázslat, és a bőszült főellenség izzása.
static void draw_trial(const HostPacket *v, int cx, int frame)
{
    const TrialView *t = &v->trial;
    const ArenaMob *boss = &v->mobs[0];
    int bx = boss->x - cx * 16, bz = boss->y - HALL_Z * 16;
    if (t->captive && t->captive <= NET_MAX_PLAYERS)
    {
        const PlayerPacket *a = &v->players[t->captive - 1];
        int x = a->x - cx * 16, z = a->y - HALL_Z * 16;
        glPolyFmt(SOLID);
        for (int i = 0; i < 6; i++)
        {
            int angle = (i * 32768 / 6 + frame * 60) & 32767;
            pillar(x + sinLerp(angle) * 11 / FX_ONE, z + cosLerp(angle) * 11 / FX_ONE, 0, 2, TILE_GEM, RGB15(20, 8, 31));
        }
        // Ide kell állni, és belül látszik, mennyi van még hátra.
        glPolyFmt(FLAT(16, 46));
        ring(x, z, TRIAL_HOLD - 3, TRIAL_HOLD, 90, WHITE);
        if (t->wake)
            ring(x, z, 0, TRIAL_HOLD * t->wake / TRIAL_WAKE, 80, SAFE);
    }
    if (t->cast)
    {
        // Összehúzódó kör: amikor a főellenséghez ér, vége.
        int left = t->cast * 5 + 14;
        glPolyFmt(FLAT(20, 46));
        ring(bx, bz, left - 5, left, 110, RGB15(31, 8, 28));
        ring(bx, bz, 0, 14 + (frame >> 2 & 3), 100, __builtin_popcount(t->hands) ? RGB15(31, 25, 6) : RGB15(28, 6, 31));
        for (int i = 0; i < 4; i++)
        {
            int angle = (i * 8192 - frame * 220) & 32767;
            glPolyFmt(SOLID);
            pillar(bx + sinLerp(angle) * 26 / FX_ONE, bz + cosLerp(angle) * 26 / FX_ONE,
                   20 + (frame + i * 9) % 30, 3, TILE_GEM, RGB15(31, 12, 30));
        }
    }
    if (t->fight && !t->rage)
    {
        glPolyFmt(FLAT(14, 46));
        ring(bx, bz, 12, 22 + (frame >> 1 & 7), 95, RGB15(31, 5, 2));
    }
}

void hall_draw(const HostPacket *v, int frame)
{
    int x = gfx_origin[0] >> 12, z = gfx_origin[2] >> 12;
    if (!in_hall(z))
        return;
    const ArenaMob *boss = &v->mobs[0];
    int cx = inner_x(x);
    // A feladat ahhoz a csarnokhoz tartozik, ahol a szörnyek vannak.
    if (boss->hp && (boss->x / 16 < cx - 12 || boss->x / 16 >= cx + 12))
        return;
    glPushMatrix();
    gfx_translate(cx * FX_ONE, 0, HALL_Z * FX_ONE);
    gfx_glow(true);
    if (v->hall.done < v->hall.need)
        draw_goal(&v->hall, frame);
    if (v->hall.blow && boss->warning)
        draw_blow(&v->hall, boss->x - cx * 16, boss->y - HALL_Z * 16, boss->warning);
    if (v->trial.fight)
        draw_trial(v, cx, frame);
    gfx_glow(false);
    glPopMatrix(1);
}

// --- A csarnokok urai ------------------------------------------------------

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void eyes(int side, int y, int z, int size, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        part(i * side, y, z, size, size + 1, 1, 32, TILE_PLAIN, color);
    gfx_glow(false);
}

static void shape(int kind, rgb c, bool warning, int frame)
{
    rgb dark = gfx_mix(c, 0, 12);
    int sway = sinLerp(frame * 260 & 32767) * 3 / FX_ONE;
    rgb eye = warning ? WHITE : RGB15(31, 27, 6);
    switch (kind)
    {
        case MOB_ECHO:
            part(0,8,0,30,46,30,14,TILE_RIBS,c);
            part(0,4,0,33,7,33,32,TILE_PLATE,RGB15(31,22,6));
            part(0,53,0,7,12,7,26,TILE_GEM,eye);
            eyes(8,28,24,3,eye);
            break;
        case MOB_BRINE:
            part(0,5,0,26,32,21,20,TILE_SCALES,c);
            for(int i=-1;i<=1;i+=2)
            {
                part(i*27,12+sway,10,10,27,9,10,TILE_ORE,dark);
                part(i*14,28,0,8,25,9,0,TILE_GEM,WHITE);
            }
            eyes(7,22,19,3,eye);
            break;
        case MOB_PRISM:
            part(0,14+sway,0,17,45,17,10,TILE_GEM,c);
            for(int i=-1;i<=1;i+=2)
            {
                part(i*22,20-sway,0,9,56,8,0,TILE_GEM,dark);
                part(i*32,16+sway,0,6,36,6,0,TILE_GEM,c);
            }
            eyes(5,34+sway,13,3,eye);
            break;
        case MOB_MOTHER: // Óriás gomba, a kalapja alól néz
            part(0, 0, 0, 13, 32, 13, 24, TILE_STEM, c);
            part(0, 28, 0, 34 + sway, 24, 34 + sway, 10, TILE_CAP, c);
            for (int i = -1; i <= 1; i += 2)
                part(i * 20, 0, 8, 6, 14, 6, 26, TILE_STEM, c);
            eyes(5, 16, 13, 2, eye);
            break;
        case MOB_ANVIL: // Üllő koronával, két kalapácskar
            part(0, 0, 0, 15, 14, 12, 22, TILE_PLATE, dark);
            part(0, 14, 0, 24, 20, 15, 30, TILE_PLATE, c);
            part(0, 34, 0, 12, 12, 11, 34, TILE_BLADE, RGB15(31, 26, 8));
            for (int i = -1; i <= 1; i += 2)
                part(i * 30, warning ? 34 : 6, 6, 8, 14, 12, 32, TILE_ORE, WHITE);
            eyes(8, 24, 15, 3, eye);
            break;
        case MOB_CANTOR: // Magas, nyúlánk énekes, tátott szájjal
            part(0, 0, 0, 16, 40, 13, 14, TILE_CLOTH, c);
            part(0, 38, 0, 9, 16, 9, 24, TILE_SNOW, c);
            part(0, 42, 9, 4, warning ? 8 : 4, 1, 32, TILE_DARK, WHITE);
            for (int i = -1; i <= 1; i += 2)
                part(i * 18, 24 + i * sway, 4, 4, 20, 4, 10, TILE_CLOTH, dark);
            part(0, 54, 0, 12, 14, 3, 2, TILE_GEM, WHITE);
            eyes(4, 48, 9, 1, eye);
            break;
        case MOB_TIDE: // Harang vízből
            part(0, 0, 0, 27, 16, 27, 25, TILE_WATER, c);
            part(0, 16, 0, 21, 26, 21, 16, TILE_WATER, c);
            part(sway, -2, 0, 5, 12, 5, 24, TILE_BLADE, RGB15(31, 25, 9));
            part(0, 42, 0, 5, 8, 5, 28, TILE_PLATE, WHITE);
            eyes(8, 22, 18, 3, eye);
            break;
        case MOB_CINDER: // Páncélos őr, a rései izzanak
            part(0, 0, 0, 12, 16, 10, 28, TILE_ASH, dark);
            gfx_glow(true);
            part(0, 14, 0, 18, 6, 12, 32, TILE_LAVA, WHITE);
            gfx_glow(false);
            part(0, 20, 0, 21, 22, 14, 26, TILE_PLATE, c);
            part(0, 42, 0, 9, 13, 9, 18, TILE_PLATE, c);
            for (int i = -1; i <= 1; i += 2)
                part(i * 26, 18, 0, 6, 26, 8, 38, TILE_LAVA, WHITE);
            eyes(4, 47, 9, 2, eye);
            break;
        case MOB_MOON: // Lebegő hold, a szája a fél feje
            glTranslatef32(0, (12 + sway) * UNIT, 0);
            part(0, 0, 0, 14, 10, 14, 46, TILE_GEM, dark);
            part(0, 10, 0, 21, 20, 21, 32, TILE_GEM, c);
            part(0, 30, 0, 21, 11, 21, 18, TILE_GEM, c);
            part(0, 8, 20, 14, warning ? 12 : 5, 2, 32, TILE_DARK, WHITE);
            eyes(9, 26, 21, 3, eye);
            break;
        case MOB_TOLLMAN: // Tócsa ÚR, tányérsapkában
            part(0, 0, 0, 30 + sway, 12, 28, 29, TILE_PLAIN, c);
            part(0, 12, 0, 25, 18, 23, 21, TILE_PLAIN, gfx_mix(c, WHITE, 5));
            part(0, 29, 2, 20, 4, 20, 32, TILE_CLOTH, RGB15(5, 7, 18));
            part(0, 33, 0, 17, 9, 16, 37, TILE_CLOTH, RGB15(6, 9, 23));
            part(0, 34, 17, 4, 5, 2, 20, TILE_GEM, RGB15(31, 26, 6));
            part(13, 7, 24, 3, 3, 8, 12, TILE_PLAIN, RGB15(31, 15, 3)); // A répa
            eyes(9, 17, 23, 3, eye);
            break;
        case MOB_GANDER: // Gúnár, nyakkendőben
            for (int i = -1; i <= 1; i += 2)
            {
                part(i * 8, 0, 2 + i * sway, 5, 12, 7, 20, TILE_PLAIN, RGB15(31, 16, 3));
                part(i * (warning ? 28 : 19), 16, -2, warning ? 12 : 3, 14, 16, 22, TILE_SNOW, c);
            }
            part(0, 11, -2, 17, 23, 23, 23, TILE_SNOW, c);
            part(0, 28, 15, 6, 34, 6, 24, TILE_SNOW, c);
            part(0, 60, 18, 9, 13, 10, 24, TILE_SNOW, c);
            part(0, 62, 31, 5, 5, 8, 20, TILE_PLAIN, RGB15(31, 16, 3));
            part(0, 22, 23, 3, 13, 1, 12, TILE_CLOTH, RGB15(28, 4, 6));
            eyes(7, 67, 25, 2, warning ? RGB15(31, 4, 3) : RGB15(2, 2, 3));
            break;
        default: // A Záróra: leeresztett redőny, fölötte az utolsó óra
            part(0, 0, 0, 34, 58, 17, 28, TILE_CLOTH, dark);
            part(0, 6, 16, 23, 38, 3, 30, TILE_PLATE, c);
            part(0, 56, 0, 22, 24, 13, 26, TILE_PLATE, c);
            gfx_glow(true);
            part(0, 59, 13, 11, 17, 2, 28, TILE_PLAIN, RGB15(31, 29, 20));
            part(0, 67, 16, 1, 8, 1, 32, TILE_PLAIN, 0);
            part(3, 67, 16, 4, 2, 1, 32, TILE_PLAIN, 0);
            gfx_glow(false);
            for (int i = -1; i <= 1; i += 2)
                part(i * 42, warning ? 30 : 12, 8, 8, 36, 9, 36, TILE_PLATE, dark);
            part(-42, warning ? 60 : -2, 14, 3, 20, 3, 32, TILE_BLADE, RGB15(31, 25, 8)); // Kulcs
            eyes(16, 50, 17, 3, eye);
            break;
    }
}

static const struct { rgb color; int size; } looks[HALL_COUNT] = {
    { RGB15(27, 15, 29), 150 }, { RGB15(27, 21, 20), 160 }, { RGB15(15, 26, 31), 150 },
    { RGB15(10, 25, 28), 165 }, { RGB15(29, 14, 7), 165 },  { RGB15(22, 18, 31), 170 },
    { RGB15(15, 28, 9), 175 },  { RGB15(30, 30, 29), 175 }, { RGB15(25, 9, 13), 235 },
    { RGB15(31,20,7),180 }, { RGB15(12,31,24),195 }, { RGB15(25,13,31),210 },
};

static void scale(int kind)
{
    int size = FX_ONE * looks[hall_index(kind)].size / 100;
    glScalef32(size, size, size);
}

int hall_boss_height(int kind)
{
    static const uint8_t tops[HALL_COUNT] = { 56, 50, 70, 52, 58, 58, 46, 76, 84, 65, 53, 76 };
    return tops[hall_index(kind)] * looks[hall_index(kind)].size / 100;
}

void hall_boss_shape(const ArenaMob *m, int frame)
{
    rgb color = looks[hall_index(m->kind)].color;
    if (m->warning && (frame & 8))
        color = gfx_mix(color, DANGER, 14);
    scale(m->kind);
    shape(m->kind, color, m->warning, frame);
}

void hall_shield_draw(const ArenaMob *m, int32_t x, int32_t y, int32_t z)
{
    glPolyFmt(FLAT(9, 46));
    glPushMatrix();
    gfx_translate(x, y, z);
    gfx_glow(true);
    scale(m->kind);
    part(0, 0, 0, 44, 88, 44, 20, TILE_GEM, RGB15(14, 24, 31));
    gfx_glow(false);
    glPopMatrix(1);
}
