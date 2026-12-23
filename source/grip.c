#include "grip.h"

#include "content.h"
#include "fx.h"
#include "kobold.h"
#include "net_party.h"

#define DEG(a) ((a) * 32768 / 360)
#define UPPER (5 * GRIP_ONE) // Felkar és alkar a tenyér közepéig
#define LOWER (6 * GRIP_ONE)

// Egy testtartás. Hely Box-egységben, szög fokban.
typedef struct
{
    int8_t x, y, z;
    int16_t pitch, yaw, twist; // pitch: 90 előre, 180 lefelé
    int8_t lx, ly, lz;         // A szabad bal kéz
    int8_t both;               // Nem 0: a bal kéz is a nyélen, ennyivel a jobb fölött
    int8_t body, lean;
} Key;

enum { IDLE, WOUND, HIT, END, KEYS };

typedef enum { SLASH, CHOP, STAB, FLICK, STAFF, SLAM, HEAVE, THRUST, SHOOT, BRACE, HURL, THROW, FIST, STYLES } Style;

static const Key keys[STYLES][KEYS] = {
    [SLASH] = { // Kard: a válla mögül átlósan
        { -10, 6, 5,   48, -14, 0,   9, 5, 3,   0,   0, 0 },
        { -12, 18, -3, -50, 40, 0,   7, 11, 9,  0, -38, -4 },
        { -4, 9, 13,   92, 25, 0,   10, 8, -3, 0,  26, 8 },
        { 2, 7, 11,    98, 60, 0,   11, 8, -4, 0,  40, 8 },
    },
    [CHOP] = { // Balta, buzogány: a feje fölül egyenesen le
        { -10, 6, 5,   30, -14, 0,   9, 5, 3,   0,   0, 0 },
        { -11, 20, -1, -70, 10, 0,   7, 12, 9,  0, -28, -8 },
        { -6, 9, 13,   90, 8, 0,    10, 8, -3, 0,  20, 12 },
        { -4, 7, 12,   96, 14, 0,   10, 8, -3, 0,  24, 12 },
    },
    [STAB] = { // Tőr: csípőtől hátrahúz, aztán döf
        { -9, 7, 7,    70, 16, 0,    9, 7, 6,   0,  -8, 2 },
        { -12, 9, -6,  84, 4, 0,     6, 12, 10, 0, -48, 4 },
        { -4, 12, 15,  90, 6, 0,     9, 8, -4,  0,  38, 8 },
        { -5, 11, 14,  92, 6, 0,     9, 8, -4,  0,  34, 8 },
    },
    [FLICK] = { // Pálca
        { -9, 8, 7,    42, 0, 0,     9, 5, 3,   0,   0, 0 },
        { -12, 20, 1,  -8, 20, 0,    8, 12, 9,  0, -24, -5 },
        { -5, 13, 14,  88, 4, 0,     10, 8, -2, 0,  24, 5 },
        { -5, 12, 14,  100, 4, 0,    10, 8, -2, 0,  24, 5 },
    },
    [STAFF] = { // Bot: földre támasztva, töltéskor két kézzel a magasba
        { -11, 10, 6,  6, -40, 0,    9, 5, 3,   0,   0, 0 },
        { -6, 18, 6,   -16, 70, 0,   6, 13, 8,  -5, -18, -6 },
        { -3, 13, 12,  62, 10, 0,    8, 10, 8,  -5, -4, 8 },
        { -4, 12, 11,  56, 10, 0,    8, 10, 8,  -5, -4, 6 },
    },
    [SLAM] = { // Totem: felemeli, és a földbe vágja
        { -11, 10, 6,  4, -40, 0,    9, 5, 3,   0,   0, 0 },
        { -6, 20, 5,   -12, 70, 0,   6, 14, 8,  -6, -16, -8 },
        { -2, 9, 11,   6, 0, 0,      8, 10, 8,  5,  -8, 10 },
        { -3, 9, 11,   2, 0, 0,      8, 10, 8,  5,  -8, 8 },
    },
    [HEAVE] = { // Pöröly: a vállán nyugszik, kétkezes ütés
        { -5, 11, 8,   -28, 60, 0,   5, 8, 8,   -4, -12, 0 },
        { -7, 18, 1,   -78, 24, 0,   5, 15, 6,  -4, -36, -10 },
        { -3, 9, 11,   88, 6, 0,     5, 8, 10,  -4, 0, 16 },
        { -2, 8, 10,   94, 6, 0,     5, 7, 10,  -4, 4, 16 },
    },
    [THRUST] = { // Lándzsa: hosszan hátra, aztán előre
        { -11, 10, 6,  8, -30, 0,    9, 5, 3,   0,   0, 0 },
        { -12, 16, -5, 62, 8, 0,     5, 12, 10, 0, -52, 4 },
        { -3, 12, 7,   91, 6, 0,     5, 11, 12, 4, -10, 10 },
        { -4, 11, 6,   92, 6, 0,     5, 11, 12, 4, -10, 8 },
    },
    [SHOOT] = { // Íj: a markolata a bal kézben, a jobb a húrt fogja
        { 12, 12, 7,   24, 90, -90,  0, 0, 0,   0,  -8, 0 },
        { 5, 16, 14,   66, 90, -90,  0, 0, 0,   0, -52, -3 },
        { 5, 16, 14,   66, 90, -90,  0, 0, 0,   0, -52, -3 },
        { 7, 15, 13,   52, 90, -90,  0, 0, 0,   0, -40, -1 },
    },
    [BRACE] = { // Számszeríj: vállhoz szorítja, a visszarúgás megemeli
        { -7, 9, 7,    48, 8, 0,     5, 9, 9,   5, -22, 0 },
        { -9, 16, 5,   74, 6, 0,     5, 13, 11, 5, -36, 3 },
        { -9, 18, 2,   54, 6, 0,     5, 13, 9,  5, -38, -8 },
        { -9, 16, 4,   68, 6, 0,     5, 13, 10, 5, -36, 0 },
    },
    [HURL] = { // Gömb: a tenyere fölött lebeg
        { -10, 9, 7,   0, 0, 0,      9, 5, 3,   0,   0, 0 },
        { -12, 19, 1,  0, 0, 0,      10, 15, 6, 0, -22, -8 },
        { -4, 13, 14,  50, 0, 0,     10, 9, -3, 0,  30, 8 },
        { -5, 12, 14,  40, 0, 0,     10, 9, -3, 0,  26, 6 },
    },
    [THROW] = { // Dobókorong: hátrafordulva lendíti
        { -11, 6, 4,   100, -20, 0,  9, 5, 3,   0,   0, 0 },
        { -12, 12, -7, 100, 190, 0,  7, 12, 9,  0, -60, 2 },
        { -5, 12, 15,  90, 0, 0,     10, 9, -4, 0,  44, 8 },
        { -3, 11, 14,  90, 0, 0,     10, 9, -4, 0,  44, 6 },
    },
    [FIST] = { // Üres kéz
        { -10, 5, 3,   90, 0, 0,     10, 5, 3,  0,   0, 0 },
        { -11, 12, -5, 90, 0, 0,     7, 12, 9,  0, -40, 0 },
        { -4, 13, 14,  90, 0, 0,     10, 9, -3, 0,  34, 6 },
        { -4, 12, 13,  90, 0, 0,     10, 9, -3, 0,  30, 6 },
    },
};

static Style style_of(int kind)
{
    switch (kind)
    {
        case KIND_SWORD: return SLASH;
        case KIND_AXE: case KIND_MACE: return CHOP;
        case KIND_DAGGER: return STAB;
        case KIND_WAND: return FLICK;
        case KIND_STAFF: return STAFF;
        case KIND_TOTEM: return SLAM;
        case KIND_HAMMER: return HEAVE;
        case KIND_SPEAR: return THRUST;
        case KIND_BOW: return SHOOT;
        case KIND_CROSSBOW: return BRACE;
        case KIND_ORB: return HURL;
        case KIND_CHAKRAM: return THROW;
        default: return FIST;
    }
}

static V3 add(V3 a, V3 b) { return (V3){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static V3 sub(V3 a, V3 b) { return (V3){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static int32_t dot(V3 a, V3 b) { return fx_mul(a.x, b.x) + fx_mul(a.y, b.y) + fx_mul(a.z, b.z); }
static V3 times(V3 a, int32_t k) { return (V3){ fx_mul(a.x, k), fx_mul(a.y, k), fx_mul(a.z, k) }; }
static int32_t size(V3 a) { return fx_length(fx_length(a.x, a.y), a.z); }
static int32_t root(int32_t v) { return v > 0 ? (int32_t)fx_sqrt_int((uint32_t)v << 12) : 0; }

V3 grip_turn(V3 v, int yaw)
{
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    return (V3){ fx_mul(v.x, c) + fx_mul(v.z, s), v.y, fx_mul(v.z, c) - fx_mul(v.x, s) };
}

static V3 tilt(V3 v, int pitch) // A keresztirányú tengely körül
{
    int32_t s = sinLerp(pitch), c = cosLerp(pitch);
    return (V3){ v.x, fx_mul(v.y, c) - fx_mul(v.z, s), fx_mul(v.y, s) + fx_mul(v.z, c) };
}

V3 grip_point(const Grip *g, V3 v)
{
    return add(g->at, grip_turn(tilt(grip_turn(v, g->twist), g->pitch), g->yaw));
}

static int mix(int a, int b, int t) { return a + (b - a) * t / GRIP_PULL; }

static V3 blend(V3 a, V3 b, int t) { return (V3){ mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t) }; }

static void take(Grip *g, const Key *k, bool busy)
{
    g->at = (V3){ k->x * GRIP_ONE, k->y * GRIP_ONE, k->z * GRIP_ONE };
    g->pitch = DEG(k->pitch);
    g->yaw = DEG(k->yaw);
    g->twist = DEG(k->twist);
    g->body = DEG(k->body);
    g->lean = DEG(k->lean);
    g->left = k->both && !busy ? grip_point(g, (V3){ 0, k->both * GRIP_ONE, 0 })
                               : (V3){ k->lx * GRIP_ONE, k->ly * GRIP_ONE, k->lz * GRIP_ONE };
    if (busy && k->ly < 8) // A pajzs alja ne érjen a földbe
        g->left.y = 8 * GRIP_ONE;
}

static void merge(Grip *g, const Grip *to, int t)
{
    g->at = blend(g->at, to->at, t);
    g->left = blend(g->left, to->left, t);
    g->pitch = mix(g->pitch, to->pitch, t);
    g->yaw = mix(g->yaw, to->yaw, t);
    g->twist = mix(g->twist, to->twist, t);
    g->body = mix(g->body, to->body, t);
    g->lean = mix(g->lean, to->lean, t);
}

static void between(Grip *g, const Key *a, const Key *b, bool busy, int t)
{
    Grip to = *g;
    take(g, a, busy);
    take(&to, b, busy);
    merge(g, &to, t);
    // Amíg mindkét keze a nyélen van, ott is marad.
    if (a->both && b->both && !busy)
        g->left = grip_point(g, (V3){ 0, mix(a->both * GRIP_ONE, b->both * GRIP_ONE, t), 0 });
}

// Lassan indul, a végén is lassul.
static int ease(int t) { return t * t * (3 * GRIP_PULL - 2 * t) / (GRIP_PULL * GRIP_PULL); }

void grip_pose(Grip *g, int kind, bool busy, const KoboldPose *pose, int frame)
{
    Style style = style_of(kind);
    const Key *key = keys[style];
    *g = (Grip){ 0 };
    int full = pose->charge < HOLD_FRAMES ? pose->charge : HOLD_FRAMES;
    if (pose->attack)
    {
        enum { RAISE = 3, STRIKE = 8, FOLLOW = 11 };
        int t = ATTACK_FRAMES - pose->attack;
        int from = fx_clamp(pose->wound, 0, HOLD_FRAMES) * GRIP_PULL / HOLD_FRAMES;
        if (t < RAISE) // Onnan folytatja, ameddig a töltés eljutott
        {
            g->pull = mix(from, GRIP_PULL, t * GRIP_PULL / RAISE);
            between(g, &key[IDLE], &key[WOUND], busy, ease(g->pull));
        }
        else
        {
            g->loosed = t < 15 && (t < FOLLOW || !full);
            if (t < STRIKE)
                between(g, &key[WOUND], &key[HIT], busy, (t - RAISE + 1) * GRIP_PULL / (STRIKE - RAISE));
            else if (t < FOLLOW)
                between(g, &key[HIT], &key[END], busy, (t - STRIKE + 1) * GRIP_PULL / (FOLLOW - STRIKE));
            else
            {
                // Vissza a nyugalomba, vagy ha már a következőt tölti, abba.
                Grip next = *g;
                int back = ease((t - FOLLOW + 1) * GRIP_PULL / (ATTACK_FRAMES - FOLLOW));
                between(&next, &key[IDLE], &key[WOUND], busy, ease(full * GRIP_PULL / HOLD_FRAMES));
                take(g, &key[END], busy);
                merge(g, &next, back);
                g->pull = full * back / HOLD_FRAMES;
            }
        }
    }
    else
    {
        g->pull = full * GRIP_PULL / HOLD_FRAMES;
        between(g, &key[IDLE], &key[WOUND], busy, ease(g->pull));
        g->ready = pose->charge >= HOLD_FRAMES && pose->charge < HOLD_FRAMES + PERFECT_FRAMES;
        // Felhúzva remeg a keze az erőtől.
        if (full == HOLD_FRAMES)
            g->at.y += sinLerp((frame * 3000) & 32767) / 48;
    }

    // Járás és lélegzés. Töltés közben lefogja a karját.
    int calm = pose->attack ? 0 : GRIP_PULL - g->pull;
    int32_t swing = fx_mul(sinLerp(pose->stride), pose->moving * 20) * calm / GRIP_PULL;
    int32_t breath = sinLerp((frame * 180) & 32767) * (31 - pose->moving) / 31 / 40;
    V3 sway = { 0, breath, -swing / 2 };
    g->at = add(g->at, sway);
    g->left = add(g->left, (V3){ 0, breath, key[IDLE].both || style == SHOOT ? -swing / 2 : swing });
    g->right = g->at;

    if (style == SHOOT)
    {
        // Hova ér a húr nyugalomban, és mennyivel hátrébb felhúzva. A
        // weapons.c íja ugyanezzel számol: 6 és 20 egység, 5/8-os méretben.
        // Előbb maga elé hozza és a húrhoz nyúl, csak utána húz.
        enum { NOCK = 18 };
        if (g->pull)
            g->at.x = mix(key[IDLE].x * GRIP_ONE, key[WOUND].x * GRIP_ONE, fx_clamp(g->pull * 2, 0, GRIP_PULL));
        int hold = g->loosed ? 0 : fx_clamp((g->pull - 4) * GRIP_PULL / (NOCK - 4), 0, GRIP_PULL);
        int reach = g->loosed ? 0 : fx_clamp((g->pull - NOCK) * GRIP_PULL / (GRIP_PULL - NOCK), 0, GRIP_PULL);
        V3 nock = grip_point(g, (V3){ 0, 0, -(6 * GRIP_ONE + reach * 20 * GRIP_ONE / GRIP_PULL) * 5 / 8 });
        V3 rest = { -10 * GRIP_ONE, 5 * GRIP_ONE + breath, 3 * GRIP_ONE + swing };
        g->left = g->at;
        if (g->loosed) // Lövés után a keze hátracsapódik
        {
            int t = ATTACK_FRAMES - pose->attack;
            V3 back = { -9 * GRIP_ONE, 16 * GRIP_ONE, -5 * GRIP_ONE };
            g->right = t < 10 ? back : blend(back, rest, (t - 9) * GRIP_PULL / 6);
        }
        else
            g->right = blend(rest, nock, hold);
        g->pull = reach;
    }
    else if (g->loosed)
        g->pull = 0;
    g->loosed &= style == SHOOT || style == BRACE || style == THROW || style == HURL;

    if (pose->riding || pose->swimming)
    {
        // Két keze kell máshoz: a fegyver a hátára kerül.
        g->stowed = true;
        g->loosed = g->ready = false;
        g->pull = 0;
        g->body = g->lean = 0;
        g->at = (V3){ 5 * GRIP_ONE, 7 * GRIP_ONE, -7 * GRIP_ONE };
        g->pitch = DEG(38);
        g->yaw = DEG(-90);
        g->twist = DEG(90);
        int32_t paddle = sinLerp((frame * 360) & 32767) / 3;
        V3 rein = { 4 * GRIP_ONE, 9 * GRIP_ONE + breath, 9 * GRIP_ONE };
        V3 stroke = { 10 * GRIP_ONE, 14 * GRIP_ONE, 7 * GRIP_ONE };
        g->left = pose->riding ? rein : stroke;
        g->right = g->left;
        g->right.x = -g->right.x;
        if (!pose->riding)
        {
            g->left.z += paddle;
            g->right.z -= paddle;
        }
    }
}

// --- Karok -------------------------------------------------------------------

static Bone bone(V3 from, V3 to)
{
    V3 d = sub(to, from);
    Bone b = { .from = from, .length = size(d) };
    b.angle = fx_heading(-d.z, -d.y);
    b.roll = fx_heading(d.x, fx_length(d.y, d.z));
    return b;
}

void grip_arm(V3 shoulder, V3 hand, V3 elbow, Bone out[2])
{
    V3 d = sub(hand, shoulder);
    int32_t far = size(d);
    if (far < GRIP_ONE)
        far = GRIP_ONE;
    int32_t upper = UPPER, lower = LOWER;
    if (far > upper + lower - 32) // Ha nem ér el odáig, nyúlik
    {
        upper = (far + 32) * UPPER / (UPPER + LOWER);
        lower = far + 32 - upper;
    }
    V3 way = { (d.x * FX_ONE) / far, (d.y * FX_ONE) / far, (d.z * FX_ONE) / far };
    // A koszinusztétel adja, hol van a könyök a váll és a kéz közt.
    int32_t along = (fx_mul(far, far) + fx_mul(upper, upper) - fx_mul(lower, lower)) * 2048 / far;
    along = fx_clamp(along, -upper, upper);
    int32_t out_by = root(fx_mul(upper, upper) - fx_mul(along, along));
    V3 side = sub(elbow, times(way, dot(elbow, way)));
    int32_t wide = size(side);
    if (wide < 64)
        side = (V3){ 0, -FX_ONE, 0 }, wide = FX_ONE;
    side = (V3){ (side.x * FX_ONE) / wide, (side.y * FX_ONE) / wide, (side.z * FX_ONE) / wide };
    V3 joint = add(shoulder, add(times(way, along), times(side, out_by)));
    out[0] = bone(shoulder, joint);
    out[1] = bone(joint, hand);
}
