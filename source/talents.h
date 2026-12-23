// A képességfa passzív helyei: mit adnak, és hogyan hatnak a harcban. A tartalom
// a content/talents.def-ben van, a pontok szabályai a skills.c-ben.
//
// A gazda számol velük: a net_party.c a harc megfelelő pontjain hívja a
// talents_ függvényeket. A sebző hatások a kapott blast függvénnyel ütnek
// (party_blast), és azok már nem indítanak újabb hatást.

#ifndef TALENTS_H
#define TALENTS_H

#include "combat.h"
#include "content.h"
#include "net.h"
#include "skills.h"
#include "stats.h"

typedef enum
{
    TALENT_ATTACK, TALENT_LIFE, TALENT_ARMOR, TALENT_CRIT, TALENT_SMOKE,
    TALENT_SKILL, TALENT_COOL, TALENT_TIME, TALENT_COST, TALENT_HEALING,
    TALENT_SINGLE, TALENT_AREA, TALENT_COMBO, TALENT_VERSUS, TALENT_EXECUTE,
    TALENT_BASIC, TALENT_HEAVY, TALENT_OPENER, TALENT_THIRD,
    TALENT_CRIT_MANA, TALENT_CRIT_HEAL, TALENT_KILL_MANA, TALENT_KILL_HEAL,
    TALENT_DODGE_SLOW, TALENT_DODGE_HEAL, TALENT_HEAVY_GUARD, TALENT_LOW_GUARD,
    TALENT_AURA_ATTACK, TALENT_AURA_GUARD, TALENT_AURA_LIFE, TALENT_AURA_SMOKE,
    // Mesterfokok: ágonként egy, az utolsó pont.
    TALENT_M_RUSH, TALENT_M_UNDYING, TALENT_M_CHEER, TALENT_M_BOUNCE, TALENT_M_PREY, TALENT_M_KEEP,
    TALENT_M_BLAZE, TALENT_M_FREEZE, TALENT_M_GIFT, TALENT_M_THUNDER, TALENT_M_SPILL, TALENT_M_ECHO,
    TALENT_M_SIP, TALENT_M_VANISH, TALENT_M_RAGE, TALENT_M_SIGN, TALENT_M_THORNS, TALENT_M_QUAKE,
    TALENT_COUNT
} TalentId;

typedef struct
{
    uint8_t class_id, branch, spot;
    const char *name;
    uint8_t effect, value, arg;
} Talent;

extern const Talent content_talents[];
extern const int content_talent_count;

const Talent *talent_at(int class_id, int node); // NULL, ha ott képesség van
// A hatás leírása az adott rangon. A skill az a képesség, amire hat, vagy NULL.
const SkillDef *talent_skill(const Talent *talent);
void talent_text(const Talent *talent, int rank, const char *skill, char *out, int size);
// A megtanult helyek összege. branch, arg: -1 bármelyik.
int talent_sum(const SkillBook *book, int class_id, int branch, TalentId effect, int arg);
void talents_stats(const SkillBook *book, int class_id, Stats *stats);

typedef struct
{
    int16_t hp;                    // Az előző képkockán, ebből látszik a találat
    uint16_t undying, low, freeze, quake, thorns, sip; // Újratöltődés, képkocka
    uint8_t opener, vanish, evade, casts;
    uint8_t echo, echo_mob, echo_radius;
    uint16_t echo_power;
    int crit;                      // Az eredeti esély, amíg egy ütés tart
    bool slowed, poisoned;         // Az éppen megütött ellenfél
} TalentState;

#define TALENT_MOBS 32 // Legalább MOB_COUNT

typedef struct
{
    TalentState hero[NET_MAX_PLAYERS];
    uint8_t by[TALENT_MOBS]; // Ki ütötte meg utoljára + 1
} TalentHost;

struct NetParty;
typedef void (*TalentBlast)(struct NetParty *party, int i, int x, int y, int radius, int power,
                            StatusId status, int value, int frames);

void talents_reset(struct NetParty *party, int i);
// Egy ütés előtt: a sebzés %-a. Utána mindig kell a talents_after.
int talents_before(struct NetParty *party, int i, int mob, const SkillDef *skill, int power);
void talents_after(struct NetParty *party, int i, int mob, const SkillDef *skill, int power, bool third,
                   bool crit, TalentBlast blast);
void talents_shape(const struct NetParty *party, int i, SkillDef *skill); // Erősebb, hosszabb képesség
void talents_cast(struct NetParty *party, int i, int slot, const SkillDef *skill); // Sikeres skill_start után
bool talents_keep(const struct NetParty *party, int i); // A ráépülés nem használja el a hatást
void talents_dodge(struct NetParty *party, int i);
void talents_kill(struct NetParty *party, int mob, TalentBlast blast);
void talents_tick(struct NetParty *party, TalentBlast blast);

#endif
