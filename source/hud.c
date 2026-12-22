#include "hud.h"

#include <nds.h>
#include <stdio.h>

#include "net_party.h"

static const char *slot_names[NET_MAX_PLAYERS] = { "narancs", "kek", "zold" };

static void draw_player(int slot, uint32_t player_mask)
{
    printf("%d %-8s", slot + 1, slot_names[slot]);

    if (!(player_mask & BIT(slot)))
        printf("-\n");
    else if (slot == net_local_slot())
        printf("te\n");
    else if (net_state() == NET_CONNECTED && slot != 0)
        printf("itt van\n"); // Az adatai a gazdán át jönnek
    else
    {
        const NetStats *stats = net_stats();
        printf("%3d/mp  max %d ms\n", stats->rate[slot],
               stats->max_gap[slot] * 1000 / 60);
    }
}

// A beépített konzolbetűtípus csak ASCII, ezért itt nincs ékezet.
void hud_draw(uint32_t player_mask)
{
    const NetStats *stats = net_stats();

    consoleClear();
    printf("KOBOLDLAND\n");
    printf("%s mod\n\n", isDSiMode() ? "DSi" : "DS");

    switch (net_state())
    {
        case NET_HOSTING:
            printf("Te vagy a gazda\n");
            break;
        case NET_CONNECTED:
            printf("Csatlakozva\n");
            break;
        case NET_LOST:
            printf("MEGSZAKADT A KAPCSOLAT\n");
            printf("Egyedul folytatod.\n");
            break;
        default:
            printf("Egyedul jatszol\n");
            break;
    }

    if (net_state() != NET_OFF)
    {
        printf("Ido: %d:%02d\n", stats->seconds / 60, stats->seconds % 60);
        if (net_state() == NET_HOSTING)
            printf("Kiesesek: %d\n", stats->drops);
        printf("\n");
        for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
            draw_player(slot, player_mask);
    }

    const HostPacket *v = net_party();
    int slot = net_local_slot();
    const NetReward *r = &v->rewards[slot];
    const ClassDef *c = content_class(r->progress.class_id);
    const ItemDef *w = content_item(v->players[slot].weapon);
    const RarityDef *rar = content_rarity(r->rarity);
    if (!c || !w || !rar) return;
    printf("%s Lv%d XP %lu\n", c->name,r->progress.level,(unsigned long)r->progress.xp);
    printf("%s %s  %d/3\n",rar->name,w->name,r->charge);
    printf("HP %d  MP %d  Zona %d\n",r->hp,r->mana,v->zone);
    printf("Kuldetes %d/3 Loot %d #%d\n",r->kills,r->drops,r->last_drop.base_id);
    for (int i=0;i<4;i++)
    {
        const SkillDef *s = arena_skill(c->id,i);
        if (s) printf("%c %-16s %2ds\n","XYLR"[i],s->name,r->cooldown[i]);
    }
    printf("A utes B kiteres START menu\n");
    printf("SELECT + X zona / Y pet\n");
}
