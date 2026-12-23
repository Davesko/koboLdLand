#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <nds.h>
#include "journal.h"
#include "nodes.h"
#include "world.h"
#include "ride.h"
#include "pets.h"
#include "effects.h"

void effects_dust(int32_t x,int32_t y,int32_t z) { (void)x; (void)y; (void)z; }
void effects_puff(int32_t x,int32_t y,int32_t z) { (void)x; (void)y; (void)z; }

static void tick(Hero *h,int held,int pressed)
{
    ride_update(h,&(Input){.held=held,.pressed=pressed},&(Camera){0});
}

int main(void)
{
    world_init();
    nodes_init();
    journal_init();
    for(int i=0;i<SKY_COUNT;i++)
    {
        SkyIsle p=sky_isles[i];
        int x=p.x*FX_ONE,z=p.z*FX_ONE,y=p.y*FX_ONE;
        assert(!world_stream(x,z,WORLD_ALL));
        assert(world_floor(x,z,y)==y);
        assert(world_floor(x,z,0)<y);
        assert(world_floor(x+FX(3.1),z,y)<y);
        for(int mount=5;mount<=7;mount++)
        {
            Hero h={.x=x,.y=y,.z=z};
            assert(!ride_mount(&h,mount));
            tick(&h,KEY_B,KEY_B);
            assert(h.aloft && h.pose.airborne);
            for(int j=0;j<20;j++) tick(&h,0,0);
            tick(&h,KEY_Y,KEY_Y);
            assert(!h.climb);
            for(int j=0;j<700;j++) tick(&h,KEY_B,0);
            assert(h.y==world_height(h.x,h.z)+FX(18) && h.y>y);
            for(int j=0;j<400 && h.aloft;j++) tick(&h,KEY_Y,0);
            assert(!h.aloft && h.y==y && !h.vy);
            tick(&h,0,0);
            assert(h.mount==mount && h.y==y);
        }
    }
    // Fák, házak és dombok közt repülve sem ugrik a magasság, a talajba sem merül.
    int32_t x=FX(1),z=FX(1);
    world_start(&x,&z);
    assert(!world_stream(x,z,WORLD_ALL));
    Hero h={.x=x,.y=world_height(x,z),.z=z};
    assert(!ride_mount(&h,7));
    tick(&h,KEY_B,KEY_B);
    for(int f=0;f<6000;f++)
    {
        int32_t before=h.y;
        Camera c={.yaw=f*37%32768};
        int up=f%900<120?KEY_B:f%900>500?KEY_Y:0;
        if(h.aloft) ride_update(&h,&(Input){.held=KEY_UP|up},&c);
        else tick(&h,KEY_B,KEY_B);
        while(world_stream(h.x,h.z,1)) { }
        assert(abs(h.y-before)<=FX(0.45));
        assert(h.y>=world_floor(h.x,h.z,h.y)-8 || h.y<0);
    }
    puts("A magaslatok és a három repülő hátas próbája sikerült.");
}
