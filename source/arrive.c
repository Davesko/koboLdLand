#include "arrive.h"

#include <stdbool.h>

#include "fx.h"
#include "regions.h"
#include "world.h"

#define SEEN 6 // Eddig nézi, mennyire nyílt egy irány
#define STEP 3 // Legfeljebb ennyit lép el az ajtótól

static bool open_cell(int x, int z)
{
    GroundId ground = world_ground(x, z);
    return ground != GROUND_WATER && ground != GROUND_LAVA
           && world_free(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2, FX(0.25));
}

static int run(int x, int z, int dx, int dz)
{
    int n = 0;
    while (n < SEEN && open_cell(x + dx * (n + 1), z + dz * (n + 1)))
        n++;
    return n;
}

int16_t arrive_facing(int *x, int *z)
{
    static const int8_t way[4][2] = { { 0, -1 }, { 0, 1 }, { 1, 0 }, { -1, 0 } };
    const Passage *door = near_gate(*x, *z);
    int away_x = door ? *x - door->x : 0, away_z = door ? *z - door->z : 0;
    int best = -1000, pick = 0, room = 0;
    for (int k = 0; k < 4; k++)
    {
        int ahead = run(*x, *z, way[k][0], way[k][1]), behind = run(*x, *z, -way[k][0], -way[k][1]);
        // A fal, amiben az ajtó van, mögötte legyen, előtte szabad tér.
        int score = ahead * 2 - behind * 2 + (away_x * way[k][0] + away_z * way[k][1]) * 5;
        if (score > best)
        {
            best = score;
            pick = k;
            room = ahead;
        }
    }
    int step = room - 1 < STEP ? room - 1 : STEP;
    if (step > 0)
    {
        *x += way[pick][0] * step;
        *z += way[pick][1] * step;
    }
    return fx_heading(way[pick][0], way[pick][1]);
}
