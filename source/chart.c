#include "chart.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "craft_work.h"
#include "folk.h"
#include "ink.h"
#include "land.h"
#include "look.h"
#include "menu_style.h"
#include "minimap.h"
#include "names.h"
#include "nodes.h"
#include "regions.h"
#include "rests.h"
#include "route.h"
#include "story.h"
#include "town.h"
#include "ui.h"
#include "world.h"

#define CHART_X 4   // A rajz helye a képernyőn
#define CHART_Y 21
#define CHART_W 150
#define CHART_H 132
#define SIDE_X  160 // Jobb oldali lap: szűrő vagy helyek
#define SIDE_W  94
#define ROW_Y   37
#define ROW_H   13
#define ROWS    9
#define NAMES   8   // Ennyi hely fér egy lapra, a kilencedik sor lapoz
#define KEYS_X  (CHART_X + CHART_W - 18) // +, -, Én
#define KEYS_Y  (CHART_Y + 3)
#define KEY_STEP 18
#define CLOSE   32  // Legnagyobb nagyítás: 8 képpont egy mező
#define TAP     4   // Ennyi képpontnál többet mozdult toll már húz
#define MERGE   7   // Ennél közelebbi házak jele összeolvad
#define TRAIL   1800
#define EXACT   128 // Ennél közelebbről a valódi mezőket rajzolja, messzebbről a kész világképet

static enum { CLOSED, LOCAL, WORLD } state;
static int shown_realm = -1;    // A világtérképen másik világ, -1: ahol vagyok
static struct { int x, z; bool set; } pin;
static uint8_t hidden;
static bool dirty;
static bool places;             // A jobb oldalon a helyek listája van, nem a szűrő
static int page;
static char caption[64];        // A megérintett jel neve

// A nézet. A step a világ 256-od mezőiben mért képpontméret, így a rajz
// akármekkora világon ugyanúgy működik.
static int zoom;                // 0: az egész hely látszik, lépésenként kétszeres
static bool follow = true;      // A játékossal mozog, amíg el nem húzzák
static int center_x, center_z;  // 256-od mező
static Area full;               // A hely, amit a térkép mutat
static int origin_x, origin_z, step = 256; // A rajz bal felső sarka
static int slide_x, slide_y;    // Húzás közben ennyivel csúszott el a kész rajz

static enum { FREE, HELD, SLIDING, WRITING } stylus;
static int from_x, from_y, last_x, last_y;
static bool pen;
static int pen_color;

static uint8_t chart[CHART_H][CHART_W];
static struct { Area area; int x, z, step, stage; bool local; } made; // Erről készült
static RoutePoint trail[TRAIL];

static const struct { const char *name; uint8_t icon, color; } filters[ROWS] = {
    { "Minden", MARK_ALL, PAPER }, { "Küldetés", MARK_ASK, GOLD }, { "Bolt", MARK_BAG, BLUE },
    { "Mester", MARK_HAMMER, MINT }, { "Lakó", MARK_FOLK, PAPER }, { "Átjáró", MARK_DOOR, GOLD },
    { "Dungeon", MARK_SKULL, PLUM }, { "Csapat", MARK_MATE, MINT }, { "Esemény", MARK_STAR, ROSE } };

// A nagy tájak közepe. A rajzon van megadva, a világbelit a places_init számolja.
static struct { const char *name; int16_t x, z; } lands[] = {
    { "Zöldhon", 68, 48 }, { "Hamuföld", 148, 48 }, { "Fagyperem", 244, 48 },
    { "Éjerdő", 51, 236 }, { "Lángtorok", 168, 240 }, { "Feketejég", 240, 226 },
    { "Aranyerdő", 52, 372 }, { "Szomjas-sivatag", 172, 372 }, { "Pöfetegdzsungel", 268, 452 },
    { "Szarvasliget", 104, 176 }, { "Borostyánlépcső", 108, 240 }, { "Vihartű", 108, 280 } };
#define LANDS (int)(sizeof(lands) / sizeof(lands[0]))
// Világonként egy hely, amiről a területe kiderül.
static int16_t spots[5][2] = { { 68, 48 }, { REALM_X + 20, 20 }, { REALM_X + 20, REALM_TWO + 20 },
                                     { REALM_X + 20, REALM_THREE + 20 }, { ABYSS_X + 20, 20 } };
static const char *const realm_names[5] = { "A világ", "Túlfüst", "Hamutál", "Alvilág", "Tengerfenék" };

static void places_init(void)
{
    static bool ready;
    for (int i = 0; i < LANDS && !ready; i++)
        LAND_FIX(lands[i]);
    for (int i = 0; i < 5 && !ready; i++)
    {
        int x, z;
        land_from_plan(spots[i][0], spots[i][1], &x, &z);
        spots[i][0] = x;
        spots[i][1] = z;
    }
    ready = true;
}

// --- Szűrő ------------------------------------------------------------------

bool chart_sees(See kind) { return !(hidden >> kind & 1); }
uint8_t chart_hidden(void) { return hidden; }
void chart_hide(uint8_t mask) { hidden = mask == 255 ? 0 : mask; dirty = true; }

// Ha minden látszik, egy sorra bökve csak az marad: így egy érintés a "csak a
// boltok". A többi sor onnan hozzáad vagy elvesz. Üres térkép nem marad.
void chart_filter(int row)
{
    if (row <= 0 || row > SEE_COUNT)
        chart_hide(0);
    else if (!hidden)
        chart_hide(255 ^ 1 << (row - 1));
    else
        chart_hide(hidden ^ 1 << (row - 1));
}

// --- Jelek ------------------------------------------------------------------

void chart_icon(int x, int y, int icon, int color, bool (*inside)(int x, int y))
{
    static const char *const art[MARK_ICONS] = {
        "..###.." "..###.." "..###.." "...#..." "......." "..###.." "..###..",
        ".####.." "##..##." "....##." "...##.." "..##..." "......." "..##...",
        "..###.." "..#.#.." ".#####." "#######" "#######" "#######" ".#####.",
        "#####.." "######." "#####.." "..##..." "..##..." "..##..." "..##...",
        "..###.." "..###.." "...#..." ".#####." "..###.." "..###.." "..#.#..",
        ".#####." "##...##" "##...##" "##..###" "##...##" "##...##" "##...##",
        "...#..." "...##.." "...###." "...#..." "#######" ".#####." "..###..",
        "...#..." "..###.." ".##.##." "##...##" ".##.##." "..###.." "...#...",
        "......." "..###.." ".#####." "###.###" "##...##" "##...##" "##...##",
        ".#####." "#######" "#..#..#" "#######" ".##.##." ".#####." ".#.#.#.",
        "#.....#" "##...##" "#######" "#.###.#" "#######" ".#####." "..###..",
        "...#..." "...#..." "#######" ".#####." "..###.." ".##.##." "#.....#",
        "......." "..###.." ".#####." ".#####." "..###.." "...#..." ".......",
        "..###.." ".#...#." ".#...#." "#######" "###.###" "###.###" "#######",
        "###.###" "###.###" "###.###" "......." "###.###" "###.###" "###.###" };
    const char *a = art[icon];
    #define INK_AT(i, j) ((unsigned)(i) < 7 && (unsigned)(j) < 7 && a[(j) * 7 + (i)] == '#')
    for (int j = -1; j < 8; j++)
        for (int i = -1; i < 8; i++)
        {
            int px = x + i - 3, py = y + j - 3;
            bool body = INK_AT(i, j), edge = false;
            for (int k = 0; k < 9 && !body && !edge; k++)
                edge = INK_AT(i + k % 3 - 1, j + k / 3 - 1);
            if ((body || edge) && (!inside || inside(px, py)))
                ui_row(py)[px] = body ? color : NIGHT;
        }
    #undef INK_AT
}

// Háromszög, amerre a kobold néz.
void chart_arrow(int at_x, int at_y, int16_t yaw)
{
    int32_t fx = sinLerp(yaw), fy = cosLerp(yaw);
    for (int y = -8; y <= 8; y++)
        for (int x = -8; x <= 8; x++)
        {
            int ahead = (x * fx + y * fy) >> 8;                    // 16 = egy képpont
            int side = (x * fy - y * fx) >> 8;
            side = side < 0 ? -side : side;
            int edge = ahead < -72 ? 99 : side * 2 + ahead - 104;  // A háromszög széle 0
            if (edge <= 0 && ahead > -64 + side / 2)
                ui_row(at_y + y)[at_x + x] = edge > -36 || ahead < -40 + side / 2 ? UI_INK : UI_WHITE;
        }
}

int chart_gate_icon(int gate, int *color, See *kind)
{
    static const uint8_t icons[] = { MARK_DOOR, MARK_BOAT, MARK_SKULL, MARK_PORTAL, MARK_PORTAL, MARK_CAVE };
    static const uint8_t colors[] = { GOLD, BLUE, PLUM, MINT, UI_RED, PAPER };
    const Passage *g = &gates[gate];
    bool open = story_open(g);
    *kind = g->kind == PASS_HALL ? SEE_HALL : SEE_GATE;
    *color = open ? colors[g->kind] : MUTE;
    return open || g->kind == PASS_HALL ? icons[g->kind] : MARK_LOCK;
}

// A mostani küldetése a legfontosabb, de ha azt elrejtették, a mestersége szerint látszik.
int chart_npc_icon(int npc, int *color, See *kind)
{
    const Npc *n = &npcs[npc];
    if (n->shape == LOOK_NONE || !n->name[0] || !town_here(n))
        return -1;
    if ((n->line >= 0 || n->trade == TRADE_CALLING || town_line(n, &net_party()->rewards[net_local_slot()].journal) >= 0) && chart_sees(SEE_QUEST))
    {
        char role = town_role(n, &net_party()->rewards[net_local_slot()].journal)[0];
        if (role == '!' || role == '?')
        {
            *kind = SEE_QUEST;
            *color = role == '!' ? GOLD : MINT;
            return role == '!' ? MARK_ASK : MARK_DONE;
        }
    }
    bool master = n->trade == TRADE_CALLING || (n->trade > TRADE_MASTER && n->trade < TRADE_MASTER + PROF_COUNT);
    *kind = master ? SEE_MASTER : n->trade != TRADE_NONE ? SEE_SHOP : SEE_FOLK;
    *color = master ? MINT : n->trade != TRADE_NONE ? BLUE : PAPER;
    return master ? MARK_HAMMER : n->trade != TRADE_NONE ? MARK_BAG : MARK_FOLK;
}

// --- Nézet ------------------------------------------------------------------

bool chart_plan_here(int x, int z)
{
    return indoor(z) || settlement_at(x, z);
}

static Area plan_area(int x, int z)
{
    const Settlement *s = settlement_at(x, z);
    return s ? (Area){ s->x, s->z, s->w, s->h } : area_at(x, z);
}

// Bent a bejárat helyét adja, mert a szobák nincsenek a térképen.
static void surface(int *x, int *z)
{
    if (!indoor(*z))
        return;
    const Passage *gate = &gates[inner_gate(*x, *z)];
    *x = gate->x;
    *z = gate->z;
}

static bool within(Area a, int x, int z)
{
    return (unsigned)(x - a.x) < (unsigned)a.w && (unsigned)(z - a.z) < (unsigned)a.h;
}

static int floor_div(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
static int point_x(int x) { return CHART_X + slide_x + floor_div(x * 256 + 128 - origin_x, step); }
static int point_y(int z) { return CHART_Y + slide_y + floor_div(z * 256 + 128 - origin_z, step); }
static bool on_chart(int x, int y)
{
    return (unsigned)(x - CHART_X) < CHART_W && (unsigned)(y - CHART_Y) < CHART_H;
}

static int widest(void)
{
    int a = (full.w * 256 + CHART_W - 1) / CHART_W, b = (full.h * 256 + CHART_H - 1) / CHART_H;
    int most = a > b ? a : b;
    return most > CLOSE ? most : CLOSE;
}

static int zoom_max(void)
{
    int n = 0;
    while (widest() >> n > CLOSE)
        n++;
    return n;
}

static int axis(int center, int from, int size, int pixels)
{
    int span = pixels * step;
    from *= 256;
    size *= 256;
    return size <= span ? from - (span - size) / 2 : fx_clamp(center - span / 2, from, from + size - span);
}

static void aim_view(void)
{
    if (zoom > zoom_max())
        zoom = zoom_max();
    step = widest() >> zoom;
    if (step < CLOSE)
        step = CLOSE;
    origin_x = axis(center_x, full.x, full.w, CHART_W);
    origin_z = axis(center_z, full.z, full.h, CHART_H);
}

static void look_there(int x, int z)
{
    center_x = x * 256 + 128;
    center_z = z * 256 + 128;
}

// A rajz egy képpontja mezőben. Hamis: a helyen kívül van.
static bool cell_at(int x, int y, int *a, int *b)
{
    if (!on_chart(x, y))
        return false;
    *a = (origin_x + (x - CHART_X - slide_x) * step) >> 8;
    *b = (origin_z + (y - CHART_Y - slide_y) * step) >> 8;
    return within(full, *a, *b);
}

// Melyik világ látszik a világtérképen.
static int realm_shown(const Hero *hero)
{
    if (shown_realm >= 0)
        return shown_realm;
    int x = hero->x >> 12, z = hero->z >> 12;
    surface(&x, &z);
    return realm(x, z);
}

// Beállítja, mit mutat a térkép, és merre van a közepe.
static void settle(const Hero *hero)
{
    places_init();
    int x = hero->x >> 12, z = hero->z >> 12;
    if (state == LOCAL && !chart_plan_here(x, z))
        state = WORLD;
    Area was = full;
    if (state == LOCAL)
        full = plan_area(x, z);
    else
    {
        int r = realm_shown(hero);
        surface(&x, &z);
        bool away = r != realm(x, z);
        full = area_at(spots[r][0], spots[r][1]);
        if (away)
        {
            x = full.x + full.w / 2;
            z = full.z + full.h / 2;
        }
    }
    bool moved = was.x != full.x || was.z != full.z || was.w != full.w || was.h != full.h;
    if (moved)
    {
        // Húzás közben is válthat a hely: SELECT vagy egy ajtó.
        stylus = FREE;
        slide_x = slide_y = 0;
        follow = true;
        zoom = page = 0;
    }
    // Séta közben csak akkor igazodik, ha a szélhez közeledünk: az új rajz drága.
    if (follow && (moved || abs(x * 256 + 128 - center_x) > CHART_W / 4 * step || abs(z * 256 + 128 - center_z) > CHART_H / 4 * step))
        look_there(x, z);
    if (stylus != SLIDING)
        aim_view();
}

// --- A rajz -----------------------------------------------------------------

enum { OCEAN = UI_FREE, WAVE, SHOAL, FOAM, FIR, LEAF, SHALE, CLIFF };
static const uint16_t sea_palette[] = {
    RGB15(5, 12, 15), RGB15(6, 15, 17), RGB15(11, 21, 21), RGB15(30, 27, 19),
    RGB15(4, 10, 7), RGB15(11, 18, 8), RGB15(11, 8, 7), RGB15(23, 18, 13) };

static void stamp(int x, int y, int w, const char *pattern)
{
    static const uint8_t colors[] = { NIGHT, FOAM, FIR, LEAF, SHALE, CLIFF, GOLD, ROSE, PAPER };
    for (int i = 0; pattern[i]; i++)
    {
        int a = x + i % w, b = y + i / w;
        if (pattern[i] != '.' && (unsigned)a < CHART_W && (unsigned)b < CHART_H)
            chart[b][a] = colors[pattern[i] - '0'];
    }
}

// A hely mezőinek színe. Egyszer számolja ki, a nagyítás és a húzás már ebből él.
#define PLAN_CELLS 132 // A főváros 128 széles
static uint8_t plan[PLAN_CELLS][PLAN_CELLS];
static Area plan_of;

static void survey(void)
{
    if (plan_of.x == full.x && plan_of.z == full.z && plan_of.w == full.w && plan_of.h == full.h)
        return;
    plan_of = full;
    int wide = full.w < PLAN_CELLS ? full.w : PLAN_CELLS, deep = full.h < PLAN_CELLS ? full.h : PLAN_CELLS;
    for (int j = 0; j < deep; j++)
        for (int i = 0; i < wide; i++)
            plan[j][i] = minimap_ground_color(world_ground(full.x + i, full.z + j));
    for (int j = 0; j < deep; j++)
        for (int i = 0; i < wide; i++)
        {
            PropId prop = world_prop(full.x + i, full.z + j);
            int color = minimap_prop_color(prop), half = world_prop_reach(prop, full.z + j);
            for (int b = j - half; b <= j + half && color >= 0; b++)
                for (int a = i - half; a <= i + half; a++)
                    if (a >= 0 && a < wide && b >= 0 && b < deep)
                        plan[b][a] = color;
        }
}

// Település, szoba, csarnok: a talaj és a tárgyak valódi alaprajza.
static void make_plan(void)
{
    survey();
    bool inside = indoor(full.z);
    for (int y = 0; y < CHART_H; y++)
        for (int x = 0; x < CHART_W; x++)
        {
            int a = (origin_x + x * step) >> 8, b = (origin_z + y * step) >> 8, i = a - full.x, j = b - full.z;
            if (within(full, a, b) && i < PLAN_CELLS && j < PLAN_CELLS)
                chart[y][x] = plan[j][i];
            else // A település körül a vadon csak nagyjából látszik
                chart[y][x] = inside ? NIGHT : minimap_ground_color(globe_at(a, b) & GLOBE_GROUND);
        }
}

// Egy mező a világképen közelről: GLOBE_ bitek, mint a kész képen.
static int exact_cell(int a, int b)
{
    static const uint8_t woods[] = { PROP_TREE, PROP_ELDER_TREE, PROP_PINE, PROP_BIRCH, PROP_MANGROVE, PROP_PALM,
                                     PROP_GOLD_TREE, PROP_DEAD_TREE, PROP_BIG_MUSHROOM, PROP_GLOW_SHROOM, PROP_GIANT_TREE };
    PropId prop = world_prop(a, b);
    int cell = world_ground(a, b) | (globe_at(a, b) & (GLOBE_LIT | GLOBE_DARK));
    if (memchr(woods, prop, sizeof(woods)))
        return cell | GLOBE_WOOD;
    return world_prop_reach(prop, b) || prop == PROP_WALL || prop == PROP_CAVE_WALL ? cell | GLOBE_BLOCKED : cell;
}

static void make_world(void)
{
    // Hogy hova enged be a történet, azt négy képpontonként elég tudni.
    enum { OPEN = 4 };
    static bool open[CHART_H / OPEN + 1][CHART_W / OPEN + 1];
    for (int y = 0; y < CHART_H; y += OPEN)
        for (int x = 0; x < CHART_W; x += OPEN)
        {
            int a = (origin_x + (x + OPEN / 2) * step) >> 8, b = (origin_z + (y + OPEN / 2) * step) >> 8;
            open[y / OPEN][x / OPEN] = !within(full, a, b) || (globe_at(a, b) & GLOBE_GROUND) == GROUND_WATER || story_may_enter(a, b);
        }
    int wide = fx_clamp((step / 128 + 8) / 9, 1, 6), row = -4096;
    static uint8_t cells[CHART_W]; // Közelről az előző sor mezői: egy mező több képpont
    for (int y = 0; y < CHART_H; y++)
    {
        int b = (origin_z + y * step) >> 8;
        bool again = b == row;
        row = b;
        for (int x = 0; x < CHART_W; x++)
        {
            int a = (origin_x + x * step) >> 8;
            int grain = (x * 31 + y * 73 + x * y * 7) % 101;
            chart[y][x] = grain < 8 ? WAVE : OCEAN;
            if (!within(full, a, b))
                continue;
            int cell;
            bool road = false;
            if (step <= EXACT)
            {
                if (!again)
                    cells[x] = x && (origin_x + (x - 1) * step) >> 8 == a && within(full, a, b) ? cells[x - 1] : exact_cell(a, b);
                cell = cells[x];
                road = (cell & GLOBE_GROUND) == GROUND_PATH;
            }
            else
            {
                cell = globe_at(a, b);
                // Az út vékonyabb egy képpontnál: a képpont alatti összes minta közt keresi.
                for (int j = 0; j < wide && !road; j++)
                    for (int i = 0; i < wide && !road; i++)
                        road = (globe_at(a + i * 9 / 2, b + j * 9 / 2) & GLOBE_GROUND) == GROUND_PATH;
            }
            int ground = cell & GLOBE_GROUND;
            if (ground == GROUND_WATER && !road)
                continue;
            int color = minimap_ground_color(ground) + (cell & GLOBE_DARK ? 1 : cell & GLOBE_LIT ? 0 : grain < 24);
            if (road || ground == GROUND_BRIDGE)
                color = GOLD;
            else if (cell & GLOBE_BLOCKED)
                color = cell & GLOBE_LIT ? CLIFF : SHALE;
            else if (cell & GLOBE_WOOD)
                color = grain < 30 ? LEAF : FIR;
            if (!open[y / OPEN][x / OPEN])
                color = road ? EDGE : grain < 20 ? INK : SLATE;
            chart[y][x] = color;
        }
    }
    // A víz négy árnyalata egymás mellett marad a palettán.
    for (int y = 1; y < CHART_H - 1; y++)
        for (int x = 1; x < CHART_W - 1; x++)
            if (chart[y][x] >= OCEAN && chart[y][x] <= WAVE)
            {
                if (chart[y - 1][x] < OCEAN)
                    chart[y][x] = CLIFF;
                else if (chart[y + 1][x] < OCEAN || chart[y][x - 1] < OCEAN || chart[y][x + 1] < OCEAN)
                    chart[y][x] = FOAM;
                else if ((x + 17 * y) % 47 < 3)
                    chart[y][x] = WAVE;
            }
    for (int y = 1; y < CHART_H - 1; y++)
        for (int x = 1; x < CHART_W - 1; x++)
        {
            int c = chart[y][x];
            if (c == OCEAN || c == WAVE)
            {
                if (chart[y - 1][x] >= FOAM || chart[y + 1][x] >= FOAM || chart[y][x - 1] >= FOAM || chart[y][x + 1] >= FOAM)
                    chart[y][x] = SHOAL;
            }
            else if (c == FIR && (x * 7 + y * 13) % 5 == 0)
                stamp(x - 1, y - 2, 3, ".2." "232" "222" ".4.");
            else if ((c == minimap_ground_color(GROUND_ROCK) || c == minimap_ground_color(GROUND_SNOW)) && (x * 3 + y * 17) % 37 == 0)
                stamp(x - 3, y - 4, 7, "...4..." "..484.." ".48814." ".45444." "4554440");
        }
    for (int i = 0; i < settlement_count; i++)
    {
        const Settlement *t = &settlements[i];
        int x = t->x + t->w / 2, z = t->z + t->h / 2;
        if (within(full, x, z))
            stamp(point_x(x) - CHART_X - 3, point_y(z) - CHART_Y - 5, 7,
                  "...7..." ".0.6.0." "0701070" "0108010" "0188810" "0100010" "0000000");
    }
    if (full.x * 256 - origin_x >= 24 * step) // Üres margó: hajó és iránytű
    {
        stamp(6, 6, 13, "......6......" "......8......" ".....68......" "...4.68..4..."
                        "....46884...." "..666608888.." "6688800066688" "..888806666.."
                        "....48664...." "...4.86..4..." ".....86......" "......6......" "......4......");
        stamp(9, 106, 10, "....0....." "...80.8..." "..880.88.." ".8880.888." "....0....." "0444444440" "..000000..");
    }
}

static void make_chart(void)
{
    bool local = state == LOCAL;
    int stage = story_stage();
    if (made.step == step && made.x == origin_x && made.z == origin_z && made.local == local && made.stage == stage
        && made.area.x == full.x && made.area.z == full.z)
        return;
    made.area = full;
    made.x = origin_x;
    made.z = origin_z;
    made.step = step;
    made.stage = stage;
    made.local = local;
    if (local)
        make_plan();
    else
        make_world();
}

// --- Jelek a rajzon ---------------------------------------------------------

typedef struct
{
    int16_t x, z;    // Mező: ide mutat a jel
    int16_t px, py;  // Képernyő
    uint8_t icon, color;
    uint8_t count;   // Ennyi lakó van mögötte
    bool house;      // Ajtó vagy lakó: ezek olvadnak össze
    const char *name, *place; // place: a ház, ahol bent van
} Mark;

#define MARKS 260
static Mark marks[MARKS];
static int mark_count;
static char mate_names[NET_MAX_PLAYERS][NAME_TEXT];

static Mark *add_mark(int x, int z, int icon, int color, const char *name, const char *place, bool house)
{
    int px = point_x(x), py = point_y(z);
    if (!on_chart(px, py))
        return NULL;
    // Messziről egy település egy jel, a legfontosabb lakójáé.
    const Settlement *town = house && state == WORLD && step > 256 ? settlement_at(x, z) : NULL;
    for (int i = 0; i < mark_count && house; i++)
        if (marks[i].house && (town ? settlement_at(marks[i].x, marks[i].z) == town
                                    : abs(marks[i].px - px) < MERGE && abs(marks[i].py - py) < MERGE))
        {
            marks[i].count++;
            return &marks[i];
        }
    if (town)
        place = town->name;
    if (mark_count == MARKS)
        return NULL;
    marks[mark_count] = (Mark){ x, z, px, py, icon, color, 1, house, name, place };
    return &marks[mark_count++];
}

// Mi hol van most. A fontosabb jelek kerülnek előre, az összeolvadt házé az első.
static void collect(const Hero *hero)
{
    const HostPacket *v = net_party();
    bool inside = state == LOCAL && indoor(hero->z >> 12);
    mark_count = 0;
    for (See want = SEE_QUEST; want <= SEE_FOLK; want++)
        for (int i = 0; i < town_count && chart_sees(want); i++)
        {
            int color, icon, x = npcs[i].x, z = npcs[i].z;
            See kind;
            const char *place = NULL;
            if (!inside && indoor(z))
            {
                place = gates[inner_gate(x, z)].label;
                surface(&x, &z);
            }
            if (!within(full, x, z) || (icon = chart_npc_icon(i, &color, &kind)) < 0 || kind != want)
                continue;
            add_mark(x, z, icon, color, npcs[i].name, place, true);
        }
    for (int i = 0; i < gate_count; i++)
    {
        const Passage *g = &gates[i];
        // Távolról a városi ajtók egymásra érnének.
        bool door = g->kind == PASS_DOOR;
        if (!within(full, g->x, g->z) || (door && state == WORLD && step > 96))
            continue;
        int color;
        See kind;
        int icon = chart_gate_icon(i, &color, &kind);
        if (chart_sees(kind))
            add_mark(g->x, g->z, icon, color, g->label, NULL, door);
    }
    for (int i = 0; i < SKY_COUNT && state == WORLD && chart_sees(SEE_GATE); i++)
        if (within(full, sky_isles[i].x, sky_isles[i].z))
            add_mark(sky_isles[i].x, sky_isles[i].z, MARK_GEM, MINT, "Égi sziget", NULL, false);
    // Az út menti fogadók, ha már nem érnének egymásra.
    for (int i = 0; i < rest_count() && state == WORLD && step <= 512 && chart_sees(SEE_SHOP); i++)
        if (rest_at(i)->town < 0 && within(full, rest_at(i)->x, rest_at(i)->z))
            add_mark(rest_at(i)->x, rest_at(i)->z, MARK_BAG, GOLD, "Fogadó", NULL, false);
    if (!chart_sees(SEE_EVENT))
        return;
    const HappenView *happen = &v->live.happen;
    if (happen->kind && happen->state < HAPPEN_WON && within(full, happen->x / 16, happen->y / 16))
        add_mark(happen->x / 16, happen->y / 16, MARK_STAR, ROSE, "Világesemény", NULL, false);
    // A saját mesterségem lelőhelyei, ha már elég nagy a kép hozzá.
    if (step > 128)
        return;
    int reach = CHART_W * step / 512 + 1;
    BAKED_NEAR(i, baked()->node_first, (origin_x + CHART_W * step / 2) >> 8, (origin_z + CHART_H * step / 2) >> 8, reach)
    {
        const Node *n = node_at(i);
        if (within(full, n->x, n->z) && on_chart(point_x(n->x), point_y(n->z))
            && craft_master_of(craft_mine.prof, n->group) && !craft_node_taken(&v->craft, i))
            add_mark(n->x, n->z, MARK_GEM, BLUE, "Lelőhely", NULL, false);
    }
}

// Hol látszik a társ ezen a térképen. Bentről az ajtajánál, másik világból annál a
// kapunál, amerre el lehet jutni hozzá. Hamis: innen nem mutatható.
static bool find_mate(const Hero *me, const Hero *mate, int *x, int *z)
{
    int hx = me->x >> 12, hz = me->z >> 12;
    *x = mate->x >> 12;
    *z = mate->z >> 12;
    if (state == LOCAL && indoor(hz))
        return within(full, *x, *z);
    surface(x, z);
    surface(&hx, &hz);
    int seen = state == LOCAL ? realm(hx, hz) : realm_shown(me);
    if (realm(*x, *z) == seen)
        return true;
    if (realm(hx, hz) != seen)
        return false;
    waypoint(hx, hz, x, z);
    return realm(*x, *z) == seen;
}

// A képernyőn kívül eső társ a rajz széléről mutatja az irányt.
static void add_mates(const Hero heroes[], int count, int local)
{
    const HostPacket *v = net_party();
    for (int i = 0; i < count && chart_sees(SEE_MATE); i++)
    {
        int x, z;
        if (i == local || !v->players[i].id || mark_count == MARKS || !find_mate(&heroes[local], &heroes[i], &x, &z))
            continue;
        name_text(v->players[i].name, mate_names[i]);
        ui_color(UI_RAMP(RAMP_FREE, i), look_color(&heroes[i].look, LOOK_SKIN));
        marks[mark_count++] = (Mark){ x, z, fx_clamp(point_x(x), CHART_X + 5, CHART_X + CHART_W - 6),
                                      fx_clamp(point_y(z), CHART_Y + 5, CHART_Y + CHART_H - 6), MARK_MATE,
                                      v->rewards[i].hp ? UI_RAMP(RAMP_FREE, i) : UI_RED, 1, false, mate_names[i], NULL };
    }
}

// --- Toll -------------------------------------------------------------------

static void ink_dot(int x, int y, int color)
{
    static const uint8_t colors[INK_COLORS] = { UI_RED, UI_WHITE, BLUE };
    for (int k = 0; k < 4; k++)
        if (on_chart(x + (k & 1), y + (k >> 1)))
            ui_row(y + (k >> 1))[x + (k & 1)] = colors[color];
}

// Az i. szakasz. Ami kilóg a rajzból, azt a pontonkénti vágás hagyja el.
static void ink_draw(int i)
{
    int from[2], to[2], color;
    ink_line(i, from, to, &color);
    int x = point_x(from[0]), y = point_y(from[1]), dx = point_x(to[0]) - x, dy = point_y(to[1]) - y;
    if ((x < CHART_X && x + dx < CHART_X) || (y < CHART_Y && y + dy < CHART_Y)
        || (x >= CHART_X + CHART_W && x + dx >= CHART_X + CHART_W) || (y >= CHART_Y + CHART_H && y + dy >= CHART_Y + CHART_H))
        return;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    for (int k = 0; k <= steps; k++)
        ink_dot(x + (steps ? dx * k / steps : 0), y + (steps ? dy * k / steps : 0), color);
}

// A toll sávja a rajz fölött: Kész, három szín, Töröl. Toll nélkül csak a Toll gomb.
static void pen_bar(int x)
{
    if (!pen)
        pen = x >= 118;
    else if (x < 40)
        pen = false;
    else if (x < 100)
        pen_color = fx_clamp((x - 40) / 20, 0, INK_COLORS - 1);
    else
        ink_undo();
}

// --- Érintés ----------------------------------------------------------------

bool chart_marked(void) { return pin.set; }

void chart_mark(int x, int z)
{
    pin.x = x;
    pin.z = z;
    pin.set = dirty = true;
    caption[0] = 0;
}

static void name_mark(const Mark *m)
{
    int n = 0;
    if (m->place)
        n = snprintf(caption, sizeof(caption), "%s: ", m->place);
    n += snprintf(caption + n, sizeof(caption) - n, "%s", m->name);
    if (m->count > 1 && n < (int)sizeof(caption))
        snprintf(caption + n, sizeof(caption) - n, " +%d", m->count - 1);
}

// Rövid érintés: a jelre igazodik és megnevezi. A saját célra bökve az eltűnik.
static void tap(int x, int y)
{
    int a, b, best = 65;
    bool land = cell_at(x, y, &a, &b);
    const Mark *hit = NULL;
    for (int i = 0; i < mark_count; i++)
    {
        int dx = x - marks[i].px, dy = y - marks[i].py, d = dx * dx + dy * dy;
        if (d < best)
        {
            best = d;
            hit = &marks[i];
        }
    }
    if (hit)
    {
        a = hit->x;
        b = hit->z;
    }
    else if (!land)
        return;
    caption[0] = 0;
    if (pin.set && abs(point_x(pin.x) - point_x(a)) < 6 && abs(point_y(pin.z) - point_y(b)) < 6)
    {
        pin.set = false;
        return;
    }
    if (!indoor(b)) // Szobán belül csak megnevezi
        chart_mark(a, b);
    if (hit)
        name_mark(hit);
}

void chart_drag(const Input *input)
{
    if (state == CLOSED)
    {
        pen = false;
        stylus = FREE;
        return;
    }
    if (stylus == FREE)
        return;
    if (!(input->held & KEY_TOUCH) || input->pressed & KEY_TOUCH)
    {
        if (stylus == HELD)
            tap(from_x, from_y);
        else if (stylus == SLIDING)
        {
            // A rajz csak elengedéskor készül el újra.
            center_x = origin_x - slide_x * step + CHART_W * step / 2;
            center_z = origin_z - slide_y * step + CHART_H * step / 2;
            follow = false;
        }
        slide_x = slide_y = 0;
        stylus = FREE;
        dirty = true;
        return;
    }
    int x = input->touch_x, y = input->touch_y, a, b;
    if (stylus == WRITING)
    {
        if (cell_at(x, y, &a, &b) && ink_to(a, b, 1 + 2 * step / 256))
            ink_draw(ink_mine.count - 1);
        return;
    }
    if (stylus == HELD && abs(x - from_x) <= TAP && abs(y - from_y) <= TAP)
        return;
    stylus = SLIDING;
    if (x == last_x && y == last_y)
        return;
    last_x = x;
    last_y = y;
    // Csak addig csúszik, ameddig a hely tart.
    slide_x = (origin_x - axis(origin_x - (x - from_x) * step + CHART_W * step / 2, full.x, full.w, CHART_W)) / step;
    slide_y = (origin_z - axis(origin_z - (y - from_y) * step + CHART_H * step / 2, full.z, full.h, CHART_H)) / step;
    dirty = true;
}

// Egy sor a helyek listáján. A nevet NULL-lal adja vissza, ha nincs annyi.
typedef struct { const char *name; int x, z, icon, color; } Place;

static bool place_at(const Hero *hero, int index, Place *out)
{
    if (state == WORLD)
    {
        int r = realm_shown(hero);
        if (!r && index < LANDS)
        {
            bool open = story_may_enter(lands[index].x, lands[index].z);
            *out = (Place){ lands[index].name, lands[index].x, lands[index].z, -1, open ? MINT : MUTE };
            return true;
        }
        index -= r ? 0 : LANDS;
        for (int i = 0; i < settlement_count; i++)
        {
            const Settlement *s = &settlements[i];
            if (realm(s->x, s->z) == r && !index--)
            {
                *out = (Place){ s->name, s->x + s->w / 2, s->z + s->h / 2, -1, PAPER };
                return true;
            }
        }
        return false;
    }
    // A lakók közelségi sorrendben, a szűrő szerint.
    int hx = hero->x >> 12, hz = hero->z >> 12, last = -1;
    bool inside = indoor(hz);
    for (;; index--)
    {
        int best = 1 << 30;
        for (int i = 0; i < town_count; i++)
        {
            int x = npcs[i].x, z = npcs[i].z, color;
            See kind;
            if (!inside)
                surface(&x, &z);
            if (!within(full, x, z))
                continue;
            int dx = x - hx, dz = z - hz, far = (dx * dx + dz * dz) * 128 + i;
            if (far <= last || far >= best)
                continue;
            int icon = chart_npc_icon(i, &color, &kind);
            if (icon < 0 || !chart_sees(kind))
                continue;
            best = far;
            *out = (Place){ npcs[i].name, x, z, icon, color };
        }
        if (best == 1 << 30)
            return false;
        if (!index)
            return true;
        last = best;
    }
}

static void side_touch(const Hero *hero, int x, int y)
{
    if (y < ROW_Y)
    {
        places = x >= SIDE_X + SIDE_W / 2;
        return;
    }
    int row = (y - ROW_Y) / ROW_H;
    if (row >= ROWS)
        return;
    if (!places)
    {
        chart_filter(row);
        page = 0;
        return;
    }
    Place p;
    if (row == NAMES)
        page = place_at(hero, (page + 1) * NAMES, &p) ? page + 1 : 0;
    else if (place_at(hero, page * NAMES + row, &p))
    {
        if (!indoor(p.z))
            chart_mark(p.x, p.z);
        const char *job = state == LOCAL ? folk_job(p.name) : NULL;
        snprintf(caption, sizeof(caption), job ? "%s, %s" : "%s", p.name, job);
        look_there(p.x, p.z);
        follow = false;
        if (state == WORLD && zoom < 2)
            zoom = 2;
    }
}

bool chart_touch(const Hero *hero, int x, int y)
{
    dirty = true;
    if (y < 19 && x >= 146)
    {
        // Itt | Világ. A Világ még egyszer: a következő világ térképe.
        if (x < 196)
        {
            if (chart_plan_here(hero->x >> 12, hero->z >> 12))
                state = LOCAL;
        }
        else if (state == WORLD)
            shown_realm = (realm_shown(hero) + 1) % 5;
        else
        {
            state = WORLD;
            shown_realm = -1;
        }
        caption[0] = 0;
    }
    else if (y < 19)
        pen_bar(x);
    else if (x >= SIDE_X - 4)
        side_touch(hero, x, y);
    else if (x >= KEYS_X - 1 && on_chart(x, y) && y < KEYS_Y + 3 * KEY_STEP)
    {
        int key = (y - KEYS_Y) / KEY_STEP;
        if (key == 0 && zoom < zoom_max())
            zoom++;
        else if (key == 1 && zoom > 0)
            zoom--;
        else if (key == 2)
        {
            int hx = hero->x >> 12, hz = hero->z >> 12;
            shown_realm = -1;
            follow = true;
            if (state == WORLD)
                surface(&hx, &hz);
            look_there(hx, hz);
        }
    }
    else if (on_chart(x, y))
    {
        int a, b;
        from_x = last_x = x;
        from_y = last_y = y;
        stylus = pen ? FREE : HELD;
        if (pen && cell_at(x, y, &a, &b))
        {
            ink_begin(pen_color, a, b);
            stylus = WRITING;
        }
    }
    else
        return false;
    return true;
}

// --- Nyitás, cél ------------------------------------------------------------

bool chart_open(void) { return state != CLOSED; }
bool chart_dirty(void) { return dirty; }

static void begin(void)
{
    shown_realm = -1;
    full.w = 0; // A settle középre állítja
    caption[0] = 0;
    places = false;
    dirty = true;
}

void chart_show(const Hero *hero)
{
    begin();
    state = chart_plan_here(hero->x >> 12, hero->z >> 12) ? LOCAL : WORLD;
}

bool chart_world(void)
{
    if (state == WORLD)
        return false;
    begin();
    state = WORLD;
    return true;
}

bool chart_close(void)
{
    bool was = state != CLOSED;
    state = CLOSED;
    stylus = FREE;
    slide_x = slide_y = 0;
    pen = false;
    return was;
}

bool chart_goal(int local, int tracked, int *x, int *z)
{
    if (pin.set)
    {
        *x = pin.x;
        *z = pin.z;
        return true;
    }
    return town_goal(&net_party()->rewards[local].journal, tracked, x, z);
}

bool chart_guide(const Hero *hero, int local, int tracked)
{
    int x = hero->x >> 12, z = hero->z >> 12, tx, tz;
    bool there = pin.set && !indoor(z) && abs(x - pin.x) < 5 && abs(z - pin.z) < 5;
    if (there)
    {
        pin.set = false;
        caption[0] = 0;
        dirty = true;
    }
    if (chart_goal(local, tracked, &tx, &tz))
        route_update(x, z, tx, tz);
    return there;
}

// --- Rajzolás ---------------------------------------------------------------

static void draw_chart(void)
{
    for (int y = 0; y < CHART_H; y++)
    {
        uint8_t *to = ui_row(y + CHART_Y) + CHART_X;
        int from = y - slide_y;
        if ((unsigned)from >= CHART_H)
        {
            memset(to, INK, CHART_W);
            continue;
        }
        int skip = slide_x < 0 ? -slide_x : slide_x, keep = CHART_W - skip;
        if (keep < 0)
            keep = 0;
        if (slide_x >= 0)
        {
            memset(to, INK, CHART_W - keep);
            memcpy(to + CHART_W - keep, chart[from], keep);
        }
        else
        {
            memcpy(to, chart[from] + CHART_W - keep, keep);
            memset(to + keep, INK, CHART_W - keep);
        }
    }
}

// Felirat a rajzon, a szélein belül tartva.
static void chart_text(int x, int y, const char *text, int color)
{
    int w = ui_text_width(text);
    if (w > CHART_W - 4)
        return;
    x = fx_clamp(x - w / 2, CHART_X + 1, CHART_X + CHART_W - w - 2);
    if (y >= CHART_Y && y + 12 < CHART_Y + CHART_H)
        ui_text(x, y, text, color, true);
}

// Az út a játékostól a célig. Másik világban onnantól látszik, ahol a kapu kitesz.
static void draw_goal(const Hero *h, int local, int tracked)
{
    int x = h->x >> 12, z = h->z >> 12, a, b;
    if (!chart_goal(local, tracked, &a, &b))
        return;
    int start_x = x, start_z = z;
    if (state == WORLD)
        surface(&start_x, &start_z);
    int count = route_trace(start_x, start_z, trail, TRAIL);
    for (int i = 0, was_x = -9, was_y = -9; i < count; i++)
    {
        if (!within(full, trail[i].x, trail[i].z))
            continue;
        int px = point_x(trail[i].x), py = point_y(trail[i].z);
        if ((abs(px - was_x) < 4 && abs(py - was_y) < 4) || !on_chart(px - 1, py - 1) || !on_chart(px + 1, py + 1))
            continue;
        ui_fill(px - 1, py - 1, 3, 3, NIGHT);
        ui_fill(px, py, 2, 2, UI_WHITE);
        was_x = px;
        was_y = py;
    }
    if (state == LOCAL)
        waypoint(x, z, &a, &b);
    else
    {
        surface(&a, &b);
        int seen = realm_shown(h);
        if (realm(a, b) != seen)
        {
            if (realm(start_x, start_z) != seen)
                return;
            waypoint(start_x, start_z, &a, &b);
        }
    }
    // Ami kívül esik, annak az iránya látszik a rajz szélén.
    int px = fx_clamp(point_x(a), CHART_X + 6, CHART_X + CHART_W - 7), py = fx_clamp(point_y(b), CHART_Y + 6, CHART_Y + CHART_H - 7);
    ui_outline(px - 6, py - 6, 13, 13, NIGHT);
    ui_outline(px - 5, py - 5, 11, 11, ROSE);
}

static void draw_marks(const Hero heroes[], int count, int local, int tracked)
{
    const Hero *h = &heroes[local];
    for (int i = 0; i < ink_mine.count; i++)
        ink_draw(i);
    collect(h);
    for (int i = mark_count - 1; i >= 0; i--) // A fontosabb kerül felülre
        chart_icon(marks[i].px, marks[i].py, marks[i].icon, marks[i].color, on_chart);
    if (state == WORLD && step <= 512)
        for (int i = 0; i < settlement_count; i++)
        {
            const Settlement *s = &settlements[i];
            int x = s->x + s->w / 2, z = s->z + s->h / 2;
            if (within(full, x, z) && on_chart(point_x(x), point_y(z)))
                chart_text(point_x(x), point_y(z) + 4, s->name, PAPER);
        }
    draw_goal(h, local, tracked);
    int x = h->x >> 12, z = h->z >> 12, first = mark_count;
    if (state == WORLD)
        surface(&x, &z);
    add_mates(heroes, count, local);
    for (int i = first; i < mark_count; i++)
        chart_icon(marks[i].px, marks[i].py, marks[i].icon, marks[i].color, on_chart);
    // Az egymás mellett állók neve nem csúszhat egymásra.
    int text_y[NET_MAX_PLAYERS];
    for (int i = first; i < mark_count; i++)
    {
        text_y[i - first] = -99;
        static const int8_t shift[] = { 5, -16, 16, -27, 27 };
        for (int k = 0; k < 5; k++)
        {
            int y = marks[i].py + shift[k];
            bool free = y >= CHART_Y && y + 12 < CHART_Y + CHART_H;
            for (int j = first; j < i; j++)
                free &= abs(text_y[j - first] - y) >= 11 || abs(marks[j].px - marks[i].px) > 48;
            if (!free)
                continue;
            chart_text(marks[i].px, y, marks[i].name, UI_WHITE);
            text_y[i - first] = y;
            break;
        }
    }
    int px = point_x(x), py = point_y(z);
    if (within(full, x, z) && px >= CHART_X + 8 && py >= CHART_Y + 8 && px < CHART_X + CHART_W - 8 && py < CHART_Y + CHART_H - 8)
        chart_arrow(px, py, h->yaw);
    else if (within(full, x, z))
        chart_icon(fx_clamp(px, CHART_X + 5, CHART_X + CHART_W - 6), fx_clamp(py, CHART_Y + 5, CHART_Y + CHART_H - 6), MARK_GEM, UI_WHITE, on_chart);
}

static void draw_keys(void)
{
    static const char *const names[] = { "+", "-", "Én" };
    for (int i = 0; i < 3; i++)
    {
        bool can = i == 0 ? zoom < zoom_max() : i == 1 ? zoom > 0 : !follow || shown_realm >= 0;
        card(KEYS_X, KEYS_Y + i * KEY_STEP, 16, 16, SLATE);
        ui_text_center(KEYS_X + 8, KEYS_Y + 3 + i * KEY_STEP, names[i], can ? PAPER : MUTE, false);
    }
}

static void draw_header(const Hero *h)
{
    int x = h->x >> 12, z = h->z >> 12;
    if (pen)
    {
        static const uint8_t inks[INK_COLORS] = { UI_RED, UI_WHITE, BLUE };
        card(4, 2, 34, 15, GOLD);
        ui_text_center(21, 4, "Kész", NIGHT, false);
        for (int i = 0; i < INK_COLORS; i++)
        {
            card(41 + i * 20, 2, 17, 15, i == pen_color ? DEEP : SLATE);
            ui_fill(46 + i * 20, 6, 7, 7, inks[i]);
        }
        card(103, 2, 39, 15, SLATE);
        ui_text_center(122, 4, "Töröl", ink_mine.count ? PAPER : MUTE, false);
    }
    else
    {
        const Settlement *town = settlement_at(x, z);
        label(8, 4, MINT, state == WORLD ? realm_names[realm_shown(h)] : town ? town->name : world_place_name(x, z));
        card(118, 2, 25, 15, SLATE);
        ui_text_center(130, 4, "Toll", PAPER, false);
    }
    // Még egy érintés a következő világot hozza: ezt jelzi a számozás.
    char turn[24];
    snprintf(turn, sizeof(turn), "Világ %d/5", realm_shown(h) + 1);
    bool can = chart_plan_here(x, z);
    card(146, 2, 48, 15, state == LOCAL ? DEEP : SLATE);
    ui_text_center(170, 4, "Itt", state == LOCAL ? MINT : can ? PAPER : MUTE, false);
    card(196, 2, 58, 15, state == WORLD ? DEEP : SLATE);
    ui_text_center(225, 4, state == WORLD ? turn : "Világ", state == WORLD ? MINT : PAPER, false);
}

static void draw_side(const Hero *h)
{
    for (int i = 0; i < 2; i++)
    {
        bool on = places == i;
        card(SIDE_X + i * (SIDE_W / 2 + 1), CHART_Y, SIDE_W / 2 - 1, 14, on ? DEEP : SLATE);
        ui_text_center(SIDE_X + i * (SIDE_W / 2 + 1) + SIDE_W / 4, CHART_Y + 1, i ? "Helyek" : "Szűrő", on ? MINT : PAPER, false);
    }
    for (int row = 0; row < ROWS && !places; row++)
    {
        int y = ROW_Y + row * ROW_H;
        bool on = row ? chart_sees(row - 1) : !hidden;
        card(SIDE_X, y, SIDE_W, ROW_H - 1, on ? DEEP : INK);
        chart_icon(SIDE_X + 9, y + 5, filters[row].icon, on ? filters[row].color : MUTE, NULL);
        label(SIDE_X + 20, y, on ? PAPER : MUTE, filters[row].name);
    }
    if (!places)
        return;
    Place p;
    for (int row = 0; row < NAMES && place_at(h, page * NAMES + row, &p); row++)
    {
        int y = ROW_Y + row * ROW_H;
        bool target = pin.set && pin.x == p.x && pin.z == p.z;
        card(SIDE_X, y, SIDE_W, ROW_H - 1, target ? DEEP : INK);
        if (p.icon >= 0)
            chart_icon(SIDE_X + 7, y + 5, p.icon, p.color, NULL);
        // A túl hosszú névnek csak az első szava fér ki.
        char name[40];
        snprintf(name, sizeof(name), "%s", p.name);
        int left = SIDE_X + (p.icon >= 0 ? 14 : 4);
        char *cut;
        while (left + ui_text_width(name) > SIDE_X + SIDE_W && (cut = strrchr(name, ' ')))
            *cut = 0;
        label(left, y, target ? GOLD : p.icon >= 0 ? PAPER : p.color, name);
    }
    if (page || place_at(h, NAMES, &p))
    {
        card(SIDE_X, ROW_Y + NAMES * ROW_H, SIDE_W, ROW_H - 1, SLATE);
        ui_text_center(SIDE_X + SIDE_W / 2, ROW_Y + NAMES * ROW_H, "Tovább", PAPER, false);
    }
}

void chart_draw(const Hero heroes[], int count, int local, int tracked)
{
    const Hero *h = &heroes[local];
    dirty = false;
    settle(h);
    for (int i = 0; i < 8; i++)
        ui_color(UI_FREE + i, sea_palette[i]);
    if (stylus != SLIDING) // Húzás közben csak a rajz változik
    {
        make_chart();
        wood(0, 156);
        draw_header(h);
        draw_side(h);
        ui_outline(CHART_X - 2, CHART_Y - 2, CHART_W + 4, CHART_H + 4, EDGE);
        ui_outline(CHART_X - 1, CHART_Y - 1, CHART_W + 2, CHART_H + 2, NIGHT);
    }
    draw_chart();
    draw_marks(heroes, count, local, tracked);
    draw_keys();
    if (caption[0])
    {
        while (ui_text_width(caption) > CHART_W - 8 && strrchr(caption, ' '))
            *strrchr(caption, ' ') = 0;
        ui_fill(CHART_X, CHART_Y + CHART_H - 14, CHART_W, 14, INK);
        ui_text(CHART_X + 4, CHART_Y + CHART_H - 13, caption, GOLD, false);
    }
}
