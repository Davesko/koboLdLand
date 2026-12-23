// A társak mozgása: ritka, egyenetlenül érkező helyzetekből is egyenletes.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "../source/glide.h"

int main(void)
{
    // Másodpercenként 15 helyzet, hol 3, hol 5 képkockánként, 1/16 mezőre kerekítve.
    Glide g = { 0 };
    int32_t x = 0, z = 0, real = 0, sent = 0;
    int next = 4, slowest = 1 << 30, fastest = 0;
    for (int f = 1; f < 600; f++)
    {
        real += 300;
        if (f == next)
        {
            sent = real >> 8 << 8;
            next += f & 1 ? 3 : 5;
        }
        int32_t before = x;
        glide_step(&g, &x, &z, sent, 0);
        if (f < 60)
            continue;
        int step = x - before;
        slowest = step < slowest ? step : slowest;
        fastest = step > fastest ? step : fastest;
        assert(abs(real - x) < 300 * 14); // Nem marad el
    }
    printf("lepes: %d-%d (valodi 300)\n", slowest, fastest);
    assert(slowest > 120 && fastest < 520);
    // Megállás után pontosan odaér, és ott marad.
    for (int f = 0; f < 30; f++)
        glide_step(&g, &x, &z, sent, 0);
    assert(x == sent && z == 0);
    puts("glide_test OK");
    return 0;
}
