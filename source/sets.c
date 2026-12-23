#include "sets.h"

#include "net_party.h"

static const struct
{
    const char *name, *two, *four;
    uint8_t stat[2], value[2];
    uint16_t color;
} sets[SET_COUNT] = {
    [SET_PLATE] = { "Kidobó", "2 db: élet és páncél", "4 db: gurulás után pajzs véd",
                    { STAT_HP, STAT_ARMOR }, { 16, 4 }, 0x7e94 },
    [SET_MAIL] = { "Behajtó", "2 db: támadás és élet", "4 db: gurulás után nagyobb ütés",
                   { STAT_ATTACK, STAT_HP }, { 2, 10 }, 0x02bf },
    [SET_LEATHER] = { "Éjszakás", "2 db: kritikus és ügyesség", "4 db: a gurulás sebez és lassít",
                      { STAT_CRIT, STAT_AGI }, { 40, 3 }, 0x3b8a },
    [SET_CLOTH] = { "Füstpap", "2 db: értelem és füst", "4 db: a gurulás füstöt ad és gyógyít",
                    { STAT_INT, STAT_MANA }, { 4, 14 }, 0x7d79 },
};

int set_of(int id)
{
    return id >= ITEM_BOUNCER_HEAD && id <= ITEM_SMOKE_LEGS ? (id - ITEM_BOUNCER_HEAD) / 4 + SET_PLATE : SET_NONE;
}

int set_worn(const Item *worn, int set)
{
    int n = 0;
    for (int i = 0; set && i < SLOT_COUNT; i++)
        n += set_of(worn[i].base_id) == set;
    return n;
}

int set_full(const Item *worn)
{
    int set = set_of(worn[SLOT_BODY].base_id);
    return set_worn(worn, set) == 4 ? set : SET_NONE;
}

void sets_add(const Item *worn, Stats *stats)
{
    for (int set = SET_PLATE; set < SET_COUNT; set++)
    {
        int level = LEVEL_MAX;
        if (set_worn(worn, set) < 2)
            continue;
        for (int i = 0; i < SLOT_COUNT; i++) // A leggyengébb darabja számít
            if (set_of(worn[i].base_id) == set && worn[i].level < level)
                level = worn[i].level;
        for (int k = 0; k < 2; k++)
        {
            int stat = sets[set].stat[k], value = sets[set].value[k];
            stats->value[stat] += stat == STAT_CRIT ? value : scale_by_level(value, level);
        }
    }
}

const char *set_name(int set) { return sets[set].name; }
const char *set_text(int set, bool full) { return full ? sets[set].four : sets[set].two; }
uint16_t set_color(int set) { return sets[set].color; }

void set_rolled(NetParty *p, int i, int set)
{
    Fighter *hero = &p->heroes[i];
    const PlayerPacket *a = &p->view.players[i];
    if (!party_in_fight(p, i))
        return;
    switch (set)
    {
        case SET_PLATE:
            fighter_add_status(hero, STATUS_GUARD, 35, 150);
            break;
        case SET_MAIL:
            p->fury[i] = 180;
            break;
        case SET_LEATHER:
            party_blast(p, i, a->x, a->y, 40, 60, STATUS_SLOW, 45, 120);
            break;
        case SET_CLOTH:
            party_mana(p, i, 10);
            fighter_heal(hero, hero->stats.value[STAT_HP] / 25);
            break;
    }
}
