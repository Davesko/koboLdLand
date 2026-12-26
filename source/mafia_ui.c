#include "mafia_ui.h"

#include <stdio.h>

#include "boons.h"
#include "chart.h"
#include "choice.h"
#include "content.h"
#include "fates.h"
#include "feed.h"
#include "fx.h"
#include "jobs_ui.h"
#include "market.h"
#include "panel.h"
#include "repute.h"
#include "sfx.h"
#include "voice.h"
#include "wages.h"

enum { ROW_JOB = 1, ROW_GUARD, ROW_MARKET, ROW_GIFT, ROW_INSULT, ROW_PEACE, ROW_OATH, ROW_SWEAR, ROW_LATER, ROW_TEXT };
#define HOLD 1024 // Ennyi képkockánként akkor is újraküldi, ha a gazda tudja

static uint16_t at[GANGS];
static uint16_t known; // Bitek: erről a bandáról már jött hír
static uint8_t serial, state;
static bool begun, insult, at_boss;
static int with; // Akivel az ablakban beszélünk

static const NetReward *me(void) { return &net_party()->rewards[net_local_slot()]; }
static int level(void) { return me()->progress.level; }

static void tell(const char *format, int family)
{
    static char text[96];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    snprintf(text, sizeof(text), format, family_name(family));
#pragma GCC diagnostic pop
    panel_notice(text);
}

static void changed(const MafiaView *v, int local)
{
    const GangRoute *r = v->gang ? mafia_route(v->gang - 1) : NULL;
    if (!r)
        return;
    int family = r->family;
    bool mine = v->foes >> local & 1;
    if (v->state == GANG_CALM && !(ties_bits(&ties_mine) >> family & 1))
        tell("%s emberei járnak a közelben", family);
    else if (v->state == GANG_FIGHT && mine && state != GANG_FIGHT)
    {
        // Ha nem ők kerestek engem, én kezdtem.
        if (!(ties_bits(&ties_mine) >> family & 1))
            ties_shift(&ties_mine, family, -45);
        tell("Összevesztetek: %s", family);
        sfx_play(SFX_READY, 0);
    }
    else if (v->state == GANG_BEATEN && mine)
    {
        ties_shift(&ties_mine, family, -12);
        tell("Elverted őket: %s. A riválisuk örül", family);
        sfx_play(SFX_BLESS, 0);
        jobs_ui_beat(family);
    }
}

void mafia_ui_update(const HostPacket *view, int local)
{
    const MafiaView *v = &view->live.mafia;
    static uint16_t frames, seconds, wait;
    if (v->show < GANGS)
    {
        at[v->show] = v->at;
        known |= 1 << v->show;
    }
    if (++frames >= COMBAT_FPS)
    {
        frames = 0;
        if (ties_mine.guard && ++seconds >= 60)
        {
            seconds = 0;
            if (!--ties_mine.guard)
                tell("Lejárt a védelem: %s", ties_mine.guard_of);
        }
    }
    if (!begun || v->serial != serial)
    {
        if (begun)
            changed(v, local);
        begun = true;
        serial = v->serial;
        state = v->state;
    }
    // A gazda csak annyit tud a viszonyainkról, amennyit elküldünk neki.
    uint8_t bits = ties_bits(&ties_mine);
    if (wait)
        wait--;
    if (((v->ties[local] != bits && !wait) || insult) && !net_craft_busy())
    {
        net_craft_action(TIES, bits, insult ? TIES_INSULT : TIES_KNOWN);
        insult = false;
        wait = 90; // Amíg a visszajelzés ideér
    }
}

bool mafia_ui_spot(int gang, int *family, int *x, int *z)
{
    const GangRoute *r = mafia_route(gang);
    if (!r || !(known >> gang & 1) || at[gang] & 0x8000)
        return false;
    *family = r->family;
    mafia_spot(r, at[gang], x, z);
    return true;
}

bool mafia_ui_offer(const Hero *hero, const HostPacket *view)
{
    const MafiaView *v = &view->live.mafia;
    if (!v->gang || v->state != GANG_CALM || !mafia_route(v->gang - 1))
        return false;
    for (int m = v->first; m < v->first + GANG_SIZE && m < MOB_COUNT; m++)
        if (view->mobs[m].hp && !fx_beyond(view->mobs[m].x * 256 - hero->x, view->mobs[m].y * 256 - hero->z, FX(2.6)))
            return true;
    return false;
}

const char *mafia_ui_hint(const Hero *hero, const HostPacket *view)
{
    static char text[64];
    if (!mafia_ui_offer(hero, view))
        return NULL;
    snprintf(text, sizeof(text), "A: üzlet, %s", family_name(mafia_route(view->live.mafia.gang - 1)->family));
    return text;
}

// --- Üzlet -------------------------------------------------------------------

static void fill(bool fresh);

// A jellemünk az árat is mozgatja, a pecsét pedig felezi a védelem árát.
static int guard_price(void) { return repute_price(ties_guard_price(level()), repute_family(with)) / (repute_sworn() == with ? 2 : 1); }
static int gift_price(void) { return repute_price(ties_gift_price(level()), repute_family(with)); }
static int peace_price(void) { return repute_price(ties_peace_price(&ties_mine, with, level()), repute_family(with)); }

static int free_slot(const Hero *hero)
{
    for (int i = 0; i < hero->bag_size; i++)
        if (!hero->bag[i].base_id)
            return i;
    return -1;
}

// Örökre szól, ezért külön ablak kérdez rá.
static void oath(Hero *hero, int id)
{
    int slot = free_slot(hero);
    if (id != ROW_SWEAR)
    {
        fill(true);
        return;
    }
    if (slot < 0)
    {
        panel_notice("Nincs hely a táskádban a pecsétnek");
        return;
    }
    if (!repute_may_swear(with, ties_mine.trust[with]) || !repute_swear(with))
        return;
    repute_seal(with, level(), &hero->bag[slot]);
    ties_join(&ties_mine, with);
    feed_from(family_name(with));
    feed_add(content_item(hero->bag[slot].base_id)->name, 1, OVER_RARITY + hero->bag[slot].rarity);
    sfx_play(SFX_BLESS, 0);
    choice_close();
    tell("Felesküdtél. Mostantól a családod: %s", with);
    panel_changed();
}

static void ask_oath(void)
{
    static char title[48];
    char hint[96];
    snprintf(title, sizeof(title), "Eskü: %s", family_name(with));
    choice_open(title, oath);
    choice_row(ROW_TEXT, "Egyszer lehet, egy családnak, örökre.", "", "", false);
    snprintf(hint, sizeof(hint), "%s ellenség lesz.", family_name(ties_rival(with)));
    choice_row(ROW_TEXT, hint, "", "", false);
    choice_row(ROW_TEXT, "Jár a pecsét, és féláron a védelem.", "", "", false);
    choice_row(ROW_SWEAR, "Esküszöm", content_item(ITEM_FATE_HAND + with)->name, boon_text(ITEM_FATE_HAND + with), true);
    choice_row(ROW_LATER, "Alszom rá egyet", "", "Az ajánlat marad, amíg bírják a fajtádat.", true);
}

static void pay(int garas) { net_craft_action(PAY, garas & 255, garas >> 8); }

static void take_job(const Hero *hero)
{
    MafiaTies *t = &ties_mine;
    int type = rng_range(jobs_ui_rng(), JOB_HUNT, JOB_BEAT);
    if (!job_roll(jobs_ui_rng(), type, hero->x >> 12, hero->z >> 12, level(), &t->job))
        return;
    if (t->job.type == JOB_BEAT)
        t->job.target = ties_rival(with);
    t->job_of = with;
    if (t->job.x)
        chart_mark(t->job.x, t->job.z);
    static char text[96];
    job_text(&t->job, text, sizeof(text));
    choice_close();
    panel_notice(text);
    sfx_play(SFX_READY, 0);
}

void mafia_ui_job_done(void)
{
    MafiaTies *t = &ties_mine;
    int family = t->job_of;
    jobs_ui_pay(wage_arg(WAGE_FAMILY, t->trust[family] / 2 + 5 * repute_family(family)));
    t->job = (Job){ 0 };
    t->jobs += t->jobs < 255;
    ties_shift(t, family, 14);
    tell("Kész a munka. %s fizetett, és bólintott", family);
    sfx_play(SFX_BLESS, 0);
    panel_changed();
}

static void pick(Hero *hero, int id)
{
    MafiaTies *t = &ties_mine;
    int garas = me()->garas;
    if (!at_boss && !mafia_ui_offer(hero, net_party()))
    {
        choice_close();
        panel_notice("Továbbmentek. Vagy sosem voltak itt.");
        return;
    }
    if (id == ROW_JOB)
    {
        if (!t->job.type)
            take_job(hero);
        else if (t->job_of == with)
        {
            t->job = (Job){ 0 };
            ties_shift(t, with, -15);
            tell("Visszaléptél. Ezt felírták: %s", with);
            fill(false);
        }
        return;
    }
    if (id == ROW_OATH)
    {
        ask_oath();
        return;
    }
    if (id == ROW_INSULT)
    {
        ties_shift(t, with, -45);
        if (t->guard_of == with)
            t->guard = 0;
        if (t->trust[with] > TRUST_FEUD)
            t->trust[with] = TRUST_FEUD;
        choice_close();
        insult = !at_boss;
        tell(at_boss ? "Csend lett. Kint majd megtalálnak: %s" : "Ezt nem kellett volna: %s", with);
        return;
    }
    if (id == ROW_MARKET)
    {
        choice_close();
        market_open(SHOP_BLACK);
        return;
    }
    int price = id == ROW_GUARD ? guard_price() : id == ROW_GIFT ? gift_price() : peace_price();
    if (net_craft_busy() || garas < price)
        return;
    pay(price);
    sfx_play(SFX_BLESS, 0);
    if (id == ROW_GUARD)
    {
        t->guard = GUARD_MINUTES;
        t->guard_of = with;
        ties_shift(t, with, 3);
        tell("Mostantól rád vigyáznak: %s", with);
    }
    else if (id == ROW_GIFT)
    {
        ties_shift(t, with, 6);
        tell("Elrakták, és elfelejtették megszámolni: %s", with);
    }
    else
    {
        t->trust[with] = 0;
        tell("Béke van. Egyelőre: %s", with);
    }
    fill(false);
}

static void fill(bool fresh)
{
    const MafiaTies *t = &ties_mine;
    int trust = t->trust[with], garas = me()->garas, price;
    static char title[48];
    char text[64], side[32];
    snprintf(title, sizeof(title), "%s: %s", family_name(with), family_rank(trust));
    (fresh ? choice_open : choice_again)(title, pick);
    if (trust < 0 && at_boss)
    {
        price = peace_price();
        snprintf(side, sizeof(side), "%d garas", price);
        choice_row(ROW_PEACE, "Kössünk békét", side, "Elfelejtik, amit tettél. A garast nem.", garas >= price);
    }
    bool feud = trust <= TRUST_FEUD;
    static const char *const offers[FAMILIES] = { "Csendben kell végezni. Kérdezni nem.", "Olajozottan kell mennie.", "Finom munka, finom népnek." };
    if (!t->job.type)
        choice_row(ROW_JOB, "Van munka?", "bér és bizalom", offers[with], !feud);
    else
    {
        job_text(&t->job, text, sizeof(text));
        choice_row(ROW_JOB, text, t->job_of == with ? "visszalépek" : "másnak",
                   t->job_of != with ? "Előbb fejezd be, amit a másiknak ígértél."
                   : t->job.type == JOB_CARRY ? "Vigyázz: a riválisuk is hallott a csomagról." : "Aki visszalép, abban nem bíznak.",
                   t->job_of == with);
    }
    price = guard_price();
    snprintf(side, sizeof(side), t->guard && t->guard_of == with ? "még %d perc" : "%d garas", t->guard && t->guard_of == with ? t->guard : price);
    choice_row(ROW_GUARD, "Védelmi pénz", side, "20 percig nem bántanak, és beszállnak melletted.",
               !feud && garas >= price && !(t->guard && t->guard_of == with));
    choice_row(ROW_MARKET, "Mi esett le a szekérről?", trust >= 10 ? "feketepiac" : "bizalom: 10",
               "Ritka holmi, számla nélkül.", trust >= 10);
    price = gift_price();
    snprintf(side, sizeof(side), "%d garas", price);
    choice_row(ROW_GIFT, "Boríték az anyukának", side, "Egy kis figyelmesség: +6 bizalom.", !feud && garas >= price && trust < 60);
    if (at_boss && repute_sworn() < 0)
    {
        int soul = repute_family_soul(with);
        bool liked = repute_family(with) >= OATH_LIKES;
        char hint[96];
        if (liked)
            snprintf(hint, sizeof(hint), trust >= TRUST_FRIEND ? "Örökre szól. Pecsét jár érte, és egy ellenség." : "Bírnak, de előbb dolgozz meg a bizalmukért.");
        else
            snprintf(hint, sizeof(hint), "Olyan kell nekik, akiben több a %s, mint a %s.", soul_name(soul), soul_name(repute_foe(soul)));
        choice_row(ROW_OATH, "Befogadnátok?", repute_may_swear(with, trust) ? "eskü" : liked ? "bizalom: 50" : repute_word(repute_family(with)), hint, repute_may_swear(with, trust));
    }
    choice_row(ROW_INSULT, "Az anyád tudja, mit csinálsz?", at_boss ? "harag" : "verekedés", repute_sworn() == with ? "A családot nem sértegetjük. Hangosan." : "Innen nincs vissza. Csak drágán.", repute_sworn() != with);
}

void mafia_ui_open(int family, bool boss)
{
    with = family;
    static const char *const lines[4] = { "Na, mi kell? Gyorsan mondd.", "Üzlet? Mindig lehet róla beszélni.", "Szépen köszönj, aztán fizess.", "Te vagy az, akiről beszéltek?" };
    if (!boss)
        voice_say(content_mob(MOB_HAND + family)->name, lines[rng_range(jobs_ui_rng(), 0, 3)]);
    at_boss = boss;
    fill(true);
}

void mafia_ui_talk(const HostPacket *view)
{
    const GangRoute *r = view->live.mafia.gang ? mafia_route(view->live.mafia.gang - 1) : NULL;
    if (r)
        mafia_ui_open(r->family, false);
}
