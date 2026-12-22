#include "net_party.h"
#include "wire.h"
#include <string.h>
#include <stdlib.h>
#include "world.h"
#include "regions.h"
#include <assert.h>
#include <stdio.h>

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[3];

static void tick(int frames)
{
    while (frames-- > 0)
        party_tick(&party, in);
}

static void press(int i, int action)
{
    in[i].action = action;
    ++in[i].attack;
    tick(1);
}

static void join(int i, int cls, int weapon, int x, int y)
{
    in[i] = (PlayerPacket){.id=i+1, .class_id=cls, .zone=2, .weapon=weapon, .x=x, .y=y};
}

static int64_t far(int x, int y, int a, int b)
{
    return (int64_t)(x-a)*(x-a) + (int64_t)(y-b)*(y-b);
}

// A táborhoz lép, és visszaadja a csoportját.
static int visit(int camp, int dx)
{
    in[0].x = camp_at(camp)->x*16 + dx;
    in[0].y = camp_at(camp)->z*16;
    tick(8);
    for (int g = 0; g < GROUP_COUNT; g++)
        if (party.camps.active[g] == camp) return g;
    assert(!"Nem ébredt fel a tábor");
    return -1;
}

static void test_camps(void)
{
    assert(camp_count() > 60);
    for (int c = 0; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        assert(!sanctuary(a->area) && resident(a->area,0));
        for (int o = 0; o < c; o++)
            assert(far(a->x,a->z,camp_at(o)->x,camp_at(o)->z) >= 7*7);
    }
    memset(in, 0, sizeof(in));
    party_init(&party, 9);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    int camp = camp_count() / 2;
    // Messziről nézve a helyükön maradnak, és járőröznek.
    int g = visit(camp, 9*16), m = g*GROUP_SIZE, moved = 0;
    ArenaMob first = v->mobs[m];
    assert(first.hp && first.kind == resident(camp_at(camp)->area,0));
    for (int f = 0; f < 60*120; f++)
    {
        tick(1);
        for (int k = 0; k < GROUP_SIZE; k++)
        {
            const ArenaMob *a = &v->mobs[m+k];
            assert(party.camps.active[g] == camp && a->hp);
            assert(far(a->x,a->y,camp_at(camp)->x*16,camp_at(camp)->z*16) < 90*90);
            moved += a->x != first.x;
        }
        assert(v->rewards[0].hp == v->rewards[0].max_hp || f > 600);
        if (party.minds[m].state != MOB_PATROL) break; // Arra sétált és észrevett
    }
    assert(moved > 0);
    // Biomhatáron átlépve sem tűnnek el.
    uint8_t before = party.camps.active[g];
    in[0].x += 48; tick(20); in[0].x -= 96; tick(20);
    assert(party.camps.active[g] == before);

    // Közelről az egész csapat támad, elfutva hazamennek és meggyógyulnak.
    party_init(&party, 9);
    g = visit(camp, 40); m = g*GROUP_SIZE;
    tick(5);
    assert(party.minds[m].state == MOB_HUNT && party.minds[m+1].state == MOB_HUNT);
    assert(party_in_fight(&party, 0));
    party.enemy[m].hp /= 2;
    in[0].x += 16*16;
    tick(3);
    assert(party.minds[m].state == MOB_RETURN);
    tick(60*12);
    // (Ahova futott, ott másik csapat is lehet, ezért csak ezt nézi.)
    for (int k = 0; k < GROUP_SIZE; k++) assert(party.minds[m+k].state == MOB_PATROL);
    assert(v->mobs[m].hp == v->mobs[m].max_hp);
    assert(far(v->mobs[m].x,v->mobs[m].y,party.minds[m].home_x,party.minds[m].home_y) < 60*60);

    // A legyőzött nem jön vissza a szemünk láttára, csak ha nem látjuk.
    for (int k = 0; k < GROUP_SIZE; k++) party.enemy[m+k].hp = 0;
    tick(2);
    assert(party.camps.dead[camp] == 7);
    for (int t = 0; t < CAMP_RESPAWN*60 + 600; t += 60)
    {
        tick(60);
        for (int o = 0; o < GROUP_COUNT; o++) assert(party.camps.active[o] != camp || !v->mobs[o*GROUP_SIZE].hp);
    }
    in[0].x = 250*16; in[0].y = 40*16;
    tick(200);
    g = visit(camp, 9*16);
    assert(v->mobs[g*GROUP_SIZE].hp);
    // Ha csak egyet győztünk le és elmentünk, az az egy hiányzik.
    party.enemy[g*GROUP_SIZE].hp = 0;
    tick(2);
    in[0].x = 250*16; in[0].y = 40*16;
    tick(200);
    g = visit(camp, 9*16);
    assert(!v->mobs[g*GROUP_SIZE].hp && v->mobs[g*GROUP_SIZE+1].hp);
}

static int quiet_mob(void)
{
    // Egyetlen, mozdulatlan célpont a méréshez.
    int g = visit(camp_count()/2, 20), m = g*GROUP_SIZE;
    for (int k = 0; k < BOSS; k++) if (k != m) party_remove_mob(&party, k);
    party.enemy[m].stats.value[STAT_HP] = party.enemy[m].hp = 30000;
    v->mobs[m].hp = v->mobs[m].max_hp = 30000;
    fighter_add_status(&party.enemy[m], STATUS_STUN, 0, 30000);
    in[0].x = v->mobs[m].x; in[0].y = v->mobs[m].y;
    return m;
}

static int damage(int m, int action, int wait)
{
    int hp = party.enemy[m].hp;
    party.since[0] = 200;
    party.cooldown[0] = 0;
    memset(party.bars[0].cooldown, 0, sizeof(party.bars[0].cooldown));
    party.heroes[0].mana = party.heroes[0].stats.value[STAT_MANA];
    press(0, action);
    tick(wait);
    return hp - party.enemy[m].hp;
}

static void test_combat(void)
{
    memset(in, 0, sizeof(in));
    party_init(&party, 21);
    join(0, CLASS_MAGE, ITEM_STAFF, 0, 0);
    int m = quiet_mob();

    // Az időzítés számít: gyenge, nagy, tökéletes.
    int sum[3] = {0};
    for (int i = 0; i < 40; i++)
    {
        sum[0] += damage(m, BASIC, 14);
        sum[1] += damage(m, HEAVY, 14);
        sum[2] += damage(m, PERFECT, 14);
    }
    assert(sum[1] > sum[0]*2 && sum[2] > sum[1]*5/4);
    // Töltés nélkül nincs nagy ütés.
    int casts = v->rewards[0].casts;
    party.cooldown[0] = 0; party.since[0] = 0;
    press(0, PERFECT);
    assert(v->rewards[0].casts == casts);

    // A lövedék odaér, és csak akkor sebez.
    in[0].x += 90;
    party.cooldown[0] = 0;
    int hp = party.enemy[m].hp;
    press(0, BASIC);
    assert(v->rewards[0].fly > 3 && v->rewards[0].aim == m+1 && party.enemy[m].hp == hp);
    tick(v->rewards[0].fly);
    assert(party.enemy[m].hp < hp);

    // Ráépülés: a meteor a lassított célponton nagyobbat robban, és elhasználja.
    in[0].aim_x = v->mobs[m].x; in[0].aim_y = v->mobs[m].y;
    int plain = 0, combo = 0;
    for (int i = 0; i < 20; i++)
    {
        plain += damage(m, L_SKILL, 40); // Meteor
        fighter_add_status(&party.enemy[m], STATUS_SLOW, 50, 600);
        party.owner[m][STATUS_SLOW] = 0;
        int events = v->rewards[0].events;
        combo += damage(m, L_SKILL, 40);
        assert(v->rewards[0].events != events && v->rewards[0].event == EVENT_COMBO);
        assert(!party.enemy[m].statuses[STATUS_SLOW].frames_left);
    }
    assert(combo > plain*3/2);
    // A térképen máshova célozva nem találja el.
    in[0].aim_x = in[0].x + 100; in[0].aim_y = in[0].y;
    assert(damage(m, L_SKILL, 40) == 0 && v->rewards[0].aim == 0);

    // Csapatkombó: a társ hatására építve mindketten füstöt kapnak.
    join(1, CLASS_HUNTER, ITEM_BOW, in[0].x, in[0].y);
    tick(1);
    fighter_add_status(&party.enemy[m], STATUS_SLOW, 50, 600);
    party.owner[m][STATUS_SLOW] = 1;
    party.heroes[1].mana = 0;
    in[0].aim_x = v->mobs[m].x; in[0].aim_y = v->mobs[m].y;
    damage(m, L_SKILL, 40);
    assert(v->rewards[0].event == EVENT_TEAM && v->rewards[1].event == EVENT_TEAM);
    assert(party.heroes[1].mana > 0);
    in[1] = (PlayerPacket){0};

    // A befogott célpontot üti, akkor is, ha más közelebb van.
    party_add_mob(&party, m+1, MOB_SLIME, 5, in[0].x, in[0].y);
    fighter_add_status(&party.enemy[m+1], STATUS_STUN, 0, 30000);
    in[0].lock = m+1;
    int near_hp = party.enemy[m+1].hp;
    assert(damage(m, BASIC, 14) > 0 && party.enemy[m+1].hp == near_hp);
    in[0].lock = 0;
    assert(damage(m, BASIC, 14) == 0 && party.enemy[m+1].hp < near_hp);
    party_remove_mob(&party, m+1);

    // Tökéletes kitérés és félbeszakítás.
    party.enemy[m].statuses[STATUS_STUN] = (StatusEffect){0};
    in[0].x = v->mobs[m].x; in[0].y = v->mobs[m].y;
    for (int f = 0; f < 600 && v->mobs[m].warning != 5; f++) tick(1);
    assert(v->mobs[m].warning == 5);
    party.heroes[0].mana = 0;
    hp = party.heroes[0].hp;
    press(0, EVADE);
    tick(6);
    assert(party.heroes[0].hp == hp && v->rewards[0].event == EVENT_DODGE && party.heroes[0].mana > 0);
    for (int f = 0; f < 900 && v->mobs[m].warning != 20; f++) { party.heroes[0].hp = hp; tick(1); }
    in[0].x += 60; // Még hatótávon belül lő
    party.cooldown[0] = 0; party.since[0] = 60;
    press(0, PERFECT);
    tick(9);
    assert(v->rewards[0].event == EVENT_BREAK && !v->mobs[m].warning);
}

static void test_study(void)
{
    memset(in, 0, sizeof(in));
    party_init(&party, 4);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 52*16, 44*16);
    tick(1);
    NetReward *r = &v->rewards[0];
    assert(r->bar[0] && r->bar[3] && r->rank[0] == 1);
    press(0, LEARN+4); // Roham: a Pajzs ág második foka
    assert(r->rank[4] == 1);
    press(0, LEARN+6);
    assert(!r->rank[6]); // Elfogyott a pont
    press(0, EQUIP + 0*SKILL_NODES + 4);
    assert(r->bar[0] == SKILL_CHARGE);
    press(0, RESPEC);
    assert(!r->bar[0] && !r->rank[0]);
    press(0, LEARN+1);
    assert(!r->rank[1]);
    press(0, LEARN+6);
    assert(r->rank[6] == 1 && r->bar[0] == SKILL_SUNDER);
    // Harcban nem lehet.
    visit(camp_count()/2, 30);
    tick(5);
    press(0, RESPEC);
    assert(r->rank[6] == 1);
}

static void test_wire(void)
{
    HostPacket a, b;
    memset(&b, 0, sizeof(b));
    for (unsigned i = 0; i < sizeof(a); i++) ((uint8_t *)&a)[i] = rand();
    WirePacket w;
    assert(sizeof(w) <= WIRE_LIMIT);
    for (int part = WIRE_PARTS-1; part >= 0; part--)
    {
        wire_pack(&a, part, &w);
        assert(wire_unpack(&w, &b) && b.sequence == a.sequence);
    }
    assert(!memcmp(&a, &b, sizeof(a)));
    w.part = WIRE_PARTS;
    assert(!wire_unpack(&w, &b));
}

int main(void)
{
    world_init();
    assert(world_width()==REGION_WIDTH);
    for(int i=0;i<gate_count;i++)
    {
        const Passage *gate=&gates[i];
        int32_t x=gate->tx*FX_ONE+FX_ONE/2, z=gate->tz*FX_ONE+FX_ONE/2;
        assert(world_stream(x,z,25)==0);
        world_push_out(&x,&z,FX(0.25));
        assert(near_gate(x>>12,z>>12)==&gates[i^1]);
        assert(world_ground(x>>12,z>>12)!=GROUND_WATER);
    }
    assert(resident(habitat(108,44),0)==MOB_REEF_CRAB);
    assert(resident(habitat(172,44),2)==MOB_LAVA_GIANT);
    assert(resident(habitat(260,44),2)==MOB_WARDEN_ICE);
    assert(sanctuary(habitat(148,43)) && sanctuary(habitat(28,150)));
    for(int z=0;z<OUTDOOR_DEPTH;z+=8)
        for(int x=0;x<REGION_WIDTH;x+=8)
        {
            assert(!world_stream(x*FX_ONE,z*FX_ONE,25));
            assert(world_chunk(x/8,z/8));
            for(int j=0;j<8;j++)
                for(int k=0;k<8;k++)
                    assert(world_ground(x+k,z+j)<=GROUND_BRIDGE);
        }
    assert(party_newer(0, 65535) && !party_newer(65535, 0));
    assert(!party_newer(7, 7) && party_newer(10, 7));
    assert(party_smooth(10, 11) == 11 && party_smooth(10, 9) == 9);
    assert(party_smooth(0, 8) == 4 && party_smooth(0, 100) == 100);
    Journal journal={0};
    assert(!journal_claim(&journal,0));
    journal_update(&journal,832,704,0);
    assert(journal_claim(&journal,0)==120 && !journal_claim(&journal,0));
    for(int i=0;i<3;i++) journal_update(&journal,0,0,MOB_SLIME);
    for(int i=0;i<2;i++) journal_update(&journal,0,0,MOB_WOLF);
    journal_update(&journal,68*16,44*16,0);
    assert(journal_claim(&journal,0)==420);
    assert(journal_claim(&journal,1)==250);
    assert(journal_claim(&journal,2)==300);
    journal_update(&journal,76*16,68*16,0);
    assert(journal_claim(&journal,1)==400);
    journal_update(&journal,68*16,4*16,0);
    for(int i=0;i<2;i++) journal_update(&journal,0,0,MOB_MINE_BRUTE);
    assert(journal_claim(&journal,2)==600);
    journal_update(&journal,832,704,0);
    assert(journal_claim(&journal,0)==900 && journal_claim(&journal,1)==800 && journal_claim(&journal,2)==500);
    for(int i=0;i<LINES;i++)
        for(int step=3;step<STAGES;step++)
        {
            const Quest *q=journal_current(&journal,i);
            assert(q && q->title && q->count);
            for(int j=0;j<q->count;j++) journal_update(&journal,q->x*16,q->z*16,q->mob);
            assert(journal_claim(&journal,i)==q->xp);
        }
    for(int i=0;i<LINES;i++) assert(!journal_current(&journal,i) && !journal_claim(&journal,i));
    test_camps();
    test_combat();
    test_study();
    test_wire();
    // Kintről, tábor mellől belépve is megvan a szoba első hulláma.
    memset(in, 0, sizeof(in));
    party_init(&party, 5);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    for (int start = 0; start < 8; start++)
    {
        visit(camp_count()/2, 9*16);
        assert(party.camps.active[0] >= 0);
        tick(start);
        in[0].x = 12*16; in[0].y = 151*16;
        tick(1);
        assert(v->wave == 0 && v->mobs[0].hp && v->mobs[2].hp);
        tick(40);
        assert(v->wave == 0 && !v->respawn && v->mobs[0].hp && v->mobs[2].hp);
    }
    // Három játékos: közös harc, külön jutalom.
    memset(in, 0, sizeof(in));
    party_init(&party, 42);
    int camp = camp_count()/2;
    for (int i=0;i<3;i++) join(i, CLASS_WARRIOR, ITEM_SWORD, camp_at(camp)->x*16, camp_at(camp)->z*16);
    in[2].x = 250*16; in[2].y = 40*16; // Messze van
    tick(8);
    for (int kill=0; kill<30; kill++)
    {
        int g=visit(camp,0), m=g*GROUP_SIZE;
        int xp=v->rewards[0].progress.xp, level=v->rewards[0].progress.level;
        for (int k=0;k<GROUP_SIZE;k++) party.enemy[m+k].hp=0;
        tick(1);
        assert(v->rewards[0].progress.xp!=(uint32_t)xp || v->rewards[0].progress.level!=level);
        assert(v->rewards[0].progress.xp==v->rewards[1].progress.xp);
        party.camps.dead[camp]=party.camps.timer[camp]=0;
        party.camps.active[g]=-1;
    }
    assert(v->rewards[1].kills==3 && !v->rewards[2].kills && !v->rewards[2].progress.xp);
    for (int i=0;i<2;++i)
        assert(v->rewards[i].drops && item_valid(&v->rewards[i].last_drop));
    in[1].id = 4;
    tick(1);
    assert(!v->rewards[1].kills && !v->rewards[1].drops);
    in[1].class_id = 255;
    tick(1);
    assert(!v->players[1].id);
    // Minden képesség elsüthető, és mind sebez vagy segít.
    PlayerPacket *solo = in;
    for (int n=0;n<content_skill_count;n++)
    {
        const SkillDef *s=&content_skills[n];
        memset(in,0,sizeof(in));
        party_init(&party,42);
        join(0,s->class_id,arena_weapon(s->class_id,n%2),0,0);
        assert(in[0].weapon);
        int m=quiet_mob();
        party.bars[0].id[0]=s->id;
        party.books[0].rank[skill_node(s)]=1;
        in[0].aim_x=in[0].x; in[0].aim_y=in[0].y;
        party.heroes[0].hp=1;
        int hp=party.enemy[m].hp, mana=party.heroes[0].mana;
        press(0,X_SKILL);
        assert(party.heroes[0].mana<mana && v->rewards[0].cooldown[0] && v->rewards[0].cast==s->id);
        tick(40);
        assert(s->target>=TARGET_SELF || party.enemy[m].hp<hp);
        assert(s->heal_pct==0 || party.heroes[0].hp>1);
    }
    memset(in,0,sizeof(in));
    party_init(&party,42);
    join(0,CLASS_MAGE,ITEM_AXE,832,744);
    tick(1);
    assert(!v->players[0].id);
    in[0].weapon = ITEM_STAFF;
    in[0].x=52*16; in[0].y=44*16;
    tick(1);
    int mana = v->rewards[0].mana;
    press(0,X_SKILL); // Nincs célpont: nem fogy a füst
    assert(v->rewards[0].mana==mana && !v->rewards[0].cooldown[0]);
    // A harmadik találat visszhangja minden fegyverrel működik.
    for (int w=ITEM_SWORD;w<=ITEM_MACE;w++)
    {
        int cls = w<=ITEM_AXE ? CLASS_WARRIOR : w<=ITEM_DAGGER ? CLASS_HUNTER :
                  w<=ITEM_WAND ? CLASS_MAGE : CLASS_WARDEN;
        memset(in,0,sizeof(in));
        party_init(&party,123+w);
        join(0,cls,w,0,0);
        int m=quiet_mob(), pulses=0, hp=party.enemy[m].hp;
        for (int f=0;f<600;f++)
        {
            in[0].x=v->mobs[m].x; in[0].y=v->mobs[m].y;
            press(0,BASIC);
            pulses+=v->rewards[0].pulse==10;
        }
        assert(pulses>3 && party.enemy[m].hp<hp);
    }
    int tx=156,tz=149;
    waypoint(52,44,&tx,&tz);
    assert(tx==94 && tz==44);
    tx=156; tz=149;
    waypoint(134,44,&tx,&tz);
    assert(tx==198 && tz==44);
    tx=156; tz=149;
    waypoint(230,44,&tx,&tz);
    assert(tx==244 && tz==43);
    for(int d=0;d<6;d++) {
        static const int rooms[]={60,124,188,12,44,76};
        static const int top[]={18,23,28,21,25,30};
        int cx=rooms[d];
        assert(room_gate(cx)==12+d*2);
        party_init(&party,111+d);
        solo[0]=(PlayerPacket){.id=1,.class_id=CLASS_MAGE,.zone=2,
            .weapon=ITEM_STAFF,.x=cx*16,.y=150*16,.amulet=ITEM_COAL,.ring=ITEM_STAR};
        party_tick(&party,solo);
        party.heroes[0].mana=0;
        solo[0].action=EVADE;
        ++solo[0].attack;
        party_tick(&party,solo);
        assert(v->rewards[0].evade==24 && v->rewards[0].mana==8);
        for(int w=0;w<3;w++) {
            assert(v->wave==w && v->mobs[0].hp);
            if(w==2) {
                assert(v->mobs[0].kind==MOB_MOTHER+d && !v->mobs[1].hp);
                assert(v->mobs[0].level>=content_mob(MOB_MOTHER+d)->min_level && v->mobs[0].level<=top[d]);
            }
            for(int m=0;m<3;m++) party.enemy[m].hp=0;
            party_tick(&party,solo);
            for(int t=0;t<91;t++) party_tick(&party,solo);
        }
        assert(v->wave==3 && !v->respawn && !v->mobs[0].hp);
        // Az ékszerek után a mágus saját fegyvere jön, nem más kaszté.
        assert(v->rewards[0].last_drop.base_id==(d<3?ITEM_ROOT+d:ITEM_ORB));
        assert(item_valid(&v->rewards[0].last_drop));
        solo[0].x=52*16; solo[0].y=44*16;
        party_tick(&party,solo);
        assert(!v->wave);
    }
    // Új fegyverek: hatótáv, harmadik ütés és mellékhatás.
    for(int w=ITEM_SPEAR;w<=ITEM_HAMMER;w++) {
        int cls=CLASS_WARRIOR+w-ITEM_SPEAR;
        int range=w==ITEM_SPEAR?40:w==ITEM_HAMMER?20:70;
        party_init(&party,77+w);
        solo[0]=(PlayerPacket){.id=1,.class_id=cls,.zone=2,.weapon=w,.x=3520,.y=2400};
        for(int t=0;t<20;t++) party_tick(&party,solo);
        int e=0; // A Harmadik Műszak csapata
        while(party.camps.active[e]!=camp_count()-1) e++;
        e*=GROUP_SIZE;
        assert(v->players[0].id && weapon_family(w)<=ITEM_MACE);
        party.enemy[e+1].hp=party.enemy[e+2].hp=0;
        party.enemy[e].stats.value[STAT_HP]=party.enemy[e].hp=v->mobs[e].max_hp=30000;
        party.heroes[0].hp=party.heroes[0].stats.value[STAT_HP]/2;
        party.heroes[0].mana=0;
        party_tick(&party,solo);
        int half=party.heroes[0].hp;
        for(int hit=0;hit<3;hit++) {
            solo[0].x=v->mobs[e].x;
            solo[0].y=v->mobs[e].y+range;
            ++solo[0].attack;
            int before=party.enemy[e].hp;
            for(int t=0;t<14;t++) party_tick(&party,solo); // Odaér a lövedék
            assert(party.enemy[e].hp<before);
            for(int t=0;t<12;t++) { party.enemy[e].statuses[STATUS_STUN]=(StatusEffect){0,2}; party_tick(&party,solo); }
        }
        if(w==ITEM_ORB) assert(party.heroes[0].mana>=14);
        if(w==ITEM_TOTEM) assert(party.heroes[0].hp>half);
        if(w==ITEM_CHAKRAM) assert(party.enemy[e].statuses[STATUS_POISON].frames_left);
        if(w==ITEM_HAMMER) assert(party.heroes[0].statuses[STATUS_GUARD].frames_left);
    }
    // A romvárak urai: van biztos hely, és aki rossz helyen áll, azt eltalálják.
    for(int d=3;d<6;d++)
        for(int safe=0;safe<2;safe++) {
            static const int rooms[]={12,44,76};
            int cx=rooms[d-3]*16, cz=ROOM_Z*16;
            party_init(&party,9+d);
            solo[0]=(PlayerPacket){.id=1,.class_id=CLASS_WARRIOR,.zone=2,.weapon=ITEM_SWORD,.x=cx,.y=cz+30};
            party_tick(&party,solo);
            for(int w=0;w<2;w++) {
                for(int m=0;m<3;m++) party.enemy[m].hp=0;
                for(int t=0;t<93;t++) party_tick(&party,solo);
            }
            assert(v->mobs[0].kind==MOB_TIDE+d-3);
            v->mobs[0].x=cx+20; v->mobs[0].y=cz-20;
            solo[0].x=cx+(d==5?(safe?-40:20):d==4?(safe?32:0):safe?20:-30);
            solo[0].y=cz+(d==5?(safe?40:0):d==4?32:safe?0:40);
            party_tick(&party,solo);
            party.target[0]=0;
            v->mobs[0].warning=1;
            v->mobs[0].x=cx+20; v->mobs[0].y=cz-20;
            int before=party.heroes[0].hp;
            party_tick(&party,solo);
            assert(safe ? party.heroes[0].hp>=before : party.heroes[0].hp<before);
        }
    puts("A három játékos hálózati szabálypróbája sikerült.");
}
