#include "rovers_ui.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "choice.h"
#include "content.h"
#include "craft_work.h"
#include "effects.h"
#include "emote.h"
#include "fates.h"
#include "feed.h"
#include "glide.h"
#include "menu_style.h"
#include "nameplate.h"
#include "panel.h"
#include "prefs.h"
#include "regions.h"
#include "rover_text.h"
#include "sfx.h"
#include "voice.h"
#include "world.h"

#define TALK  FX(2.4)
#define NEAR  FX(6)
#define BARKS FX(10)
#define COST  310 // Egy kalandor ennyi lap
#define SHOT  10 // Ennyi képkockát repül a lövedéke
#define WOODEN (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG)

typedef enum { ROW_TEXT = 100, ROW_LIFT = 1, ROW_LOOT, ROW_SMOKE, ROW_NEWS, ROW_LEND, ROW_BACK, ROW_CLAIM, ROW_GIFT, ROW_INSULT, ROW_BYE,
               ROW_OFTEN, ROW_PEER } RowId;

// Amit a játékos gépe egy kalandorról tud, amíg itt van.
typedef struct
{
    Hero body;       // A rajzhoz: külső, felszerelés, mozdulat
    Glide glide;
    uint8_t who;     // + 1
    uint8_t serial, blow, act, level;
    bool met, aided, lain, helped, smoked, lent, gave, sore; // lain: a földön láttam közelről. sore: nem áll szóba velem
    bool hot;        // Az előbb mellém állt vagy hálás
    uint8_t shot;
    int32_t shot_x, shot_z;
    bool spared;     // Zsúfolt képen a távoli kimarad
    uint16_t alive;  // A célpontja élete
} Crew;

static Crew crew[ROVER_SLOTS];
static int with = -1;       // Akivel az ablakban beszélünk, a serial őrzi, hogy még ő az
static uint8_t with_serial;
static const char *said[2]; // Az ablak első két sora
static int held;            // Amit a gazda foglaltsága alatt választottak
static char title[48], line[96];

static bool rich(void) { return isDSiMode(); } // A szövegek többletmemóriában vannak

static RoverTie *tie(const Crew *c) { return &rovers_mine.tie[c->who - 1]; }
static const RoverDef *def(const Crew *c) { return rover_def(c->who - 1); }
static void pick(Hero *hero, int id);

static int32_t away(const Crew *c, const Hero *h) { return c->who ? fx_length(c->body.x - h->x, c->body.z - h->z) : FX(999); }

static void remember(Crew *c, int deed) { rover_deed(&rovers_mine, c->who - 1, deed); }

// Elment. Akit a földön hagytam, az nem felejti el.
static void leave(Crew *c)
{
    if (c->who && c->lain && !c->helped && c->act == ROVE_DOWN)
        remember(c, DEED_LEFT);
    c->who = 0;
}

static void enter(Crew *c, const RoverView *v)
{
    int who = v->who - 1;
    Hero *b = &c->body;
    memset(c, 0, sizeof(*c));
    c->who = v->who;
    c->serial = v->serial;
    c->blow = v->blow;
    c->act = v->act;
    c->level = v->level;
    b->look = rover_look(who);
    static const uint8_t slots[] = { SLOT_WEAPON, SLOT_OFFHAND, SLOT_HEAD, SLOT_BODY, SLOT_HANDS, SLOT_LEGS };
    for (unsigned k = 0; k < sizeof(slots); k++)
    {
        int slot = slots[k], id = slot == SLOT_WEAPON ? rover_weapon(who, v->level) : rover_armor(who, v->level, slot);
        if (!id)
            continue;
        // A felszerelése is állandó: ugyanaz a tárgy mindig ugyanúgy néz ki rajta.
        Rng rng;
        rng_init(&rng, 31 + who * 977 + id * 13);
        item_make(&rng, id, v->level < 8 ? RARITY_COMMON : v->level < 25 ? RARITY_RARE : RARITY_HEROIC, v->level, &b->equipment[slot]);
    }
    b->x = v->x * 256;
    b->z = v->y * 256;
    c->glide = (Glide){ .x = b->x, .z = b->z };
}

static void shoot(Crew *c, const HostPacket *view, int foe)
{
    int kind = def(c)->class_id;
    if (foe < 0 || (kind != CLASS_HUNTER && kind != CLASS_MAGE && kind != CLASS_SHAMAN))
        return;
    c->shot = SHOT;
    c->shot_x = view->mobs[foe].x * 256;
    c->shot_z = view->mobs[foe].y * 256;
}

static void blows(Crew *c, const RoverView *v, const HostPacket *view)
{
    KoboldPose *pose = &c->body.pose;
    if (v->blow == c->blow)
        return;
    c->blow = v->blow;
    switch (v->blow & 3)
    {
        case DUEL_HEAVY: pose->wound = HOLD_FRAMES; // Itt már a lecsapás jön
            pose->attack = ATTACK_FRAMES; shoot(c, view, v->foe - 1); break;
        case DUEL_HIT: pose->wound = 0; pose->attack = ATTACK_FRAMES; shoot(c, view, v->foe - 1); break;
        case DUEL_ROLL: pose->roll = ROLL_FRAMES; break;
        case DUEL_HURT: effects_burst(c->body.x, c->body.y + FX(0.6), c->body.z, RGB15(31, 10, 6)); break;
    }
}

static void animate(Crew *c, const RoverView *v, const HostPacket *view, const Hero *hero, int slot)
{
    Hero *b = &c->body;
    KoboldPose *pose = &b->pose;
    int32_t was_x = b->x, was_z = b->z;
    if (fx_beyond(v->x * 256 - b->x, v->y * 256 - b->z, FX(4)))
    {
        b->x = v->x * 256;
        b->z = v->y * 256;
        c->glide = (Glide){ .x = b->x, .z = b->z };
    }
    glide_step(&c->glide, &b->x, &b->z, v->x * 256, v->y * 256);
    b->y = world_height(b->x, b->z);
    int32_t dx = b->x - was_x, dz = b->z - was_z;
    bool moves = dx > 24 || dx < -24 || dz > 24 || dz < -24;
    pose->moving = fx_clamp(pose->moving + (moves ? 4 : -4), 0, 24);
    pose->stride += pose->moving * 40;
    if (pose->attack)
        pose->attack--;
    if (pose->roll)
        pose->roll--;
    pose->fallen = v->act == ROVE_DOWN;
    pose->sitting = v->act == ROVE_REST && !moves;
    pose->swimming = false;
    int emote = pose->fallen || moves ? EMOTE_NONE : v->act == ROVE_SMOKE ? EMOTE_SMOKE : EMOTE_NONE;
    pose->beat = pose->emote == emote ? pose->beat + 1 : 0;
    pose->emote = emote;
    if (emote == EMOTE_SMOKE && pose->beat % 90 == 60)
        effects_puff(b->x + sinLerp(b->yaw) / 4, b->y + FX(1.1), b->z + cosLerp(b->yaw) / 4);
    if (v->act == ROVE_GATHER && !moves && !pose->attack && (view->sequence + slot * 30) % 80 < 2)
        pose->attack = ATTACK_FRAMES; // Kapirgál
    int16_t want = b->yaw;
    const ArenaMob *foe = v->foe && v->foe <= CAMP_SLOTS ? &view->mobs[v->foe - 1] : NULL;
    if (foe && foe->hp)
        want = fx_heading(foe->x * 256 - b->x, foe->y * 256 - b->z);
    else if (moves)
        want = fx_heading(dx, dz);
    else if (!pose->fallen && !pose->sitting && away(c, hero) < TALK)
        want = fx_heading(hero->x - b->x, hero->z - b->z); // Rád néz, ha odamész
    b->yaw += fx_turn(b->yaw, want) / 6;
    if (c->shot)
    {
        int part = SHOT - --c->shot;
        int32_t x = b->x + (c->shot_x - b->x) / SHOT * part, z = b->z + (c->shot_z - b->z) / SHOT * part;
        effects_trail(x, world_height(x, z) + FX(0.7), z, def(c)->class_id == CLASS_MAGE ? RGB15(31, 14, 4) :
                      def(c)->class_id == CLASS_SHAMAN ? RGB15(10, 28, 12) : RGB15(28, 26, 20), 700);
    }
    // Amit ő ölt meg, annak nincs teteme és zsákmánya: egy pukkanás marad utána.
    if (foe)
    {
        if (c->alive && !foe->hp)
            for (int k = 0; k < 3; k++)
                effects_puff(foe->x * 256, world_height(foe->x * 256, foe->y * 256) + FX(0.2 + 0.2 * k), foe->y * 256);
        c->alive = foe->hp;
    }
}

// Új játék vagy másik kobold: az előző körülötte lévőiről semmit sem tud.
void rovers_ui_reset(void)
{
    memset(crew, 0, sizeof(crew));
    with = -1;
    held = 0;
}

void rovers_ui_update(const HostPacket *view, const Hero *hero, int local)
{
    for (int s = 0; s < ROVER_SLOTS; s++)
    {
        const RoverView *v = &view->live.rovers[s];
        Crew *c = &crew[s];
        bool here = rover_def(v->who - 1) && v->act && v->act < ROVE_ACTS;
        if (c->who && (!here || v->serial != c->serial || v->who != c->who))
            leave(c);
        if (!here)
            continue;
        if (!c->who)
            enter(c, v);
        int32_t d = away(c, hero);
        blows(c, v, view);
        animate(c, v, view, hero, s);
        if (c->act == ROVE_DOWN && v->act != ROVE_DOWN && c->lain && !c->helped)
        {
            if (v->act == ROVE_REST) // Magától kelt fel, mi meg csak néztük. Akit egy társ húz fel, az rágyújt
                remember(c, DEED_LEFT);
            c->lain = false;
        }
        c->act = v->act;
        c->level = v->level;
        if (indoor(hero->z >> 12))
            continue;
        if (d < NEAR && !c->met)
        {
            c->met = true;
            rover_meet(&rovers_mine, c->who - 1, v->level);
        }
        if (c->act == ROVE_DOWN && d < FX(4))
            c->lain = true;
        if (!c->aided && v->aided >> local & 1 && c->met)
        {
            c->aided = c->hot = true;
            remember(c, DEED_AIDED);
            snprintf(line, sizeof(line), "%s megjegyzi, hogy segítettél", def(c)->name);
            panel_notice(line);
        }
    }
    // Ha közben elment vagy verekedni kezdett, az ablak magától becsukódik.
    if (with >= 0 && !choice_shown())
        with = -1;
    if (with >= 0 && (!crew[with].who || crew[with].serial != with_serial || away(&crew[with], hero) > 2 * TALK || panel_fighting()))
    {
        with = -1;
        choice_close();
        panel_changed();
    }
    if (with < 0)
        held = 0;
    if (held && !net_craft_busy())
    {
        int id = held;
        held = 0;
        pick(NULL, id);
        panel_changed();
    }
}

// --- Rajz --------------------------------------------------------------------

static void bonfire(const Hero *b, int frame)
{
    static const Box logs[] = {
        { 0, 0, 0, 9, 3, 2, 30, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 1, 0, 2, 3, 9, 30, TILE_LOG, TILE_LOG, TILE_LOG },
    };
    int32_t x = b->x + sinLerp(b->yaw), z = b->z + cosLerp(b->yaw), y = world_height(x, z);
    glPolyFmt(WOODEN);
    glPushMatrix();
    gfx_translate(x, y, z);
    gfx_box(&logs[0], WHITE);
    gfx_box(&logs[1], WHITE);
    glPopMatrix(1);
    if (frame % 5 == 0)
        effects_fire(x, y + FX(0.12), z, FX(0.14), 1);
}

static void plate(const Crew *c, int32_t d, int frame, bool close)
{
    const RoverTie *t = tie(c);
    const RoverDef *r = def(c);
    const Hero *b = &c->body;
    char job[32];
    int beat = frame + c->serial * 97, part = beat % 420;
    // Időnként motyog valamit, különben a kasztja látszik. Akit nem ismerek, annak a neve sem.
    if (rich() && d < BARKS && (part < 150 || c->act == ROVE_DOWN))
        snprintf(job, sizeof(job), "%s", rover_busy(c->act, beat / 420));
    else
        snprintf(job, sizeof(job), c->act == ROVE_DOWN ? "Segítség!" : "%s %d.", class_name(r->class_id), c->level);
    bool known = t->met > 1 || t->deed > DEED_MET || c->met;
    rgb tint = t->bond <= BOND_FOE ? RGB15(31, 16, 14) : t->bond >= BOND_FRIEND ? RGB15(16, 31, 22) : RGB15(24, 28, 31);
    nameplate_add(known ? r->name : "Egy kalandor", job, b->x, b->y + (b->pose.fallen ? FX(0.8) : b->pose.sitting ? FX(1.35) : FX(1.7)), b->z,
                  tint, c->act == ROVE_DOWN ? RGB15(31, 22, 10) : RGB15(20, 24, 26), 0, close);
}

static int talkable(const Hero *hero)
{
    int best = -1;
    if (indoor(hero->z >> 12) || hero->aloft || hero->mount || panel_fighting() || !net_party()->rewards[net_local_slot()].hp)
        return -1;
    for (int s = 0; s < ROVER_SLOTS; s++)
        if (crew[s].who && !crew[s].sore && crew[s].act != ROVE_FIGHT && crew[s].act != ROVE_FLEE && away(&crew[s], hero) < TALK
            && (best < 0 || away(&crew[s], hero) < away(&crew[best], hero)))
            best = s;
    return best;
}

void rovers_ui_draw(const Hero *hero, int frame)
{
    if (indoor(hero->z >> 12))
        return;
    int close = talkable(hero), first = away(&crew[1], hero) < away(&crew[0], hero);
    for (int k = 0; k < ROVER_SLOTS; k++) // A közelebbi az első: zsúfolt helyen a másik marad ki
    {
        int s = k ^ first;
        Crew *c = &crew[s];
        int32_t d = away(c, hero);
        c->spared = s != close && gfx_spare() < COST + (c->spared ? 120 : 0);
        if (!c->who || c->spared || d > gfx_sight || !gfx_visible(c->body.x, c->body.z, FX(3)))
            continue;
        gfx_detail(c->body.x, c->body.z, FX_ONE);
        hero_draw(&c->body, frame + s * 71);
        gfx_detail_all();
        if (c->act == ROVE_REST && c->body.pose.sitting && d < GFX_CLOSE)
            bonfire(&c->body, frame);
        plate(c, d, frame, s == close);
    }
}

bool rovers_ui_spot(int slot, int32_t *x, int32_t *z, bool *down)
{
    const Crew *c = &crew[slot];
    *x = c->body.x;
    *z = c->body.z;
    *down = c->act == ROVE_DOWN;
    return c->who;
}

// --- Beszélgetés ---------------------------------------------------------------

bool rovers_ui_offer(const Hero *hero) { return talkable(hero) >= 0; }

const char *rovers_ui_hint(const Hero *hero)
{
    static char text[64];
    int s = talkable(hero);
    if (s < 0)
        return NULL;
    snprintf(text, sizeof(text), crew[s].act == ROVE_DOWN ? "A: elterült, %s" : "A: beszélsz vele, %s", def(&crew[s])->name);
    return text;
}

static void send(int what)
{
    net_craft_action(ROVER, with | what << 2, with_serial);
}

static void receive(int garas)
{
    craft_owe(garas);
    feed_from(def(&crew[with])->name);
    feed_add("garas", garas, OVER_GOLD);
}

static void pay(int garas) { net_craft_action(PAY, garas & 255, garas >> 8); }

static void say(const char *a, const char *b)
{
    said[0] = a;
    said[1] = b;
    snprintf(line, sizeof(line), "%s %s", a, b);
    voice_say(def(&crew[with])->name, line);
}

static void say_lines(const RoverSaid *s) { say(s->line[0], s->line[1]); }

// Az első szava: előbb a közös emlék, ha van, aztán ahogy éppen állunk.
static void greet(void)
{
    const Crew *c = &crew[with];
    const RoverTie *t = tie(c);
    int mood = rover_mood(&rovers_mine, c->who - 1, fates_soul());
    if (!rich())
        say("Van tüzed?", "Volt, bazmeg.");
    else if (c->act == ROVE_DOWN)
        say(mood <= BOND_FOE ? "Pont te? Mindegy, húzz fel," : "Húzz fel, kérlek! A fűben", mood <= BOND_FOE ? "aztán haragszom tovább." : "valami a fülembe dudorászik.");
    else if (c->hot)
        say("Láttad? Láttad, hogy vertük őket?", "Mondjuk, te is ott voltál. Köszönöm.");
    else if (rover_recalls(t->deed, t->met) && (t->met > 1 || c->helped) && (t->met & 1 || t->deed == DEED_LENT || t->deed == DEED_STOLEN || t->deed == DEED_LOOTED))
        say_lines(rover_recalls(t->deed, t->met / 2));
    else
        say_lines(rover_greets(c->who - 1, mood <= BOND_FOE ? TONE_FOE : mood >= BOND_FRIEND ? TONE_FRIEND : TONE_NEW));
}

static void fill(void);

static void after(void)
{
    sfx_play(SFX_READY, 0);
    fill();
}

static void pick(Hero *hero, int id)
{
    (void)hero;
    Crew *c = &crew[with < 0 ? 0 : with];
    if (with < 0 || !c->who || c->serial != with_serial || id == ROW_BYE)
    {
        choice_close();
        return;
    }
    if (held) // Már választott, csak a gazda még nem ért rá
        return;
    RoverTie *t = tie(c);
    int garas = net_party()->rewards[net_local_slot()].garas;
    if (id != ROW_NEWS && net_craft_busy()) // A gazda még az előzőt könyveli: mindjárt sorra kerül
    {
        held = id;
        return;
    }
    switch (id)
    {
        case ROW_LIFT:
            send(ROVER_LIFT);
            c->helped = true;
            remember(c, DEED_LIFTED);
            sfx_play(SFX_BLESS, 0);
            if (rich())
                say("Kösz! Két perc múlva már úgy mesélem,", "hogy én szedtelek össze téged.");
            fill();
            return;
        case ROW_LOOT:
            receive(rover_purse(c->level));
            c->helped = c->gave = c->sore = true;
            remember(c, DEED_LOOTED);
            snprintf(line, sizeof(line), "%s mindent látott, csak fekve", def(c)->name);
            choice_close();
            panel_notice(line);
            return;
        case ROW_SMOKE:
        {
            c->smoked = true;
            effects_puff(c->body.x, c->body.y + FX(1.1), c->body.z);
            int price = rover_theft(c->level);
            // A Csel embere néha a zsebedet is átnézi, amíg köhögsz.
            bool steals = def(c)->soul == SOUL_TRICK && t->bond < BOND_FRIEND && t->deed != DEED_STOLEN && garas >= price
                          && (c->serial * 7 + t->met * 3 + c->who) % 3 == 0;
            remember(c, DEED_SMOKED);
            if (steals)
            {
                pay(price);
                remember(c, DEED_STOLEN);
                c->sore = true;
                snprintf(line, sizeof(line), "%s kizsebelt: -%d garas", def(c)->name, price);
                choice_close();
                panel_notice(line);
                send(ROVER_SHOO);
                return;
            }
            if (rich())
                say("...", "Miről is beszéltünk? Voltunk már itt?");
            break;
        }
        case ROW_NEWS:
            if (rich())
            {
                int other = (c->who - 1 + 1 + (c->serial * 5 + t->met) % (ROVERS - 1)) % ROVERS;
                const RoverSaid *n = rover_news(c->serial + t->met);
                static char first[64];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
                snprintf(first, sizeof(first), n->line[0], rover_def(other)->name);
#pragma GCC diagnostic pop
                say(first, n->line[1]);
            }
            else
                say("Semmi.", "Ez is hír.");
            break;
        case ROW_LEND:
            if (garas < rover_loan(c->level))
                return;
            pay(rover_loan(c->level));
            c->lent = true;
            remember(c, DEED_LENT);
            if (rich())
                say("Megadom! Becsszó. A te becsszavad,", "mert az enyém zálogban van.");
            break;
        case ROW_BACK:
            receive(rover_loan(c->level) * 3 / 2);
            c->lent = true;
            remember(c, DEED_REPAID);
            if (rich())
                say("Itt a pénzed, kamatostul.", "Most fáj, hogy ismerlek.");
            break;
        case ROW_CLAIM:
            receive(rover_theft(c->level) * 3 / 2);
            remember(c, DEED_SETTLED);
            if (rich())
                say("Jól van, na! Itt a tiéd, meg egy kicsi", "másé is. Ne kérdezd, kié.");
            break;
        case ROW_GIFT:
            receive(rover_present(c->level));
            c->gave = true;
            remember(c, DEED_GIFT);
            if (rich())
                say("Tessék. Találtam. Volt mellette egy", "alvó gazdája, de őt otthagytam.");
            break;
        case ROW_INSULT:
            remember(c, DEED_INSULTED);
            c->sore = true;
            snprintf(line, sizeof(line), "%s ezt megjegyezte", def(c)->name);
            choice_close();
            panel_notice(line);
            send(ROVER_SHOO);
            return;
        default: return;
    }
    after();
}

static void fill(void)
{
    const Crew *c = &crew[with];
    const RoverTie *t = tie(c);
    const RoverDef *r = def(c);
    int garas = net_party()->rewards[net_local_slot()].garas;
    char side[24];
    snprintf(title, sizeof(title), "%s, %s %d.", r->name, class_name(r->class_id), c->level);
    choice_again(title, pick);
    choice_row(ROW_TEXT, said[0], "", "", false);
    choice_row(ROW_TEXT, said[1], "", "", false);
    if (c->act == ROVE_DOWN && !c->helped)
    {
        choice_row(ROW_LIFT, "Felsegítem", "", "Meg fogja jegyezni.", true);
        snprintf(side, sizeof(side), "+%d garas", rover_purse(c->level));
        choice_row(ROW_LOOT, "Kiforgatom a zsebét", side, "Ezt is meg fogja jegyezni.", true);
        choice_row(ROW_BYE, "Írd a többihez", "", "Otthagyod. Majd felkel magától.", true);
        return;
    }
    if (t->deed == DEED_STOLEN)
        choice_row(ROW_CLAIM, "Kérem vissza a pénzem!", "kamattal", "Elemelte a garasodat. Most visszaadja.", true);
    if (t->deed == DEED_LENT && !c->lent)
        choice_row(ROW_BACK, "Hol a pénzem?", "kamattal", "Kölcsönadtál neki. Ideje megadnia.", true);
    if (r->soul == SOUL_PURSE && t->deed != DEED_LENT && t->deed != DEED_STOLEN && t->bond > BOND_FOE && !c->lent)
    {
        snprintf(side, sizeof(side), "-%d garas", rover_loan(c->level));
        choice_row(ROW_LEND, "Adok kölcsön", side, "Ha legközelebb összefuttok, többet ad vissza.", garas >= rover_loan(c->level));
    }
    if (t->bond >= BOND_FRIEND && t->deed != DEED_GIFT && t->deed != DEED_LENT && t->deed != DEED_STOLEN && !c->gave)
        choice_row(ROW_GIFT, "Hoztál nekem valamit?", "", "A haverok néha adnak is.", true);
    if (!c->smoked)
        choice_row(ROW_SMOKE, "Szívunk egyet?", "", "Rövid ima, közösen.", true);
    choice_row(ROW_NEWS, "Mi hír a többiekről?", "", "Mindenki ismer mindenkit.", true);
    choice_row(ROW_INSULT, "Beszólok neki", "", "Megsértődik, és elmegy.", true);
    snprintf(side, sizeof(side), "%s", rover_bond_name(t->bond));
    choice_row(ROW_BYE, "Írd a többihez", side, "Elköszönsz.", true);
}

void rovers_ui_talk(const Hero *hero)
{
    int s = talkable(hero);
    if (s < 0)
        return;
    with = s;
    with_serial = crew[s].serial;
    held = 0;
    send(ROVER_HAIL); // Megáll, amíg beszélünk
    greet();
    choice_open("", pick);
    fill();
}

// --- Ismerőseim ------------------------------------------------------------------

void rovers_ui_row(char *out, int size)
{
    int known = 0, friends = 0;
    for (int i = 0; i < ROVERS; i++)
    {
        known += rovers_mine.tie[i].met > 0;
        friends += rovers_mine.tie[i].bond >= BOND_FRIEND;
    }
    snprintf(out, size, friends ? "%d/%d, ebből %d haver" : "%d/%d", known, ROVERS, friends);
}

static const char *deed_text(int deed)
{
    static const char *const texts[DEEDS] = {
        [DEED_MET] = "Láttátok egymást.", [DEED_AIDED] = "Együtt harcoltatok.", [DEED_LIFTED] = "Felsegítetted a földről.",
        [DEED_LEFT] = "Otthagytad a földön.", [DEED_LOOTED] = "Kiforgattad a zsebét.", [DEED_INSULTED] = "Beszóltál neki.",
        [DEED_SMOKED] = "Szívtatok egyet.", [DEED_LENT] = "Tartozik neked.", [DEED_REPAID] = "Megadta a pénzed.",
        [DEED_STOLEN] = "Kizsebelt téged!", [DEED_SETTLED] = "Visszaadta, amit ellopott.", [DEED_GIFT] = "Ajándékot kaptál tőle.",
    };
    return (unsigned)deed < DEEDS && texts[deed] ? texts[deed] : "";
}

static void book(void);
static void turn(Hero *hero, int id)
{
    (void)hero;
    if (id != ROW_OFTEN)
        return;
    prefs_next(PREF_ROVERS, 1);
    book();
}

static void book(void)
{
    char text[48], side[24], hint[96];
    choice_again("Ismerőseim", turn);
    snprintf(side, sizeof(side), "%s", prefs_value(PREF_ROVERS));
    choice_row(ROW_OFTEN, "Járnak-e kalandorok?", side, "Csapatban a gazda beállítása számít.", true);
    for (int i = 0; i < ROVERS; i++)
    {
        const RoverTie *t = &rovers_mine.tie[i];
        const RoverDef *r = rover_def(i);
        if (!t->met)
            continue;
        snprintf(text, sizeof(text), "%s, %s %d.", r->name, class_name(r->class_id), t->level);
        snprintf(hint, sizeof(hint), "%d. alkalom. %s", t->met, deed_text(t->deed));
        choice_row(ROW_PEER + i, text, rover_bond_name(t->bond), hint, true);
    }
}

void rovers_ui_book(void)
{
    choice_open("Ismerőseim", turn);
    book();
}
