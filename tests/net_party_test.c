#include "net_party.h"
#include "net_split.h"
#include <string.h>
#include "world.h"
#include "regions.h"
#include <assert.h>
#include <stdio.h>

static void split_test(void)
{
    HostPacket whole, copy;
    uint8_t state[HOST_WIRE_SIZE], back[HOST_WIRE_SIZE];
    for(unsigned i=0;i<sizeof(whole);i++) ((uint8_t *)&whole)[i]=i*7+i/256;
    for(int i=0;i<NET_MAX_PLAYERS;i++) memset(whole.players[i].gear,0,sizeof(whole.players[i].gear));
    memset(&copy,0,sizeof(copy));
    party_pack(&whole,state);
    party_unpack(state,&copy);
    assert(!memcmp(&whole,&copy,sizeof(whole)));
    int size=sizeof(state),count=net_split_count(size);
    assert(count==2 && net_split_count(NET_PART_BYTES)==1);
    NetJoin join={0};
    NetPart part;
    // Az első állás egyik darabja elvész: abból nem lehet kész állás.
    net_split(state,size,65535,0,&part);
    assert(!net_join_part(&join,&part,size));
    for(int i=0;i<count;i++)
    {
        net_split(state,size,0,i,&part);
        assert(net_join_part(&join,&part,size)==(i==count-1));
        assert(!net_join_part(&join,&part,size)); // Ismétlés
    }
    memcpy(back,join.data,size);
    assert(!memcmp(back,state,size));
    part.part=7;
    assert(!net_join_part(&join,&part,size));
    part.part=0; part.count=9;
    assert(!net_join_part(&join,&part,size));
}

int main(void)
{
    split_test();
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
    assert(sanctuary(habitat(148,43)) && sanctuary(habitat(28,ROOM_SPOT)));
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
    // Minden szál végigvihető, de csak elvállalva számít bármi.
    Journal journal={0};
    for(int i=0;i<LINES;i++)
    {
        int steps=0;
        for(const Quest *q;(q=journal_current(&journal,i));steps++)
        {
            int32_t x=q->x*FX_ONE+FX_ONE/2,z=q->z*FX_ONE+FX_ONE/2;
            assert(q->story && q->goal && q->count && q->xp && q->x<REGION_WIDTH);
            assert(!q->mob || q->mob==KILL_ANY || content_mob(q->mob));
            if(!q->mob) {
                // A célhoz oda is lehet állni.
                world_push_out(&x,&z,FX(0.25));
                assert(fx_length(x-q->x*FX_ONE,z-q->z*FX_ONE)<FX(3));
            }
            journal_update(&journal,q->x*16,q->z*16,q->mob,1);
            assert(!journal.count[i] && !journal_claim(&journal,i));
            assert(journal_take(&journal,i) && !journal_take(&journal,i));
            if(q->squad) {
                journal_update(&journal,q->x*16,q->z*16,q->mob,0);
                assert(!journal.count[i]);
            }
            for(int j=0;j<q->count;j++) {
                assert(!journal_ready(&journal,i));
                journal_update(&journal,q->x*16,q->z*16,q->mob==KILL_ANY?MOB_WOLF:q->mob,1);
            }
            assert(journal_claim(&journal,i)==q && !journal_claim(&journal,i));
        }
        assert(steps>=4 && !journal_take(&journal,i));
    }
    // A két szomszédos csarnok pontjai szabadok, és a feladat körei elérhetők.
    for(int k=0;k<HALL_COUNT;k++)
        for(int goal=GOAL_RUNES;goal<=GOAL_PLATES;goal++)
            for(int i=0;i<HALL_POINTS;i++) {
                int dx,dz;
                hall_point(goal,i,&dx,&dz);
                int32_t x=(32*k+12)*FX_ONE+dx*256,z=HALL_Z*FX_ONE+dz*256,a=x,b=z;
                world_push_out(&a,&b,FX(0.25));
                assert(fx_length(a-x,b-z)<FX(0.6));
            }
    NetParty party;
    party_init(&party, 42);
    PlayerPacket in[3] = {0};
    for (int i = 0; i < 3; ++i)
    {
        in[i].id = i + 1;
        in[i].class_id = CLASS_WARRIOR;
        in[i].weapon = ITEM_SWORD;
        in[i].x = 832;
        in[i].y = 744;
        in[i].zone = 1;
    }
    HostPacket *v = &party.view;
    party_tick(&party, in);
    int hp = v->hp;
    assert(v->mobs[0].x==784 && v->mobs[0].y==680);
    in[1].x=784; in[1].y=680;
    in[1].attack = 3;
    in[1].pet = 1;
    party_tick(&party, in);
    assert(v->hp < hp && v->players[1].pet);
    int hit_hp = v->hp;
    for (int i = 0; i < 30; ++i)
        party_tick(&party, in);
    assert(v->hp == hit_hp);
    in[0].zone = 2;
    ++in[1].attack;
    party_tick(&party, in);
    assert(v->zone == 2 && v->hp == hp);
    in[0].zone = 1;
    in[1].x=832; in[1].y=744;
    in[2].zone = 2;
    party_tick(&party, in);
    for (int kill = 1; kill <= 30; ++kill)
    {
        for (int i = 0; i < 1000 && v->hp; ++i)
        {
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
            if (i % 20 == 0)
                ++in[0].attack;
            party_tick(&party, in);
        }
        assert(!v->hp && v->respawn == 60);
        assert(v->rewards[1].kills == (kill < 3 ? kill : 3));
        assert(v->rewards[2].kills == 0 && !v->rewards[2].progress.xp);
        assert(v->rewards[0].progress.xp == v->rewards[1].progress.xp);
        if (kill == 1)
            assert(v->rewards[1].progress.xp > 0);
        for (int i = 0; i < 60; ++i)
            party_tick(&party, in);
        assert(v->hp == hp);
    }
    for (int i = 0; i < 2; ++i)
        assert(v->rewards[i].drops && item_valid(&v->rewards[i].last_drop));
    in[1].id = 4;
    party_tick(&party, in);
    assert(!v->rewards[1].kills && !v->rewards[1].drops);
    in[1].class_id = 255;
    party_tick(&party, in);
    assert(!v->players[1].id);
    for (int c=0;c<content_class_count;c++)
    {
        int id = content_classes[c].id;
        assert(arena_weapon(id,0) && arena_weapon(id,1));
        for (int j=0;j<4;j++)
        {
            party_init(&party,42);
            PlayerPacket solo[3] = {{.id=1,.class_id=id,.zone=2,.weapon=arena_weapon(id,j%2),.x=40,.y=30}};
            party_tick(&party,solo);
            assert(v->mobs[2].hp && v->rewards[0].progress.level==10);
            solo[0].x=v->mobs[0].x; solo[0].y=v->mobs[0].y;
            int mana = v->rewards[0].mana;
            solo[0].action = X_SKILL+j;
            ++solo[0].attack;
            party_tick(&party,solo);
            assert(v->rewards[0].mana < mana && v->rewards[0].cooldown[j]);
        }
    }
    party_init(&party,42);
    PlayerPacket solo[3] = {{.id=1,.class_id=CLASS_MAGE,.zone=2,.weapon=ITEM_AXE,.x=832,.y=744}};
    party_tick(&party,solo);
    assert(!v->players[0].id);
    solo[0].weapon = ITEM_STAFF;
    party_tick(&party,solo);
    solo[0].x=832; solo[0].y=840;
    solo[0].action = X_SKILL;
    solo[0].attack++;
    int mana = v->rewards[0].mana;
    party_tick(&party,solo);
    assert(v->rewards[0].mana==mana && !v->rewards[0].cooldown[0]);
    // Nyolc teljes hullám. A karakter mindig a legközelebbi élő célpontra lép.
    for (int w=ITEM_SWORD;w<=ITEM_MACE;w++)
    {
        int cls = w<=ITEM_AXE ? CLASS_WARRIOR : w<=ITEM_DAGGER ? CLASS_HUNTER :
                  w<=ITEM_WAND ? CLASS_MAGE : CLASS_WARDEN;
        party_init(&party,123+w);
        solo[0] = (PlayerPacket){.id=1,.class_id=cls,.zone=2,.weapon=w,.x=220*16,.y=ROOM_SPOT*16};
        party_tick(&party,solo);
        int pulses=0, waves=0, prev=0;
        for (int frame=0;frame<60000 && waves<8;frame++)
        {
            for (int m=0;m<WAVE_COUNT;m++)
                if (v->mobs[m].hp)
                {
                    solo[0].x=v->mobs[m].x;
                    solo[0].y=v->mobs[m].y;
                    break;
                }
            ++solo[0].attack;
            party_tick(&party,solo);
            if (v->respawn==60) waves++;
            if (v->rewards[0].pulse==10) pulses++;
            assert(v->rewards[0].rarity>=prev);
            prev=v->rewards[0].rarity;
        }
        assert(waves==8 && pulses>0);
        assert(item_valid(&party.weapons[0]) && party.weapons[0].base_id==w);
    }
    int tx=156,tz=ROOM_SPOT;
    waypoint(52,44,&tx,&tz);
    assert(tx==94 && tz==44);
    tx=156; tz=ROOM_SPOT;
    waypoint(134,44,&tx,&tz);
    assert(tx==198 && tz==44);
    tx=156; tz=ROOM_SPOT;
    waypoint(230,44,&tx,&tz);
    assert(tx==244 && tz==43);
    // Végigvisz minden csarnokot: feladat, őrség, főellenség, jutalom.
    for(int d=0;d<HALL_COUNT;d++) {
        static const int top[]={18,23,28,21,25,30,20,24,50};
        int cx=(32*d+12)*16, cz=HALL_Z*16;
        assert(inner_gate(32*d+12,HALL_Z)==HALL_GATE+d*2);
        party_init(&party,111+d);
        memset(solo,0,sizeof(solo));
        solo[0]=(PlayerPacket){.id=1,.class_id=CLASS_MAGE,.zone=2,
            .weapon=ITEM_STAFF,.x=cx,.y=cz+120,.amulet=ITEM_COAL,.ring=ITEM_STAR};
        party_tick(&party,solo);
        if(hall_players(d)>1) {
            // Egyedül el sem indul.
            for(int t=0;t<600;t++) party_tick(&party,solo);
            assert(v->hall.goal==GOAL_WAIT && !v->mobs[0].hp && !v->wave);
            solo[1]=solo[0];
            solo[1].id=2;
            party_tick(&party,solo);
        }
        party.heroes[0].mana=0;
        solo[0].action=EVADE;
        ++solo[0].attack;
        party_tick(&party,solo);
        assert(v->rewards[0].evade==24 && v->rewards[0].mana==8);
        for(int w=0;w<2;w++) {
            assert(v->wave==w && v->mobs[0].hp && v->hall.goal==hall_goal(d,w));
            // Feladat nélkül a megölt őrség újra feláll, és nem nyílik tovább.
            for(int m=0;m<3;m++) party.enemy[m].hp=0;
            for(int t=0;t<260;t++) party_tick(&party,solo);
            if(v->hall.goal!=GOAL_NONE) assert(v->wave==w && v->mobs[0].hp);
            for(int t=0;t<3000 && v->wave==w;t++) {
                int point=v->hall.goal==GOAL_RUNES?v->hall.order>>(v->hall.done*2)&3:t/20%HALL_POINTS;
                for(int i=0;i<2;i++) {
                    int dx,dz;
                    hall_point(v->hall.goal,v->hall.goal==GOAL_PLATES?i:point,&dx,&dz);
                    solo[i].x=cx+dx; solo[i].y=cz+dz;
                    party.heroes[i].hp=party.heroes[i].stats.value[STAT_HP];
                }
                for(int m=0;m<3;m++) party.enemy[m].hp=0;
                party_tick(&party,solo);
            }
            assert(v->wave==w+1);
        }
        assert(v->mobs[0].kind==MOB_MOTHER+d && !v->mobs[1].hp);
        assert(v->mobs[0].level>=content_mob(MOB_MOTHER+d)->min_level && v->mobs[0].level<=top[d]);
        solo[0].x=solo[1].x=cx; solo[0].y=solo[1].y=cz+120;
        if(d>=6) {
            // A segítői védik, haláluk után újra sebezhető.
            party.enemy[0].hp=v->mobs[0].max_hp*3/5;
            party_tick(&party,solo); party_tick(&party,solo);
            assert(v->hall.shield && v->mobs[1].hp && v->mobs[2].hp);
            party.enemy[1].hp=party.enemy[2].hp=0;
            for(int t=0;t<4;t++) party_tick(&party,solo);
            assert(!v->hall.shield);
        }
        party.enemy[0].hp=0;
        for(int t=0;t<120;t++) party_tick(&party,solo);
        assert(v->wave==3 && !v->respawn && !v->hp);
        int got=v->rewards[0].last_drop.base_id;
        // Az ékszerek után a mágus saját fegyvere jön, a végén egyedi.
        if(d<6) assert(got==(d<3?ITEM_ROOT+d:ITEM_ORB));
        else assert(item_unique(got) && class_can_use(content_class(CLASS_MAGE),content_item(got)));
        assert(item_valid(&v->rewards[0].last_drop));
        assert(hall_players(d)==1 || v->bond>=10);
        solo[0].x=solo[1].x=52*16; solo[0].y=solo[1].y=44*16;
        party_tick(&party,solo);
        assert(!v->wave && v->hall.goal==GOAL_NONE);
    }
    memset(solo,0,sizeof(solo));
    // Új fegyverek: hatótáv, harmadik ütés és mellékhatás.
    for(int w=ITEM_SPEAR;w<=ITEM_HAMMER;w++) {
        int cls=CLASS_WARRIOR+w-ITEM_SPEAR;
        int range=w==ITEM_SPEAR?40:w==ITEM_HAMMER?20:70;
        party_init(&party,77+w);
        solo[0]=(PlayerPacket){.id=1,.class_id=cls,.zone=2,.weapon=w,.x=220*16,.y=ROOM_SPOT*16};
        party_tick(&party,solo);
        assert(v->players[0].id && weapon_family(w)<=ITEM_MACE);
        party.enemy[1].hp=party.enemy[2].hp=0;
        party.enemy[0].stats.value[STAT_HP]=party.enemy[0].hp=v->mobs[0].max_hp=30000;
        party.heroes[0].hp=party.heroes[0].stats.value[STAT_HP]/2;
        party.heroes[0].mana=0;
        int half=party.heroes[0].hp;
        for(int hit=0;hit<3;hit++) {
            solo[0].x=v->mobs[0].x;
            solo[0].y=v->mobs[0].y+range;
            ++solo[0].attack;
            int before=party.enemy[0].hp;
            party_tick(&party,solo);
            assert(party.enemy[0].hp<before);
            for(int t=0;t<20;t++) { party.enemy[0].statuses[STATUS_STUN]=(StatusEffect){0,2}; party_tick(&party,solo); }
        }
        if(w==ITEM_ORB) assert(party.heroes[0].mana>=14);
        if(w==ITEM_TOTEM) assert(party.heroes[0].hp>half);
        if(w==ITEM_CHAKRAM) assert(party.enemy[0].statuses[STATUS_POISON].frames_left);
        if(w==ITEM_HAMMER) assert(party.heroes[0].statuses[STATUS_GUARD].frames_left);
    }
    // Minden csapásnál van biztos hely, és nem mindenhol az.
    for(int k=0;k<HALL_COUNT;k++) {
        party_init(&party,9+k);
        int cx=(32*k+12)*16, cz=HALL_Z*16;
        for(int i=0;i<2;i++)
            solo[i]=(PlayerPacket){.id=1+i,.class_id=CLASS_WARRIOR,.zone=2,.weapon=ITEM_SWORD,.x=cx,.y=cz+40};
        party_tick(&party,solo);
        assert(party.open);
        int seen=0;
        for(int t=0;t<24;t++) {
            v->wave=2;
            v->mobs[0]=(ArenaMob){.hp=t<8?300:100,.max_hp=300,.x=cx,.y=cz-40,.kind=MOB_MOTHER+k};
            assert(hall_windup(&party)>30);
            int safe=0,bad=0;
            for(int z=-170;z<=170;z+=10)
                for(int x=-170;x<=170;x+=10)
                    if(blow_hits(&v->hall,0,-40,x,z)) ++bad; else ++safe;
            assert(safe>20 && bad>20);
            seen|=1<<v->hall.blow;
            if(v->hall.blow==BLOW_SOAK) {
                // Egy ember kevés: mindkettőt elüti. Ketten együtt túlélik.
                for(int both=0;both<2;both++) {
                    HallView keep=v->hall;
                    for(int i=0;i<2;i++) party.heroes[i].hp=party.heroes[i].stats.value[STAT_HP]=5000;
                    v->players[0].x=cx+v->hall.spots[0][0]*2; v->players[0].y=cz+v->hall.spots[0][1]*2;
                    v->players[1].x=both?v->players[0].x:cx; v->players[1].y=both?v->players[0].y:cz+100;
                    party.enemy[0].stats.value[STAT_ATTACK]=500; party.enemy[0].level=10;
                    hall_strike(&party);
                    int lost=5000-party.heroes[1].hp;
                    static int alone;
                    if(both) assert(lost<alone/2); else alone=lost;
                    v->hall=keep;
                }
            }
        }
        assert(__builtin_popcount(seen)>=3);
    }
    // Csapat: közös XP-előny, kötelék, felsegítés, bolt és kovács.
    party_init(&party,5);
    memset(solo,0,sizeof(solo));
    for(int i=0;i<2;i++)
        solo[i]=(PlayerPacket){.id=1+i,.class_id=CLASS_WARRIOR,.zone=2,.weapon=ITEM_SWORD,.x=832,.y=744};
    party_tick(&party,solo);
    party.enemy[0].hp=0;
    party_tick(&party,solo);
    assert(v->bond==1 && bond_level(9)==0 && bond_level(10)==1 && bond_level(999)==BOND_LEVELS);
    party.heroes[1].hp=0;
    for(int m=0;m<3;m++) party.enemy[m].hp=0;
    for(int t=0;t<LIFT_FRAMES+2;t++) { for(int m=0;m<3;m++) party.enemy[m].hp=0; party_tick(&party,solo); }
    assert(party.heroes[1].hp>0 && party.heroes[1].hp<party.heroes[1].stats.value[STAT_HP]/2);
    v->rewards[0].garas=UPGRADE_PRICE(0)+DRINK_PRICE+3;
    int rank=v->rewards[0].rarity;
    if(rank==0) {
        solo[0].action=UPGRADE; ++solo[0].attack; party_tick(&party,solo);
        assert(v->rewards[0].rarity==1 && v->rewards[0].garas<UPGRADE_PRICE(0));
        solo[0].action=BUY_DRINK;
        for(int t=0;t<3;t++) { ++solo[0].attack; party_tick(&party,solo); }
        assert(v->rewards[0].potions==6);
    }
    solo[0].action=ACCEPT+LINE_MAIN; ++solo[0].attack; party_tick(&party,solo);
    assert(journal_taken(&v->rewards[0].journal,LINE_MAIN) && !journal_taken(&v->rewards[1].journal,LINE_MAIN));
    for(int i=0;i<content_item_count;i++)
        if(content_items[i].slot==SLOT_WEAPON && content_items[i].id>ITEM_MACE)
            assert(weapon_perk(content_items[i].id)->perk && weapon_perk(content_items[i].id)->text);
    puts("A három játékos hálózati szabálypróbája sikerült.");
}
