#include "sky.h"
#include "load.h"

#include <nds.h>

#include "gfx.h"
#include "land.h"
#include "landmarks.h"
#include "regions.h"

typedef struct
{
    rgb zenith, horizon, light;
} Phase;

static const Phase phases[4] = {
    { RGB15(13, 14, 25), RGB15(30, 21, 20), RGB15(29, 25, 25) },
    { RGB15(9, 18, 30),  RGB15(22, 28, 31), RGB15(31, 31, 31) },
    { RGB15(13, 7, 21),  RGB15(31, 17, 12), RGB15(31, 23, 19) },
    { RGB15(2, 2, 9),    RGB15(8, 8, 18),   RGB15(12, 13, 21) },
};

// A táj saját színei. A három szám: mennyire nyomják el a napszakot, 0-31.
static const struct { Phase sky; uint8_t zenith,horizon,light; } moods[MOODS] = {
    [MOOD_CLEAR]   = { { 0, 0, 0 }, 0, 0, 0 },
    [MOOD_FIRE]    = { { RGB15(22, 5, 9), RGB15(31, 13, 4), RGB15(31, 25, 21) }, 10, 13, 8 },
    [MOOD_ICE]     = { { RGB15(8, 24, 27), RGB15(19, 23, 31), 0 }, 9, 10, 0 },
    [MOOD_NIGHT]   = { { RGB15(2, 3, 10), RGB15(5, 8, 15), RGB15(14, 16, 25) }, 30, 30, 29 },
    [MOOD_LAVA]    = { { RGB15(8, 2, 4), RGB15(20, 6, 2), RGB15(29, 19, 15) }, 30, 30, 29 },
    [MOOD_BLACK]   = { { RGB15(1, 7, 10), RGB15(5, 10, 17), RGB15(16, 20, 28) }, 30, 30, 29 },
    [MOOD_SMOKE]   = { { RGB15(12, 6, 19), RGB15(20, 14, 26), RGB15(27, 24, 31) }, 31, 31, 31 },
    [MOOD_ASHTRAY] = { { RGB15(5, 3, 4), RGB15(14, 6, 4), RGB15(28, 18, 13) }, 31, 31, 31 },
    [MOOD_GOLD]    = { { RGB15(13, 15, 24), RGB15(31, 21, 11), RGB15(31, 26, 19) }, 14, 20, 14 },
    [MOOD_DESERT]  = { { RGB15(9, 20, 29), RGB15(31, 26, 16), RGB15(31, 30, 25) }, 14, 20, 14 },
    [MOOD_JUNGLE]  = { { RGB15(6, 15, 20), RGB15(13, 25, 21), RGB15(22, 29, 27) }, 22, 24, 20 },
    [MOOD_DEEP]    = { { RGB15(4, 3, 7), RGB15(3, 3, 6), RGB15(25, 23, 26) }, 31, 31, 31 },
    [MOOD_ABYSS]   = { { RGB15(2, 12, 20), RGB15(3, 13, 20), RGB15(17, 26, 30) }, 31, 31, 31 },
    [MOOD_ROOM]    = { { RGB15(6, 5, 9), RGB15(3, 3, 6), RGB15(31, 26, 21) }, 31, 31, 31 },
    [MOOD_CAVE]    = { { RGB15(5, 4, 8), RGB15(2, 2, 4), RGB15(26, 22, 20) }, 31, 31, 31 },
};

#define PHASE_FRAMES (DAY_FRAMES / 4)
#define RADIUS       FX(7.4)
#define SIDES        8

static int day_time;

// A mélység a távolsággal egyenletes (W-puffer), egy lépés negyed mező. A köd
// Az utolsó nyolc mező a terheléshez igazodó ködsáv.
static void fog(void)
{
    glFogShift(10);
    glFogOffset((23 - 8 * load_ease() / 31) * 4);
    for (int i = 0; i < 32; i++)
        glFogDensity(i, i * 4);
    glFogDensity(31, 127);
}

void sky_init(void)
{
    day_time = PHASE_FRAMES;
    fog();
}

void sky_update(void)
{
    day_time = (day_time + 1) % DAY_FRAMES;
}

void sky_set(int phase)
{
    day_time = phase * PHASE_FRAMES;
}

void sky_skip(void)
{
    day_time = (day_time / PHASE_FRAMES + 1) % 4 * PHASE_FRAMES;
}

int sky_phase(void)
{
    return day_time / PHASE_FRAMES;
}

// Lent a köd színébe olvad, így nem látszik a terep széle.
static void mountains(int32_t low, int32_t high, rgb haze, rgb color)
{
    glBegin(GL_QUADS);
    for (int i = 0; i < SIDES; i++)
    {
        int a = i * 32768 / SIDES, b = (i + 1) * 32768 / SIDES;
        v16 ax = fx_mul(sinLerp(a), RADIUS), az = fx_mul(cosLerp(a), RADIUS);
        v16 bx = fx_mul(sinLerp(b), RADIUS), bz = fx_mul(cosLerp(b), RADIUS);
        int u = (i & 1) * 32;
        glColor(haze);
        glTexCoord2t16(inttot16(u), inttot16(127));
        glVertex3v16(ax, low, az);
        glTexCoord2t16(inttot16(u + 32), inttot16(127));
        glVertex3v16(bx, low, bz);
        glColor(color);
        glTexCoord2t16(inttot16(u + 32), inttot16(96));
        glVertex3v16(bx, high, bz);
        glTexCoord2t16(inttot16(u), inttot16(96));
        glVertex3v16(ax, high, az);
    }
    glEnd();
}

// Tájhatáron nem ugrik át a szín, hanem lépésenként átfolyik.
static void ease(int slot, rgb *color)
{
    static rgb shown[3];
    static bool started;
    static uint8_t clock;
    // Kapun átlépve viszont azonnal az új hely fénye kell.
    static int32_t last_x, last_z;
    if (slot == 0)
    {
        if (gfx_origin[0] - last_x > FX(4) || last_x - gfx_origin[0] > FX(4)
            || gfx_origin[2] - last_z > FX(4) || last_z - gfx_origin[2] > FX(4))
            started = false;
        last_x = gfx_origin[0];
        last_z = gfx_origin[2];
    }
    if (!started || (slot == 0 && ++clock % 2 == 0) || (slot && clock % 2 == 0))
    {
        rgb out = 0;
        for (int shift = 0; shift <= 10; shift += 5)
        {
            int from = (shown[slot] >> shift) & 31, to = (*color >> shift) & 31;
            out |= (started ? from + (to > from) - (to < from) : to) << shift;
        }
        shown[slot] = out;
        started |= slot == 2;
    }
    *color = shown[slot];
}

// --- Messziről látszó jelképek a látóhatáron --------------------------------

#define SKYLINE FX(6.4) // A hegyek előtt

typedef struct
{
    int16_t angle_x, angle_z; // A pont iránya, 4.12
    int32_t size;             // Egy mező ezen a távolságon
} Sight;

// Álló trapéz: fél szélesség lent és fent, az alja és a teteje, mezőben.
static void slab(const Sight *s, int x, int low, int high, int bottom, int top, rgb color)
{
    int32_t cx = fx_mul(s->angle_x, SKYLINE), cz = fx_mul(s->angle_z, SKYLINE);
    int32_t sx = s->angle_z, sz = -s->angle_x;
    int a = (x - low) * s->size, b = (x + low) * s->size, c = (x + high) * s->size, d = (x - high) * s->size;
    int y0 = bottom * s->size - FX(0.35), y1 = top * s->size - FX(0.35);
    gfx_uv(TILE_PLAIN, 8, 8);
    glColor(color);
    glVertex3v16(cx + fx_mul(sx, a), y0, cz + fx_mul(sz, a));
    glVertex3v16(cx + fx_mul(sx, b), y0, cz + fx_mul(sz, b));
    glVertex3v16(cx + fx_mul(sx, c), y1, cz + fx_mul(sz, c));
    glVertex3v16(cx + fx_mul(sx, d), y1, cz + fx_mul(sz, d));
}

static void church(int32_t dx, int32_t dz, int far, rgb horizon, int frame)
{
    // Az igazi épület kicsinyítve: ugyanakkorának látszik, de a hegyek elé fér.
    int32_t length = fx_length(dx, dz);
    glPushMatrix();
    glTranslatef32(fx_mul(dx, SKYLINE) / (length >> 12), -FX(0.92), fx_mul(dz, SKYLINE) / (length >> 12));
    int32_t scale = 2 * SKYLINE / (length >> 12);
    glScalef32(scale, scale, scale);
    gfx_haze(horizon, fx_clamp(7 + far / 2, 0, 27));
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(1));
    landmark_draw(PROP_CATHEDRAL, 0, 0, 0, frame, true);
    gfx_haze(0, 0);
    glPopMatrix(1);
}

static void skyline(const Camera *camera, rgb horizon, rgb zenith)
{
    enum { CHURCH, VOLCANO, CIGAR, TREE };
    static struct { int16_t x, z; uint8_t shape, near, far; } sights[] = {
        { 76, 77, CHURCH, 0, 90 }, { 168, 232, VOLCANO, 18, 120 }, { 400, 90, CIGAR, 14, 110 },
        { 400, 250, CIGAR, 14, 110 }, { 212, 425, VOLCANO, 24, 100 }, { 42, 362, TREE, 24, 110 },
    };
    static bool placed;
    for (unsigned i = 0; i < sizeof(sights) / sizeof(sights[0]) && !placed; i++)
        LAND_FIX(sights[i]);
    placed = true;
    int x = gfx_origin[0] >> 12, z = gfx_origin[2] >> 12;
    int32_t church_x = sights[0].x * FX_ONE + FX_ONE / 2, church_z = sights[0].z * FX_ONE + FX_ONE / 2;
    int away = fx_length(church_x - gfx_origin[0], church_z - gfx_origin[2]);
    if (!realm(x, z) && away > CATHEDRAL_NEAR && away < FX(sights[0].far))
        church(church_x - camera->x, church_z - camera->z, away >> 12, horizon, day_time);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(1));
    glBegin(GL_QUADS);
    for (unsigned i = 1; i < sizeof(sights) / sizeof(sights[0]); i++)
    {
        if (realm(x, z) != realm(sights[i].x, sights[i].z))
            continue;
        int32_t dx = (sights[i].x - x) * FX_ONE, dz = (sights[i].z - z) * FX_ONE;
        int far = fx_length(dx, dz) >> 12;
        if (far < sights[i].near || far > sights[i].far)
            continue;
        int16_t angle = fx_heading(dx, dz);
        // Távolabb a látóhatár színébe olvad. A valósnál kétszer nagyobbnak látszik.
        rgb color = gfx_mix(gfx_mix(zenith, 0, 14), horizon, 6 + far * 22 / sights[i].far);
        Sight s = { sinLerp(angle), cosLerp(angle), SKYLINE * 2 / (far + 14) };
        if (sights[i].shape == VOLCANO)
        {
            slab(&s, 0, 18, 5, 0, 13, color);
            slab(&s, 0, 5, 6, 13, 14, gfx_mix(color, RGB15(31, 12, 2), 24));
        }
        else if (sights[i].shape == TREE)
        {
            slab(&s, 0, 3, 2, 0, 9, gfx_mix(color, 0, 6));
            slab(&s, 0, 13, 9, 8, 14, gfx_mix(color, RGB15(31, 15, 3), 12));
            slab(&s, 0, 9, 3, 14, 19, gfx_mix(color, RGB15(31, 19, 4), 12));
        }
        else
        {
            // Óriási, még parázsló csikk
            slab(&s, 0, 3, 3, 0, 15, color);
            slab(&s, 0, 3, 3, 15, 17, gfx_mix(color, RGB15(31, 10, 2), 20));
        }
    }
    glEnd();
}

void sky_draw(const Camera *camera)
{
    // A napszak utolsó negyedében átúszik a következőbe.
    const Phase *now = &phases[day_time / PHASE_FRAMES];
    const Phase *next = &phases[(day_time / PHASE_FRAMES + 1) % 4];
    int left = PHASE_FRAMES - day_time % PHASE_FRAMES;
    int t = left < PHASE_FRAMES / 4 ? 31 - left * 31 / (PHASE_FRAMES / 4) : 0;
    rgb zenith = gfx_mix(now->zenith, next->zenith, t);
    rgb horizon = gfx_mix(now->horizon, next->horizon, t);
    rgb light = gfx_mix(now->light, next->light, t);

    int at=mood(gfx_origin[0]>>12,gfx_origin[2]>>12);
    zenith=gfx_mix(zenith,moods[at].sky.zenith,moods[at].zenith);
    horizon=gfx_mix(horizon,moods[at].sky.horizon,moods[at].horizon);
    light=gfx_mix(light,moods[at].sky.light,moods[at].light);
    ease(0,&zenith);
    ease(1,&horizon);
    ease(2,&light);
    gfx_set_light(light & 31, (light >> 5) & 31, (light >> 10) & 31);
    glClearColor(horizon & 31, (horizon >> 5) & 31, (horizon >> 10) & 31, 31);
    glFogColor(horizon & 31, (horizon >> 5) & 31, (horizon >> 10) & 31, 31);

    if (indoor(gfx_origin[2] >> 12) || at == MOOD_DEEP || at == MOOD_ABYSS)
        return; // Bent, a barlangban és a tenger alatt nincs ég

    glPushMatrix();
    gfx_translate(camera->x, camera->y, camera->z);
    glScalef32(FX(2.4), FX(2.4), FX(2.4)); // A legtávolabbi mező mögé

    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(1));
    glBegin(GL_QUADS);
    for (int i = 0; i < SIDES; i++)
    {
        int a = i * 32768 / SIDES, b = (i + 1) * 32768 / SIDES;
        v16 ax = fx_mul(sinLerp(a), FX(7.7)), az = fx_mul(cosLerp(a), FX(7.7));
        v16 bx = fx_mul(sinLerp(b), FX(7.7)), bz = fx_mul(cosLerp(b), FX(7.7));
        gfx_uv(TILE_PLAIN, 8, 8);
        glColor(horizon);
        glVertex3v16(ax, FX(0.2), az);
        glVertex3v16(bx, FX(0.2), bz);
        glColor(zenith);
        glVertex3v16(bx, FX(4), bz);
        glVertex3v16(ax, FX(4), az);
    }
    glEnd();

    mountains(FX(-1.4), FX(1.4), horizon, gfx_mix(horizon, zenith, 14));
    skyline(camera, horizon, zenith);
    glPopMatrix(1);
}
