// A nagy térkép: szűrő, nagyítás, húzás, jelek és társak. Futtatás: make test
#include "fates.h"
#include "fates_ui.h"
#include "chart.c"

#include "baked.h"
#include "camps.h"
#include <assert.h>

#include "craft_work.h"
#include "gfx.h"
#include "../source/list.h"
#include "journal.h"
#include "kobold.h"
#include "packs.h"

static Outfit nobody;
const Outfit *net_outfit(int slot) { (void)slot; return &nobody; }
void net_quests(const uint16_t *list) { (void)list; }
bool panel_fighting(void) { return false; }
bool panel_free(const char *text) { (void)text; return true; }
static int followed;
void panel_track(int slot) { followed = slot; }
void jobs_ui_board(void) { }
void fates_ui_claimed(int quest) { (void)quest; }
void effects_rise(int32_t x, int32_t y, int32_t z, rgb c) { (void)x; (void)y; (void)z; (void)c; }

static int failures;
static HostPacket packet;

#define CHECK(cond) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

void mafia_ui_open(int family, bool boss) { (void)family; (void)boss; }
void jobs_ui_kill(int kind) { (void)kind; }
bool mafia_ui_spot(int gang, int *family, int *x, int *z) { (void)gang; (void)family; (void)x; (void)z; return false; }

static uint8_t screen[UI_HEIGHT][UI_WIDTH];
uint8_t *ui_row(int y) { CHECK(y >= 0 && y < UI_HEIGHT); return screen[y]; }
void ui_color(int i, uint16_t c) { (void)i; (void)c; }
void ui_fill(int x, int y, int w, int h, int color)
{
    CHECK(x >= 0 && y >= 0 && x + w <= UI_WIDTH && y + h <= UI_HEIGHT);
    for (int j = 0; j < h; j++) memset(screen[y + j] + x, color, w);
}
void ui_outline(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
int ui_text_width(const char *text) { return 5 * (int)strlen(text); }
int ui_text(int x, int y, const char *text, int c, bool s) { (void)x; (void)y; (void)c; (void)s; return ui_text_width(text); }
void ui_text_center(int x, int y, const char *text, int c, bool s) { (void)x; (void)y; (void)text; (void)c; (void)s; }
void wood(int y, int h) { (void)y; (void)h; }
void card(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void label(int x, int y, int c, const char *text) { (void)x; (void)y; (void)c; (void)text; }
int minimap_ground_color(GroundId g) { return UI_GROUND + 2 * (g == GROUND_BRIDGE ? GROUND_PATH : g); }
int minimap_prop_color(PropId p) { return p == PROP_NONE ? -1 : NIGHT; }
const HostPacket *net_party(void) { return &packet; }
int net_local_slot(void) { return 0; }
void trail_update(int32_t x, int32_t z, int a, int b) { (void)x; (void)z; (void)a; (void)b; }
void route_update(int x, int z, int a, int b) { (void)x; (void)z; (void)a; (void)b; }
int route_trace(int x, int z, RoutePoint *out, int max) { (void)x; (void)z; (void)out; (void)max; return 0; }


// --- Amit a town és a craft_work hívna ---
void net_craft_action(int a, int b, int c) { (void)a; (void)b; (void)c; }
bool net_craft_busy(void) { return false; }
void feed_from(const char *source) { (void)source; }
void knack_say(int when) { (void)when; }
bool panel_crafting(void) { return false; }
void feed_full(const char *text) { (void)text; }
void feed_add(const char *text, int count, int color) { (void)text; (void)count; (void)color; }
static char noticed[96];
void panel_notice(const char *text) { snprintf(noticed, sizeof(noticed), "%s", text); }
void panel_changed(void) { }
int panel_tracked(void) { return followed; }
bool panel_close(void) { return false; }
void market_open(int kind) { (void)kind; }
bool market_close(void) { return false; }
void sfx_play(int sound, int32_t distance) { (void)sound; (void)distance; }
void effects_burst(int32_t x, int32_t y, int32_t z, rgb c) { (void)x; (void)y; (void)z; (void)c; }
void effects_dust(int32_t x, int32_t y, int32_t z) { (void)x; (void)y; (void)z; }
const char *ui_name(const char *name) { return name; }
int32_t gfx_origin[3], gfx_sight = GFX_FAR;
bool list_works(void) { return false; }
bool list_ready(const GfxList *l) { (void)l; return false; }
void list_begin(void) {}
bool list_end(GfxList *l) { (void)l; return false; }
void list_draw(const GfxList *l) { (void)l; }
rgb gfx_light(void) { return 0; }
void gfx_box(const Box *b, rgb c) { (void)b; (void)c; }
void kobold_far(const KoboldLook *l, const Item *e) { (void)l; (void)e; }
void gfx_translate(int32_t x, int32_t y, int32_t z) { (void)x; (void)y; (void)z; }
bool gfx_visible(int32_t x, int32_t z, int32_t m) { (void)x; (void)z; (void)m; return true; }
void voice_say(const char *who, const char *text) { (void)who; (void)text; }
void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z, rgb a, rgb b, int icon, bool close)
{
    (void)name; (void)job; (void)x; (void)y; (void)z; (void)a; (void)b; (void)icon; (void)close;
}
void kobold_draw(const KoboldLook *l, const Item *e, const KoboldPose *p, int32_t x, int32_t y, int32_t z, int16_t yaw, int f)
{
    (void)l; (void)e; (void)p; (void)x; (void)y; (void)z; (void)yaw; (void)f;
}

static Hero heroes[NET_MAX_PLAYERS];

static void stand(int who, int x, int z)
{
    heroes[who].x = x * FX_ONE;
    heroes[who].z = z * FX_ONE;
}
static void draw(void) { chart_draw(heroes, NET_MAX_PLAYERS, 0, 0); }
static void press(int x, int y)
{
    chart_touch(&heroes[0], x, y);
    chart_drag(&(Input){ 0 });
    draw();
}
static void slide(int x, int y, int to_x, int to_y)
{
    chart_touch(&heroes[0], x, y);
    for (int i = 1; i <= 8; i++)
    {
        chart_drag(&(Input){ .held = KEY_TOUCH, .touch_x = x + (to_x - x) * i / 8, .touch_y = y + (to_y - y) * i / 8 });
        draw();
    }
    chart_drag(&(Input){ 0 });
    draw();
}
static const Mark *find(const char *name)
{
    for (int i = 0; i < mark_count; i++)
        if (!strcmp(marks[i].name, name))
            return &marks[i];
    return NULL;
}
// A rajz (content/) egy mezője a világban.
static void stand_drawn(int who, int x, int z)
{
    land_from_plan(x, z, &x, &z);
    stand(who, x, z);
}
#define CELL_X(i) (heroes[i].x >> 12)
#define CELL_Z(i) (heroes[i].z >> 12)
static bool only(int color)
{
    for (int i = 0; i < mark_count; i++)
        if (marks[i].color != color)
            return false;
    return mark_count > 0;
}

static void test_filter(void)
{
    chart_hide(0);
    chart_filter(SEE_SHOP + 1); // Mindenből egy érintéssel csak a boltok
    for (See k = 0; k < SEE_COUNT; k++)
        CHECK(chart_sees(k) == (k == SEE_SHOP));
    chart_filter(SEE_MATE + 1);
    CHECK(chart_sees(SEE_SHOP) && chart_sees(SEE_MATE) && !chart_sees(SEE_HALL));
    chart_filter(SEE_SHOP + 1);
    chart_filter(SEE_MATE + 1); // Az utolsó is ki: üres térkép nem marad
    CHECK(chart_hidden() == 0);
    chart_hide(255);            // Hibás mentés sem rejthet el mindent
    CHECK(chart_hidden() == 0);
}

static void test_town(void)
{
    stand_drawn(0, 68, 48);
    chart_show(&heroes[0]);
    draw();
    CHECK(state == LOCAL && full.w == 128);
    press(200, ROW_Y + (SEE_SHOP + 1) * ROW_H + 5);
    CHECK(only(BLUE));
    // A boltosok zöme bent van: az ajtajánál kell látszaniuk.
    int inside = 0;
    for (int i = 0; i < mark_count; i++)
        inside += marks[i].place != NULL;
    CHECK(inside >= 5);
    // Rábökve megmondja, mi az. Célt csak az Odavezet gomb tesz, és az is veszi le.
    const Mark *shop = NULL;
    for (int i = 0; i < mark_count && !shop; i++)
        if (marks[i].place && marks[i].px < KEYS_X - 8)
            shop = &marks[i];
    CHECK(shop != NULL);
    int x = shop->x, z = shop->z, px = shop->px, py = shop->py;
    char name[32];
    snprintf(name, sizeof(name), "%s", shop->name);
    press(px + 2, py - 1);
    CHECK(info.shown && !pin.set && strstr(info.title, name) && strstr(info.title, ",") && info.about[0]);
    press(230, info_y() + INFO_H - 10);
    CHECK(pin.set && pin.x == x && pin.z == z && !info.shown);
    press(px, py);
    CHECK(info.shown && pin.set);
    press(230, info_y() + INFO_H - 10);
    CHECK(!pin.set && !info.shown);
    press(px, py);
    press(20, info_y() + 20); // A kártyára bökve becsukódik
    CHECK(!info.shown && !pin.set);
    // Minden jelnek van magyarázata, és kifér a kártyára.
    for (int i = 0; i < mark_count; i++)
    {
        info_mark(&marks[i]);
        CHECK(info.about[0] && ui_text_width(info.about) <= 238);
    }
    info.shown = false;
    // A lista ugyanezt szűri, és nincs rajta kétszer senki.
    Place p, q;
    int listed = 0;
    while (place_at(&heroes[0], listed, &p))
    {
        CHECK(p.color == BLUE);
        for (int i = 0; i < listed; i++)
            CHECK(place_at(&heroes[0], i, &q) && q.name != p.name);
        listed++;
    }
    CHECK(listed >= mark_count);
    chart_hide(0);
    draw();
    CHECK(!only(BLUE));
    chart_close();
}

static void test_view(void)
{
    static const int16_t where[][2] = { { 68, 48 }, { 3, 3 }, { 300, 500 }, { REALM_X + 20, 20 }, { ABYSS_X + 20, 20 } };
    for (unsigned w = 0; w < sizeof(where) / sizeof(where[0]); w++)
    {
        stand_drawn(0, where[w][0], where[w][1]);
        chart_world();
        draw();
        int steps = zoom_max();
        CHECK(steps >= 2 && steps <= 9);
        for (int k = 0; k <= steps; k++)
        {
            CHECK(zoom == k);
            // Ide-vissza: a képpont mezője ugyanoda rajzolódik.
            for (int y = CHART_Y; y < CHART_Y + CHART_H; y += 3)
                for (int x = CHART_X; x < CHART_X + CHART_W; x += 3)
                {
                    int a, b, near = 1 + 256 / step;
                    if (cell_at(x, y, &a, &b))
                        CHECK(abs(point_x(a) - x) <= near && abs(point_y(b) - y) <= near);
                }
            CHECK(on_chart(point_x(CELL_X(0)), point_y(CELL_Z(0))));
            press(KEYS_X + 8, KEYS_Y + 8);
        }
        CHECK(zoom == steps);
        // Húzásra követi a tollat, nem tesz le jelet, és nem megy ki a helyről.
        int a, b, c, d;
        if (cell_at(80, 80, &a, &b))
        {
            slide(80, 80, 60, 70);
            CHECK(!pin.set);
            bool edge = origin_x + step > (full.x + full.w) * 256 - CHART_W * step || origin_z + step > (full.z + full.h) * 256 - CHART_H * step
                        || origin_x == full.x * 256 || origin_z == full.z * 256;
            CHECK(edge || (cell_at(60, 70, &c, &d) && abs(a - c) <= 1 && abs(b - d) <= 1));
        }
        for (int i = 0; i < 40 || (i < 200 && (origin_x > full.x * 256 || origin_z > full.z * 256)); i++)
            slide(20, 30, 130, 140);
        CHECK(origin_x <= full.x * 256 && origin_z <= full.z * 256);
        press(KEYS_X + 8, KEYS_Y + 2 * KEY_STEP + 8); // Én
        CHECK(follow && on_chart(point_x(CELL_X(0)), point_y(CELL_Z(0))));
        chart_close();
    }
}

// Húzás közben más helyre kerül: az új hely képe jön, nem a régi csúszik tovább.
static void test_switch(void)
{
    stand_drawn(0, 68, 48);
    chart_world();
    draw();
    press(KEYS_X + 8, KEYS_Y + 8);
    chart_touch(&heroes[0], 80, 80);
    chart_drag(&(Input){ .held = KEY_TOUCH, .touch_x = 40, .touch_y = 50 });
    draw();
    CHECK(!follow);
    stand_drawn(0, REALM_X + 20, 20);
    draw();
    chart_drag(&(Input){ 0 });
    draw();
    CHECK(follow && made.x == origin_x && made.z == origin_z);
    CHECK(within(full, CELL_X(0), CELL_Z(0)) && on_chart(point_x(CELL_X(0)), point_y(CELL_Z(0))));
    chart_close();
}

// Az egész világot nézve településenként egy bolt jele látszik.
static void test_overview(void)
{
    stand_drawn(0, 68, 48);
    chart_hide(255 ^ 1 << SEE_SHOP);
    chart_world();
    draw();
    CHECK(step > 256 && only(BLUE));
    for (int i = 0; i < mark_count; i++)
        for (int j = 0; j < i; j++)
            CHECK(!settlement_at(marks[i].x, marks[i].z)
                  || settlement_at(marks[i].x, marks[i].z) != settlement_at(marks[j].x, marks[j].z));
    chart_hide(0);
    chart_close();
}

static void test_mates(void)
{
    stand_drawn(0, 68, 48);
    for (int i = 1; i < NET_MAX_PLAYERS; i++)
        packet.players[i].id = i + 1;
    memcpy(packet.players[1].name, "Anna", 4);
    memcpy(packet.players[2].name, "Bela", 4);
    memcpy(packet.players[3].name, "Cili", 4);
    stand_drawn(1, 80, 60);
    stand(2, ROOM_LEFT(ROOM_TAVERN) + 7, ROOM_NORTH(ROOM_TAVERN) + 5); // A kocsmában
    stand_drawn(3, REALM_X + 30, 30);                                      // Túlfüstön
    chart_world();
    draw();
    const Passage *tavern = &gates[inner_gate(ROOM_LEFT(ROOM_TAVERN) + 7, ROOM_NORTH(ROOM_TAVERN) + 5)];
    const Mark *anna = find("Anna"), *bela = find("Bela"), *cili = find("Cili");
    CHECK(anna && anna->x == CELL_X(1) && anna->z == CELL_Z(1));
    CHECK(bela && bela->x == tavern->x && bela->z == tavern->z);
    CHECK(cili && !realm(cili->x, cili->z)); // Az odavezető portálnál
    press(225, 8);                           // Túlfüst térképe
    cili = find("Cili");
    CHECK(cili && cili->x == CELL_X(3) && !find("Anna"));
    chart_close();
    // Szobában csak az látszik, aki ugyanott van.
    stand(0, ROOM_LEFT(ROOM_TAVERN) + 9, ROOM_NORTH(ROOM_TAVERN) + 9);
    chart_show(&heroes[0]);
    draw();
    CHECK(find("Bela") && !find("Anna") && !find("Cili"));
    chart_hide(1 << SEE_MATE);
    draw();
    CHECK(!find("Bela"));
    chart_hide(0);
    chart_close();
}

// Csukott térképnél bejárt terem is látszik nyitáskor: a kép ugyanaz, mint frissen rajzolva.
static void test_delves(void)
{
    static uint8_t kept[CHART_H][CHART_W];
    for (int hall = 0; hall < HALL_COUNT; hall++)
        for (int room = 0; delve_room(hall, room); room++)
        {
            int x, z;
            chart_close();
            delve_center(hall, 0, &x, &z);
            stand(0, x, z);
            delve_open(hall, 0);
            delve_know(1, 0);
            chart_forget();
            chart_show(&heroes[0]);
            draw();
            chart_close();
            delve_center(hall, room, &x, &z);
            stand(0, x, z);
            delve_know((2 << room) - 1, 0);
            chart_forget(); // Csukva
            chart_show(&heroes[0]);
            draw();
            CHECK(state == LOCAL && on_chart(point_x(x), point_y(z)));
            CHECK(chart[point_y(z) - CHART_Y][point_x(x) - CHART_X] != NIGHT);
            memcpy(kept, chart, sizeof(kept));
            made.step = plan_of.w = 0;
            draw();
            CHECK(!memcmp(kept, chart, sizeof(kept)));
        }
    // Az áttört fal mögötti folyosó sem marad sötét.
    int gx, gz, room = 6;
    bool across;
    delve_gate(0, room, &gx, &gz, &across);
    delve_open(0, 0);
    delve_know(3, 0);
    CHECK(delve_room(0, room)->key == DELVE_CRACK && delve_dark(gx, gz));
    delve_open(0, 1 << room);
    CHECK(!delve_dark(gx, gz));
    delve_open(-1, 0);
    chart_close();
}

// Minden nagyításnál és minden sarokban elfér a jelek tömbje és a kép.
static void test_everywhere(void)
{
    craft_mine.prof = PROF_SMITH;
    for (int i = 0; i < settlement_count; i++)
    {
        stand(0, settlements[i].x + 1, settlements[i].z + 1);
        chart_show(&heroes[0]);
        draw();
        CHECK(state == LOCAL);
        for (int k = 0; k < 6; k++)
            press(KEYS_X + 8, KEYS_Y + 8);
        chart_close();
    }
    for (int k = 0; k < ROOM_COUNT; k++)
    {
        stand(0, ROOM_LEFT(k) + 7, ROOM_NORTH(k) + 7);
        chart_show(&heroes[0]);
        draw();
        press(60, 80);
        CHECK(!pin.set); // Bent nincs értelme jelet tenni
        chart_close();
    }
    chart_world();
    draw();
    CHECK(mark_count < MARKS);
    press(230, CHART_Y + 5);
    press(200, ROW_Y + 5);
    CHECK(pin.set && pin.x == lands[0].x && zoom == 2);
    chart_close();
}

static void settle_down(void) // Amíg minden mező éles nem lesz
{
    for (int i = 0; i < 4000 && lacking_from < lacking_to; i++)
        chart_drag(&(Input){ 0 });
    CHECK(lacking_from >= lacking_to);
}

// Mozgatva a kép képpontra ugyanaz, mintha az egész újra készülne.
static void test_scroll(void)
{
    static uint8_t before[CHART_H][CHART_W];
    stand_drawn(0, 68, 48);
    chart_world();
    draw();
    for (int k = 0; k <= zoom_max(); k++)
    {
        static const int8_t moves[][2] = { { 30, 10 }, { -45, 25 }, { 7, -60 }, { -9, -8 }, { 50, 0 }, { 0, 41 } };
        for (int m = 0; m < 6; m++)
        {
            chart_touch(&heroes[0], 70, 90);
            for (int i = 1; i <= 5; i++)
            {
                chart_drag(&(Input){ .held = KEY_TOUCH, .touch_x = 70 + moves[m][0] * i / 5, .touch_y = 90 + moves[m][1] * i / 5 });
                draw();
            }
            chart_drag(&(Input){ 0 });
            draw();
            settle_down();
            memcpy(before, chart, sizeof(chart));
            made.step = 0;
            draw();
            CHECK(!memcmp(before, chart, sizeof(chart)));
        }
        press(KEYS_X + 8, KEYS_Y + 8);
    }
    chart_close();
}

// Vissza gomb, a jel törlése, a cél megkeresése, reptetőmesterek.
static void test_buttons(void)
{
    stand_drawn(0, 68, 48);
    chart_world();
    draw();
    int birds = 0;
    for (int i = 0; i < mark_count; i++)
        birds += marks[i].icon == MARK_BIRD;
    CHECK(birds >= 5);
    CHECK(!chart_touch(&heroes[0], 10, 8)); // Vissza: a hívó bezárja
    chart_mark(lands[6].x, lands[6].z);
    draw();
    press(KEYS_X + 8, KEYS_Y + 3 * KEY_STEP + 8);
    CHECK(on_chart(point_x(lands[6].x), point_y(lands[6].z)) && zoom >= 2);
    press(KEYS_X + 8, KEYS_Y + 4 * KEY_STEP + 8);
    CHECK(!pin.set);
    // Jel nélkül ott már a térkép van: új jelet tesz.
    chart_close();
}

// A nagy világban háromezer lelőhely van: a legutolsó is gyűjthető, nem csak az első ezer.
static void every_node_gathers(void)
{
    for (int i = 0; i < node_count(); i += 97)
    {
        const Node *n = node_at(i);
        if (n->group == GROUP_CHEST)
            continue;
        Hero h = { .x = n->x * FX_ONE + FX_ONE / 2, .z = n->z * FX_ONE + FX_ONE / 2, .fighter = { .hp = 50 } };
        craft_gather.node = -1;
        assert(craft_work_input(&h, &(Input){ .pressed = KEY_A }));
        assert(craft_gather.node == i);
        craft_work_input(&h, &(Input){ 0 });
        assert(craft_gather.node == i); // Nem vitte el előle senki
        craft_gather.node = -1;
    }
}

// A főnökökhöz oda lehet menni, és a városban nem támadhat meg senki.
static void test_bosses(void)
{
    int bosses = 0, all = 0;
    for (int i = 0; i < town_count; i++)
    {
        const Npc *n = &npcs[i];
        const Settlement *s = indoor(n->z) ? NULL : settlement_at(n->x, n->z);
        if (!s || strcmp(s->name, "Zsebváros"))
            continue;
        all++;
        bosses += n->trade >= TRADE_FAMILY && n->trade < TRADE_FAMILY + FAMILIES;
        assert(sanctuary(habitat(n->x, n->z)));
        int32_t x = n->x * FX_ONE + FX_ONE / 2, z = n->z * FX_ONE + FX_ONE / 2;
        assert(world_free(x, z, FX(0.35)));
        int room = 0;
        for (int d = 0; d < 9; d++)
            room += d != 4 && world_free(x + (d % 3 - 1) * FX_ONE, z + (d / 3 - 1) * FX_ONE, FX(0.35));
        assert(room >= 5);
        for (int k = 0; k < town_count; k++) // Egymást sem takarják
            assert(k == i || abs(npcs[k].x - n->x) + abs(npcs[k].z - n->z) > 3);
    }
    assert(bosses == FAMILIES && all == 10);
}

// A szabadban álló lakó mellett beszélgetés közben ne tépjen szét egy falka.
static void test_calm_folk(void)
{
    for (int i = 0; i < town_count; i++)
        for (int c = 0; c < baked()->camp_count && !indoor(npcs[i].z); c++)
        {
            const Camp *k = &baked_camps()[c];
            int dx = k->x - npcs[i].x, dz = k->z - npcs[i].z;
            if (dx * dx + dz * dz < 12 * 12)
                printf("%s mellett tábor: %d %d\n", npcs[i].name, k->x, k->z), assert(false);
        }
}

// Ahova egy küldetés vadászni küld, ott legyen annyi szörny, amennyit kér.
static void test_enough_prey(void)
{
    for (int i = 0; quest_at(i); i++)
    {
        const Quest *q = quest_at(i);
        int x, z, herd = 0;
        if (q->hall || (q->kind != Q_KILL && q->kind != Q_DROP && q->kind != Q_SKIN))
            continue;
        quest_spot(q, 0, &x, &z);
        if (indoor(z))
            continue;
        for (int c = 0; c < baked()->camp_count; c++)
        {
            const Camp *k = &baked_camps()[c];
            int dx = k->x - x, dz = k->z - z;
            if (mob_base(k->kind) == q->mob && dx * dx + dz * dz < 70 * 70)
                herd += k->count;
        }
        if (herd < q->count)
            printf("Kevés a vad: %d %s, %d a %d helyett\n", q->id, q->title, herd, q->count), assert(false);
    }
}

// A Napló sorrendje: leadható elöl, aztán közelség szerint. A térképen a küldetés jele követhető.
static void test_agenda(void)
{
    memset(&journal_mine, 0, sizeof(journal_mine));
    packet.players[0].x = 60 * 16;
    packet.players[0].y = 50 * 16;
    int n = 0;
    for (int i = 0; i < quest_count && n < 8; i++)
        n += quest_at(i)->level <= 5 && journal_take(&journal_mine, quest_at(i)->id, 5) >= 0;
    CHECK(n == 8);
    int done = -1;
    for (int slot = n - 1; slot >= 0 && done < 0; slot--)
        if (journal_need(journal_at(&journal_mine, slot)))
            journal_mine.log[done = slot].count = journal_need(journal_at(&journal_mine, slot));
    CHECK(done >= 0 && journal_ready(&journal_mine, done) && agenda_ready() >= 1);
    int8_t order[LOG_ROOM];
    CHECK(agenda_order(order) == n);
    uint32_t seen = 0;
    bool open = false;
    for (int k = 0; k < n; k++)
    {
        bool ready = journal_ready(&journal_mine, order[k]);
        CHECK(!ready || !open); // Kész nem állhat hátrébb
        open |= !ready;
        seen |= 1u << order[k];
        if (k && ready == journal_ready(&journal_mine, order[k - 1]) && agenda_at(order[k])->far >= 0)
            CHECK(agenda_at(order[k - 1])->far <= agenda_at(order[k])->far);
    }
    CHECK(seen == (1u << n) - 1 && agenda_first() == order[0]);
    // A lejárt a sor végére kerül, akármilyen közel van.
    int late = order[1];
    journal_mine.log[late].state |= LOG_FAILED;
    CHECK(agenda_order(order) == n && order[n - 1] == late);
    journal_mine.log[late].state &= ~LOG_FAILED;
    // A leadható gazdája mellett egyszer szól.
    int x = agenda_at(done)->x, z = agenda_at(done)->z;
    packet.players[0].x = x * 16 + 48;
    packet.players[0].y = z * 16;
    noticed[0] = 0;
    for (int f = 0; f < 200; f++)
        agenda_tick((done + 1) % n);
    CHECK(!strncmp(noticed, "Itt lead", 8));
    noticed[0] = 0;
    for (int f = 0; f < 200; f++)
        agenda_tick((done + 1) % n);
    CHECK(!noticed[0]);
    // Bökés a térképjelre: követhető.
    Mark mark = { .x = x, .z = z, .name = "Próba", .quest = 3 };
    info_mark(&mark);
    CHECK(info.quest == 3);
    state = WORLD;
    info_touch(249 - 5, info_y() + INFO_H - 5);
    CHECK(followed == 2);
    state = CLOSED;
    followed = 0;
    memset(&journal_mine, 0, sizeof(journal_mine));
}

int main(void)
{
    world_init();
    nodes_init();
    every_node_gathers();
    town_init();
    test_bosses();
    test_filter();
    test_town();
    test_view();
    test_switch();
    test_scroll();
    test_buttons();
    test_overview();
    test_mates();
    test_delves();
    test_everywhere();
    test_calm_folk();
    test_enough_prey();
    if (!failures)
        test_agenda();
    printf("A térkép rendben: szűrő, nagyítás, húzás, társak\n");
    return failures != 0;
}
