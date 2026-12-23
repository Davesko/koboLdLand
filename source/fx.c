#include "fx.h"

#ifdef __NDS__
#include <nds/ndstypes.h>
#else
#define ITCM_CODE // A saját gépen futó teszteknél nincs gyors memória
#endif

ITCM_CODE uint32_t fx_sqrt_int(uint32_t value)
{
    uint32_t root = 0;
    if (!value)
        return 0;
    // A legfelső nem nulla bitpártól indul, a kis számok így hamar megvannak.
    for (uint32_t bit = 1u << (30 - (__builtin_clz(value) & ~1)); bit; bit >>= 2)
    {
        if (value >= root + bit)
        {
            value -= root + bit;
            root = (root >> 1) + bit;
        }
        else
            root >>= 1;
    }
    return root;
}

ITCM_CODE int32_t fx_length(int32_t x, int32_t z)
{
    // Az alsó bitek elhagyásával a négyzetösszeg nem csordul túl. Közelre
    // pontosabb, messzire (a világ két vége közt is) durvább osztással.
    int32_t limit = FX(32);
    // Állandóval osztva a fordító eltolást használ, a változóval osztás lassú.
    if (x > -limit && x < limit && z > -limit && z < limit)
    {
        x /= 4;
        z /= 4;
        return (int32_t)fx_sqrt_int((uint32_t)(x * x) + (uint32_t)(z * z)) * 4;
    }
    if (x > FX(700) || x < -FX(700) || z > FX(700) || z < -FX(700))
    {
        x /= 1024;
        z /= 1024;
        return (int32_t)fx_sqrt_int((uint32_t)(x * x) + (uint32_t)(z * z)) * 1024;
    }
    x /= 64;
    z /= 64;
    return (int32_t)fx_sqrt_int((uint32_t)(x * x) + (uint32_t)(z * z)) * 64;
}

int16_t fx_heading(int32_t x, int32_t z)
{
    int32_t ax = x < 0 ? -x : x;
    int32_t az = z < 0 ? -z : z;
    if (ax == 0 && az == 0)
        return 0;

    // Közelítés a kör egy nyolcadán, a hiba 0,3 fok alatt van.
    int32_t small = ax < az ? ax : az;
    int32_t big = ax < az ? az : ax;
    int32_t t = (int32_t)(((int64_t)small << 12) / big);
    int32_t angle = fx_mul(t, 4096 + fx_mul(FX_ONE - t, 1424));

    if (ax > az)
        angle = 8192 - angle;
    if (z < 0)
        angle = 16384 - angle;
    return (int16_t)(x < 0 ? -angle : angle);
}
