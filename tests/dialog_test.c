// A jelenetek és a lakók ellenőrzése. Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "journal.h"
#include "nodes.h"
#include "content.h"
#include "errands.h"
#include "folk.h"
#include "gfx.h"
#include "../source/list.h"
#include "kobold.h"
#include "market.h"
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

bool story_open(const Passage *gate) { (void)gate; return true; }
const HostPacket *net_party(void) { return &packet; }
int party_story(const HostPacket *v) { return v->rewards[0].journal.stage[LINE_MAIN]; }
int net_local_slot(void) { return 0; }
void net_craft_action(int a, int b, int c) { (void)a; (void)b; (void)c; }
bool net_craft_busy(void) { return false; }
void feed_from(const char *source) { (void)source; }
void feed_full(const char *text) { (void)text; }
void feed_add(const char *text, int count, int color) { (void)text; (void)count; (void)color; }
void craft_haul(NetParty *p, int i, int kind, int n) { (void)p; (void)i; (void)kind; (void)n; }
void panel_notice(const char *text) { (void)text; }
void panel_changed(void) { }
void mafia_ui_open(int family, bool boss) { (void)family; (void)boss; }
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

static void test_lines(void)
{
    CHECK(dialog_lines[0].scene, "az első sor jelenet");
    const DialogLine *scene = dialog_lines;
    int slips = 0;
    for (int i = 0; i < dialog_line_count; i++)
    {
        const DialogLine *line = &dialog_lines[i];
        if (line->scene)
        {
            scene = line;
            CHECK(line->scene > 0 && line->scene < 64 * DIALOG_WORDS, line->who);
            CHECK(find(line->who), line->who);
            CHECK(dialog_next(i) >= 0, "üres jelenet");
            CHECK(line->first >= 0 && line->first <= line->last
                  && (line->last <= STAGES || line->last == STAGE_END), line->who);
            for (int j = 0; j < i; j++)
                CHECK(dialog_lines[j].scene != line->scene, "kétszer kiosztott jelenet");
            continue;
        }
        check_text(line->text);
        if (!line->speaker)
            continue;
        check_text(line->speaker);
        // Vazul soha nem káromkodik, csak a befejezés legutolsó szavaként.
        static const char *swears[] = { "bazmeg", "basz", "BAZMEG", "szar", "kurv", "fasz",
                                        "geci", "picsá", "segg" };
        if (strstr(line->speaker, "Vazul"))
            for (unsigned j = 0; j < sizeof(swears) / sizeof(swears[0]); j++)
                if (strstr(line->text, swears[j]))
                {
                    slips++;
                    CHECK(scene->first == STAGES && dialog_next(i) < 0, line->text);
                }
    }
    CHECK(slips == 2, "Vazul egyetlen káromkodása a kétféle befejezésben");
}

// Mindenkinek van foglalkozása és hangja, és a tábláján is ez látszik.
static void test_folk(void)
{
    for (int i = 0; i < town_count; i++)
    {
        const Npc *npc = &npcs[i];
        if (npc->shape == LOOK_NONE || !npc->name[0])
            continue;
        const char *job = folk_job(npc->name);
        CHECK(job && job[0], npc->name);
        check_text(job ? job : "");
        packet.rewards[0].journal.stage[LINE_MAIN] = STAGES;
        while (!town_here(npc) && packet.rewards[0].journal.stage[LINE_MAIN]) // Van, aki csak a történet közben él ott
            packet.rewards[0].journal.stage[LINE_MAIN]--;
        plated[0] = voiced[0] = 0;
        town_draw(npc->x * FX_ONE + FX_ONE / 2, npc->z * FX_ONE + FX_ONE / 2, 0);
        CHECK(strstr(plated, npc->name), npc->name);
        if (!npc->talk[0][0] || npc->trade == TRADE_CHEST)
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
        bool met = false;
        for (int stage = 0; stage <= STAGES; stage++)
        {
            packet.rewards[0].journal.stage[LINE_MAIN] = stage;
            if (town_here(npc) && town_near(npc->x, npc->z) == npc)
                met = true;
        }
        CHECK(met || !npc->name[0], npc->name);
        // Akinek csak jelenete van, a történet végén se némuljon el.
        CHECK(town_here(npc) || strstr(npc->name, "Vazul"), npc->name);
        // Titok lehet hordóban is, de a lakó szabad helyen áll.
        if (npc->shape == LOOK_NONE || npc->shape == LOOK_HARMONICA)
            continue;
        CHECK(npc->talk[0][0] || !near_gate(npc->x, npc->z), npc->name);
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

static void test_flow(void)
{
    // Küldetésadó: egyszer a jelenet, utána a feladat, ami el is vállalható.
    memset(&packet, 0, sizeof(packet));
    const Npc *mama = find("Bögre Mama");
    town_open(mama);
    CHECK(talk_active(), "Mama jelenettel kezd");
    CHECK(play() > 1, "több soros");
    CHECK(town_talking(), "a jelenet után jön a feladat");
    town_panel(0);
    CHECK(strstr(screen, "Elvállalom"), screen);
    CHECK(town_confirm() == ACCEPT + LINE_MAIN, "elvállalható");
    CHECK(!town_talking(), "elvállalás után bezárul");

    // A B gomb átugorja, a jelenet hallottnak számít.
    int scenes = 1;
    for (; scenes < 20; scenes++)
    {
        town_open(mama);
        if (!talk_active())
            break;
        CHECK(town_skip() && town_talking(), "átugorva a feladatnál vagyunk");
        CHECK(!town_skip(), "a feladatot nem ugorja át");
        town_close();
    }
    CHECK(scenes == 4, "Mama négy jelenete egyszer hangzik el");
    CHECK(town_talking() && town_close() && !town_talking(), "bezárható");

    // Aki csak beszél, mindig mondja, és utána bezárul.
    const Npc *beggar = find("Koldus");
    for (int i = 0; i < 3; i++)
    {
        town_open(beggar);
        CHECK(play() == 1, "a koldus egy mondata");
        CHECK(!town_talking(), "nincs mögötte feladat");
    }
    town_open(beggar);
    CHECK(town_touch(20, 130) == -1 && !town_talking(), "érintéssel is bezárható");
    town_open(beggar);
    CHECK(town_close() && !talk_active(), "elsétálva is véget ér");

    // Az italárusnál az Elég gomb nem vásárol.
    town_open(find("Öreg Csikk"));
    CHECK(town_touch(20, 130) == -1 && town_talking(), "még nem ital");
    CHECK(town_touch(20, 130) == BUY_DRINK, "most már ital");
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

    // Leadott feladat után az új szakasz jelenete megelőzi a következő feladatot.
    dialog_remember(0, 0);
    dialog_remember(1, 0);
    static const int clues[] = { 2, 3, 4, 5, 7, 9, 14, 18, 27, 55 };
    for (unsigned i = 0; i < sizeof(clues) / sizeof(clues[0]); i++)
    {
        packet.rewards[0].journal.stage[LINE_MAIN] = clues[i] - 1;
        for (int again = 0; again < 20; again++) // A korábbiakat végighallgatja
        {
            town_open(mama);
            if (!talk_active())
                break;
            town_skip();
            town_close();
        }
        CHECK(!town_follow(), "amíg nincs előrelépés, nem szól közbe");
        packet.rewards[0].journal.stage[LINE_MAIN] = clues[i];
        CHECK(town_follow() && play() > 1, "új nyom Mamánál");
        CHECK(!town_follow() && town_talking(), "egyszer szól, utána jön a feladat");
        town_close();
    }
    packet.rewards[0].journal.stage[LINE_MAIN] = 0;

    // Bódog csak a bánya után ül be a kocsmába.
    const Npc *bodog = find("Pernye Bódog");
    CHECK(!town_here(bodog), "Bódog még a bányában van");
    packet.rewards[0].journal.stage[LINE_MAIN] = 5;
    CHECK(town_here(bodog), "Bódog kiszabadult");
    town_draw(TAVERN_X * FX_ONE, (TAVERN_Z - 2) * FX_ONE, 0);
}

static void test_deep_quests(void)
{
    town_close();
    memset(&packet,0,sizeof(packet));
    Journal *j=&packet.rewards[0].journal;
    j->stage[LINE_VELVET]=5;
    j->stage[LINE_MAIN]=STAGES;
    const Npc *giver=town_giver(j,LINE_VELVET);
    const char *guides[]={"Réz Rudi","Sós Lili","Fényes Pál"};
    for(int i=0;i<3;i++)
    {
        const Quest *q=journal_current(j,LINE_VELVET);
        CHECK(q && q->mob==MOB_ECHO+i,"alvilági cél");
        if(!q) return;
        CHECK(town_role(giver,j)[0]=='!',"új küldetés");
        town_open(giver);
        play();
        town_panel(0);
        CHECK(town_confirm()==ACCEPT+LINE_VELVET,"felvétel");
        CHECK(journal_take(j,LINE_VELVET),"napló");
        int x,z;
        CHECK(town_goal(j,LINE_VELVET,&x,&z) && x==q->x && z==q->z,"út a kapuhoz");
        town_open(find(guides[i]));
        CHECK(play()>=4,guides[i]);
        journal_update(j,x*16,z*16,q->mob,0);
        CHECK(town_role(giver,j)[0]=='?',"jutalom vár");
        CHECK(town_goal(j,LINE_VELVET,&x,&z) && x==giver->x && z==giver->z,"vissza a megbízóhoz");
        town_open(giver);
        play();
        town_panel(0);
        CHECK(town_confirm()==CLAIM+LINE_VELVET,"leadás");
        CHECK(journal_claim(j,LINE_VELVET,0)==q,"jutalom");
        town_close();
    }
}

int main(void)
{
    world_init();
    nodes_init();
    journal_init();
    town_init();
    test_lines();
    test_places();
    test_folk();
    test_flow();
    test_deep_quests();
    if (failures)
        printf("%d hiba a párbeszédekben\n", failures);
    else
        printf("A párbeszédek próbája sikerült (%d lakó).\n", town_count);
    return failures != 0;
}
