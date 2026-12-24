#include "quest_props.h"

#include <nds.h>

#include "gfx.h"
#include "journal.h"

static bool rich(void) { return isDSiMode(); }

int32_t quest_prop_height(int prop) { return (rich() ? prop_model_height(prop) : 16) * UNIT * 2; }

int32_t quest_prop_body(int prop)
{
    if (prop < THING_GOAT)
        return 0; // Felvehető holmi és nyom
    return prop == THING_STAGE || prop == THING_ICEBERG ? FX(1.2) : prop == THING_LAMPS || prop == THING_LINE ? FX(0.4) : FX(0.8);
}

void quest_prop_draw(int prop, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(7) | POLY_FOG);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw & 32767);
    if (rich())
        prop_model_draw(prop, x, y, z, frame);
    else
        gfx_box(&(Box){ 0, 0, 0, 9, prop < THING_GOAT ? 8 : 16, 9, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, RGB15(27, 19, 10));
    glPopMatrix(1);
}
