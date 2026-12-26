#include "explore.h"
#include "emote.h"
#include "parts.h"
#include "knack_show.h"
#include "lug.h"
#include "maps.h"
#include "sing.h"
#include <nds.h>
#include "arena_creator.h"
#include "beasts.h"
#include "arrive.h"
#include "autosave.h"
#include "banner.h"
#include "boot.h"
#include "campfire.h"
#include "disk.h"
#include "name_entry.h"
#include "lobby.h"
#include "load.h"
#include "menu_style.h"
#include "town.h"
#include <stdio.h>
#include <string.h>
#include "creature.h"
#include "effects.h"
#include "gfx.h"
#include "glide.h"
#include "craft_draw.h"
#include "doors.h"
#include "drops.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "hall_draw.h"
#include "live_draw.h"
#include "choice.h"
#include "den_ui.h"
#include "flock.h"
#include "grades.h"
#include "happen_ui.h"
#include "jobs_ui.h"
#include "mafia_ui.h"
#include "rovers_door.h"
#include "guide.h"
#include "delve_draw.h"
#include "delve_ui.h"
#include "hall_gate.h"
#include "sets.h"
#include "market.h"
#include "packs.h"
#include "paint.h"
#include "paint_ui.h"
#include "quest_game.h"
#include "quest_guide.h"
#include "quest_work.h"
#include "quests.h"
#include "panel.h"
#include "pets.h"
#include "prefs.h"
#include "ride.h"
#include "route.h"
#include "stable.h"
#include "tavern_ui.h"
#include "casino_draw.h"
#include "casino_ui.h"
#include "rests.h"
#include "wayhouse.h"
#include "signs.h"
#include "sky.h"
#include "vblank.h"
#include "world.h"
#include "weather.h"
#include "world_draw.h"
#include "hero.h"
#include "herds.h"
#include "horizon.h"
#include "feed.h"
#include "target.h"
#include "map_pins.h"
#include "minimap.h"
#include "music.h"
#include "names.h"
#include "nameplate.h"
#include "sfx.h"
#include "spells.h"
#include "voice.h"
#include "regions.h"
#include "relics.h"
#include "renown.h"

#include "tips.h"
#include "title.h"
#include "fates_ui.h"
#include "lore.h"
#include "vows.h"
#include "agenda.h"
#include "trades.h"
enum Screen { TITLE, CAMP, CREATE, NAMING, DELETING, INTRO, LOBBY, PLAY };
static enum Screen scene;
static Hero heroes[NET_MAX_PLAYERS];
static Camera camera;
// A rajzok frame*sebesség & 32767 alakban számolnak: 2^19-nél körbefordulva a lengés nem ugrik,
// és 4095-ös sebességig a szorzat sem csordul túl. Ez kb. két és fél óra játék.
#define FRAME_WRAP (1<<19)
static int frame,local,locked=-1,hold_x;
static uint32_t mask;
static NetPosition positions[NET_MAX_PLAYERS];
static int32_t home_x,home_z;

// Egy társ koboldja a csomagból: a fegyvere, és ami a többi tárgyából látszik.
static void outfit(Hero *h,const PlayerPacket *a,int rarity,int slot)
{
    if (!content_class(a->class_id) || !content_item(a->weapon)) return;
    const Outfit *seen=net_outfit(slot);
    h->look=seen->look;
    memcpy(h->equipment,seen->worn,sizeof(h->equipment));
    Item *w=&h->equipment[SLOT_WEAPON]; // A magja már a helyén van
    w->base_id=a->weapon;
    w->rarity=rarity;
    w->level=1;
    if(item_crafted(w)) parts_show(w);
}

// Menüháttér: a készülő kobold a kezdő felszerelésében.
static void preview(Hero *h)
{
    static PlayerPacket shown;
    static KoboldLook styled;
    static SaveHero fresh; // Nagy a veremhez
    PlayerPacket a=selection();
    const KoboldLook *look=creator_look();
    if(creator_restyling())
    {
        hero_load(h,save_hero(campfire_slot()));
        h->look=*look;
        h->equipment[SLOT_HEAD]=(Item){0}; // Ne takarja a haját
        shown.weapon=0;
        creator_mood(&h->pose);
        return;
    }
    if(h->equipment[SLOT_WEAPON].base_id && a.class_id==shown.class_id && a.weapon==shown.weapon && !memcmp(look,&styled,sizeof(styled)))
    {
        creator_mood(&h->pose);
        return;
    }
    shown=a;
    styled=*look;
    save_new(&fresh,"Kobold\0",a.class_id,a.weapon,look);
    hero_load(h,&fresh);
}

static void jump(Hero *h,int x,int z);

static void reset(void)
{
    mask=1u<<local;
    locked=-1;
    while(panel_close()) {}
    panel_changed();
    effects_init();
    spells_init();
    drops_init();
    feed_init();
    quest_work_reset();
    quests_reset();
    rovers_door_reset();
    quest_guide_reset();
}

// A címképernyő és a karakterkészítő színpada
static void stage(void)
{
    local=0;
    reset();
    sky_init();
    world_stream(home_x,home_z,WORLD_ALL);
    Hero *h=&heroes[0];
    hero_init(h,home_x,home_z,0,selection().class_id,(KoboldLook){0});
    preview(h);
    camera_init(&camera,h->x,h->y,h->z,16384);
}

static void sit_down(int slot)
{
    local=0;
    reset();
    campfire_open(slot);
    sky_set(3);
    int32_t x,y,z;
    campfire_place(&x,&z);
    world_stream(x,z,WORLD_ALL);
    campfire_camera(&camera,&x,&y,&z);
    hero_init(&heroes[0],x,z,0,0,(KoboldLook){0});
}

static int now_breed(void) { return look_breed(&save_hero(campfire_slot())->look); }

static bool was_down,met; // Elterülve láttam; a gazda számlálóit már ismerem
static void begin_play(void)
{
    was_down=met=false; // Az előző kobold sorsa a mostanira nem vonatkozik
    world_home(now_breed(),&home_x,&home_z);
    local=net_local_slot();
    reset();
    sky_init();
    int x=home_x>>12,z=home_z>>12;
    Hero *h=&heroes[local];
    for(int i=0;i<NET_MAX_PLAYERS;i++) hero_init(&heroes[i],home_x,home_z,16384,0,(KoboldLook){0});
    autosave_begin(h,&x,&z);
    tips_reset();
    net_gear(h->equipment,false);
    jump(h,x,z);
    for(int i=0;i<NET_MAX_PLAYERS;i++) positions[i]=(NetPosition){h->x>>8,h->z>>8};
}

static bool enemy_near(const Hero *h);
// A párbeszéd elveszi a gombokat. Kétes esetben (csata) bezárul.
static int talk(Hero *h,Input *input)
{
    const HostPacket *v=net_party();
    const Npc *npc=quest_guide_talk(h);
    int action=-1;
    if(guide_shown())
    {
        guide_key(input);
        input->pressed&=KEY_TOUCH;
        input->held&=KEY_TOUCH;
    }
    if(market_shown())
    {
        // A pultnál a nyilak válogatnak, a B visszalép a beszélgetéshez.
        if(input->pressed&KEY_B) market_back();
        else market_key(h,input);
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
        return -1;
    }
    if(tavern_shown())
    {
        if(input->pressed&KEY_B) { tavern_close(); panel_changed(); }
        else tavern_key(input);
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
        return -1;
    }
    if(casino_shown())
    {
        casino_key(input);
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
        return -1;
    }
    if(choice_shown())
    {
        if(input->pressed&KEY_B) { choice_close(); panel_changed(); }
        else choice_key(h,input);
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
        return -1;
    }
    if(h->aloft) return -1;
    if(panel_chest())
    {
        if(!npc || npc->trade!=TRADE_CHEST || input->pressed&KEY_B) panel_close();
        input->pressed&=~(KEY_A|KEY_B);
        input->held&=~(KEY_A|KEY_B);
        return -1;
    }
    // A küldetés tárgya előbb való a kocsmánál, a tűznél és a kaszinónál is: a rablás tálcája a rulett mellett vár.
    if(quest_guide_first(h)) return -1;
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && tavern_offer(h))
    {
        tavern_open();
        input->pressed&=~KEY_A;
    }
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && casino_offer(h))
    {
        casino_open(h);
        input->pressed&=~KEY_A;
    }
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && !enemy_near(h) && !doors_here(h->x,h->z) && wayhouse_offer(h))
    {
        wayhouse_open(h);
        input->pressed&=~KEY_A;
    }
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && den_offer(h))
    {
        den_open(h);
        input->pressed&=~KEY_A;
    }
    // A befogott banda már célpont: őket az A megüti.
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && !enemy_near(h) && !panel_fighting()
       && !mafia_peace(&v->live.mafia,locked) && mafia_ui_offer(h,v))
    {
        mafia_ui_talk(v);
        input->pressed&=~KEY_A;
    }
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && happen_offer(h,v))
    {
        happen_open();
        input->pressed&=~KEY_A;
    }
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && flock_offer(h,v))
    {
        flock_catch();
        input->pressed&=~KEY_A;
    }
    // A kalandor az utolsó a sorban: semmi fontosabbtól nem veszi el az A-t.
    if((input->pressed&KEY_A) && !town_talking() && !h->mount && !npc && !enemy_near(h) && !panel_fighting() && locked<0
       && !doors_here(h->x,h->z) && !choice_shown() && rovers_door_offer(h))
    {
        rovers_door_talk(h);
        input->pressed&=~KEY_A;
    }
    if(town_talking())
    {
        if(input->pressed&(KEY_LEFT|KEY_UP)) { town_turn(-1); panel_changed(); }
        else if(input->pressed&(KEY_RIGHT|KEY_DOWN)) { town_turn(1); panel_changed(); }
        else if(npc && (input->pressed&KEY_B) && town_skip()) panel_changed();
        else if(!npc || (input->pressed&KEY_B)) panel_close();
        else if(input->pressed&KEY_A) { action=town_confirm(); panel_changed(); }
        input->held&=KEY_TOUCH;
        input->pressed&=KEY_TOUCH;
    }
    else if(npc && (input->pressed&KEY_A) && !doors_here(h->x,h->z))
    {
        if(enemy_near(h)) return -1;
        panel_talk(npc);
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
    // A műhelyt a szalag érintése nyitja (panel_touch), nem az A: az mindig ütés marad.
    if(!h->mount && !town_talking()) craft_work_input(h,input);
    if(panel_quick(input->touching))
    {
        if(panel_good()) craft_use(h,panel_good());
        else if(vow_mine==VOW_DRY) panel_notice("Száraz torok: megesküdtél");
        else *action=DRINK;
    }
    net_craft(trades_badge(&trades_mine,&craft_mine),
              craft_gather.node>=0?WORK_GATHER:craft_panel_busy()?WORK_CRAFT:lug_work()?lug_work():emote_dancing()?WORK_DANCE:sing_work());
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
    wayhouse_stop();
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
    // Dungeon előtt választani kell: Történet vagy Csapat.
    if(gate->kind==PASS_HALL && !hall_gate_shown()) { hall_gate_open(gate); return true; }
    hall_gate_close();
    int x=gate->tx,z=gate->tz;
    world_stream(x*FX_ONE,z*FX_ONE,WORLD_ALL);
    int16_t yaw=arrive_facing(&x,&z);
    jump(h,x,z);
    h->yaw=yaw;
    camera_init(&camera,h->x,h->y,h->z,yaw); // Az ajtó mögöttünk marad
    panel_notice(indoor(gate->z)?world_place_name(gate->tx,gate->tz):gate->label);
    return true;
}

// Az 50. szinten a csarnok kapujában fokozat is választható.
// A 35. szinttől a kincses térképek is itt nyílnak, abban a csarnokban, ahová szólnak.
#define MAP_ROW 100
static const Passage *hall_gate;
static void pick_grade(Hero *h,int grade)
{
    choice_close();
    if(near_gate(h->x>>12,h->z>>12)!=hall_gate) return;
    if(grade>=MAP_ROW)
    {
        const TreasureMap *m=&maps_mine.list[grade-MAP_ROW];
        net_craft_action(MAP,m->level,m->seed);
    }
    else if(net_party()->rewards[local].progress.level>=GRADE_LEVEL) net_craft_action(GRADE,grade,0);
    pass(h,hall_gate);
}

static void step_in(Hero *h,const Passage *gate) { pass(h,gate); }

static bool enter(Hero *h,const Passage *gate)
{
    if(den_gate(gate)) { den_knock(gate,step_in); return true; }
    const NetReward *r=&net_party()->rewards[local];
    // Előbb Történet vagy Csapat, utána a fokozat: a kérése csak pár másodpercig él.
    if(gate->kind!=PASS_HALL || !hall_gate_shown()) return pass(h,gate);
    int hall=(int)(gate-gates-HALL_GATE)/2,here=0;
    if(net_party()->live.delve.state[hall]&DELVE_BEGUN) return pass(h,gate); // A megkezdett menet folytatódik
    for(int k=0;k<maps_count();k++) here+=map_hall(maps_mine.list[k].seed)==hall;
    if(r->progress.level<GRADE_LEVEL && !here) return pass(h,gate);
    static const char *const names[]={"Rendes csarnok","I. fokozat","II. fokozat","III. fokozat","IV. fokozat","V. fokozat",
        "VI. fokozat","VII. fokozat","VIII. fokozat","IX. fokozat","X. fokozat"};
    const GradeView *g=&net_party()->live.grade;
    hall_gate=gate;
    choice_open(gate->label,pick_grade);
    for(int k=0;here && k<maps_count();k++)
    {
        const TreasureMap *m=&maps_mine.list[k];
        char name[40],side[20],hint[64];
        if(map_hall(m->seed)!=hall) continue;
        map_name(m->seed,name,sizeof(name));
        snprintf(side,sizeof(side),"térkép, %d.",m->level);
        snprintf(hint,sizeof(hint),"%s. %s.",ui_name(content_mob(map_boss(m->seed))->name),rule_text(map_rule(m->seed)));
        bool may=map_allowed(r->progress.level,m->level);
        choice_row(MAP_ROW+k,name,side,may?hint:"Ehhez még erősödnöd kell.",may);
    }
    for(int k=0;k<=(r->progress.level<GRADE_LEVEL?0:GRADE_MAX);k++)
    {
        char side[20],hint[52];
        snprintf(side,sizeof(side),"+%d%% élet%s",k*18,k && k<=r->grade?", kész":"");
        snprintf(hint,sizeof(hint),"%s",!k?"A régi, megszokott módon.":rule_text(g->rules[k>=GRADE_TWICE && k&1]));
        choice_row(k,names[k],side,k>r->grade+1?"Előbb győzd le az előző fokozatot.":hint,k<=r->grade+1);
    }
    return true;
}

static bool enemy_within(const Hero *h,int32_t range)
{
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
        if(v->mobs[i].hp && !mafia_peace(&v->live.mafia,i) && fx_length(v->mobs[i].x*256-h->x,v->mobs[i].y*256-h->z)<range) return true;
    return false;
}
// Akitől nem lehet beszélni, gyűjteni. A legelésző vad nem zavar, csak ha épp őt célzod.
static bool enemy_near(const Hero *h)
{
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
        if(v->mobs[i].hp && !mafia_peace(&v->live.mafia,i) && (i==locked || v->mobs[i].state&MOB_ANGRY || !mob_peaceful(v->mobs[i].kind))
           && fx_length(v->mobs[i].x*256-h->x,v->mobs[i].y*256-h->z)<FX(6)
           && (delve_hall(h->x>>12,h->z>>12)<0 || delve_clear(h->x>>8,h->z>>8,v->mobs[i].x,v->mobs[i].y))) return true; // A szomszéd teremben lévő nem zavar
    return false;
}

// Lakó, bútor, műhely és szörny is tömör, a falak és a fák mellett.
static void push_bodies(int32_t *x,int32_t *z)
{
    town_push_out(x,z);
    den_push_out(x,z);
    wayhouse_push_out(x,z);
    station_push(x,z);
    quest_guide_push(x,z);
}
static void stand_clear(Hero *h,const HostPacket *v,int32_t from_x,int32_t from_z)
{
    int32_t x=h->x,z=h->z;
    push_bodies(&h->x,&h->z);
    if(!h->pose.roll) creature_push_out(v,&h->x,&h->z); // A gurulás épp az elhajlásra való
    if(h->x==x && h->z==z) return;
    world_push_out(&h->x,&h->z,FX(0.25));
    // Ha a fal visszatolta valakibe, akkor ott nincs hely: marad, ahol volt.
    x=h->x;
    z=h->z;
    push_bodies(&x,&z);
    if(fx_beyond(x-h->x,z-h->z,FX(0.1)) && !fx_beyond(from_x-h->x,from_z-h->z,FX(1)) && world_free(from_x,from_z,FX(0.25))) { h->x=from_x; h->z=from_z; }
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
    if(prefs_pick(PREF_LOCK) && locked<0 && input->pressed&KEY_A && enemy_near(h)) next=true;
    if(next)
    {
        int found=-1,best=LOCK_FAR;
        // Békés maffiózót csak akkor fog be, ha más nincs a közelben: őt megütni harag.
        bool foes=enemy_within(h,LOCK_FAR);
        for(int k=1;k<=MOB_COUNT;k++)
        {
            int j=locked<0?k-1:(locked+k)%MOB_COUNT;
            const ArenaMob *m=&v->mobs[j];
            int d=fx_length(m->x*256-h->x,m->y*256-h->z);
            if(!m->hp || d>=best || (foes && mafia_peace(&v->live.mafia,j))) continue;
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
    if(r->event>EVENT_REACT)
    {
        // Az első alkalommal azt is kiírja, mit tesz, és a Reakciótan fizet érte.
        static char line[80];
        int react=r->event-EVENT_REACT, garas=lore_note(react);
        if(!garas) snprintf(line,sizeof(line),"%s",reaction_name(react));
        else snprintf(line,sizeof(line),"Új reakció! %s (%s)",reaction_name(react),reaction_text(react));
        craft_owe(garas);
        panel_notice(line);
        return;
    }
    switch(r->event)
    {
        case EVENT_COMBO: panel_notice("Kombó!"); break;
        case EVENT_TEAM:  panel_notice("Csapatkombó!"); break;
        case EVENT_FUSE:  panel_notice("Összeolvadt varázslat!"); break;
        case EVENT_BREAK: panel_notice("Félbeszakítva!"); break;
        case EVENT_DODGE: panel_notice("Szép kitérés, +füst"); break;
        case EVENT_ROB: panel_notice("Kirabolt! Üsd le, visszaadja"); break;
        case EVENT_SHELL: panel_notice("Kong a páncélja. Kerülj mögé!"); break;
        case EVENT_BEHIND: panel_notice("Hátba találtad!"); break;
        case EVENT_FREE:  panel_notice("Kiszabadítottak!"); break;
        case EVENT_AMBUSH: panel_notice("Rajtaütés!"); break;
        case EVENT_GRUDGE: panel_notice("Megjegyzett magának! Vár a táborában"); break;
        case EVENT_REVENGE: panel_notice("Megbosszultad! Értékes zsákmány"); break;
        case EVENT_ROUT: panel_notice("Elesett a vezérük, megfutamodtak!"); break;
        case EVENT_HELP:  panel_notice("Segítettél! Kaptál érte"); break;
    }
}

// Festés: a kobold áll, az asztal kapja a gombokat. Harcban azonnal félreteszi.
static void paint(Hero *h,Input *input)
{
    if(!paint_ui_shown()) return;
    bool trouble=panel_fighting() || !net_party()->rewards[local].hp;
    if(trouble) paint_ui_close(h,true);
    if(trouble && paint_ui_shown()) paint_ui_close(h,false);
    if(trouble) panel_notice("Az ecsetet elraktad");
    else paint_ui_update(h,input);
    *input=(Input){0};
    if(!paint_ui_shown()) { net_gear(h->equipment,false); panel_changed(); }
}

// Kinek a festése melyik textúrára kerül: a játékosok a saját helyükre.
static void show_paint(void)
{
    // Képkockánként egy játékosé elég, a készülő rajz viszont azonnal látszik.
    int i=frame%NET_MAX_PLAYERS;
    for(int place=0;place<PAINT_PLACES;place++)
    {
        // A társ üres vásznát végig se kell nézni.
        const uint8_t *art=i==local?paint_art(&heroes[i].equipment[paint_slot(place)])
                          :net_outfit(i)->faces>>place*PAINT_FACES&((1<<PAINT_FACES)-1)?net_paint(i,place):NULL;
        if(i==local) net_art(place,art); // A társak csak a készet látják
        if(!paint_ui_art(place) || i!=local) gfx_paint_set(i,place,art);
        if(paint_ui_art(place)) gfx_paint_set(local,place,paint_ui_art(place));
    }
}

// Ki jár a hős mellett: bolti kísérő vagy szelídített társ.
static int walking(int i)
{
    const PlayerPacket *a=&net_party()->players[i];
    const Beast *b=flock_active();
    if(pal_rest(net_party()->live.pals[i])) return 0; // Kidőlt, pihen
    if(i==local) return b?MATE_WALK(b->species,b->hue,b->level):stable_mine.pet;
    return a->mate?MATE_WALK(a->mate,a->mate_hue,a->mate_level):a->pet&15;
}
// Aki épp viszi. Ha most ugrott ide, a kirajzolt helye egy képkockáig még a régi: oda nem rángathat.
static int carried_by(int i)
{
    int by=lug_carrier(net_party(),i);
    return by>=0 && !fx_beyond(heroes[by].x-heroes[i].x,heroes[by].z-heroes[i].z,LUG_LEASH*256+FX(2))?by:-1;
}

// Aki elterült, fekszik. Akit visznek, a cipelője vállán.
static void lay(int i)
{
    const HostPacket *v=net_party();
    Hero *h=&heroes[i];
    int by=carried_by(i);
    h->pose.fallen=lug_fallen(v,i) && !h->mount;
    if(by<0) return;
    h->x=heroes[by].x;
    h->z=heroes[by].z;
    h->y=heroes[by].y+FX(0.95);
    h->yaw=heroes[by].yaw+8192;
}

// Aki a vadonban egyedül esett el, a legközelebbi tűznél tér magához.
static void wake_up(Hero *h,const HostPacket *v)
{
    const NetReward *r=&v->rewards[local];
    if(!v->players[local].id || !r->progress.level) return;
    if(!r->hp) { was_down=true; return; }
    if(!was_down) return;
    was_down=false;
    bool delved=in_hall(h->z>>12);
    if(r->hp<r->max_hp || (indoor(h->z>>12) && !delved)) return; // Felsegítették, vagy bent van
    for(int i=0;i<NET_MAX_PLAYERS;i++)
        if(i!=local && mask&BIT(i) && fx_length(heroes[i].x-h->x,heroes[i].z-h->z)<FX(30)) return;
    int wake_x,wake_z;
    if(delved)
    {
        if(!delve_wake(v,h->x>>12,h->z>>12,&wake_x,&wake_z)) return;
        jump(h,wake_x,wake_z);
        panel_notice(v->live.delve.check?"Az utoljára legyőzött bossnál ébredtél":"A bejáratnál tértél magadhoz");
        return;
    }
    int at=rest_for(h->x>>12,h->z>>12);
    if(at<0) return;
    const Rest *rest=rest_at(at);
    jump(h,rest->x,rest->z+2);
    panel_notice("A legközelebbi tűznél tértél magadhoz");
}

static bool trial_held_here(const HostPacket *v) { return v->trial.captive==local+1; }

// Egy új elitnél megmondja, mi a gyengéje.
static void warn_trait(const HostPacket *v)
{
    static int told_kind,told_level;
    int who=locked>=0?locked:-1;
    for(int i=0;i<BOSS && who<0;i++)
        if(v->mobs[i].hp && v->mobs[i].state&MOB_ANGRY && trait_of(&v->mobs[i])
           && fx_length(v->mobs[i].x*256-heroes[local].x,v->mobs[i].y*256-heroes[local].z)<FX(6)) who=i;
    const ArenaMob *m=who>=0?&v->mobs[who]:NULL;
    if(!m || !m->hp || !trait_of(m) || (m->kind==told_kind && m->level==told_level)) return;
    told_kind=m->kind;
    told_level=m->level;
    panel_notice(trait_hint(trait_of(m)));
}

// A kezdőnek a helyzetéhez illő tanács.
static void advise(const Hero *h,const HostPacket *v,int action)
{
    static const char *said;
    const NetReward *r=&v->rewards[local];
    if(!r->hp) return;
    TipView view={.level=r->progress.level,.action=action,.moving=h->pose.moving,.fight=panel_fighting(),.locked=locked>=0,
                  .weak=r->hp*2<r->max_hp,.hurt=r->hp*4<r->max_hp*3,.potion=r->potions && !r->potion_wait && vow_mine!=VOW_DRY,
                  .quiet=panel_free(said) && !town_talking() && !craft_panel_busy()};
    for(int i=0;i<SKILL_SLOTS;i++) view.skill|=r->bar[i] && !r->cooldown[i];
    for(int i=0;i<MOB_COUNT;i++)
        view.danger|=v->mobs[i].hp && v->mobs[i].warning && fx_length(v->mobs[i].x*256-h->x,v->mobs[i].y*256-h->z)<FX(3);
    const char *text=tips_update(&view,&prefs_mine.tips);
    if(text) panel_notice(said=text);
}

// Kint van-e az "A: valami" felirat. Ilyenkor az A csak azt csinálja, és sosem üt.
static bool offered(const Hero *h,const HostPacket *v)
{
    if(h->mount || h->aloft || quests_threat(h)) return false;
    if(quest_work_hint(h) || quests_hint(h)) return true;
    if(enemy_near(h)) return false;
    const char *hint=craft_work_hint(h);
    return town_near(h->x>>12,h->z>>12) || doors_here(h->x,h->z) || (hint && !strncmp(hint,"A:",2))
        || tavern_offer(h) || casino_offer(h) || wayhouse_offer(h) || den_offer(h) || happen_offer(h,v) || delve_offer(h,v) || flock_offer(h,v)
        || lug_reach(v,local)>=0 || (mafia_ui_offer(h,v) && !mafia_peace(&v->live.mafia,locked))
        || (locked<0 && rovers_door_offer(h));
}

static void update(Input input)
{
    Hero *h=&heroes[local];
    const HostPacket *v=net_party();
    // Egy A nyomás egy dolog: amelyiket valami már elhasználta, az elengedésig nem lehet ütés.
    static bool spent;
    if(!(input.held&KEY_A)) spent=false;
    const bool fresh=input.pressed&KEY_A;
    if(spent) input.held&=~KEY_A;
    paint(h,&input);
    wake_up(h,v);
    if(rest_discover(h->x>>12,h->z>>12)) panel_notice("Új megálló a repülőjáraton!");
    if(v->players[local].id && !v->rewards[local].hp)
    {
        input=(Input){0};
        panel_notice(v->rewards[local].lift?"Felsegítenek...":lug_carrier(v,local)>=0?"Visznek, tarts ki":"Elterültél...");
    }
    if(trial_held_here(v))
    {
        input=(Input){0};
        h->pose.charge=0;
        if(quest_game_shown()) { quest_game_close(); panel_changed(); }
    }
    // Elterült társsal a vállon csak menni lehet. Az A is leteszi, a felvételhez harcban a szalag kell.
    lug_update(v,local,h->mount || h->pose.swimming);
    if(input.pressed&KEY_A && (lug_work() || (lug_reach(v,local)>=0 && !enemy_near(h))))
    {
        lug_toggle(v,local);
        panel_changed();
        input.held&=~KEY_A;
        input.pressed&=~KEY_A;
    }
    if(lug_work())
    {
        const uint32_t keep=KEY_LEFT|KEY_RIGHT|KEY_UP|KEY_DOWN|KEY_TOUCH|KEY_SELECT|KEY_START;
        input.held&=keep;
        input.pressed&=keep;
        h->pose.charge=0;
    }
    int action=-1;
    if(quest_game_shown()) { quest_work_input(h,&input); input=(Input){0}; spent=true; }
    else
    {
        action=talk(h,&input);
        if(!town_talking() && !hall_gate_shown() && !craft_panel_busy() && !quest_guide_talk(h) && (quests_input(h,&input) || quest_work_input(h,&input)))
        {
            input.held&=~KEY_A;
            input.pressed&=~KEY_A;
        }
    }
    const Passage *gate=near_gate(h->x>>12,h->z>>12);
    if(hall_gate_shown())
    {
        // A kapunál: a nyilak választanak, az A belép.
        if(!gate || gate->kind!=PASS_HALL || enemy_near(h)) { hall_gate_close(); panel_changed(); }
        else if(hall_gate_key(&input)) enter(h,gate);
        input.held&=KEY_TOUCH;
        input.pressed&=KEY_TOUCH;
    }
    // Magától senkit nem visz át semmi: A gomb vagy a szalag érintése kell.
    gate=doors_here(h->x,h->z);
    if(gate && !h->aloft && input.pressed&KEY_A && !town_talking() && !craft_panel_busy() && !enemy_near(h) && enter(h,gate))
    {
        input.held&=~KEY_A;
        input.pressed&=~KEY_A;
    }
    if(input.pressed&KEY_A && !h->mount && !town_talking() && !enemy_near(h) && delve_offer(h,v))
    {
        if(delve_fairy_near(h,v)) enter(h,&gates[inner_gate(h->x>>12,h->z>>12)+1]);
        else delve_use(h,v);
        input.held&=~KEY_A;
        input.pressed&=~KEY_A;
    }
    work(h,&input,&action);
    panel_drag(&input);
    if(input.pressed&KEY_TOUCH)
    {
        int x=input.touch_x,y=input.touch_y;
        Item before=h->equipment[SLOT_WEAPON];
        int index=0;
        switch(panel_touch(h,x,y,&index))
        {
            case PANEL_PASSAGE:
            {
                const Passage *gate=hall_gate_shown()?near_gate(h->x>>12,h->z>>12):doors_here(h->x,h->z);
                if(gate && !h->aloft && enter(h,gate)) action=-1;
                break;
            }
            case PANEL_ACTION: case PANEL_STUDY: action=index; break;
            case PANEL_JOIN:
                // A társ állása is számít, ezért hozzá mindig oda lehet jutni.
                jump(h,positions[index].x>>4,positions[index].y>>4); break;
            case PANEL_HOME: jump(h,home_x>>12,home_z>>12); break;
            case PANEL_SAVE: if(autosave_now(h)) panel_notice("Elmentve."); break;
            case PANEL_SKILL:
                action=X_SKILL+index;
                h->pose.charge=0;
                break;
            case PANEL_LOOK:
                if(panel_fighting()) panel_notice("Harc közben nem festünk");
                else if(h->mount || !paint_ui_open(h)) panel_notice(h->mount?"Előbb szállj le":"Nincs rajtad semmi festhető");
                break;
            case PANEL_CLASS:
                panel_close(); panel_notice("Ezt a születésedkor eldöntötted"); break;
            default: break;
        }
        net_gear(h->equipment,memcmp(&before,&h->equipment[0],sizeof(Item))!=0);
    }
    if(panel_pal(input.touching)) { flock_toggle(); panel_changed(); }
    if(panel_mount(input.touching)) { stable_toggle(h); panel_changed(); }
    if(input.pressed&KEY_SELECT)
    {
        if(input.held&KEY_L) sky_skip();
        else panel_world();
    }
    panel_guide(h,local);
    herds_update(v,h->x,h->z,v->players[local].zone==v->zone);
    creature_update(v);
    sing_update(&v->boss,v->rewards[local].hp && panel_fighting());
    static uint8_t shamed;
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        bool bad=v->players[i].id && (v->players[i].work&WORK_MASK)==WORK_SING_BAD;
        if(bad && !(shamed&BIT(i))) panel_notice("Elszégyellte magát, és megvadult!");
        shamed=bad?shamed|BIT(i):shamed&~BIT(i);
    }
    live_update(v);
    delve_ui_update(h,v);
    happen_update(v);
    mafia_ui_update(v,local);
    rovers_door_update(v,h,local);
    jobs_ui_update(h);
    tavern_update(h,v,local);
    casino_update(v,local);
    static NetState link;
    if(net_state()==NET_LOST && link!=NET_LOST) panel_notice("Megszakadt a kapcsolat, egyedül folytatod");
    link=net_state();
    // Belépéskor kiírja, milyen szabályok élnek most.
    static uint8_t grade;
    if(in_hall(h->z>>12)) maps_see(&v->live.grade);
    if(v->live.grade.grade!=grade)
    {
        static char text[96];
        grade=v->live.grade.grade;
        if(grade && in_hall(h->z>>12))
        {
            char name[40];
            map_name(v->live.grade.rules[1],name,sizeof(name));
            if(map_live(&v->live.grade)) snprintf(text,sizeof(text),"%s: %s",name,rule_text(v->live.grade.rules[0]));
            else snprintf(text,sizeof(text),"%d. fokozat: %s",grade,rule_text(v->live.grade.rules[0]));
            panel_notice(text);
        }
    }
    if(fresh && !(input.pressed&KEY_A)) spent=true;
    else if(fresh && offered(h,v)) spent=true;
    if(spent)
    {
        input.held&=~KEY_A;
        input.pressed&=~KEY_A;
        h->pose.charge=0;
    }
    lock_target(h,&input);
    h->pace=v->live.pace;
    if(knack_mine&KNACK_BIT(KNACK_SWIFT)) h->pace=(h->pace?h->pace:100)*108/100;
    int32_t before_x=h->x,before_z=h->z;
    bool flight=wayhouse_flying();
    const bool rode=h->mount;
    int strike=flight?-1:hero_update(h,&input,&camera);
    if(rode && !h->mount && fresh && !quests_threat(h)) spent=true; // Csak leszállt, nem üt
    if(flight)
    {
        int stop=wayhouse_fly(h);
        action=-1;
        if(stop>=0)
        {
            jump(h,rest_at(stop)->x,rest_at(stop)->z+2);
            panel_notice(settlements[rest_at(stop)->town].name);
        }
    }
    if(lug_work())
    {
        strike=-1;
        action=-1;
        h->x=before_x+(h->x-before_x)*2/3;
        h->z=before_z+(h->z-before_z)*2/3;
    }
    // Akit visznek, a cipelőjével megy.
    int by=carried_by(local);
    if(by>=0)
    {
        h->x=heroes[by].x;
        h->z=heroes[by].z;
        h->y=heroes[by].y;
    }
    else if(!v->rewards[local].hp && h->mount && v->players[local].id) ride_leave(h);
    int32_t push_x,push_z;
    if(in_hall(h->z>>12) && !h->pose.roll && trick_push(&v->live.trick,&push_x,&push_z))
    {
        h->x+=push_x;
        h->z+=push_z;
        world_push_out(&h->x,&h->z,FX(0.25));
    }
    if(!h->aloft) stand_clear(h,v,before_x,before_z);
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
    camera.aloft=h->aloft;
    static const uint8_t zoom[]={100,135,78};
    camera.zoom=zoom[prefs_pick(PREF_VIEW)];
    camera_update(&camera,h->x,h->y,h->z,title_camera()*(!!(input.held&KEY_L)-!!(input.held&KEY_R)));
    positions[local]=(NetPosition){h->x>>8,h->z>>8};
    net_pose(h->yaw,h->y>>6,h->pose.moving|(h->pose.charge>4?POSE_CHARGE:0)|(h->aloft?POSE_ALOFT:0)|(hall_gate_wish()?POSE_GROUP:0));
    flock_update(h,v,local);
    den_update(h,v,local);
    net_pets(h->mount,stable_mine.pet);
    panel_battle(action>=BASIC && action<EVADE);
    net_controls(action,false);
    warn_trait(v);
    advise(h,v,action);
    mask=net_exchange(positions);
    const char *signal=creature_events(v,local);
    panel_signal(v->rewards[local].hp?signal:NULL);
    for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        if(!(mask&BIT(i))) continue;
        Hero *other=&heroes[i];
        const PlayerPacket *a=&v->players[i];
        const NetReward *r=&v->rewards[i];
        if(i!=local) outfit(other,a,r->rarity,i);
        // Szint nélkül a gazda épp nem lát minket: marad, ami volt.
        if(i==local && a->id && r->progress.level)
        {
            static uint16_t last;
            static uint8_t casts,events;
            drops_update(h,v,local,stable_mine.pet==PET_MAGPIE && !pal_rest(v->live.pals[local]));
            if(r->casts!=casts && met)
            {
                own_cast(h,r);
                if(r->cast<CAST_LIGHT && enemy_within(h,CAST_RANGE*256)) quests_note(Q_CAST);
            }
            if(r->events!=events && met) { tell_event(r); quests_fought(r->event); }
            casts=r->casts;
            events=r->events;
            met=true;
            if(r->drops!=last && r->drops)
            {
                drops_item(h,&r->last_drop);
            }
            last=r->drops;
            Item *w=&h->equipment[0];
            if(w->base_id==a->weapon && w->rarity<r->rarity)
            {
                if(item_valid(&a->hand)) { *w=a->hand; net_gear(h->equipment,true); }
                panel_changed();
            }
            if(r->progress.level>h->progress.level)
            {
                static char title[16];
                snprintf(title,sizeof(title),"%d. szint!",r->progress.level);
                if(h->progress.level) banner_show(title,"Új pont vár a Tudás fülön.");
                panel_notice("Szintlépés: új pont!");
                sfx_play(SFX_BLESS,0);
                effects_burst(h->x,h->y+FX(0.8),h->z,RGB15(31,26,8));
                panel_changed();
            }
            h->progress=r->progress;
            h->fighter.hp=r->hp;
            h->fighter.mana=r->mana;
            h->fighter.stats.value[STAT_HP]=r->max_hp;
            h->fighter.stats.value[STAT_MANA]=r->max_mana;
            if(met && r->potions>h->potions) feed_add("ital",r->potions-h->potions,OVER_RED);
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
            // Ritkábban jön a helye, mint a kép: siklik odáig. Az ugrást (kapu, belépés) nem játssza el.
            static Glide glides[NET_MAX_PLAYERS];
            static uint32_t who[NET_MAX_PLAYERS];
            int32_t to_x=a->x*256,to_z=a->y*256,to_y=a->height*64;
            if(who[i]!=a->id || fx_beyond(to_x-other->x,to_z-other->z,FX(4)))
            {
                who[i]=a->id;
                glides[i]=(Glide){.x=to_x,.z=to_z};
                other->x=to_x;
                other->z=to_z;
                other->y=to_y;
                other->yaw=a->yaw;
            }
            int part=glide_step(&glides[i],&other->x,&other->z,to_x,to_z);
            other->y+=(to_y-other->y)/part;
            other->yaw+=fx_turn(other->yaw,a->yaw)/part;
            other->mount=mount_def(a->pet>>4)?a->pet>>4:0;
            other->aloft=other->mount && a->pose&POSE_ALOFT;
            other->pose.riding=other->mount;
            other->pose.moving=a->pose&31;
            other->pose.stride+=other->pose.moving*(other->mount?90:40);
            if(other->pose.attack) other->pose.attack--;
            // A töltését csak jelzi, a képkockákat itt számoljuk.
            if(a->pose&POSE_CHARGE) other->pose.wound=other->pose.charge=fx_clamp(other->pose.charge+1,5,HOLD_FRAMES+PERFECT_FRAMES);
            else other->pose.charge=other->pose.charge>4?other->pose.charge-4:0; // Az ütése kicsit később ér ide
        }
        other->trip=v->craft.seats[i].trip;
        {
            int work=a->work&WORK_MASK;
            bool dances=i==local?emote_dancing():work==WORK_DANCE;
            bool busy=i==local?craft_gather.node>=0 || craft_panel_busy() || lug_work() || sing_work() || town_talking() || locked>=0
                              :(work && work!=WORK_DANCE) || a->lock;
            emote_update(&other->pose,&other->look,i,other->x,other->y,other->z,other->yaw,dances,busy);
        }
        stable_follow(other,i,walking(i));
        craft_draw_trip(other,frame);
        if(r->flash==8 && other->pose.attack<ATTACK_FRAMES-8) other->pose.attack=ATTACK_FRAMES;
    }
    for(int i=0;i<NET_MAX_PLAYERS;i++)
        if(mask&BIT(i)) lay(i);
    for(int i=0;i<NET_MAX_PLAYERS;i++)
        if(mask&BIT(i)) knack_show(&heroes[i],i==local,frame+i*11);
    craft_work_update(h,local);
    relics_update(h);
    quest_work_update();
    quests_update(h);
    fates_ui_update(h);
    agenda_tick(panel_tracked());
    show_paint();
    autosave_tick(h);
    spells_update(v,heroes,local);
}

// A társ neve, kasztja és szintje a feje fölött.
static void mate_plate(const Hero *h,const PlayerPacket *a,int i)
{
    const Progress *p=&net_party()->rewards[i].progress;
    char name[NAME_TEXT],job[32];
    name_text(a->name,name);
    snprintf(job,sizeof(job),"%s %d.",class_name(p->class_id),p->level);
    // A cím és a kaszt felváltva látszik, egymás mellett nem férnének el.
    const char *title=renown_title(OUTFIT_TITLE(net_outfit(i)));
    if(title && frame/180%2) snprintf(job,sizeof(job),"%s",title);
    nameplate_add(name,job,h->x,h->y+(h->mount?FX(2.4):h->pose.fallen?FX(0.8):FX(1.7)),h->z,RGB15(16,31,22),RGB15(20,25,22),0,false);
}

static void draw(void)
{
    Hero *h=&heroes[local];
    gfx_begin_frame();
    if(scene==PLAY && casino_stage())
    {
        casino_draw_stage(heroes,net_party(),local,frame);
        gfx_end_frame();
        return;
    }
    gfx_set_origin(h->x,h->y,h->z);
    Camera shaken=camera;
    bool painting=scene==PLAY && paint_ui_shown();
    if(painting) paint_ui_camera(h,&shaken);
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
    int32_t look_x=h->x,look_y=h->y,look_z=h->z;
    bool solving=scene==PLAY && quest_game_shown();
    if(solving) quest_work_camera(h,&shaken,&look_x,&look_y,&look_z);
    camera_apply(&shaken,look_x,look_y,look_z);
    sky_draw(&shaken);
    world_draw(&shaken);
    gfx_world_done();
    if(painting) gfx_set_light(31,31,31); // Éjszaka is lássa a színeket
    if(scene==CAMP || scene==DELETING) campfire_draw(frame);
    else for(int i=0;i<NET_MAX_PLAYERS;i++)
    {
        Hero *other=&heroes[i];
        if(!(mask&BIT(i)) || (scene==PLAY && den_apart(net_party(),i)) || fx_beyond(other->x-h->x,other->z-h->z,gfx_sight)) continue;
        // Aki a kamera mögött van, nem kell. Az állata viszont előrébb is járhat.
        if(i==local || gfx_visible(other->x,other->z,FX(4)))
        {
            gfx_paint_use(scene==PLAY || scene==LOBBY || (scene==CREATE && creator_restyling())?i:-1);
            hero_draw(other,frame);
            gfx_paint_use(-1);
            if(scene==PLAY)
            {
                const PlayerPacket *a=&net_party()->players[i];
                int own=craft_gather.node>=0 || craft_panel_busy()?WORK_CRAFT:lug_work()?lug_work():sing_work();
                int set=i==local?set_full(h->equipment):a->work>>4;
                if(set && other->pose.roll && frame%2==0)
                    effects_trail(other->x,other->y+FX(0.4),other->z,set_color(set),700);
                if(i!=local && a->id) mate_plate(other,a,i);
                if(!other->mount) craft_draw_worker(other,i==local?trades_badge(&trades_mine,&craft_mine):a->craft,i==local?own:a->work&WORK_MASK,frame);
            }
        }
        if(scene==PLAY) stable_draw(other,i,walking(i),frame);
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
        {
            bool big=lord_kind(v->mobs[j].kind);
            int32_t x,z;
            creature_place(j,&x,&z);
            if(v->mobs[j].hp && !herds_waking(v,j) && !fx_beyond(v->mobs[j].x*256-h->x,v->mobs[j].y*256-h->z,gfx_sight)
               && gfx_visible(x,z,big?FX(6):FX(4)))
                creature_draw(v,j,&camera,locked==j,frame);
        }
        herds_draw(frame);
        town_draw(h->x,h->z,frame);
        wayhouse_draw(h->x,h->z,frame);
        craft_draw_world(h->x,h->z,&v->craft,frame);
        craft_draw_corpses(h->x,h->z,v->corpses,frame);
        creature_ground(&v->boss,frame);
        hall_draw(v,frame);
        delve_draw(v,h->x,h->z,frame);
        live_draw(v,heroes,frame);
        happen_draw(v,h,frame);
        rovers_door_draw(h,frame);
        den_draw(heroes,local,frame);
        quest_work_draw(h,&shaken,frame);
        quests_draw(h,frame);
        quest_guide_draw(h,frame);
        drops_draw(h,frame);
    }
    world_draw_water(&shaken,frame);
    effects_draw();
    weather_draw();
    if(scene==PLAY) { craft_draw_gather(frame); spells_draw(h,frame); autosave_draw(); nameplate_draw(frame,!painting && !solving); }
    gfx_end_frame();
}

static void draw_intro(void)
{
    // Fajtánként más faluban ébred, és más bízza meg az első dolgával.
    static const char *const wake[][6]={
        [BREED_HORNED]={"Szarvasliget","Makk Marci","Felkeltél? A tölgy szerint horkoltál.","Itt a füsttől mindenki a fákkal beszél.","Ha válaszolnak, csak bólogass.","Motyogó Matildnak dolga van veled."},
        [BREED_SHAGGY]={"Dérfalva","Bunda Berta","Jó reggelt. Vagyis tegnap volt az.","Itt a füst mindent lelassít. Téged is.","Majd megszokod. Pár év.","Lassú Lőrinc már egy órája integet neked."},
        [BREED_EARED]={"A Részeg Vakond","Bögre Mama","Felkeltél végre az asztalom alól?","Itt a füsttől mindenki röhög mindenen.","A kecskémen nem. Az eltűnt.","Mama a Részeg Vakondban vár rád."},
    };
    const char *const *text=wake[now_breed()];
    panel_begin(text[0],"");
    card(7,31,242,121,INK);
    label(16,42,GOLD,text[1]);
    for(int i=0;i<3;i++) label(16,62+15*i,PAPER,text[2+i]);
    label(16,115,MINT,"Első dolgod");
    label(16,131,PAPER,text[5]);
    card(8,161,240,26,GOLD);
    ui_text_center(128,168,"A   Felkelés",NIGHT,false);
}

static bool multiplayer;

static void go(enum Screen next)
{
    bool camp=scene==CAMP || scene==DELETING;
    scene=next;
    if(next==CAMP && !camp) sit_down(campfire_slot());
    else if(next==PLAY) begin_play();
    else if(camp && next!=CAMP && next!=DELETING) stage();
}

// A kiválasztott karakterrel indul: egyedül rögtön, haverokkal a csapatkereső után.
static void set_out(void)
{
    autosave_pick(campfire_slot());
    go(multiplayer?LOBBY:PLAY);
}

static void menu(const Input *input)
{
    bool back=(input->pressed&KEY_B) || ((input->pressed&KEY_TOUCH) && input->touch_y>=160);
    switch(scene)
    {
        case TITLE:
        {
            int mode=title_update(input);
            if(mode<0) break;
            multiplayer=mode==1;
            creator_open();
            go(save_count()?CAMP:CREATE);
            break;
        }
        case CAMP:
            switch(campfire_update(input))
            {
                case CAMP_PLAY: set_out(); break;
                case CAMP_NEW: creator_open(); go(CREATE); break;
                case CAMP_RESTYLE: creator_restyle(&save_hero(campfire_slot())->look); go(CREATE); break;
                case CAMP_DELETE: name_open_match(save_hero(campfire_slot())->name); go(DELETING); break;
                case CAMP_BACK: go(TITLE); break;
                default: break;
            }
            break;
        case CREATE:
            if(creator_left(input)) go(save_count()?CAMP:TITLE);
            else if(arena_creator_update(input))
            {
                if(!creator_restyling()) { name_open(); go(NAMING); break; }
                static SaveHero same;
                same=*save_hero(campfire_slot());
                same.look=*creator_look();
                same.style=LOOK_CHOSEN;
                same.carry.breed=look_breed(&same.look);
                save_write(campfire_slot(),&same);
                go(CAMP);
            }
            break;
        case NAMING:
        {
            NameResult result=name_update(input);
            if(result==NAME_BACK) go(CREATE);
            if(result!=NAME_DONE) break;
            PlayerPacket a=selection();
            static SaveHero fresh;
            int slot=save_free();
            save_new(&fresh,name_value(),a.class_id,a.weapon,creator_look());
            save_write(slot,&fresh);
            campfire_open(slot);
            go(INTRO);
            break;
        }
        case DELETING:
        {
            NameResult result=name_update(input);
            if(result==NAME_DONE) save_delete(campfire_slot());
            if(result==NAME_TYPING) break;
            campfire_open(campfire_slot());
            if(save_count()) go(CAMP);
            else go(TITLE);
            break;
        }
        case INTRO:
            if(input->pressed&(KEY_A|KEY_TOUCH)) set_out();
            break;
        case LOBBY:
            if(net_state()==NET_OFF && back) go(CAMP);
            else if(lobby_update(input)) go(PLAY);
            break;
        case PLAY: break;
    }
}

static void draw_menu(const Input *input)
{
    Hero *h=&heroes[0];
    if(scene!=CAMP && scene!=DELETING)
    {
        if(scene==LOBBY) hero_load(h,save_hero(campfire_slot()));
        else preview(h);
        for(int place=0;place<PAINT_PLACES && campfire_slot()>=0;place++)
            gfx_paint_set(0,place,paint_art_in(&save_hero(campfire_slot())->paint,&h->equipment[paint_slot(place)]));
        if(scene==CREATE)
            h->yaw+=!!(input->held&KEY_R)*180-!!(input->held&KEY_L)*180;
        bool close=scene==CREATE && creator_close_up();
        camera.z+=(h->z+(close?FX(1.5):FX(2.15))-camera.z)/6;
        camera.y=h->y+FX(1.05);
    }
    switch(scene)
    {
        case TITLE: title_draw(); break;
        case CAMP: campfire_panel(); break;
        case CREATE: arena_preview(); break;
        case NAMING: case DELETING: name_draw(); break;
        case INTRO: draw_intro(); break;
        default: lobby_draw(); break;
    }
    ui_flush();
}

// Az útjelzőhöz érve az alsó képernyőre kiírja, merre mi van.
static void read_sign(const Hero *h)
{
    static bool read;
    if(frame%20 || indoor(h->z>>12)) return;
    const char *text=signs_read(h->x,h->z);
    if(text && !read) panel_notice(text);
    read=text!=NULL;
}

// A láthatár és az időjárás a néző körül.
static void scenery(void)
{
    const Hero *h=&heroes[local];
    bool inside=indoor(h->z>>12);
    // Az idő és a napszak közös: a szörnyek is ahhoz igazodnak, amit mindenki lát.
    static int astray;
    if(net_state()==NET_CONNECTED)
    {
        int air=net_party()->live.air;
        weather_follow(air&AIR_FOUL);
        astray=sky_phase()==(air&3)?0:astray+1;
        if(astray>120) sky_set(air&3);
    }
    weather_update(mood(h->x>>12,h->z>>12),inside);
    air_set(sky_phase(),weather_foul());
    if(!inside) horizon_update(h->x,h->y,h->z);
}

static void music(void)
{
    static SongId place=SONG_NONE;
    if(scene!=PLAY)
    {
        place=SONG_NONE;
        music_update(SONG_TABORTUZ,false,title_volume());
        return;
    }
    const Hero *h=&heroes[local];
    int x=h->x>>12,z=h->z>>12;
    place=song_walk(place,x,z);
    music_update(song_boss(net_party(),x,z)?SONG_FOELLENSEG:place,sky_phase()==3,title_volume());
}

// Ha a kép nem készült el egy hatvanad másodperc alatt, a játék ettől még nem lassulhat
// le: a kimaradt lépést rajz nélkül pótolja. A hálózat is így kapja meg a maga ütemét.
// Csak akkor, ha a pótlás belefér a következő képváltásig: különben a kép akadna.
static int step_cost; // Egy lépés ideje képsorokban
static void catch_up(Input input)
{
    int started=load_line();
    input.pressed=0; // Egy gombnyomás csak egyszer számít
    net_update();
    update(input);
    sky_update();
    effects_update(heroes[local].x,heroes[local].z,frame);
    frame=(frame+1)%FRAME_WRAP;
    step_cost=load_since(started);
}

// L + R + START: a gép terhelése az alsó képernyőn, hogy igazi konzolon is mérhető legyen.
static bool metering;
static void meter(void)
{
    static int most,late,torn,clock;
    if(!metering) { most=late=torn=clock=0; return; }
    if(load_spent()>most) most=load_spent();
    late+=load_late();
    torn+=gfx_torn();
    if(++clock<60) return;
    static char text[64];
    snprintf(text,sizeof(text),"Kép %d%% késő %d rajz %d%% spór %d csík %d",most*100/263,late,gfx_fullness(),load_ease(),torn);
    panel_notice(text);
    most=late=torn=clock=0;
}

void explore_run(void)
{
    boot_step("SD-kártya olvasása");
    disk_open();
    boot_step("A világ felépítése");
    world_init();
    world_draw_init();
    casino_init();
    nodes_init();
    town_init();
    world_start(&home_x,&home_z);
    boot_step("Utak és ösvények");
    route_init();
    boot_step("Hangok és zene");
    stage();
    music_init();
    sfx_init();
    nameplate_init();
    vblank_init();
    Input input={0};
    for(;;)
    {
        cothread_yield_irq(IRQ_VBLANK);
        load_begin();
        input_update(&input);
        net_update();
        music();
        voice_update();
        if(scene!=PLAY)
        {
            menu(&input);
            if(scene==PLAY) input=(Input){0};
        }
        else if((input.pressed&KEY_START) && (input.held&(KEY_L|KEY_R))==(KEY_L|KEY_R)) metering=!metering;
        else if((input.pressed&KEY_START) && !paint_ui_shown() && !quest_game_shown() && !panel_close())
        {
            autosave_now(&heroes[local]);
            net_leave();
            go(CAMP);
        }
        bool playing=scene==PLAY;
        town_tick();
        if(playing)
        {
            update(input);
            town_tick(); // A rajz már a léptetés utáni állapotot mutatja
            load_mark();
            vblank_hold();
            if(paint_ui_shown()) { paint_ui_draw(&heroes[local]); ui_flush(); }
            else if(quest_game_shown()) { quest_game_draw(); ui_flush(); }
            else panel_draw(heroes,NET_MAX_PLAYERS,local,camera.yaw);
            vblank_release();
            sky_update();
            banner_place(heroes[local].x,heroes[local].z);
            read_sign(&heroes[local]);
        }
        else { vblank_hold(); draw_menu(&input); vblank_release(); banner_hide(); }
        banner_update();
        if(playing)
        {
            target_update(&heroes[local],net_party(),locked);
            quest_guide_update(&heroes[local],target_shown());
            feed_update();
        }
        overlay_show(playing && scene==PLAY && !paint_ui_shown() && !quest_game_shown() && !casino_stage());
        overlay_flush();
        scenery();
        load_mark();
        effects_update(heroes[local].x,heroes[local].z,frame);
        draw();
        frame=(frame+1)%FRAME_WRAP;
        if(scene==PLAY && playing && load_room(step_cost)) catch_up(input);
        else if(step_cost) step_cost--; // Hogy egy nehéz pillanat után újra próbálja
        load_end();
        meter();
    }
}
