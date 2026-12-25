#include "weather.h"

#include "gfx.h"
#include "load.h"
#include "regions.h"
#include "rng.h"

typedef enum { FINE, RAIN, SNOW, SAND, ASH, GALE } Kind;

enum { SPELL = 60 * 75, DROPS = 48 }; // Ennyi képkockánként dönt újra
static Kind kind;
static int strength, clock_left, frame; // strength: 0-31
static bool wanted;
static uint32_t seed = 77;

static Kind usual(int mood)
{
    switch (mood)
    {
        case MOOD_CLEAR: case MOOD_NIGHT: case MOOD_JUNGLE: return RAIN;
        case MOOD_ICE: case MOOD_BLACK: return SNOW;
        case MOOD_DESERT: return SAND;
        case MOOD_FIRE: case MOOD_LAVA: case MOOD_ASHTRAY: return ASH;
        case MOOD_GOLD: return GALE;
        default: return FINE;
    }
}

void weather_update(int mood, bool inside)
{
    frame++;
    if (--clock_left <= 0)
    {
        seed = seed * 1664525u + 1013904223u;
        clock_left = SPELL / 2 + (seed >> 8) % SPELL;
        wanted = (seed >> 24) % 3 == 0; // Háromból egyszer rossz az idő
    }
    Kind here = usual(mood);
    bool on = wanted && !inside && here == kind && here != FINE;
    if (frame % 6 == 0)
        strength += on ? strength < 31 : -(strength > 0);
    if (inside)
        strength = 0;
    if (!strength)
        kind = here;
}

bool weather_foul(void) { return wanted; }

void weather_follow(bool foul)
{
    wanted = foul;
    clock_left = SPELL;
}

rgb weather_tint(rgb color)
{
    static const rgb tints[] = { 0, RGB15(13, 16, 19), RGB15(24, 27, 29), RGB15(27, 21, 12), RGB15(11, 8, 8), RGB15(23, 19, 13) };
    return kind == FINE ? color : gfx_mix(color, tints[kind], strength * 5 / 8);
}

void weather_draw(void)
{
    static const struct { rgb color; int8_t side; int16_t fall, tall, wide; uint8_t alpha; } looks[] = {
        { 0 },
        { RGB15(22, 26, 31), 14, 600, 1900, 44, 20 },
        { RGB15(31, 31, 31), 60, 120, 220, 130, 31 },
        { RGB15(31, 26, 15), 127, 40, 110, 900, 17 },
        { RGB15(17, 13, 13), 30, 70, 170, 100, 28 },
        { RGB15(31, 19, 4), 110, 90, 130, 130, 31 },
    };
    if (!strength || kind == FINE)
        return;
    const int box = FX(4.5); // Ekkora kocka ismétlődik a kobold körül
    int count = DROPS * strength / 31 * (40 - load_ease()) / 40;
    glPolyFmt(POLY_ALPHA(looks[kind].alpha) | POLY_CULL_NONE | POLY_ID(60));
    gfx_glow(true);
    gfx_color(looks[kind].color, 31);
    glBegin(GL_QUADS);
    for (int i = 0; i < count; i++)
    {
        uint32_t h = (uint32_t)(i + 1) * 2654435761u;
        int32_t x = (int32_t)(h % box) + frame * looks[kind].side, y = (int32_t)(h / 7 % box) - frame * looks[kind].fall;
        int32_t z = (int32_t)(h / 49 % box);
        // A világhoz rögzítve esik, nem a kobolddal mozog.
        x = ((x - gfx_origin[0]) % box + box) % box - box / 2;
        y = (y % box + box) % box - FX(1);
        z = ((z - gfx_origin[2]) % box + box) % box - box / 2;
        int32_t wide = looks[kind].wide, tall = looks[kind].tall;
        gfx_uv(TILE_PLAIN, 8, 8);
        glVertex3v16((x - wide) >> 1, y >> 1, z >> 1);
        glVertex3v16((x + wide) >> 1, y >> 1, z >> 1);
        glVertex3v16((x + wide) >> 1, (y + tall) >> 1, z >> 1);
        glVertex3v16((x - wide) >> 1, (y + tall) >> 1, z >> 1);
        gfx_count++;
    }
    glEnd();
    gfx_glow(false);
}
