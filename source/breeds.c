#include "breeds.h"

static const BreedDef breeds[BREED_COUNT] = {
    [BREED_HORNED] = { "Szarvas", "Szarvasliget", { "Beszél a fákhoz. A fák nem", "kértek belőle." },
        { { "Kemény koponya", "Gyengébb átkok, guruláskor öklel" }, { "Fakoma", "Néha dupla fű, látja a füveket" } } },
    [BREED_SHAGGY] = { "Bozontos", "Dérfalva", { "Fele szőr, fele nyugalom,", "a harmadik fele bolha." },
        { { "Vastag bunda", "+5% élet, kisebb fagysebzés" }, { "Nagy zsebek", "Több hely a táskában" } } },
    [BREED_EARED] = { "Nagyfülű", "Zöldhon", { "Mindent meghall, még azt is,", "amit senki sem mondott." },
        { { "Jó fül", "+2% kritikus, előbb látja az ütést" }, { "Hallgatózó", "Ládák, ritkák, események" } } },
};

const BreedDef *breed_def(int breed) { return &breeds[(unsigned)breed < BREED_COUNT ? breed : BREED_EARED]; }

void breed_stats(int breed, Stats *stats)
{
    int *v = stats->value;
    if (breed == BREED_SHAGGY)
        v[STAT_HP] += v[STAT_HP] / 20;
    if (breed == BREED_EARED)
        v[STAT_CRIT] = v[STAT_CRIT] + 20 > CRIT_MAX ? CRIT_MAX : v[STAT_CRIT] + 20;
}

int breed_ail(int breed, int frames) { return breed == BREED_HORNED ? frames * 85 / 100 : frames; }

int breed_frost(int breed, bool cold, int hurt) { return breed == BREED_SHAGGY && cold ? hurt * 80 / 100 : hurt; }

int breed_sack(int size) { return size / 5 * 5; } // Minden táska öttel osztható

int breed_bag(int breed, int size)
{
    enum { MOST = 40 };
    size += breed == BREED_SHAGGY ? 4 : 0;
    return size > MOST ? MOST : size;
}
