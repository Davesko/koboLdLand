#include "net_party.h"
#include "net_split.h"
#include <string.h>
#include "world.h"
#include "regions.h"
#include <assert.h>
#include <stdio.h>

static void split_test(void)
{
    HostPacket state, back;
    for(unsigned i=0;i<sizeof(state);i++) ((uint8_t *)&state)[i]=i*7+i/256;
    int size=sizeof(state),count=net_split_count(size);
    assert(count>1 && count<=3 && net_split_count(NET_PART_BYTES)==1);
    NetJoin join={0};
    NetPart part;
    // Az első állás egyik darabja elvész: abból nem lehet kész állás.
    net_split(&state,size,65535,0,&part);
    assert(!net_join_part(&join,&part,size));
    for(int i=0;i<count;i++)
    {
        net_split(&state,size,0,i,&part);
        assert(net_join_part(&join,&part,size)==(i==count-1));
        assert(!net_join_part(&join,&part,size)); // Ismétlés
    }
    memcpy(&back,join.data,size);
    assert(!memcmp(&back,&state,size));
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
        solo[0] = (PlayerPacket){.id=1,.class_id=cls,.zone=2,.weapon=w,.x=3520,.y=2400};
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
            for(int t=0;t<90;t++) party_tick(&party,solo);
        }
        assert(v->wave==3 && !v->respawn && !v->hp);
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
                for(int t=0;t<92;t++) party_tick(&party,solo);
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
