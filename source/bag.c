#include "bag.h"

#include <stdio.h>
#include <string.h>

#include "gear.h"
#include "pocket.h"
#include "sets.h"
#include "ui.h"
#include "menu_style.h"

#define VIEW_H    156 // Alatta a fülek vannak
#define SLOT_STEP 27
#define SLOT_W    27
#define SLOT_H    26
#define CELL      25
#define CELL_X    127
#define CELL_Y    7
#define COLUMNS   5
#define DOLL_X    37
#define DOLL_Y    27
#define BUTTON_X  161
#define WEAR_Y    112
#define DROP_Y    134
#define BUTTON_W  93
#define BUTTON_H  21
#define NOTHING   (-1)

// A kobold rétegei a lapon.
enum
{
    DOLL_BODY,
    DOLL_HORNS,
    DOLL_FLOPPY,                 // Lógó fül
    DOLL_EARS,
    DOLL_SHORT,                  // Haj
    DOLL_LONG,
    DOLL_CREST,
    DOLL_SOFT,
    DOLL_PLATE,
    DOLL_ROBE,
    DOLL_HANDS,
    DOLL_LEGS,
    DOLL_HELMET,
    DOLL_HOOD,
    DOLL_HAT,
    DOLL_WEAPON,                 // + ITEM_, a kardtól
    DOLL_SHIELD = DOLL_WEAPON + 7,
    DOLL_TALISMAN,
};

static const uint8_t slot_order[SLOT_COUNT] = {
    SLOT_WEAPON, SLOT_OFFHAND, SLOT_RING, SLOT_AMULET, // Bal oszlop
    SLOT_HEAD, SLOT_BODY, SLOT_HANDS, SLOT_LEGS,       // Jobb oszlop
};

static int selected;    // Táskahely, vagy BAG_MAX + SLOT_, vagy NOTHING
static int page;        // Laponként BAG_SIZE hely
static bool confirm;    // Az eldobást még egyszer meg kell nyomni
static const char *notice;
static bool changed;

void bag_changed(void)
{
    changed = true;
}

void bag_open(void)
{
    page = 0;
    selected = NOTHING;
    confirm = false;
    notice = NULL;
    changed = true;
}

static const Item *selected_item(const Hero *hero)
{
    if (selected == NOTHING)
        return NULL;
    const Item *item = selected < BAG_MAX ? &hero->bag[selected]
                                           : &hero->equipment[selected - BAG_MAX];
    return item->base_id ? item : NULL;
}

static bool inside(int px, int py, int x, int y, int w, int h)
{
    return px >= x && py >= y && px < x + w && py < y + h;
}

static const char *why_not(const Hero *hero, const Item *item)
{
    static char text[40];
    int level = hero_item_level(item);
    if (level <= hero->progress.level)
        return "Ezt a kasztod nem viselheti.";
    snprintf(text, sizeof(text), "%d. szinttől viselheted.", level);
    return text;
}

static void use_selected(Hero *hero)
{
    if (selected < BAG_MAX)
    {
        int slot = content_item(hero->bag[selected].base_id)->slot;
        if (hero_wear(hero, selected))
            selected = BAG_MAX + slot; // Kövesse a tárgyat
        else
            notice = why_not(hero, &hero->bag[selected]);
    }
    else if (selected == BAG_MAX + SLOT_WEAPON)
        notice = "Válassz másik fegyvert.";
    else if (!hero_take_off(hero, selected - BAG_MAX))
        notice = "Tele a táska.";
    else
        selected = NOTHING;
}

BagAction bag_touch(Hero *hero, int x, int y)
{
    bool confirmed = confirm;
    changed = true;
    confirm = false;
    notice = NULL;

    if (selected==NOTHING && inside(x,y,BUTTON_X,WEAR_Y,BUTTON_W,BUTTON_H))
    {
        for(int i=1;i<hero->bag_size;i++)
        {
            Item entry=hero->bag[i];
            if(!entry.base_id) continue;
            int k=i;
            while(k>0 && (!hero->bag[k-1].base_id || hero->bag[k-1].rarity<entry.rarity))
            {
                hero->bag[k]=hero->bag[k-1];
                --k;
            }
            hero->bag[k]=entry;
        }
    }
    else if (inside(x, y, BUTTON_X, WEAR_Y, BUTTON_W, BUTTON_H) && selected_item(hero))
        use_selected(hero);
    else if (inside(x, y, BUTTON_X, DROP_Y, BUTTON_W, BUTTON_H) && selected_item(hero))
    {
        if (selected >= BAG_MAX)
            notice = "Előbb vedd le.";
        else if (confirmed)
        {
            hero_drop(hero, selected);
            selected = NOTHING;
        }
        else
            confirm = true;
    }
    else if (inside(x, y, CELL_X, CELL_Y, COLUMNS * CELL, BAG_SIZE / COLUMNS * CELL))
    {
        int next=page*BAG_SIZE+(y-CELL_Y)/CELL*COLUMNS+(x-CELL_X)/CELL;
        if(next>=hero->bag_size) next=NOTHING;
        selected=selected==next?NOTHING:next;
    }
    else if (hero->bag_size > BAG_SIZE && inside(x, y, 4, 110, 152, 44))
    {
        page = !page;
        selected = NOTHING;
    }
    else if (inside(x, y, 31, 3, 60, 18))
        return BAG_CLASS;
    else if (inside(x, y, 31, 21, 60, 88))
        return BAG_LOOK;
    else if (y >= 3 && y < 3 + 4 * SLOT_STEP && (x < 30 || (x >= 93 && x < 121)))
        selected = BAG_MAX + slot_order[(x < 30 ? 0 : 4) + (y - 3) / SLOT_STEP];

    if (!selected_item(hero))
        selected = NOTHING;
    return BAG_NONE;
}

// A gyakoribb tárgy az anyaga színét kapja, a ritka a ritkaságáét.
static int item_ramp(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    if (item->rarity >= RARITY_RARE || def->slot == SLOT_RING || def->slot == SLOT_AMULET)
        return RAMP_RARITY + item->rarity;
    switch (def->kind)
    {
        case KIND_MAIL:    return RAMP_MAIL;
        case KIND_LEATHER: return RAMP_LEATHER;
        case KIND_CLOTH:   return RAMP_CLOTH;
        case KIND_BOW:     return RAMP_WOOD;
        case KIND_STAFF:
        case KIND_WAND:
        case KIND_ANY:     return RAMP_RARITY + item->rarity;
        default:           return RAMP_IRON;
    }
}

// Az azonosítóból a lap ikonja: 9-ig egy az egyben, utána fajta és hely szerint.
static int item_icon(const ItemDef *def)
{
    if (def->slot == SLOT_WEAPON) return weapon_family(def->id)-1;
    if (def->kind == KIND_SHIELD) return ITEM_SHIELD-1;
    if (def->id <= ITEM_TALISMAN)
        return def->id - 1;
    switch (def->slot)
    {
        case SLOT_HEAD:  return def->kind == KIND_PLATE ? 9 : def->kind == KIND_CLOTH ? 11 : 10;
        case SLOT_BODY:  return 12;
        case SLOT_HANDS: return 13;
        case SLOT_LEGS:  return 14;
        case SLOT_RING:  return 15;
        default:         return 16;
    }
}

static void draw_icon(int icon, int x, int y, int ramp)
{
    ui_sprite(icon % 10 * 24, SHEET_ITEMS + icon / 10 * 24, 24, 24, x, y, ramp);
}

void bag_icon(const Item *item, int x, int y)
{
    draw_icon(item_icon(content_item(item->base_id)), x, y, item_ramp(item));
    // Rúna és kő jele a sarkában
    if (item->affixes[EXTRA_RUNE].extra)
        ui_fill(x + 2, y + 19, 3, 3, UI_RAMP(RAMP_RARITY + 3, 3));
    if (item->affixes[EXTRA_GEM].extra)
        ui_fill(x + 6, y + 19, 3, 3, UI_GOLD);
}

void bag_icon_small(const Item *item, int x, int y)
{
    int icon = item_icon(content_item(item->base_id)), ramp = item_ramp(item);
    for (int v = 0; v < 16; v++)
        for (int u = 0; u < 16; u++)
        {
            int color = ui_sheet(icon % 10 * 24 + u * 3 / 2, SHEET_ITEMS + icon / 10 * 24 + v * 3 / 2);
            if (color)
                ui_row(y + v)[x + u] = color < 5 ? UI_RAMP(ramp, color - 1) : color;
        }
}

static void draw_cell(const Item *item, int x, int y, bool is_selected)
{
    if (item->base_id)
    {
        ui_outline(x, y, 24, 24, UI_RAMP(RAMP_RARITY + item->rarity, item->rarity ? 2 : 0));
        bag_icon(item, x, y);
    }
    if (is_selected)
    {
        ui_outline(x - 1, y - 1, 26, 26, UI_WHITE);
        ui_outline(x, y, 24, 24, UI_GOLD);
    }
}

static void doll_layer(int layer, int ramp)
{
    ui_sprite_double(layer % 10 * 24, SHEET_DOLL + layer / 10 * 32, 24, 32, DOLL_X, DOLL_Y, ramp);
}

static void doll_item(const Item *item, int layer)
{
    if (item->base_id)
        doll_layer(layer, item_ramp(item));
}

// A baba színsora a kobold saját színéből, sötéttől világosig.
static void tint(int ramp, uint16_t color)
{
    static const uint8_t dark[] = { 20, 9, 0 };
    for (int i = 0; i < 3; i++)
        ui_color(UI_RAMP(ramp, i), gear_mix(color, 0, dark[i]));
    ui_color(UI_RAMP(ramp, 3), gear_mix(color, 0x7fff, 9));
}

// Vázlat: a pontos frizura fent, a koboldon látszik.
static int hair_layer(int hair)
{
    switch (hair)
    {
        case HAIR_BALD: return -1;
        case HAIR_SPIKY: case HAIR_MOHAWK: case HAIR_PUNK: case HAIR_SAMURAI: case HAIR_BUN: return DOLL_CREST;
        case HAIR_DREADS: case HAIR_LONG: case HAIR_PIGTAILS: case HAIR_BRAID: case HAIR_CURLY: case HAIR_MANE:
        case HAIR_EMO: return DOLL_LONG;
        default: return DOLL_SHORT;
    }
}

static void draw_doll(const Hero *hero)
{
    const Item *worn = hero->equipment;
    const ItemDef *offhand = content_item(worn[SLOT_OFFHAND].base_id);
    const ItemDef *head = content_item(worn[SLOT_HEAD].base_id);
    const ItemDef *body = content_item(worn[SLOT_BODY].base_id);
    const KoboldLook *look = &hero->look;
    int skin = RAMP_FREE, hair = RAMP_FREE + 1, horn = RAMP_FREE + 2;
    tint(skin, look_color(look, LOOK_SKIN));
    tint(hair, look_color(look, LOOK_HAIR_COLOR));
    tint(horn, look_color(look, LOOK_HORN_COLOR));

    doll_layer(DOLL_BODY, skin);
    doll_item(&worn[SLOT_LEGS], DOLL_LEGS);
    if (body)
    {
        int layer=body->kind==KIND_PLATE?DOLL_PLATE:body->kind==KIND_CLOTH?DOLL_ROBE:DOLL_SOFT;
        tint(RAMP_FREE+3,gear_of(&worn[SLOT_BODY]).main);
        doll_layer(layer,RAMP_FREE+3);
    }
    if (head)
        doll_item(&worn[SLOT_HEAD], head->kind == KIND_PLATE ? DOLL_HELMET
                                    : head->kind == KIND_CLOTH ? DOLL_HAT : DOLL_HOOD);
    else if (hair_layer(look->hair) >= 0)
        doll_layer(hair_layer(look->hair), hair);
    if (look->ears != EARS_NONE)
        doll_layer(look->ears == EARS_FLOPPY ? DOLL_FLOPPY : DOLL_EARS, skin);
    if (look->horns != HORNS_NONE)
        doll_layer(DOLL_HORNS, horn);
    doll_item(&worn[SLOT_WEAPON], DOLL_WEAPON + weapon_family(worn[SLOT_WEAPON].base_id) - ITEM_SWORD);
    doll_item(&worn[SLOT_OFFHAND],
              offhand && offhand->kind == KIND_SHIELD ? DOLL_SHIELD : DOLL_TALISMAN);
    doll_item(&worn[SLOT_HANDS], DOLL_HANDS);

    char level[16];
    snprintf(level, sizeof(level), "%d. szint", hero->progress.level);
    ui_text_center(61, 4, ui_name(content_class(hero->progress.class_id)->name), UI_GOLD, true);
    ui_text_center(61, 14, level, UI_CREAM, true);
    card(33, 91, 57, 18, DEEP);
    ui_text_center(61, 94, "Festés", MINT, true);
}

static const struct
{
    StatId stat;
    const char *name;
} shown_stats[] = {
    { STAT_ATTACK, "támadás" }, { STAT_ARMOR, "páncél" }, { STAT_HP, "élet" },
    { STAT_MANA, "füst" },      { STAT_CRIT, "krit" },
};

// A kritikus esély ezrelékben van: 25 -> 2,5%
static void format_stat(char *out, int size, int stat, int value, const char *sign)
{
    if (stat == STAT_CRIT)
        snprintf(out, size, "%s%d,%d%% ", sign, value / 10, value % 10);
    else
        snprintf(out, size, "%s%d ", sign, value);
}

static void draw_stats(const Hero *hero, const Item *item)
{
    Stats now, then;
    static const Item nothing;
    bool in_bag = selected < BAG_MAX;
    char text[24];
    int shown = 0;

    hero_stats(hero, NULL, &now);
    then = now;
    if (item && in_bag)
        hero_stats(hero, item, &then);
    else if (item)
    {
        // A viselt tárgynál azt mutatja, mennyit ad.
        Hero bare = *hero;
        bare.equipment[selected - BAG_MAX] = nothing;
        hero_stats(&bare, NULL, &now);
    }

    for (unsigned i = 0; i < sizeof(shown_stats) / sizeof(shown_stats[0]); i++)
    {
        int stat = shown_stats[i].stat;
        int value = item ? then.value[stat] - now.value[stat] : now.value[stat];
        if (item && value == 0)
            continue;
        int x = 9 + shown % 2 * 76, y = 124 + shown / 2 * 9;
        int color = !item ? UI_INK : value > 0 ? UI_SMOKE_DARK : UI_LIFE_DARK;
        format_stat(text, sizeof(text), stat, value < 0 ? -value : value,
                    !item ? "" : value > 0 ? "+" : "-");
        x += ui_text(x, y, text, color, false);
        ui_text(x, y, shown_stats[i].name, UI_INK, false);
        shown++;
    }
    if (!shown)
        ui_text(9, 124, "Ugyanolyan jó, mint a mostani.", UI_INK, false);
}

static void draw_info(const Hero *hero)
{
    const Item *item = selected_item(hero);
    if (item)
    {
        char rarity[24];
        snprintf(rarity, sizeof(rarity), "%d. %s", hero_item_level(item), ui_name(content_rarity(item->rarity)->name));
        const char *name=ui_name(content_item(item->base_id)->name);
        if(ui_text_width(name)+ui_text_width(rarity)>139)
            snprintf(rarity,sizeof(rarity),"%d.",hero_item_level(item));
        ui_text(9, 113, name, UI_INK, false);
        ui_text(152 - ui_text_width(rarity), 113, rarity, UI_RAMP(RAMP_RARITY + item->rarity, 0), false);
    }
    else
    {
        int free=0;
        for(int i=0;i<hero->bag_size;i++) free+=!hero->bag[i].base_id;
        char text[32];
        snprintf(text,sizeof(text),"Táska   %d / %d",hero->bag_size-free,hero->bag_size);
        ui_text(9,113,text,UI_INK,false);
        if(hero->bag_size>BAG_SIZE)
        {
            snprintf(text,sizeof(text),"%d. / 2 lap",page+1);
            ui_text(152-ui_text_width(text),113,text,UI_LIFE_DARK,false);
        }
    }

    if (notice)
        ui_text(9, 124, notice, UI_LIFE_DARK, false);
    else if (item && !hero_can_wear(hero, item))
        ui_text(9, 124, why_not(hero, item), UI_LIFE_DARK, false);
    else if(item && item->base_id>=ITEM_ROOT && item->base_id<=ITEM_STAR)
    {
        static const char *effects[]={"Gyorsabb italozás","Hosszabb kitérés","Mana kitéréskor"};
        ui_text(9,124,effects[item->base_id-ITEM_ROOT],UI_LIFE_DARK,false);
    }
    else if(item && item_power_text(item))
        ui_text(9,124,item_power_text(item),UI_LIFE_DARK,false);
    else if(item && weapon_perk(item->base_id)->text)
    {
        ui_text(9,124,weapon_perk(item->base_id)->text,UI_LIFE_DARK,false);
    }
    else
        draw_stats(hero, item);
    char text[64];
    int set = item ? set_of(item->base_id) : SET_NONE;
    if (set && !notice)
    {
        // Két darabig a kisebb, utána a nagyobb hatást hirdeti.
        int worn = set_worn(hero->equipment, set);
        snprintf(text, sizeof(text), "%d/4 %s", worn, set_text(set, worn >= 2));
        ui_text(9, 142, text, UI_LIFE_DARK, false);
    }
    else if (!item && !notice && pocket_count())
    {
        snprintf(text, sizeof(text), "Limlom: %d", pocket_count());
        ui_text(85, 142, text, UI_INK, false);
    }
}

static void draw_button(int y, const char *text, bool enabled)
{
    ui_text_center(BUTTON_X + BUTTON_W / 2, y + 5, text, enabled ? UI_CREAM : UI_TAN, true);
    if (!enabled)
        ui_darken(BUTTON_X + 4, y + 4, BUTTON_W - 8, BUTTON_H - 8);
}

void bag_draw(const Hero *hero)
{
    if (!changed)
        return;
    changed = false;

    ui_background(SHEET_BAG, 0, 0, UI_WIDTH, VIEW_H);
    for (int i = 0; i < SLOT_COUNT; i++)
    {
        static const uint8_t empty_icon[SLOT_COUNT] = { 0, 7, 9, 12, 13, 14, 15, 16 };
        int slot = slot_order[i];
        int x = (i < 4 ? 2 : 93) + 1, y = 3 + i % 4 * SLOT_STEP + 1;
        draw_cell(&hero->equipment[slot], x, y, selected == BAG_MAX + slot);
        if (!hero->equipment[slot].base_id)
            draw_icon(empty_icon[slot], x, y, RAMP_GHOST);
    }
    for (int i = 0; i < BAG_SIZE; i++)
    {
        int slot = page * BAG_SIZE + i, x = CELL_X + i % COLUMNS * CELL, y = CELL_Y + i / COLUMNS * CELL;
        if (slot < hero->bag_size)
            draw_cell(&hero->bag[slot], x, y, selected == slot);
        else
            ui_darken(x, y, 24, 24);
    }
    draw_doll(hero);
    draw_info(hero);

    const Item *item = selected_item(hero);
    draw_button(WEAR_Y,!item?"Rendezés":selected>=BAG_MAX?"Levesz":"Felvesz",
                !item || (selected>=BAG_MAX?selected!=BAG_MAX+SLOT_WEAPON:hero_can_wear(hero,item)));
    draw_button(DROP_Y, confirm ? "Megerősít" : "Eldob", item && selected < BAG_MAX);
}
