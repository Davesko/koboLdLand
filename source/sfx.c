#include "sfx.h"

#include <nds.h>

#include "fx.h"

#define RATE  11025
#define TOTAL 42000

// Zaj és hang keveréke. A hang from-ról to-ra csúszik (Hz), a zajt a smooth tompítja.
typedef struct
{
    uint16_t length, from, to;
    uint8_t noise, smooth, volume;
} Recipe;

static const Recipe recipes[SFX_COUNT] = {
    [SFX_SWING] = { 1500, 420, 140, 26, 2, 60 },  [SFX_SHOT] = { 1900, 1300, 260, 18, 1, 70 },
    [SFX_CAST] = { 3200, 260, 900, 8, 2, 66 },    [SFX_HIT] = { 1500, 240, 70, 18, 3, 90 },
    [SFX_CRIT] = { 2600, 700, 60, 20, 2, 110 },   [SFX_BOOM] = { 8000, 130, 30, 24, 5, 120 },
    [SFX_ZAP] = { 3600, 1900, 300, 22, 0, 84 },   [SFX_ICE] = { 3400, 2100, 1500, 6, 0, 64 },
    [SFX_BLESS] = { 6000, 520, 1040, 0, 0, 64 },  [SFX_READY] = { 1500, 1180, 1180, 0, 0, 60 },
    [SFX_DODGE] = { 2200, 300, 1500, 14, 2, 64 }, [SFX_HURT] = { 2200, 330, 110, 12, 2, 84 },
};

static int8_t samples[TOTAL] __attribute__((aligned(32)));
static int starts[SFX_COUNT];

void sfx_init(void)
{
    uint32_t seed = 77;
    int at = 0;
    for (int id = 0; id < SFX_COUNT; id++)
    {
        const Recipe *r = &recipes[id];
        starts[id] = at;
        uint32_t phase = 0;
        int noise = 0;
        for (int i = 0; i < r->length && at < TOTAL; i++)
        {
            int hz = r->from + (r->to - r->from) * i / r->length;
            if (id == SFX_BLESS) // Három lépcsőben emelkedő hang
                hz = i < 2000 ? 523 : i < 4000 ? 659 : 784;
            phase += hz * 32768 / RATE;
            seed = seed * 1664525 + 1013904223;
            noise += ((int)(seed >> 24) - 128 - noise) >> r->smooth;
            int tone = sinLerp(phase & 32767) >> 5; // -128..128
            int env = i < 40 ? i * 6 : 255 * (r->length - i) / r->length;
            int value = (tone * (32 - r->noise) + noise * r->noise) / 32 * env / 256;
            samples[at++] = value > 127 ? 127 : value < -127 ? -127 : value;
        }
        at = (at + 3) & ~3; // A hangegység négyes határt vár
    }
    DC_FlushRange(samples, sizeof(samples));
    soundEnable();
}

void sfx_play(SfxId id, int32_t distance)
{
    int volume = recipes[id].volume;
    if (distance > FX(2))
        volume = volume * (FX(14) - distance) / FX(12);
    if (volume > 4)
        soundPlaySample(samples + starts[id], SoundFormat_8Bit, recipes[id].length, RATE, volume,
                        64, false, 0);
}

void sfx_sing(int beat)
{
    // Ötfokú sor: ugyanaz a hang más sebességgel lejátszva.
    static const uint16_t rates[] = { 7350, 8250, 9187, 11025, 12250, 11025, 9187, 8250 };
    soundPlaySample(samples + starts[SFX_READY], SoundFormat_8Bit, recipes[SFX_READY].length, rates[beat & 7], 100,
                    64, false, 0);
}
