#include "net_party.h"
#include "regions.h"
#include "world.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

bool party_newer(uint16_t next, uint16_t old)
{
    uint16_t delta = next - old;
    return delta && delta < 32768;
}

// A csomag a játékosok gear mezője nélkül, a többi bájt sorrendje változatlan.
#define GEAR_AT  ((int)offsetof(PlayerPacket, gear))
#define GEAR_END (GEAR_AT + (int)sizeof(((PlayerPacket *)0)->gear))

static int wire_copy(uint8_t *wire, uint8_t *state, bool pack)
{
    int at=0;
    for(int i=0;i<=NET_MAX_PLAYERS;i++)
    {
        // Két gear mező közti szakasz, a végén a csomag maradéka.
        int from=i?(i-1)*(int)sizeof(PlayerPacket)+GEAR_END:0;
        int to=i<NET_MAX_PLAYERS?i*(int)sizeof(PlayerPacket)+GEAR_AT:(int)sizeof(HostPacket);
        if(pack) memcpy(wire+at,state+from,to-from);
        else memcpy(state+from,wire+at,to-from);
        at+=to-from;
    }
    return at;
}

void party_pack(const HostPacket *state, uint8_t out[]) { wire_copy(out,(uint8_t *)state,true); }
void party_unpack(const uint8_t in[], HostPacket *state) { wire_copy((uint8_t *)in,(uint8_t *)state,false); }

int bond_level(int bond)
{
    static const uint16_t steps[BOND_LEVELS]={10,30,75,150,300};
    int level=0;
    while(level<BOND_LEVELS && bond>=steps[level]) ++level;
    return level;
}

bool boss_kind(int kind) { return kind>=MOB_MOTHER && kind<=MOB_CLOSING; }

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

static bool active(const HostPacket *v, int i)
{
    return v->players[i].id && v->players[i].zone == v->zone;
}

// Akihez a szörnyek igazodnak: aki dungeonben van, különben az első játékos.
static int leader(const HostPacket *v)
{
    int first=-1;
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        if(!v->players[i].id) continue;
        if(in_hall(v->players[i].y/16)) return i;
        if(first<0) first=i;
    }
    return first<0?0:first;
}

static void place_mob(NetParty *p,int m,int kind,int x,int z)
{
    HostPacket *v=&p->view;
    const MobDef *def=content_mob(kind);
    int depth=dungeon(p->area), count=0;
    for(int i=0;i<NET_MAX_PLAYERS;i++) count+=v->players[i].id!=0;
    int level=v->rewards[leader(v)].progress.level;
    if(depth) level+=2*(depth-1)+v->wave;
    else if(kind==MOB_LYNX || kind==MOB_WARDEN_ICE) level+=3;
    level=fx_clamp(level,def->min_level,def->max_level);
    Stats stats;
    stats_for_mob(def,level,&stats);
    if(count>1) stats.value[STAT_HP]+=stats.value[STAT_HP]*(count-1)/2;
    fighter_init(&p->enemy[m],&stats,level);
    int hp=p->enemy[m].hp;
    int32_t mx=fx_clamp(x,8,REGION_WIDTH*16-8)*256,mz=(z<8?8:z)*256;
    world_push_out(&mx,&mz,FX(0.25));
    v->mobs[m]=(ArenaMob){hp,hp,mx>>8,mz>>8,kind,0,level};
    p->swing[m]=45;
    p->combo[m]=0;
}

static const uint8_t guards[HALL_COUNT][3]={
    {MOB_SPORE,MOB_REEF_CRAB,MOB_SPORE},
    {MOB_REEF_CRAB,MOB_LAVA_GIANT,MOB_EMBER},
    {MOB_LYNX,MOB_WARDEN_ICE,MOB_EMBER},
    {MOB_REEF_CRAB,MOB_REEF_CRAB,MOB_SPORE},
    {MOB_EMBER,MOB_LAVA_GIANT,MOB_EMBER},
    {MOB_LYNX,MOB_WARDEN_ICE,MOB_LYNX},
    {MOB_SLIME,MOB_BONES,MOB_SLIME},
    {MOB_GOOSE,MOB_GOOSE,MOB_GOOSE},
    {MOB_BONES,MOB_GOOSE,MOB_BONES}
};

static void spawn(NetParty *p)
{
    HostPacket *v = &p->view;
    int anchor=leader(v);
    p->spawn_x=v->players[anchor].x;
    p->spawn_z=v->players[anchor].y;
    p->area=habitat(p->spawn_x/16,p->spawn_z/16);
    // A Bányarém nem a hullám része, a bányánál vár.
    memset(v->mobs, 0, WAVE_COUNT * sizeof(v->mobs[0]));
    memset(p->enemy, 0, WAVE_COUNT * sizeof(p->enemy[0]));
    memset(p->combo,0,sizeof(p->combo));
    v->hp=v->respawn=0;
    int depth=dungeon(p->area);
    if(depth)
    {
        int cx=inner_x(p->spawn_x/16,HALL_Z)*16;
        if(!p->open) return; // A társra várnak
        if(v->wave==2) place_mob(p,0,MOB_MOTHER+depth-1,cx,(HALL_Z-3)*16);
        else for(int m=0;m<WAVE_COUNT;m++)
        {
            // A második hullám a csarnok rendes őrsége, az első gyengébb.
            int kind=guards[depth-1][v->wave==0 && m==1?0:m];
            place_mob(p,m,kind,cx+64*(m-1),(HALL_Z-4)*16);
        }
    }
    else if(!sanctuary(p->area))
        for(int m=0;m<(v->zone==1?1:WAVE_COUNT);m++)
        {
            int kind=resident(p->area,m);
            bool close=indoor(p->spawn_z/16) || kind==MOB_REEF_CRAB || kind==MOB_SPORE;
            if(indoor(p->spawn_z/16))
                place_mob(p,m,kind,inner_x(p->spawn_x/16,p->spawn_z/16)*16+28*(m-1),(ROOM_Z-2)*16);
            else
                place_mob(p,m,kind,p->spawn_x+(close?16:48)*(m-1),p->spawn_z-(close?16:64));
        }
    v->hp=v->mobs[0].hp;
}

// Új hullám: a feladat is újraindul, nem csak a szörnyek.
static void begin_wave(NetParty *p, int wave)
{
    p->view.wave=wave;
    int at=leader(&p->view);
    p->spawn_x=p->view.players[at].x;
    p->spawn_z=p->view.players[at].y;
    p->area=habitat(p->spawn_x/16,p->spawn_z/16);
    int depth=dungeon(p->area);
    p->open=!depth || hall_present(p)>=hall_players(depth-1);
    p->blow=p->calls=0;
    p->wiped=false;
    hall_begin(p);
    spawn(p);
}

void party_init(NetParty *p, uint32_t seed)
{
    memset(p, 0, sizeof(*p));
    rng_init(&p->rng, seed);
    p->view.zone = 1;
}

static int dist(int x,int y,int a,int b);

// Hány élő társ van az i. játékos közelében.
static int mates(const NetParty *p,int i)
{
    const PlayerPacket *a=&p->view.players[i];
    int n=0;
    for(int k=0;k<NET_MAX_PLAYERS;k++)
    {
        const PlayerPacket *b=&p->view.players[k];
        n+=k!=i && active(&p->view,k) && fighter_alive(&p->heroes[k]) &&
           dist(a->x,a->y,b->x,b->y)<=MATE_RANGE*MATE_RANGE;
    }
    return n;
}

static void give(NetParty *p,int i,const Item *item)
{
    for(int k=0;k<4;k++)
        if(!p->gifts[i][k].base_id) { p->gifts[i][k]=*item; return; }
}

// A kliens a számláló változásából tudja, hogy új tárgy jött: egyszerre csak egy.
static void hand_over(NetParty *p,int i)
{
    NetReward *r=&p->view.rewards[i];
    if(p->gift_wait[i]) { --p->gift_wait[i]; return; }
    if(!p->gifts[i][0].base_id) return;
    r->last_drop=p->gifts[i][0];
    ++r->drops;
    memmove(&p->gifts[i][0],&p->gifts[i][1],3*sizeof(Item));
    p->gifts[i][3]=(Item){0};
    p->gift_wait[i]=20;
}

static int unique_for(NetParty *p,int class_id)
{
    int found[4],n=0;
    for(int i=0;i<content_item_count && n<4;i++)
        if(item_unique(content_items[i].id) && class_can_use(content_class(class_id),&content_items[i]))
            found[n++]=content_items[i].id;
    return found[rng_range(&p->rng,0,n-1)];
}

static void gain(NetParty *p,int i,int xp,int garas)
{
    NetReward *r=&p->view.rewards[i];
    r->garas=fx_clamp(r->garas+garas,0,9999);
    if(progress_add_xp(&r->progress,xp)) equip(p,i,false);
}

static void reward_party(NetParty *p, int kind, int level)
{
    const MobDef *mob = content_mob(kind);
    int x = kind == MOB_MINE_BRUTE ? BOSS_HOME_X : p->spawn_x;
    int z = kind == MOB_MINE_BRUTE ? BOSS_HOME_Y : p->spawn_z;
    bool together=false;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        if (!active(&p->view, i) || dist(p->view.players[i].x,p->view.players[i].y,x,z)>400*400)
            continue;
        NetReward *r = &p->view.rewards[i];
        Item item;
        bool lord=boss_kind(kind);
        int friends=mates(p,i);
        together|=friends>0;
        // Az első három ékszert ad, a romvárak urai a kaszt saját fegyverét,
        // az utolsó három egyedi fegyvert.
        if(lord)
        {
            int base=kind<=MOB_CANTOR?ITEM_ROOT+kind-MOB_MOTHER:
                     kind<=MOB_MOON?ITEM_SPEAR+r->progress.class_id-CLASS_WARRIOR:
                     unique_for(p,r->progress.class_id);
            item_make(&p->rng,base,kind<=MOB_CANTOR?RARITY_HEROIC:mob->min_rarity,level,&item);
        }
        if (lord || loot_roll(&p->rng, mob, level, r->progress.class_id, &item))
        {
            give(p,i,&item);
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
        int pct=100+friends*10+(friends?5*bond_level(p->view.bond):0);
        gain(p,i,xp_for_kill(mob,level,r->progress.level)*pct/100,
             mob->xp_pct/40+rng_range(&p->rng,0,level/4));
        journal_update(&r->journal,0,0,kind,friends);
        if (r->kills < 3)
            ++r->kills;
    }
    if(together && p->view.bond<999) p->view.bond+=boss_kind(kind) || kind==MOB_MINE_BRUTE?10:1;
}

static int dist(int x, int y, int a, int b)
{
    return (x-a)*(x-a) + (y-b)*(y-b);
}

static int reach(int weapon)
{
    KindId kind = content_item(weapon)->kind;
    if (kind == KIND_SPEAR) return 44;
    if (kind == KIND_CHAKRAM) return 72;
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

// A kombó vége a célpont körül állókat is eltalálja.
static void wave_hit(NetParty *p,int i,int target,int power)
{
    const ArenaMob *at=&p->view.mobs[target];
    for(int j=0;j<MOB_COUNT;j++)
    {
        const ArenaMob *m=&p->view.mobs[j];
        if(j==target || !fighter_alive(&p->enemy[j]) || dist(at->x,at->y,m->x,m->y)>56*56) continue;
        fighter_hit(&p->rng,&p->heroes[i],&p->enemy[j],power);
        if(j==BOSS) boss_struck(p,i,false);
    }
}

static void act(NetParty *p, int i)
{
    HostPacket *v = &p->view;
    PlayerPacket *a = &v->players[i];
    Fighter *hero = &p->heroes[i];
    NetReward *r = &v->rewards[i];
    if(a->action>=ACCEPT)
    {
        if(a->action<ACTION_END) journal_take(&r->journal,a->action-ACCEPT);
        return;
    }
    if(a->action>=CLAIM)
    {
        const Quest *q=journal_claim(&r->journal,a->action-CLAIM);
        if(!q) return;
        gain(p,i,q->xp,q->garas);
        Item item={0};
        int level=r->progress.level;
        if(q->gift==GIFT_UNIQUE)
            item_make(&p->rng,unique_for(p,r->progress.class_id),RARITY_RARE,level,&item);
        else if(q->gift==GIFT_GEAR)
        {
            // Biztos zsákmány, legalább ritka: a Bányarém táblája 100%-os.
            loot_roll(&p->rng,content_mob(MOB_MINE_BRUTE),level,r->progress.class_id,&item);
        }
        if(item.base_id) give(p,i,&item);
        return;
    }
    if(a->action==BUY_DRINK)
    {
        if(r->garas>=DRINK_PRICE && r->potions<DRINK_MAX)
        {
            r->garas-=DRINK_PRICE;
            ++r->potions;
        }
        return;
    }
    if(a->action==UPGRADE)
    {
        int price=UPGRADE_PRICE(r->rarity);
        if(r->rarity<RARITY_LEGENDARY && r->garas>=price)
        {
            r->garas-=price;
            ++r->rarity;
            item_make(&p->rng,a->weapon,r->rarity,r->progress.level,&p->weapons[i]);
            equip(p,i,false);
        }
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
        const Perk *perk = weapon_perk(a->weapon);
        bool third = ++r->charge >= (perk->perk==PERK_COMBO?perk->value:3);
        // A közeli társ mellett a kötelék is üt.
        int bond = 100 + (mates(p,i) ? 2*bond_level(v->bond) : 0);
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
                int power=100, value=perk->value;
                if(perk->perk==PERK_EXECUTE && enemy->hp<m->max_hp/2) power=value;
                if(perk->perk==PERK_FAR && dist(a->x,a->y,m->x,m->y)>26*26) power=value;
                if(perk->perk==PERK_TRIPLE && third) power=value;
                fighter_hit(&p->rng, hero, enemy, power*bond/100);
                switch(perk->perk) {
                    case PERK_SLOW:   fighter_add_status(enemy,STATUS_SLOW,value,75); break;
                    case PERK_POISON: fighter_add_status(enemy,STATUS_POISON,value,180); break;
                    case PERK_LEECH:  fighter_heal(hero,value); break;
                    case PERK_MANA:   restore_mana(hero,value); break;
                    case PERK_STUN:   if(third) fighter_add_status(enemy,STATUS_STUN,0,value); break;
                    case PERK_MANA3:  if(third) restore_mana(hero,value); break;
                    case PERK_HEAL3:  if(third) heal_party(p,i,value); break;
                    case PERK_GUARD:  fighter_add_status(hero,STATUS_GUARD,value,75); break;
                    case PERK_WAVE:   if(third) wave_hit(p,i,j,value); break;
                    default: break;
                }
            }
            else
            {
                SkillDef cast = *s;
                cast.damage_pct = cast.damage_pct * bond / 100;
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

// Kétszer segítséget hív, és amíg az él, a főellenség nem sebezhető.
static void call_guards(NetParty *p)
{
    HostPacket *v=&p->view;
    ArenaMob *m=&v->mobs[0];
    if(m->kind>=MOB_TOLLMAN && p->calls<2 && m->hp*3<=m->max_hp*(2-p->calls))
    {
        ++p->calls;
        for(int k=1;k<3;k++)
            place_mob(p,k,guards[m->kind-MOB_MOTHER][k],m->x+(k==1?-48:48),m->y);
    }
    v->hall.shield=v->mobs[1].hp || v->mobs[2].hp;
    if(v->hall.shield) p->enemy[0].statuses[STATUS_GUARD]=(StatusEffect){100,2};
}

static void hunt(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    Fighter *enemy = &p->enemy[j];
    if (!fighter_can_act(enemy))
    {
        m->warning = 0;
        if (boss_kind(m->kind)) v->hall.blow = BLOW_NONE;
        return;
    }
    if (m->warning)
    {
        int i = p->target[j];
        PlayerPacket *a = &v->players[i];
        if (--m->warning == 0)
        {
            bool far=m->kind==MOB_EMBER || m->kind==MOB_SPORE;
            if(boss_kind(m->kind)) hall_strike(p);
            else if (active(v,i) && !v->rewards[i].evade &&
                     dist(a->x,a->y,m->x,m->y) <= (far?68*68:27*27))
                fighter_hit(&p->rng, enemy, &p->heroes[i], 100);
            p->swing[j] = m->kind==MOB_LYNX || m->kind==MOB_GOOSE?36:60;
        }
        return;
    }
    if (p->swing[j])
        --p->swing[j];
    bool lord = boss_kind(m->kind);
    int best = lord ? 380*380 : 160*160, target = -1;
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
    int reach=m->kind==MOB_EMBER || m->kind==MOB_SPORE?62:lord?48:20;
    if (best <= reach*reach)
    {
        if (!p->swing[j])
        {
            p->target[j] = target;
            m->warning = lord ? hall_windup(p) : j == 2 ? 35 : 22;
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

// A földön fekvőt egy mellette álló társ felsegíti. Különben idővel magától feláll,
// főellenségnél később, amíg valaki tartja a frontot.
static void fallen(NetParty *p,int i)
{
    HostPacket *v=&p->view;
    NetReward *r=&v->rewards[i];
    const PlayerPacket *a=&v->players[i];
    bool helped=false;
    for(int k=0;k<NET_MAX_PLAYERS;k++)
        helped|=k!=i && active(v,k) && fighter_alive(&p->heroes[k]) &&
                dist(a->x,a->y,v->players[k].x,v->players[k].y)<=24*24;
    r->lift=helped?r->lift+1:r->lift>1?r->lift-2:0;
    bool front=boss_fighting(&v->boss) || (in_hall(a->y/16) && mates(p,i));
    if(r->lift<LIFT_FRAMES && ++p->down[i]<(front?600:180)) return;
    bool lifted=r->lift>=LIFT_FRAMES;
    r->lift=0;
    equip(p,i,true);
    if(lifted) p->heroes[i].hp=p->heroes[i].stats.value[STAT_HP]*2/5;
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
            a.x < 0 || a.x > REGION_WIDTH*16 || a.y < 0 || a.y > WORLD_END*16)
        {
            *old = (PlayerPacket){0};
            *r = (NetReward){0};
            memset(p->gifts[i],0,sizeof(p->gifts[i]));
            continue;
        }
        if (old->id != a.id)
        {
            *old = a;
            *r = (NetReward){0};
            memset(p->gifts[i],0,sizeof(p->gifts[i]));
            progress_init(&r->progress, a.class_id);
            r->progress.level = 10;
            r->potions=5;
            r->garas=30;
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
        if(active(v,i)) journal_update(&r->journal,a.x,a.y,0,mates(p,i));
        hand_over(p,i);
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
        if (fighter_alive(&p->heroes[i])) r->lift = 0;
        else fallen(p,i);
    }
    const PlayerPacket *guide=&v->players[leader(v)];
    int area=habitat(guide->x/16,guide->y/16), depth=dungeon(area);
    bool done=true; // A hullám feladata
    if(change || area!=p->area) begin_wave(p,0);
    else if(depth && v->wave<3)
    {
        // Ha túl kevesen maradnak, vagy mindenki elesik, elölről kezdődik.
        bool open=hall_present(p)>=hall_players(depth-1);
        bool wiped=true;
        for(int i=0;i<NET_MAX_PLAYERS;i++)
            if(active(v,i) && in_hall(v->players[i].y/16) && fighter_alive(&p->heroes[i])) wiped=false;
        if(open!=p->open || (wiped && !p->wiped))
        {
            begin_wave(p,0);
            p->wiped=wiped;
        }
        else p->wiped=wiped;
        done=p->open && hall_tick(p);
        if(v->respawn && --v->respawn==0)
        {
            if(done) begin_wave(p,v->wave+1);
            else spawn(p);
        }
    }
    else if(!depth && !sanctuary(area))
    {
        if(!v->mobs[0].kind || dist(guide->x,guide->y,p->spawn_x,p->spawn_z)>224*224)
            spawn(p);
        else if(v->respawn && --v->respawn==0) spawn(p);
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
    if(dungeon(p->area) && v->wave==2 && v->mobs[0].hp) call_guards(p);
    if(dungeon(p->area) && v->wave==2 && v->mobs[0].kind && !v->mobs[0].hp)
    {
        // Az urával együtt a segítői is elesnek.
        memset(&v->mobs[1],0,2*sizeof(v->mobs[0]));
        memset(&p->enemy[1],0,2*sizeof(p->enemy[0]));
        v->hall=(HallView){0};
        v->wave=3;
    }
    else if (!alive && !v->respawn && !sanctuary(p->area) && v->wave<3 && p->open)
        v->respawn=!dungeon(p->area)?COMBAT_FPS:done?90:240;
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
