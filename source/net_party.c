#include "net_party.h"
#include "regions.h"
#include "world.h"
#include <string.h>

#ifndef TOUGH_PCT
#define TOUGH_PCT      400 // A content életéhez képest
#define MOB_ATTACK_PCT 180
#endif
#define PERFECT_POWER  330

bool party_newer(uint16_t next, uint16_t old)
{
    uint16_t delta = next - old;
    return delta && delta < 32768;
}

int party_smooth(int current, int target)
{
    int delta = target - current;
    if (delta > 32 || delta < -32)
        return target;
    return current + (delta + (delta > 0 ? 1 : -1)) / 2;
}

int arena_weapon(int class_id, int index)
{
    const ClassDef *c = content_class(class_id);
    if (!c)
        return 0;
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if (item->slot == SLOT_WEAPON && item->min_level <= 10 &&
            class_can_use(c, item) && index-- == 0)
            return item->id;
    }
    return 0;
}

static void equip(NetParty *p, int i, bool reset)
{
    Progress *progress = &p->view.rewards[i].progress;
    Stats gear = {0}, stats;
    for(int k=0;k<STAT_COUNT;k++)
        gear.value[k]=p->view.players[i].gear[k];
    item_add_stats(&p->weapons[i], &gear);
    stats_for_player(progress, &gear, &stats);
    if (!reset)
    {
        fighter_set_stats(&p->heroes[i], &stats, progress->level);
        return;
    }
    fighter_init(&p->heroes[i], &stats, progress->level);
    memset(p->bars[i].cooldown, 0, sizeof(p->bars[i].cooldown));
    memset(p->shots[i], 0, sizeof(p->shots[i]));
    p->cooldown[i] = p->down[i] = p->dodge[i] = 0;
}

void party_add_mob(NetParty *p, int slot, int kind, int level, int x, int y)
{
    const MobDef *def = content_mob(kind);
    Stats stats;
    int count = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
        count += p->view.players[i].id != 0;
    if (level < def->min_level) level = def->min_level;
    if (level > def->max_level) level = def->max_level;
    stats_for_mob(def, level, &stats);
    // Hogy legyen idő jelezni, kitérni és egymásra építeni.
    bool giant = kind == MOB_LAVA_GIANT || kind == MOB_WARDEN_ICE;
    int tough = kind >= MOB_MOTHER ? TOUGH_PCT * 3/4 : giant ? TOUGH_PCT / 2 : TOUGH_PCT;
    stats.value[STAT_HP] = stats.value[STAT_HP] * tough / 100;
    stats.value[STAT_ATTACK] = stats.value[STAT_ATTACK] * (kind >= MOB_MOTHER ? 130 : MOB_ATTACK_PCT) / 100;
    if (count > 1)
        stats.value[STAT_HP] += stats.value[STAT_HP] * (count - 1) / 2;
    party_remove_mob(p, slot);
    fighter_init(&p->enemy[slot], &stats, level);
    int32_t mx = x*256, mz = y*256;
    world_push_out(&mx, &mz, FX(0.25));
    ArenaMob *m = &p->view.mobs[slot];
    *m = (ArenaMob){.hp=stats.value[STAT_HP], .max_hp=stats.value[STAT_HP],
                    .x=mx>>8, .y=mz>>8, .kind=kind, .level=level};
    p->minds[slot] = (MobBrain){.home_x=m->x, .home_y=m->y, .goal_x=m->x, .goal_y=m->y};
    p->swing[slot] = 45;
}

void party_remove_mob(NetParty *p, int slot)
{
    p->view.mobs[slot] = (ArenaMob){0};
    p->enemy[slot] = (Fighter){0};
    p->minds[slot] = (MobBrain){0};
    p->combo[slot] = p->swing[slot] = p->target[slot] = 0;
    memset(p->owner[slot], 0, sizeof(p->owner[slot]));
    // A régi célpontra kilőtt lövedék ne az újat találja el.
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        for (int k = 0; k < SHOTS; k++)
            if (p->shots[i][k].target == slot)
                p->shots[i][k].frames = 0;
}

// Kazamatában három hullám, a harmadik a főellenség.
static void spawn_wave(NetParty *p, int guide)
{
    static const int guards[][3]={
        {MOB_SPORE,MOB_REEF_CRAB,MOB_SPORE},
        {MOB_REEF_CRAB,MOB_LAVA_GIANT,MOB_EMBER},
        {MOB_LYNX,MOB_WARDEN_ICE,MOB_EMBER},
        {MOB_REEF_CRAB,MOB_REEF_CRAB,MOB_SPORE},
        {MOB_EMBER,MOB_LAVA_GIANT,MOB_EMBER},
        {MOB_LYNX,MOB_WARDEN_ICE,MOB_LYNX}
    };
    HostPacket *v = &p->view;
    int depth = dungeon(p->area), level = v->rewards[guide].progress.level;
    int center = room_center(v->players[guide].x/16)*16;
    for (int m = 0; m < WAVE_COUNT; ++m)
        party_remove_mob(p, m);
    for (int m = 0; m < (v->wave==2 ? 1 : WAVE_COUNT); ++m)
    {
        int kind = v->wave==0 ? resident(p->area,m) : v->wave==1 ? guards[depth-1][m]
                   : MOB_MOTHER+depth-1;
        party_add_mob(p, m, kind, level+2*(depth-1)+v->wave,
                      center+28*(v->wave==2?0:m-1), 146*16);
    }
    v->respawn = 0;
}

void party_init(NetParty *p, uint32_t seed)
{
    memset(p, 0, sizeof(*p));
    rng_init(&p->rng, seed);
    p->view.zone = 1;
    p->area = -1;
    camps_reset(p);
}

void party_mana(NetParty *p, int i, int pct)
{
    Fighter *hero = &p->heroes[i];
    int max = hero->stats.value[STAT_MANA];
    hero->mana += max * pct / 100;
    if (hero->mana > max) hero->mana = max;
}

void party_event(NetParty *p, int i, int event)
{
    p->view.rewards[i].event = event;
    ++p->view.rewards[i].events;
}

static bool active(const HostPacket *v, int i)
{
    return v->players[i].id && v->players[i].zone == v->zone;
}

static int dist(int x,int y,int a,int b);

static void reward_party(NetParty *p, int j)
{
    int kind = p->view.mobs[j].kind, level = p->view.mobs[j].level;
    const MobDef *mob = content_mob(kind);
    int x = p->view.mobs[j].x, z = p->view.mobs[j].y;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        if (!active(&p->view, i) || dist(p->view.players[i].x,p->view.players[i].y,x,z)>400*400)
            continue;
        NetReward *r = &p->view.rewards[i];
        Item item;
        bool relic=kind>=MOB_MOTHER;
        // Az első három ékszert ad, a romvárak urai a kaszt saját fegyverét.
        if(relic) item_make(&p->rng,kind<=MOB_CANTOR?ITEM_ROOT+kind-MOB_MOTHER:
                            ITEM_SPEAR+r->progress.class_id-CLASS_WARRIOR,
                            kind<=MOB_CANTOR?RARITY_HEROIC:mob->min_rarity,level,&item);
        if (relic || loot_roll(&p->rng, mob, level, r->progress.class_id, &item))
        {
            r->last_drop = item;
            ++r->drops;
            if (item.base_id == p->weapons[i].base_id && item.rarity > r->rarity)
            {
                p->weapons[i] = item;
                r->rarity = item.rarity;
                equip(p,i,false);
            }
        }
        // A Bányarém után a kovács egy fokozattal fejleszti a fegyvert.
        if (kind == MOB_MINE_BRUTE && r->rarity < RARITY_LEGENDARY)
        {
            ++r->rarity;
            item_make(&p->rng, p->view.players[i].weapon, r->rarity, 10, &p->weapons[i]);
            equip(p,i,false);
        }
        if (progress_add_xp(&r->progress, xp_for_kill(mob, level, r->progress.level)))
            equip(p, i, false);
        journal_update(&r->journal,0,0,kind);
        if (r->kills < 3)
            ++r->kills;
    }
}

static int dist(int x, int y, int a, int b)
{
    return (x-a)*(x-a) + (y-b)*(y-b);
}

static int reach(int weapon)
{
    if (weapon == ITEM_SPEAR) return 44;
    if (weapon == ITEM_CHAKRAM) return 72;
    switch (weapon_family(weapon))
    {
        case ITEM_BOW: return 128;
        case ITEM_STAFF: case ITEM_WAND: return 104;
        default: return 26;
    }
}

// A harmadik találat nyomot hagy a földön. A hatás a gazda óráján fut.
static void echo_tick(NetParty *p, int i)
{
    NetReward *r = &p->view.rewards[i];
    if (r->pulse) --r->pulse;
    // A legendás fegyver ugyanott még egyszer felrobbantja a nyomot.
    bool repeat = r->rarity == RARITY_LEGENDARY && r->pulse == 1;
    if (!repeat && (!r->echo || --r->echo)) return;
    int weapon = p->view.players[i].weapon;
    int radius = 42 + 7*r->rarity;
    r->pulse = repeat ? 0 : 10;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        Fighter *f = &p->enemy[j];
        ArenaMob *m = &p->view.mobs[j];
        if (!fighter_alive(f)) continue;
        int d = dist(r->mark_x,r->mark_y,m->x,m->y);
        if (weapon_family(weapon) == ITEM_BOW)
        {
            if (d > 128*128) continue;
        }
        else if (d > radius*radius) continue;
        int power = 35 + 20*r->rarity;
        if (repeat) power /= 2;
        switch (weapon_family(weapon))
        {
            case ITEM_STAFF:
                if (j == BOSS) break; // Túl nehéz
                m->x = (m->x+r->mark_x)/2;
                m->y = (m->y+r->mark_y)/2;
                break;
            case ITEM_MACE:
                fighter_add_status(f, STATUS_STUN, 0, 20+5*r->rarity);
                break;
            case ITEM_DAGGER:
                if (f->statuses[STATUS_POISON].frames_left) power *= 2;
                break;
            case ITEM_AXE:
                power += (f->hp < m->max_hp/2) ? 75 : 15;
                break;
            case ITEM_WAND:
                fighter_add_status(f, STATUS_SLOW, 50, 90);
                break;
            case ITEM_SWORD:
                if (f->statuses[STATUS_STUN].frames_left) power *= 2;
                break;
        }
        fighter_hit(&p->rng,&p->heroes[i],f,power);
        if (j == BOSS) boss_struck(p,i,false);
        else camps_alert(p,j,i);
    }
}

static void restore_mana(Fighter *hero,int amount)
{
    hero->mana+=amount;
    if(hero->mana>hero->stats.value[STAT_MANA]) hero->mana=hero->stats.value[STAT_MANA];
}

// A közeli társak életének pct százalékát adja vissza.
static void heal_party(NetParty *p,int i,int pct)
{
    const PlayerPacket *a=&p->view.players[i];
    for(int k=0;k<NET_MAX_PLAYERS;k++)
    {
        const PlayerPacket *b=&p->view.players[k];
        if(active(&p->view,k) && fighter_alive(&p->heroes[k]) && dist(a->x,a->y,b->x,b->y)<=96*96)
            fighter_heal(&p->heroes[k],p->heroes[k].stats.value[STAT_HP]*pct/100);
    }
}

// --- Támadások ---------------------------------------------------------------

bool mob_has(const ArenaMob *mob, StatusId status)
{
    switch (status)
    {
        case STATUS_STUN:   return mob->state & MOB_OPEN;
        case STATUS_SLOW:   return mob->state & MOB_SLOWED;
        case STATUS_POISON: return mob->state & MOB_POISONED;
        case STATUS_MARK:   return mob->state & MOB_MARKED;
        default:            return false;
    }
}

static void lay_status(NetParty *p, int i, int j, StatusId status, int frames)
{
    if (status == STATUS_NONE)
        return;
    p->owner[j][status] = i;
    // A kábítás rövid, de utána még egy ideig rá lehet épülni. A
    // főellenségnél is, aki nem kábul el.
    if (status == STATUS_STUN)
        p->combo[j] = frames + 120 > 250 ? 250 : frames + 120;
}

// Ha a képesség rá tud épülni a célponton lévő hatásra, elhasználja.
static int use_combo(NetParty *p, int i, int j, const SkillDef *s, int power)
{
    Fighter *enemy = &p->enemy[j];
    if (s->combo == STATUS_NONE
        || !(s->combo == STATUS_STUN ? p->combo[j] : enemy->statuses[s->combo].frames_left))
        return power;
    int friend = p->owner[j][s->combo];
    power = power * (100 + s->combo_pct) / 100;
    if (s->combo == STATUS_STUN)
        p->combo[j] = 0;
    else
        enemy->statuses[s->combo] = (StatusEffect){0};
    if (friend != i && friend < NET_MAX_PLAYERS && p->view.players[friend].id)
    {
        // Csapatkombó: még nagyobbat szól, és mindkettőjüknek füstöt ad.
        power = power * 13 / 10;
        party_mana(p, i, 10);
        party_mana(p, friend, 10);
        party_event(p, friend, EVENT_TEAM);
        party_event(p, i, EVENT_TEAM);
    }
    else
    {
        party_mana(p, i, 5);
        party_event(p, i, EVENT_COMBO);
    }
    return power;
}

static void hit_mob(NetParty *p, int i, int j, const SkillDef *s, int power)
{
    HostPacket *v = &p->view;
    Fighter *hero = &p->heroes[i], *enemy = &p->enemy[j];
    ArenaMob *m = &v->mobs[j];
    int weapon = v->players[i].weapon;
    bool stuns = s && s->status == STATUS_STUN, mighty = power >= PERFECT_POWER;
    bool third = !v->rewards[i].charge; // Minden harmadik ütés
    Hit hit;
    if (s)
    {
        SkillDef cast = *s;
        cast.damage_pct = use_combo(p, i, j, s, s->damage_pct);
        int rank = skill_rank(&p->books[i], s);
        hit = skill_apply(&p->rng, &cast, rank ? rank : 1, hero, enemy).hit;
        lay_status(p, i, j, s->status, s->status_time * 6);
    }
    else
    {
        if (weapon == ITEM_RUNE_AXE && enemy->hp < m->max_hp/2) power = power * 145 / 100;
        if (weapon == ITEM_SPEAR && dist(v->players[i].x,v->players[i].y,m->x,m->y) > 26*26) power = power * 155 / 100;
        if (weapon == ITEM_CROSSBOW && third) power *= 2;
        hit = fighter_hit(&p->rng, hero, enemy, power);
        switch (weapon) {
            case ITEM_RUNE_SWORD: fighter_add_status(enemy,STATUS_SLOW,40,75); lay_status(p,i,j,STATUS_SLOW,75); break;
            case ITEM_RUNE_BOW: fighter_add_status(enemy,STATUS_POISON,6,150); lay_status(p,i,j,STATUS_POISON,150); break;
            case ITEM_RUNE_DAGGER: fighter_heal(hero,3); break;
            case ITEM_RUNE_STAFF: restore_mana(hero,4); break;
            case ITEM_RUNE_MACE: if(third) { fighter_add_status(enemy,STATUS_STUN,0,12); lay_status(p,i,j,STATUS_STUN,12); } break;
            case ITEM_ORB: if(third) restore_mana(hero,14); break;
            case ITEM_TOTEM: if(third) heal_party(p,i,5); break;
            case ITEM_CHAKRAM: fighter_add_status(enemy,STATUS_POISON,8,180); lay_status(p,i,j,STATUS_POISON,180); break;
            case ITEM_HAMMER: fighter_add_status(hero,STATUS_GUARD,20,75); break;
        }
    }
    m->state = hit.crit ? m->state | MOB_CRIT : m->state & ~MOB_CRIT;
    if (j == BOSS)
    {
        boss_struck(p, i, s != NULL);
        return;
    }
    camps_alert(p, j, i);
    // Kábítás vagy jól időzített nagy ütés megszakítja a támadását.
    if (m->warning && fighter_alive(enemy) && (stuns || mighty))
    {
        m->warning = 0;
        p->swing[j] = 80;
        fighter_add_status(enemy, STATUS_STUN, 0, 30);
        party_mana(p, i, 10);
        party_event(p, i, EVENT_BREAK);
    }
}

// Becsapódott: a célpontot és a körülötte lévőket találja el.
static void land(NetParty *p, int i, const Shot *shot)
{
    HostPacket *v = &p->view;
    const SkillDef *s = shot->skill ? content_skill(shot->skill) : NULL;
    int x = shot->x, y = shot->y;
    if (shot->target < MOB_COUNT)
    {
        x = v->mobs[shot->target].x;
        y = v->mobs[shot->target].y;
    }
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        ArenaMob *m = &v->mobs[j];
        if (!fighter_alive(&p->enemy[j]) || (j != shot->target
            && (!shot->splash || dist(x,y,m->x,m->y) > shot->splash*shot->splash)))
            continue;
        if (s && j != BOSS && (s->id == SKILL_VORTEX || s->id == SKILL_ANCHOR))
        {
            // Összehúzza őket, de nem egymásba.
            m->x = x + (m->x - x) / 4;
            m->y = y + (m->y - y) / 4;
        }
        hit_mob(p, i, j, s, j == shot->target || s ? shot->power : shot->power / 2);
    }
}

static void shoot(NetParty *p, int i, Shot shot, int fly)
{
    if (!fly)
    {
        land(p, i, &shot);
        return;
    }
    int k = 0;
    while (k < SHOTS-1 && p->shots[i][k].frames) ++k;
    if (p->shots[i][k].frames) land(p, i, &p->shots[i][k]);
    shot.frames = fly;
    p->shots[i][k] = shot;
}

static void shots_tick(NetParty *p, int i)
{
    for (int k = 0; k < SHOTS; k++)
    {
        Shot *shot = &p->shots[i][k];
        if (shot->frames && --shot->frames == 0)
        {
            Shot landed = *shot;
            land(p, i, &landed);
        }
    }
}

static void announce(NetParty *p, int i, int cast, int fly, int target, int x, int y)
{
    NetReward *r = &p->view.rewards[i];
    r->cast = cast;
    r->fly = fly;
    r->aim = target < MOB_COUNT ? target + 1 : 0;
    r->cast_x = x;
    r->cast_y = y;
    ++r->casts;
    r->flash = 8;
}

// A befogott célpont, ha elérhető. Befogott, de távoli ellenfélnél nem
// választ helyette mást. Befogás nélkül a legközelebbi.
static int find_target(const NetParty *p, int i, int range)
{
    const HostPacket *v = &p->view;
    const PlayerPacket *a = &v->players[i];
    int target = -1, best = range*range + 1;
    if (a->lock && a->lock <= MOB_COUNT && fighter_alive(&p->enemy[a->lock-1]))
    {
        const ArenaMob *m = &v->mobs[a->lock-1];
        return dist(a->x,a->y,m->x,m->y) < best ? a->lock-1 : -1;
    }
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        int d = dist(a->x,a->y,v->mobs[j].x,v->mobs[j].y);
        if (fighter_alive(&p->enemy[j]) && d < best)
        {
            target = j;
            best = d;
        }
    }
    return target;
}

static int root(int v)
{
    int r = 0;
    while ((r+1)*(r+1) <= v) ++r;
    return r;
}

static void charge_up(NetParty *p, int i, int x, int y)
{
    NetReward *r = &p->view.rewards[i];
    int weapon = p->view.players[i].weapon;
    if (++r->charge < (weapon==ITEM_RUNE_WAND?2:3)) return;
    r->charge = 0;
    r->mark_x = x;
    r->mark_y = y;
    r->echo = weapon_family(weapon) == ITEM_MACE ? 26 : 12;
}

static void strike(NetParty *p, int i, int action)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    bool heavy = action != BASIC;
    if (p->cooldown[i] || (heavy && p->since[i] < HOLD_FRAMES-6))
        return;
    int range = reach(a->weapon);
    int target = find_target(p, i, heavy ? range + 6 : range);
    if (target < 0)
        return;
    int x = v->mobs[target].x, y = v->mobs[target].y;
    int fly = range > 50 ? root(dist(a->x,a->y,x,y)) / 9 : 0;
    p->since[i] = 0;
    p->cooldown[i] = heavy ? 26 : 22;
    charge_up(p, i, x, y);
    announce(p, i, action==PERFECT ? CAST_PERFECT : heavy ? CAST_HEAVY : CAST_LIGHT, fly, target, x, y);
    party_mana(p, i, action==PERFECT ? 10 : heavy ? 5 : 1);
    shoot(p, i, (Shot){.target=target, .splash=heavy?26:0, .x=x, .y=y,
        .power=action==PERFECT ? PERFECT_POWER : heavy ? 220 : 80}, fly);
}

static void bless(NetParty *p, int i, int slot, const SkillDef *s)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    Fighter *hero = &p->heroes[i];
    int ally = i;
    if (s->target == TARGET_ALLY)
        for (int j = 0; j < NET_MAX_PLAYERS; ++j)
        {
            PlayerPacket *b = &v->players[j];
            if (active(v, j) && fighter_alive(&p->heroes[j]) &&
                dist(a->x,a->y,b->x,b->y) <= s->range*s->range &&
                p->heroes[j].hp * p->heroes[ally].stats.value[STAT_HP] <
                p->heroes[ally].hp * p->heroes[j].stats.value[STAT_HP])
                ally = j;
        }
    if (skill_start(&p->bars[i], slot, hero) != SKILL_OK)
        return;
    announce(p, i, s->id, 0, 255, v->players[ally].x, v->players[ally].y);
    for (int j = 0; j < NET_MAX_PLAYERS; ++j)
    {
        PlayerPacket *b = &v->players[j];
        if (active(v,j) && (s->target == TARGET_PARTY ?
            dist(a->x,a->y,b->x,b->y) <= s->radius*s->radius : j == ally))
            skill_apply(&p->rng, s, skill_rank(&p->books[i], s), hero, &p->heroes[j]);
    }
    p->since[i] = 0;
    p->cooldown[i] = 12;
}

static void cast(NetParty *p, int i, int slot)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    const SkillDef *s = content_skill(p->bars[i].id[slot]);
    if (!s)
        return;
    if (s->target >= TARGET_SELF)
    {
        bless(p, i, slot, s);
        return;
    }
    int target = 255, x = a->x, y = a->y, fly = 0;
    if (s->target == TARGET_GROUND)
    {
        // A hatótávon túli helyet visszahúzza a szélére.
        int d = root(dist(a->x,a->y,a->aim_x,a->aim_y));
        x = a->aim_x;
        y = a->aim_y;
        if (d > s->range)
        {
            x = a->x + (x - a->x) * s->range / d;
            y = a->y + (y - a->y) * s->range / d;
        }
        fly = 34;
    }
    else if (s->target == TARGET_AROUND)
    {
        bool near = false;
        for (int j = 0; j < MOB_COUNT; j++)
            near |= fighter_alive(&p->enemy[j])
                    && dist(x,y,v->mobs[j].x,v->mobs[j].y) <= s->radius*s->radius;
        if (!near)
            return;
    }
    else
    {
        target = find_target(p, i, s->range);
        if (target < 0)
            return;
        x = v->mobs[target].x;
        y = v->mobs[target].y;
        int d = root(dist(a->x,a->y,x,y));
        // A villám azonnal csap, a mozgással járók megérkezéskor ütnek.
        if (s->id == SKILL_CHARGE || s->id == SKILL_SHADOWSTEP) fly = 1 + d / 12;
        else if (s->id != SKILL_LIGHTNING && s->id != SKILL_CHAIN_BOLT && s->range > 40) fly = d / 8;
    }
    if (skill_start(&p->bars[i], slot, &p->heroes[i]) != SKILL_OK)
        return;
    p->since[i] = 0;
    p->cooldown[i] = 12;
    charge_up(p, i, x, y);
    announce(p, i, s->id, fly, target, x, y);
    shoot(p, i, (Shot){.skill=s->id, .target=target, .splash=s->radius, .power=s->damage_pct,
                       .x=x, .y=y}, fly);
}

// Képességfa: csak harcon kívül.
static void study(NetParty *p, int i, int action)
{
    NetReward *r = &p->view.rewards[i];
    SkillBook *book = &p->books[i];
    SkillBar *bar = &p->bars[i];
    if (party_in_fight(p, i))
        return;
    if (action == RESPEC)
    {
        *book = (SkillBook){{0}};
        memset(bar->id, 0, sizeof(bar->id));
    }
    else if (action < EQUIP)
    {
        int node = action - LEARN;
        if (!skill_learn(book, &r->progress, node) || book->rank[node] > 1)
            return;
        // Az új képesség az első üres gombra kerül.
        for (int k = 0; k < SKILL_SLOTS; k++)
            if (!bar->id[k])
            {
                skillbar_equip(bar, book, r->progress.class_id, k,
                               skill_at(r->progress.class_id, node)->id);
                break;
            }
    }
    else
    {
        const SkillDef *s = skill_at(r->progress.class_id, (action-EQUIP) % SKILL_NODES);
        if (s) skillbar_equip(bar, book, r->progress.class_id, (action-EQUIP) / SKILL_NODES, s->id);
    }
}

static void act(NetParty *p, int i)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    Fighter *hero = &p->heroes[i];
    NetReward *r = &v->rewards[i];
    if (a->action >= RESPEC)
    {
        if (a->action < ACTION_END) study(p, i, a->action);
        return;
    }
    if(a->action>=CLAIM)
    {
        int xp=journal_claim(&r->journal,a->action-CLAIM);
        if(xp && progress_add_xp(&r->progress,xp)) equip(p,i,false);
        return;
    }
    if(a->action==DRINK)
    {
        if(fighter_alive(hero) && r->potions && !r->potion_wait
           && fighter_heal(hero,hero->stats.value[STAT_HP]*2/5))
        {
            --r->potions;
            r->potion_wait=a->ring==ITEM_ROOT?360:600;
        }
        return;
    }
    if (!fighter_can_act(hero))
        return;
    if (a->action == EVADE)
    {
        if (!p->dodge[i])
        {
            r->evade = a->amulet==ITEM_COAL?24:16;
            if(a->ring==ITEM_STAR) restore_mana(hero,8);
            p->dodge[i] = 65;
        }
    }
    else if (a->action >= X_SKILL && a->action <= R_SKILL)
        cast(p, i, a->action - X_SKILL);
    else
        strike(p, i, a->action);
}

static void show_state(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    const StatusEffect *st = p->enemy[j].statuses;
    m->state &= ~(MOB_SLOWED | MOB_POISONED | MOB_MARKED | MOB_STUNNED | MOB_OPEN);
    if (st[STATUS_SLOW].frames_left) m->state |= MOB_SLOWED;
    if (st[STATUS_POISON].frames_left) m->state |= MOB_POISONED;
    if (st[STATUS_MARK].frames_left) m->state |= MOB_MARKED;
    if (st[STATUS_STUN].frames_left) m->state |= MOB_STUNNED;
    if (p->combo[j]) m->state |= MOB_OPEN;
}

void party_tick(NetParty *p, const PlayerPacket in[NET_MAX_PLAYERS])
{
    HostPacket *v = &p->view;
    ++v->sequence;
    bool request[NET_MAX_PLAYERS] = {false};
    bool change = in[0].zone && in[0].zone <= 2 && v->zone != in[0].zone;
    if (change)
        v->zone = in[0].zone;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        PlayerPacket a = in[i], *old = &v->players[i];
        NetReward *r = &v->rewards[i];
        const ClassDef *c = content_class(a.class_id);
        const ItemDef *weapon = content_item(a.weapon);
        if (!a.id || !c || !weapon || weapon->slot != SLOT_WEAPON ||
            weapon->min_level > 10 || !class_can_use(c, weapon) ||
            a.x < 0 || a.x > REGION_WIDTH*16 || a.y < 0 || a.y > 152*16)
        {
            *old = (PlayerPacket){0};
            *r = (NetReward){0};
            continue;
        }
        if (old->id != a.id)
        {
            *old = a;
            *r = (NetReward){0};
            progress_init(&r->progress, a.class_id);
            r->progress.level = 10;
            r->potions=5;
            item_make(&p->rng, a.weapon, RARITY_COMMON, 10, &p->weapons[i]);
            skill_defaults(&p->books[i], &p->bars[i], &r->progress);
            equip(p, i, true);
        }
        else
        {
            request[i] = party_newer(a.attack, old->attack) && a.zone == v->zone && !change;
            a.class_id = old->class_id;
            bool swap=a.revision!=old->revision && item_valid(&a.hand) &&
                      a.hand.base_id==a.weapon && a.hand.rarity==a.quality &&
                      class_can_use(content_class(old->class_id),weapon);
            if(!swap) a.weapon=old->weapon;
            else
            {
                r->rarity=a.quality;
                p->weapons[i]=a.hand;
                r->charge=r->echo=r->pulse=0;
            }
            bool refresh=swap || memcmp(a.gear,old->gear,sizeof(a.gear));
            a.look = old->look;
            *old = a;
            if(refresh) equip(p,i,false);
        }
        if(active(v,i)) journal_update(&r->journal,a.x,a.y,0);
        if (change || !active(v,i) || !fighter_alive(&p->heroes[i]))
            r->echo = r->pulse = r->charge = 0;
        else
            echo_tick(p,i);
        if (r->potion_wait) --r->potion_wait;
        if (r->evade) --r->evade;
        if (r->flash) --r->flash;
        if (p->cooldown[i]) --p->cooldown[i];
        if (p->dodge[i]) --p->dodge[i];
        if (p->since[i] < 1000) ++p->since[i];
        skillbar_update(&p->bars[i]);
        fighter_update(&p->heroes[i]);
        // Főellenségnél tovább tart, amíg egy társ tartja a frontot.
        if (!fighter_alive(&p->heroes[i]) && ++p->down[i] >= (boss_fighting(&v->boss) ? 600 : 180))
            equip(p, i, true);
    }
    // Ha valaki kazamatában jár, az első ilyen játékosé a hullám.
    int area=-1, guide=0;
    for(int i=NET_MAX_PLAYERS-1;i>=0;i--)
        if(active(v,i) && dungeon(habitat(v->players[i].x/16,v->players[i].y/16)))
        {
            guide=i;
            area=habitat(v->players[i].x/16,v->players[i].y/16);
        }
    if(change || area!=p->area) {
        if(p->area>=0)
            for(int m=0;m<WAVE_COUNT;m++) party_remove_mob(p,m);
        if(change) for(int m=0;m<BOSS;m++) party_remove_mob(p,m);
        if(change) camps_reset(p);
        p->area=area;
        v->wave=v->respawn=0;
        camps_tick(p,area>=0);
        if(area>=0) spawn_wave(p,guide);
    }
    else if(v->respawn && --v->respawn==0) {
        ++v->wave;
        spawn_wave(p,guide);
    }
    camps_tick(p,p->area>=0);
    if (v->zone == 1)
        v->mobs[BOSS] = (ArenaMob){0};
    else
    {
        if (change || !v->mobs[BOSS].kind)
            boss_spawn(p);
        boss_tick(p);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (request[i])
            act(p,i);
        shots_tick(p,i);
    }
    bool wave_alive = false;
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        ArenaMob *m = &v->mobs[j];
        if (!m->hp)
            continue;
        if (p->combo[j]) --p->combo[j];
        fighter_update(&p->enemy[j]);
        if (j!=BOSS && fighter_alive(&p->enemy[j]))
            mob_tick(p,j);
        m->hp = p->enemy[j].hp;
        show_state(p,j);
        if (!m->hp)
        {
            m->warning = 0;
            reward_party(p,j);
            camps_killed(p,j);
        }
        else if (j < WAVE_COUNT)
            wave_alive = true;
    }
    if (p->area>=0 && !wave_alive && !v->respawn)
    {
        if (v->wave>=2) v->wave=3;
        else v->respawn=90;
    }
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
        if (v->players[i].id)
        {
            v->players[i].hand=p->weapons[i];
            NetReward *r = &v->rewards[i];
            r->hp = p->heroes[i].hp;
            r->max_hp = p->heroes[i].stats.value[STAT_HP];
            r->max_mana = p->heroes[i].stats.value[STAT_MANA];
            r->mana = p->heroes[i].mana;
            for (int k = 0; k < SKILL_SLOTS; ++k)
            {
                r->cooldown[k] = (p->bars[i].cooldown[k]+59)/60;
                r->bar[k] = p->bars[i].id[k];
            }
            memcpy(r->rank, p->books[i].rank, sizeof(r->rank));
        }
}
