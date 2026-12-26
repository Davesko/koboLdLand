#include "nameplate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "marks.h"
#include "ui.h"

#define TEX_W  128
#define TEX_H  32
#define LINE_H 12     // Egy sor a peremével
#define JOB_V  14     // A második sor a textúrán
#define FULL   FX(9)  // A kamerától. Ennél messzebb a tábla a távolsággal kicsinyedik

// Egy elkészült felirat. Addig marad meg, amíg a helye másnak nem kell.
typedef struct
{
    char name[32], job[32];
    uint8_t name_w, job_w;
    int mark; // A foglalkozás előtti jel, vagy -1
    volatile bool stale, ready; // A képváltás megszakítása is írja
    int used; // Melyik képben kellett utoljára
    int lift, shown; // Mennyivel csúszott a többi fölé, és melyik képben volt kint
} Label;

typedef struct
{
    int label, x, y, icon;
    int32_t depth;
    rgb name_tint, job_tint;
    bool close;
} Plate;

static Label labels[PLATES];
static uint8_t (*canvas)[TEX_W * TEX_H / 2]; // 60 KB: a DSi 16 MB-jában, a program saját 3,5 MB-jába nem fér
static int textures[PLATES];
static bool made;
static Plate plates[PLATES];
static int count, clock_now = 1, written; // written: ebben a képben már készült egy új felirat

// A betűk fehérek, körülöttük egy képpont sötét perem.
static int write_line(uint8_t *to, int top, const char *text, int mark)
{
    static uint8_t ink[LINE_H + 2][TEX_W];
    memset(ink, 0, sizeof(ink));
    int left = mark >= 0 ? MARK_SIDE + 3 : 0;
    for (int y = 0; y < MARK_SIDE && left; y++)
        for (int x = 0; x < MARK_SIDE; x++)
            ink[y + 3][x + 1] = mark_ink(mark, x, y);
    int w = left + ui_text_mask(ink[1] + 1 + left, TEX_W, TEX_W - 2 - left, text) + 1;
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

void nameplate_init(void)
{
    static const uint16_t colors[16] = { 0, RGB15(2, 1, 3), RGB15(31, 31, 31) };
    made = true;
    if (!canvas && !(canvas = calloc(PLATES, sizeof(*canvas))))
        return; // Kevés a memória (DS mód): névtábla nélkül megy tovább
    glGenTextures(PLATES, textures);
    for (int i = 0; i < PLATES; i++)
    {
        glBindTexture(0, textures[i]);
        glTexImageNtr2D(GL_RGB16, TEX_W, TEX_H, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, canvas[i], NULL);
        if (i)
            glAssignColorTable(0, textures[0]); // Egy palettán osztoznak
        else
            glColorTableNtr(16, colors);
    }
    gfx_atlas();
}

static int find(const char *name, const char *job, int mark)
{
    int oldest = 0;
    for (int i = 0; i < PLATES; i++)
    {
        if (labels[i].used && labels[i].mark == mark && !strcmp(labels[i].name, name) && !strcmp(labels[i].job, job))
            return i;
        if (labels[i].used < labels[oldest].used)
            oldest = i;
    }
    Label *l = &labels[oldest];
    if (l->used >= clock_now - 1 && l->used) // Még a képernyőn van
        return -1;
    if (written == clock_now) // Egy képben egy új: a megírása drága
        return -1;
    if (!made)
        nameplate_init();
    if (!canvas)
        return -1;
    written = clock_now;
    l->stale = l->ready = false; // Amíg íródik, nem mehet ki
    __asm__ volatile("" ::: "memory");
    l->shown = 0;
    l->mark = mark;
    snprintf(l->name, sizeof(l->name), "%s", name);
    snprintf(l->job, sizeof(l->job), "%s", job);
    memset(canvas[oldest], 0, sizeof(canvas[0]));
    l->name_w = write_line(canvas[oldest], 0, name, -1);
    l->job_w = *job ? write_line(canvas[oldest], JOB_V, job, mark) : 0;
    __asm__ volatile("" ::: "memory");
    l->stale = true;
    return oldest;
}

void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z,
                   rgb name_tint, rgb job_tint, int icon, bool close)
{
    int mark = icon >= PLATE_MARK ? icon - PLATE_MARK : -1;
    Plate p = { .icon = mark >= 0 ? 0 : icon, .name_tint = name_tint, .job_tint = job_tint, .close = close };
    if (count == PLATES || !gfx_project(x, y, z, &p.x, &p.y, &p.depth) || p.x < -64 || p.x > 320 || p.y > 200)
        return;
    p.label = find(name, job ? job : "", mark);
    if (p.label < 0)
        return;
    labels[p.label].used = clock_now;
    int at = count++; // A legközelebbi elöl
    for (; at > 0 && plates[at - 1].depth > p.depth; at--)
        plates[at] = plates[at - 1];
    plates[at] = p;
}

static int scaled(int size, int32_t scale) { return (size * scale + FX_ONE / 2) >> 12; }

static void line(const Plate *p, int y, int top, int w, int32_t scale, rgb tint)
{
    int wide = scaled(w, scale);
    gfx_color(tint, 31);
    gfx_screen_quad(p->x - wide / 2, y, wide, scaled(LINE_H + 1, scale), p->depth, 0, top, w, LINE_H + 1);
}

void nameplate_draw(int frame, bool show)
{
    struct { int left, right, top, bottom; } taken[PLATES];
    int placed = 0;
    gfx_glow(true);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(40) | POLY_FOG);
    for (int i = 0; show && i < count; i++)
    {
        const Plate *p = &plates[i];
        Label *l = &labels[p->label];
        if (!l->ready)
            continue;
        int32_t scale = p->depth <= FULL ? FX_ONE : FX(9 * 64) / (p->depth >> 6);
        bool quest = p->icon == ICON_OFFER || p->icon == ICON_REWARD;
        // A küldetés jele messziről is kivehető marad.
        int size = !p->icon ? 0 : quest ? scaled(16, scale < FX(0.5) ? FX(0.5) : scale) : scaled(8, scale);
        int row = scaled(LINE_H - 1, scale), text = row * (l->job_w ? 2 : 1) + 1, mark = size + (size >= 8 ? 2 : 0);
        int w = scaled(l->job_w > l->name_w ? l->job_w : l->name_w, scale), h = text + mark;
        // Ha valaki nagyon közel áll, a táblája akkor is a képen marad.
        int top = p->y - h < 1 && p->y > -40 ? 1 : p->y - h, left = p->x - w / 2, start = top;
        // Aki messzebb van, annak a táblája a közelebbié fölé csúszik. A kicsik nem zavarnak.
        for (int k = 0; k < placed && scale > FX(0.6); k++)
            if (left < taken[k].right && left + w > taken[k].left && top < taken[k].bottom && top + h > taken[k].top)
            {
                top = taken[k].top - h;
                k = -1;
            }
        // Nem ugrik a helyére, hanem odacsúszik.
        int lift = start - top;
        if (l->shown == clock_now - 1)
            lift = fx_clamp(lift, l->lift - 2, l->lift + 2);
        l->lift = lift;
        l->shown = clock_now;
        if (scale > FX(0.6))
        {
            taken[placed].left = left;
            taken[placed].right = left + w;
            taken[placed].top = top;
            taken[placed++].bottom = top + h;
        }
        top = start - lift;

        glBindTexture(0, textures[p->label]);
        line(p, top + mark, 0, l->name_w, scale, p->close ? RGB15(31, 27, 9) : p->name_tint);
        if (l->job_w)
            line(p, top + mark + row, JOB_V, l->job_w, scale, p->job_tint);
        if (!p->icon)
            continue;
        gfx_atlas();
        int u = (p->icon - ICON_OFFER) & 1, v = (p->icon - ICON_OFFER) >> 1;
        int bob = quest ? (sinLerp(frame * 240 & 32767) + FX_ONE) >> 12 : 0;
        gfx_color(p->icon == ICON_OFFER ? RGB15(31, 25, 5) : p->icon == ICON_REWARD ? RGB15(9, 31, 13)
                  : WHITE, 31);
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
    // Képkockánként egy, hogy a festékkel együtt is beleférjen a szünetbe.
    for (int i = 0; i < PLATES; i++)
        if (labels[i].stale)
        {
            labels[i].stale = false;
            gfx_texture_send(textures[i], TEX_W, TEX_H, canvas[i]);
            labels[i].ready = true;
            return;
        }
}
