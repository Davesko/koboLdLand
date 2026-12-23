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
}
