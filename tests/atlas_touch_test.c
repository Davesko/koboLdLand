// macOS: cc -std=gnu11 -Itests/stub -Isource -Icontent -O2 -Wl,-dead_strip -fsanitize=address,undefined tests/atlas_touch_test.c source/regions.c -o build/atlas_touch_test
#include "panel.c"
#include <assert.h>
int main(void){
 atlas_open=ATLAS_WORLD;
 dragging=true;
 for(int x=0;x<256;x++){
   panel_zoom_drag(&(Input){.held=KEY_TOUCH,.touch_x=x});
   assert(zoom>=1 && zoom<=8);
   if(x<=156) assert(zoom==1);
   if(x>=247) assert(zoom==8);
 }
 panel_zoom_drag(&(Input){0});
 assert(!dragging);
 for(int n=1;n<=8;n++){
    chart_of=(Area){0,0,512/n,512/n};
    chart_scale=CHART*256/chart_of.w;
    for(int y=0;y<157;y++)for(int x=0;x<256;x++){
       pin.set=false;
       atlas_pin(NULL,x,y);
       assert(pin.set==(x>=8 && x<136 && y>=20 && y<148));
       if(pin.set) assert(abs(chart_x(pin.x)-x)<=1 && abs(chart_y(pin.z)-y)<=1);
    }
 }

 chart_of=(Area){0,0,HOME_WIDTH,OUTDOOR_DEPTH};
 chart_scale=64;
 chart_dx=26;
 for(int x=0;x<256;x++){
    pin.set=false;
    atlas_pin(NULL,x,84);
    assert(pin.set==(x>=34 && x<110));
    if(pin.set) assert(chart_x(pin.x)==x && pin.z==256);
 }
 atlas_jump(22);
 for(int i=0;i<6;i++){
    atlas_jump(36+13*i);
    assert(pin.set && pin.x==lands[i+6].x && pin.z==lands[i+6].z && zoom==4);
 }
 chart_dx=0;
 atlas_open=ATLAS_LOCAL;
 chart_of=(Area){40,32,64,64};
 chart_scale=512;
 for(int k=ROOM_BELLS;k<=ROOM_PRISMS;k++){
    const Passage *door=&gates[inner_gate(ROOM_LEFT(k)+7,ROOM_NORTH(k)+3)];
    pin.set=false;
    atlas_pin(NULL,chart_x(door->x)+1,chart_y(door->z));
    assert(pin.set && pin.x==door->x && pin.z==door->z);
    assert(room_index(near_gate(pin.x,pin.z)->tx,near_gate(pin.x,pin.z)->tz)==k);
    atlas_pin(NULL,chart_x(door->x),chart_y(door->z));
    assert(!pin.set);
 }
}
