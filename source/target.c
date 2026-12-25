#include "target.h"

#include <stdio.h>
#include <string.h>

#include "fx.h"
#include "overlay.h"
#include "packs.h"
#include "ui.h"

enum { BAR_X = 48, BAR_W = 160, BAR_Y = 14, BAR_H = 6, RECENT = 240 };

static uint16_t health[MOB_COUNT];
static uint8_t kinds[MOB_COUNT];
static int last = -1, last_left; // Akit legutóbb sebeztek a közelben

static int32_t far_from(const Hero *h, const ArenaMob *m) { return fx_length(m->x * 256 - h->x, m->y * 256 - h->z); }

static int choose(const Hero *h, const HostPacket *v, int locked)
{
    int nearest = -1;
    int32_t best = FX(7);
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &v->mobs[i];
        int32_t far = m->hp ? far_from(h, m) : FX(100);
        if (kinds[i] == m->kind && m->hp < health[i] && far < FX(12))
        {
            last = i;
            last_left = RECENT;
        }
        kinds[i] = m->kind;
        health[i] = m->hp;
        if (m->hp && m->state & MOB_ANGRY && far < best)
        {
            best = far;
            nearest = i;
        }
    }
    if (last_left)
        last_left--;
    if (locked >= 0 && locked < MOB_COUNT && v->mobs[locked].hp)
        return locked;
    if (last >= 0 && last_left && v->mobs[last].hp && far_from(h, &v->mobs[last]) < FX(14))
        return last;
    return nearest;
}

static const struct { uint8_t bit, color; const char *name; } marks[] = {
    { MOB_POISONED, OVER_GREEN, "Mérgezett" }, { MOB_STUNNED, OVER_GOLD, "Kábult" }, { MOB_SLOWED, OVER_BLUE, "Lassított" },
    { MOB_MARKED, OVER_PLUM, "Megjelölt" },    { MOB_OPEN, OVER_RED, "Sebezhető" },
};
enum { MARKS = sizeof(marks) / sizeof(marks[0]), MARK_BITS = MOB_POISONED | MOB_STUNNED | MOB_SLOWED | MOB_MARKED | MOB_OPEN };

static int on_board = -1;
bool target_shown(void) { return on_board >= 0; }

void target_update(const Hero *hero, const HostPacket *view, int locked)
{
    static struct { int who, kind, level, hp, max, state, aura, grudge; } was = { .who = -1 };
    char text[64];
    int who = hero->fighter.hp ? choose(hero, view, locked) : -1;
    on_board = who;
    if (who < 0)
    {
        if (was.who >= 0)
            overlay_clear(STRIP_TARGET, 0, overlay_height(STRIP_TARGET));
        was.who = -1;
        return;
    }
    const ArenaMob *m = &view->mobs[who];
    if (was.who < 0) // Addig a küldetés sora állt itt
        overlay_clear(STRIP_TARGET, 0, overlay_height(STRIP_TARGET));
    const Grudge *grudge = grudge_on(view, who);
    int aura = element_on(view, who), wins = grudge ? grudge->wins : 0;
    bool other = was.who != who || was.kind != m->kind || was.level != m->level || was.grudge != wins;
    int state = m->state & MARK_BITS;
    if (other)
    {
        const char *trait = trait_name(trait_of(m)), *name = ui_name(content_mob(m->kind)->name);
        if (grudge) // A gyilkosom
            snprintf(text, sizeof(text), "%s%s%s  %d. szint", grudge_name(grudge), *trait ? ", " : "", trait, mob_level(m));
        else
            snprintf(text, sizeof(text), "%s%s%s  %d. szint", *trait ? trait : mob_elite(m) ? "Elit" : "", mob_elite(m) ? " " : "", name, mob_level(m));
        overlay_clear(STRIP_TARGET, 0, BAR_Y - 1);
        overlay_text(STRIP_TARGET, (256 - ui_text_width(text)) / 2, 1, 1, grudge ? OVER_RED : mob_elite(m) || mob_rare(m->kind) ? OVER_GOLD : OVER_PAPER, text);
    }
    if (other || was.hp != m->hp || was.max != m->max_hp)
    {
        int full = m->max_hp ? fx_clamp(BAR_W * m->hp / m->max_hp, 1, BAR_W) : BAR_W;
        overlay_clear(STRIP_TARGET, BAR_Y - 1, BAR_H + 2);
        overlay_fill(STRIP_TARGET, BAR_X - 1, BAR_Y - 1, BAR_W + 2, BAR_H + 2, OVER_INK);
        overlay_fill(STRIP_TARGET, BAR_X, BAR_Y, BAR_W, BAR_H, OVER_GREY);
        overlay_fill(STRIP_TARGET, BAR_X, BAR_Y, full, BAR_H, m->hp * 4 < m->max_hp ? OVER_RED : OVER_GREEN);
    }
    if (other || was.hp != m->hp || was.max != m->max_hp || was.state != state || was.aura != aura)
    {
        // Alatta számmal az élete, utána a hatások.
        overlay_clear(STRIP_TARGET, BAR_Y + BAR_H + 1, overlay_height(STRIP_TARGET) - BAR_Y - BAR_H - 1);
        snprintf(text, sizeof(text), "%d / %d", m->hp, m->max_hp);
        int wide = ui_text_width(text), y = BAR_Y + BAR_H + 1;
        for (int i = 0; i < MARKS; i++)
            wide += state & marks[i].bit ? ui_text_width(marks[i].name) + 7 : 0;
        wide += aura ? ui_text_width(element_mark(aura)) + 7 : 0;
        int x = wide < 252 ? (256 - wide) / 2 : 2;
        overlay_text(STRIP_TARGET, x, y, 1, OVER_PAPER, text);
        x += ui_text_width(text) + 7;
        if (aura)
        {
            static const uint8_t colors[ELEMENTS] = { 0, OVER_RED, OVER_BLUE, OVER_GOLD, OVER_GREEN, OVER_GREY, OVER_BLUE };
            overlay_text(STRIP_TARGET, x, y, 1, colors[aura], element_mark(aura));
            x += ui_text_width(element_mark(aura)) + 7;
        }
        for (int i = 0; i < MARKS; i++)
            if (state & marks[i].bit)
            {
                overlay_text(STRIP_TARGET, x, y, 1, marks[i].color, marks[i].name);
                x += ui_text_width(marks[i].name) + 7;
            }
    }
    was.who = who;
    was.kind = m->kind;
    was.level = m->level;
    was.hp = m->hp;
    was.max = m->max_hp;
    was.state = state;
    was.aura = aura;
    was.grudge = wins;
}
