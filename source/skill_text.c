#include "skill_text.h"

#include <stdarg.h>
#include <stdio.h>

#include "elements.h"

static bool harms(const SkillDef *s) { return s->target <= TARGET_GROUND; }

const char *skill_sort(const SkillDef *s)
{
    return s->damage_pct ? "Elsüthető: támad" : s->heal_pct || s->status == STATUS_REGEN ? "Elsüthető: gyógyít"
           : harms(s) ? "Elsüthető: gyengít" : "Elsüthető: erősít";
}

const char *skill_how(const SkillDef *s)
{
    return harms(s) || s->heal_pct || s->status == STATUS_REGEN
               ? "Képesség: te sütöd el. Tedd ki egy gombra, és harcban nyomd meg."
               : "Képesség: te sütöd el, és egy ideig erősít. Tedd ki egy gombra.";
}

typedef struct { char *out; int size, used; } Page;

static void __attribute__((format(printf, 2, 3))) say(Page *p, const char *format, ...)
{
    if (p->used >= p->size - 1)
        return;
    va_list list;
    va_start(list, format);
    int n = vsnprintf(p->out + p->used, p->size - p->used, format, list);
    va_end(list);
    p->used += n < p->size - p->used ? n : p->size - p->used - 1;
}

static int steps(int units) { return units < 24 ? 1 : (units + 8) / 16; }

static void say_target(Page *p, const SkillDef *s)
{
    switch (s->target)
    {
        case TARGET_ENEMY:
            if (s->range <= 32)
                say(p, "Egy melletted álló ellenséget ér.");
            else
                say(p, "Egy ellenséget ér, legfeljebb %d lépésről.", steps(s->range));
            break;
        case TARGET_ENEMY_AREA:
            say(p, "A célpontot és a körülötte %d lépésen belül állókat éri.", steps(s->radius));
            break;
        case TARGET_AROUND: say(p, "Minden ellenséget elér, aki %d lépésen belül van hozzád.", steps(s->radius)); break;
        case TARGET_GROUND:
            say(p, "A helyét te jelölöd ki a térképen, ott %d lépésen belül mindenkit elér.", steps(s->radius));
            break;
        case TARGET_SELF: say(p, "Csak rád hat."); break;
        case TARGET_ALLY: say(p, "Egy társadra vagy magadra hat."); break;
        default: say(p, "Rád és minden közeli társadra hat."); break;
    }
}

static void say_status(Page *p, const SkillDef *s, int rank_pct)
{
    int time = s->status_time, value = s->status_value;
    if (s->status == STATUS_POISON || s->status == STATUS_REGEN)
        value = value * rank_pct / 100;
    else
        time = time * rank_pct / 100;
    char how_long[16];
    if (time % 10)
        snprintf(how_long, sizeof(how_long), "%d,%d mp", time / 10, time % 10);
    else
        snprintf(how_long, sizeof(how_long), "%d mp", time / 10);
    switch (s->status)
    {
        case STATUS_STUN: say(p, " Elkábítja: %s-ig se mozdulni, se ütni nem tud.", how_long); break;
        case STATUS_SLOW: say(p, " Lelassítja: %s-ig %d%%-kal lassabb.", how_long, value); break;
        case STATUS_POISON: say(p, " Megmérgezi: %s-ig másodpercenként a támadásod %d%%-át veszti.", how_long, value); break;
        case STATUS_REGEN: say(p, " Gyógyít: %s-ig másodpercenként a támadásod %d%%-át adja vissza életben.", how_long, value); break;
        case STATUS_ATTACK_UP: say(p, " %s-ig %d%%-kal nagyobb a támadás.", how_long, value); break;
        case STATUS_GUARD: say(p, " %s-ig %d%%-kal kisebb a kapott sebzés.", how_long, value); break;
        case STATUS_MARK: say(p, " Megjelöli: %s-ig mindenkitől %d%%-kal nagyobb sebzést kap.", how_long, value); break;
        default: break;
    }
}

void skill_lesson(const SkillDef *s, int rank, int max_mana, char *out, int size)
{
    static const char *const needs[STATUS_COUNT] = {
        [STATUS_STUN] = "kábult", [STATUS_SLOW] = "lassított", [STATUS_POISON] = "mérgezett", [STATUS_MARK] = "megjelölt",
    };
    Page p = { out, size, 0 };
    int rank_pct = 100 + 15 * ((rank < 1 ? 1 : rank) - 1);
    out[0] = 0;
    say_target(&p, s);
    if (s->damage_pct)
        say(&p, " Sebzése a sima ütésed %d%%-a.", s->damage_pct * rank_pct / 100);
    if (s->heal_pct)
        say(&p, " Azonnal gyógyít, a támadásod %d%%-ával.", s->heal_pct * rank_pct / 100);
    if (s->status)
        say_status(&p, s, rank_pct);
    if (s->combo && needs[s->combo])
        say(&p, " Ráépül: ha a célpont %s, %d%%-kal többet sebez, de ezzel a hatás elmúlik.", needs[s->combo], s->combo_pct);
    if (skill_element(s->id))
        say(&p, " Eleme a %s: más elemmel reagál.", element_name(skill_element(s->id)));
    say(&p, " Ára %d füst, utána %d mp-ig tölt.", s->mana_pct * max_mana / 100, s->cooldown / 10);
}

const char *talent_lesson(const Talent *t)
{
    static const char *const texts[TALENT_COUNT] = {
        [TALENT_ATTACK] = "Minden ütésed és képességed ennyivel erősebb.",
        [TALENT_LIFE] = "Több életed van, később esel el.",
        [TALENT_ARMOR] = "A páncél minden kapott ütésből lefarag egy keveset.",
        [TALENT_CRIT] = "A kritikus ütés sokkal nagyobbat sebez. Ennyivel gyakrabban lesz.",
        [TALENT_SMOKE] = "A képességek füstbe kerülnek. Nagyobb készletből többet süthetsz el.",
        [TALENT_SKILL] = "Csak ezt az egy képességet erősíti. Akkor hasznos, ha azt már megtanultad.",
        [TALENT_COOL] = "Csak ennek a képességnek rövidebb a várakozása két elsütés közt.",
        [TALENT_TIME] = "Csak ennek a képességnek tart tovább a hatása.",
        [TALENT_COST] = "Ugyanannyi füstből többször süthetsz el képességet.",
        [TALENT_HEALING] = "Minden gyógyító képességed ennyivel többet ad vissza.",
        [TALENT_SINGLE] = "Erős magányos ellenfél és főellenség ellen. Sima ütésre nem hat.",
        [TALENT_AREA] = "Falkák ellen jó: minden képességre hat, ami egyszerre többeket ér.",
        [TALENT_COMBO] = "Ráépülés: ha egy képesség kihasználja a célponton lévő hatást, például a kábulást.",
        [TALENT_VERSUS] = "Előbb tedd rá ezt a hatást valamelyik képességgel. Az is jó, ha egy társad tette rá.",
        [TALENT_EXECUTE] = "A harc második felében segít: gyorsabban végzel azzal, aki már sebesült.",
        [TALENT_BASIC] = "Az A gomb sima ütéseire hat, a képességekre nem.",
        [TALENT_HEAVY] = "Tartsd lenyomva az ütés gombot, majd engedd el: az a feltöltött ütés.",
        [TALENT_OPENER] = "Gurulj ki az ütés elől, és utána rögtön üss vissza.",
        [TALENT_THIRD] = "Csak üss tovább: minden harmadik sima ütéseddel magától jár.",
        [TALENT_CRIT_MANA] = "Minél több a kritikus ütésed, annál ritkábban fogysz ki a füstből.",
        [TALENT_CRIT_HEAL] = "Minél több a kritikus ütésed, annál többet gyógyulsz harc közben.",
        [TALENT_KILL_MANA] = "Sok gyenge ellenfélnél folyton visszatölti a füstödet.",
        [TALENT_KILL_HEAL] = "Két harc közt nem kell megállnod pihenni.",
        [TALENT_DODGE_SLOW] = "Szép kitérés: akkor gurulj, amikor az ellenfél ütése éppen elérne.",
        [TALENT_DODGE_HEAL] = "Szép kitérés: akkor gurulj, amikor az ellenfél ütése éppen elérne.",
        [TALENT_HEAVY_GUARD] = "A védelem ennyivel csökkenti a kapott sebzést. A feltöltött ütés: tartsd, majd engedd el.",
        [TALENT_LOW_GUARD] = "Amikor baj van, magától bekapcsol, és kevesebb sebzést kapsz.",
        [TALENT_AURA_ATTACK] = "Maradj a társaid közelében. Egyedül is hat, akkor csak rád.",
        [TALENT_AURA_GUARD] = "Ennyivel kevesebb sebzést kaptok. Egyedül is hat, akkor csak rád.",
        [TALENT_AURA_LIFE] = "Lassan, de folyamatosan gyógyít. Egyedül is hat, akkor csak rád.",
        [TALENT_AURA_SMOKE] = "Lassan, de folyamatosan tölti a füstöt. Egyedül is hat, akkor csak rád.",
        [TALENT_M_RUSH] = "Több ellenfélnél egymás után sütheted el a képességeidet.",
        [TALENT_M_UNDYING] = "Egyszer megment az eleséstől, aztán ki kell várnod.",
        [TALENT_M_CHEER] = "Az erősítő képességeid így gyógyítanak is mindenkit, akire hatnak.",
        [TALENT_M_BOUNCE] = "Csoport ellen jó: egy ütés két ellenfelet ér.",
        [TALENT_M_PREY] = "Előbb lassítsd le valamelyik képességeddel, utána üsd.",
        [TALENT_M_KEEP] = "Egy kábulásra vagy jelölésre így többször is ráépíthetsz.",
        [TALENT_M_BLAZE] = "Mérgezz meg egy egész falkát: az első halála elindítja a többit.",
        [TALENT_M_FREEZE] = "Előbb lassítsd le, a következő képességed megállítja.",
        [TALENT_M_GIFT] = "Az ajándékra tartogasd a legdrágább képességedet.",
        [TALENT_M_THUNDER] = "Csak üss tovább, a villám magától jön, és mindenkit elér melletted.",
        [TALENT_M_SPILL] = "Egy társ gyógyításával a mellette állókat is gyógyítod.",
        [TALENT_M_ECHO] = "Nem kell semmit tenned: a második ütés magától jön.",
        [TALENT_M_SIP] = "Előbb mérgezd meg, utána üsd: minden ütés visszaad az életedből.",
        [TALENT_M_VANISH] = "Akkor gurulj, amikor az ütés éppen elérne, aztán üss, amíg tart.",
        [TALENT_M_RAGE] = "Sebesülten vagy a legerősebb. Kockázatos, de megéri.",
        [TALENT_M_SIGN] = "Tartsd lenyomva az ütést, majd engedd el. A jelölés a társaid ütéseire is hat.",
        [TALENT_M_THORNS] = "Állj a közepükre: aki téged üt, azzal a többi is fizet.",
        [TALENT_M_QUAKE] = "Tartsd lenyomva az ütést, majd engedd el, amikor többen állnak körülötted.",
    };
    return texts[t->effect] ? texts[t->effect] : "";
}
