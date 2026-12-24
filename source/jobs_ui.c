#include "jobs_ui.h"

#include <stdio.h>

#include "chart.h"
#include "choice.h"
#include "craft_work.h"
#include "errands.h"
#include "mafia_ui.h"
#include "net_party.h"
#include "panel.h"
#include "regions.h"
#include "sfx.h"
#include "voice.h"
#include "wages.h"

enum { ROW_ERRAND = 1, ROW_FAMILY, ROW_DROP, ROW_TAKE, ROW_OTHER, ROW_TIE };
#define WAITING 8

static uint8_t wages[WAITING], wage_count; // A gazdához egyszerre egy művelet mehet
static Errand offer;
static int at_x, at_z;

Rng *jobs_ui_rng(void) { return &craft_rng; }

static int level(void) { return net_party()->rewards[net_local_slot()].progress.level; }

void jobs_ui_pay(int arg)
{
    if (wage_count < WAITING)
        wages[wage_count++] = arg;
}

static void show_way(const Job *j)
{
    if (j->x)
        chart_mark(j->x, j->z);
}

// A lépés kész: jön a következő, vagy a lánc vége.
static void advance(void)
{
    static char text[112];
    Errand was = errand_mine;
    sfx_play(SFX_BLESS, 0);
    if (errand_next(&craft_rng, at_x, at_z, level(), &errand_mine))
    {
        jobs_ui_pay(wage_arg(WAGE_STEP, 0));
        job_text(&errand_mine.job, text, sizeof(text));
        show_way(&errand_mine.job);
    }
    else
    {
        jobs_ui_pay(wage_arg(WAGE_CHAIN, was.step + 1));
        snprintf(text, sizeof(text), "%s", errand_end(&was));
    }
    panel_notice(text);
    panel_changed();
}

void jobs_ui_update(const Hero *hero)
{
    static uint8_t clock;
    if (wage_count && !net_craft_busy())
    {
        net_craft_action(ERRAND, wages[0], 0);
        wage_count--;
        for (int i = 0; i < wage_count; i++)
            wages[i] = wages[i + 1];
    }
    if (++clock < 20)
        return;
    clock = 0;
    int x = hero->x >> 12, z = hero->z >> 12;
    if (z < OUTDOOR_DEPTH)
        at_x = x, at_z = z;
    if (hero->aloft)
        return; // Fentről nem számít
    if (job_at(&errand_mine.job, x, z))
        advance();
    if (job_at(&ties_mine.job, x, z))
        mafia_ui_job_done();
}

void jobs_ui_kill(int kind)
{
    if (job_kill(&errand_mine.job, kind))
        advance();
    if (job_kill(&ties_mine.job, kind))
        mafia_ui_job_done();
}

void jobs_ui_beat(int family)
{
    if (job_beat(&ties_mine.job, family))
        mafia_ui_job_done();
}

// --- Listák ------------------------------------------------------------------

static void picked(Hero *hero, int id)
{
    (void)hero;
    if (id == ROW_ERRAND || id == ROW_FAMILY)
    {
        const Job *j = id == ROW_ERRAND ? &errand_mine.job : &ties_mine.job;
        show_way(j);
        choice_close();
        panel_close();
        panel_notice(j->x ? "Jelet tettem a térképre" : "Őket te keresd meg: sétálnak");
    }
    else if (id == ROW_DROP)
    {
        errand_mine = (Errand){ .finished = errand_mine.finished };
        panel_notice("Otthagytad. Már másnak panaszkodik.");
        jobs_ui_open();
    }
}

void jobs_ui_open(void)
{
    char text[64], side[24], hint[96];
    choice_open("Munkáim", picked);
    if (errand_mine.theme)
    {
        job_text(&errand_mine.job, text, sizeof(text));
        snprintf(side, sizeof(side), "%d/%d", errand_mine.step + 1, errand_mine.steps);
        choice_row(ROW_ERRAND, text, side, errand_line(&errand_mine), true);
        snprintf(hint, sizeof(hint), "%s: %s", errand_who(&errand_mine), errand_title(&errand_mine));
        choice_row(ROW_DROP, "Otthagyom a megbízást", "", hint, true);
    }
    else
        choice_row(0, "Nincs megbízásod", "", "Minden település hirdetőtábláján akad egy.", false);
    if (ties_mine.job.type)
    {
        job_text(&ties_mine.job, text, sizeof(text));
        choice_row(ROW_FAMILY, text, "családi", family_name(ties_mine.job_of), true);
    }
    for (int f = 0; f < FAMILIES; f++)
    {
        snprintf(side, sizeof(side), "%s %+d", family_rank(ties_mine.trust[f]), ties_mine.trust[f]);
        bool guarded = ties_mine.guard && ties_mine.guard_of == f;
        if (guarded)
            snprintf(hint, sizeof(hint), "Védenek, még %d percig.", ties_mine.guard);
        else
            snprintf(hint, sizeof(hint), ties_mine.trust[f] <= TRUST_FEUD ? "Meglátnak, megvernek. Békélni a főnöküknél lehet."
                     : ties_mine.trust[f] >= TRUST_FRIEND ? "Ha a közelükben verekszel, beszállnak." : "Bandáik az utakat járják. Szólítsd meg őket!");
        choice_row(ROW_TIE + f, family_name(f), side, hint, false);
    }
}

static void answer(Hero *hero, int id)
{
    if (id == ROW_OTHER)
    {
        offer.theme = 0;
        jobs_ui_offer(hero);
        return;
    }
    if (id != ROW_TAKE || errand_mine.theme)
        return;
    int finished = errand_mine.finished;
    errand_mine = offer;
    errand_mine.finished = finished;
    offer.theme = 0;
    choice_close();
    show_way(&errand_mine.job);
    static char text[64];
    job_text(&errand_mine.job, text, sizeof(text));
    panel_notice(text);
    sfx_play(SFX_READY, 0);
}

static void offer_at(int x, int z)
{
    if (errand_mine.theme)
    {
        jobs_ui_open();
        return;
    }
    char text[64], side[32];
    choice_open("Megbízás", answer);
    // Ugyanitt ugyanaz vár, amíg mást nem kér. Másik fogadóban új.
    static int asked_x, asked_z;
    if (!offer.theme || (asked_x - x) * (asked_x - x) + (asked_z - z) * (asked_z - z) > 400)
    {
        offer = (Errand){ 0 };
        errand_roll(&craft_rng, x, z, level(), &offer);
        asked_x = x;
        asked_z = z;
    }
    if (!offer.theme)
    {
        choice_row(0, "Most senkinek nincs baja", "", "Ez is olyan nap.", false);
        return;
    }
    voice_say(errand_who(&offer), errand_plea(&offer));
    choice_row(0, errand_who(&offer), errand_title(&offer), errand_plea(&offer), false);
    job_text(&offer.job, text, sizeof(text));
    snprintf(side, sizeof(side), "%d lépés", offer.steps);
    choice_row(0, text, side, errand_line(&offer), false);
    snprintf(side, sizeof(side), "%d garas + tárgy", wage_garas(wage_arg(WAGE_CHAIN, offer.steps), level())
             + (offer.steps - 1) * wage_garas(WAGE_STEP, level()));
    choice_row(ROW_TAKE, "Elvállalom", side, errand_plea(&offer), true);
    choice_row(ROW_OTHER, "Valaki más?", "", "Akad itt még, aki sír.", true);
}

void jobs_ui_offer(const Hero *hero) { offer_at(hero->x >> 12, hero->z >> 12); }
void jobs_ui_board(void) { offer_at(at_x, at_z); }
