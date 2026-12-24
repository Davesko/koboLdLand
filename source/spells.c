#include "spells.h"

#include <string.h>

#include "creature.h"
#include "effects.h"
#include "gfx.h"
#include "ground.h"
#include "sfx.h"
#include "world.h"

#define FIRE   RGB15(31, 15, 3)
#define EMBER  RGB15(31, 25, 6)
#define ICE    RGB15(14, 26, 31)
#define FROST  RGB15(26, 30, 31)
#define ZAP    RGB15(31, 30, 14)
#define VENOM  RGB15(12, 28, 6)
#define VOID   RGB15(20, 7, 31)
#define ARCANE RGB15(28, 14, 31)
#define HOLY   RGB15(17, 31, 16)
#define BLOOD  RGB15(31, 5, 6)
#define STONE  RGB15(20, 18, 16)
#define GOLDEN RGB15(31, 24, 7)
#define WATER  RGB15(6, 17, 31)
#define SMOG   RGB15(15, 15, 17)

typedef enum
{
    SLASH, ARROW, ORB, SHARD, ROCK, STRIKE, DASH, AURA, WAVE,
    // Az égből vagy a földből érkezők, a térképen célozva
    FALL_ARROWS, FALL_METEOR, FALL_SHARDS, FALL_BLADES, FALL_ROCKS, FALL_KEG, FALL_LEAP,
    GROW_VORTEX, GROW_RUNE, GROW_STORM,
} Shape;

typedef enum { SPARKS, FLAMES, FROSTY, THUNDER, RUBBLE, FUMES, LIGHT, DARK } Impact;

typedef struct
{
    uint8_t shape, impact;
    rgb main, second;
} Look;

static const Look looks[] = {
    [SKILL_HEAVY_STRIKE] = { SLASH, SPARKS, GOLDEN, WHITE },
    [SKILL_WHIRLWIND] = { WAVE, SPARKS, GOLDEN, WHITE },
    [SKILL_SKYBREAKER] = { FALL_LEAP, RUBBLE, GOLDEN, EMBER },
    [SKILL_SHIELD_BASH] = { SLASH, SPARKS, ICE, WHITE },
    [SKILL_CHARGE] = { DASH, RUBBLE, GOLDEN, WHITE },
    [SKILL_IRON_WALL] = { AURA, LIGHT, ICE, WHITE },
    [SKILL_SUNDER] = { SLASH, SPARKS, BLOOD, GOLDEN },
    [SKILL_BATTLE_CRY] = { AURA, FLAMES, BLOOD, GOLDEN },
    [SKILL_BANNER] = { AURA, LIGHT, HOLY, GOLDEN },
    [SKILL_AIMED_SHOT] = { ARROW, SPARKS, GOLDEN, WHITE },
    [SKILL_PIERCE] = { ARROW, SPARKS, ICE, WHITE },
    [SKILL_ARROW_RAIN] = { FALL_ARROWS, SPARKS, GOLDEN, WHITE },
    [SKILL_SNARE_TRAP] = { ROCK, FUMES, GOLDEN, STONE },
    [SKILL_POISON_ARROW] = { ARROW, FUMES, VENOM, HOLY },
    [SKILL_POWDER_KEG] = { FALL_KEG, FLAMES, FIRE, EMBER },
    [SKILL_HUNT_MARK] = { ARROW, DARK, BLOOD, WHITE },
    [SKILL_BACKSTEP] = { ARROW, SPARKS, ICE, WHITE },
    [SKILL_PACK_CALL] = { AURA, FLAMES, GOLDEN, FIRE },
    [SKILL_FIREBALL] = { ORB, FLAMES, FIRE, EMBER },
    [SKILL_FLAME_WAVE] = { WAVE, FLAMES, FIRE, EMBER },
    [SKILL_METEOR] = { FALL_METEOR, FLAMES, FIRE, EMBER },
    [SKILL_ICE_LANCE] = { SHARD, FROSTY, ICE, FROST },
    [SKILL_FROST_NOVA] = { WAVE, FROSTY, ICE, FROST },
    [SKILL_BLIZZARD] = { FALL_SHARDS, FROSTY, ICE, FROST },
    [SKILL_ARCANE_MARK] = { ORB, DARK, ARCANE, WHITE },
    [SKILL_ARCANE_SHIELD] = { AURA, LIGHT, ARCANE, ICE },
    [SKILL_VORTEX] = { GROW_VORTEX, DARK, VOID, ARCANE },
    [SKILL_LIGHTNING] = { STRIKE, THUNDER, ZAP, WHITE },
    [SKILL_CHAIN_BOLT] = { STRIKE, THUNDER, ICE, WHITE },
    [SKILL_STORM] = { GROW_STORM, THUNDER, ZAP, ICE },
    [SKILL_HEAL] = { AURA, LIGHT, HOLY, WHITE },
    [SKILL_TIDE] = { WAVE, FROSTY, WATER, FROST },
    [SKILL_HEALING_RAIN] = { AURA, LIGHT, HOLY, WATER },
    [SKILL_FIRE_TOTEM] = { ROCK, FLAMES, FIRE, EMBER },
    [SKILL_STONE_SKIN] = { AURA, RUBBLE, STONE, GOLDEN },
    [SKILL_ANCESTORS] = { AURA, DARK, ARCANE, GOLDEN },
    [SKILL_VENOM_EDGE] = { SLASH, FUMES, VENOM, HOLY },
    [SKILL_TOXIC_CLOUD] = { ORB, FUMES, VENOM, HOLY },
    [SKILL_FINISH] = { SLASH, DARK, BLOOD, WHITE },
    [SKILL_SHADOWSTEP] = { DASH, DARK, VOID, ARCANE },
    [SKILL_SMOKE_BOMB] = { WAVE, FUMES, SMOG, WHITE },
    [SKILL_MIDNIGHT] = { FALL_BLADES, DARK, VOID, WHITE },
    [SKILL_SAP] = { SLASH, SPARKS, GOLDEN, WHITE },
    [SKILL_FAN] = { WAVE, SPARKS, FROST, WHITE },
    [SKILL_BLOODLUST] = { AURA, DARK, BLOOD, FIRE },
    [SKILL_RUNE_BLOW] = { SLASH, FROSTY, ICE, WHITE },
    [SKILL_RUNE_MARK] = { ORB, THUNDER, ICE, WHITE },
    [SKILL_RUNE_BURST] = { GROW_RUNE, THUNDER, ICE, GOLDEN },
    [SKILL_BASTION] = { AURA, RUBBLE, ICE, STONE },
    [SKILL_ANCHOR] = { WAVE, DARK, VOID, ICE },
    [SKILL_OATH] = { AURA, LIGHT, GOLDEN, ICE },
    [SKILL_STONE_THROW] = { ROCK, RUBBLE, STONE, GOLDEN },
    [SKILL_QUAKE] = { WAVE, RUBBLE, STONE, GOLDEN },
    [SKILL_LANDSLIDE] = { FALL_ROCKS, RUBBLE, STONE, FIRE },
};

#define FLIGHTS 10
#define MARKS   12
#define NUMBERS 14

// Úton lévő támadás.
typedef struct
{
    bool used;
    uint8_t age, fly, size; // size: 0 gyenge, 1 nagy, 2 tökéletes
    int8_t mob;             // -1: egy hely a célja
    int16_t radius;         // 1/16 mező
    Look look;
    int32_t from[3], to[3];
} Flight;

// Ami a becsapódás után még látszik.
typedef enum { SHOCK, BOLT, PILLAR, SPIKES, CRESCENT, DOME } MarkKind;
typedef struct
{
    uint8_t kind, age, life;
    int16_t yaw;
    int32_t x, y, z, radius, height;
    rgb color;
} Mark;

typedef struct
{
    uint8_t age;
    int32_t x, y, z;
    int value;
    int16_t size;
    rgb color;
} Number;

static Flight flights[FLIGHTS];
static Mark marks[MARKS];
static Number numbers[NUMBERS];
static int mark_cursor, number_cursor;
static uint8_t last_cast[NET_MAX_PLAYERS], last_event;
static uint32_t known[NET_MAX_PLAYERS];
static uint16_t last_hp[MOB_COUNT], last_my_hp;
static uint8_t last_kind[MOB_COUNT], flash[MOB_COUNT];
static uint8_t last_pulse[NET_MAX_PLAYERS];
static int shake, aim_range, ticks;
static int32_t ear_x, ear_z; // Innen hallgatjuk a hangokat

void spells_init(void)
{
    memset(flights, 0, sizeof(flights));
    memset(marks, 0, sizeof(marks));
    memset(numbers, 0, sizeof(numbers));
    memset(known, 0, sizeof(known));
    memset(last_kind, 0, sizeof(last_kind));
    memset(flash, 0, sizeof(flash));
    shake = aim_range = last_my_hp = 0;
}

int spells_flash(int mob) { return flash[mob]; }
void spells_aim(int range) { aim_range = range; }

int32_t spells_shake(void)
{
    return shake ? sinLerp((ticks & 8191) * 9000 & 32767) * shake / 90 : 0;
}

static int32_t distance(int32_t x, int32_t z) { return fx_length(x - ear_x, z - ear_z); }

static void quake(int amount, int32_t x, int32_t z)
{
    if (distance(x, z) < FX(9) && amount > shake)
        shake = amount;
}

static void add_mark(Mark mark)
{
    marks[mark_cursor] = mark;
    mark_cursor = (mark_cursor + 1) % MARKS;
}

static void add_number(int32_t x, int32_t y, int32_t z, int value, int size, rgb color)
{
    // Egymás mellé, hogy a gyors találatok ne takarják el egymást.
    int side = (number_cursor % 3 - 1) * 1100;
    numbers[number_cursor] = (Number){ 1, x + side, y, z + side / 2, value, size, color };
    number_cursor = (number_cursor + 1) % NUMBERS;
}

static void impact(const Look *look, int32_t x, int32_t z, int radius, int size)
{
    int32_t y = world_height(x, z), area = radius ? radius * 256 : FX(0.5);
    int amount = radius >= 44 ? 24 : 9 + size * 5;
    if (radius || size)
        add_mark((Mark){ .kind = SHOCK, .life = radius >= 44 ? 22 : 14, .x = x, .z = z,
                         .radius = area + FX(0.3), .color = look->main });
    switch (look->impact)
    {
        case FLAMES:
            effects_fire(x, y + FX(0.2), z, area * 2 / 3, amount);
            effects_burst(x, y + FX(0.5), z, look->second);
            if (radius >= 44)
                effects_cloud(x, y, z, area / 2, 8, RGB15(9, 8, 8));
            break;
        case FROSTY:
            add_mark((Mark){ .kind = SPIKES, .life = radius ? 40 : 18, .x = x, .z = z,
                             .radius = area, .color = look->main });
            effects_burst(x, y + FX(0.4), z, look->second);
            break;
        case THUNDER:
            add_mark((Mark){ .kind = BOLT, .life = 14, .x = x, .y = y, .z = z, .height = FX(5),
                             .color = look->main });
            effects_burst(x, y + FX(0.3), z, look->second);
            break;
        case RUBBLE:
            for (int i = 0; i < 4 + amount / 4; i++)
                effects_dust(x + sinLerp(i * 5000 & 32767) * (area >> 8) / 24, y,
                             z + cosLerp(i * 5000 & 32767) * (area >> 8) / 24);
            effects_burst(x, y + FX(0.2), z, look->second);
            break;
        case FUMES:
            effects_cloud(x, y, z, area * 2 / 3, 5 + amount / 3, look->main);
            break;
        case LIGHT:
            effects_rise(x, y + FX(0.4), z, FX(0.5), 12, look->main);
            break;
        case DARK:
            effects_cloud(x, y, z, area / 2, 4 + amount / 5, look->main);
            effects_burst(x, y + FX(0.6), z, look->second);
            break;
        default:
            effects_burst(x, y + FX(0.5), z, look->main);
            if (size)
                effects_burst(x, y + FX(0.6), z, look->second);
    }
    if (radius >= 44)
    {
        quake(16, x, z);
        sfx_play(SFX_BOOM, distance(x, z));
    }
    else
    {
        quake(size == 2 ? 9 : size ? 4 : 0, x, z);
        sfx_play(look->impact == THUNDER ? SFX_ZAP : look->impact == FROSTY ? SFX_ICE
                 : size == 2 ? SFX_CRIT : SFX_HIT, distance(x, z));
    }
}

static Look weapon_look(int weapon, int rarity)
{
    rgb shine = rarity ? rarity_color(rarity) : WHITE;
    if((weapon>=ITEM_RIME && weapon<=ITEM_QUAKE) || item_calling(weapon))
    {
        int family=weapon_family(weapon);
        int shape=content_item(weapon)->kind==KIND_CHAKRAM?SHARD:
                  family==ITEM_BOW?ARROW:family==ITEM_WAND || family==ITEM_STAFF?ORB:SLASH;
        switch(weapon_perk(weapon)->perk)
        {
            case PERK_CHILL: case PERK_SLOW: return (Look){shape,FROSTY,ICE,FROST};
            case PERK_BRAND: return (Look){shape,THUNDER,GOLDEN,ZAP};
            case PERK_DRAIN: case PERK_EXECUTE: return (Look){shape,DARK,BLOOD,ARCANE};
            case PERK_HEAL3: return (Look){shape,LIGHT,HOLY,WHITE};
            case PERK_POISON: return (Look){shape,FUMES,VENOM,WHITE};
            case PERK_WAVE: return (Look){shape,FLAMES,FIRE,EMBER};
            default: return (Look){shape,SPARKS,ARCANE,shine};
        }
    }
    switch (weapon_family(weapon))
    {
        case ITEM_DAGGER: if (weapon == ITEM_CHAKRAM) return (Look){ SHARD, FUMES, VENOM, WHITE };
                         return (Look){ SLASH, SPARKS, shine, GOLDEN };
        case ITEM_BOW:   return (Look){ ARROW, SPARKS, GOLDEN, shine };
        case ITEM_STAFF: return (Look){ ORB, SPARKS, rarity ? shine : ICE, WHITE };
        case ITEM_WAND:  return (Look){ ORB, SPARKS, rarity ? shine : ARCANE, WHITE };
        default:         return (Look){ SLASH, SPARKS, shine, GOLDEN };
    }
}

static Look bomb_look(const GoodDef *bomb)
{
    switch (bomb->effect)
    {
        case STATUS_SLOW: return (Look){ ROCK, FUMES, VENOM, HOLY };
        case STATUS_STUN: return (Look){ ROCK, THUNDER, WHITE, ZAP };
        case STATUS_MARK: return (Look){ ROCK, FLAMES, GOLDEN, BLOOD };
        default:          return (Look){ ROCK, FLAMES, FIRE, EMBER };
    }
}

static void start_cast(const HostPacket *view, const Hero *hero, int i)
{
    const NetReward *r = &view->rewards[i];
    bool basic = r->cast >= CAST_LIGHT;
    const SkillDef *s = basic ? NULL : content_skill(r->cast);
    const GoodDef *bomb = basic ? NULL : craft_good(r->cast - CAST_GOOD);
    if (!basic && !s && !bomb)
        return;
    Flight f = { .used = true, .fly = r->fly, .mob = r->aim ? r->aim - 1 : -1 };
    f.look = basic ? weapon_look(view->players[i].weapon, r->rarity) : bomb ? bomb_look(bomb) : looks[s->id];
    f.size = basic ? r->cast - CAST_LIGHT : 1;
    f.radius = s ? s->radius : bomb ? craft_blast_radius(r->cast - CAST_GOOD) : 0;
    // A jobb kezéből indul.
    f.from[0] = hero->x + sinLerp(hero->yaw) / 2 - cosLerp(hero->yaw) / 4;
    f.from[1] = hero->y + FX(0.7);
    f.from[2] = hero->z + cosLerp(hero->yaw) / 2 + sinLerp(hero->yaw) / 4;
    f.to[0] = r->cast_x * 256;
    f.to[2] = r->cast_y * 256;
    f.to[1] = world_height(f.to[0], f.to[2]);
    int32_t far = distance(hero->x, hero->z);

    switch (f.look.shape)
    {
        case SLASH:
            add_mark((Mark){ .kind = CRESCENT, .life = 9, .x = hero->x, .y = hero->y + FX(0.55),
                             .z = hero->z, .yaw = hero->yaw, .radius = FX(1.1) + f.size * FX(0.25),
                             .color = f.look.main });
            sfx_play(SFX_SWING, far);
            break;
        case AURA:
            add_mark((Mark){ .kind = PILLAR, .life = 34, .x = f.to[0], .z = f.to[2],
                             .radius = FX(0.45), .height = FX(3), .color = f.look.main });
            add_mark((Mark){ .kind = DOME, .life = 40, .x = f.to[0], .z = f.to[2],
                             .radius = FX(0.8), .color = f.look.second });
            add_mark((Mark){ .kind = SHOCK, .life = 24, .x = f.to[0], .z = f.to[2],
                             .radius = f.radius ? f.radius * 128 : FX(1), .color = f.look.main });
            impact(&(Look){ AURA, f.look.impact, f.look.main, f.look.second }, f.to[0], f.to[2], 0, 0);
            sfx_play(SFX_BLESS, far);
            return;
        case STRIKE:
            // Vízszintes villám a kéztől a célpontig, aztán az égből is lecsap.
            add_mark((Mark){ .kind = BOLT, .life = 12, .x = f.to[0], .y = f.to[1] + FX(0.5),
                             .z = f.to[2], .yaw = fx_heading(f.from[0] - f.to[0], f.from[2] - f.to[2]),
                             .radius = fx_length(f.from[0] - f.to[0], f.from[2] - f.to[2]),
                             .color = f.look.main });
            break;
        case DASH:
            effects_cloud(hero->x, hero->y, hero->z, FX(0.3), 6, f.look.main);
            sfx_play(SFX_DODGE, far);
            break;
        default:
            sfx_play(f.look.shape == ARROW || basic ? SFX_SHOT : SFX_CAST, far);
    }
    if (!f.fly)
    {
        impact(&f.look, f.to[0], f.to[2], f.radius, f.size);
        return;
    }
    int k = 0;
    while (k < FLIGHTS - 1 && flights[k].used)
        k++;
    flights[k] = f;
}

static void flight_point(const Flight *f, int age, int32_t out[3])
{
    for (int k = 0; k < 3; k++)
        out[k] = f->from[k] + (f->to[k] - f->from[k]) * age / f->fly;
    if (f->look.shape == ROCK) // Ívben száll
        out[1] += sinLerp(age * 16384 / f->fly) * 3 / 2;
}

static void move_flight(Flight *f)
{
    if (f->mob >= 0)
        creature_place(f->mob, &f->to[0], &f->to[2]);
    f->to[1] = world_height(f->to[0], f->to[2]) + (f->mob >= 0 ? FX(0.45) : 0);
    int32_t at[3];
    flight_point(f, f->age, at);
    int size = 420 + f->size * 170;
    switch (f->look.shape)
    {
        case ORB:
            effects_trail(at[0], at[1], at[2], f->look.main, size);
            effects_trail(at[0], at[1], at[2], f->look.second, size * 2 / 3);
            if (f->look.impact == FLAMES)
                effects_fire(at[0], at[1], at[2], 100, 1);
            break;
        case ARROW: case SHARD:
            effects_trail(at[0], at[1], at[2], f->look.main, size * 2 / 3);
            break;
        case ROCK:
            if (f->age % 3 == 0)
                effects_dust(at[0], at[1], at[2]);
            break;
        case FALL_METEOR:
        {
            int left = f->fly - f->age;
            effects_fire(f->to[0] + left * 260, f->to[1] + left * 900, f->to[2] - left * 160, 700, 2);
            break;
        }
        case GROW_VORTEX:
            effects_rise(f->to[0], f->to[1] + FX(0.2), f->to[2], f->radius * 180, 1, f->look.second);
            break;
        case GROW_STORM:
            if (f->age % 9 == 4)
            {
                int turn = f->age * 3100 & 32767;
                int32_t x = f->to[0] + fx_mul(sinLerp(turn), f->radius * 190);
                int32_t z = f->to[2] + fx_mul(cosLerp(turn), f->radius * 190);
                add_mark((Mark){ .kind = BOLT, .life = 8, .x = x, .y = world_height(x, z), .z = z,
                                 .height = FX(5), .color = f->look.second });
                sfx_play(SFX_ZAP, distance(x, z));
            }
            break;
        default:
            break;
    }
    if (++f->age < f->fly)
        return;
    impact(&f->look, f->to[0], f->to[2], f->radius, f->size);
    f->used = false;
}

static void watch_mobs(const HostPacket *view)
{
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &view->mobs[j];
        if (flash[j])
            flash[j]--;
        if (m->kind && m->kind == last_kind[j] && m->hp < last_hp[j])
        {
            int32_t x, z;
            creature_place(j, &x, &z);
            int lost = last_hp[j] - m->hp;
            bool crit = m->state & MOB_CRIT, tick = lost * 40 < m->max_hp && !crit;
            if (distance(x, z) < FX(11))
            {
                add_number(x, world_height(x, z) + creature_height(m->kind) + FX(0.2), z, lost, crit ? 860 : 560,
                           crit ? RGB15(31, 27, 5) : tick && m->state & MOB_POISONED ? HOLY : WHITE);
                flash[j] = 7;
                if (!m->hp)
                {
                    int32_t y = world_height(x, z);
                    effects_burst(x, y + FX(0.5), z, GOLDEN);
                    effects_puff(x, y, z);
                }
            }
        }
        last_hp[j] = m->hp;
        last_kind[j] = m->kind;
    }
}

void spells_update(const HostPacket *view, const Hero heroes[], int local)
{
    const NetReward *mine = &view->rewards[local];
    const Hero *me = &heroes[local];
    ear_x = me->x;
    ear_z = me->z;
    ticks++;
    if (shake)
        shake--;

    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const NetReward *r = &view->rewards[i];
        uint32_t id = view->players[i].id;
        if (id && known[i] == id && distance(heroes[i].x, heroes[i].z) < FX(12))
        {
            if (r->casts != last_cast[i])
                start_cast(view, &heroes[i], i);
            if (r->pulse > last_pulse[i])
            {
                // A harmadik találat visszhangja
                Look echo = weapon_look(view->players[i].weapon, r->rarity);
                echo.impact = SPARKS;
                impact(&echo, r->mark_x * 256, r->mark_y * 256, 30, 1);
            }
        }
        known[i] = id;
        last_cast[i] = r->casts;
        last_pulse[i] = r->pulse;
    }

    for (int i = 0; i < FLIGHTS; i++)
        if (flights[i].used)
            move_flight(&flights[i]);
    for (int i = 0; i < MARKS; i++)
        if (marks[i].life && ++marks[i].age >= marks[i].life)
            marks[i].life = 0;
    for (int i = 0; i < NUMBERS; i++)
        if (numbers[i].age && ++numbers[i].age > 44)
            numbers[i].age = 0;
    watch_mobs(view);

    if (last_my_hp && mine->hp && mine->hp != last_my_hp)
    {
        int change = mine->hp - last_my_hp;
        if (change < 0)
        {
            add_number(me->x, me->y + FX(1.5), me->z, -change, 380, BLOOD);
            sfx_play(SFX_HURT, 0);
            quake(-change * 6 > mine->max_hp ? 12 : 5, me->x, me->z);
        }
        else if (change * 40 > mine->max_hp)
            add_number(me->x, me->y + FX(1.5), me->z, change, 380, HOLY);
    }
    last_my_hp = mine->hp;
    if (mine->events != last_event && known[local])
    {
        rgb color = mine->event == EVENT_TEAM || mine->event == EVENT_FUSE ? ARCANE : mine->event == EVENT_DODGE ? ICE : GOLDEN;
        effects_rise(me->x, me->y + FX(0.6), me->z, FX(0.4), 10, color);
        sfx_play(mine->event == EVENT_DODGE ? SFX_DODGE : mine->event == EVENT_FUSE ? SFX_BOOM : SFX_CRIT, 0);
        if (mine->event == EVENT_FUSE)
        {
            // Ott csap fel, ahová a saját varázslatom szólt.
            int32_t x = mine->cast_x * 256, z = mine->cast_y * 256, y = world_height(x, z);
            for (int k = 0; k < 6; k++)
                effects_burst(x + sinLerp(k * 32768 / 6) * 3 / 2, y + FX(0.5), z + cosLerp(k * 32768 / 6) * 3 / 2,
                              k & 1 ? GOLDEN : ARCANE);
            effects_rise(x, y + FX(0.3), z, FX(1.4), 16, ARCANE);
            quake(10, x, z);
        }
    }
    last_event = mine->events;
}

// --- Rajz --------------------------------------------------------------------

static void solid(int id) { glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(id) | POLY_FOG); }
static void glass(int alpha, int id)
{
    glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(id) | POLY_FOG);
}

static void beam(int32_t ax, int32_t ay, int32_t az, int32_t bx, int32_t by, int32_t bz,
                 int32_t half, int tile, rgb color)
{
    gfx_color(color, 31);
    gfx_beam((int32_t[]){ ax, ay, az }, (int32_t[]){ bx, by, bz }, half, tile);
}

// Törött vonalú villám, minden harmadik képkockában más.
static void lightning(int32_t ax, int32_t ay, int32_t az, int32_t bx, int32_t by, int32_t bz,
                      int seed, rgb color)
{
    enum { STEPS = 6 };
    int32_t px = ax, py = ay, pz = az;
    for (int i = 1; i <= STEPS; i++)
    {
        int bend = i == STEPS ? 0 : 1100;
        int32_t x = ax + (bx - ax) * i / STEPS + fx_mul(sinLerp((seed * 7919 + i * 12007) & 32767), bend);
        int32_t y = ay + (by - ay) * i / STEPS + fx_mul(sinLerp((seed * 5003 + i * 9001) & 32767), bend / 2);
        int32_t z = az + (bz - az) * i / STEPS + fx_mul(sinLerp((seed * 3001 + i * 15013) & 32767), bend);
        beam(px, py, pz, x, y, z, 620, TILE_PLAIN, color);
        beam(px, py, pz, x, y, z, 240, TILE_PLAIN, WHITE);
        px = x, py = y, pz = z;
    }
}

static void falling(const Flight *f, int count, int32_t length, int32_t half, int tile, rgb color)
{
    for (int i = 0; i < count; i++)
    {
        // Mind más pillanatban ér földet, az utolsó a becsapódáskor.
        int due = f->fly - i * 20 / count, left = due - f->age;
        if (left < 0 || left > 16)
            continue;
        int turn = (i * 12553 + 4000) & 32767, out = f->radius * (60 + i * 53 % 180);
        int32_t x = f->to[0] + fx_mul(sinLerp(turn), out), z = f->to[2] + fx_mul(cosLerp(turn), out);
        int32_t y = world_height(x, z) + left * 1500;
        beam(x + left * 60, y + length, z, x, y, z, half, tile, color);
    }
}

static void draw_flight(const Flight *f, int frame)
{
    const Look *l = &f->look;
    int32_t at[3], tail[3];
    flight_point(f, f->age, at);
    flight_point(f, f->age > 2 ? f->age - 2 : 0, tail);
    int32_t size = 1200 + f->size * 520;
    gfx_glow(true);
    if (f->mob < 0 && f->radius)
        ground_warning(f->to[0], f->to[2], f->radius * 256, f->age * 256 / f->fly, l->main);
    gfx_glow(true);
    solid(8);
    switch (l->shape)
    {
        case ARROW:
            for (int k = 0; k < 3; k++)
                tail[k] = at[k] + (f->from[k] - f->to[k]) * 5 / (f->fly + 4);
            beam(tail[0], tail[1], tail[2], at[0], at[1], at[2], 560 + f->size * 200, TILE_PLAIN, l->main);
            beam(tail[0], tail[1], tail[2], at[0], at[1], at[2], 220 + f->size * 60, TILE_PLAIN, WHITE);
            gfx_color(l->second, 31);
            gfx_billboard(at[0], at[1], at[2], size * 3 / 4, TILE_SPARK);
            break;
        case SHARD:
            beam(tail[0], tail[1], tail[2], at[0], at[1], at[2], 1300, TILE_GEM, l->main);
            beam(tail[0], tail[1], tail[2], at[0], at[1], at[2], 420, TILE_PLAIN, l->second);
            break;
        case ORB:
            gfx_color(l->main, 31);
            gfx_billboard(at[0], at[1], at[2], size + sinLerp(frame * 2600 & 32767) / 14, TILE_SMOKE);
            gfx_color(l->second, 31);
            gfx_billboard(at[0], at[1], at[2], size * 5 / 8, TILE_SPARK);
            for (int i = 0; i < 3 && f->size; i++)
            {
                int turn = (frame * 1900 + i * 10923) & 32767;
                gfx_billboard(at[0] + fx_mul(sinLerp(turn), size), at[1] + fx_mul(cosLerp(turn), size),
                              at[2], 330, TILE_SPARK);
            }
            break;
        case ROCK:
            gfx_glow(false);
            glPushMatrix();
            gfx_translate(at[0], at[1], at[2]);
            glRotateYi(f->age * 900);
            glRotateXi(f->age * 1700);
            gfx_box(&(Box){ 0, -7, 0, 8, 14, 7, 26, TILE_ROCK, TILE_ROCK, TILE_ROCK }, WHITE);
            glPopMatrix(1);
            break;
        case FALL_ARROWS:  falling(f, 16, FX(0.9), 190, TILE_PLAIN, l->main); break;
        case FALL_SHARDS:  falling(f, 14, FX(0.8), 620, TILE_GEM, l->main); break;
        case FALL_BLADES:  falling(f, 9, FX(1.6), 640, TILE_BLADE, l->main); break;
        case FALL_ROCKS:   falling(f, 11, FX(0.8), FX(0.4), TILE_ROCK, WHITE); break;
        case FALL_METEOR:
        {
            int left = f->fly - f->age;
            int32_t x = f->to[0] + left * 260, y = f->to[1] + left * 900 + FX(0.4), z = f->to[2] - left * 160;
            beam(x + 3200, y + FX(2.6), z - 1900, x, y, z, FX(0.6), TILE_FLAME, EMBER);
            gfx_color(FIRE, 31);
            gfx_billboard(x, y, z, FX(0.95), TILE_SMOKE);
            gfx_color(WHITE, 31);
            gfx_billboard(x, y, z, FX(0.62), TILE_LAVA);
            break;
        }
        case FALL_KEG:
        {
            int32_t y = at[1] + sinLerp(f->age * 16384 / f->fly) * 5 / 2;
            glPushMatrix();
            gfx_translate(at[0], y, at[2]);
            glRotateXi(f->age * 1700);
            gfx_box(&(Box){ 0, -9, 0, 7, 18, 7, 28, TILE_PLANKS, TILE_PLANKS, TILE_LOG }, WHITE);
            glPopMatrix(1);
            gfx_color(EMBER, 31);
            gfx_billboard(at[0], y + FX(0.4), at[2], 420 + (frame & 3) * 90, TILE_SPARK);
            break;
        }
        case GROW_VORTEX:
            glass(22, 12);
            for (int i = 0; i < 10; i++)
            {
                int turn = (i * 3277 * 2 + f->age * 1500) & 32767;
                int32_t r = f->radius * 256 * (f->fly - f->age + 6) / (f->fly + 6) * (10 - i / 2) / 10;
                int32_t x = f->to[0] + fx_mul(sinLerp(turn), r), z = f->to[2] + fx_mul(cosLerp(turn), r);
                beam(x, f->to[1] + FX(0.2) + i * 330, z, f->to[0], f->to[1] + FX(1.6), f->to[2],
                     620, TILE_SMOKE, i & 1 ? l->main : l->second);
            }
            gfx_color(l->main, 31);
            gfx_billboard(f->to[0], f->to[1] + FX(1.5), f->to[2], 900 + f->age * 90, TILE_SMOKE);
            break;
        case GROW_RUNE:
            for (int i = 0; i < 6; i++)
            {
                int turn = (i * 5461 + f->age * 500) & 32767;
                int32_t x = f->to[0] + fx_mul(sinLerp(turn), f->radius * 215);
                int32_t z = f->to[2] + fx_mul(cosLerp(turn), f->radius * 215), y = world_height(x, z);
                beam(x, y, z, x, y + FX(0.3) + f->age * 180, z, 520, TILE_GEM, l->main);
                beam(x, y + 350, z, f->to[0], f->to[1] + 350, f->to[2], 170, TILE_PLAIN, l->second);
            }
            break;
        case GROW_STORM:
            gfx_color(RGB15(9, 8, 14), 31);
            glass(24, 13);
            for (int i = 0; i < 5; i++)
                gfx_billboard(f->to[0] + (i - 2) * FX(0.9), f->to[1] + FX(4.2) + (i & 1) * 900,
                              f->to[2], FX(0.9) + f->age * 40, TILE_SMOKE);
            break;
        default:
            break;
    }
}

static void draw_mark(const Mark *m, int index)
{
    int left = m->life - m->age, alpha = 1 + 29 * left / m->life;
    int32_t ground = world_height(m->x, m->z);
    gfx_glow(true);
    switch (m->kind)
    {
        case SHOCK:
        {
            int32_t outer = m->radius * m->age / m->life;
            glass(alpha, 40 + index);
            ground_ring(m->x, m->z, outer * 3 / 4, outer, 380, m->color);
            break;
        }
        case BOLT:
            solid(8);
            if (m->radius)
                lightning(m->x + fx_mul(sinLerp(m->yaw), m->radius), m->y, m->z + fx_mul(cosLerp(m->yaw), m->radius),
                          m->x, m->y, m->z, m->age / 3 + index, m->color);
            else
                lightning(m->x + 900, m->y + m->height, m->z, m->x, m->y, m->z, m->age / 3 + index, m->color);
            break;
        case PILLAR:
            glass(alpha * 2 / 3 + 1, 40 + index);
            beam(m->x, ground, m->z, m->x, ground + m->height, m->z, m->radius * (left + 8) / (m->life + 8),
                 TILE_PLAIN, m->color);
            break;
        case DOME:
            glass(alpha, 40 + index);
            for (int i = 0; i < 6; i++)
            {
                int turn = (i * 5461 + m->age * 420) & 32767;
                gfx_color(m->color, 31);
                gfx_billboard(m->x + fx_mul(sinLerp(turn), m->radius), ground + FX(0.5) + m->age * 60,
                              m->z + fx_mul(cosLerp(turn), m->radius), 560, TILE_GEM);
            }
            break;
        case SPIKES:
        {
            // Kipattan a földből, aztán visszahúzódik.
            int up = m->age < 5 ? m->age : left < 8 ? left * 5 / 8 : 5;
            int count = m->radius > FX(1) ? 9 : 4;
            solid(8);
            for (int i = 0; i < count; i++)
            {
                int turn = (i * 12553 + index * 900) & 32767;
                int32_t r = m->radius * (35 + i * 37 % 60) / 100;
                int32_t x = m->x + fx_mul(sinLerp(turn), r), z = m->z + fx_mul(cosLerp(turn), r);
                int32_t y = world_height(x, z);
                beam(x, y, z, x + (x - m->x) / 5, y + up * (420 + i % 3 * 170), z + (z - m->z) / 5,
                     720, TILE_GEM, m->color);
            }
            break;
        }
        default: // CRESCENT: a kard íve a hős előtt
        {
            enum { STEPS = 7 };
            int reach = m->age * STEPS / (m->life / 2 + 1);
            glass(alpha, 40 + index);
            gfx_color(m->color, 31);
            gfx_uv(TILE_PLAIN, 8, 8);
            glBegin(GL_QUAD_STRIP);
            for (int i = 0; i <= STEPS; i++)
            {
                int k = i < reach ? i : reach;
                int turn = m->yaw + 7600 - k * 15200 / STEPS;
                int32_t s = sinLerp(turn), c = cosLerp(turn), y = m->y + (STEPS / 2 - k) * 260;
                int32_t thin = m->radius * (20 - (k * 2 - STEPS) * (k * 2 - STEPS) / 4) / 40;
                int32_t in = m->radius - thin;
                glVertex3v16(VIEW_X(m->x + fx_mul(s, in)), VIEW_Y(y), VIEW_Z(m->z + fx_mul(c, in)));
                glVertex3v16(VIEW_X(m->x + fx_mul(s, m->radius)), VIEW_Y(y), VIEW_Z(m->z + fx_mul(c, m->radius)));
            }
            glEnd();
        }
    }
}

static bool visible(int32_t x, int32_t z)
{
    int32_t dx = x - gfx_origin[0], dz = z - gfx_origin[2];
    return dx > -FX(11) && dx < FX(11) && dz > -FX(11) && dz < FX(11);
}

void spells_draw(const Hero *me, int frame)
{
    for (int i = 0; i < FLIGHTS; i++)
        if (flights[i].used && visible(flights[i].to[0], flights[i].to[2]))
            draw_flight(&flights[i], frame);
    for (int i = 0; i < MARKS; i++)
        if (marks[i].life && visible(marks[i].x, marks[i].z))
            draw_mark(&marks[i], i);

    // A töltődő ütés fénye. A felvillanás jelzi, mikor kell elengedni.
    int charge = me->pose.charge;
    if (charge > 8)
    {
        bool ready = charge >= HOLD_FRAMES && charge < HOLD_FRAMES + PERFECT_FRAMES;
        int32_t x = me->x + sinLerp(me->yaw) / 4 - cosLerp(me->yaw) / 3;
        int32_t z = me->z + cosLerp(me->yaw) / 4 + sinLerp(me->yaw) / 3, y = me->y + FX(1.25);
        gfx_glow(true);
        solid(8);
        gfx_color(WHITE, 31);
        if (ready) // Addig a fegyvere mutatja, hol tart (weapons.c)
            gfx_billboard(x, y, z, 1500 + (frame & 2) * 260, TILE_SPARK);
        glass(18, 38);
        int32_t r = ready ? FX(0.75) : FX(1.3) - fx_clamp(charge, 0, HOLD_FRAMES) * 70;
        ground_ring(me->x, me->z, r - 330, r, 330, ready ? WHITE : GOLDEN);
    }
    if (aim_range)
    {
        gfx_glow(true);
        glass(20, 39);
        ground_ring(me->x, me->z, aim_range * 256 - 500, aim_range * 256, 360, GOLDEN);
    }

    gfx_glow(true);
    solid(9);
    for (int i = 0; i < NUMBERS; i++)
    {
        const Number *n = &numbers[i];
        if (!n->age || !visible(n->x, n->z))
            continue;
        // Kipattan, felszáll, a végén összemegy.
        int pop = n->age < 6 ? 6 - n->age : 0, fade = n->age > 34 ? 44 - n->age : 10;
        gfx_color(n->color, 31);
        gfx_number(n->x, n->y + n->age * 95, n->z, (n->size + pop * n->size / 5) * fade / 10, n->value);
    }
    gfx_glow(false);
}
