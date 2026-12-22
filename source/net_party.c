#include "net_party.h"
#include "regions.h"
#include "world.h"
#include <stdlib.h>
#include <string.h>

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

const SkillDef *arena_skill(int class_id, int slot)
{
    for (int i = 0; i < content_skill_count; i++)
        if (content_skills[i].class_id == class_id && content_skills[i].level <= 10 && slot-- == 0)
            return &content_skills[i];
    return NULL;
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
    p->bars[i] = (SkillBar){0};
    for (int j = 0; j < SKILL_SLOTS; j++)
    {
        const SkillDef *s = arena_skill(progress->class_id, j);
        if (s)
            skillbar_equip(&p->bars[i], progress, j, s->id);
    }
    p->cooldown[i] = p->down[i] = p->dodge[i] = 0;
}

static void spawn(NetParty *p)
{
    HostPacket *v = &p->view;
    int count = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
        count += v->players[i].id != 0;
    int anchor=0;
    while (anchor < NET_MAX_PLAYERS-1 && !v->players[anchor].id) ++anchor;
    p->spawn_x=v->players[anchor].x;
    p->spawn_z=v->players[anchor].y;
    p->area=habitat(p->spawn_x/16,p->spawn_z/16);
    // A főellenség nem a hullám része, a bányánál vár.
    memset(v->mobs, 0, WAVE_COUNT * sizeof(v->mobs[0]));
    memset(p->enemy, 0, WAVE_COUNT * sizeof(p->enemy[0]));
    int depth=dungeon(p->area);
    memset(p->combo,0,sizeof(p->combo));
    if(sanctuary(p->area))
    {
        v->hp=0;
        v->respawn=0;
        return;
    }
    for (int m = 0; m < ((depth ? v->wave==2 : v->zone==1) ? 1 : WAVE_COUNT); ++m)
    {
        int kind = resident(p->area,m);
        Stats stats;
        if(depth && v->wave==1) {
            static const int guards[][3]={
                {MOB_SPORE,MOB_REEF_CRAB,MOB_SPORE},
                {MOB_REEF_CRAB,MOB_LAVA_GIANT,MOB_EMBER},
                {MOB_LYNX,MOB_WARDEN_ICE,MOB_EMBER},
                {MOB_REEF_CRAB,MOB_REEF_CRAB,MOB_SPORE},
                {MOB_EMBER,MOB_LAVA_GIANT,MOB_EMBER},
                {MOB_LYNX,MOB_WARDEN_ICE,MOB_LYNX}
            };
            kind=guards[depth-1][m];
        }
        if(depth && v->wave==2) kind=MOB_MOTHER+depth-1;
        const MobDef *def=content_mob(kind);
        int level=v->rewards[anchor].progress.level;
        if(depth) level+=2*(depth-1)+v->wave;
        else if(kind==MOB_LYNX || kind==MOB_WARDEN_ICE) level+=3;
        if(level<def->min_level) level=def->min_level;
        if(level>def->max_level) level=def->max_level;
        stats_for_mob(content_mob(kind), level, &stats);
        if (count > 1)
            stats.value[STAT_HP] += stats.value[STAT_HP] * (count - 1) / 2;
        fighter_init(&p->enemy[m], &stats, level);
        int hp = p->enemy[m].hp;
        v->mobs[m] = (ArenaMob){hp, hp, 40 + 85*m, 28, kind, 0, level};
        // A világban egy mező 16 hálózati egység.
        int x=v->players[anchor].x+48*(m-1);
        int z=v->players[anchor].y-64;
        if(p->spawn_z>=128*16)
        {
            x=room_center(p->spawn_x/16)*16+28*(depth && v->wave==2?0:m-1);
            z=146*16;
        }
        if((kind==MOB_REEF_CRAB || kind==MOB_SPORE) && p->spawn_z<128*16)
        {
            x=p->spawn_x+16*(m-1);
            z=p->spawn_z-16;
        }
        v->mobs[m].x=x<8?8:x>REGION_WIDTH*16-8?REGION_WIDTH*16-8:x;
        v->mobs[m].y=z<8?8:z;
        int32_t mx=v->mobs[m].x*256,mz=v->mobs[m].y*256;
        world_push_out(&mx,&mz,FX(0.25));
        v->mobs[m].x=mx>>8;
        v->mobs[m].y=mz>>8;
        p->swing[m] = 45;
        p->combo[m] = 0;
    }
    v->hp = v->mobs[0].hp;
    v->respawn = 0;
}

void party_init(NetParty *p, uint32_t seed)
{
    memset(p, 0, sizeof(*p));
    rng_init(&p->rng, seed);
    p->view.zone = 1;
}

static bool active(const HostPacket *v, int i)
{
    return v->players[i].id && v->players[i].zone == v->zone;
}

static int dist(int x,int y,int a,int b);

static void reward_party(NetParty *p, int kind, int level)
{
    const MobDef *mob = content_mob(kind);
    int x = kind == MOB_MINE_BRUTE ? BOSS_HOME_X : p->spawn_x;
    int z = kind == MOB_MINE_BRUTE ? BOSS_HOME_Y : p->spawn_z;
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

static void act(NetParty *p, int i)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    Fighter *hero = &p->heroes[i];
    NetReward *r = &v->rewards[i];
    if(a->action>=CLAIM)
    {
        int xp=journal_claim(&r->journal,a->action-CLAIM);
        if(xp && progress_add_xp(&r->progress,xp)) equip(p,i,false);
        return;
    }
    if(a->action==DRINK && fighter_alive(hero) && r->potions && !r->potion_wait)
    {
        if(fighter_heal(hero,hero->stats.value[STAT_HP]*2/5))
        {
            --r->potions;
            r->potion_wait=a->ring==ITEM_ROOT?360:600;
        }
        return;
    }
    if (!fighter_can_act(hero) || a->action > EVADE)
        return;
    if (a->action == EVADE)
    {
        if (!p->dodge[i])
        {
            r->evade = a->amulet==ITEM_COAL?24:16;
            if(a->ring==ITEM_STAR) restore_mana(hero,8);
            p->dodge[i] = 65;
        }
        return;
    }
    if (p->cooldown[i] && a->action == BASIC)
        return;
    int slot = (int)a->action - 1;
    const SkillDef *s = slot < 0 ? NULL : content_skill(p->bars[i].id[slot]);
    if (slot >= 0 && !s)
        return;
    int range = s ? s->range : reach(a->weapon);
    if (s && s->target >= TARGET_SELF)
    {
        int ally = i;
        if (s->target == TARGET_ALLY)
            for (int j = 0; j < NET_MAX_PLAYERS; ++j)
            {
                PlayerPacket *b = &v->players[j];
                if (active(v, j) && fighter_alive(&p->heroes[j]) &&
                    dist(a->x,a->y,b->x,b->y) <= range*range &&
                    p->heroes[j].hp * p->heroes[ally].stats.value[STAT_HP] <
                    p->heroes[ally].hp * p->heroes[j].stats.value[STAT_HP])
                    ally = j;
            }
        if (skill_start(&p->bars[i], slot, hero) != SKILL_OK)
            return;
        for (int j = 0; j < NET_MAX_PLAYERS; ++j)
        {
            PlayerPacket *b = &v->players[j];
            if (active(v,j) && (s->target == TARGET_PARTY ?
                dist(a->x,a->y,b->x,b->y) <= s->radius*s->radius : j == ally))
                skill_apply(&p->rng, s, 1, hero, &p->heroes[j]);
        }
    }
    else
    {
        if (s && s->target == TARGET_AROUND)
            range = s->radius;
        int target = -1, best = range*range + 1;
        for (int j = 0; j < MOB_COUNT; ++j)
        {
            ArenaMob *m = &v->mobs[j];
            int d = dist(a->x,a->y,m->x,m->y);
            if (fighter_alive(&p->enemy[j]) && d < best)
            {
                target = j;
                best = d;
            }
        }
        if (target < 0 || (s && skill_start(&p->bars[i], slot, hero) != SKILL_OK))
            return;
        int x = v->mobs[target].x, y = v->mobs[target].y;
        bool third = ++r->charge >= (a->weapon==ITEM_RUNE_WAND?2:3);
        if (third)
        {
            r->charge = 0;
            r->mark_x = x;
            r->mark_y = y;
            r->echo = weapon_family(a->weapon) == ITEM_MACE ? 26 : 12;
        }
        if (s && s->target == TARGET_AROUND)
        {
            x = a->x;
            y = a->y;
        }
        for (int j = 0; j < MOB_COUNT; ++j)
        {
            Fighter *enemy = &p->enemy[j];
            ArenaMob *m = &v->mobs[j];
            if (!fighter_alive(enemy) || (j != target &&
                (!s || !s->radius || dist(x,y,m->x,m->y) > s->radius*s->radius)))
                continue;
            if (!s)
            {
                int power=a->weapon==ITEM_RUNE_AXE && enemy->hp<m->max_hp/2?145:100;
                if(a->weapon==ITEM_SPEAR && dist(a->x,a->y,m->x,m->y)>26*26) power=155;
                if(a->weapon==ITEM_CROSSBOW && third) power=200;
                fighter_hit(&p->rng, hero, enemy, power);
                switch(a->weapon) {
                    case ITEM_RUNE_SWORD: fighter_add_status(enemy,STATUS_SLOW,40,75); break;
                    case ITEM_RUNE_BOW: fighter_add_status(enemy,STATUS_POISON,6,150); break;
                    case ITEM_RUNE_DAGGER: fighter_heal(hero,3); break;
                    case ITEM_RUNE_STAFF: restore_mana(hero,4); break;
                    case ITEM_RUNE_MACE: if(!r->charge) fighter_add_status(enemy,STATUS_STUN,0,12); break;
                    case ITEM_ORB: if(third) restore_mana(hero,14); break;
                    case ITEM_TOTEM: if(third) heal_party(p,i,5); break;
                    case ITEM_CHAKRAM: fighter_add_status(enemy,STATUS_POISON,8,180); break;
                    case ITEM_HAMMER: fighter_add_status(hero,STATUS_GUARD,20,75); break;
                }
            }
            else
            {
                SkillDef cast = *s;
                // A fagyba zárt célponton a meteor széttöri a lassítást.
                if (s->id == SKILL_METEOR && enemy->statuses[STATUS_SLOW].frames_left)
                {
                    cast.damage_pct += 100;
                    enemy->statuses[STATUS_SLOW] = (StatusEffect){0};
                }
                // A kivégzés a még hátralévő méregidőt azonnali sebzéssé alakítja.
                if (s->id == SKILL_FINISH && enemy->statuses[STATUS_POISON].frames_left)
                {
                    cast.damage_pct += enemy->statuses[STATUS_POISON].frames_left / 3;
                    enemy->statuses[STATUS_POISON] = (StatusEffect){0};
                }
                if (p->combo[j] && (s->id == SKILL_HEAVY_STRIKE || s->id == SKILL_FINISH))
                {
                    cast.damage_pct = cast.damage_pct * 5 / 4;
                    p->combo[j] = 0;
                }
                skill_apply(&p->rng, &cast, 1, hero, enemy);
                if (s->status == STATUS_STUN)
                    p->combo[j] = s->status_time * 6;
            }
            if (j == BOSS)
                boss_struck(p, i, s != NULL);
        }
    }
    r->flash = 8;
    if (p->cooldown[i] < 10 || slot < 0)
        p->cooldown[i] = slot < 0 ? 20 : 10;
}

// A romvárak urai az egész termet ütik, csak a biztos helyen nem fáj.
static void ruin_strike(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    int cx = room_center(m->x/16)*16, cz = ROOM_Z*16;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        const PlayerPacket *a = &v->players[k];
        if (!active(v,k) || v->rewards[k].evade || !fighter_alive(&p->heroes[k]) ||
            dist(a->x,a->y,m->x,m->y) > 160*160)
            continue;
        bool hit = m->kind == MOB_TIDE ? dist(a->x,a->y,m->x,m->y) > 36*36 :
                   m->kind == MOB_CINDER ? abs(a->x-cx) < 16 || abs(a->y-cz) < 16 :
                   dist(a->x,a->y,m->x,m->y) <= 56*56;
        if (!hit) continue;
        fighter_hit(&p->rng,&p->enemy[j],&p->heroes[k],125);
        if (m->kind == MOB_MOON)
            fighter_heal(&p->enemy[j],m->max_hp/16);
    }
}

static void hunt(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    Fighter *enemy = &p->enemy[j];
    if (!fighter_can_act(enemy))
    {
        m->warning = 0;
        return;
    }
    if (m->warning)
    {
        int i = p->target[j];
        PlayerPacket *a = &v->players[i];
        if (--m->warning == 0)
        {
            if(m->kind>=MOB_TIDE) ruin_strike(p,j);
            else if(m->kind==MOB_ANVIL) {
                for(int k=0;k<NET_MAX_PLAYERS;k++)
                    if(active(v,k) && !v->rewards[k].evade &&
                       dist(v->players[k].x,v->players[k].y,m->x,m->y)<=48*48)
                        fighter_hit(&p->rng,enemy,&p->heroes[k],135);
            }
            else if (active(v,i) && !v->rewards[i].evade && dist(a->x,a->y,m->x,m->y) <= (m->kind==MOB_EMBER || m->kind==MOB_SPORE || m->kind>=MOB_MOTHER?68*68:27*27))
            {
                Fighter *victim=&p->heroes[i];
                fighter_hit(&p->rng, enemy, victim, 100);
                if(m->kind==MOB_MOTHER) fighter_add_status(victim,STATUS_POISON,4,180);
                if(m->kind==MOB_CANTOR) victim->mana=victim->mana>9?victim->mana-9:0;
            }
            p->swing[j] = m->kind==MOB_LYNX?36:60;
        }
        return;
    }
    if (p->swing[j])
        --p->swing[j];
    int best = 160*160, target = -1;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        PlayerPacket *a = &v->players[i];
        int d = dist(a->x,a->y,m->x,m->y);
        if (active(v,i) && fighter_alive(&p->heroes[i]) && d < best)
        {
            best = d;
            target = i;
        }
    }
    if (target < 0)
        return;
    int reach=m->kind==MOB_EMBER || m->kind==MOB_SPORE || m->kind==MOB_CANTOR || m->kind==MOB_MOTHER?62:m->kind==MOB_ANVIL?40:20;
    if (best <= reach*reach)
    {
        if (!p->swing[j])
        {
            p->target[j] = target;
            m->warning = m->kind>=MOB_MOTHER?42:j == 2 ? 35 : 22;
        }
    }
    else if (v->sequence % (j == 1 ? 2 : 3) == 0 &&
             (fighter_speed_pct(enemy) == 100 || (v->sequence / (j == 1 ? 2 : 3)) % 2 == 0))
    {
        PlayerPacket *a = &v->players[target];
        m->x += (a->x > m->x) - (a->x < m->x);
        m->y += (a->y > m->y) - (a->y < m->y);
        if(v->sequence%4==0)
        {
            int32_t x=m->x*256,z=m->y*256;
            world_push_out(&x,&z,FX(0.25));
            m->x=x>>8;
            m->y=z>>8;
        }
    }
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
        skillbar_update(&p->bars[i]);
        fighter_update(&p->heroes[i]);
        // Főellenségnél tovább tart, amíg egy társ tartja a frontot.
        if (!fighter_alive(&p->heroes[i]) && ++p->down[i] >= (boss_fighting(&v->boss) ? 600 : 180))
            equip(p, i, true);
    }
    int leader=0;
    while(leader<NET_MAX_PLAYERS-1 && !v->players[leader].id) ++leader;
    const PlayerPacket *guide=&v->players[leader];
    int area=habitat(guide->x/16,guide->y/16);
    if(change || area!=p->area) {
        v->wave=0;
        spawn(p);
    } else if(!sanctuary(area) && v->wave<3) {
        if(!v->mobs[0].kind || dist(guide->x,guide->y,p->spawn_x,p->spawn_z)>224*224)
            spawn(p);
        else if(v->respawn && --v->respawn==0) {
            if(dungeon(area)) ++v->wave;
            spawn(p);
        }
    }
    if (v->zone == 1)
        v->mobs[BOSS] = (ArenaMob){0};
    else
    {
        if (change || !v->mobs[BOSS].kind)
            boss_spawn(p);
        boss_tick(p);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (request[i])
            act(p,i);
    int alive = 0;
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        ArenaMob *m = &v->mobs[j];
        if (!m->hp)
            continue;
        if (p->combo[j]) --p->combo[j];
        fighter_update(&p->enemy[j]);
        m->hp = p->enemy[j].hp;
        if (!m->hp)
            reward_party(p, m->kind,m->level);
        else if(j!=BOSS)
        {
            ++alive;
            hunt(p,j);
        }
    }
    if (!alive && !v->respawn && !sanctuary(p->area))
    {
        if(dungeon(p->area) && v->wave>=2) v->wave=3;
        else v->respawn=dungeon(p->area)?90:COMBAT_FPS;
    }
    v->hp = v->mobs[0].hp;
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
                r->cooldown[k] = (p->bars[i].cooldown[k]+59)/60;
        }
}
