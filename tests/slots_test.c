// A nyerőgépek kifizetése: rövid ellenőrzés, vagy hosszú mérés, ha kap egy számot.

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "slots.h"

static int salt;

static double average(int machine, int mode, int spins, int bonuses[8], double *hits, double *biggest)
{
    double sum = 0;
    int hit = 0;
    Rng rng;
    rng_init(&rng, 77 + machine * 9 + mode + salt * 7919);
    *biggest = 0;
    for (int k = 0; k < spins; k++)
    {
        int bonus;
        uint32_t win = slot_run(machine, mode, rng_next(&rng), &bonus);
        assert(win <= slot_max(machine) && bonus < 8 && !(mode && bonus));
        bonuses[bonus]++;
        sum += win / 100.0;
        hit += win > 0;
        *biggest = win / 100.0 > *biggest ? win / 100.0 : *biggest;
    }
    *hits = 100.0 * hit / spins;
    return sum / spins;
}

int main(int argc, char **argv)
{
    int spins = argc > 1 ? atoi(argv[1]) : 40000;
    salt = argc > 2 ? atoi(argv[2]) : 0; // Párhuzamos méréshez
    for (int m = 0; m < SLOTS; m++)
    {
        int bonuses[8] = { 0 }, none[8] = { 0 };
        double hits, big, mean[8] = { 0 }, base = average(m, 0, spins * 4, bonuses, &hits, &big), all = base;
        printf("%s: alap %.4f, talál %.1f%%, legnagyobb %.0fx\n", slot_name(m), base, hits, big);
        for (int mode = 1; mode <= (m == SLOT_OLYMPUS ? 3 : m == SLOT_RATS ? 2 : 7); mode++)
        {
            mean[mode] = average(m, mode, spins / 4, none, &hits, &big);
            printf("  bónusz %d: %.2fx, 1/%.0f, legnagyobb %.0fx\n", mode, mean[mode], bonuses[mode] ? spins * 4.0 / bonuses[mode] : 0, big);
            all += mean[mode] * bonuses[mode] / (spins * 4.0);
        }
        printf("  összesen %.4f\n", all);
        if (argc < 2)
            assert(all > 0.85 && all < 1.07 && mean[slot_buy_mode(m)] > 80 && mean[slot_buy_mode(m)] < 112);
    }
    // Ugyanabból a magból lépésenként is ugyanaz, és belátható időn belül vége.
    for (uint32_t seed = 1; seed < 3000; seed++)
    {
        SlotGame g;
        int steps = 0, bonus, m = seed % SLOTS, mode = seed % 2;
        uint32_t sum = 0;
        for (slot_begin(&g, m, mode, seed); slot_step(&g); steps++)
            sum += g.gain;
        assert(sum == g.win && g.win == slot_run(m, mode, seed, &bonus) && steps < 700);
    }
    puts("Nyerőgépek: a kifizetés a helyén");
    return 0;
}
