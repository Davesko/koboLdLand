// A fegyvertartás: a kezek elérik a fegyvert, a mozgás nem ugrik, és a töltés
// minden fegyverfajtán látszik.

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "content.h"
#include "fx.h"
#include "grip.h"
#include "kobold.h"
#include "net_party.h"

// Amit a libnds adna. A tesztben lehet lebegőpontos.
int sinLerp(int angle) { return (int)lrint(sin(angle * M_PI / 16384) * FX_ONE); }
int cosLerp(int angle) { return (int)lrint(cos(angle * M_PI / 16384) * FX_ONE); }

static int32_t apart(V3 a, V3 b)
{
    return fx_length(fx_length(a.x - b.x, a.y - b.y), a.z - b.z);
}

static V3 tip(const Grip *g) { return grip_point(g, (V3){ 0, 12 * GRIP_ONE, 0 }); }

static V3 end_of(const Bone *b)
{
    // A csont -y tengelye: előbb roll a z, aztán angle az x tengely körül.
    int32_t down = -fx_mul(b->length, cosLerp(b->roll));
    return (V3){ b->from.x + fx_mul(b->length, sinLerp(b->roll)), b->from.y + fx_mul(down, cosLerp(b->angle)),
                 b->from.z + fx_mul(down, sinLerp(b->angle)) };
}

static void arms(const Grip *g)
{
    for (int side = -1; side <= 1; side += 2)
    {
        Bone b[2];
        V3 shoulder = { side * 8 * GRIP_ONE, 14 * GRIP_ONE, 0 };
        V3 hand = grip_turn(side < 0 ? g->right : g->left, -g->body);
        grip_arm(shoulder, hand, (V3){ side * 2600, -3000, -1500 }, b);
        assert(apart(end_of(&b[0]), b[1].from) < GRIP_ONE / 2);
        assert(apart(end_of(&b[1]), hand) < GRIP_ONE / 2);
        if (b[0].length + b[1].length >= 17 * GRIP_ONE)
            printf("hosszú kar: %d, oldal %d, body %d, y %d\n", (b[0].length + b[1].length) / GRIP_ONE, side, g->body, hand.y / GRIP_ONE);
        assert(b[0].length + b[1].length < 17 * GRIP_ONE); // Nem lesz gumikarja
    }
}

int main(void)
{
    static const int kinds[] = { KIND_ANY, KIND_SWORD, KIND_AXE, KIND_BOW, KIND_DAGGER, KIND_STAFF, KIND_WAND, KIND_MACE,
                                 KIND_SPEAR, KIND_CROSSBOW, KIND_ORB, KIND_TOTEM, KIND_CHAKRAM, KIND_HAMMER };
    for (unsigned k = 0; k < sizeof(kinds) / sizeof(kinds[0]); k++)
        for (int busy = 0; busy < 2; busy++)
        {
            Grip g, last;
            KoboldPose p = { 0 };
            grip_pose(&g, kinds[k], busy, &p, 0);
            Grip idle = last = g;
            for (int c = 1; c <= HOLD_FRAMES; c++) // Töltés
            {
                p.charge = c;
                grip_pose(&g, kinds[k], busy, &p, 0);
                arms(&g);
                assert(apart(g.at, last.at) < 2 * GRIP_ONE);
                last = g;
            }
            assert(g.ready && g.pull == GRIP_PULL);
            assert(apart(g.at, idle.at) + apart(tip(&g), tip(&idle)) > 6 * GRIP_ONE);
            // Elengedve onnan csap, ahol tartott, és a végén visszaér.
            p.wound = p.charge;
            p.charge = 0;
            for (int t = ATTACK_FRAMES; t > 0; t--)
            {
                p.attack = t;
                grip_pose(&g, kinds[k], busy, &p, 0);
                arms(&g);
                assert(apart(g.at, last.at) < 7 * GRIP_ONE);
                last = g;
            }
            p.attack = 0;
            grip_pose(&g, kinds[k], busy, &p, 0);
            assert(apart(g.at, last.at) < GRIP_ONE);
            // Az ütés vége alatt már újra tölthet, akkor sem ugrik.
            p.wound = 0;
            for (int t = ATTACK_FRAMES; t > 0; t--)
            {
                p.attack = t;
                p.charge++;
                grip_pose(&last, kinds[k], busy, &p, 0);
            }
            p.attack = 0;
            p.charge++;
            grip_pose(&g, kinds[k], busy, &p, 0);
            assert(apart(g.at, last.at) < 2 * GRIP_ONE);
            // Nyeregben és úszva a hátán van.
            p = (KoboldPose){ .riding = true };
            grip_pose(&g, kinds[k], busy, &p, 0);
            arms(&g);
            assert(g.stowed && !g.pull);
        }
    // Az íj húrja a jobb kezében van, és tényleg hátrahúzza.
    Grip g;
    KoboldPose p = { .charge = HOLD_FRAMES };
    grip_pose(&g, KIND_BOW, false, &p, 0);
    assert(apart(g.right, g.at) > 14 * GRIP_ONE && g.right.z < g.at.z - 14 * GRIP_ONE);
    assert(!apart(g.left, g.at));
    puts("grip_test rendben");
    return 0;
}
