#include "list.h"

#include <stdlib.h>

#include "gfx.h"

#define LONGEST 12000 // Egy páncélos kobold a leghosszabb. Egy lista legfeljebb ennyi szó

bool list_on;
uint32_t *list_to, *list_head, *list_limit;
int list_slot, list_level;

static uint32_t *store;
static uint32_t size;       // Szóban
static uint32_t written;    // Összesen ennyi szó készült már, a kihagyottakkal együtt
static int count_before;

void list_init(void)
{
    // A DSi memóriájában van hely. A kis DS-ében kevés, ott rövidebb a tár.
    static const uint32_t sizes[] = { 640 * 1024, 256 * 1024, 48 * 1024 };
    for (int i = 0; i < 3 && !store; i++)
    {
        size = sizes[i];
        store = malloc(size * sizeof(*store));
    }
    written = 8; // A 0 azt jelenti: nincs lista
}

bool list_works(void) { return store; }

bool list_ready(const GfxList *list)
{
    return list->at && written - list->at < size - LONGEST - 8;
}

void list_begin(void)
{
    // A lista egyben van, a tár végén nem törik ketté. Gyorsítótár-sorra igazítva.
    written = (written + 7) & ~7u;
    if (size - written % size < LONGEST + 8)
        written += size - written % size;
    uint32_t *start = store + written % size;
    list_to = start + 1; // Az első szó a hossza
    list_limit = start + LONGEST;
    list_head = list_to;
    list_slot = 32;
    list_level = 0;
    list_on = true;
    count_before = gfx_count;
}

bool list_end(GfxList *out)
{
    uint32_t *start = store + written % size;
    uint32_t words = list_to - start - 1;
    bool fits = list_to < list_limit;
    list_on = false;
    *out = (GfxList){ 0, gfx_count - count_before, gfx_light() };
    gfx_count = count_before;
    if (!fits)
        return false;
    if (!words) // Üres is lehet: akkor egy hatástalan szó megy ki
        start[++words] = 0;
    start[0] = words;
    out->at = written;
    written += words + 1;
    return true;
}

void list_draw(const GfxList *list)
{
    glCallList(store + list->at % size);
    gfx_count += list->quads;
}

void list_turn(int axis, int angle)
{
    int s = sinLerp(angle), c = cosLerp(angle), a = (axis + 1) % 3, b = (axis + 2) % 3;
    int m[3][3] = { { 0 } };
    m[axis][axis] = FX_ONE;
    m[a][a] = m[b][b] = c;
    m[a][b] = s;
    m[b][a] = -s;
    list_command(LIST_TURN);
    for (int i = 0; i < 9; i++)
        list_word(m[i / 3][i % 3]);
}
