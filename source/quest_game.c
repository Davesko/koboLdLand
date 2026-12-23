#include "quest_game.h"

#include <nds.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "menu_style.h"
#include "rng.h"
#include "quest_ink.h"
#include "search.h"
#include "sfx.h"
#include "story_game.h"

#define GOO    8   // Egy nyálkamező képpontban
#define GOO_W  32
#define GOO_H  17
#define GOO_MAX 9  // Ennyi réteg lehet egy mezőn
#define PANTS_W 6
#define PANTS_H 5

#define BLOCK  20  // Egy jégkocka
#define ICE_X  8
#define ICE_Y  23

#define PARTS (3 + LIMBS)
#define DIALS  3
#define DIAL_X(i) (52 + (i) * 76)
#define DIAL_Y 90
#define STRIPS 3
#define STRIP_Y(i) (48 + (i) * 34)
#define STRIP_A 26
#define STRIP_B 230
#define CELL   17  // Festett deszkamező
#define CELL_X 8
#define CELL_Y 40
#define STOPS  7

typedef struct { int16_t x, y; } Spot;

static struct
{
    QuestClue clue;
    int hard, frame, limit, faults, score;
    bool shown, over, loot;
    int flash;
    bool good;
    const char *hint;
    bool down;         // A toll most is húz valamit
    int pen_x, pen_y;
    uint8_t goo[GOO_H][GOO_W];
    bool loose;
    Spot pants;
    uint8_t ice[ICE_H][ICE_W];
    Spot bone[PARTS];
    uint8_t order[PARTS];
    int held;
    uint8_t dial[DIALS];
    int drag, settle;
    int strip, along, speed, heat;
    int color;
    Spot stop[STOPS], key;
    int passed, eye_left;
    Rng rng;
} g;

static const Spot slots[PARTS] = { // Fej, bordák, csípő, két kar, két láb
    { 62, 44 }, { 62, 78 }, { 62, 111 }, { 30, 82 }, { 94, 82 }, { 47, 139 }, { 77, 139 },
};

bool quest_game_shown(void) { return g.shown; }
void quest_game_close(void) { g.shown = false; }
const QuestClue *quest_game_clue(void) { return &g.clue; }

static void react(bool good)
{
    g.good = good;
    g.flash = 14;
    sfx_play(good ? SFX_CRIT : SFX_HURT, 0);
    if (!good)
        g.faults++;
}

static void finish(bool won)
{
    // Kényelmes időn belül csak a hiba számít. Ha sikerült, az mindig elég.
    static const uint8_t easy[TASK_COUNT] = { 0, 15, 12, 20, 20, 18, 40, 25,
                                              45, 35, 25, 40, 40, 45, 45, 45, 45, 40, 35, 35 };
    int par = easy[g.clue.game] * 60, late = g.frame > par ? g.frame - par : 0;
    g.score = won ? fx_clamp(100 - g.faults * 10 - 50 * late / (g.limit - par), SEARCH_PASS, 100) : 0;
    g.over = true;
    g.down = false;
    sfx_play(won ? SFX_BLESS : SFX_BOOM, 0);
}

// --- Pályák ------------------------------------------------------------------

static void new_code(void)
{
    uint8_t old[DIALS];
    memcpy(old, g.clue.code, DIALS);
    do
        for (int i = 0; i < DIALS; i++)
            g.clue.code[i] = rng_range(&g.rng, 0, 5);
    while (!memcmp(old, g.clue.code, DIALS) || !memcmp(g.dial, g.clue.code, DIALS));
}

static void lay_path(void)
{
    // Lépcsős út: vízszintes és függőleges szakaszok váltakoznak.
    int y = rng_range(&g.rng, 60, 130);
    for (int i = 0; i < STOPS; i++)
    {
        if (i % 2 == 0 && i)
        {
            int next = y > 95 ? rng_range(&g.rng, 44, y - 40) : rng_range(&g.rng, y + 40, 144);
            y = next;
        }
        g.stop[i] = (Spot){ 22 + (i + 1) / 2 * 70, y };
    }
    g.key = g.stop[0];
}

static void shuffle_bones(void)
{
    uint8_t color[LIMBS] = { 0, 1, 2, 3 };
    for (int i = 0; i < PARTS; i++)
        g.order[i] = i;
    for (int i = PARTS - 1; i > 0; i--)
    {
        int k = rng_range(&g.rng, 0, i);
        uint8_t t = g.order[i];
        g.order[i] = g.order[k];
        g.order[k] = t;
    }
    for (int i = LIMBS - 1; i > 0; i--)
    {
        int k = rng_range(&g.rng, 0, i);
        uint8_t t = color[i];
        color[i] = color[k];
        color[k] = t;
    }
    memcpy(g.clue.tag, color, LIMBS);
}

static Spot bone_home(int piece)
{
    int at = 0;
    while (g.order[at] != piece)
        at++;
    return (Spot){ 148 + at % 3 * 38, 48 + at / 3 * 42 };
}

void quest_game_open(int game, uint32_t seed, int hard, bool loot)
{
    static const uint8_t seconds[TASK_COUNT] = { 0, 45, 40, 60, 50, 50, 80, 60,
                                                 110, 90, 80, 70, 90, 110, 80, 90, 100, 90, 90, 80 };
    memset(&g, 0, sizeof(g));
    rng_init(&g.rng, seed);
    g.clue.game = game;
    g.hard = hard;
    g.loot = loot;
    g.limit = seconds[game] * 60;
    g.shown = true;
    g.held = -1;
    g.color = 1;
    switch (game)
    {
        case TASK_SCRUB:
            for (int y = 0; y < GOO_H; y++)
                for (int x = 0; x < GOO_W; x++)
                    g.goo[y][x] = rng_range(&g.rng, 5, GOO_MAX - 2 + hard / 2);
            g.pants = (Spot){ rng_range(&g.rng, 3, GOO_W - PANTS_W - 3) * GOO, TOP + rng_range(&g.rng, 3, GOO_H - PANTS_H - 3) * GOO };
            g.clue.at_x = g.pants.x + PANTS_W * GOO / 2;
            g.clue.at_y = (g.pants.y - TOP + PANTS_H * GOO / 2) * 256 / (GOO_H * GOO);
            break;
        case TASK_ICE:
            for (int y = 0; y < ICE_H; y++)
                for (int x = 0; x < ICE_W; x++)
                    g.ice[y][x] = rng_range(&g.rng, 2, 3);
            g.clue.heart_x = rng_range(&g.rng, 1, ICE_W - 3);
            g.clue.heart_y = rng_range(&g.rng, 1, ICE_H - 3);
            g.clue.at_x = (g.clue.heart_x + 1) * 256 / ICE_W;
            g.clue.at_y = (g.clue.heart_y + 1) * 256 / ICE_H;
            break;
        case TASK_BONES:
            shuffle_bones();
            for (int i = 0; i < PARTS; i++)
                g.bone[i] = bone_home(i);
            break;
        case TASK_LOCK:
            new_code();
            break;
        case TASK_PEEL:
            g.along = 0;
            break;
        case TASK_PAINT:
        {
            int lean = rng_range(&g.rng, 0, 1) ? 1 : -1, shift = rng_range(&g.rng, 0, 3);
            for (int y = 0; y < GATE_H; y++)
                for (int x = 0; x < GATE_W; x++)
                    g.clue.want[y][x] = ((x + lean * y + shift + 8) >> 1 & 1) + 1;
            for (int k = 0; k < 4 + hard; k++) // Néhány kopott folt, amit szintén követni kell
                g.clue.want[rng_range(&g.rng, 0, GATE_H - 1)][rng_range(&g.rng, 0, GATE_W - 1)] = 3;
            break;
        }
        case TASK_SNEAK:
            lay_path();
            g.eye_left = 120;
            break;
        default:
            story_game_open(&g.clue, &g.rng, hard);
            break;
    }
}

// --- Szabályok -----------------------------------------------------------------

static bool on_pants(int x, int y, int margin)
{
    return x >= g.pants.x - margin && x < g.pants.x + PANTS_W * GOO + margin && y >= g.pants.y - margin
           && y < g.pants.y + PANTS_H * GOO + margin;
}

static void wipe(int x, int y)
{
    int cx = x / GOO, cy = (y - TOP) / GOO;
    for (int j = cy - 1; j <= cy + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++)
            if ((i == cx || j == cy) && i >= 0 && j >= 0 && i < GOO_W && j < GOO_H && g.goo[j][i])
                g.goo[j][i]--;
}

static void scrub(const Input *in, bool press)
{
    if (g.loose)
    {
        g.hint = g.loot ? "Ott az erszénye! Fogd meg, és rántsd ki!" : "Megvan a gatya! Fogd meg, és rántsd ki!";
        if (press)
            g.down = on_pants(in->touch_x, in->touch_y, 6);
        else if (in->touching && g.down)
        {
            g.pants.x = in->touch_x - PANTS_W * GOO / 2;
            g.pants.y = in->touch_y - PANTS_H * GOO / 2;
            if (within(in->touch_x, in->touch_y, g.pen_x, g.pen_y, 70))
                return;
            finish(true);
        }
        if (press)
        {
            g.pen_x = in->touch_x;
            g.pen_y = in->touch_y;
        }
        return;
    }
    g.hint = "Dörgöld le! Fent látszik, hol van benne.";
    if (press)
    {
        g.pen_x = in->touch_x;
        g.pen_y = in->touch_y;
        wipe(g.pen_x, g.pen_y);
    }
    else if (in->touching)
    {
        // A megtett út számít, nem az, meddig nyomja.
        int dx = in->touch_x - g.pen_x, dy = in->touch_y - g.pen_y, d = fx_length(dx, dy);
        for (int s = 6; s <= d && d < 60; s += 6)
            wipe(g.pen_x + dx * s / d, g.pen_y + dy * s / d);
        if (d >= 6)
        {
            g.pen_x = in->touch_x;
            g.pen_y = in->touch_y;
        }
    }
    // Szomszédtól folyik vissza, és a gatyát különösen szereti.
    if (g.frame % 3 == 0)
    {
        bool greedy = g.frame % (4 - g.hard / 2) == 0;
        int x = greedy ? g.pants.x / GOO + rng_range(&g.rng, 0, PANTS_W - 1) : rng_range(&g.rng, 0, GOO_W - 1);
        int y = greedy ? (g.pants.y - TOP) / GOO + rng_range(&g.rng, 0, PANTS_H - 1) : rng_range(&g.rng, 0, GOO_H - 1);
        bool wet = (x && g.goo[y][x - 1]) || (x < GOO_W - 1 && g.goo[y][x + 1]) || (y && g.goo[y - 1][x])
                   || (y < GOO_H - 1 && g.goo[y + 1][x]);
        if (wet && g.goo[y][x] < GOO_MAX)
            g.goo[y][x]++;
    }
    int covered = 0;
    for (int y = 0; y < PANTS_H; y++)
        for (int x = 0; x < PANTS_W; x++)
            covered += g.goo[(g.pants.y - TOP) / GOO + y][g.pants.x / GOO + x] > 0;
    if (covered <= 3)
    {
        g.loose = true;
        react(true);
    }
}

static void chip(const Input *in, bool press)
{
    g.hint = "Kopogtasd le a jeget ott, ahol fent dereng!";
    if (!press)
        return;
    int x = (in->touch_x - ICE_X) / BLOCK, y = (in->touch_y - ICE_Y) / BLOCK;
    if (in->touch_x < ICE_X || in->touch_y < ICE_Y || x >= ICE_W || y >= ICE_H)
        return;
    bool heart = x >= g.clue.heart_x && x < g.clue.heart_x + 2 && y >= g.clue.heart_y && y < g.clue.heart_y + 2;
    if (g.ice[y][x])
    {
        g.ice[y][x]--;
        sfx_play(SFX_ICE, 0);
    }
    else if (heart)
        react(false); // A csupasz szívre ütött
    if (!heart && ++g.drag % 12 == 0)
        react(false); // Vaktában veri: reped az egész
    int left = 0;
    for (int k = 0; k < 4; k++)
        left += g.ice[g.clue.heart_y + k / 2][g.clue.heart_x + k % 2];
    if (!left)
        finish(true);
    else if (g.faults > 3)
        finish(false);
}

static void bones(const Input *in, bool press)
{
    g.hint = "Húzd a helyére! A végtag színét fent látod.";
    if (press)
    {
        g.held = -1;
        for (int i = 0; i < PARTS; i++)
            if (!(g.clue.placed >> i & 1) && within(in->touch_x, in->touch_y, g.bone[i].x, g.bone[i].y, 19))
                g.held = i;
    }
    if (g.held < 0)
        return;
    if (in->touching)
    {
        g.bone[g.held] = (Spot){ in->touch_x, in->touch_y };
        return;
    }
    int piece = g.held, at = -1;
    g.held = -1;
    for (int i = 0; i < PARTS; i++)
        if (within(g.bone[piece].x, g.bone[piece].y, slots[i].x, slots[i].y, 17))
            at = i;
    // A végtagok egyformák: csak a rákötött cédula színe dönt. A 3 + k. darab színe k.
    bool fits = at >= 0 && (piece < 3 ? at == piece : at >= 3 && g.clue.tag[at - 3] == piece - 3);
    if (fits)
    {
        g.clue.placed |= 1 << piece;
        g.bone[piece] = slots[at];
        react(true);
        if (g.clue.placed == (1 << PARTS) - 1)
            finish(true);
        return;
    }
    g.bone[piece] = bone_home(piece);
    if (at >= 0)
        react(false);
    if (g.faults > 4)
        finish(false);
}

static void lock(const Input *in, bool press)
{
    g.hint = "Tekerd a tárcsákat! A kód fent van.";
    if (press)
    {
        g.held = -1;
        for (int i = 0; i < DIALS; i++)
            if (abs(in->touch_x - DIAL_X(i)) < 30 && in->touch_y > TOP && in->touch_y < BOTTOM)
                g.held = i;
        g.pen_y = in->touch_y;
    }
    if (in->touching && g.held >= 0)
    {
        while (in->touch_y - g.pen_y >= 18 || g.pen_y - in->touch_y >= 18)
        {
            int step = in->touch_y > g.pen_y ? 1 : -1;
            g.dial[g.held] = (g.dial[g.held] + 6 - step) % 6;
            g.pen_y += step * 18;
            sfx_play(SFX_SWING, 0);
        }
        g.settle = 0;
        return;
    }
    g.held = -1;
    if (memcmp(g.dial, g.clue.code, DIALS) || ++g.settle < 14)
        return;
    g.settle = 0;
    react(true);
    if (++g.clue.round > 1 + (g.hard > 1))
        finish(true);
    else
        new_code();
}

// A bőr hol lazább, hol szorosabb: a jó tempó szakaszonként változik.
static int too_slow(void) { return g.along / 52 & 1 ? 10 : 24; }
static int too_fast(void) { return too_slow() + 34 - g.hard * 3; }

static void peel(const Input *in, bool press)
{
    g.hint = "Húzd le egyenletesen! Se túl gyorsan, se lassan.";
    int dir = g.strip & 1 ? -1 : 1, start = g.strip & 1 ? STRIP_B : STRIP_A;
    int hand = start + dir * g.along, y = STRIP_Y(g.strip);
    if (press)
    {
        g.down = within(in->touch_x, in->touch_y, hand, y, 20);
        g.pen_x = in->touch_x;
        g.speed = 30 * g.down;
        g.heat = 0;
    }
    if (!in->touching)
        g.down = false;
    if (!g.down)
    {
        g.speed = g.heat = 0;
        return;
    }
    int moved = (in->touch_x - g.pen_x) * dir;
    g.pen_x = in->touch_x;
    if (moved < 0)
        moved = 0;
    g.along = fx_clamp(g.along + moved, 0, STRIP_B - STRIP_A);
    g.speed = (g.speed * 9 + moved * 16) / 10;
    bool fast = g.speed > too_fast(), bad = fast || g.speed < too_slow();
    g.heat = fx_clamp(g.heat + (bad ? fast ? 4 : 2 : -2), 0, 100);
    if (g.heat >= 100 || abs(in->touch_y - y) > 26)
    {
        // Elszakadt vagy odaégett: a végétől vissza kell fogni.
        g.along = g.along * 3 / 4;
        g.down = false;
        react(false);
        if (g.faults > 4)
            finish(false);
    }
    else if (g.along >= STRIP_B - STRIP_A)
    {
        g.along = 0;
        g.down = false;
        react(true);
        if (++g.strip >= STRIPS)
            finish(true);
    }
}

static void paint(const Input *in, bool press)
{
    g.hint = "Fesd ki úgy, ahogy fent látod!";
    if (press && in->touch_x >= CELL_X + GATE_W * CELL + 10)
    {
        int pot = (in->touch_y - CELL_Y + 8) / 34;
        if (pot >= 0 && pot < 3)
        {
            g.color = pot + 1;
            sfx_play(SFX_SHOT, 0);
        }
        g.down = false;
        return;
    }
    if (press)
        g.down = true;
    if (!in->touching)
    {
        // Csak felemelt ecsettel kész, különben az utolsó húzás tovább is festene.
        g.down = false;
        if (!memcmp(g.clue.have, g.clue.want, sizeof(g.clue.have)))
            finish(true);
        return;
    }
    int x = (in->touch_x - CELL_X) / CELL, y = (in->touch_y - CELL_Y) / CELL;
    if (g.down && in->touch_x >= CELL_X && in->touch_y >= CELL_Y && x < GATE_W && y < GATE_H)
        g.clue.have[y][x] = g.color;
}

static void watch(void)
{
    if (--g.eye_left > 0)
        return;
    g.clue.eye = (g.clue.eye + 1) % 3;
    static const uint8_t least[3] = { 80, 26, 55 };
    g.eye_left = least[g.clue.eye] + (g.clue.eye == 1 ? 0 : rng_range(&g.rng, 0, g.clue.eye ? 30 : 90 - g.hard * 15));
    if (g.clue.eye == 1)
        sfx_play(SFX_READY, 0); // Mocorog: hallani is lehet
}

// Az út szélétől legfeljebb ennyire térhet el.
#define PATH_HALF 13

static bool on_path(int x, int y, int from)
{
    if (from >= STOPS - 1)
        return true;
    Spot a = g.stop[from], b = g.stop[from + 1];
    int left = a.x < b.x ? a.x : b.x, right = a.x < b.x ? b.x : a.x;
    int top = a.y < b.y ? a.y : b.y, low = a.y < b.y ? b.y : a.y;
    return x >= left - PATH_HALF && x <= right + PATH_HALF && y >= top - PATH_HALF && y <= low + PATH_HALF;
}

static void drop_key(void)
{
    g.key = g.stop[g.passed];
    g.down = false;
    react(false);
    if (g.faults > 3)
        finish(false);
}

static void sneak(const Input *in, bool press)
{
    g.hint = "Ha fent kinyitja a szemét, ne mozdulj!";
    int seen = g.clue.eye;
    watch();
    if (seen != 2 && g.clue.eye == 2)
        g.settle = 0; // Egy szempillantásnyi türelem
    if (press)
    {
        g.down = within(in->touch_x, in->touch_y, g.key.x, g.key.y, 18);
        g.pen_x = in->touch_x;
        g.pen_y = in->touch_y;
    }
    if (!in->touching || !g.down)
    {
        g.down = false;
        return;
    }
    int moved = abs(in->touch_x - g.pen_x) + abs(in->touch_y - g.pen_y);
    g.pen_x = in->touch_x;
    g.pen_y = in->touch_y;
    if (g.clue.eye == 2 && ++g.settle > 10 && moved > 2)
    {
        g.clue.eye = 0; // Hunyorgott, aztán visszaaludt
        g.eye_left = 90;
        drop_key();
        return;
    }
    // Ugrani nem lehet vele, és a falba ütközve csörög.
    if (!on_path(g.pen_x, g.pen_y, g.passed) && !(g.passed && on_path(g.pen_x, g.pen_y, g.passed - 1)))
    {
        drop_key();
        return;
    }
    g.key = (Spot){ g.pen_x, g.pen_y };
    if (within(g.key.x, g.key.y, g.stop[g.passed + 1].x, g.stop[g.passed + 1].y, PATH_HALF))
        if (++g.passed == STOPS - 1)
            finish(true);
}

// A főszál játékai külön élnek, de a hibát és a végét itt is ugyanúgy mérjük.
static void story(const Input *in, bool press)
{
    int event = story_game_update(in, press);
    g.hint = story_game_hint();
    if (event == STORY_GOOD || event == STORY_BAD)
        react(event == STORY_GOOD);
    else if (event == STORY_WON || event == STORY_LOST)
        finish(event == STORY_WON);
}

int quest_game_update(const Input *in)
{
    bool press = in->pressed & KEY_TOUCH;
    if (g.flash)
        g.flash--;
    if (g.over)
    {
        g.frame++;
        bool again = in->pressed & KEY_A, leave = in->pressed & KEY_B;
        if (press && in->touch_y > 100 && in->touch_y < 130)
        {
            again = g.score || in->touch_x < 128;
            leave = !again;
        }
        if (again && !g.score)
            quest_game_open(g.clue.game, rng_next(&g.rng), g.hard, g.loot);
        else if (again || (leave && g.score))
            return g.score;
        else if (leave)
            return QG_QUIT;
        return QG_RUNNING;
    }
    if (in->pressed & (KEY_B | KEY_START) || (press && in->touch_y < 21 && in->touch_x > 196))
        return QG_QUIT;
    if (++g.frame >= g.limit)
    {
        finish(false);
        return QG_RUNNING;
    }
    switch (g.clue.game)
    {
        case TASK_SCRUB: scrub(in, press); break;
        case TASK_ICE:   chip(in, press); break;
        case TASK_BONES: bones(in, press); break;
        case TASK_LOCK:  lock(in, press); break;
        case TASK_PEEL:  peel(in, press); break;
        case TASK_PAINT: paint(in, press); break;
        case TASK_SNEAK: sneak(in, press); break;
        default:         story(in, press); break;
    }
    return QG_RUNNING;
}

// --- Rajz ----------------------------------------------------------------------

// A szabad színsor: nyálka, jég, festékek, cédulák. A felső képernyő ugyanezeket használja.
static const uint16_t colors[16] = {
    RGB15(9, 24, 8), RGB15(6, 17, 6), RGB15(15, 29, 11), RGB15(22, 31, 17), // Nyálka
    RGB15(27, 30, 31), RGB15(18, 26, 31), RGB15(11, 19, 28), RGB15(31, 8, 8), // Jég és szív
    RGB15(29, 6, 5), RGB15(30, 29, 25), RGB15(31, 24, 5), RGB15(4, 7, 12), // Festékek és a sötét
    RGB15(31, 9, 9), RGB15(10, 18, 31), RGB15(12, 28, 8), RGB15(31, 26, 6), // Cédulák
};
enum { C_GOO, C_ICE = 4, C_HEART = 7, C_PAINT, C_DARK = 11, C_TAG };

static void draw_purse(int x, int y)
{
    disc(x + 24, y + 23, 16, UI_INK);
    disc(x + 24, y + 23, 14, SHADE(LEATHER, 2));
    ui_fill(x + 17, y + 3, 14, 6, SHADE(LEATHER, 3));
    ui_fill(x + 13, y + 9, 22, 3, SHADE(GOLD, 3));
    disc(x + 24, y + 24, 5, SHADE(GOLD, 2));
}

static void draw_pants(int x, int y)
{
    if (g.loot)
    {
        draw_purse(x, y);
        return;
    }
    int cloth = SHADE(CLOTH, 2), dark = SHADE(CLOTH, 0);
    ui_fill(x + 2, y + 1, 44, 18, dark);
    ui_fill(x + 3, y + 2, 42, 16, cloth);
    for (int i = 0; i < 2; i++)
    {
        ui_fill(x + 2 + i * 25, y + 16, 19, 23, dark);
        ui_fill(x + 3 + i * 25, y + 16, 17, 22, cloth);
    }
    for (int k = 0; k < 6; k++) // Szívecskés
        ui_fill(x + 8 + k % 3 * 14, y + 7 + k / 3 * 18, 4, 4, INKS(C_HEART));
    ui_fill(x + 3, y + 2, 42, 3, SHADE(GOLD, 2));
}

static void draw_scrub(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(C_DARK));
    for (int k = 0; k < 5; k++) // Amit még megevett
        bar(20 + k * 51, 46 + k * 37 % 90, 34 + k * 51, 40 + k * 37 % 90, 2, SHADE(IRON, 1));
    if (!g.loose)
        draw_pants(g.pants.x, g.pants.y);
    for (int y = 0; y < GOO_H; y++)
        for (int x = 0; x < GOO_W; x++)
        {
            int n = g.goo[y][x];
            if (!n)
                continue;
            int px = x * GOO, py = TOP + y * GOO;
            ui_fill(px, py, GOO, GOO, INKS(n > 5 ? C_GOO + 1 : n > 2 ? C_GOO : C_GOO + 2));
            if (n > 2 && (x * 7 + y * 5) % 11 == 0)
                ui_fill(px + 2 + (g.frame >> 4 & 1), py + 2, 3, 3, INKS(C_GOO + 2));
            if (!y || !g.goo[y - 1][x])
                ui_fill(px, py, GOO, 2, INKS(C_GOO + 3));
        }
    if (g.loose)
        draw_pants(g.pants.x, g.pants.y);
}

static void draw_heart(int hx, int hy)
{
    int beat = (g.frame & 31) < 7 ? 2 : 0;
    disc(hx - 7, hy - 5, 8 + beat, INKS(C_HEART));
    disc(hx + 7, hy - 5, 8 + beat, INKS(C_HEART));
    for (int k = 0; k < 16; k++)
        ui_fill(hx - 15 + k, hy - 2 + k, 31 - 2 * k, 1, INKS(C_HEART));
}

static void draw_ice(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(C_DARK));
    int hx = ICE_X + g.clue.heart_x * BLOCK + BLOCK, hy = ICE_Y + g.clue.heart_y * BLOCK + BLOCK;
    if (g.loot)
        draw_purse(hx - 24, hy - 22);
    else
        draw_heart(hx, hy);
    for (int y = 0; y < ICE_H; y++)
        for (int x = 0; x < ICE_W; x++)
        {
            int n = g.ice[y][x], px = ICE_X + x * BLOCK, py = ICE_Y + y * BLOCK;
            if (!n)
                continue;
            ui_fill(px, py, BLOCK, BLOCK, INKS(C_ICE + 2)); // A rés se árulja el a szívet
            ui_fill(px, py, BLOCK - 1, BLOCK - 1, INKS(C_ICE + 3 - n));
            ui_fill(px, py, BLOCK - 1, 2, INKS(C_ICE));
            ui_fill(px, py, 2, BLOCK - 1, INKS(C_ICE));
            if (n < 3) // Reped
                bar(px + 4, py + 5, px + 10, py + 9, 0, INKS(C_DARK));
            if (n < 2)
                bar(px + 10, py + 9, px + 6, py + 15, 0, INKS(C_DARK));
        }
}

static void draw_bone(int piece, int x, int y, int ink, int shade)
{
    switch (piece)
    {
        case 0:
            disc(x, y, 14, shade);
            disc(x, y, 12, ink);
            ui_fill(x - 7, y + 9, 15, 7, ink);
            disc(x - 5, y, 3, shade);
            disc(x + 5, y, 3, shade);
            break;
        case 1:
            bar(x, y - 14, x, y + 14, 2, ink);
            for (int k = -1; k <= 1; k++)
            {
                bar(x - 14, y + k * 9, x + 14, y + k * 9, 2, shade);
                bar(x - 14, y + k * 9, x + 14, y + k * 9, 1, ink);
            }
            break;
        case 2:
            bar(x - 12, y - 4, x + 12, y - 4, 4, shade);
            bar(x - 12, y - 4, x + 12, y - 4, 3, ink);
            bar(x - 7, y, x + 7, y + 4, 3, ink);
            break;
        default:
            bar(x, y - 13, x, y + 13, 3, shade);
            bar(x, y - 13, x, y + 13, 2, ink);
            for (int k = -1; k <= 1; k += 2)
                for (int s = -1; s <= 1; s += 2)
                    disc(x + s * 3, y + k * 14, 3, ink);
            break;
    }
}

static void draw_bones(void)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    ui_fill(6, TOP, 114, BOTTOM - TOP - 2, INKS(C_DARK));
    ui_outline(6, TOP, 114, BOTTOM - TOP - 2, UI_INK);
    for (int i = 0; i < PARTS; i++) // Az üres helyek csak halvány krétanyomok
        draw_bone(i, slots[i].x, slots[i].y, INKS(C_DARK), SHADE(IRON, 0));
    for (int pass = 0; pass < 2; pass++) // Amit fog, az legfelül
        for (int i = 0; i < PARTS; i++)
        {
            if ((i == g.held) != pass)
                continue;
            draw_bone(i, g.bone[i].x, g.bone[i].y, UI_CREAM, UI_TAN);
            if (i >= 3)
                ui_fill(g.bone[i].x - 5, g.bone[i].y - 4, 11, 8, INKS(C_TAG + i - 3));
        }
}

static void pips(int cx, int cy, int n, int color)
{
    static const uint16_t faces[6] = { 0x010, 0x044, 0x054, 0x145, 0x155, 0x16d };
    for (int k = 0; k < 9; k++)
        if (faces[n] >> k & 1)
            disc(cx + (k % 3 - 1) * 9, cy + (k / 3 - 1) * 9, 3, color);
}

static void draw_lock(void)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    // A bőrönd oldala, pántokkal
    ui_fill(4, 34, 248, 120, SHADE(LEATHER, 0));
    ui_fill(6, 36, 244, 116, SHADE(LEATHER, 1));
    ui_fill(14, 36, 8, 116, SHADE(LEATHER, 2));
    ui_fill(234, 36, 8, 116, SHADE(LEATHER, 2));
    for (int i = 0; i < DIALS; i++)
    {
        int x = DIAL_X(i);
        ui_fill(x - 27, DIAL_Y - 46, 54, 92, UI_INK);
        for (int k = -1; k <= 1; k++)
        {
            int n = (g.dial[i] + k + 6) % 6;
            ui_fill(x - 25, DIAL_Y + k * 30 - 14, 50, 28, k ? SHADE(IRON, 1) : SHADE(IRON, 3));
            pips(x, DIAL_Y + k * 30, n, k ? SHADE(IRON, 0) : UI_INK);
        }
        ui_outline(x - 26, DIAL_Y - 15, 52, 30, g.dial[i] == g.clue.code[i] && g.flash && g.good ? MINT : GOLD);
    }
    for (int k = 0; k <= 1 + (g.hard > 1); k++) // Hány zár nyílt már ki
        disc(128 + (2 * k - 1 - (g.hard > 1)) * 8, 146, 4, k < g.clue.round ? MINT : UI_INK);
}

static void draw_peel(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, SHADE(LEATHER, 0));
    for (int i = 0; i < STRIPS; i++)
    {
        int y = STRIP_Y(i), dir = i & 1 ? -1 : 1, start = i & 1 ? STRIP_B : STRIP_A;
        int done = i < g.strip ? STRIP_B - STRIP_A : i == g.strip ? g.along : 0, hand = start + dir * done;
        ui_fill(STRIP_A - 10, y - 12, STRIP_B - STRIP_A + 20, 24, INKS(C_HEART)); // Alatta parázslik
        int from = dir > 0 ? hand : STRIP_A - 10, to = dir > 0 ? STRIP_B + 10 : hand;
        if (i < g.strip)
            continue;
        ui_fill(from, y - 12, to - from, 24, SHADE(MAIL, 1));
        for (int x = STRIP_A - 6; x < STRIP_B + 8; x += 10) // Pikkelyek
            if (x > from && x + 6 < to)
                ui_fill(x, y - 7 + (x / 10 & 1) * 7, 6, 5, SHADE(MAIL, 2));
        disc(hand, y, 13, UI_INK);
        disc(hand, y, 11, i == g.strip ? g.down ? MINT : GOLD : SHADE(MAIL, 2));
        if (i == g.strip)
            ui_text_center(hand, y - 6, dir > 0 ? ">" : "<", UI_INK, false);
    }
    // Tempómérő: a zöld közepén kell tartani a mutatót.
    ui_fill(38, 146, 180, 12, UI_INK);
    ui_fill(40 + too_slow() * 2, 148, (too_fast() - too_slow()) * 2, 8, UI_GREEN);
    ui_fill(40 + fx_clamp(g.speed * 2, 0, 172), 145, 4, 14, UI_WHITE);
    ui_fill(38, 141, 180 * g.heat / 100, 3, UI_RED);
}

static void draw_paint(void)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    ui_fill(CELL_X - 3, CELL_Y - 3, GATE_W * CELL + 5, GATE_H * CELL + 5, UI_INK);
    for (int y = 0; y < GATE_H; y++)
        for (int x = 0; x < GATE_W; x++)
        {
            int c = g.clue.have[y][x];
            ui_fill(CELL_X + x * CELL, CELL_Y + y * CELL, CELL - 1, CELL - 1, c ? INKS(C_PAINT + c - 1) : SHADE(WOOD, 1 + (x & 1)));
        }
    for (int i = 0; i < 3; i++)
    {
        int y = CELL_Y - 8 + i * 34;
        card(188, y, 60, 31, g.color == i + 1 ? DEEP : INK);
        disc(218, y + 15, 9, INKS(C_PAINT + i));
        if (g.color == i + 1)
            ui_outline(190, y + 2, 56, 27, UI_WHITE);
    }
}

static void draw_sneak(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, SHADE(CLOTH, 0));
    for (int x = 6; x < UI_WIDTH; x += 24) // A kabátja varrása
        ui_fill(x, TOP, 1, BOTTOM - TOP, SHADE(CLOTH, 1));
    for (int width = 0; width < 2; width++)
        for (int i = 0; i + 1 < STOPS; i++)
        {
            int a = g.stop[i].x, b = g.stop[i + 1].x, c = g.stop[i].y, d = g.stop[i + 1].y, r = PATH_HALF + 2 - width * 2;
            int top = c < d ? c : d, left = a < b ? a : b;
            ui_fill(left - r, top - r, abs(b - a) + 2 * r, abs(d - c) + 2 * r, width ? INKS(C_DARK) : UI_INK);
        }
    disc(g.stop[STOPS - 1].x, g.stop[STOPS - 1].y, 9, SHADE(GOLD, 0));
    disc(g.stop[STOPS - 1].x, g.stop[STOPS - 1].y, 6, MINT);
    int x = g.key.x, y = g.key.y, gold = g.down ? UI_WHITE : GOLD;
    disc(x - 5, y, 5, gold);
    disc(x - 5, y, 2, INKS(C_DARK));
    ui_fill(x, y - 1, 11, 3, gold);
    ui_fill(x + 7, y + 1, 2, 4, gold);
    ui_fill(x + 10, y + 1, 2, 3, gold);
}

static void draw_end(void)
{
    card(28, 52, 200, 84, INK);
    ui_text_center(128, 62, g.score ? "Sikerült!" : "Ez most nem jött össze.", g.score ? MINT : ROSE, true);
    ui_text_center(128, 80, g.score >= SEARCH_GREAT ? "Mesteri kéz. Ezt senkinek ne mondd el."
                            : g.score ? "Szép nem volt, de megvan." : "Senki nem látta. Talán.", PAPER, false);
    if (g.score)
    {
        card(78, 104, 100, 25, GOLD);
        ui_text_center(128, 110, "A   Tovább", NIGHT, false);
        return;
    }
    card(36, 104, 88, 25, GOLD);
    ui_text_center(80, 110, "A   Újra", NIGHT, false);
    card(132, 104, 88, 25, SLATE);
    ui_text_center(176, 110, "B   Hagyom", PAPER, false);
}

void quest_game_draw(void)
{
    static const char *const titles[2][TASK_COUNT] = {
        { "", "Gatyahalászat", "Hideg szív", "Aláírásra kész", "Idegen poggyász", "Csúszós bőr", "Sorompófestés", "Alvó vendég",
          "Emlékszilánkok", "Sötét ügy", "Fantomkép", "Ütemes tüntetés", "Hamis hangok", "Nyomás alatt",
          "Csak ki ne öntsd!", "Kotyvalék", "Számzáras széf", "Rúnavésés", "Csillagkép", "Hiteles másolat" },
        { "", "Mit evett meg?", "Fagyott zsebek", "Csontleltár", "Zárt láda", "Drága bőr" },
    };
    for (int i = 0; i < 16; i++)
        ui_color(INKS(i), g.clue.game > TASK_SNEAK ? story_colors[i] : colors[i]);
    wood(0, TOP - 3);
    label(8, 7, GOLD, titles[g.loot && g.clue.game < TASK_PAINT][g.clue.game]);
    card(198, 1, 56, 20, INK);
    ui_text_center(226, 5, "B Elég", PAPER, false);
    switch (g.clue.game)
    {
        case TASK_SCRUB: draw_scrub(); break;
        case TASK_ICE:   draw_ice(); break;
        case TASK_BONES: draw_bones(); break;
        case TASK_LOCK:  draw_lock(); break;
        case TASK_PEEL:  draw_peel(); break;
        case TASK_PAINT: draw_paint(); break;
        case TASK_SNEAK: draw_sneak(); break;
        default:         story_game_draw(g.frame); break;
    }
    wood(BOTTOM, UI_HEIGHT - BOTTOM);
    label(8, BOTTOM + 5, g.flash ? g.good ? MINT : ROSE : PAPER, g.hint ? g.hint : "");
    ui_fill(8, 184, 240, 4, UI_INK);
    int left = g.over ? 0 : 240 * (g.limit - g.frame) / g.limit;
    ui_fill(8, 184, left, 4, left < 60 ? UI_RED : UI_GREEN);
    if (g.over)
        draw_end();
}
