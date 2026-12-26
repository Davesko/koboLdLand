#include "chart.h"

#include "delve_plan.h"
#include "parts.h"
#include "agenda.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "breeds.h"
#include "craft_work.h"
#include "folk.h"
#include "ink.h"
#include "land.h"
#include "load.h"
#include "look.h"
#include "mafia_ui.h"
#include "menu_style.h"
#include "minimap.h"
#include "names.h"
#include "packs.h"
#include "panel.h"
#include "nodes.h"
#include "regions.h"
#include "rests.h"
#include "route.h"
#include "town.h"
#include "trail.h"
#include "ui.h"
#include "world.h"
#include "trades.h"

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
#define BACK_W  40  // A Vissza gomb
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
static int grab_x, grab_z;      // Húzás kezdetén a közepe

static enum { FREE, HELD, SLIDING, WRITING } stylus;
static int from_x, from_y, last_x, last_y;
static bool pen;
static int pen_color;

static uint8_t chart[CHART_H][CHART_W];
static struct { Area area; int x, z, step; bool local; } made; // Erről készült
static RoutePoint trail[TRAIL];

static const struct { const char *name; uint8_t icon, color; } filters[ROWS] = {
    { "Minden", MARK_ALL, PAPER }, { "Küldetés", MARK_ASK, GOLD }, { "Bolt", MARK_STALL, BLUE },
    { "Mester", MARK_HAMMER, MINT }, { "Lakó", MARK_FOLK, PAPER }, { "Átjáró", MARK_DOOR, GOLD },
    { "Dungeon", MARK_SKULL, PLUM }, { "Csapat", MARK_MATE, MINT }, { "Esemény", MARK_STAR, ROSE } };

// A nagy tájak közepe. A rajzon van megadva, a világbelit a places_init számolja.
static struct { const char *name; int16_t x, z; uint8_t low, high; } lands[] = {
    { "Zöldhon", 68, 48, 1, 9 }, { "Hamuföld", 148, 48, 17, 27 }, { "Fagyperem", 244, 48, 35, 44 },
    { "Éjerdő", 51, 236, 9, 18 }, { "Lángtorok", 168, 240, 26, 36 }, { "Feketejég", 240, 226, 43, 50 },
    { "Aranyerdő", 52, 372, 9, 18 }, { "Szomjas-sivatag", 172, 372, 26, 36 }, { "Pöfetegdzsungel", 268, 452, 35, 44 },
    { "Szarvasliget", 104, 176, 1, 9 }, { "Borostyánlépcső", 108, 240, 17, 27 }, { "Vihartű", 108, 280, 17, 27 },
    { "Dérfalva", 251, 116, 1, 9 } };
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

int chart_icon_ink(int icon, int x, int y, int color)
{
    x += 3;
    y += 3;
    if (x < -1 || y < -1 || x > MARK_SIDE || y > MARK_SIDE)
        return 0;
    if (mark_ink(icon, x, y))
        return color;
    int around = mark_row(icon, y - 1) | mark_row(icon, y) | mark_row(icon, y + 1);
    return around << 2 >> (x + 1) & 7 ? NIGHT : 0;
}

void chart_icon(int x, int y, int icon, int color, bool (*inside)(int x, int y))
{
    // Soronként számol: a tinta körül egy képpontnyi sötét szegély van.
    for (int j = -4; j <= 4; j++)
    {
        int ink = mark_row(icon, j + 3) << 1;
        int edge = mark_row(icon, j + 2) | mark_row(icon, j + 3) | mark_row(icon, j + 4);
        edge |= edge << 1 | edge << 2;
        for (int i = -4; i <= 4; i++)
            if (edge >> (i + 4) & 1 && (!inside || inside(x + i, y + j)))
                ui_row(y + j)[x + i] = ink >> (i + 4) & 1 ? color : NIGHT;
    }
}

int chart_arrow_ink(int x, int y, int32_t fx, int32_t fy)
{
    int ahead = (x * fx + y * fy) >> 8;                    // 16 = egy képpont
    int side = (x * fy - y * fx) >> 8;
    side = side < 0 ? -side : side;
    int edge = ahead < -72 ? 99 : side * 2 + ahead - 104;  // A háromszög széle 0
    if (edge > 0 || ahead <= -64 + side / 2)
        return 0;
    return edge > -36 || ahead < -40 + side / 2 ? UI_INK : UI_WHITE;
}

// Háromszög, amerre a kobold néz.
void chart_arrow(int at_x, int at_y, int16_t yaw)
{
    int32_t fx = sinLerp(yaw), fy = cosLerp(yaw);
    for (int y = -8; y <= 8; y++)
        for (int x = -8; x <= 8; x++)
        {
            int ink = chart_arrow_ink(x, y, fx, fy);
            if (ink)
                ui_row(at_y + y)[at_x + x] = ink;
        }
}

int chart_gate_icon(int gate, int *color, See *kind)
{
    static const uint8_t icons[] = { MARK_DOOR, MARK_BOAT, MARK_SKULL, MARK_PORTAL, MARK_PORTAL, MARK_CAVE };
    static const uint8_t colors[] = { GOLD, BLUE, PLUM, MINT, UI_RED, PAPER };
    const Passage *g = &gates[gate];
    *kind = g->kind == PASS_HALL ? SEE_HALL : SEE_GATE;
    *color = colors[g->kind];
    return icons[g->kind];
}

// A mostani küldetése a legfontosabb, de ha azt elrejtették, a mestersége szerint látszik.
int chart_npc_icon(int npc, int *color, See *kind)
{
    const Npc *n = &npcs[npc];
    if (n->shape == LOOK_NONE || !n->name[0] || !town_here(n))
        return -1;
    if (town_task(n) && chart_sees(SEE_QUEST))
    {
        char role = town_role(n)[0];
        if (role == '!' || role == '?')
        {
            *kind = SEE_QUEST;
            *color = role == '!' ? GOLD : MINT;
            return role == '!' ? MARK_ASK : MARK_DONE;
        }
    }
    bool master = n->trade == TRADE_ORDERS || (n->trade > TRADE_MASTER && n->trade < TRADE_MASTER + PROF_COUNT);
    *kind = master ? SEE_MASTER : n->trade != TRADE_NONE ? SEE_SHOP : SEE_FOLK;
    *color = master ? MINT : n->trade != TRADE_NONE ? BLUE : PAPER;
    return mark_trade(n->trade);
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
static int point_x(int x) { return CHART_X + floor_div(x * 256 + 128 - origin_x, step); }
static int point_y(int z) { return CHART_Y + floor_div(z * 256 + 128 - origin_z, step); }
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
    // A képpontok rácsa a világhoz kötött: így mozgatva minden képpont ugyanaz marad.
    origin_x = floor_div(axis(center_x, full.x, full.w, CHART_W), step) * step;
    origin_z = floor_div(axis(center_z, full.z, full.h, CHART_H), step) * step;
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
    *a = (origin_x + (x - CHART_X) * step) >> 8;
    *b = (origin_z + (y - CHART_Y) * step) >> 8;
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
        follow = true;
        zoom = page = 0;
    }
    // Séta közben csak akkor igazodik, ha a szélhez közeledünk: az új rajz drága.
    if (follow && (moved || abs(x * 256 + 128 - center_x) > CHART_W / 4 * step || abs(z * 256 + 128 - center_z) > CHART_H / 4 * step))
        look_there(x, z);
    aim_view();
}

// --- A rajz -----------------------------------------------------------------

enum { OCEAN = UI_FREE, WAVE, SHOAL, FOAM, FIR, LEAF, SHALE, CLIFF };
static const uint16_t sea_palette[] = {
    RGB15(5, 12, 15), RGB15(6, 15, 17), RGB15(11, 21, 21), RGB15(30, 27, 19),
    RGB15(4, 10, 7), RGB15(11, 18, 8), RGB15(11, 8, 7), RGB15(23, 18, 13) };

// A kész rajznak csak ez a része készül most: mozgatáskor elég a frissen előbukkant sáv.
static struct { int x0, y0, x1, y1; } patch;

static void stamp(int x, int y, int w, const char *pattern)
{
    static const uint8_t colors[] = { NIGHT, FOAM, FIR, LEAF, SHALE, CLIFF, GOLD, ROSE, PAPER };
    for (int b = y; *pattern; b++, pattern += w)
        for (int i = 0; i < w && b >= patch.y0 && b < patch.y1; i++)
            if (pattern[i] != '.' && x + i >= patch.x0 && x + i < patch.x1)
                chart[b][x + i] = colors[pattern[i] - '0'];
}

// A nyers réteg: képpontonként a talaj színe, part és fák nélkül. A kép szélén túl is
// kell belőle pár képpont, mert a part vonala és a fák rajza a szomszédokból adódik.
#define RIM 8
static uint8_t raw[CHART_H + 2 * RIM][CHART_W + 2 * RIM];

// A hely mezőinek színe. Egyszer számolja ki, a nagyítás és a húzás már ebből él.
#define PLAN_CELLS 132 // A főváros 128 széles
static uint8_t plan[PLAN_CELLS][PLAN_CELLS];
static Area plan_of;

_Static_assert(PLAN_CELLS <= CHART_H + 2 * RIM && PLAN_CELLS <= CHART_W + 2 * RIM, "A felmérés jegyzete elfér a nyers rétegben");
void chart_forget(void)
{
    plan_of.w = 0;
    if (made.local) // Csukott térképnél is: különben nyitáskor a régi rajz maradna
        made.step = 0;
}

static void survey(void)
{
    if (plan_of.x == full.x && plan_of.z == full.z && plan_of.w == full.w && plan_of.h == full.h)
        return;
    plan_of = full;
    int wide = full.w < PLAN_CELLS ? full.w : PLAN_CELLS, deep = full.h < PLAN_CELLS ? full.h : PLAN_CELLS;
    for (int j = 0; j < deep; j++)
        for (int i = 0; i < wide; i++)
        {
            GroundId ground;
            PropId prop;
            world_both(full.x + i, full.z + j, &ground, &prop);
            bool dark = delve_dark(full.x + i, full.z + j);
            plan[j][i] = dark ? NIGHT : minimap_ground_color(ground);
            raw[j][i] = dark ? PROP_NONE : prop; // A nyers réteg most úgyis újrarajzolódik, addig jó jegyzetnek
        }
    for (int j = 0; j < deep; j++)
        for (int i = 0; i < wide; i++)
        {
            PropId prop = raw[j][i];
            int color = minimap_prop_color(prop), half = world_prop_reach(prop, full.z + j);
            for (int b = j - half; b <= j + half && color >= 0; b++)
                for (int a = i - half; a <= i + half; a++)
                    if (a >= 0 && a < wide && b >= 0 && b < deep)
                        plan[b][a] = color;
        }
}

#define RAW(x, y) raw[(y) + RIM][(x) + RIM]

// Település, szoba, csarnok: a talaj és a tárgyak valódi alaprajza.
static void raw_plan(int x0, int y0, int x1, int y1)
{
    bool inside = indoor(full.z);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
        {
            int a = (origin_x + x * step) >> 8, b = (origin_z + y * step) >> 8, i = a - full.x, j = b - full.z;
            if (within(full, a, b) && i < PLAN_CELLS && j < PLAN_CELLS)
                RAW(x, y) = plan[j][i];
            else // A település körül a vadon csak nagyjából látszik
                RAW(x, y) = inside ? NIGHT : minimap_ground_color(globe_at(a, b) & GLOBE_GROUND);
        }
}

// Egy mező a világképen közelről: GLOBE_ bitek, mint a kész képen.
static int exact_cell(int a, int b)
{
    static const uint8_t woods[] = { PROP_TREE, PROP_ELDER_TREE, PROP_PINE, PROP_BIRCH, PROP_MANGROVE, PROP_PALM,
                                     PROP_GOLD_TREE, PROP_DEAD_TREE, PROP_BIG_MUSHROOM, PROP_GLOW_SHROOM, PROP_GIANT_TREE };
    GroundId ground;
    PropId prop;
    world_both(a, b, &ground, &prop);
    int cell = ground | (globe_at(a, b) & (GLOBE_LIT | GLOBE_DARK));
    if (memchr(woods, prop, sizeof(woods)))
        return cell | GLOBE_WOOD;
    return world_prop_reach(prop, b) || prop == PROP_WALL || prop == PROP_CAVE_WALL ? cell | GLOBE_BLOCKED : cell;
}

// A már kiszámolt mezők. Egy mező drága, ezért sem mozgatáskor, sem nagyításkor nem
// készül el kétszer. Ami még nincs meg, annak a helyén a durvább világkép látszik, és
// a chart_drag képkockánként pótol belőle párat.
#define KNOWN 128 // Kettő hatványa, a legnagyobb közeli kép elfér benne
static struct { uint16_t tag[KNOWN]; uint8_t cell[KNOWN]; } known[KNOWN];
static int lacking_from, lacking_to; // A rajz ezen sorai közt van még hiány

static uint16_t tag_of(int a, int b) { return 1 + (a >> 7) + (b >> 7) * 64; }
static bool is_known(int a, int b) { return known[b & (KNOWN - 1)].tag[a & (KNOWN - 1)] == tag_of(a, b); }

static int near_cell(int a, int b, int y)
{
    if (is_known(a, b))
        return known[b & (KNOWN - 1)].cell[a & (KNOWN - 1)];
    if (y < lacking_from)
        lacking_from = y;
    if (y >= lacking_to)
        lacking_to = y + 1;
    return globe_at(a, b);
}

// A rajz szemcséi és fái a világhoz kötöttek, nem a képernyőhöz: mozgatva sem változnak.
static int grid_x, grid_z; // A bal felső képpont sorszáma a világban

// Távolról az út vékonyabb egy képpontnál, ezért a világkép minden mezőjét megnézi,
// ami a rajz sorára esik: négyet egyszerre, mert a legtöbb helyen nincs út.
#define WIDEST 6 // Ennyi mezőt fog át egy képpont legmesszebbről
typedef struct { int16_t from, to; } Span; // A világkép oszlopai egy képpont alatt
static void find_roads(uint8_t *road, const Span *spans, int x0, int x1, int b, int deep)
{
    memset(road + x0, 0, x1 - x0);
    int bottom = fx_clamp(globe_of(b + (deep - 1) * 9 / 2) + 1, 0, GLOBE_D);
    for (int row = fx_clamp(globe_of(b), 0, GLOBE_D); row < bottom; row++)
    {
        const uint8_t *globe = baked()->globe[row];
        int x = x0, end = spans[x1 - 1].to;
        for (int g = spans[x0].from; g < end; g++)
        {
            if (!((uintptr_t)(globe + g) & 3))
            {
                // Van-e a négy bájt közt GROUND_PATH: a különbségben nulla fél bájt.
                #define FOUR ((*(const uint32_t *)(globe + g) ^ GROUND_PATH * 0x01010101u) & GLOBE_GROUND * 0x01010101u)
                while (g < end && !((FOUR - 0x01010101u) & 0x80808080u))
                    g += 4;
                #undef FOUR
                if (g >= end)
                    break;
            }
            if ((globe[g] & GLOBE_GROUND) != GROUND_PATH)
                continue;
            while (x < x1 && spans[x].to <= g)
                x++;
            for (int k = x; k < x1 && spans[k].from <= g; k++)
                road[k] = 1;
        }
    }
}

static void raw_world(int x0, int y0, int x1, int y1)
{
    int wide = fx_clamp((step / 128 + 8) / 9, 1, WIDEST);
    static Span spans[CHART_W + 2 * RIM];
    static uint8_t roads[CHART_W + 2 * RIM];
    bool near = step <= EXACT;
    for (int x = x0; x < x1 && !near; x++)
    {
        int a = ((grid_x + x) * step) >> 8;
        spans[x + RIM] = (Span){ fx_clamp(globe_of(a), 0, GLOBE_W), fx_clamp(globe_of(a + (wide - 1) * 9 / 2) + 1, 0, GLOBE_W) };
    }
    for (int y = y0; y < y1; y++)
    {
        int v = grid_z + y, b = (v * step) >> 8;
        if (!near)
            find_roads(roads, spans, x0 + RIM, x1 + RIM, b, wide);
        for (int x = x0; x < x1; x++)
        {
            int u = grid_x + x, a = (u * step) >> 8;
            int grain = ((unsigned)u * 31 + v * 73 + (unsigned)u * v * 7) % 101;
            RAW(x, y) = grain < 8 ? WAVE : OCEAN;
            if (!within(full, a, b))
                continue;
            int cell = near ? near_cell(a, b, y) : globe_at(a, b), ground = cell & GLOBE_GROUND;
            bool road = near ? ground == GROUND_PATH : roads[x + RIM];
            if (ground == GROUND_WATER && !road)
                continue;
            int color = minimap_ground_color(ground) + (cell & GLOBE_DARK ? 1 : cell & GLOBE_LIT ? 0 : grain < 24);
            if (road || ground == GROUND_BRIDGE)
                color = GOLD;
            else if (cell & GLOBE_BLOCKED)
                color = cell & GLOBE_LIT ? CLIFF : SHALE;
            else if (cell & GLOBE_WOOD)
                color = grain < 30 ? LEAF : FIR;
            RAW(x, y) = color;
        }
    }
}

// Part: a víz képpontja a szomszédai szerint. A víz négy árnyalata egymás mellett van a palettán.
static int shore(int x, int y)
{
    int c = RAW(x, y);
    if (c < OCEAN || c > WAVE)
        return c;
    if (RAW(x, y - 1) < OCEAN)
        return CLIFF;
    if (RAW(x, y + 1) < OCEAN || RAW(x - 1, y) < OCEAN || RAW(x + 1, y) < OCEAN)
        return FOAM;
    return c;
}

// A kész rajz a megadott képpontokon.
static void finish(int x0, int y0, int x1, int y1)
{
    patch.x0 = x0, patch.y0 = y0, patch.x1 = x1, patch.y1 = y1;
    // A part képpontjai három soronként: mindegyiket az alatta és a fölötte lévő is nézi.
    static uint8_t shores[3][CHART_W + 2];
    for (int y = y0 - 1; y < y0 + 1 && state == WORLD; y++)
        for (int x = x0 - 1; x <= x1; x++)
            shores[(y + 3) % 3][x + 1] = shore(x, y);
    for (int y = y0; y < y1; y++)
    {
        if (state != WORLD)
        {
            memcpy(&chart[y][x0], &RAW(x0, y), x1 - x0);
            continue;
        }
        for (int x = x0 - 1; x <= x1; x++)
            shores[(y + 4) % 3][x + 1] = shore(x, y + 1);
        const uint8_t *up = shores[(y + 2) % 3] + 1, *here = shores[y % 3] + 1, *down = shores[(y + 1) % 3] + 1;
        for (int x = x0; x < x1; x++)
        {
            int c = here[x];
            #define WET(c) ((c) >= FOAM)
            if (c >= OCEAN && c <= WAVE && (WET(up[x]) || WET(down[x]) || WET(here[x - 1]) || WET(here[x + 1])))
                c = SHOAL;
            #undef WET
            chart[y][x] = c;
        }
    }
    if (state != WORLD)
        return;
    // A fák és a hegyek rajza a sáv mellől is belóghat.
    int rock = minimap_ground_color(GROUND_ROCK), snow = minimap_ground_color(GROUND_SNOW);
    for (int y = y0 - 2; y < y1 + 5; y++)
        for (int x = x0 - 4; x < x1 + 4; x++)
        {
            int c = RAW(x, y), u = grid_x + x, v = grid_z + y;
            if (c == FIR && (unsigned)(u * 7 + v * 13) % 5 == 0)
                stamp(x - 1, y - 2, 3, ".2." "232" "222" ".4.");
            else if ((c == rock || c == snow) && (unsigned)(u * 3 + v * 17) % 37 == 0)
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

static void raw_fill(int x0, int y0, int x1, int y1)
{
    if (state == LOCAL)
        raw_plan(x0, y0, x1, y1);
    else
        raw_world(x0, y0, x1, y1);
}

// Elcsúsztatja a kész képet, és csak a sávokat számolja ki, amik most kerültek bele.
static void scroll(int dx, int dy)
{
    int from = dy > 0 ? 0 : CHART_H + 2 * RIM - 1, way = dy > 0 ? 1 : -1;
    for (int i = 0, y = from; i < CHART_H + 2 * RIM - abs(dy); i++, y += way)
        memmove(raw[y] + (dx < 0 ? -dx : 0), raw[y + dy] + (dx > 0 ? dx : 0), CHART_W + 2 * RIM - abs(dx));
    from = dy > 0 ? 0 : CHART_H - 1;
    for (int i = 0, y = from; i < CHART_H - abs(dy); i++, y += way)
        memmove(chart[y] + (dx < 0 ? -dx : 0), chart[y + dy] + (dx > 0 ? dx : 0), CHART_W - abs(dx));
    lacking_from = fx_clamp(lacking_from - dy, -RIM, CHART_H + RIM);
    lacking_to = fx_clamp(lacking_to - dy, -RIM, CHART_H + RIM);
    if (lacking_from >= lacking_to)
    {
        lacking_from = CHART_H + RIM;
        lacking_to = -RIM;
    }
    // A nyers rétegben a perem is mozdult: ott a sáv a peremen túlról jön.
    if (dx)
        raw_fill(dx > 0 ? CHART_W + RIM - dx : -RIM, -RIM, dx > 0 ? CHART_W + RIM : -RIM - dx, CHART_H + RIM);
    if (dy)
        raw_fill(-RIM, dy > 0 ? CHART_H + RIM - dy : -RIM, CHART_W + RIM, dy > 0 ? CHART_H + RIM : -RIM - dy);
    if (dx)
        finish(dx > 0 ? CHART_W - dx : 0, 0, dx > 0 ? CHART_W : -dx, CHART_H);
    if (dy)
        finish(0, dy > 0 ? CHART_H - dy : 0, CHART_W, dy > 0 ? CHART_H : -dy);
}

static void make_chart(void)
{
    bool local = state == LOCAL;
    bool same = made.step == step && made.local == local && made.area.x == full.x && made.area.z == full.z
                && made.area.w == full.w && made.area.h == full.h;
    if (same && made.x == origin_x && made.z == origin_z)
        return;
    int dx = same ? (origin_x - made.x) / step : 0, dy = same ? (origin_z - made.z) / step : 0;
    made.area = full;
    made.x = origin_x;
    made.z = origin_z;
    made.step = step;
    made.local = local;
    grid_x = floor_div(origin_x, step);
    grid_z = floor_div(origin_z, step);
    if (local)
        survey();
    if (same && abs(dx) < CHART_W && abs(dy) < CHART_H)
    {
        scroll(dx, dy);
        return;
    }
    lacking_from = CHART_H + RIM;
    lacking_to = -RIM;
    raw_fill(-RIM, -RIM, CHART_W + RIM, CHART_H + RIM);
    finish(0, 0, CHART_W, CHART_H);
}

// Képkockánként pár hiányzó mező. Amint egy sáv megvan, az élesebb rajz a helyére kerül.
static void refine(void)
{
    if (state != WORLD || made.local || made.step != step || step > EXACT || lacking_from >= lacking_to)
        return;
    enum { BAND = 12 };
    int started = load_line(), done = 0;
    int from = lacking_from, to = from + BAND < lacking_to ? from + BAND : lacking_to;
    int a0 = (grid_x - RIM) * step >> 8, a1 = (grid_x + CHART_W + RIM - 1) * step >> 8;
    int b0 = (grid_z + from) * step >> 8, b1 = (grid_z + to - 1) * step >> 8;
    for (int b = b0; b <= b1; b++)
        for (int a = a0; a <= a1; a++)
        {
            if (!within(full, a, b) || is_known(a, b))
                continue;
            if (done++ >= 8 && load_since(started) > 40)
                return; // A többi a következő képkockáké
            known[b & (KNOWN - 1)].cell[a & (KNOWN - 1)] = exact_cell(a, b);
            known[b & (KNOWN - 1)].tag[a & (KNOWN - 1)] = tag_of(a, b);
        }
    lacking_from = to;
    int keep = lacking_to;
    raw_fill(-RIM, from, CHART_W + RIM, to);
    lacking_from = to;
    lacking_to = keep;
    // A sáv szélén a szomszéd sorok fái és partja is változhat.
    finish(0, fx_clamp(from - 5, 0, CHART_H), CHART_W, fx_clamp(to + 3, 0, CHART_H));
    if (lacking_from >= lacking_to)
    {
        lacking_from = CHART_H + RIM;
        lacking_to = -RIM;
    }
    dirty = true;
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
    const char *about;        // Mire jó
    const char *more[2];      // Akik ugyanott vannak
    int quest;                // A saját küldetésem helye a naplóban + 1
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
            if (marks[i].count < 3)
                marks[i].more[marks[i].count - 1] = name;
            marks[i].count++;
            return &marks[i];
        }
    if (town)
        place = town->name;
    if (mark_count == MARKS)
        return NULL;
    marks[mark_count] = (Mark){ x, z, px, py, icon, color, 1, house, name, place, NULL, { NULL }, 0 };
    return &marks[mark_count++];
}

static void about(Mark *m, const char *text)
{
    if (m && !m->about)
        m->about = text;
}

// Mi hol van most. A fontosabb jelek kerülnek előre, az összeolvadt házé az első.
static void collect(const Hero *hero)
{
    const HostPacket *v = net_party();
    bool inside = state == LOCAL && indoor(hero->z >> 12);
    mark_count = 0;
    // A felvett küldetéseim helye. A leadhatót a gazdája jele mutatja, a követettet a nagy cél.
    for (int slot = 0; slot < LOG_ROOM && chart_sees(SEE_QUEST) && !inside; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        const Agenda *a = agenda_at(slot);
        if (!q || a->far <= AGENDA_HERE || slot == panel_tracked() || journal_ready(&journal_mine, slot) || !within(full, a->x, a->z))
            continue;
        Mark *m = add_mark(a->x, a->z, MARK_CROSS, GOLD, q->title, NULL, false);
        if (!m)
            continue;
        m->about = q->goal;
        m->quest = slot + 1;
    }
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
            about(add_mark(x, z, icon, color, npcs[i].name, place, true), mark_trade_text(npcs[i].trade));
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
            about(add_mark(g->x, g->z, icon, color, g->label, NULL, door),
                  mark_gate_text(g->kind));
    }
    for (int i = 0; i < SKY_COUNT && state == WORLD && chart_sees(SEE_GATE); i++)
        if (within(full, sky_isles[i].x, sky_isles[i].z))
            about(add_mark(sky_isles[i].x, sky_isles[i].z, MARK_GEM, MINT, "Égi sziget", NULL, false), "Csak repülő hátassal érhető el.");
    // A reptetőmesterek minden nagyításnál látszanak. Ahol még nem járt, ott halványabb.
    for (int i = 0; i < rest_count() && chart_sees(SEE_GATE) && !inside; i++)
    {
        const Rest *r = rest_at(i);
        if (r->town < 0 || !within(full, r->x, r->z))
            continue;
        bool found = rest_found >> r->town & 1;
        Mark *m = add_mark(r->x, r->z, MARK_BIRD, found ? MINT : PAPER, "Reptetőmester", NULL, false);
        if (!m)
            continue;
        m->about = found ? "Repülőjárat a többi városba." : "Repülőjárat. Menj oda, és onnantól ide is jár.";
        m->place = settlements[r->town].name;
        if (state != WORLD || step <= 64)
            continue;
        // Messziről a település többi jele mellé kerül, hogy ne takarja el semmi.
        m->px = fx_clamp(m->px + 8, CHART_X + 4, CHART_X + CHART_W - 5);
        m->py = fx_clamp(m->py - 6, CHART_Y + 4, CHART_Y + CHART_H - 5);
    }
    // Az út menti fogadók, ha már nem érnének egymásra.
    for (int i = 0; i < rest_count() && state == WORLD && step <= 512 && chart_sees(SEE_SHOP); i++)
        if (rest_at(i)->town < 0 && within(full, rest_at(i)->x, rest_at(i)->z))
            about(add_mark(rest_at(i)->x, rest_at(i)->z, MARK_BED, GOLD, "Fogadó", NULL, false), "Pihenés, bolt és munka az út mellett.");
    if (!chart_sees(SEE_EVENT))
        return;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const Grudge *g = &v->live.grudges[i];
        const Camp *lair = g->camp ? camp_at(g->camp - 1) : NULL;
        if (lair && v->players[i].id && within(full, lair->x, lair->z))
            about(add_mark(lair->x, lair->z, MARK_STAR, ROSE, grudge_name(g), NULL, false), "Leterített valakit. Állj bosszút, értékes zsákmány jár érte.");
    }
    const HappenView *happen = &v->live.happen;
    if (happen->kind && happen->state < HAPPEN_WON && within(full, happen->x / 16, happen->y / 16))
        about(add_mark(happen->x / 16, happen->y / 16, MARK_STAR, ROSE, "Világesemény", NULL, false), "Most történik. Siess oda, jutalom jár érte.");
    // A maffiák bandái, ahogy épp járják az utakat.
    for (int i = 0, family, x, z; i < GANGS && state == WORLD; i++)
        if (mafia_ui_spot(i, &family, &x, &z) && within(full, x, z))
        {
            uint8_t bits = ties_bits(&ties_mine) >> family;
            about(add_mark(x, z, MARK_HAT, bits & 1 ? ROSE : bits & 8 ? MINT : PLUM, family_name(family),
                     bits & 1 ? "Haragszanak rád" : bits & 8 ? "Barátok" : "Üzletelő banda", false),
                  "Maffia járőr: üzletelni vagy verekedni lehet.");
        }
    int hall = inside ? delve_hall(hero->x >> 12, hero->z >> 12) : -1;
    const DelveRoom *room;
    for (int i = 0; hall >= 0 && (room = delve_room(hall, i)); i++)
    {
        const DelveView *d = &v->live.delve;
        int x, z, mini = delve_mini(hall, i);
        if (d->hall != hall + 1 || !(d->seen >> i & 1))
            continue;
        bool over = d->done >> i & 1;
        delve_center(hall, i, &x, &z);
        if (mini >= 0 || room->kind == DELVE_MAIN)
            about(add_mark(x, z, MARK_SKULL, over ? MUTE : ROSE, content_mob(mini >= 0 ? mini_boss(hall, mini) : hall_boss(hall))->name, NULL, false),
                  over ? "Legyőztétek." : mini >= 0 ? "Kisboss. Egy trükkje van, azt tanuld meg." : "A dungeon ura.");
        int fx, fz;
        if (room->kind == DELVE_MAIN && delve_fairy(hall, &fx, &fz))
            about(add_mark(fx, fz, MARK_DOOR, MINT, "Füstike, a tündér", NULL, false), "Az A gombra kivisz a dungeonből.");
        delve_chest(hall, i, &x, &z);
        if (delve_has_chest(room) && !(d->looted >> i & 1))
            about(add_mark(x, z, MARK_CHEST, GOLD, "Láda", NULL, false), room->kind == DELVE_SECRET ? "Titkos kincs." : "Zárva. A kulcs egy kisbossnál van.");
    }
    int kin = v->rewards[net_local_slot()].breed;
    // A Nagyfülű a ritka szörnyeket is meghallja.
    for (int i = 0; i < MOB_COUNT && kin == BREED_EARED && state == WORLD; i++)
        if (v->mobs[i].hp && mob_rare(v->mobs[i].kind) && within(full, v->mobs[i].x / 16, v->mobs[i].y / 16))
            about(add_mark(v->mobs[i].x / 16, v->mobs[i].y / 16, MARK_STAR, GOLD, "Ritka szörny", NULL, false), "Hallod, ahogy szuszog.");
    // A saját mesterségem lelőhelyei, ha már elég nagy a kép hozzá.
    if (step > 128)
        return;
    int reach = CHART_W * step / 512 + 1;
    BAKED_NEAR(i, baked()->node_first, (origin_x + CHART_W * step / 2) >> 8, (origin_z + CHART_H * step / 2) >> 8, reach)
    {
        const Node *n = node_at(i);
        if (within(full, n->x, n->z) && on_chart(point_x(n->x), point_y(n->z))
            && !craft_node_taken(&v->craft, i))
        {
            if (n->group == GROUP_CHEST && (kin == BREED_EARED || knack_mine & KNACK_BIT(KNACK_NOSE)))
                about(add_mark(n->x, n->z, MARK_GEM, ROSE, "Láda", NULL, false), "Hallod, ahogy nyikorog a zárja.");
            else if (n->group < GATHER_GROUPS && (badge_master(trades_badge(&trades_mine, &craft_mine), n->group) || (kin == BREED_HORNED && n->group == GROUP_HERB)))
                about(add_mark(n->x, n->z, MARK_GEM, BLUE, craft_kind_name(craft_gathered(n->group, n->tier)), NULL, false), "Lelőhely, itt gyűjthetsz.");
        }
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
                                      v->rewards[i].hp ? UI_RAMP(RAMP_FREE, i) : UI_RED, 1, false, mate_names[i], NULL, "A csapattársad.", { NULL }, 0 };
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
static void ink_draw(int who, int i)
{
    int from[2], to[2], color;
    if (!ink_line(who, i, from, to, &color))
        return;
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

void chart_unmark(void)
{
    if (pin.set)
        caption[0] = 0;
    pin.set = false;
    dirty = true;
}

void chart_mark(int x, int z)
{
    pin.x = x;
    pin.z = z;
    pin.set = dirty = true;
    caption[0] = 0;
}

// A megérintett jel kártyája a képernyő alján: mi ez, mire jó, és oda is vezet.
static struct
{
    bool shown;
    int x, z, icon, color;
    char title[56], more[80];
    const char *about;
    int quest;
} info;

static void info_mark(const Mark *m)
{
    int n = snprintf(info.title, sizeof(info.title), "%s", m->name);
    const char *job = folk_job(m->name);
    if (job && n < (int)sizeof(info.title))
        snprintf(info.title + n, sizeof(info.title) - n, ", %s", job);
    info.about = m->icon == MARK_ASK ? "Küldetést ad!" : m->icon == MARK_DONE ? "Nála van a jutalmad!" : m->about ? m->about : "";
    info.x = m->x;
    info.z = m->z;
    info.icon = m->icon;
    info.color = m->color;
    info.shown = true;
    info.more[0] = 0;
    info.quest = m->quest;
    if (m->quest)
    {
        const LogEntry *e = &journal_mine.log[m->quest - 1];
        snprintf(info.more, sizeof(info.more), "%d / %d   %d m", e->count, journal_at(&journal_mine, m->quest - 1)->count, agenda_at(m->quest - 1)->far);
        return;
    }
    n = m->place ? snprintf(info.more, sizeof(info.more), "%s%s", m->place, m->count > 1 ? ": " : "") : 0;
    if (m->count > 1 && n < (int)sizeof(info.more))
        n += snprintf(info.more + n, sizeof(info.more) - n, "%s%s", m->place ? "" : "Itt van még: ", m->more[0]);
    if (m->count > 2 && n < (int)sizeof(info.more))
        n += snprintf(info.more + n, sizeof(info.more) - n, ", %s", m->more[1]);
    if (m->count > 3 && n < (int)sizeof(info.more))
        snprintf(info.more + n, sizeof(info.more) - n, " +%d", m->count - 3);
}

#define INFO_H 47
#define INFO_GO 66 // Az Odavezet gomb szélessége
// Ha a jel lent van, a kártya fent nyílik, hogy ne takarja el.
static int info_y(void) { return point_y(info.z) > CHART_Y + CHART_H - INFO_H - 12 ? CHART_Y : CHART_Y + CHART_H - INFO_H; }

static void cut_text(char *text, int room)
{
    while (ui_text_width(text) > room && strrchr(text, ' '))
        *strrchr(text, ' ') = 0;
}

static bool info_target(void) { return pin.set && pin.x == info.x && pin.z == info.z; }

static void draw_info(void)
{
    char text[80];
    int y = info_y(), x = point_x(info.x), z = point_y(info.z);
    if (on_chart(x - 7, z - 7) && on_chart(x + 7, z + 7))
        ui_outline(x - 6, z - 6, 13, 13, UI_WHITE);
    card(3, y, 250, INFO_H, INK);
    ui_outline(4, y + 1, 248, INFO_H - 2, GOLD);
    if (info.icon >= 0)
        chart_icon(14, y + 11, info.icon, info.color, NULL);
    snprintf(text, sizeof(text), "%s", info.title);
    cut_text(text, 215);
    label(24, y + 5, GOLD, text);
    ui_text_center(243, y + 5, "x", MUTE, false);
    snprintf(text, sizeof(text), "%s", info.about);
    label(9, y + 18, PAPER, text);
    snprintf(text, sizeof(text), "%s", info.more);
    cut_text(text, indoor(info.z) ? 236 : 236 - INFO_GO);
    label(9, y + 31, MUTE, text);
    if (indoor(info.z))
        return;
    bool set = info_target();
    card(249 - INFO_GO, y + INFO_H - 18, INFO_GO, 15, set ? SLATE : GOLD);
    ui_text_center(249 - INFO_GO / 2, y + INFO_H - 16, info.quest ? "Követem" : set ? "Ne vezess" : "Odavezet", set ? PAPER : NIGHT, false);
}

// Igaz, ha a kártya vette el az érintést.
static bool info_touch(int x, int y)
{
    if (!info.shown || y < info_y() || y >= info_y() + INFO_H)
        return false;
    if (!indoor(info.z) && x >= 249 - INFO_GO && y >= info_y() + INFO_H - 20)
    {
        if (info.quest)
        {
            panel_track(info.quest - 1);
            chart_unmark();
        }
        else if (info_target())
            chart_unmark();
        else
            chart_mark(info.x, info.z);
    }
    info.shown = false;
    return true;
}

// Rövid érintés: a jelről megmondja, mi az. Üres helyre bökve oda kerül a saját
// cél, a saját célra bökve az eltűnik.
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
        info_mark(hit);
        return;
    }
    if (!land)
        return;
    caption[0] = 0;
    if (pin.set && abs(point_x(pin.x) - x) < 9 && abs(point_y(pin.z) - y) < 9)
    {
        pin.set = false;
        return;
    }
    if (!indoor(b))
        chart_mark(a, b);
}

void chart_drag(const Input *input)
{
    if (state == CLOSED)
    {
        pen = false;
        stylus = FREE;
        return;
    }
    refine();
    if (stylus == FREE)
        return;
    if (!(input->held & KEY_TOUCH) || input->pressed & KEY_TOUCH)
    {
        if (stylus == HELD)
            tap(from_x, from_y);
        else if (stylus == SLIDING)
        {
            // Ahol megállt, onnan indul a következő húzás, akkor is, ha a szélnek feszült.
            center_x = origin_x + CHART_W * step / 2;
            center_z = origin_z + CHART_H * step / 2;
        }
        stylus = FREE;
        dirty = true;
        return;
    }
    int x = input->touch_x, y = input->touch_y, a, b;
    if (stylus == WRITING)
    {
        if (cell_at(x, y, &a, &b) && ink_to(a, b, 1 + 2 * step / 256))
            ink_draw(INK_ME, ink_mine.count - 1);
        return;
    }
    if (stylus == HELD && abs(x - from_x) <= TAP && abs(y - from_y) <= TAP)
        return;
    if (stylus == HELD)
    {
        grab_x = origin_x + CHART_W * step / 2;
        grab_z = origin_z + CHART_H * step / 2;
        follow = false;
    }
    stylus = SLIDING;
    if (x == last_x && y == last_y)
        return;
    last_x = x;
    last_y = y;
    // Pontosan a tollat követi. A szélén túl az aim_view nem engedi.
    center_x = grab_x - (x - from_x) * step;
    center_z = grab_z - (y - from_y) * step;
    dirty = true;
}

// Egy sor a helyek listáján. A nevet NULL-lal adja vissza, ha nincs annyi.
typedef struct { const char *name; int x, z, icon, color; const char *about; uint8_t low, high; } Place;

// Zöld: nekem való. Piros: korai még. Szürke: kinőttem.
static int level_color(int low, int high)
{
    int mine = net_party()->rewards[net_local_slot()].progress.level;
    return mine + 2 < low ? ROSE : mine > high ? MUTE : MINT;
}

static bool place_at(const Hero *hero, int index, Place *out)
{
    if (state == WORLD)
    {
        int r = realm_shown(hero);
        if (!r && index < LANDS)
        {
            *out = (Place){ .name = lands[index].name, .x = lands[index].x, .z = lands[index].z, .icon = -1, .color = level_color(lands[index].low, lands[index].high),
                            .low = lands[index].low, .high = lands[index].high };
            return true;
        }
        index -= r ? 0 : LANDS;
        for (int i = 0; i < settlement_count; i++)
        {
            const Settlement *s = &settlements[i];
            if (realm(s->x, s->z) == r && !index--)
            {
                *out = (Place){ s->name, s->x + s->w / 2, s->z + s->h / 2, -1, PAPER, NULL, 0, 0 };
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
            *out = (Place){ npcs[i].name, x, z, icon, color, mark_trade_text(npcs[i].trade), 0, 0 };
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
        if (p.about)
            info_mark(&(Mark){ .x = p.x, .z = p.z, .icon = p.icon, .color = p.color, .count = 1, .name = p.name, .about = p.about });
    }
}

// A célhoz ugrik: a jelhez vagy a követett küldetéshez.
static void show_goal(const Hero *hero)
{
    int hx = hero->x >> 12, hz = hero->z >> 12, a, b;
    if (!chart_goal(net_local_slot(), panel_tracked(), &a, &b))
        return;
    if (state == LOCAL && !within(full, a, b))
        state = WORLD; // Ami nincs a helyen, azt a világtérkép mutatja
    if (state == WORLD)
    {
        surface(&hx, &hz);
        surface(&a, &b);
        shown_realm = realm(a, b);
        settle(hero);
        if (zoom < 2)
            zoom = 2;
    }
    look_there(a, b);
    follow = false;
}

bool chart_touch(const Hero *hero, int x, int y)
{
    dirty = true;
    if (info_touch(x, y))
        return true;
    info.shown = false;
    if (y < 19 && !pen && x < BACK_W + 4)
        return false; // Vissza az alapképernyőre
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
    else if (x >= KEYS_X - 1 && on_chart(x, y) && y < KEYS_Y + (pin.set ? 5 : 4) * KEY_STEP)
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
        else if (key == 3)
            show_goal(hero);
        else if (key == 4)
            chart_unmark();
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
    info.shown = false;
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
    const PlayerPacket *me = &net_party()->players[local];
    return town_goal(tracked, me->x / 16, me->y / 16, x, z);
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
    {
        route_update(x, z, tx, tz);
        if (!indoor(z))
            trail_update(hero->x, hero->z, tx, tz);
    }
    return there;
}

// --- Rajzolás ---------------------------------------------------------------

static void draw_chart(void)
{
    for (int y = 0; y < CHART_H; y++)
        memcpy(ui_row(y + CHART_Y) + CHART_X, chart[y], CHART_W);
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
    // Húzás közben az út nem változik, csak a helye a képen.
    static int count;
    if (stylus != SLIDING)
        count = route_trace(start_x, start_z, trail, TRAIL);
    // Vastag, sötét szélű szaggatott vonal: a sárga utaktól és a tájtól is elüt.
    for (int layer = 0; layer < 2; layer++)
        for (int i = 0, was_x = -99, was_y = -99, dash = 0; i < count; i++)
        {
            if (!within(full, trail[i].x, trail[i].z))
                continue;
            int px = point_x(trail[i].x), py = point_y(trail[i].z);
            if (abs(px - was_x) < 3 && abs(py - was_y) < 3)
                continue;
            was_x = px;
            was_y = py;
            dash++;
            if (!on_chart(px - 2, py - 2) || !on_chart(px + 2, py + 2))
                continue;
            if (!layer)
                ui_fill(px - 2, py - 2, 5, 5, NIGHT);
            else
                ui_fill(px - 1, py - 1, 3, 3, dash % 4 < 3 ? UI_WHITE : ROSE);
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
    int px = fx_clamp(point_x(a), CHART_X + 9, CHART_X + CHART_W - 10), py = fx_clamp(point_y(b), CHART_Y + 9, CHART_Y + CHART_H - 10);
    // Lüktető céltábla, benne zászló vagy a küldetés jele.
    static int beat;
    int r = 7 + (++beat & 1);
    ui_outline(px - r - 1, py - r - 1, 2 * r + 3, 2 * r + 3, NIGHT);
    ui_outline(px - r, py - r, 2 * r + 1, 2 * r + 1, pin.set ? ROSE : GOLD);
    ui_outline(px - r + 1, py - r + 1, 2 * r - 1, 2 * r - 1, pin.set ? ROSE : GOLD);
    ui_outline(px - r + 2, py - r + 2, 2 * r - 3, 2 * r - 3, NIGHT);
    chart_icon(px, py, pin.set ? MARK_FLAG : MARK_ASK, pin.set ? ROSE : GOLD, on_chart);
}

// Az egymás melletti feliratok nem csúszhatnak egymásra: az első szabad helyre kerül, vagy sehova.
static struct { int16_t left, right, y; } written[32];
static int written_count;

static void chart_note(int x, int y, const char *text, int color)
{
    static const int8_t shift[] = { 0, -21, 11, -32, 22 };
    int half = ui_text_width(text) / 2 + 1;
    x = fx_clamp(x, CHART_X + 1 + half, CHART_X + CHART_W - 2 - half);
    for (int k = 0; k < 5; k++)
    {
        int at = y + shift[k];
        bool free = at >= CHART_Y && at + 12 < CHART_Y + CHART_H;
        for (int i = 0; i < written_count; i++)
            free &= abs(written[i].y - at) >= 11 || x + half < written[i].left || x - half > written[i].right;
        if (!free)
            continue;
        chart_text(x, at, text, color);
        if (written_count < 32)
        {
            written[written_count].left = x - half;
            written[written_count].right = x + half;
            written[written_count++].y = at;
        }
        return;
    }
}

static void draw_marks(const Hero heroes[], int count, int local, int tracked)
{
    const Hero *h = &heroes[local];
    written_count = 0;
    // A társak rajza a sajátom alatt. A Csapat szűrő azt is elrejti.
    for (int who = 0; who < NET_MAX_PLAYERS && chart_sees(SEE_MATE); who++)
        for (int i = 0; i < ink_count(who) && who != local && net_party()->players[who].id; i++)
            ink_draw(who, i);
    for (int i = 0; i < ink_mine.count; i++)
        ink_draw(INK_ME, i);
    collect(h);
    for (int i = mark_count - 1; i >= 0; i--) // A fontosabb kerül felülre
        chart_icon(marks[i].px, marks[i].py, marks[i].icon, marks[i].color, on_chart);
    static const uint8_t far[5][2] = { { 0 }, { 26, 36 }, { 43, 50 }, { 17, 27 }, { 35, 44 } };
    if (state == WORLD && realm_shown(h))
    {
        const uint8_t *band = far[realm_shown(h)];
        char levels[32];
        snprintf(levels, sizeof(levels), "Szint: %d-%d", band[0], band[1]);
        chart_note(CHART_X + CHART_W / 2, CHART_Y + 4, levels, level_color(band[0], band[1]));
    }
    if (state == WORLD && step <= 512)
        for (int i = 0; i < settlement_count; i++)
        {
            const Settlement *s = &settlements[i];
            int x = s->x + s->w / 2, z = s->z + s->h / 2;
            if (within(full, x, z) && on_chart(point_x(x), point_y(z)))
                chart_note(point_x(x), point_y(z) + 4, s->name, PAPER);
        }
    // Messziről minden vidék ajánlott szintje.
    for (int i = 0; i < LANDS && state == WORLD && step > 512; i++)
        if (within(full, lands[i].x, lands[i].z) && on_chart(point_x(lands[i].x), point_y(lands[i].z)))
        {
            char levels[12];
            snprintf(levels, sizeof(levels), "%d-%d", lands[i].low, lands[i].high);
            chart_note(point_x(lands[i].x), point_y(lands[i].z) + 6, levels, level_color(lands[i].low, lands[i].high));
        }
    draw_goal(h, local, tracked);
    int x = h->x >> 12, z = h->z >> 12, first = mark_count;
    if (state == WORLD)
        surface(&x, &z);
    add_mates(heroes, count, local);
    for (int i = first; i < mark_count; i++)
        chart_icon(marks[i].px, marks[i].py, marks[i].icon, marks[i].color, on_chart);
    for (int i = first; i < mark_count; i++)
        chart_note(marks[i].px, marks[i].py + 5, marks[i].name, UI_WHITE);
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
    // A célhoz ugrás, és alatta a saját jel törlése.
    card(KEYS_X, KEYS_Y + 3 * KEY_STEP, 16, 16, SLATE);
    chart_icon(KEYS_X + 8, KEYS_Y + 3 * KEY_STEP + 8, pin.set ? MARK_FLAG : MARK_ASK, pin.set ? ROSE : GOLD, NULL);
    if (!pin.set)
        return;
    card(KEYS_X, KEYS_Y + 4 * KEY_STEP, 16, 16, SLATE);
    chart_icon(KEYS_X + 8, KEYS_Y + 4 * KEY_STEP + 8, MARK_CROSS, UI_RED, NULL);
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
        card(4, 2, BACK_W, 15, GOLD);
        ui_text_center(4 + BACK_W / 2, 4, "Vissza", NIGHT, false);
        char name[40];
        snprintf(name, sizeof(name), "%s", state == WORLD ? realm_names[realm_shown(h)] : town ? town->name : world_place_name(x, z));
        while (ui_text_width(name) > 116 - BACK_W - 8 && strrchr(name, ' '))
            *strrchr(name, ' ') = 0;
        label(BACK_W + 8, 4, MINT, name);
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
        if (p.high)
        {
            snprintf(name, sizeof(name), "%d-%d", p.low, p.high);
            if (left + ui_text_width(p.name) + ui_text_width(name) < SIDE_X + SIDE_W - 2)
                label(SIDE_X + SIDE_W - 3 - ui_text_width(name), y, p.color, name);
        }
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
    make_chart();
    if (stylus != SLIDING) // Húzás közben csak a rajz változik
    {
        wood(0, 156);
        draw_header(h);
        draw_side(h);
        ui_outline(CHART_X - 2, CHART_Y - 2, CHART_W + 4, CHART_H + 4, EDGE);
        ui_outline(CHART_X - 1, CHART_Y - 1, CHART_W + 2, CHART_H + 2, NIGHT);
    }
    draw_chart();
    draw_marks(heroes, count, local, tracked);
    draw_keys();
    // Ha semmi nincs megérintve, a cél neve áll alul.
    if (!caption[0] && chart_marked())
        snprintf(caption, sizeof(caption), "Saját cél. Törlés: piros X");
    char line[sizeof(caption)];
    const Quest *q = journal_at(&journal_mine, tracked);
    if (!caption[0] && q)
    {
        snprintf(line, sizeof(line), "Cél: %s", q->title);
        while (ui_text_width(line) > CHART_W - 8 && strrchr(line, ' '))
            *strrchr(line, ' ') = 0;
        ui_fill(CHART_X, CHART_Y + CHART_H - 14, CHART_W, 14, INK);
        ui_text(CHART_X + 4, CHART_Y + CHART_H - 13, line, GOLD, false);
    }
    if (caption[0])
    {
        while (ui_text_width(caption) > CHART_W - 8 && strrchr(caption, ' '))
            *strrchr(caption, ' ') = 0;
        ui_fill(CHART_X, CHART_Y + CHART_H - 14, CHART_W, 14, INK);
        ui_text(CHART_X + 4, CHART_Y + CHART_H - 13, caption, GOLD, false);
    }
    if (info.shown)
        draw_info();
}
