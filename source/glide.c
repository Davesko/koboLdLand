#include "glide.h"

enum { LEAST = 4, MOST = 12 }; // Ennyinél sűrűbb helyzetet simít, ritkábbnál megáll

int glide_step(Glide *g, int32_t *x, int32_t *z, int32_t to_x, int32_t to_z)
{
    if (g->since < 255)
        g->since++;
    if (to_x != g->x || to_z != g->z)
    {
        // Álló helyzetből indulva az eltelt idő nem mond semmit.
        if (g->since <= MOST)
            g->gap = g->gap ? (g->gap * 3 + g->since + 2) / 4 : g->since;
        g->since = 0;
        g->x = to_x;
        g->z = to_z;
        // Egy képkockányi ráhagyás: a következő helyzet kicsit késhet is.
        g->left = g->gap + 1 > LEAST ? g->gap + 1 : LEAST;
    }
    int left = g->left ? g->left : 1;
    *x += (to_x - *x) / left;
    *z += (to_z - *z) / left;
    if (g->left)
        g->left--;
    return left;
}
