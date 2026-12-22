#include "npc.h"

#include "dialog.h"
#include "gfx.h"
#include "world.h"

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG)

static void plain(int x, int y, int z, int w, int h, int d, int top, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, color);
}

static void draw_goat(int32_t x, int32_t y, int32_t z, int16_t yaw)
{
    rgb fur = RGB15(27, 26, 23), dark = RGB15(12, 10, 9), horn = RGB15(20, 17, 12);
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 4, 0, 7, 2, 9, 2, 32, dark);
        plain(i * 4, 0, -7, 2, 9, 2, 32, dark);
        plain(i * 3, 29, 11, 1, 8, 2, 8, horn);
        plain(i * 6, 24, 12, 2, 2, 1, 32, fur); // Fül
        plain(i * 3, 25, 17, 1, 2, 1, 32, dark); // Szem: mindent lát
    }
    plain(0, 8, 0, 6, 10, 11, 28, fur);
    plain(0, 15, 12, 3, 8, 3, 28, fur);
    plain(0, 20, 13, 4, 9, 4, 28, fur);
    plain(0, 20, 19, 3, 5, 3, 26, fur);
    plain(0, 14, 19, 1, 6, 1, 32, dark); // Szakáll
    plain(0, 17, -12, 1, 5, 1, 20, fur);
    glPopMatrix(1);
}

void npc_draw(const Hero *hero, int stage, int frame)
{
    static Hero body; // Csak a kinézete és a helye számít
    for (int i = 0; i < resident_count; i++)
    {
        const Resident *who = &residents[i];
        int32_t x = who->x * FX_ONE + FX_ONE / 2, z = who->z * FX_ONE + FX_ONE / 2;
        int32_t dx = hero->x - x, dz = hero->z - z;
        // Előbb a gyors vizsgálat: a többség messze van.
        if (dx > FX(10) || dx < -FX(10) || dz > FX(10) || dz < -FX(10)
            || !dialog_present(who, stage))
            continue;
        int32_t y = world_height(x, z), distance = fx_length(dx, dz);
        int16_t yaw = distance < FX(3) ? fx_heading(dx, dz) : 0;

        if (who->body == BODY_GOAT)
            draw_goat(x, y, z, yaw);
        else if (who->body != BODY_VOICE)
        {
            body.x = x;
            body.y = y;
            body.z = z;
            body.yaw = yaw;
            body.look = (KoboldLook){ who->breed, who->hair, who->skin, who->coat };
            body.equipment[SLOT_BODY] = (Item){ .base_id = who->clothes, .rarity = who->id % 4 };
            hero_draw(&body, frame + who->id * 37);
        }
        // Szikra jelzi, kit lehet megszólítani.
        if (who->body != BODY_EXTRA && distance < FX(6))
            gfx_billboard(x, y + FX(1.7) + sinLerp(frame * 240) / 12, z, FX(0.15), TILE_SPARK);
    }
}
