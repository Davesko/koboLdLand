#include "den_ui.h"

#include <stdio.h>

#include "choice.h"
#include "gfx.h"
#include "hall.h"
#include "kobold.h"
#include "panel.h"
#include "sfx.h"
#include "world.h"
#include "world_draw.h"

#define DOLL_X (ROOM_LEFT(ROOM_DEN) + 8) // A próbabába helye
#define DOLL_Z (ROOM_NORTH(ROOM_DEN) + 3)

Den den_mine;
static uint8_t host = 1;  // Kinek az odújában vagyok: hely + 1
static int me;
static int spot;          // Amelyiket éppen rendezi

static bool inside(const Hero *hero) { return room_index(hero->x >> 12, hero->z >> 12) == ROOM_DEN; }

static const DenLook *look(void)
{
    return host == me + 1 ? &den_mine.look : &net_outfit(host - 1)->den;
}

bool den_gate(const Passage *gate)
{
    return !indoor(gate->z) && indoor(gate->tz) && room_index(gate->tx, gate->tz) == ROOM_DEN;
}

// --- Ajtó --------------------------------------------------------------------

static const Passage *door;
static void (*go_in)(Hero *hero, const Passage *gate);

static void visit(Hero *hero, int slot)
{
    choice_close();
    if (near_gate(hero->x >> 12, hero->z >> 12) != door)
        return;
    host = slot + 1;
    go_in(hero, door);
}

void den_knock(const Passage *gate, void (*enter)(Hero *hero, const Passage *gate))
{
    const HostPacket *v = net_party();
    door = gate;
    go_in = enter;
    choice_open("Kihez megyünk?", visit);
    choice_row(me, "Haza, a saját odúmba", "", "Itt te rendezkedsz be.", true);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (i != me && v->players[i].id)
        {
            const ClassDef *cls = content_class(v->players[i].class_id);
            char text[40], side[20];
            snprintf(text, sizeof(text), "%d. társ odúja", i + 1);
            snprintf(side, sizeof(side), "%s", cls ? cls->name : "");
            choice_row(i, text, side, "Vendégségbe. Nézni szabad, elvinni nem.", true);
        }
}

// --- Képkockánként -----------------------------------------------------------

void den_update(const Hero *hero, const HostPacket *v, int local)
{
    static uint16_t health[MOB_COUNT];
    me = local;
    if (!inside(hero) || host > NET_MAX_PLAYERS || (host != local + 1 && !v->players[host - 1].id))
        host = local + 1; // Betöltéskor vagy ha a házigazda elment: a sajátja
    net_den(inside(hero) ? host : 0, &den_mine.look);
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &v->mobs[j];
        int bit = j == BOSS ? 12 : boss_kind(m->kind) ? hall_index(m->kind) : -1;
        if (bit >= 0 && health[j] && !m->hp && fx_length(m->x * 256 - hero->x, m->y * 256 - hero->z) < FX(25)
            && !(den_mine.look.trophies >> bit & 1))
        {
            den_mine.look.trophies |= 1 << bit;
            panel_notice("Új trófea az odúdban!");
        }
        health[j] = m->hp;
    }
}

bool den_apart(const HostPacket *v, int other)
{
    const PlayerPacket *a = &v->players[other], *b = &v->players[me];
    return other != me && room_index(a->x / 16, a->y / 16) == ROOM_DEN && room_index(b->x / 16, b->y / 16) == ROOM_DEN
           && a->den != host;
}

// --- Berendezés ----------------------------------------------------------------

static int near_spot(const Hero *hero)
{
    int found = -1;
    int32_t best = FX(1.6);
    for (int k = 0; k < DEN_PLACES; k++)
    {
        int x, z;
        den_spot(k, &x, &z);
        int32_t d = fx_length(x * FX_ONE + FX_ONE / 2 - hero->x, z * FX_ONE + FX_ONE / 2 - hero->z);
        if (d < best)
        {
            best = d;
            found = k;
        }
    }
    return found;
}

bool den_offer(const Hero *hero) { return inside(hero) && host == me + 1 && near_spot(hero) >= 0; }

static void fill(void);

static void place(Hero *hero, int id)
{
    (void)hero;
    const Furniture *f = den_furniture(id);
    if (id && !(den_mine.owned >> id & 1))
    {
        if (net_craft_busy())
            return;
        net_craft_action(PAY, f->price & 255, f->price >> 8);
        den_mine.owned |= 1u << id;
        sfx_play(SFX_BLESS, 0);
    }
    den_mine.look.place[spot] = id;
    choice_close();
}

static void fill(void)
{
    int garas = net_party()->rewards[me].garas;
    for (int id = 0; id < den_furniture_count; id++)
    {
        const Furniture *f = den_furniture(id);
        bool mine = !id || den_mine.owned >> id & 1;
        char side[20];
        snprintf(side, sizeof(side), den_mine.look.place[spot] == id ? "itt áll" : mine ? "megvan" : "%d garas", f->price);
        choice_row(id, f->name, side, !id ? "Elrakja, ami itt állt. Nem vész el." : mine ? "A tiéd, akárhány helyre leteheted."
                   : "Egyszer kell megvenni.", mine || garas >= f->price);
    }
}

void den_open(const Hero *hero)
{
    spot = near_spot(hero);
    choice_open("Mi álljon itt?", place);
    fill();
}

const char *den_hint(const Hero *hero)
{
    static char text[48];
    if (!inside(hero))
        return NULL;
    if (den_offer(hero))
        return "A: berendezed ezt a helyet";
    int n = 0;
    for (int k = 0; k < DEN_TROPHIES; k++)
        n += look()->trophies >> k & 1;
    if (host == me + 1)
        snprintf(text, sizeof(text), "Itthon. Trófeák: %d/%d", n, DEN_TROPHIES);
    else
        snprintf(text, sizeof(text), "A %d. társ odúja. Trófeák: %d/%d", host, n, DEN_TROPHIES);
    return text;
}

static void push(int32_t *x, int32_t *z, int cx, int cz, int32_t limit)
{
    int32_t dx = *x - cx * FX_ONE - FX_ONE / 2, dz = *z - cz * FX_ONE - FX_ONE / 2;
    if (dx > FX(1) || dx < -FX(1) || dz > FX(1) || dz < -FX(1))
        return;
    int32_t d = fx_length(dx, dz);
    if (d >= limit)
        return;
    if (!d)
        dz = d = 1;
    *x += dx * (limit - d) / d;
    *z += dz * (limit - d) / d;
}

void den_push_out(int32_t *x, int32_t *z)
{
    if (room_index(*x >> 12, *z >> 12) != ROOM_DEN)
        return;
    push(x, z, DOLL_X, DOLL_Z, FX(0.55));
    for (int k = 0; k < DEN_PLACES; k++)
    {
        const Furniture *f = den_furniture(look()->place[k]);
        int cx, cz;
        den_spot(k, &cx, &cz);
        if (f && f->solid)
            push(x, z, cx, cz, FX(0.7));
    }
}

// --- Rajz --------------------------------------------------------------------

static void trophy(int k, int frame)
{
    static const rgb colors[DEN_TROPHIES] = {
        RGB15(24, 9, 29), RGB15(31, 14, 4), RGB15(12, 25, 31), RGB15(7, 22, 24), RGB15(31, 7, 3), RGB15(20, 16, 31),
        RGB15(18, 27, 8), RGB15(30, 30, 28), RGB15(25, 6, 11), RGB15(31, 20, 6), RGB15(10, 30, 26), RGB15(27, 14, 31),
        RGB15(17, 20, 13),
    };
    bool have = look()->trophies >> k & 1;
    int32_t x = (ROOM_LEFT(ROOM_DEN) + 2) * FX_ONE + k * FX(0.96), z = ROOM_NORTH(ROOM_DEN) * FX_ONE + FX(1.1);
    glPushMatrix();
    gfx_translate(x, world_height(x, z), z);
    gfx_box(&(Box){ 0, 0, 0, 11, 14, 11, 28, TILE_LOG, TILE_LOG, TILE_PLANKS }, WHITE);
    if (have)
    {
        // Fogas koponya a csarnok színében, lassan forog.
        glTranslatef32(0, 15 * UNIT, 0);
        glRotateYi(sinLerp((frame * 60 + k * 2500) & 32767) * 2);
        gfx_box(&(Box){ 0, 0, 0, 9, 10, 9, 30, TILE_PLAIN, TILE_EYES, TILE_PLAIN }, colors[k]);
        for (int s = -1; s <= 1; s += 2)
            gfx_box(&(Box){ s * 5, 8, 0, 3, 8, 3, 6, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, RGB15(29, 27, 21));
        gfx_glow(true);
        gfx_box(&(Box){ 0, 11, 0, 3, 4, 3, 0, TILE_GEM, TILE_GEM, TILE_GEM }, RGB15(31, 27, 10));
        gfx_glow(false);
    }
    glPopMatrix(1);
}

void den_draw(const Hero heroes[], int local, int frame)
{
    const Hero *hero = &heroes[local];
    if (!inside(hero))
        return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
    for (int k = 0; k < DEN_PLACES; k++)
    {
        const Furniture *f = den_furniture(look()->place[k]);
        int x, z;
        den_spot(k, &x, &z);
        if (!f || !gfx_visible(x * FX_ONE, z * FX_ONE, FX(2)))
            continue;
        if (f->prop != PROP_NONE)
            world_draw_prop(f->prop, x, z);
        else if (host == me + 1)
        {
            // Üres hely: halvány folt a padlón, hogy látszódjon, hova lehet tenni.
            glPushMatrix();
            gfx_translate(x * FX_ONE + FX_ONE / 2, world_height(x * FX_ONE, z * FX_ONE), z * FX_ONE + FX_ONE / 2);
            gfx_box(&(Box){ 0, 0, 0, 14, 1, 14, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, RGB15(18, 14, 10));
            glPopMatrix(1);
        }
    }
    for (int k = 0; k < DEN_TROPHIES; k++)
        trophy(k, frame);

    // A próbabába a házigazda páncélját viseli, a festéssel együtt.
    Item worn[SLOT_COUNT];
    for (int s = 0; s < SLOT_COUNT; s++)
        worn[s] = host == me + 1 ? hero->equipment[s] : net_outfit(host - 1)->worn[s];
    worn[SLOT_WEAPON] = (Item){ 0 };
    static const KoboldLook doll = { .skin = 1, .tail = TAIL_NONE, .nose = NOSE_NONE };
    int32_t x = DOLL_X * FX_ONE + FX_ONE / 2, z = DOLL_Z * FX_ONE + FX_ONE / 2;
    glPushMatrix();
    gfx_translate(x, world_height(x, z), z);
    gfx_box(&(Box){ 0, 0, 0, 14, 5, 14, 29, TILE_LOG, TILE_LOG, TILE_PLANKS }, WHITE);
    glPopMatrix(1);
    gfx_paint_use(host - 1);
    kobold_draw(&doll, worn, &(KoboldPose){ 0 }, x, world_height(x, z) + 5 * UNIT * 2, z, 0, 0);
    gfx_paint_use(-1);
}
