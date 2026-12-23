#include "flock.h"

#include <stdio.h>

#include "choice.h"
#include "pals.h"
#include "panel.h"
#include "pets.h"
#include "sfx.h"
#include "stable.h"

Flock flock_mine;
static uint8_t caught, hunts;
static bool ready; // A számlálók kezdőértéke megvan

const Beast *flock_active(void)
{
    return flock_mine.active ? &flock_mine.list[flock_mine.active - 1] : NULL;
}

static int room(void)
{
    for (int k = 0; k < TAME_MAX; k++)
        if (!flock_mine.list[k].species)
            return k;
    return -1;
}

static const char *title_of(const Beast *b)
{
    static char text[40];
    snprintf(text, sizeof(text), "%s %s", beast_color_name(b->hue), beast_name(b->species));
    return text;
}

// --- Elrakás, elővétel -----------------------------------------------------

static bool mine(int who)
{
    if (who > FLOCK_PET)
        return stable_owns(who - FLOCK_PET);
    return who > 0 && who <= TAME_MAX && flock_mine.list[who - 1].species;
}

// Aki legutóbb kint volt, vagy ha ő már nincs meg, bárki más. 0: senki.
static int favorite(void)
{
    if (mine(flock_mine.last))
        return flock_mine.last;
    for (int k = 1; k <= FLOCK_PET + PET_COUNT; k++)
        if (mine(k))
            return k;
    return 0;
}

bool flock_any(void) { return favorite(); }

static const char *name_of(int who)
{
    return who > FLOCK_PET ? pet_def(who - FLOCK_PET)->name : title_of(&flock_mine.list[who - 1]);
}

void flock_toggle(void)
{
    static char text[64];
    int who = favorite();
    if (!who)
    {
        panel_notice("Még nincs társad");
        return;
    }
    bool out = flock_mine.active || stable_mine.pet;
    flock_mine.active = !out && who <= TAME_MAX ? who : 0;
    stable_mine.pet = !out && who > FLOCK_PET ? who - FLOCK_PET : 0;
    snprintf(text, sizeof(text), out ? "%s pihenni megy" : "%s veled tart", name_of(who));
    panel_notice(text);
}

int flock_state(const HostPacket *v, int local)
{
    return flock_mine.active || stable_mine.pet ? v->live.pals[local] : 0;
}

int flock_level(const Hero *hero)
{
    const Beast *b = flock_active();
    return b ? b->level : hero->progress.level;
}

// Szól, ha a társ kidőlt vagy felállt.
static void tell(int state)
{
    static char text[64];
    static int down; // Ki dőlt ki
    int who = flock_mine.last;
    if (!state || !mine(who))
        return;
    if (pal_rest(state) ? down != who : down == who)
    {
        down = pal_rest(state) ? who : 0;
        snprintf(text, sizeof(text), down ? "%s kidőlt, pihennie kell" : "%s újra talpon van", name_of(who));
        panel_notice(text);
    }
}

void flock_update(const Hero *hero, const HostPacket *v, int local)
{
    const TameView *t = &v->live.tame;
    static char text[64];
    if (!v->players[local].id)
        ready = false; // Másik gazda számlálói máshonnan indulnak
    else if (!ready)
    {
        ready = true;
        caught = t->caught;
        hunts = t->hunts[local];
    }
    else
    {
        if (caught != t->caught)
        {
            caught = t->caught;
            int k = room();
            if (t->who == local && k >= 0)
            {
                flock_mine.list[k] = (Beast){ .species = t->species, .hue = t->got, .level = t->level };
                bool alone = !flock_mine.active && !stable_mine.pet; // Akit kiválasztott, azt nem küldi el
                if (alone)
                    flock_mine.active = k + 1;
                snprintf(text, sizeof(text), alone ? "%s: mostantól veled tart!" : "%s a tiéd! Menü: Petek", title_of(&flock_mine.list[k]));
                panel_notice(text);
                sfx_play(SFX_BLESS, 0);
                panel_changed();
            }
        }
        int gained = (uint8_t)(t->hunts[local] - hunts);
        hunts = t->hunts[local];
        Beast *b = flock_mine.active ? &flock_mine.list[flock_mine.active - 1] : NULL;
        if (b && gained)
        {
            int stage = beast_stage(b->level);
            int limit = hero->progress.level < TAME_TOP ? hero->progress.level : TAME_TOP;
            if (beast_grow(b, gained, limit))
            {
                snprintf(text, sizeof(text), beast_stage(b->level) > stage ? "%s megnőtt! %d. szint" : "%s: %d. szint",
                         title_of(b), b->level);
                panel_notice(text);
                sfx_play(SFX_READY, 0);
            }
        }
    }
    if (stable_mine.pet)
        flock_mine.active = 0; // Egyszerre egy állat kísér
    if (flock_mine.active || stable_mine.pet)
        flock_mine.last = stable_mine.pet ? FLOCK_PET + stable_mine.pet : flock_mine.active;
    tell(flock_state(v, local));
    const Beast *b = flock_active();
    net_mate(b ? b->species : 0, b ? b->hue : 0, b ? b->level : 0);
}

static bool near(const Hero *hero, const HostPacket *v, int range)
{
    const TameView *t = &v->live.tame;
    if (!t->slot)
        return false;
    const ArenaMob *m = &v->mobs[t->slot - 1];
    int dx = m->x - (hero->x >> 8), dz = m->y - (hero->z >> 8);
    return m->hp && dx * dx + dz * dz <= range * range;
}

bool flock_offer(const Hero *hero, const HostPacket *v)
{
    return v->live.tame.tired && near(hero, v, TAME_RANGE - 4);
}

bool flock_catch(void)
{
    if (room() < 0)
    {
        panel_notice("Tele a csorda, engedj el valakit");
        flock_open();
        return true;
    }
    if (net_craft_busy())
        return false;
    net_craft_action(TAME, 0, 0);
    return true;
}

const char *flock_hint(const Hero *hero, const HostPacket *v)
{
    static char text[48];
    const TameView *t = &v->live.tame;
    if (!near(hero, v, 160))
        return NULL;
    if (t->tired)
        snprintf(text, sizeof(text), near(hero, v, TAME_RANGE - 4) ? "A: szelídítsd meg! (%d)" : "Elfáradt, menj oda! (%d)", t->tired);
    else
        snprintf(text, sizeof(text), "%s %s! Gyengítsd le", beast_color_name(t->hue),
                 beast_name(v->mobs[t->slot - 1].kind));
    return text;
}

// --- A lista ---------------------------------------------------------------

enum { NOBODY = 40, BOUGHT = 50, LET_GO = 100, SURE = 200 }; // BOUGHT: + PET_

static void fill(int sure);

static void pick(Hero *hero, int id)
{
    (void)hero;
    if (id >= SURE)
    {
        flock_mine.list[id - SURE] = (Beast){ 0 };
        if (flock_mine.active == id - SURE + 1)
            flock_mine.active = 0;
        fill(-1);
    }
    else if (id >= LET_GO)
        fill(id - LET_GO);
    else if (id >= NOBODY)
    {
        flock_mine.active = 0;
        stable_mine.pet = id >= BOUGHT ? id - BOUGHT : 0;
        fill(-1);
    }
    else
    {
        flock_mine.active = id + 1;
        stable_mine.pet = 0;
        fill(-1);
    }
}

static void fill(int sure)
{
    char side[20], hint[52];
    if (sure < 0)
        choice_again("Petek: ki jöjjön veled?", pick);
    else
        choice_again("Biztosan elengeded?", pick);
    int n = 0;
    for (int k = 0; k < TAME_MAX; k++)
    {
        const Beast *b = &flock_mine.list[k];
        if (!b->species || (sure >= 0 && sure != k))
            continue;
        n++;
        snprintf(side, sizeof(side), "%s%d. szint", flock_mine.active == k + 1 ? "veled, " : "", b->level);
        snprintf(hint, sizeof(hint), b->level < TAME_TOP ? "%s. Fejlődés: %d/%d" : "%s", beast_text(b->species), b->xp,
                 beast_next(b->level));
        if (sure < 0)
            choice_row(k, title_of(b), side, hint, true);
        else
            choice_row(SURE + k, title_of(b), "Igen, menjen", "Nem jön vissza. A B gomb mégsem.", true);
    }
    for (int k = 1; sure < 0 && k <= PET_COUNT; k++)
        if (stable_owns(PET_BYTE(0, k)))
        {
            n++;
            choice_row(BOUGHT + k, pet_def(k)->name, stable_mine.pet == k ? "veled" : "", pet_def(k)->text, true);
        }
    if (sure < 0 && n)
        choice_row(NOBODY, "Senki se jöjjön", flock_mine.active || stable_mine.pet ? "" : "most ez", "Mind pihennek, bármikor visszahívhatod őket.", true);
    for (int k = 0; sure < 0 && k < TAME_MAX; k++)
        if (flock_mine.list[k].species)
        {
            char text[48];
            snprintf(text, sizeof(text), "Elengedem: %s", title_of(&flock_mine.list[k]));
            choice_row(LET_GO + k, text, "", "Helyet csinál egy újnak.", true);
        }
    if (!n)
        choice_row(0, "Még nincs társad", "", "Keress ritka színű vadat, és gyengítsd le.", false);
}

void flock_open(void)
{
    choice_open("Szelíd társaim", pick);
    fill(-1);
}
