#include "knack_show.h"

#include <nds.h>
#include <stdio.h>

#include "craft_work.h"
#include "effects.h"
#include "gfx.h"
#include "panel.h"
#include "parts.h"
#include "ui.h"

#define PUFF  48   // Képkocka két pöffenet közt
#define QUIET 900  // Ennyit hallgat két mondat közt
#define BORED 5400 // Ennyi csend után magától is megszólal

static int since;
static const char *speaker = "Tárgy"; // Melyik holmim beszél

static const char *const lines[][6] = {
    [SAY_IDLE] = { "Megyünk még, vagy ez már a cél?", "Ásnék egyet, ha lenne szám.", "Tudod, hogy hallak horkolni?",
                   "Régen bánya voltam. Csend volt.", "Van nálad valami rágcsa? Nem nekem.", "Mit nézünk? Én is nézem." },
    [SAY_KILL] = { "Ezt én csináltam. Te csak fogtál.", "Bocs! Nem neki. Neked, izzadsz.", "Ő kezdte. Tanúsítom.",
                   "Volt családja? Mindegy, már mindegy.", "Szép volt! Főleg én.", "Következő! Sorszámot kérek." },
    [SAY_HURT] = { "Ez fájt? Nekem nem.", "Vérzel. Csak szólok.", "Ha elesel, a kovácshoz vigyenek!",
                   "Van az az ital. Az üvegben.", "Fuss! Engem is vigyél!", "Ilyenkor szoktak gurulni." },
    [SAY_CHEST] = { "Fele az enyém.", "Van benne kenőolaj?", "Én megláttam előbb.", "Végre, társaság!",
                    "Ha beszélő kard van benne, visszazárod.", "Kopogni azért illett volna." },
};

void knack_say(SayWhen when)
{
    static char text[96];
    if (!(knack_mine & KNACK_BIT(KNACK_TALK)) || since < QUIET || (when != SAY_IDLE && !rng_chance(&craft_rng, 1, 3)))
        return;
    since = 0;
    snprintf(text, sizeof(text), "%s: %s", speaker, lines[when][rng_range(&craft_rng, 0, 5)]);
    panel_notice(text);
}

void knack_show(const Hero *h, bool mine, int turn)
{
    unsigned worn = parts_worn(h->equipment);
    if (worn & KNACK_BIT(KNACK_FUME) && turn % PUFF == 0 && h->fighter.hp)
    {
        // Ahonnan jön: a sapkából a feje fölött, másból derékmagasságban.
        bool hat = item_knacks(&h->equipment[SLOT_HEAD]) & KNACK_BIT(KNACK_FUME);
        effects_puff(h->x, h->y + (hat ? FX(1.5) : FX(0.7)), h->z);
    }
    if (!mine)
        return;
    since += since < BORED;
    for (int s = 0; s < SLOT_COUNT; s++)
        if (h->equipment[s].base_id && item_knacks(&h->equipment[s]) & KNACK_BIT(KNACK_TALK))
            speaker = ui_name(content_item(h->equipment[s].base_id)->name);
    if (h->fighter.hp && h->fighter.hp * 4 < h->fighter.stats.value[STAT_HP])
        knack_say(SAY_HURT);
    else if (since >= BORED)
        knack_say(SAY_IDLE);
}
