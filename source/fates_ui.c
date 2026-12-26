#include "fates_ui.h"

#include <stdio.h>
#include <string.h>

#include "boons.h"
#include "choice.h"
#include "content.h"
#include "craft.h"
#include "craft_work.h"
#include "fates.h"
#include "feed.h"
#include "journal.h"
#include "mafia_ties.h"
#include "net_party.h"
#include "panel.h"
#include "prizes.h"
#include "renown.h"
#include "repute.h"
#include "rovers_door.h"
#include "sfx.h"
#include "town.h"
#include "wire.h"

enum { ROW_TEXT = 100, ROW_FATE = 200, ROW_RUNE = 300, ROW_FAME = 400, ROW_PEERS };

static int asked; // Melyik döntést kérdezi az ablak
static char head[64];

static int gain_garas(const FateGain *g, int quest) { return prize_garas(quest_def(quest)) * g->garas / 100; }

// Röviden, mit ad: "+56 garas", "2 Nyálka", "A Csendes Kéz +10".
static void gain_text(const FateGain *g, int quest, char *out, int size)
{
    int n = 0;
    out[0] = 0;
    if (gain_garas(g, quest))
        n += snprintf(out + n, size - n, "+%d garas", gain_garas(g, quest));
    if (g->n && n < size)
        n += snprintf(out + n, size - n, "%s%d %s", n ? ", " : "", g->n, craft_kind_name(g->mat));
    if (g->trust && n < size)
        snprintf(out + n, size - n, "%s%s %+d", n ? ", " : "", family_name(g->family), g->trust);
}

static void gain(const FateGain *g, int quest)
{
    int garas = gain_garas(g, quest);
    if (garas)
    {
        craft_owe(garas);
        feed_add("garas", garas, OVER_GOLD);
    }
    if (g->n)
    {
        int fits = craft_add(&craft_mine, g->mat, g->n);
        if (fits)
            feed_add(craft_kind_name(g->mat), fits, OVER_GREEN);
        else
            feed_full(craft_kind_name(g->mat));
    }
    if (g->trust)
        ties_shift(&ties_mine, g->family, g->trust);
}

static void decide(Hero *hero, int pick)
{
    (void)hero;
    choice_close();
    int had = 0;
    for (int r = 0; r < SOUL_RUNES; r++)
        had |= fate_rune_ready(r) << r;
    if (!fate_decide(asked, pick))
        return;
    const FateOption *o = fate_choice(asked);
    int fresh = -1; // A legritkább rúna, ami ettől nyílt
    for (int r = 0; r < SOUL_RUNES; r++)
        if (fate_rune_ready(r) && !(had >> r & 1))
            fresh = r;
    feed_from(fate_defs[asked].who);
    gain(&o->now, fate_defs[asked].quest);
    sfx_play(SFX_BLESS, 0);
    if (fresh < 0)
        snprintf(head, sizeof(head), "Ezt megjegyezték");
    else
        snprintf(head, sizeof(head), "%s: véshető a Naplóból", soul_rune_name(fresh));
    panel_notice(head);
    panel_changed();
}

static void ask(int fate)
{
    const FateDef *d = &fate_defs[fate];
    char side[48];
    asked = fate;
    choice_open(d->title, decide);
    for (int k = 0; k < 2; k++)
        choice_row(ROW_TEXT + k, d->ask[k], "", "", false);
    for (int k = 1; k <= FATE_OPTIONS; k++)
        if (d->options[k - 1].label)
        {
            const FateOption *o = &d->options[k - 1];
            bool may = fate_open(fate, k);
            gain_text(&o->now, d->quest, side, sizeof(side));
            choice_row(k, may ? o->label : "???", may ? side : "", may ? o->hint : "Ehhez korábban másképp kellett volna döntened.", may);
        }
}

void fates_ui_claimed(int quest)
{
    int fate = fate_of(quest);
    if (fate >= 0 && !fate_pick(fate))
        ask(fate);
}

static void done(Hero *hero, int id)
{
    (void)hero;
    (void)id;
    choice_close();
}

static void tell(int fate)
{
    const FateDef *d = &fate_defs[fate];
    const FateOption *o = fate_choice(fate);
    char text[64], side[48];
    snprintf(head, sizeof(head), "%s emlékszik", d->who);
    choice_open(head, done);
    for (int k = 0; k < 3; k++)
        choice_row(ROW_TEXT + k, o->echo[k], "", "", false);
    gain_text(&o->later, d->echo, side, sizeof(side));
    if (o->item)
        choice_row(1, content_item(o->item)->name, side, boon_text(o->item), true);
    else
    {
        snprintf(text, sizeof(text), "Ezt választottad: %s", o->label);
        choice_row(1, side[0] ? side : "Ennyi", "", text, true);
    }
}

void fates_ui_update(Hero *hero)
{
    static uint8_t rest;
    if (++rest % 16 || choice_shown() || town_talking() || panel_fighting() || net_craft_busy())
        return;
    for (int f = 0; f < FATES; f++)
    {
        const FateOption *o = fate_choice(f);
        if (!o || fate_paid(f) || !journal_done(&journal_mine, fate_defs[f].echo))
            continue;
        Item item;
        if (fate_item(f, net_party()->rewards[net_local_slot()].progress.level, &item))
        {
            // Egyetlen van belőle: megvárja, míg lesz neki hely a táskában.
            int slot = 0;
            while (slot < hero->bag_size && hero->bag[slot].base_id)
                slot++;
            if (slot == hero->bag_size)
                continue;
            hero->bag[slot] = item;
            feed_from(fate_defs[f].who);
            feed_add(content_item(item.base_id)->name, 1, OVER_RARITY + item.rarity);
        }
        fate_settle(f);
        feed_from(fate_defs[f].who);
        gain(&o->later, fate_defs[f].echo);
        sfx_play(SFX_BLESS, 0);
        panel_close();
        tell(f);
        return;
    }
}

static void carve(Hero *hero, int soul)
{
    Item *w = &hero->equipment[SLOT_WEAPON];
    if (panel_fighting())
        panel_notice("Harc közben remeg a kezed");
    else if (!w->base_id)
        panel_notice("Nincs fegyver a kezedben");
    else if (fate_rune_ready(soul))
    {
        w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + soul;
        net_gear(hero->equipment, true);
        sfx_play(SFX_BLESS, 0);
        snprintf(head, sizeof(head), "%s a fegyvereden", soul_rune_name(soul));
        panel_notice(head);
    }
}

static void back(Hero *hero, int id)
{
    (void)hero;
    if (id == ROW_TEXT)
        fates_ui_open();
}

// Ki mit gondol rólam: a családok, aztán a vidékek.
static void fame(void)
{
    char side[48], hint[100];
    choice_open("A híred", back);
    choice_row(ROW_TEXT, "Vissza a döntésekhez", "", "Szív nem bírja a Zsebet, Zseb a Cselt, Csel a Szívet.", true);
    for (int f = 0; f < FAMILIES; f++)
    {
        int by = repute_family(f), soul = repute_family_soul(f);
        snprintf(side, sizeof(side), "%s", repute_sworn() == f ? "a családod" : repute_word(by));
        snprintf(hint, sizeof(hint), by ? "%s kell nekik, %s nem. Az áraik %+d%%." : "%s kell nekik, %s nem.",
                 soul_name(soul), soul_name(repute_foe(soul)), -5 * by);
        choice_row(ROW_TEXT + 1, family_name(f), side, hint, true);
    }
    for (int land = 0; land < REALMS; land++)
    {
        int by = repute_land(land), soul = repute_land_soul(land);
        snprintf(side, sizeof(side), by ? "%s %+d" : "%s", repute_word(by / REPUTE_LAND), by);
        snprintf(hint, sizeof(hint), "%s kell nekik, %s nem. Hírnév: %s.", soul_name(soul), soul_name(repute_foe(soul)), renown_rank_name(renown_rank(land)));
        choice_row(ROW_TEXT + 1, region_title(land), side, hint, true);
    }
}

static void picked(Hero *hero, int id)
{
    if (id == ROW_FAME)
    {
        fame();
        return;
    }
    if (id == ROW_PEERS)
    {
        rovers_door_book();
        return;
    }
    if (id >= ROW_RUNE)
    {
        choice_close();
        carve(hero, id - ROW_RUNE);
    }
    else if (id >= ROW_FATE)
    {
        int fate = id - ROW_FATE;
        if (!fate_pick(fate))
            ask(fate);
        else if (fate_paid(fate))
            tell(fate);
    }
}

void fates_ui_row(char *out, int size)
{
    int made = 0;
    for (int f = 0; f < FATES; f++)
        made += fate_pick(f) > 0;
    snprintf(out, size, made ? "%s, %d döntés" : "Még senki sem ismer", fates_title(), made);
}

void fates_ui_open(void)
{
    char text[64], side[48], hint[100];
    int hidden = 0;
    choice_open("Döntéseim", picked);
    snprintf(side, sizeof(side), "Szív %d  Zseb %d  Csel %d", fate_soul(SOUL_HEART), fate_soul(SOUL_PURSE), fate_soul(SOUL_TRICK));
    choice_row(ROW_TEXT, fates_title(), side, "Három egyforma döntés után jár a jellemed rúnája.", false);
    choice_row(ROW_FAME, "Kinek tetszik ez?", "a híred", "A három család és a tizenhét vidék véleménye.", true);
    if (rovers_door_row(side, sizeof(side)))
        choice_row(ROW_PEERS, "Ismerőseim", side, "A kalandorok, akikkel összefutottál.", true);
    for (int f = 0; f < FATES; f++)
    {
        const FateOption *o = fate_choice(f);
        if (o)
        {
            snprintf(text, sizeof(text), "%s: %s", fate_defs[f].title, o->label);
            if (fate_paid(f))
                snprintf(hint, sizeof(hint), "Lezárva. Nyomj rá, ha felidéznéd!");
            else
                snprintf(hint, sizeof(hint), "Még visszatér: %s", quest_def(fate_defs[f].echo)->title);
            choice_row(ROW_FATE + f, text, soul_name(o->soul), hint, fate_paid(f));
        }
        else if (journal_done(&journal_mine, fate_defs[f].quest))
            choice_row(ROW_FATE + f, fate_defs[f].title, "dönts!", "Ezzel még adós vagy.", true);
        else
            hidden++;
    }
    for (int t = 0; t < SOULS; t++)
    {
        snprintf(side, sizeof(side), fate_rune_ready(t) ? "felvésem" : "%s %d/%d", soul_name(t), fate_soul(t), SOUL_NEEDS);
        choice_row(ROW_RUNE + t, soul_rune_name(t), side, soul_rune_text(t), fate_rune_ready(t));
    }
    int secret = 0;
    for (int r = SOULS; r < SOUL_RUNES; r++)
        if (fate_rune_ready(r))
            choice_row(ROW_RUNE + r, soul_rune_name(r), "felvésem", soul_rune_text(r), true);
        else
            secret++;
    if (secret)
    {
        snprintf(text, sizeof(text), "%d rejtett rúna", secret);
        choice_row(ROW_TEXT + 2, text, "", "Két jellem keveréke, vagy egyetlen jellem a végletekig.", false);
    }
    if (hidden)
    {
        snprintf(text, sizeof(text), "Még %d döntés vár rád", hidden);
        choice_row(ROW_TEXT + 1, text, "", "Küldetések leadásakor kerülnek eléd.", false);
    }
}
