#include "explore.h"
#include <nds.h>
#include "arena_creator.h"
#include "beasts.h"
#include "lobby.h"
#include "menu_style.h"
#include "town.h"
#include <string.h>
#include "creature.h"
#include "effects.h"
#include "gfx.h"
#include "craft_draw.h"
#include "doors.h"
#include "drops.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "hall_draw.h"
#include "market.h"
#include "panel.h"
#include "pets.h"
#include "ride.h"
#include "route.h"
#include "stable.h"
#include "sky.h"
#include "world.h"
#include "world_draw.h"
#include "hero.h"
#include "sfx.h"
#include "spells.h"
#include "story.h"
#include "regions.h"

#include "title.h"
enum Screen { TITLE, CREATE, INTRO, LOBBY, PLAY };
static enum Screen scene;
static Hero heroes[NET_MAX_PLAYERS];
static Camera camera;
static Rng rng;
static int frame,local,locked=-1,hold_x;
static uint32_t mask;
static NetPosition positions[NET_MAX_PLAYERS];
static int32_t home_x,home_z;

static KoboldLook decode(int look)
{
    return (KoboldLook){(look/72)%3,(look/6)%3,look%6,(look/18)%4};
}

static void outfit(Hero *h,PlayerPacket a,int rarity)
{
    if (!content_class(a.class_id) || !content_item(a.weapon)) return;
    h->look=decode(a.look);
    if (!h->progress.level || h->progress.class_id!=a.class_id)
    {
        hero_equip_class(h,a.class_id,&rng);
        h->equipment[SLOT_HEAD]=(Item){0};
    }
    Item *item=&h->equipment[SLOT_WEAPON];
    if(item->base_id!=a.weapon || item->rarity!=rarity)
        item_make(&rng,a.weapon,rarity,10,item);
}

static void start(void)
{
    PlayerPacket a=selection();
    local=scene==PLAY?net_local_slot():0;
    mask=1u<<local;
    locked=-1;
    panel_close();
    panel_changed();
    world_stream(home_x,home_z,WORLD_ALL);
    effects_init();
    spells_init();
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        int32_t x=home_x+(scene==PLAY?i*FX(0.65):0);
        hero_init(&heroes[i],x,home_z,scene==PLAY?16384:0,a.class_id,decode(a.look));
        positions[i]=(NetPosition){x>>8,home_z>>8};
    }
    Hero *h=&heroes[local];
    outfit(h,a,0);
    craft_work_init();
    stable_init();
    drops_init();
    if(scene==PLAY)
    {
        hero_fill_bag(h,&rng);
        for(int i=5;i<BAG_MAX;i++) h->bag[i]=(Item){0};
        net_gear(h->equipment,false);
    }
    camera_init(&camera,h->x,h->y,h->z,16384);
}

// A párbeszéd elveszi a gombokat. Kétes esetben (csata) bezárul.
static int talk(Hero *h,Input *input)
{
    const HostPacket *v=net_party();
    const Npc *npc=town_near(h->x>>12,h->z>>12);
    int action=-1;
    if(market_shown())
    {
        // A pultnál a nyilak válogatnak, a B visszalép a beszélgetéshez.
        if(input->pressed&KEY_B) { market_close(); panel_changed(); }
        else market_key(h,input);
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
        return -1;
    }
    if(h->aloft) return -1;
    if(town_talking())
    {
        if(npc && (input->pressed&KEY_B) && town_skip()) panel_changed();
        else if(!npc || (input->pressed&KEY_B)) panel_close();
        else if(input->pressed&KEY_A) { action=town_confirm(); panel_changed(); }
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
    }
    else if(npc && (input->pressed&KEY_A))
    {
        for(int i=0;i<MOB_COUNT;i++)
            if(v->mobs[i].hp && fx_length(v->mobs[i].x*256-h->x,v->mobs[i].y*256-h->z)<FX(6)) return -1;
        panel_close();
        town_open(npc);
        panel_changed();
        input->held&=~KEY_A;
        input->pressed&=~KEY_A;
    }
    return action;
}

// Mesterség: gyűjtés, műhely, kis játék, italgomb. Igaz, ha a gombok az övé.
static void work(Hero *h,Input *input,int *action)
{
    if(craft_panel_busy())
    {
        if(input->pressed&(KEY_B|KEY_START)) craft_panel_leave(), panel_changed();
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
    }
    craft_panel_update(h,input);
    if(!h->mount && !town_talking() && !craft_work_input(h,input) && input->pressed&KEY_A && !h->pose.charge
       && craft_bench_near(h) && !camera.locked)
    {
        panel_craft(PAGE_RECIPES);
        input->held&=~KEY_A;
        input->pressed&=~KEY_A;
    }
    if(panel_quick(input->touching))
    {
        if(craft_mine.quick) craft_use(h,craft_mine.quick);
        else *action=DRINK;
    }
    net_craft(craft_mine.prof,craft_mine.rank,
              craft_gather.node>=0?WORK_GATHER:craft_panel_busy()?WORK_CRAFT:WORK_NONE);
}

#define LOCK_FAR   FX(10)
#define LOCK_LOST  FX(13)
#define LOCK_HOLD  24 // Ennyi képkocka után számít hosszúnak a nyomás

static void unlock(void)
{
    camera.locked=false;
    locked=-1;
}

// Átlépés máshova: kapu, rév, társhoz vagy haza. Mezőben.
static void jump(Hero *h,int x,int z)
{
    ride_leave(h);
    h->x=x*FX_ONE+FX_ONE/2;
    h->z=z*FX_ONE+FX_ONE/2;
    world_stream(h->x,h->z,WORLD_ALL);
    world_push_out(&h->x,&h->z,FX(0.25));
    h->y=world_height(h->x,h->z);
    h->vy=0;
    h->pose=(KoboldPose){0};
    h->yaw=16384;
    camera_init(&camera,h->x,h->y,h->z,h->yaw);
    unlock();
    effects_init();
    spells_init();
    panel_changed();
}

static bool pass(Hero *h,const Passage *gate)
{
    if(!story_open(gate)) { panel_locked(gate->tx,gate->tz,gate->need); return false; }
    jump(h,gate->tx,gate->tz);
    panel_notice(indoor(gate->z)?world_place_name(gate->tx,gate->tz):gate->label);
    return true;
}

static bool enemy_near(const Hero *h)
{
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
        if(v->mobs[i].hp && fx_length(v->mobs[i].x*256-h->x,v->mobs[i].y*256-h->z)<FX(6)) return true;
    return false;
}

// Rövid X: befogja a legközelebbit, utána mindig a következőre vált. Hosszú X:
// elenged. Magától sosem ugrik másikra: ha a célpont meghal vagy messze kerül,
// a befogás megszűnik.
static void lock_target(const Hero *h,const Input *input)
{
    const HostPacket *v=net_party();
    bool next=false;
    if(input->held&KEY_X)
    {
        if(hold_x<LOCK_HOLD && ++hold_x==LOCK_HOLD) unlock();
    }
    else
    {
        next=hold_x && hold_x<LOCK_HOLD;
        hold_x=0;
    }
    if(next)
    {
        int found=-1,best=LOCK_FAR;
        for(int k=1;k<=MOB_COUNT;k++)
        {
            int j=locked<0?k-1:(locked+k)%MOB_COUNT;
            const ArenaMob *m=&v->mobs[j];
            int d=fx_length(m->x*256-h->x,m->y*256-h->z);
            if(!m->hp || d>=best) continue;
            found=j;
            if(locked>=0) break;
            best=d;
        }
        if(found>=0) { locked=found; camera.locked=true; }
        else if(camera.locked) unlock();
        else camera.locked=world_find_target(h->x,h->z,FX(9),&camera.target_x,&camera.target_z);
    }
    if(locked>=0)
    {
        if(!v->mobs[locked].hp) unlock();
        else creature_place(locked,&camera.target_x,&camera.target_z);
    }
    if(!camera.locked || fx_length(camera.target_x-h->x,camera.target_z-h->z)>LOCK_LOST) unlock();
    net_lock(locked);
}

// A saját támadásom: odafordulok, és ha a képesség mozgat, elindulok.
static void own_cast(Hero *h,const NetReward *r)
{
    int32_t x=r->cast_x*256,z=r->cast_y*256;
    int32_t dx=x-h->x,dz=z-h->z,d=fx_length(dx,dz);
    if(d<FX(0.1)) return;
    if(!camera.locked) h->yaw=fx_heading(dx,dz);
    switch(r->cast)
    {
        case SKILL_CHARGE:
            if(d>FX(1.2)) hero_dash(h,x-dx*5/4/(d/FX_ONE+1),z-dz*5/4/(d/FX_ONE+1),r->fly,false);
            break;
        case SKILL_SHADOWSTEP: // A háta mögé
            hero_dash(h,x+fx_mul(sinLerp(fx_heading(dx,dz)),FX(1.1)),
                      z+fx_mul(cosLerp(fx_heading(dx,dz)),FX(1.1)),r->fly+2,false);
            break;
        case SKILL_BACKSTEP:
            hero_dash(h,h->x-fx_mul(sinLerp(fx_heading(dx,dz)),FX(3)),
                      h->z-fx_mul(cosLerp(fx_heading(dx,dz)),FX(3)),16,true);
            break;
        case SKILL_SKYBREAKER:
            hero_dash(h,x,z,r->fly,true);
            break;
    }
}

static void tell_event(const NetReward *r)
{
    switch(r->event)
    {
        case EVENT_COMBO: panel_notice("Kombó!"); break;
        case EVENT_TEAM:  panel_notice("Csapatkombó!"); break;
        case EVENT_BREAK: panel_notice("Félbeszakítva!"); break;
        case EVENT_DODGE: panel_notice("Szép kitérés, +füst"); break;
    }
}

static void update(Input input)
{
    Hero *h=&heroes[local];
    const HostPacket *v=net_party();
    if(v->players[local].id && !v->rewards[local].hp)
    {
        input=(Input){0};
        panel_notice(v->rewards[local].lift?"Felsegítenek...":"Elterültél...");
    }
    int action=talk(h,&input);
    const Passage *gate=near_gate(h->x>>12,h->z>>12);
    if(gate && !h->aloft && input.pressed&KEY_A && !town_talking() && !craft_panel_busy() && !enemy_near(h) && pass(h,gate))
    {
        input.held&=~KEY_A;
        input.pressed&=~KEY_A;
    }
    work(h,&input,&action);
    if(input.pressed&KEY_TOUCH)
    {
        int x=input.touch_x,y=input.touch_y;
        Item before=h->equipment[SLOT_WEAPON];
        int index=0;
        switch(panel_touch(h,x,y,&index))
        {
            case PANEL_PASSAGE:
            {
                const Passage *gate=near_gate(h->x>>12,h->z>>12);
                if(gate && pass(h,gate)) action=-1;
                break;
            }
            case PANEL_ACTION: case PANEL_STUDY: action=index; break;
            case PANEL_JOIN:
                // A társ állása is számít, ezért hozzá mindig oda lehet jutni.
                jump(h,positions[index].x>>4,positions[index].y>>4); break;
            case PANEL_HOME: jump(h,home_x>>12,home_z>>12); break;
            case PANEL_SKILL:
                action=X_SKILL+index;
                h->pose.charge=0;
                break;
            case PANEL_LOOK: case PANEL_CLASS:
                panel_close(); panel_notice("Külső a főmenüben"); break;
            default: break;
        }
        net_gear(h->equipment,memcmp(&before,&h->equipment[0],sizeof(Item))!=0);
    }
    if(panel_mount(input.touching)) { stable_toggle(h); panel_changed(); }
    if(input.pressed&KEY_SELECT)
    {
        // L + R + SELECT: próbához kinyit minden kaput.
        if((input.held&(KEY_L|KEY_R))==(KEY_L|KEY_R)) { story_unlock_all(); panel_notice("Próba: a kapuk váltottak"); panel_changed(); }
        else if(input.held&KEY_L) sky_skip();
        else panel_world();
    }
    panel_guide(h,local);
    creature_update(v);
    lock_target(h,&input);
    int32_t before_x=h->x,before_z=h->z;
    int strike=hero_update(h,&input,&camera);
    // Úszva sem lehet megelőzni a történetet.
    if(!story_may_enter(h->x>>12,h->z>>12) && story_may_enter(before_x>>12,before_z>>12))
    {
        panel_locked(h->x>>12,h->z>>12,0);
        h->x=before_x;
        h->z=before_z;
    }
    gate=h->aloft?NULL:doors_walked(h->x,h->z);
    if(gate && (h->pose.moving || h->pose.roll)) { if(pass(h,gate)) strike=-1; }
    if(!h->pose.roll && !h->aloft) { town_push_out(&h->x,&h->z); station_push(&h->x,&h->z); }
    if(h->pose.charge==HOLD_FRAMES) sfx_play(SFX_READY,0);
    if(action<0) action=strike;
    // Nyeregből nem lehet harcolni: a földön leszáll, a levegőben nem üt.
    if(h->mount && action>=0 && (action<=EVADE || action==USE))
    {
        if(h->aloft) { action=-1; panel_notice("A levegőben nem megy"); }
        else ride_leave(h);
    }
    if(h->pose.roll==ROLL_FRAMES-1) { action=EVADE; sfx_play(SFX_DODGE,0); }
    else if(action<DRINK && (h->pose.roll || h->pose.swimming)) action=-1;
    int aim_x=h->x>>8,aim_y=h->z>>8;
    spells_aim(panel_aim(h,&aim_x,&aim_y));
    net_aim(aim_x,aim_y);
    world_stream(h->x,h->z,1);
    camera_update(&camera,h->x,h->y,h->z,title_camera()*(!!(input.held&KEY_L)-!!(input.held&KEY_R)));
    positions[local]=(NetPosition){h->x>>8,h->z>>8};
    net_pose(h->yaw,h->y>>6,h->pose.moving|(h->aloft?POSE_ALOFT:0));
    net_pets(h->mount,stable_mine.pet);
    net_controls(action,false);
    mask=net_exchange(positions);
    const char *signal=creature_events(v,local);
    panel_signal(v->rewards[local].hp?signal:NULL);
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        if(!(mask&BIT(i))) continue;
        Hero *other=&heroes[i];
        const PlayerPacket *a=&v->players[i];
        const NetReward *r=&v->rewards[i];
        if(i!=local) outfit(other,*a,r->rarity);
        if(i==local && a->id)
        {
            static uint16_t last;
            static uint8_t casts,events;
            static bool known;
            drops_update(h,v,local,stable_mine.pet==PET_MAGPIE);
            if(r->casts!=casts && known) own_cast(h,r);
            if(r->events!=events && known) tell_event(r);
            casts=r->casts;
            events=r->events;
            known=true;
            if(r->drops!=last && r->drops)
            {
                drops_item(h,&r->last_drop);
            }
            last=r->drops;
            Item *w=&h->equipment[0];
            if(w->base_id==a->weapon && w->rarity<r->rarity)
            {
                if(item_valid(&a->hand)) *w=a->hand;
                panel_changed();
            }
            h->progress=r->progress;
            h->fighter.hp=r->hp;
            h->fighter.mana=r->mana;
            h->fighter.stats.value[STAT_HP]=r->max_hp;
            h->fighter.stats.value[STAT_MANA]=r->max_mana;
            h->potions=r->potions;
            h->potion_wait=r->potion_wait;
            for(int j=0;j<SKILL_SLOTS;j++)
            {
                h->skills.id[j]=r->bar[j];
                h->skills.cooldown[j]=r->cooldown[j]*60;
            }
        }
        if(i!=local)
        {
            other->x=positions[i].x*256;
            other->z=positions[i].y*256;
            other->y=a->height*64;
            other->yaw=a->yaw;
            other->mount=mount_def(a->pet>>4)?a->pet>>4:0;
            other->aloft=other->mount && a->pose&POSE_ALOFT;
            other->pose.riding=other->mount;
            other->pose.moving=a->pose&31;
            other->pose.stride+=other->pose.moving*(other->mount?90:40);
            if(other->pose.attack) other->pose.attack--;
        }
        other->trip=v->craft.seats[i].trip;
        stable_follow(other,i,i==local?stable_mine.pet:a->pet&15);
        craft_draw_trip(other,frame);
        if(r->flash==8 && other->pose.attack<ATTACK_FRAMES-8) other->pose.attack=ATTACK_FRAMES;
    }
    craft_work_update(h,local);
    spells_update(v,heroes,local);
}

static void draw(void)
{
    Hero *h=&heroes[local];
    gfx_begin_frame();
    gfx_set_origin(h->x,h->y,h->z);
    Camera shaken=camera;
    int32_t shake=spells_shake();
    shaken.y+=shake;
    shaken.x+=fx_mul(cosLerp(camera.yaw),shake);
    shaken.z-=fx_mul(sinLerp(camera.yaw),shake);
    if(scene==PLAY && (h->trip==G_WOBBLE || h->trip==G_PALINKA))
    {
        // Imbolygó: a kép lassan ide-oda ring.
        shaken.yaw+=sinLerp(frame*170&32767)/5;
        shaken.y+=sinLerp(frame*240&32767)/12;
    }
    camera_apply(&shaken,h->x,h->y,h->z);
    sky_draw(&camera);
    world_draw(&camera);
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        Hero *other=&heroes[i];
        if(!(mask&BIT(i)) || fx_length(other->x-h->x,other->z-h->z)>FX(15)) continue;
        hero_draw(other,frame);
        if(scene==PLAY)
        {
            const PlayerPacket *a=&net_party()->players[i];
            int own=craft_gather.node>=0 || craft_panel_busy();
            if(!other->mount) craft_draw_worker(other,i==local?craft_mine.prof|craft_mine.rank<<4:a->craft,i==local?own:a->work,frame);
        }
        if(scene==PLAY) stable_draw(other,i,i==local?stable_mine.pet:net_party()->players[i].pet&15,frame);
    }
    if(scene==PLAY)
        doors_draw(h->x,h->z,frame);
    if(scene==PLAY && market_preview())
    {
        // A kijelölt állat a vevő előtt forog, hogy látszódjon, mit vesz.
        int32_t x=h->x+fx_mul(sinLerp(camera.yaw),FX(1.5)),z=h->z+fx_mul(cosLerp(camera.yaw),FX(1.5));
        beast_draw(market_preview(),x+fx_mul(cosLerp(camera.yaw),FX(-1.1)),world_height(x,z),z+fx_mul(sinLerp(camera.yaw),FX(1.1)),
                   frame*90,frame*500,16,frame&256,frame);
    }
    if(scene==PLAY)
    {
        const HostPacket *v=net_party();
        for(int j=0;j<MOB_COUNT;j++)
            if(fx_length(v->mobs[j].x*256-h->x,v->mobs[j].y*256-h->z)<=(boss_kind(v->mobs[j].kind)?FX(18):FX(15)))
                creature_draw(v,j,&camera,locked==j,frame);
        town_draw(h->x,h->z,frame);
        craft_draw_world(h->x,h->z,&v->craft,frame);
        creature_ground(&v->boss,frame);
        hall_draw(v,frame);
        drops_draw(h,frame);
    }
    world_draw_water(&camera,frame);
    effects_draw();
    if(scene==PLAY) { craft_draw_gather(frame); spells_draw(h,frame); }
    glFlush(GL_WBUFFERING);
}

void explore_run(void)
{
    world_init();
    world_start(&home_x,&home_z);
    route_init();
    rng_init(&rng,1977);
    sky_init();
    start();
    title_init();
    sfx_init();
    bool multiplayer=false;
    Input input={0};
    for(;;)
    {
        cothread_yield_irq(IRQ_VBLANK);
        input_update(&input);
        net_update();
        bool back=(input.pressed&KEY_B) || ((input.pressed&KEY_TOUCH) && input.touch_y>=160);
        title_music(scene!=PLAY);
        if(scene==TITLE) {
            int mode=title_update(&input);
            if(mode>=0) {
                multiplayer=mode==1;
                scene=CREATE;
            }
        }
        else if(scene==CREATE)
        {
            if((input.pressed&KEY_B) && creator_first()) scene=TITLE;
            else if(arena_creator_update(&input)) scene=INTRO;
        }
        else if(scene==INTRO)
        {
            if(input.pressed&KEY_B) scene=CREATE;
            else if(input.pressed&(KEY_A|KEY_TOUCH)) {
                PlayerPacket a=selection();
                net_character(a.class_id,a.weapon,a.look);
                scene=multiplayer?LOBBY:PLAY;
                if(scene==PLAY) { start(); input=(Input){0}; }
            }
        }
        else if(scene==LOBBY)
        {
            if(net_state()==NET_OFF && back) scene=TITLE;
            else
            {
                if(net_state()==NET_OFF)
                {
                    PlayerPacket a=selection();
                    net_character(a.class_id,a.weapon,a.look);
                }
                if(lobby_update(&input))
                {
                    scene=PLAY;
                    start();
                    input=(Input){0};
                }
            }
        }
        else if((input.pressed&KEY_START) && !panel_close())
        {
            net_leave();
            scene=TITLE;
            start();
        }
        if(scene==PLAY)
        {
            update(input);
            panel_draw(heroes,NET_MAX_PLAYERS,local);
            sky_update();
        }
        else
        {
            Hero *h=&heroes[0];
            outfit(h,selection(),0);
            if(scene==CREATE)
                h->yaw+=!!(input.held&KEY_R)*180-!!(input.held&KEY_L)*180;
            camera.z=h->z+FX(2.15);
            camera.y=h->y+FX(1.05);
            if(scene==TITLE) title_draw();
            else if(scene==CREATE) arena_preview();
            else if(scene==INTRO)
            {
                panel_begin("A Részeg Vakond","01 / 01");
                card(7,31,242,121,INK);
                label(16,42,GOLD,"Bögre Mama");
                label(16,62,PAPER,"Kilenc napja alszol az asztalom alatt.");
                label(16,77,PAPER,"A Lángmag darabokban. Az ablak is.");
                label(16,92,PAPER,"A két zongorával 3412 garas lesz.");
                label(16,115,MINT,"Első nyom");
                label(16,131,PAPER,"Mama a Részeg Vakondban vár rád.");
                card(8,161,240,26,GOLD);
                ui_text_center(128,168,"A   Felkelés",NIGHT,false);
            }
            else lobby_draw();
            ui_flush();
        }
        effects_update(heroes[local].x,heroes[local].z,frame);
        draw();
        frame++;
    }
}
