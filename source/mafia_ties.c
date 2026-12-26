#include "mafia_ties.h"

MafiaTies ties_mine;

const char *family_name(int family)
{
    static const char *const names[FAMILIES] = { "A Csendes Kéz", "Az Olajos Kanál", "A Selyemzokni" };
    return (unsigned)family < FAMILIES ? names[family] : "";
}

const char *family_rank(int trust)
{
    return trust <= TRUST_FEUD ? "Ellenség" : trust < 0 ? "Gyanús" : trust < 20 ? "Idegen" : trust < TRUST_FRIEND ? "Ismerős"
           : trust < 85 ? "Barát" : "Családtag";
}

int ties_rival(int family) { return (family + 1) % FAMILIES; }

static int8_t bound(int v) { return v < -100 ? -100 : v > 100 ? 100 : v; }

void ties_shift(MafiaTies *t, int family, int by)
{
    int rival = ties_rival(family);
    t->trust[family] = bound(t->trust[family] + by);
    // Amit az egyiknek teszel, azt a másik is megjegyzi. Magától viszont senki sem üzen hadat.
    int other = bound(t->trust[rival] - by / 2);
    if (by < 0 || t->trust[rival] <= TRUST_FEUD || other > TRUST_FEUD)
        t->trust[rival] = other;
}

void ties_join(MafiaTies *t, int family)
{
    int rival = ties_rival(family);
    t->trust[family] = 100;
    if (t->trust[rival] > TRUST_FEUD - 10)
        t->trust[rival] = TRUST_FEUD - 10;
}

uint8_t ties_bits(const MafiaTies *t)
{
    uint8_t bits = 0;
    for (int f = 0; f < FAMILIES; f++)
    {
        bool guarded = t->guard && t->guard_of == f;
        // Akinek a riválisa csomagot bízott rám, az a csomagért jön.
        bool robbed = t->job.type == JOB_CARRY && f == ties_rival(t->job_of);
        if ((t->trust[f] <= TRUST_FEUD || robbed) && !guarded)
            bits |= 1 << f;
        else if (guarded || t->trust[f] >= TRUST_FRIEND)
            bits |= 8 << f;
    }
    return bits;
}

int ties_guard_price(int level) { return 60 + level * 10; }
int ties_gift_price(int level) { return 40 + level * 6; }
int ties_peace_price(const MafiaTies *t, int family, int level)
{
    int trust = t->trust[family];
    return trust >= 0 ? 0 : (100 + level * 14) * (100 - trust) / 100;
}

void ties_clean(MafiaTies *t)
{
    for (int f = 0; f < FAMILIES; f++)
        t->trust[f] = bound(t->trust[f]);
    job_clean(&t->job);
    if (t->job_of >= FAMILIES)
    {
        t->job_of = 0;
        t->job = (Job){ 0 };
    }
    if (t->guard_of >= FAMILIES || t->guard > 240)
        t->guard = t->guard_of = 0;
}
