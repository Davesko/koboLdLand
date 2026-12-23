#include "nameplate.h"

#include <stdio.h>
#include <string.h>

#include "ui.h"

#define TEX_W  128
#define TEX_H  32
#define LINE_H 12     // Egy sor a peremével
#define JOB_V  14     // A második sor a textúrán
#define JOB_FAR FX(11) // A kamerától. Ennél messzebbről csak a név látszik

// Egy elkészült felirat. Addig marad meg, amíg a helye másnak nem kell.
typedef struct
{
    char name[32], job[32];
    uint8_t name_w, job_w;
    bool stale, ready;
    int used; // Melyik képben kellett utoljára
} Label;

typedef struct
{
    int label, x, y, icon;
    int32_t depth;
    rgb name_tint, job_tint;
    bool job, close;
} Plate;

static Label labels[PLATES];
static uint8_t canvas[PLATES][TEX_W * TEX_H / 2] ALIGN(4);
static int textures[PLATES];
static bool made, colored[PLATES];
static int first = -1; // Ennek a palettáján osztozik a többi
static Plate plates[PLATES];
static int count, clock_now = 1;

// A betűk fehérek, körülöttük egy képpont sötét perem.
static int write_line(uint8_t *to, int top, const char *text)
{
    static uint8_t ink[LINE_H + 2][TEX_W];
    memset(ink, 0, sizeof(ink));
    int w = ui_text_mask(ink[1] + 1, TEX_W, TEX_W - 2, text) + 1;
    for (int y = 0; y < LINE_H + 1; y++)
        for (int x = 0; x < TEX_W; x++)
        {
            int color = 0;
            if (ink[y][x])
                color = 2;
            else
                for (int b = -1; b <= 1 && !color; b++)
                    for (int a = -1; a <= 1; a++)
                        if (y + b >= 0 && x + a >= 0 && x + a < TEX_W && ink[y + b][x + a])
                            color = 1;
            to[((top + y) * TEX_W + x) / 2] |= color << (x & 1) * 4;
        }
    return w > TEX_W ? TEX_W : w;
}

static int find(const char *name, const char *job)
{
    int oldest = 0;
    for (int i = 0; i < PLATES; i++)
    {
        if (labels[i].used && !strcmp(labels[i].name, name) && !strcmp(labels[i].job, job))
            return i;
        if (labels[i].used < labels[oldest].used)
            oldest = i;
    }
    Label *l = &labels[oldest];
    if (l->used == clock_now)
        return -1;
    snprintf(l->name, sizeof(l->name), "%s", name);
    snprintf(l->job, sizeof(l->job), "%s", job);
    memset(canvas[oldest], 0, sizeof(canvas[0]));
    l->name_w = write_line(canvas[oldest], 0, name);
    l->job_w = *job ? write_line(canvas[oldest], JOB_V, job) : 0;
    l->stale = true;
    l->ready = false;
    return oldest;
}

void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z,
                   rgb name_tint, rgb job_tint, int icon, bool close)
{
    Plate p = { .icon = icon, .name_tint = name_tint, .job_tint = job_tint, .close = close };
    if (count == PLATES || !gfx_project(x, y, z, &p.x, &p.y, &p.depth) || p.x < -40 || p.x > 296 || p.y > 200)
        return;
    p.label = find(name, job ? job : "");
    if (p.label < 0)
        return;
    labels[p.label].used = clock_now;
    p.job = job && p.depth < JOB_FAR;
    int at = count++; // A legközelebbi elöl
    for (; at > 0 && plates[at - 1].depth > p.depth; at--)
        plates[at] = plates[at - 1];
    plates[at] = p;
}

static void line(const Plate *p, int y, int top, int w, rgb tint)
{
    gfx_color(tint, 31);
    gfx_screen_quad(p->x - w / 2, y, w, LINE_H + 1, p->depth, 0, top, w, LINE_H + 1);
}

void nameplate_draw(int frame, bool show)
{
    struct { int left, right, top, bottom; } taken[PLATES];
    int placed = 0;
    gfx_glow(true);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(40));
    for (int i = 0; show && i < count; i++)
    {
        const Plate *p = &plates[i];
        const Label *l = &labels[p->label];
        if (!l->ready)
            continue;
        bool quest = p->icon == ICON_OFFER || p->icon == ICON_REWARD;
        int text = p->job ? LINE_H * 2 : LINE_H, mark = !p->icon ? 0 : quest ? 18 : 10;
        int w = p->job && l->job_w > l->name_w ? l->job_w : l->name_w, h = text + mark;
        // Ha valaki nagyon közel áll, a táblája akkor is a képen marad.
        int top = p->y - h < 1 ? 1 : p->y - h, left = p->x - w / 2;
        // Aki messzebb van, annak a táblája a közelebbié fölé csúszik.
        for (int k = 0; k < placed; k++)
            if (left < taken[k].right && left + w > taken[k].left && top < taken[k].bottom && top + h > taken[k].top)
            {
                top = taken[k].top - h;
                k = -1;
            }
        if (top < 0)
            continue; // Nem fér ki, majd ha közelebb megyünk
        taken[placed].left = left;
        taken[placed].right = left + w;
        taken[placed].top = top;
        taken[placed++].bottom = top + h;

        glBindTexture(0, textures[p->label]);
        line(p, top + mark, 0, l->name_w, p->close ? RGB15(31, 27, 9) : p->name_tint);
        if (p->job)
            line(p, top + mark + LINE_H - 1, JOB_V, l->job_w, p->job_tint);
        if (!p->icon)
            continue;
        gfx_atlas();
        int size = quest ? 16 : 8, u = (p->icon - ICON_OFFER) & 1, v = (p->icon - ICON_OFFER) >> 1;
        int bob = quest ? (sinLerp(frame * 240 & 32767) + FX_ONE) >> 12 : 0;
        gfx_color(p->icon == ICON_OFFER ? RGB15(31, 25, 5) : p->icon == ICON_REWARD ? RGB15(9, 31, 13)
                  : p->icon == ICON_SHOP ? RGB15(10, 26, 31) : WHITE, 31);
        gfx_screen_quad(p->x - size / 2, top + bob, size, size, p->depth,
                        (TILE_ROLES & 7) * 16 + u * 8, (TILE_ROLES >> 3) * 16 + v * 8, 8, 8);
    }
    gfx_atlas();
    gfx_glow(false);
    count = 0;
    clock_now++;
}

void nameplate_upload(void)
{
    static const uint16_t colors[16] = { 0, RGB15(2, 1, 3), RGB15(31, 31, 31) };
    // Képkockánként egy, hogy a festékkel együtt is beleférjen a VBlank idejébe.
    for (int i = 0; i < PLATES; i++)
    {
        if (!labels[i].stale)
            continue;
        if (!made)
        {
            glGenTextures(PLATES, textures);
            made = true;
        }
        labels[i].stale = false;
        glBindTexture(0, textures[i]);
        labels[i].ready = glTexImageNtr2D(GL_RGB16, TEX_W, TEX_H, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, canvas[i], NULL)
                          && (colored[i] || (first < 0 ? glColorTableNtr(16, colors) : glAssignColorTable(0, textures[first])));
        colored[i] = labels[i].ready;
        if (first < 0 && labels[i].ready)
            first = i;
        return;
    }
}
