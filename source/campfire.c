#include "campfire.h"

#include <nds.h>
#include <stdio.h>

#include "craft_work.h"
#include "effects.h"
#include "gfx.h"
#include "ground.h"
#include "hero.h"
#include "land.h"
#include "menu_style.h"
#include "names.h"
#include "paint.h"
#include "save.h"
#include "world.h"

static int32_t fire_x, fire_z; // campfire_place
#define FIRE_X fire_x
#define FIRE_Z fire_z

static int slot;

// A festés előtti mentések koboldja egyszer átszabhatja magát.
static bool may_restyle(void) { return save_state(slot) == SAVE_OK && save_hero(slot)->style == LOOK_OLD; }

static bool taken(int i) { return save_state(i) != SAVE_EMPTY; }

void campfire_open(int s)
{
    slot = s >= 0 && taken(s) ? s : 0;
    for (int i = 0; i < SAVE_SLOTS && !taken(slot); i++)
        slot = i;
}

int campfire_slot(void) { return slot; }

static void move(int d)
{
    if (save_count())
        do
            slot = (slot + SAVE_SLOTS + d) % SAVE_SLOTS;
        while (!taken(slot));
}

CampAction campfire_update(const Input *in)
{
    unsigned k = in->pressed;
    if (k & KEY_TOUCH)
    {
        int x = in->touch_x, y = in->touch_y;
        if (y >= 158)
            k |= x < 82 ? KEY_X : x < 158 ? KEY_Y : KEY_A;
        else if (y >= 110 && y < 154 && x >= 7 && x < 7 + 41 * SAVE_SLOTS)
        {
            int i = (x - 7) / 41;
            if (!taken(i))
                k |= KEY_Y;
            else
                slot = i;
        }
        else if (y >= 92 && y < 108 && may_restyle())
            k |= KEY_SELECT;
        else if (y >= 28 && y < 106)
            k |= x < 50 ? KEY_LEFT : x >= 206 ? KEY_RIGHT : 0;
    }
    if (k & (KEY_LEFT | KEY_UP | KEY_L))
        move(-1);
    if (k & (KEY_RIGHT | KEY_DOWN | KEY_R))
        move(1);
    if (k & KEY_B)
        return CAMP_BACK;
    if (k & KEY_SELECT && may_restyle())
        return CAMP_RESTYLE;
    if (k & KEY_Y)
        return save_free() >= 0 ? CAMP_NEW : CAMP_NONE;
    if (k & KEY_X && taken(slot))
        return CAMP_DELETE;
    if (k & (KEY_A | KEY_START) && save_state(slot) == SAVE_OK)
        return CAMP_PLAY;
    return CAMP_NONE;
}

// --- Felső képernyő ----------------------------------------------------------

void campfire_place(int32_t *x, int32_t *z)
{
    int a, b;
    land_from_plan(44, 48, &a, &b);
    fire_x = *x = a * FX_ONE + FX(0.2);
    fire_z = *z = b * FX_ONE + FX(0.8);
}

// A tűz mögött félkörben, balról jobbra a helyek sorrendjében.
static void seat(int i, int32_t *x, int32_t *z)
{
    static const int8_t at[SAVE_SLOTS][2] = { { -27, 4 }, { -20, -9 }, { -8, -15 }, { 8, -15 }, { 20, -9 }, { 27, 4 } };
    *x = FIRE_X + at[i][0] * FX_ONE / 16;
    *z = FIRE_Z + at[i][1] * FX_ONE / 16;
}

void campfire_camera(Camera *camera, int32_t *x, int32_t *y, int32_t *z)
{
    *x = FIRE_X;
    *z = FIRE_Z - FX(0.2);
    *y = world_height(*x, *z);
    camera_init(camera, *x, *y, *z, 16384);
    camera->z = FIRE_Z + FX(4);
    camera->y = *y + FX(1.95);
}

void campfire_draw(int frame)
{
    static const Box logs[] = {
        { 0, 0, 0, 13, 4, 3, 30, TILE_LOG, TILE_LOG, TILE_LOG },
        { 0, 2, 0, 3, 4, 13, 30, TILE_LOG, TILE_LOG, TILE_LOG },
    };
    static const Box trunk[] = { { 0, 0, 0, 10, 6, 5, 28, TILE_BARK, TILE_BARK, TILE_LOG } };
    static const KoboldLook grey = { .skin = 5, .eyes = 2 };
    // Képkockánként egy kobold festése: úgyis csak ritkán változik.
    int painter = frame % SAVE_SLOTS;
    for (int place = 0; place < PAINT_PLACES; place++)
    {
        const SaveHero *h = save_hero(painter);
        gfx_paint_set(painter, place, save_state(painter) == SAVE_OK
                      ? paint_art_in(&h->paint, &h->equipment[paint_slot(place)]) : NULL);
    }
    int32_t ground = world_height(FIRE_X, FIRE_Z);
    int flicker = sinLerp(frame * 1700 & 32767) / 2048;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6));

    // A fény a tűzé, nem az éjszakáé.
    gfx_set_light(31, 25 + flicker, 17 + flicker);
    glPushMatrix();
    gfx_translate(FIRE_X, ground, FIRE_Z);
    gfx_box(&logs[0], WHITE);
    gfx_box(&logs[1], WHITE);
    glPopMatrix(1);
    if (frame % 3 == 0)
        effects_fire(FIRE_X, ground + FX(0.15), FIRE_Z, FX(0.2), 1);

    for (int i = 0; i < SAVE_SLOTS; i++)
    {
        int32_t x, z;
        seat(i, &x, &z);
        int32_t y = world_height(x, z);
        int16_t yaw = fx_heading(FIRE_X - x, FIRE_Z + FX(1.6) - z);
        const SaveHero *h = save_hero(i);
        bool chosen = i == slot && taken(i);
        gfx_set_light(31, 25 + flicker, 17 + flicker);
        glPushMatrix();
        gfx_translate(x, y, z);
        glRotateYi(yaw);
        gfx_box(trunk, WHITE);
        glPopMatrix(1);
        if (!taken(i))
            continue;
        KoboldPose pose = { .sitting = !chosen, .stride = chosen ? 0 : i * 900 };
        if (chosen) // Feláll, és a tűz felé lép
        {
            x += (FIRE_X - x) / 7;
            z += (FIRE_Z + FX(1) - z) / 5;
            y = world_height(x, z);
        }
        KoboldLook look = save_state(i) == SAVE_OK ? h->look : grey;
        gfx_paint_use(i);
        kobold_draw(&look, h->equipment, &pose, x, y, z, yaw, frame + i * 53);
        gfx_paint_use(-1);
        if (chosen)
        {
            gfx_glow(true);
            ground_ring(x, z, FX(0.42), FX(0.5), FX(0.03), RGB15(31, 24, 6));
            gfx_color(RGB15(31, 25, 8), 31);
            gfx_glow(false);
            gfx_billboard(x, y + FX(1.55) + sinLerp(frame * 240 & 32767) / 14, z, FX(0.13), TILE_GEM);
        }
    }
}

// --- Alsó képernyő -----------------------------------------------------------

static void arrow(int x, int y, int direction)
{
    for (int j = -7; j <= 7; j++)
    {
        int r = j < 0 ? -j : j;
        ui_fill(direction < 0 ? x + r : x - r - 3, y + j, 4, 1, GOLD);
    }
}

static int class_icon(int class_id)
{
    for (int i = 0; i < 6; i++)
        if (content_classes[i].id == class_id)
            return i * 4 + 1;
    return 1;
}

void campfire_panel(void)
{
    char text[64], name[NAME_TEXT];
    const SaveHero *h = save_hero(slot);
    SaveState state = save_state(slot);
    snprintf(text, sizeof(text), "%d / %d", save_count(), SAVE_SLOTS);
    panel_begin("Tábortűz", text);

    card(7, 28, 242, 78, INK);
    if (save_count() > 1)
    {
        arrow(17, 66, -1);
        arrow(239, 66, 1);
    }
    if (state == SAVE_OK)
    {
        name_text(h->name, name);
        ui_text_center(128, 35, name, GOLD, true);
        snprintf(text, sizeof(text), "%s, %d. szint", class_name(h->carry.class_id), h->carry.level);
        ui_text_center(128, 51, text, PAPER, false);
        if (h->craft.prof)
            snprintf(text, sizeof(text), "%s %d, %d garas", craft_prof_name(h->craft.prof), h->craft.skill, h->carry.garas);
        else
            snprintf(text, sizeof(text), "Nincs mestersége, %d garas", h->carry.garas);
        ui_text_center(128, 66, text, MINT, false);
        const char *place = h->x ? world_place_name(h->x, h->z) : "Alsókorty";
        ui_text_center(128, 80, place, MUTE, false);
        if (may_restyle())
            ui_text_center(128, 92, "SELECT  Új külső, egyszer ingyen", GOLD, false);
    }
    else if (state != SAVE_EMPTY)
    {
        name_text(h->name, name);
        ui_text_center(128, 35, name, ROSE, true);
        ui_text_center(128, 53, state == SAVE_NEWER ? "Újabb játékváltozat mentése." : "Ez a mentés megsérült.", PAPER, false);
        ui_text_center(128, 68, state == SAVE_NEWER ? "Frissítsd a játékot!" : "Már csak törölni lehet.", MUTE, false);
    }

    for (int i = 0; i < SAVE_SLOTS; i++)
    {
        int x = 7 + 41 * i;
        bool on = i == slot && taken(i);
        card(x, 110, 37, 44, on ? DEEP : INK);
        if (save_state(i) == SAVE_OK)
        {
            ui_skill_small(class_icon(save_hero(i)->carry.class_id), x + 8, 115);
            snprintf(text, sizeof(text), "%d", save_hero(i)->carry.level);
            ui_text_center(x + 18, 139, text, on ? MINT : PAPER, false);
        }
        else
            ui_text_center(x + 18, 126, taken(i) ? "?" : "+", taken(i) ? ROSE : MUTE, false);
    }
    bool any = taken(slot), room = save_free() >= 0;
    card(7, 160, 72, 27, INK);
    ui_text_center(43, 168, "X  Törlés", any ? ROSE : MUTE, false);
    card(83, 160, 72, 27, INK);
    ui_text_center(119, 168, "Y  Új", room ? PAPER : MUTE, false);
    card(159, 160, 90, 27, state == SAVE_OK ? GOLD : INK);
    ui_text_center(204, 168, "A  Játék", state == SAVE_OK ? NIGHT : MUTE, false);
    if (!save_ready())
        ui_text_center(128, 93, "Nincs SD-kártya: semmi nem marad meg!", ROSE, false);
}
