#include "emote.h"

#define GFX_LISTS
#include "gfx.h"

#include "effects.h"
#include "fx.h"
#include "net_party.h"

#define G GRIP_ONE
#define FIRST  (10 * 60) // Ennyi álldogálás után kezd unatkozni
#define BORED  300
#define SMOKES 480
#define REST   540
#define PARTY  (20 * 60) // Ennyi ideig táncol, ha nem mozdul

static bool party;
static int party_left;

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
}

static int wave(int beat, int speed, int size) { return fx_mul(sinLerp(beat * speed & 32767), size); }
static int up(int v) { return v < 0 ? -v : v; }

void emote_pose(const KoboldLook *look, const KoboldPose *pose, Grip *g, EmoteBody *b)
{
    int t = pose->beat, breed = look_breed(look);
    *b = (EmoteBody){ 0 };
    if (pose->emote == EMOTE_NONE)
        return;
    g->stowed = true;
    g->lean = g->body = 0;
    g->left = (V3){ 9 * G, 5 * G, 3 * G };
    g->right = (V3){ -9 * G, 5 * G, 3 * G };
    if (pose->emote == EMOTE_IDLE)
        switch (breed)
        {
            case BREED_HORNED: // Egy fadarabhoz vakarja a szarvát
                g->right = (V3){ -13 * G, 21 * G, 3 * G };
                g->left = (V3){ -11 * G, 15 * G, 5 * G };
                b->tip = 2200 + wave(t, 1500, 1500);
                b->nod = wave(t, 1500, 700);
                b->tilt = 500;
                break;
            case BREED_SHAGGY: // Bolhát keres, megfogja, elengedi
                if (t % 150 < 96)
                {
                    g->right = (V3){ -7 * G + wave(t, 3000, G), 9 * G + wave(t, 2300, G), 6 * G };
                    g->left = (V3){ 10 * G, 25 * G + wave(t, 2700, G), 2 * G };
                    b->tip = -900;
                    b->nod = 1700;
                }
                else // Nézi, ahogy elugrik
                {
                    g->right = (V3){ -8 * G, 14 * G, 9 * G };
                    b->nod = 1200 - (t % 150 - 96) * 60;
                }
                break;
            default: // Belecsavarodik a fülébe
                g->right = (V3){ -3 * G, 13 * G, 8 * G };
                g->left = (V3){ 3 * G, 13 * G, 8 * G };
                b->nod = 1500 + wave(t, 200, 500);
                b->tilt = wave(t, 260, 500);
                break;
        }
    if (pose->emote == EMOTE_SMOKE)
    {
        // Lassan a szájához emeli, tartja, leengedi.
        int turn = t % 160, lift = turn < 30 ? turn : turn < 70 ? 30 : turn < 100 ? 100 - turn : 0;
        g->right = (V3){ (-10 * 30 + 6 * lift) * G / 30, (9 * 30 + 8 * lift) * G / 30, (6 * 30 + 6 * lift) * G / 30 };
        b->nod = turn > 100 ? -900 : 0;
        b->lean = -500;
        if (breed == BREED_SHAGGY) // A pipája a szájában marad, a keze a kazánon
            g->right = (V3){ -4 * G, 14 * G + wave(t, 300, G / 2), 13 * G };
        if (breed == BREED_HORNED && turn > 105) // Vissza a szarvára
            g->right = (V3){ -11 * G, 24 * G, 3 * G };
    }
    if (pose->emote == EMOTE_DANCE)
        switch (breed)
        {
            case BREED_HORNED: // Fejrázás, dobbantás
                b->nod = 1500 + wave(t, 1400, 5000);
                b->lean = 1200;
                b->hop = up(wave(t, 700, 2 * UNIT));
                g->right = (V3){ -12 * G, 22 * G + wave(t, 1400, 3 * G), 5 * G };
                g->left = (V3){ 12 * G, 22 * G + wave(t, 1400, 3 * G), 5 * G };
                b->left = wave(t, 700, 3500);
                b->right = -b->left;
                break;
            case BREED_SHAGGY: // Pörög, a hasát rázza, a karja leng
                b->turn = t * 260;
                b->tilt = wave(t, 1000, 1700);
                b->hop = up(wave(t, 1000, UNIT));
                g->right = (V3){ -15 * G, 15 * G + wave(t, 1000, 5 * G), 0 };
                g->left = (V3){ 15 * G, 15 * G - wave(t, 1000, 5 * G), 0 };
                break;
            default: // Szökdécsel, a karjával és a fülével evez
                b->hop = up(wave(t, 820, 7 * UNIT));
                b->tip = wave(t, 820, 2600);
                b->turn = wave(t, 205, 6000);
                g->right = (V3){ -14 * G, 14 * G + wave(t, 1640, 8 * G), 2 * G };
                g->left = (V3){ 14 * G, 14 * G + wave(t, 1640, 8 * G), 2 * G };
                b->left = b->right = -up(wave(t, 820, 3500));
                break;
        }
}

static void joint(int x, int y, int z, int length)
{
    box(x, y, z, 1, 1, length, 32, TILE_PLAIN, RGB15(31, 30, 26));
    gfx_glow(true);
    box(x, y, z + length, 1, 1, 1, 24, TILE_PLAIN, RGB15(31, 13, 3));
    gfx_glow(false);
}

void emote_body(const KoboldLook *look, const KoboldPose *pose, const Grip *grip)
{
    int t = pose->beat, breed = look_breed(look);
    int hx = grip->right.x / G, hy = grip->right.y / G, hz = grip->right.z / G;
    if (pose->emote == EMOTE_IDLE && breed == BREED_HORNED)
        box(hx, hy - 9 + wave(t, 1500, 2), hz, 2, 20, 2, 32, TILE_LOG, RGB15(26, 20, 13));
    if (pose->emote == EMOTE_IDLE && breed == BREED_SHAGGY && t % 150 >= 96)
    {
        int leap = t % 150 - 96;
        box(hx + leap / 4, hy + 3 + leap - leap * leap / 40, hz + leap / 3, 1, 1, 1, 32, TILE_PLAIN, RGB15(3, 2, 2));
    }
    if (pose->emote == EMOTE_SMOKE && breed != BREED_SHAGGY && !(breed == BREED_HORNED && t % 160 > 105))
        joint(hx + 1, hy + 1, hz + 1, 3);
}

void emote_head(const KoboldLook *look, const KoboldPose *pose)
{
    int breed = look_breed(look);
    if (pose->emote == EMOTE_IDLE && breed == BREED_EARED)
    {
        // Két hosszú fül elöl összehajtva, mint egy takaró.
        rgb skin = look_color(look, LOOK_SKIN), inner = gfx_mix(skin, RGB15(31, 16, 17), 10);
        int breath = wave(pose->beat, 200, 2);
        for (int side = -1; side <= 1; side += 2)
        {
            box(side * 9, -10 + breath / 2, 3, 2, 18, 5, 32, kobold_skin_tile(look), skin);
            box(side * 4, -11 + breath / 2, 9 + (side > 0), 5, 15, 1, 32, TILE_PLAIN, inner);
        }
    }
    if (pose->emote == EMOTE_SMOKE && breed == BREED_SHAGGY)
    {
        box(-3, 1, 14, 1, 1, 4, 32, TILE_LOG, RGB15(18, 11, 6));
        box(-3, 0, 18, 2, 5, 2, 36, TILE_LOG, RGB15(22, 12, 6));
        gfx_glow(true);
        box(-3, 5, 18, 1, 1, 1, 32, TILE_PLAIN, RGB15(31, 13, 3));
        gfx_glow(false);
    }
    if (pose->emote == EMOTE_SMOKE && breed == BREED_HORNED && pose->beat % 160 > 105)
        joint(-9, 15, 0, 4); // Az agancsára tűzve
}

// --- Mikor -------------------------------------------------------------------------------

void emote_dance(void)
{
    party = !party;
    party_left = PARTY;
}

bool emote_dancing(void) { return party; }

const char *emote_dance_name(int breed)
{
    static const char *const names[] = { "Agancsrázó", "Bundapörgő", "Fülhelikopter" };
    return names[(unsigned)breed < BREED_COUNT ? breed : BREED_EARED];
}

// A szájból, a pipából vagy a fülekből száll a füst.
static void puff(int breed, int beat, int32_t x, int32_t y, int32_t z, int16_t yaw)
{
    static const rgb colors[] = { RGB15(22, 30, 22), RGB15(27, 26, 28), RGB15(24, 29, 31) };
    int turn = beat % 160, front = FX(0.32), side = 0;
    if (breed == BREED_SHAGGY ? beat % 24 : turn < 100 || turn > 136 || turn % 6)
        return;
    if (breed == BREED_EARED)
        front = 0, side = turn % 12 ? FX(0.4) : -FX(0.4);
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    effects_cloud(x + fx_mul(s, front) + fx_mul(c, side), y + FX(0.75), z + fx_mul(c, front) - fx_mul(s, side), 60, 1, colors[breed]);
}

void emote_update(KoboldPose *pose, const KoboldLook *look, int slot, int32_t x, int32_t y, int32_t z, int16_t yaw, bool dances, bool busy)
{
    static struct { int32_t x, z; uint16_t still; } seen[NET_MAX_PLAYERS];
    int before = pose->emote;
    bool moved = seen[slot].x != x || seen[slot].z != z;
    seen[slot].x = x;
    seen[slot].z = z;
    pose->emote = EMOTE_NONE;
    if (moved || busy || pose->attack || pose->charge || pose->roll || pose->airborne || pose->swimming || pose->riding || pose->fallen)
    {
        seen[slot].still = 0;
        pose->beat = 0;
        if (slot == net_local_slot())
            party = false;
        return;
    }
    if (seen[slot].still < 60000)
        seen[slot].still++;
    if (slot == net_local_slot() && party && !--party_left)
        party = false;
    int at = seen[slot].still - FIRST;
    if (dances)
    {
        pose->emote = EMOTE_DANCE;
        seen[slot].still = FIRST - 120;
    }
    else if (at >= 0)
    {
        at %= BORED + REST + SMOKES + REST;
        pose->emote = at < BORED ? EMOTE_IDLE : at >= BORED + REST && at < BORED + REST + SMOKES ? EMOTE_SMOKE : EMOTE_NONE;
    }
    pose->beat = pose->emote == before ? pose->beat + 1 : 0;
    if (pose->emote == EMOTE_SMOKE)
        puff(look_breed(look), pose->beat, x, y, z, yaw);
}
