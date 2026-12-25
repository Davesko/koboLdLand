#include "net_party.h"
#include "vows.h"
#include "breeds.h"
#include "drop_table.h"
#include "lug.h"
#include "maps.h"
#include "packs.h"
#include "rests.h"
#include "sets.h"
#include "search.h"
#include "feats.h"
#include "prizes.h"
#include "pets.h"
#include "regions.h"
#include "world.h"
#include "fx.h"
#include <string.h>

#ifndef TOUGH_PCT
#define TOUGH_PCT      400 // A content életéhez képest
#define MOB_ATTACK_PCT 180
#endif
#define EASY_LEVEL     12  // Ezalatt szintenként enyhébbek
#define PERFECT_POWER  330

bool party_newer(uint16_t next, uint16_t old)
{
    uint16_t delta = next - old;
    return delta && delta < 32768;
}

int bond_level(int bond)
{
    static const uint16_t steps[BOND_LEVELS]={10,30,75,150,300};
    int level=0;
    while(level<BOND_LEVELS && bond>=steps[level]) ++level;
    return level;
}

bool boss_kind(int kind) { return hall_index(kind)>=0; }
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
    breed_stats(p->view.rewards[i].breed, &stats);
    talents_stats(&p->books[i], progress->class_id, &stats);
    craft_boost(&p->view.craft.seats[i], &stats);
    vow_stats(vow_of(p, i), &stats);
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

void party_refresh(NetParty *p, int i) { equip(p, i, false); }

// A játékoshoz igazított szintnek a faj határain belül kell maradnia.
void party_add_mob(NetParty *p, int slot, int kind, int level, int x, int y)
{
    const MobDef *def = content_mob(kind);
    party_place_mob(p, slot, kind, fx_clamp(level, def->min_level, def->max_level), x, y);
}

void party_place_mob(NetParty *p, int slot, int kind, int level, int x, int y)
{
    const MobDef *def = content_mob(kind);
    Stats stats;
    int count = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
        count += p->view.players[i].id != 0;
    stats_for_mob(def, level, &stats);
    // Hogy legyen idő jelezni, kitérni és egymásra építeni.
    int tough = boss_kind(kind) ? TOUGH_PCT * 3/4 : giant_kind(kind) ? TOUGH_PCT / 2 : TOUGH_PCT;
    int fierce = boss_kind(kind) ? 130 : MOB_ATTACK_PCT;
    if (level < EASY_LEVEL) // A kezdő még csak egy képességet ismer
    {
        tough -= tough * (EASY_LEVEL - level) * 3/100;
        fierce -= fierce * (EASY_LEVEL - level) * 4/100;
    }
    stats.value[STAT_HP] = stats.value[STAT_HP] * tough / 100;
    stats.value[STAT_ATTACK] = stats.value[STAT_ATTACK] * fierce / 100;
    if (p->foes)
    {
        stats.value[STAT_HP] = stats.value[STAT_HP] * p->foes / 100 + 1;
        stats.value[STAT_ATTACK] = stats.value[STAT_ATTACK] * p->foes / 100 + 1;
    }
    if (boss_kind(kind))
        count = trial_size(p);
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

void party_elite(NetParty *p, int slot)
{
    ArenaMob *m = &p->view.mobs[slot];
    Fighter *f = &p->enemy[slot];
    if (!m->hp || mob_elite(m))
        return;
    f->hp = f->stats.value[STAT_HP] = f->stats.value[STAT_HP] * 9 / 4;
    f->stats.value[STAT_ATTACK] = f->stats.value[STAT_ATTACK] * 5 / 4;
    m->hp = m->max_hp = f->hp;
    m->level |= MOB_ELITE;
}

void party_remove_mob(NetParty *p, int slot)
{
    p->view.mobs[slot] = (ArenaMob){0};
    p->enemy[slot] = (Fighter){0};
    p->minds[slot] = (MobBrain){0};
    element_forget(p, slot);
    p->elements.rest[slot] = 0;
    p->traits.open[slot] = 0;
    p->vengeful[slot] = 0;
    p->traits.fear[slot] = 0;
    p->traits.wait[slot] = STORMY_WAIT / 2;
    p->hitter[slot] = 0;
    p->combo[slot] = p->swing[slot] = p->target[slot] = 0;
    memset(p->owner[slot], 0, sizeof(p->owner[slot]));
    // A régi célpontra kilőtt lövedék ne az újat találja el.
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        for (int k = 0; k < SHOTS; k++)
            if (p->shots[i][k].target == slot)
                p->shots[i][k].frames = 0;
}

// A Szarvas a gurulása végén felöklel valakit.
static void butt(NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    if (p->view.rewards[i].breed != BREED_HORNED || !fighter_alive(&p->heroes[i]))
        return;
    int best = BREED_BUTT * BREED_BUTT, found = -1;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        int d = m->hp && !mob_peaceful(m->kind) ? fx_span2(a->x, a->y, m->x, m->y) : best;
        if (d < best)
            best = d, found = j;
    }
    if (found >= 0)
        party_harm(p, i, found, 45);
}

void party_ail(NetParty *p, int i, StatusId status, int value, int frames)
{
    fighter_add_status(&p->heroes[i], status, value, breed_ail(p->view.rewards[i].breed, frames));
}

bool party_scald(NetParty *p, int i, int pct)
{
    Fighter *hero = &p->heroes[i];
    if (!fighter_alive(hero)) return true;
    if (p->view.rewards[i].evade)
    {
        party_mana(p, i, 12);
        party_event(p, i, EVENT_DODGE);
        return false;
    }
    const StatusEffect *guard = &hero->statuses[STATUS_GUARD];
    int hurt = hero->stats.value[STAT_HP] * pct / 100;
    if (guard->frames_left) hurt = hurt * (100 - guard->value) / 100;
    hero->hp = hero->hp > hurt ? hero->hp - hurt : 0;
    return true;
}

static bool active(const HostPacket *v, int i)
{
    return v->players[i].id && v->players[i].zone == v->zone;
}

static const uint8_t guards[HALL_COUNT][3]={
    {MOB_PUFFER,MOB_CROCODILE,MOB_SPORE},
    {MOB_REEF_CRAB,MOB_LAVA_GIANT,MOB_EMBER},
    {MOB_LYNX,MOB_WARDEN_ICE,MOB_FROST},
    {MOB_SHADE,MOB_BEAR,MOB_OWL},
    {MOB_EMBER,MOB_LAVA_GIANT,MOB_MAGMA},
    {MOB_STUMP,MOB_BEAR,MOB_LANTERN},
    {MOB_SLIME,MOB_BONES,MOB_SLIME},
    {MOB_GOOSE,MOB_GOOSE,MOB_GOOSE},
    {MOB_FROST,MOB_WARDEN_ICE,MOB_BONES},
    {MOB_BAT,MOB_MUMMY,MOB_BAT},
    {MOB_SCORPION,MOB_CACTUS,MOB_VULTURE},
    {MOB_WISP,MOB_STUB,MOB_WISP}
};

int hall_guard(int hall, int i) { return guards[hall][i]; }

// Kazamatában három hullám, a harmadik a főellenség.
static void spawn_wave(NetParty *p, int guide)
{
    HostPacket *v = &p->view;
    int depth = dungeon(p->area), level = hall_level(depth-1), mine = v->rewards[guide].progress.level;
    int cx = inner_x(p->spawn_x/16)*16;
    for (int m = 0; m < WAVE_COUNT; ++m)
        party_remove_mob(p, m);
    v->respawn = 0;
    if (!p->open) return; // Nincs bent senki
    // A történet változatában egyedül is legyőzhető a főellenség.
    // Ott a csarnok szintje számít, a csapaté a vezetőjéhez is felnő.
    if (v->trial.mode!=TRIAL_GROUP) level += v->wave-2;
    else level = (mine>level?mine:level)+1+v->wave;
    if (map_live(&v->live.grade)) maps_place(p,v->wave,cx,HALL_Z*16);
    else if (v->wave == 2)
    {
        // [ELDÖNTVE] A Záróra és az alvilág urai az Egyéni változatban 10 szinttel gyengébbek.
        // A party_add_mob a faj legkisebb szintjére húzná vissza, ezért a party_place_mob kell.
        if (v->trial.mode!=TRIAL_GROUP && depth-1 >= hall_index(MOB_CLOSING))
            party_place_mob(p,0,hall_boss(depth-1),level-10,cx,(HALL_Z-3)*16);
        else party_add_mob(p,0,hall_boss(depth-1),level,cx,(HALL_Z-3)*16);
        int hp = fx_clamp(p->enemy[0].hp*trial_health(p,depth-1)/100,1,60000);
        p->enemy[0].stats.value[STAT_HP] = p->enemy[0].hp = hp;
        v->mobs[0].hp = v->mobs[0].max_hp = hp;
    }
    else for (int m = 0; m < WAVE_COUNT; ++m)
        // A második hullám a csarnok rendes őrsége, az első gyengébb.
        party_add_mob(p,m,guards[depth-1][v->wave==0 && m==1?0:m],level,cx+64*(m-1),(HALL_Z-4)*16);
    for (int m = 0; m < WAVE_COUNT; ++m)
        if (v->mobs[m].hp) grades_mob(p,m);
}

static int wish(const HostPacket *v, int i)
{
    return v->players[i].pose&POSE_GROUP?TRIAL_GROUP:TRIAL_STORY;
}

// Új hullám: a feladat is újraindul, nem csak a szörnyek.
static void begin_wave(NetParty *p, int guide, int wave)
{
    p->view.wave=wave;
    p->spawn_x=p->view.players[guide].x;
    p->open=hall_present(p)>0;
    p->blow=p->calls=p->tough=0;
    tricks_reset(p);
    p->wiped=false;
    hall_begin(p);
    trial_begin(p);
    spawn_wave(p,guide);
}

// Kétszer segítséget hív, és amíg az él, a főellenség nem sebezhető.
static void call_guards(NetParty *p)
{
    HostPacket *v=&p->view;
    ArenaMob *m=&v->mobs[0];
    if(m->kind>=MOB_TOLLMAN && p->calls<2 && m->hp*3<=m->max_hp*(2-p->calls))
    {
        ++p->calls;
        for(int k=1;k<WAVE_COUNT;k++)
        {
            if(map_live(&v->live.grade)) maps_guard(p,k,m->x+(k==1?-48:48),m->y);
            else party_add_mob(p,k,guards[hall_index(m->kind)][k],m->level,m->x+(k==1?-48:48),m->y);
            grades_mob(p,k);
        }
    }
    v->hall.shield=v->mobs[1].hp || v->mobs[2].hp;
    if(v->hall.shield || p->tough) p->enemy[0].statuses[STATUS_GUARD]=(StatusEffect){v->hall.shield?100:p->tough,2};
}

static int hall_of(const HostPacket *v, int i)
{
    int area=active(v,i)?habitat(v->players[i].x/16,v->players[i].y/16):-1;
    return area>=0 && dungeon(area)?area:-1;
}

// Egyszerre egy dungeon él. Amíg nincs vége, azé, aki elkezdte: hiába lép be más egy
// másikba, a csata nem tűnhet el a harcolók alól. Aki már végzett, vagy fél perce csak
// álldogál bent, az nem tartja fel a többit.
#define HALL_CALM (30*COMBAT_FPS)
static int choose_hall(NetParty *p, int *guide)
{
    const HostPacket *v=&p->view;
    int here=-1, next=-1;
    uint16_t steps=0;
    if(p->calm<HALL_CALM) p->calm++;
    for(int i=NET_MAX_PLAYERS-1;i>=0;i--)
    {
        int area=hall_of(v,i);
        if(area<0) p->cleared&=~(1<<i);
        else if(area==p->area && v->wave>=3) p->cleared|=1<<i;
        if(area>=0 && area==p->area)
        {
            const PlayerPacket *a=&v->players[i];
            here=i;
            steps+=a->x*3+a->y*5+a->yaw+a->attack*7;
            if(party_in_fight(p,i)) p->calm=0;
        }
        else if(area>=0 && !(p->cleared>>i&1)) next=i;
    }
    if(steps!=p->steps) p->calm=0;
    p->steps=steps;
    *guide=here>=0 && ((v->wave<3 && p->calm<HALL_CALM) || next<0)?here:next>=0?next:0;
    return here<0 && next<0?-1:hall_of(v,*guide);
}

// A csarnok menete: feladat, hullámok, újrakezdés, ha mindenki elesett.
static void hall_run(NetParty *p, int guide)
{
    HostPacket *v=&p->view;
    if(v->wave>=3) return;
    bool open=hall_present(p)>0, wiped=true;
    if(p->regrade) { grades_enter(p); begin_wave(p,guide,0); }
    for(int i=0;i<NET_MAX_PLAYERS;i++)
        if(active(v,i) && hall_of(v,i)==p->area && fighter_alive(&p->heroes[i])) wiped=false;
    // Aki elsőként lép be, annak a választása számít.
    if(open && !p->open) v->trial.mode=wish(v,guide);
    if(open!=p->open || (wiped && !p->wiped)) begin_wave(p,guide,0);
    p->wiped=wiped;
    bool done=p->open && hall_tick(p);
    if(v->respawn && --v->respawn==0)
    {
        if(done) begin_wave(p,guide,v->wave+1);
        else spawn_wave(p,guide);
    }
}

// A szörnyek halála után: jöhet-e a következő hullám.
static void hall_settle(NetParty *p)
{
    HostPacket *v=&p->view;
    bool alive=false;
    for(int j=0;j<WAVE_COUNT;j++) alive|=v->mobs[j].hp>0;
    if(v->wave==2 && v->mobs[0].hp) { call_guards(p); tricks_tick(p); }
    else if(v->wave==2 && v->mobs[0].kind)
    {
        // Az urával együtt a segítői is elesnek.
        party_remove_mob(p,1);
        party_remove_mob(p,2);
        v->hall=(HallView){0};
        tricks_reset(p);
        v->wave=3;
    }
    else if(!alive && !v->respawn && v->wave<2 && p->open)
        v->respawn=v->hall.done>=v->hall.need?90:240;
}

void party_init(NetParty *p, uint32_t seed)
{
    memset(p, 0, sizeof(*p));
    rng_init(&p->rng, seed);
    p->view.zone = 1;
    p->area = -1;
    camps_reset(p);
    events_reset(p);
    mafia_reset(p, true);
}

void party_welcome(NetParty *p, int i, const Carry *carry)
{
    p->carry[i] = *carry;
    p->ready[i] = true;
    p->purse[i] = 0;
    pals_reset(p, i);
}

bool party_carry(const HostPacket *v, int i, Carry *out)
{
    const NetReward *r = &v->rewards[i];
    if (!v->players[i].id || !r->progress.level)
        return false;
    memset(out, 0, sizeof(*out));
    out->xp = r->progress.xp;
    out->garas = r->garas;
    out->bond = v->bond;
    out->class_id = r->progress.class_id;
    out->level = r->progress.level;
    out->potions = r->potions;
    out->kills = r->kills;
    memcpy(out->bar, r->bar, sizeof(out->bar));
    memcpy(out->rank, r->rank, sizeof(out->rank));
    out->breed = r->breed;
    out->grade = r->grade;
    return true;
}

// Új játékos a mentett állásával. Hamis, amíg az nem érkezett meg egészben.
static bool arrive(NetParty *p, int i, const PlayerPacket *a)
{
    NetReward *r = &p->view.rewards[i];
    if (!p->ready[i])
    {
        if (!a->page)
            piece_add(&p->boxes[i], a->part, a->piece);
        if (!piece_carry(&p->boxes[i], &p->carry[i], &p->purse[i]))
            return false;
    }
    Carry c = p->carry[i];
    p->ready[i] = false;
    p->boxes[i] = (PieceBox){ 0 };
    carry_clean(&c, a->class_id);
    const ItemDef *weapon=content_item(a->weapon);
    if(weapon->min_level>c.level || (a->hand.base_id==a->weapon && a->hand.level>c.level))
        return false;

    casino_arrive(p, i, p->purse[i], &a->bid);
    p->view.players[i] = *a;
    *r = (NetReward){ .progress = { c.class_id, c.level, c.xp }, .garas = c.garas,
                      .potions = c.potions, .kills = c.kills, .breed = c.breed, .grade = c.grade };
    if (c.bond > p->view.bond)
        p->view.bond = c.bond;
    memset(p->gifts[i], 0, sizeof(p->gifts[i]));
    craft_leave(p, i);
    if (item_valid(&a->hand) && a->hand.base_id == a->weapon)
        p->weapons[i] = a->hand;
    else
        item_make(&p->rng, a->weapon, RARITY_COMMON, c.level, &p->weapons[i]);
    r->rarity = p->weapons[i].rarity;
    memcpy(p->books[i].rank, c.rank, sizeof(c.rank));
    p->bars[i] = (SkillBar){ 0 };
    for (int k = 0; k < SKILL_SLOTS; k++)
        p->bars[i].id[k] = c.bar[k];
    equip(p, i, true);
    talents_reset(p, i);
    return true;
}

void party_mana(NetParty *p, int i, int pct)
{
    Fighter *hero = &p->heroes[i];
    int max = hero->stats.value[STAT_MANA];
    hero->mana += max * pct / 100;
    if (hero->mana > max) hero->mana = max;
}

// Ezeket a küldetések is számolják, ezért azonnal mennek. A többi várhat.
static bool urgent(int event)
{
    return event == EVENT_COMBO || event == EVENT_TEAM || event == EVENT_FUSE || event == EVENT_DODGE || event == EVENT_BREAK;
}

static bool patient(int event) { return event >= EVENT_AMBUSH; }

static void queue_event(EventLine *line, int event)
{
    if (line->count < sizeof(line->late))
        line->late[line->count++] = event;
}

static void say_event(NetParty *p, int i, int event)
{
    p->lines[i].wait = EVENT_GAP;
    p->view.rewards[i].event = event;
    ++p->view.rewards[i].events;
}

void party_event(NetParty *p, int i, int event)
{
    EventLine *line = &p->lines[i];
    if (event == EVENT_DODGE)
        talents_dodge(p, i);
    if (patient(event) && line->wait)
    {
        queue_event(line, event);
        return;
    }
    if (urgent(event) && line->wait == EVENT_GAP && patient(p->view.rewards[i].event))
        queue_event(line, p->view.rewards[i].event); // Ebben a képkockában előzte meg, még nem ment ki
    say_event(p, i, event);
}

static void events_flow(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        EventLine *line = &p->lines[i];
        if (!p->view.players[i].id)
        {
            *line = (EventLine){ 0 };
            continue;
        }
        if (line->wait)
            line->wait--;
        if (line->wait || !line->count)
            continue;
        int event = line->late[0];
        memmove(line->late, line->late + 1, --line->count);
        say_event(p, i, event);
    }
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

bool party_give(NetParty *p,int i,const Item *item)
{
    for(int k=0;k<GIFTS;k++)
        if(!p->gifts[i][k].base_id) { p->gifts[i][k]=*item; return true; }
    return false;
}

bool party_aloft(const NetParty *p,int i)
{
    return p->view.players[i].pose & POSE_ALOFT;
}

// A kliens a számláló változásából tudja, hogy új tárgy jött: egyszerre csak egy.
static void hand_over(NetParty *p,int i)
{
    NetReward *r=&p->view.rewards[i];
    if(p->gift_wait[i]) { --p->gift_wait[i]; return; }
    if(!p->gifts[i][0].base_id) return;
    r->last_drop=p->gifts[i][0];
    ++r->drops;
    memmove(&p->gifts[i][0],&p->gifts[i][1],(GIFTS-1)*sizeof(Item));
    p->gifts[i][GIFTS-1]=(Item){0};
    p->gift_wait[i]=20;
}

// Egy szint még nem lemaradás: közös ölésnél így mindenki egyformán kap.
bool party_behind(const NetParty *p, int i)
{
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (k != i && active(&p->view, k) && active(&p->view, i)
            && p->view.rewards[k].progress.level > p->view.rewards[i].progress.level + 1)
            return true;
    return false;
}

void party_gain(NetParty *p,int i,int xp,int garas)
{
    NetReward *r=&p->view.rewards[i];
    if(party_behind(p,i)) xp+=xp/4; // Aki lemaradt, az gyorsabban ér a társai nyomába
    r->garas=fx_clamp(r->garas+garas,0,GARAS_MAX);
    if(!progress_add_xp(&r->progress,xp)) return;
    equip(p,i,false);
    if(!fighter_alive(&p->heroes[i])) return;
    // Szintlépéskor minden seb begyógyul.
    p->heroes[i].hp=p->heroes[i].stats.value[STAT_HP];
    p->heroes[i].mana=p->heroes[i].stats.value[STAT_MANA];
}

// Egy játékos zsákmánya a táblázatból (content/loot.def). Mindenkinek külön dob.
static void loot(NetParty *p, int i, int kind, int level)
{
    NetReward *r = &p->view.rewards[i];
    bool boss = boss_kind(kind), easy = boss && p->view.trial.mode != TRIAL_GROUP;
    int count, prof = p->view.players[i].craft & 15;
    const Drop *d = drop_rows(kind, &count);
    for (int k = 0; k < count; k++)
    {
        // A történet főellensége csak sima holmit ad.
        if (d[k].type == DROP_SKIN || (easy && drop_named(&d[k]))
            || !rng_chance(&p->rng, drop_pct(&d[k], r->progress.class_id, prof), 100))
            continue;
        Item item;
        if (d[k].type == DROP_JUNK)
            craft_haul(p, i, JUNK_BASE + d[k].what, 1);
        else if (d[k].type == DROP_MAT)
            craft_haul(p, i, d[k].what, 1);
        else if (drop_item(&p->rng, &d[k], easy ? RARITY_FINE : content_mob(kind)->min_rarity, level,
                           r->progress.class_id, &item))
        {
            party_give(p, i, &item);
            if (item.base_id == p->weapons[i].base_id && item.rarity > r->rarity && item.level <= r->progress.level)
            {
                p->weapons[i] = item;
                r->rarity = item.rarity;
                equip(p, i, false);
            }
        }
    }
}

static void reward_party(NetParty *p, int j)
{
    int kind = p->view.mobs[j].kind, level = mob_level(&p->view.mobs[j]);
    const MobDef *mob = content_mob(kind);
    int x = p->view.mobs[j].x, z = p->view.mobs[j].y;
    bool together=false;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        if (!active(&p->view, i) || dist(p->view.players[i].x,p->view.players[i].y,x,z)>400*400)
            continue;
        NetReward *r = &p->view.rewards[i];
        int friends=mates(p,i);
        together|=friends>0;
        craft_haul(p,i,HAUL_KILL,kind);
        loot(p,i,kind,level);
        // A Bányarém után a kovács egy fokozattal fejleszti a fegyvert.
        if (kind == MOB_MINE_BRUTE && r->rarity < RARITY_LEGENDARY)
        {
            ++r->rarity;
            Item old = p->weapons[i];
            item_make(&p->rng, p->view.players[i].weapon, r->rarity, r->progress.level, &p->weapons[i]);
            item_keep_extras(&p->weapons[i], &old);
            equip(p,i,false);
        }
        bool elite=mob_elite(&p->view.mobs[j]);
        // Közös harcért több XP jár, a kötelékkel még több.
        int pct=100+friends*10+(friends?5*bond_level(p->view.bond):0)+(elite?120:0)+(air_night(p,z)?NIGHT_XP:0)+vow_pct(p,i,z);
        party_gain(p,i,xp_for_kill(mob,level,r->progress.level)*pct/100,
             vow_garas(p,i,z,pets_coins(pal_up(p,i)?p->view.players[i].pet&15:0,boss_kind(kind)?12*hall_level(hall_index(kind))+20:(mob->xp_pct/40+rng_range(&p->rng,0,level/4))*(elite?4:1))));
        if (boss_kind(kind)) grades_reward(p,i,j);
        maps_loot(p,i,j);
        search_leave_body(p,i,&p->view.mobs[j]);
        if (r->kills < 3)
            ++r->kills;
    }
    feat_refund(p,j);
    if(together && p->view.bond<BOND_MAX) p->view.bond+=boss_kind(kind) || kind==MOB_MINE_BRUTE?10:1;
}

static int dist(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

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
        if (!fighter_alive(f) || mafia_calm(p, j)) continue;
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
                if (j == BOSS || boss_kind(m->kind)) break; // Túl nehéz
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
        p->hitter[j] = i;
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
    if (talents_keep(p, i))
        ; // Másnak is marad
    else if (s->combo == STATUS_STUN)
        p->combo[j] = 0;
    else
        enemy->statuses[s->combo] = (StatusEffect){0};
    if (p->fused)
        ; // A robbanás és a füst már járt érte
    else if (friend != i && friend < NET_MAX_PLAYERS && p->view.players[friend].id)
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

// A nagy termek urait nem lehet kábítani és megszakítani.
static bool steady(int kind) { return kind >= MOB_TOLLMAN && boss_kind(kind); }

// Az egyedi fegyver a kombó végén a célpont körül állókat is eltalálja.
static void wave_hit(NetParty *p, int i, int target, int power)
{
    const ArenaMob *at = &p->view.mobs[target];
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        if (j == target || !fighter_alive(&p->enemy[j]) || mafia_calm(p, j) || dist(at->x,at->y,m->x,m->y) > 56*56)
            continue;
        p->hitter[j] = i;
        fighter_hit(&p->rng, &p->heroes[i], &p->enemy[j], power);
        if (j == BOSS) boss_struck(p, i, false);
        else camps_alert(p, j, i);
    }
}

static int perk_power(const NetParty *p, int i, int j, int power, bool third)
{
    const Perk *perk = weapon_perk(p->view.players[i].weapon);
    const PlayerPacket *a = &p->view.players[i];
    const ArenaMob *m = &p->view.mobs[j];
    if ((perk->perk == PERK_EXECUTE && p->enemy[j].hp < m->max_hp/2)
        || (perk->perk == PERK_FAR && dist(a->x,a->y,m->x,m->y) > 26*26)
        || (perk->perk == PERK_TRIPLE && third))
        return power * perk->value / 100;
    return power;
}

static void perk_hit(NetParty *p, int i, int j, bool third)
{
    const Perk *perk = weapon_perk(p->view.players[i].weapon);
    Fighter *hero = &p->heroes[i], *enemy = &p->enemy[j];
    int value = perk->value;
    switch (perk->perk)
    {
        case PERK_BRAND:
            fighter_add_status(enemy,STATUS_MARK,value,90);
            lay_status(p,i,j,STATUS_MARK,90);
            break;
        case PERK_DRAIN:
            if(third) { fighter_heal(hero,value*2); restore_mana(hero,value); }
            break;
        case PERK_CHILL:
            if(third)
            {
                fighter_add_status(enemy,STATUS_SLOW,value,120);
                lay_status(p,i,j,STATUS_SLOW,120);
                fighter_add_status(enemy,STATUS_STUN,0,12);
                lay_status(p,i,j,STATUS_STUN,12);
            }
            break;
        case PERK_SLOW:   fighter_add_status(enemy,STATUS_SLOW,value,75); lay_status(p,i,j,STATUS_SLOW,75); break;
        case PERK_POISON: fighter_add_status(enemy,STATUS_POISON,value,180); lay_status(p,i,j,STATUS_POISON,180); break;
        case PERK_STUN:
            if(third) { fighter_add_status(enemy,STATUS_STUN,0,value); lay_status(p,i,j,STATUS_STUN,value); }
            break;
        case PERK_LEECH:  fighter_heal(hero,value); break;
        case PERK_MANA:   restore_mana(hero,value); break;
        case PERK_MANA3:  if(third) restore_mana(hero,value); break;
        case PERK_HEAL3:  if(third) heal_party(p,i,value); break;
        case PERK_GUARD:  fighter_add_status(hero,STATUS_GUARD,value,75); break;
        case PERK_WAVE:   if(third) wave_hit(p,i,j,value); break;
        default: break;
    }
}

static void hit_mob(NetParty *p, int i, int j, const SkillDef *s, int power)
{
    HostPacket *v = &p->view;
    Fighter *hero = &p->heroes[i], *enemy = &p->enemy[j];
    ArenaMob *m = &v->mobs[j];
    // A közeli társ mellett a kötelék is üt.
    int bond = 100 + (mates(p,i) ? 2*bond_level(v->bond) : 0);
    bool stuns = s && s->status == STATUS_STUN, mighty = power >= PERFECT_POWER;
    bool third = !v->rewards[i].charge; // Minden harmadik ütés
    bond = bond * feat_guard(p, i, j) / 100; // A páncélos elölről alig sebződik
    bond = bond * trait_guard(p, i, j, s != NULL, mighty) / 100;
    bool ambush = air_ambush(p, i, j); // Még nem vett észre
    if (ambush)
    {
        bond = bond * AMBUSH_PCT / 100;
        party_event(p, i, EVENT_AMBUSH);
    }
    bond = bond * boons_before(p, i, j, third, ambush) / 100;
    Hit hit;
    p->hitter[j] = i;
    bond = bond * talents_before(p, i, j, s, power) / 100;
    if (s)
    {
        SkillDef cast = *s;
        cast.damage_pct = power; // A második csapás gyengébb
        talents_shape(p, i, &cast);
        cast.damage_pct = use_combo(p, i, j, s, cast.damage_pct) * bond / 100;
        int rank = skill_rank(&p->books[i], s);
        hit = skill_apply(&p->rng, &cast, rank ? rank : 1, hero, enemy).hit;
        lay_status(p, i, j, s->status, s->status_time * 6);
    }
    else
    {
        hit = fighter_hit(&p->rng, hero, enemy, perk_power(p,i,j,power,third) * bond / 100);
        perk_hit(p, i, j, third);
        const GoodDef *oil = craft_good(v->craft.seats[i].oil);
        if (oil)
        {
            fighter_add_status(enemy, oil->effect, oil->value, 150);
            lay_status(p, i, j, oil->effect, 150);
        }
        if (mighty) powers_perfect(p, i, j);
    }
    boons_after(p, i, j, hit.crit, mighty && !s);
    talents_after(p, i, j, s, power, third, hit.crit, party_blast);
    if (steady(m->kind)) enemy->statuses[STATUS_STUN] = (StatusEffect){0};
    if (s && boss_kind(m->kind)) trial_struck(p, i);
    m->state = hit.crit ? m->state | MOB_CRIT : m->state & ~MOB_CRIT;
    if (j == BOSS)
    {
        boss_struck(p, i, s != NULL);
        return;
    }
    // Akit egy csapásra leterítesz, az nem riasztja a többit.
    if (!ambush || fighter_alive(enemy))
        camps_alert(p, j, i);
    if (s)
        element_hit(p, i, j, skill_element(s->id));
    // Kábítás vagy jól időzített nagy ütés megszakítja a támadását.
    if (m->warning && fighter_alive(enemy) && (stuns || mighty) && !steady(m->kind) && !feat_lit(p, j))
    {
        m->warning = 0;
        if (boss_kind(m->kind)) v->hall.blow = BLOW_NONE;
        p->swing[j] = 80;
        fighter_add_status(enemy, STATUS_STUN, 0, 30);
        party_mana(p, i, 10);
        party_event(p, i, EVENT_BREAK);
    }
}

// Bomba, csapda, ágyú: nem a fegyver üt, ezért a hatásai sem számítanak.
static void harm(NetParty *p, int i, int j, int power, StatusId status, int value, int frames)
{
    if (mafia_calm(p, j)) return;
    HostPacket *v = &p->view;
    Fighter *enemy = &p->enemy[j];
    ArenaMob *m = &v->mobs[j];
    p->hitter[j] = i;
    power = power * trait_guard(p, i, j, true, false) / 100;
    Hit hit = fighter_hit(&p->rng, &p->heroes[i], enemy, power);
    if (status != STATUS_NONE)
    {
        fighter_add_status(enemy, status, value, frames);
        lay_status(p, i, j, status, frames);
    }
    if (steady(m->kind)) enemy->statuses[STATUS_STUN] = (StatusEffect){0};
    if (boss_kind(m->kind)) trial_struck(p, i);
    m->state = hit.crit ? m->state | MOB_CRIT : m->state & ~MOB_CRIT;
    if (j == BOSS)
    {
        boss_struck(p, i, status == STATUS_STUN);
        return;
    }
    camps_alert(p, j, i);
    if (m->warning && status == STATUS_STUN && fighter_alive(enemy) && !steady(m->kind) && !feat_lit(p, j))
    {
        m->warning = 0;
        if (boss_kind(m->kind)) v->hall.blow = BLOW_NONE;
        p->swing[j] = 80;
        party_event(p, i, EVENT_BREAK);
    }
}

void party_harm(NetParty *p, int i, int j, int power) { harm(p, i, j, power, STATUS_NONE, 0, 0); }

void party_blast(NetParty *p, int i, int x, int y, int radius, int power, StatusId status, int value, int frames)
{
    for (int j = 0; j < MOB_COUNT; j++)
        if (fighter_alive(&p->enemy[j]) && dist(x,y,p->view.mobs[j].x,p->view.mobs[j].y) <= radius*radius)
            harm(p, i, j, power, status, value, frames);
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
    if (shot->skill >= CAST_GOOD)
    {
        const GoodDef *bomb = craft_good(shot->skill - CAST_GOOD);
        int frames = bomb->effect == STATUS_STUN ? bomb->value : 300;
        int value = bomb->effect == STATUS_MARK ? 25 : bomb->value;
        int power = bomb->effect == STATUS_NONE || bomb->effect == STATUS_MARK ? shot->power : 50;
        party_blast(p, i, x, y, shot->splash, power, bomb->effect, value, frames);
        element_area(p, i, x, y, shot->splash, bomb->effect == STATUS_POISON ? EL_VENOM : bomb->effect == STATUS_SLOW ? EL_ICE
                     : bomb->effect == STATUS_NONE ? EL_FIRE : EL_NONE);
        return;
    }
    p->fused = s && stack_land(p, i, s, x, y);
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        ArenaMob *m = &v->mobs[j];
        if (!fighter_alive(&p->enemy[j]) || mafia_calm(p, j) || (j != shot->target
            && (!shot->splash || dist(x,y,m->x,m->y) > shot->splash*shot->splash)))
            continue;
        if (s && j != BOSS && !boss_kind(m->kind) && (s->id == SKILL_VORTEX || s->id == SKILL_ANCHOR))
        {
            // Összehúzza őket, de nem egymásba.
            m->x = x + (m->x - x) / 4;
            m->y = y + (m->y - y) / 4;
        }
        hit_mob(p, i, j, s, j == shot->target || s ? shot->power : shot->power / 2);
    }
    p->fused = false;
    if (!s && shot->target < MOB_COUNT) powers_shot(p, i, shot->target);
    if (s && shot->target >= MOB_COUNT) powers_area(p, i, x, y);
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
        if (fighter_alive(&p->enemy[j]) && d < best && !mafia_calm(p, j))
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
    const Perk *perk = weapon_perk(weapon);
    if (++r->charge < (perk->perk==PERK_COMBO?perk->value:3)) return;
    r->charge = 0;
    r->mark_x = x;
    r->mark_y = y;
    r->echo = weapon_family(weapon) == ITEM_MACE ? 26 : 12;
}

void party_throw(NetParty *p, int i, int cast, int radius, int power)
{
    const PlayerPacket *a = &p->view.players[i];
    int target = find_target(p, i, 128), x = a->x, y = a->y;
    if (target >= 0)
    {
        x = p->view.mobs[target].x;
        y = p->view.mobs[target].y;
    }
    else
    {
        // Nincs kire: maga elé, a nyolc fő irány egyikébe.
        static const int8_t ahead[8][2] = {{0,64},{45,45},{64,0},{45,-45},{0,-64},{-45,-45},{-64,0},{-45,45}};
        int turn = ((((uint16_t)a->yaw & 32767) + 2048) >> 12) & 7;
        x += ahead[turn][0];
        y += ahead[turn][1];
    }
    int fly = 12 + root(dist(a->x,a->y,x,y)) / 8;
    announce(p, i, cast, fly, target < 0 ? 255 : target, x, y);
    shoot(p, i, (Shot){.skill=cast, .target=target < 0 ? 255 : target, .splash=radius, .power=power, .x=x, .y=y}, fly);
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
    if (mafia_calm(p, target)) mafia_provoke(p, i); // Befogta és megütötte: ez már szándékos
    int x = v->mobs[target].x, y = v->mobs[target].y;
    int fly = range > 50 ? root(dist(a->x,a->y,x,y)) / 9 : 0;
    p->since[i] = 0;
    p->cooldown[i] = heavy ? 26 : 22;
    charge_up(p, i, x, y);
    announce(p, i, action==PERFECT ? CAST_PERFECT : heavy ? CAST_HEAVY : CAST_LIGHT, fly, target, x, y);
    party_mana(p, i, action==PERFECT ? 10 : heavy ? 5 : 1);
    int power = action==PERFECT ? PERFECT_POWER : heavy ? 220 : 80;
    if (p->fury[i]) power = power * 17/10; // Behajtó készlet: gurulás utáni ütés
    p->fury[i] = 0;
    shoot(p, i, (Shot){.target=target, .splash=heavy?26:0, .x=x, .y=y, .power=power}, fly);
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
    SkillDef shaped = *s;
    talents_shape(p, i, &shaped);
    talents_cast(p, i, slot, s);
    announce(p, i, s->id, 0, 255, v->players[ally].x, v->players[ally].y);
    for (int j = 0; j < NET_MAX_PLAYERS; ++j)
    {
        PlayerPacket *b = &v->players[j];
        if (active(v,j) && (s->target == TARGET_PARTY ?
            dist(a->x,a->y,b->x,b->y) <= s->radius*s->radius : j == ally))
            skill_apply(&p->rng, &shaped, skill_rank(&p->books[i], s), hero, &p->heroes[j]);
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
            near |= fighter_alive(&p->enemy[j]) && !mafia_calm(p, j)
                    && dist(x,y,v->mobs[j].x,v->mobs[j].y) <= s->radius*s->radius;
        if (!near)
            return;
    }
    else
    {
        target = find_target(p, i, s->range);
        if (target < 0)
            return;
        if (mafia_calm(p, target)) mafia_provoke(p, i);
        x = v->mobs[target].x;
        y = v->mobs[target].y;
        int d = root(dist(a->x,a->y,x,y));
        // A villám azonnal csap, a mozgással járók megérkezéskor ütnek.
        if (s->id == SKILL_CHARGE || s->id == SKILL_SHADOWSTEP) fly = 1 + d / 12;
        else if (s->id != SKILL_LIGHTNING && s->id != SKILL_CHAIN_BOLT && s->range > 40) fly = d / 8;
    }
    if (skill_start(&p->bars[i], slot, &p->heroes[i]) != SKILL_OK)
        return;
    talents_cast(p, i, slot, s);
    p->since[i] = 0;
    p->cooldown[i] = 12;
    charge_up(p, i, x, y);
    announce(p, i, s->id, fly, target, x, y);
    Shot shot = {.skill=s->id, .target=target, .splash=s->radius, .power=s->damage_pct, .x=x, .y=y};
    shoot(p, i, shot, fly);
    // A második csapás gyengébb, de ugyanoda jön.
    if (target >= MOB_COUNT && powers_twice(p, i))
    {
        shot.power = s->damage_pct * 3 / 5;
        shoot(p, i, shot, fly + 26);
    }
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
        equip(p, i, false);
    }
    else if (action < EQUIP)
    {
        int node = action - LEARN;
        const SkillDef *s = tree_skill(r->progress.class_id, node);
        if (!skill_learn(book, &r->progress, node))
            return;
        equip(p, i, false);
        if (!s || tree_rank(book, node) > 1)
            return;
        // Az új képesség az első üres gombra kerül.
        for (int k = 0; k < SKILL_SLOTS; k++)
            if (!bar->id[k])
            {
                skillbar_equip(bar, book, r->progress.class_id, k, s->id);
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
    if(craft_act(p,i) || search_act(p,i)) return;
    if(a->action==TAVERN) { tavern_act(p,i,a->arg,a->arg2); return; }
    if(a->action==REST) { rest_act(p,i,a->arg,a->arg2); return; }
    if(a->action==EVENT) { events_buy(p,i,a->arg); return; }
    if(a->action==TAME) { tame_catch(p,i); return; }
    if(a->action==MAP) { grades_ask_map(p,i,a->arg,a->arg2); return; }
    if(a->action==GRADE) { grades_ask(p,i,a->arg); return; }
    if(a->action==QUEST) { prize_pay(p,i,a->arg,a->arg2); return; }
    if(a->action==SWARM) { waves_call(p,i,a->arg,a->arg2); return; }
    if(a->action>=QUEST) return;
    if (a->action >= RESPEC)
    {
        study(p, i, a->action);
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
            Item old=p->weapons[i];
            item_make(&p->rng,a->weapon,r->rarity,r->progress.level,&p->weapons[i]);
            item_keep_extras(&p->weapons[i],&old);
            equip(p,i,false);
        }
        return;
    }
    if(a->action==DRINK)
    {
        if(!trial_held(p,i) && !vow_dry(p,i) && fighter_alive(hero) && r->potions && !r->potion_wait
           && fighter_heal(hero,hero->stats.value[STAT_HP]*2/5))
        {
            --r->potions;
            powers_drink(p,i);
            r->potion_wait=a->ring==ITEM_ROOT?360:600;
        }
        return;
    }
    if (!fighter_can_act(hero) || trial_held(p,i))
        return;
    if (a->action == EVADE)
    {
        if (!p->dodge[i])
        {
            r->evade = a->amulet==ITEM_COAL?24:16;
            if(a->ring==ITEM_STAR) restore_mana(hero,8);
            p->dodge[i] = 65;
            powers_evade(p,i);
            boons_evade(p,i);
            set_rolled(p, i, a->work >> 4);
        }
    }
    else if (a->action >= X_SKILL && a->action <= R_SKILL)
        cast(p, i, a->action - X_SKILL);
    else
        strike(p, i, a->action);
}

// A földön fekvőt egy mellette álló társ felsegíti. Különben idővel magától feláll,
// főellenségnél később, amíg valaki tartja a frontot.
static void fallen(NetParty *p,int i)
{
    HostPacket *v=&p->view;
    NetReward *r=&v->rewards[i];
    const PlayerPacket *a=&v->players[i];
    bool helped=false;
    // Akit épp visznek, azt addig nem segítik fel, de az ideje is lassabban fogy.
    bool lugged=lug_carrier(v,i)>=0;
    for(int k=0;k<NET_MAX_PLAYERS;k++)
        helped|=k!=i && active(v,k) && fighter_alive(&p->heroes[k]) &&
                dist(a->x,a->y,v->players[k].x,v->players[k].y)<=24*24;
    r->lift=lugged?r->lift:helped?r->lift+1:r->lift>1?r->lift-2:0;
    bool front=boss_fighting(&v->boss) || (in_hall(a->y/16) && mates(p,i));
    if(r->lift<LIFT_FRAMES && (p->down[i]+=!lugged || v->sequence&1)<(front?600:180)) return;
    bool lifted=r->lift>=LIFT_FRAMES;
    r->lift=0;
    equip(p,i,true);
    if(lifted) p->heroes[i].hp=p->heroes[i].stats.value[STAT_HP]*2/5;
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

// Lassabb tempónál néha kimarad egy lépés, így minden együtt lassul. Művelet
// sosem várakozik miatta.
bool party_beat(NetParty *p, const PlayerPacket in[NET_MAX_PLAYERS])
{
    int pace = p->view.live.pace;
    if (!pace || pace >= 100)
        return true;
    if (p->owed < 100)
        p->owed += 100 - pace;
    if (p->owed < 100)
        return true;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (in[i].id != p->view.players[i].id || (in[i].id && in[i].attack != p->view.players[i].attack))
            return true;
    p->owed -= 100;
    // A helyük és a festésük, rajzuk darabjai ilyenkor is továbbmennek a társaknak.
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &in[i];
        PlayerPacket *old = &p->view.players[i];
        if (!a->id || a->x > REGION_WIDTH * 16 || a->y > WORLD_END * 16)
            continue;
        old->x = a->x;
        old->y = a->y;
        old->yaw = a->yaw;
        old->height = a->height;
        old->pose = a->pose;
        old->page = a->page;
        old->part = a->part;
        memcpy(old->piece, a->piece, sizeof(old->piece));
    }
    return false;
}

void party_tick(NetParty *p, const PlayerPacket in[NET_MAX_PLAYERS])
{
    HostPacket *v = &p->view;
    ++v->sequence;
    events_flow(p);
    bool request[NET_MAX_PLAYERS] = {false};
    // A helyszínt a gazda választja. Ha elment, a magára maradt társ.
    int lead = 0;
    while (lead < NET_MAX_PLAYERS - 1 && !in[lead].id)
        ++lead;
    int zone = in[lead].zone;
    bool change = zone && zone <= 2 && v->zone != zone;
    if (change)
        v->zone = zone;
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        PlayerPacket a = in[i], *old = &v->players[i];
        NetReward *r = &v->rewards[i];
        const ClassDef *c = content_class(a.class_id);
        const ItemDef *weapon = content_item(a.weapon);
        if (!a.id || !c || !weapon || weapon->slot != SLOT_WEAPON ||
            !class_can_use(c, weapon) ||
            a.x > REGION_WIDTH*16 || a.y > WORLD_END*16)
        {
            if (old->id) casino_leave(p, i);
            *old = (PlayerPacket){0};
            *r = (NetReward){0};
            memset(p->gifts[i],0,sizeof(p->gifts[i]));
            craft_leave(p,i);
            if (!a.id) // Elment, a helyére más jöhet
            {
                p->boxes[i] = (PieceBox){ 0 };
                p->ready[i] = false;
            }
            continue;
        }
        if (old->id != a.id)
        {
            if (!arrive(p, i, &a))
            {
                if (old->id) casino_leave(p, i);
                *old = (PlayerPacket){0};
                *r = (NetReward){0};
                continue;
            }
        }
        else
        {
            request[i] = party_newer(a.attack, old->attack) && a.zone == v->zone && !change;
            a.class_id = old->class_id;
            bool swap=a.revision!=old->revision && item_valid(&a.hand) &&
                      a.hand.base_id==a.weapon && a.hand.rarity==a.quality &&
                      weapon->min_level<=r->progress.level && a.hand.level<=r->progress.level &&
                      class_can_use(content_class(old->class_id),weapon);
            if(!swap) a.weapon=old->weapon;
            else
            {
                r->rarity=a.quality;
                p->weapons[i]=a.hand;
                r->charge=r->echo=r->pulse=0;
            }
            bool refresh=swap || a.vow!=old->vow || memcmp(a.gear,old->gear,sizeof(a.gear));
            *old = a;
            if(refresh) equip(p,i,false);
        }
        r->heard=old->attack;
        hand_over(p,i);
        if (change || !active(v,i) || !fighter_alive(&p->heroes[i]))
            r->echo = r->pulse = r->charge = 0;
        else
            echo_tick(p,i);
        if (r->potion_wait) --r->potion_wait;
        if (r->evade && !--r->evade) butt(p,i);
        if (r->flash) --r->flash;
        if (p->cooldown[i]) --p->cooldown[i];
        if (p->dodge[i]) --p->dodge[i];
        if (p->fury[i]) --p->fury[i];
        if (p->since[i] < 1000) ++p->since[i];
        skillbar_update(&p->bars[i]);
        fighter_update(&p->heroes[i]);
        if (fighter_alive(&p->heroes[i])) r->lift = 0;
        else fallen(p,i);
    }
    int guide=0, area=choose_hall(p,&guide);
    if(change || area!=p->area) {
        if(p->area>=0)
            for(int m=0;m<WAVE_COUNT;m++) party_remove_mob(p,m);
        if(change) for(int m=0;m<BOSS;m++) party_remove_mob(p,m);
        if(change) { camps_reset(p); events_reset(p); waves_reset(p); mafia_reset(p, false); }
        p->area=area;
        p->calm=0;
        v->wave=v->respawn=0;
        v->hall=(HallView){0};
        tricks_reset(p);
        camps_tick(p,area>=0);
        v->trial=(TrialView){.mode=area>=0?wish(v,guide):TRIAL_NONE};
        if(area>=0) { grades_enter(p); begin_wave(p,guide,0); }
        else grades_leave(p);
    }
    else if(area>=0) hall_run(p,guide);
    camps_tick(p,p->area>=0);
    events_tick(p);
    waves_tick(p);
    mafia_tick(p);
    stack_tick(p);
    tavern_tick(p);
    casino_tick(p);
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
    tame_guard(p);
    elements_tick(p);
    traits_tick(p);
    bool chanting = trial_tick(p);
    for (int j = 0; j < MOB_COUNT; ++j)
    {
        ArenaMob *m = &v->mobs[j];
        if (!m->hp)
            continue;
        if (p->combo[j]) --p->combo[j];
        fighter_update(&p->enemy[j]);
        if (j!=BOSS && (feat_cling(p,j) || fighter_alive(&p->enemy[j])) && !(chanting && j==0))
            mob_tick(p,j);
        m->hp = p->enemy[j].hp;
        if (!m->hp) talents_kill(p,j,party_blast);
        show_state(p,j);
        if (!m->hp)
        {
            m->warning = 0;
            powers_kill(p,j);
            boons_kill(p,j);
            trait_death(p,j);
            grudge_killed(p,j);
            grades_kill(p,j);
            tame_killed(p,j);
            reward_party(p,j);
            camps_killed(p,j);
            corpse_add(p,j);
        }
    }
    if (p->area>=0) hall_settle(p);
    powers_tick(p);
    boons_tick(p);
    grades_tick(p);
    craft_tick(p);
    corpse_tick(p);
    search_tick(p);
    pals_tick(p);
    pets_tick(p);
    tame_tick(p);
    talents_tick(p,party_blast);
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
