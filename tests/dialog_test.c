// A jelenetek és a lakók ellenőrzése. Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "journal.h"
#include "nodes.h"
#include "content.h"
#include "errands.h"
#include "fates.h"
#include "fates_ui.h"
#include "folk.h"
#include "gfx.h"
#include "../source/list.h"
#include "kobold.h"
#include "market.h"
#include "prizes.h"
#include "quests.h"
#include "menu_style.h"
#include "regions.h"
#include "talk.h"
#include "town.h"
#include "world.h"

static int failures;
static HostPacket packet;
static char screen[4096]; // Minden kirajzolt szöveg

#define CHECK(cond, what) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s (%s)\n", __FILE__, __LINE__, #cond, what); } } while (0)

// --- Amit a town modul a játéktól kapna ------------------------------------

const HostPacket *net_party(void) { return &packet; }
int net_local_slot(void) { return 0; }
void net_craft_action(int a, int b, int c) { (void)a; (void)b; (void)c; }
bool net_craft_busy(void) { return false; }
void feed_from(const char *source) { (void)source; }
void knack_say(int when) { (void)when; }
bool panel_crafting(void) { return false; }
int knacks_haul(struct NetParty *p, int i, int n) { (void)p; (void)i; return n; }
void feed_full(const char *text) { (void)text; }
void feed_add(const char *text, int count, int color) { (void)text; (void)count; (void)color; }
void craft_haul(NetParty *p, int i, int kind, int n) { (void)p; (void)i; (void)kind; (void)n; }
void panel_notice(const char *text) { (void)text; }
void panel_changed(void) { }
void mafia_ui_open(int family, bool boss) { (void)family; (void)boss; }
static bool board;
static Outfit nobody;
const Outfit *net_outfit(int slot) { (void)slot; return &nobody; }
void net_quests(const uint16_t *list) { (void)list; }
bool panel_fighting(void) { return false; }
void panel_track(int slot) { (void)slot; }
void effects_rise(int32_t x, int32_t y, int32_t z, rgb c) { (void)x; (void)y; (void)z; (void)c; }
void ui_fill(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void ui_outline(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void party_event(NetParty *p, int i, int event) { (void)p; (void)i; (void)event; }
void party_gain(NetParty *p, int i, int xp, int garas) { (void)p; (void)i; (void)xp; (void)garas; }
bool party_give(NetParty *p, int i, const Item *item) { (void)p; (void)i; (void)item; return true; }
void jobs_ui_board(void) { board = true; }
static int fated; // Ennyi döntést kérdezett a leadás
void fates_ui_claimed(int quest) { fated += fate_of(quest) >= 0; }
void jobs_ui_kill(int kind) { (void)kind; }
bool panel_close(void) { return town_close(); }
static int market = -1;
void market_open(int kind) { market = kind; }
bool market_close(void) { bool was = market >= 0; market = -1; return was; }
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
static char voiced[64], plated[4096];
void voice_say(const char *who, const char *text) { (void)text; snprintf(voiced, sizeof(voiced), "%s", who); }
void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z, rgb a, rgb b, int icon, bool close)
{
    (void)x; (void)y; (void)z; (void)a; (void)b; (void)icon; (void)close;
    snprintf(plated + strlen(plated), sizeof(plated) - strlen(plated), "%s/%s ", name, job ? job : "");
}
void gfx_color(rgb c, int s) { (void)c; (void)s; }
void kobold_draw(const KoboldLook *l, const Item *e, const KoboldPose *p, int32_t x, int32_t y,
                 int32_t z, int16_t yaw, int f)
{
    (void)l; (void)e; (void)p; (void)x; (void)y; (void)z; (void)yaw; (void)f;
}
void ui_color(int i, uint16_t c) { (void)i; (void)c; }
void wood(int y, int h) { (void)y; (void)h; screen[0] = 0; }
void card(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void label(int x, int y, int c, const char *text)
{
    (void)x; (void)y; (void)c;
    strncat(screen, text, sizeof(screen) - strlen(screen) - 2);
    strcat(screen, " ");
}
void ui_text_center(int x, int y, const char *text, int c, bool s) { (void)s; label(x, y, c, text); }
int ui_text_width(const char *text) { return (int)strlen(text) * 6; }

// ---------------------------------------------------------------------------

static const Npc *find(const char *name)
{
    for (int i = 0; i < town_count; i++)
        if (!strcmp(npcs[i].name, name))
            return &npcs[i];
    return NULL;
}

// A képernyő betűkészlete: ASCII és a magyar ékezetes betűk.
static void check_text(const char *text)
{
    static const char *accents = "áéíóöőúüűÁÉÍÓÖŐÚÜŰ";
    int length = 0;
    for (const char *s = text; *s; length++)
    {
        if ((unsigned char)*s < 0x80)
        {
            CHECK(*s >= 32 && *s < 127, text);
            s++;
            continue;
        }
        char letter[3] = { s[0], s[1], 0 };
        CHECK(strstr(accents, letter), text);
        s += s[1] ? 2 : 1;
    }
    CHECK(length > 0 && length <= DIALOG_TEXT_MAX, text);
}

// Minden küldetésnek van felvételi és leadási jelenete, és a megbízói élnek valahol.
static void test_lines(void)
{
    CHECK(dialog_lines[0].quest, "az első sor jelenet");
    for (int i = 0; i < dialog_line_count; i++)
    {
        const DialogLine *line = &dialog_lines[i];
        if (line->quest)
        {
            CHECK(dialog_next(i) >= 0, "üres jelenet");
            if (line->done) // A leadás a felvétel jelenete után áll
                continue;
            CHECK(quest_def(line->quest), "nincs ilyen küldetés");
            for (int j = 0; j < i; j++)
                CHECK(dialog_lines[j].quest != line->quest || dialog_lines[j].done, "kétszer kiosztott jelenet");
            continue;
        }
        check_text(line->text);
        if (line->speaker)
        {
            check_text(line->speaker);
            CHECK(!strcmp(line->speaker, "Te") || folk_job(line->speaker), line->speaker);
        }
    }
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        CHECK(dialog_find(q->id, false) >= 0 && dialog_find(q->id, true) >= 0, q->title);
        CHECK(find(q->giver) && find(q->taker), q->title);
        check_text(q->title);
        check_text(q->story);
        check_text(q->goal);
        if (q->thing)
            check_text(q->thing);
    }
}

// Mindenkinek van foglalkozása és hangja, és a tábláján is ez látszik.
static void test_folk(void)
{
    CHECK(town_lines_count == town_count, "town_talk.twl.c");
    for (int i = 0; i < town_count; i++)
    {
        const Npc *npc = &npcs[i];
        if (npc->shape == LOOK_NONE || !npc->name[0])
            continue;
        const char *job = folk_job(npc->name);
        CHECK(job && job[0], npc->name);
        check_text(job ? job : "");
        plated[0] = voiced[0] = 0;
        town_draw(npc->x * FX_ONE + FX_ONE / 2, npc->z * FX_ONE + FX_ONE / 2, 0);
        CHECK(strstr(plated, npc->name), npc->name);
        CHECK(!strcmp(town_lines[npc - npcs].name, npc->name), npc->name);
        CHECK(town_talk(npc)[0][0], npc->name);
        if (npc->trade == TRADE_CHEST || npc->trade == TRADE_BOARD)
            continue;
        town_open(npc);
        CHECK(voiced[0], npc->name);
        while (town_talking() && !town_close()) {}
    }
    for (int i = 0; i < folk_count; i++) // Elgépelt név senkihez nem tartozna
    {
        bool used = find(folk_list[i].name);
        for (int k = 0; k < dialog_line_count && !used; k++)
            used = dialog_lines[k].speaker && !strcmp(dialog_lines[k].speaker, folk_list[i].name);
        for (int k = 1; !used && k <= errand_themes(); k++)
            used = !strcmp(errand_who(&(Errand){ .theme = k }), folk_list[i].name);
        for (int k = 0; !used && k < content_mob_count; k++)
            used = !strcmp(content_mobs[k].name, folk_list[i].name);
        CHECK(used, folk_list[i].name);
    }
}

static void test_places(void)
{
    for (int i = 0; i < town_count; i++)
    {
        const Npc *npc = &npcs[i];
        CHECK(!npc->name[0] || (town_here(npc) && town_near(npc->x, npc->z) == npc), npc->name);
        // Titok lehet hordóban is, de a lakó szabad helyen áll.
        if (npc->shape == LOOK_NONE || npc->shape == LOOK_HARMONICA)
            continue;
        CHECK(!near_gate(npc->x, npc->z), npc->name);
        int32_t x = npc->x * FX_ONE + FX_ONE / 2, z = npc->z * FX_ONE + FX_ONE / 2, px = x, pz = z;
        world_stream(x, z, WORLD_ALL);
        world_push_out(&px, &pz, FX(0.25));
        CHECK(px == x && pz == z, npc->name);
        CHECK(world_ground(npc->x, npc->z) != GROUND_WATER, npc->name);
    }
}

static int play(void) // Végignyomkodja a jelenetet. Hány sor volt?
{
    int lines = 0;
    while (talk_active() && lines < 99)
    {
        town_panel(0);
        lines++;
        CHECK(town_confirm() == -1, "jelenet közben nincs művelet");
    }
    return lines;
}

// Mind végigvihető a lakóknál: jelenet, elvállalás, célpont, jelenet, leadás.
static void test_quests(void)
{
    NetReward *r = &packet.rewards[0];
    r->progress = (Progress){ .class_id = CLASS_WARRIOR, .level = 1 };
    r->event = 0;
    packet.players[0].id = 1;
    for (int left = quest_count, guard = 0; left && guard < 99; guard++)
        for (int i = 0; i < quest_count; i++)
        {
            journal_be(r->progress.class_id = 1 + guard % 6); // Mindegyik kaszt története sorra kerül
            const Quest *q = quest_at(i);
            const Npc *giver = find(q->giver), *taker = find(q->taker);
            r->progress.level = 50;
            if (!giver || !taker || !journal_offered(&journal_mine, q->id, 50))
                continue;
            CHECK(town_task(giver) == TASK_OFFERED && town_role(giver)[0] == '!', q->title);
            town_open(giver);
            for (int page = 0; page < 9 && journal_slot(&journal_mine, q->id) < 0; page++)
            {
                play();
                town_panel(0);
                if (!strstr(screen, q->title))
                {
                    town_skip(); // Más küldetése is van
                    continue;
                }
                CHECK(strstr(screen, "Elvállalom"), screen);
                town_confirm();
            }
            town_close();
            int slot = journal_slot(&journal_mine, q->id), x, z;
            CHECK(slot >= 0, q->title);
            if (slot < 0)
                return;
            if (journal_need(q) && q->kind < Q_EVENT)
                CHECK(town_goal(slot, giver->x, giver->z, &x, &z), q->title);
            journal_mine.log[slot].count = journal_need(q);
            CHECK(town_task(taker) == TASK_READY && town_role(taker)[0] == '?', q->title);
            CHECK(town_goal(slot, giver->x, giver->z, &x, &z) && x == taker->x && z == taker->z, q->title);
            town_open(taker);
            for (int page = 0; page < 9 && !journal_done(&journal_mine, q->id); page++)
            {
                play();
                town_panel(0);
                if (!strstr(screen, q->title) || (!strstr(screen, "átvétele") && !strstr(screen, "Ezt kérem")))
                {
                    town_skip();
                    continue;
                }
                town_turn(1);
                town_confirm();
            }
            town_close();
            CHECK(journal_done(&journal_mine, q->id) && !journal_used(&journal_mine), q->title);
            left--;
            if (!left)
                break;
        }
    for (int i = 0; i < quest_count; i++)
        CHECK(journal_done(&journal_mine, quest_at(i)->id), quest_at(i)->title);
    CHECK(fated == FATES, "minden döntés egyszer kerül elő");
}

// Akit a döntés érintett, az létezik, és minden szava kifér.
static void test_fates(void)
{
    for (int f = 0; f < FATES; f++)
    {
        const Npc *npc = find(fate_defs[f].who);
        CHECK(npc, fate_defs[f].who);
        for (int k = 1; npc && k <= FATE_OPTIONS; k++)
        {
            if (!fate_defs[f].options[k - 1].label)
                continue;
            fates_mine = (uint64_t)k << f * FATE_BITS;
            const char *line = fate_defs[f].options[k - 1].greet[0];
            bool said = false;
            for (int n = 0; n < 2; n++)
            {
                town_open(npc);
                play();
                town_panel(0);
                said |= strstr(screen, line) != NULL;
                town_close();
            }
            CHECK(said, line);
        }
    }
    fates_mine = 0;
}

static void test_flow(void)
{
    // Küldetés nélkül a lakók köszönnek, vagy a boltjukat nyitják.
    const Npc *beggar = find("Koldus");
    town_open(beggar);
    CHECK(town_talking(), "a koldus beszél");
    town_close();
    CHECK(!town_talking(), "bezárható");
    town_open(find("Hirdetőtábla"));
    CHECK(town_confirm() == -1 && board, "a tábla a munkákat nyitja");
    town_close();

    // Minden boltnak van gazdája, és a gomb a saját pultját nyitja.
    for (int shop = 0; shop < SHOP_COUNT; shop++)
    {
        const Npc *keeper = NULL;
        for (int i = 0; i < town_count; i++)
            if (npcs[i].trade == TRADE_SHOP + shop)
                keeper = &npcs[i];
        CHECK(keeper, shop_name(shop));
        if (!keeper)
            continue;
        town_open(keeper);
        play();
        CHECK(town_confirm() == -1 && market == shop, shop_name(shop));
        town_close();
        CHECK(market < 0, "a pult is bezárul");
    }

    // A festékes is a saját pultját nyitja.
    town_open(find("Pacás Pista"));
    play();
    CHECK(town_confirm() == -1 && market == MARKET_PAINT, "festékek");
    town_close();

    town_draw(TAVERN_X * FX_ONE, (TAVERN_Z - 2) * FX_ONE, 0);
}

// A küldetés tárgya szabad helyen áll: nem lakó mellett (ott az A beszél), nem kapun,
// és nem egy másik küldetés tárgyán, kivéve, ha egyszerre nem lehet nálam a kettő.
static void test_things(void)
{
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        bool stands = q->kind == Q_PLAY || q->kind == Q_DEFEND || q->kind == Q_SUMMON;
        if (q->hall || (!stands && q->kind != Q_TRAIL && q->kind != Q_ESCORT && q->kind != Q_PICK))
            continue;
        if (!q->prop || !q->thing)
            printf("%d: %s\n", q->id, q->title);
        CHECK(q->prop && q->prop < THING_COUNT && q->thing, q->title);
        for (int k = 0; k < (q->kind == Q_PICK ? PICK_SPOTS(q) : 1); k++)
        {
            int x, z, a, b;
            if (q->kind == Q_PICK)
                quest_item_spot(q, k, &x, &z);
            else
                quest_spot(q, 0, &x, &z);
            CHECK(!near_gate(x, z) || !stands, q->title);
            for (int n = 0; n < town_count && (stands || q->kind == Q_PICK); n++)
            {
                int dx = npcs[n].x - x, dz = npcs[n].z - z;
                CHECK(!npcs[n].name[0] || dx * dx + dz * dz >= (stands ? 5 * 5 : 3 * 3), q->title);
            }
            for (int j = 0; j < i && stands; j++)
            {
                const Quest *other = quest_at(j);
                if (other->hall || (other->kind != Q_PLAY && other->kind != Q_DEFEND && other->kind != Q_SUMMON))
                    continue;
                quest_spot(other, 0, &a, &b);
                CHECK((a - x) * (a - x) + (b - z) * (b - z) >= 5 * 5, q->title);
            }
        }
    }
}

int main(void)
{
    world_init();
    nodes_init();
    town_init();
    test_lines();
    test_places();
    test_folk();
    test_quests();
    test_fates();
    test_flow();
    test_things();
    if (failures)
        printf("%d hiba a párbeszédekben\n", failures);
    else
        printf("A párbeszédek próbája sikerült (%d lakó).\n", town_count);
    return failures != 0;
}
