#define GFX_LISTS
#include "gfx.h"

#include <string.h>

#include "atlas.h"
#include "paint.h"

int32_t gfx_origin[3];
int gfx_count;

static int texture;
static int paint_textures[GFX_PAINTERS];
static uint8_t canvas[GFX_PAINTERS][128 * 64 / 2] ALIGN(4);
static uint32_t painted[GFX_PAINTERS]; // Melyik oldalakon van festék
static volatile uint8_t stale;                // Kinek a textúráját kell kiküldeni
static int painter = -1;
static int light_r = 31, light_g = 31, light_b = 31;
static bool glowing;
static rgb haze;
static int haze_amount;
static int32_t right_x, right_z;
static int32_t eye_x, eye_z, eye_sin, eye_cos, eye_wide;

int32_t gfx_sight = GFX_FAR;

bool gfx_init(void)
{
    glInit();
    glEnable(GL_TEXTURE_2D | GL_BLEND | GL_ANTIALIAS | GL_FOG);
    glClearPolyID(0);
    glClearDepth(0x7FFF);
    glClearFogEnable(true);
    glViewport(0, 0, 255, 191);
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();

    vramSetBankA(VRAM_A_TEXTURE);
    vramSetBankF(VRAM_F_TEX_PALETTE);

    glGenTextures(1, &texture);
    glBindTexture(0, texture);
    if (!glTexImageNtr2D(GL_RGB256, 128, 256, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, atlasBitmap, NULL)
        || !glColorTableNtr(atlasPalLen / 2, atlasPal))
        return false;

    uint16_t colors[PAINT_COLORS];
    for (int i = 0; i < PAINT_COLORS; i++)
        colors[i] = paint_defs[i].color;
    glGenTextures(GFX_PAINTERS, paint_textures);
    for (int i = 0; i < GFX_PAINTERS; i++)
    {
        glBindTexture(0, paint_textures[i]);
        if (!glTexImageNtr2D(GL_RGB16, 128, 64, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, canvas[i], NULL)
            || !(i ? glAssignColorTable(0, paint_textures[0]) : glColorTableNtr(PAINT_COLORS, colors)))
            return false;
    }
    return true;
}

void gfx_exit(void)
{
    glDeleteTextures(1, &texture);
    glDeleteTextures(GFX_PAINTERS, paint_textures);
    glDisable(GL_FOG);
}

void gfx_begin_frame(void)
{
    gfx_count = 0;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(degreesToAngle(56), 4 * FX_ONE / 3, FX(0.15), FX(30));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glBindTexture(0, texture);
}

void gfx_set_origin(int32_t x, int32_t y, int32_t z)
{
    gfx_origin[0] = x;
    gfx_origin[1] = y;
    gfx_origin[2] = z;
}

void gfx_translate(int32_t x, int32_t y, int32_t z)
{
    // Teljes szélességgel: 16 mezőnél messzebb is helyes.
    glTranslatef32((x - gfx_origin[0]) >> 1, (y - gfx_origin[1]) >> 1, (z - gfx_origin[2]) >> 1);
}

void gfx_set_view(int32_t x, int32_t z, int16_t yaw)
{
    eye_x = x;
    eye_z = z;
    eye_sin = sinLerp(yaw);
    eye_cos = cosLerp(yaw);
}

void gfx_set_drop(int32_t drop) { eye_wide = drop > 0 ? drop / 3 : 0; }

bool gfx_visible(int32_t x, int32_t z, int32_t margin)
{
    int32_t dx = x - eye_x, dz = z - eye_z;
    int32_t side = fx_mul(dx, eye_cos) - fx_mul(dz, eye_sin);
    int32_t depth = fx_mul(dx, eye_sin) + fx_mul(dz, eye_cos);
    if (side < 0)
        side = -side;
    // Vízszintesen kb. 71 fok látszik.
    return depth > -margin && depth < gfx_sight + margin && side < fx_mul(depth + eye_wide, FX(0.73)) + margin * 5 / 4;
}

// --- Feliratok ---------------------------------------------------------------

#define FOCAL FX(180.5) // Egy mező ennyi képpont egy mezőről: 96 / tg(28 fok)

static int32_t look_from[3], look_side[3], look_up[3], look_ahead[3];

void gfx_set_lookat(const int32_t eye[3], const int32_t target[3])
{
    int32_t f[3];
    for (int i = 0; i < 3; i++)
    {
        look_from[i] = eye[i];
        f[i] = target[i] - eye[i];
    }
    int32_t flat = fx_length(f[0], f[2]);
    if (!flat)
        flat = 1;
    int32_t length = fx_length(flat, f[1]);
    look_side[0] = -f[2] * FX_ONE / flat;
    look_side[2] = f[0] * FX_ONE / flat;
    for (int i = 0; i < 3; i++)
        look_ahead[i] = f[i] * FX_ONE / length;
    look_up[0] = -fx_mul(look_side[2], look_ahead[1]);
    look_up[1] = fx_mul(look_side[2], look_ahead[0]) - fx_mul(look_side[0], look_ahead[2]);
    look_up[2] = fx_mul(look_side[0], look_ahead[1]);
}

bool gfx_project(int32_t x, int32_t y, int32_t z, int *px, int *py, int32_t *depth)
{
    int32_t dx = x - look_from[0], dy = y - look_from[1], dz = z - look_from[2];
    int32_t w = fx_mul(dx, look_ahead[0]) + fx_mul(dy, look_ahead[1]) + fx_mul(dz, look_ahead[2]);
    if (w < FX(0.4) || w > gfx_sight)
        return false;
    int32_t side = fx_mul(dx, look_side[0]) + fx_mul(dz, look_side[2]);
    int32_t up = fx_mul(dx, look_up[0]) + fx_mul(dy, look_up[1]) + fx_mul(dz, look_up[2]);
    *px = 128 + (int)((int64_t)side * FOCAL / w >> 12);
    *py = 96 - (int)((int64_t)up * FOCAL / w >> 12);
    *depth = w;
    return true;
}

void gfx_screen_quad(int px, int py, int w, int h, int32_t depth, int u, int v, int uw, int vh)
{
    // A kamera terében, így a vetítés pontosan a kért képpontokra viszi.
    // Messziről negyedében számolva, mert a v16 odáig nem érne el.
    int part = depth > FX(15) ? 4 : 1;
    int32_t z = depth / 2 / part;
    v16 left = (px - 128) * z * 2 / 361, right = (px + w - 128) * z * 2 / 361;
    v16 top = (96 - py) * z * 2 / 361, bottom = (96 - py - h) * z * 2 / 361;
    glPushMatrix();
    glLoadIdentity();
    if (part > 1)
        glScalef32(part * FX_ONE, part * FX_ONE, part * FX_ONE);
    glBegin(GL_QUADS);
    glTexCoord2t16(inttot16(u), inttot16(v + vh));
    glVertex3v16(left, bottom, -z);
    glTexCoord2t16(inttot16(u + uw), inttot16(v + vh));
    glVertex3v16(right, bottom, -z);
    glTexCoord2t16(inttot16(u + uw), inttot16(v));
    glVertex3v16(right, top, -z);
    glTexCoord2t16(inttot16(u), inttot16(v));
    glVertex3v16(left, top, -z);
    glEnd();
    glPopMatrix(1);
    gfx_count++;
}

static int fullness;
static bool staged;
int gfx_fullness(void) { return fullness; }

// A tájon túl a szereplőknek, a víznek és a feliratoknak is kell hely, különben ők tűnnének el.
#define ROOM_MOST  1750
#define ROOM_LEAST 900
static int room = ROOM_MOST, world_count;
static bool torn;
int gfx_room(void) { return room; }
void gfx_world_done(void) { world_count = gfx_count; }
// Ennyi lap jut még a szereplőknek, ha a táj a lehető legkisebbre húzódik.
int gfx_spare(void) { return 1950 - ROOM_LEAST - (gfx_count - world_count); }
bool gfx_torn(void) { return torn; }

static void measure_room(void)
{
    int next = ROOM_MOST, others = gfx_count - world_count;
    if (fullness >= 99) // Túlcsordult: a valódi szám már nem látszik
        next = room - 200;
    else if (fullness > 50)
        next = gfx_count * 95 / fullness - others;
    if (next > room + 10) // Lassan enged vissza, hogy ne villogjon
        next = room + 10;
    room = next < ROOM_LEAST ? ROOM_LEAST : next > ROOM_MOST ? ROOM_MOST : next;
}

void gfx_end_frame(void)
{
    // 6144 csúcs és 2048 lap fér el. Ami azon túl jön, az nyomtalanul eltűnik.
    int corners = gfx_count * 4, sides = gfx_count;
#ifdef ARM9
    glGetInt(GL_GET_VERTEX_RAM_COUNT, &corners);
    glGetInt(GL_GET_POLYGON_RAM_COUNT, &sides);
#endif
    corners = corners * 100 / 6144;
    sides = sides * 100 / 2048;
    fullness = corners > sides ? corners : sides;
    if (staged)
        room = ROOM_MOST;
    else
        measure_room();
#ifdef ARM9
    // A chip soronként rajzol. Ha egy sorban túl sok a lap, az igazi gépen csíkot hagy.
    torn = GFX_CONTROL & GL_COLOR_UNDERFLOW;
    if (torn)
        GFX_CONTROL |= GL_COLOR_UNDERFLOW; // Az egyes írása törli
#endif
    // A síkban minden egyforma messze van: ott a z dönt.
    glFlush(staged ? GL_ZBUFFERING : GL_WBUFFERING);
    staged = false;
}

void gfx_stage(void)
{
    staged = true;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthof32(0, FX(4), 0, FX(3), FX(-8), FX(8));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gfx_set_origin(0, 0, 0);
    // Az origóból nézünk: közel van minden, egy doboz sem marad ki.
    gfx_set_view(0, 0, 16384);
    gfx_set_billboard(16384);
    gfx_detail_all();
    gfx_haze(0, 0);
    gfx_set_light(31, 31, 31);
}

void gfx_atlas(void) { glBindTexture(0, texture); }

int32_t gfx_depth(int32_t x, int32_t z)
{
    return fx_mul(x - eye_x, eye_sin) + fx_mul(z - eye_z, eye_cos);
}

int32_t gfx_mark_size(int32_t x, int32_t z)
{
    return fx_clamp((gfx_depth(x, z) - FX(1.5)) / 2, 0, FX_ONE);
}

void gfx_set_light(int r, int g, int b)
{
    light_r = r;
    light_g = g;
    light_b = b;
}

rgb gfx_light(void) { return RGB15(light_r, light_g, light_b); }

void gfx_haze(rgb color, int amount)
{
    haze = color;
    haze_amount = amount;
}

void gfx_glow(bool on)
{
    glowing = on;
}

// Minden csúcsnál lefut, ezért a gyors memóriában van.
ITCM_CODE void gfx_color(rgb tint, int shade)
{
    int r = tint & 31, g = (tint >> 5) & 31, b = (tint >> 10) & 31;
    if (!glowing)
    {
        r = r * light_r * shade / 961;
        g = g * light_g * shade / 961;
        b = b * light_b * shade / 961;
    }
    glColor(haze_amount ? gfx_mix(RGB15(r, g, b), haze, haze_amount) : RGB15(r, g, b));
}

ITCM_CODE rgb gfx_mix(rgb a, rgb b, int t)
{
    int out = 0;
    for (int shift = 0; shift <= 10; shift += 5)
    {
        int from = (a >> shift) & 31, to = (b >> shift) & 31;
        out |= (from + (to - from) * t / 31) << shift;
    }
    return out;
}

// Rögzítve ugyanaz, de a csúcsok a tárba mennek. Külön van, hogy az élő rajzolás
// minden csúcsnál ne kérdezze meg, hová kell írnia.
static void box_list(const Box *box, rgb tint)
{
    int x = box->x * UNIT, z = box->z * UNIT, w = box->w * UNIT, d = box->d * UNIT;
    int y0 = box->y * UNIT, y1 = y0 + box->h * UNIT, tw = w * box->top / 32, td = d * box->top / 32;
    const int side_x[4] = { -1, 1, 1, -1 }, side_z[4] = { 1, 1, -1, -1 };
    static const uint8_t shades[4] = { 28, 22, 25, 30 };
    gfx_count += box->top ? 3 : 2;
    glBegin(GL_QUADS);
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) & 3, tile = i == 0 ? box->front : box->side;
        gfx_color(tint, shades[i]);
        gfx_uv(tile, 0, 16);
        glVertex3v16(x + side_x[i] * w, y0, z + side_z[i] * d);
        gfx_uv(tile, 16, 16);
        glVertex3v16(x + side_x[j] * w, y0, z + side_z[j] * d);
        gfx_uv(tile, 16, 0);
        glVertex3v16(x + side_x[j] * tw, y1, z + side_z[j] * td);
        gfx_uv(tile, 0, 0);
        glVertex3v16(x + side_x[i] * tw, y1, z + side_z[i] * td);
    }
    if (!box->top)
        return;
    gfx_color(tint, 31);
    for (int i = 0; i < 4; i++)
    {
        gfx_uv(box->cap, (i == 1 || i == 2) ? 16 : 0, i < 2 ? 16 : 0);
        glVertex3v16(x + side_x[i] * tw, y1, z + side_z[i] * td);
    }
}

static int smallest; // Fél szélesség, Box-egységben
static int crush;    // Zsúfolt képen a közeli alakok apró díszei is elmaradnak, nyolcanként egy egységnyi
#define CRUSH_MOST 24

void gfx_detail(int32_t x, int32_t z, int32_t size)
{
    // Egy egység 180 / 32 / távolság képpont. Közelről minden látszik.
    int32_t away = gfx_depth(x, z);
    smallest = away < FX(5) ? 0 : (int)(away * 3 / 16 / (size >> 4)) >> 4;
    if (crush && away > FX(2.5) && fx_beyond(x - gfx_origin[0], z - gfx_origin[2], FX(0.1)))
        smallest += (crush + 7) / 8; // A saját kobold és az épp készülő lista a középpontban van
}

void gfx_crush(int step)
{
    crush += step;
    crush = crush < 0 ? 0 : crush > CRUSH_MOST ? CRUSH_MOST : crush;
}

void gfx_detail_all(void) { smallest = 0; }
void gfx_smallest(int half) { smallest = half; }

// A legtöbbet hívott rajzoló: egy kobold is száz doboz. A csúcsok és a minta
// sarkai előre, egyetlen szóba csomagolva készülnek, mert egy szó egy írás.
#ifdef ARM9
#define SEND_UV(word) (GFX_TEX_COORD = (word))
#define SEND_VERTEX(xy, z) (GFX_VERTEX16 = (xy), GFX_VERTEX16 = (z))
#else
#define SEND_UV(word) (glTexCoord2t16)((t16)(word), (t16)((word) >> 16))
#define SEND_VERTEX(xy, z) (glVertex3v16)((v16)(xy), (v16)((xy) >> 16), (z))
#endif

ITCM_CODE void gfx_box(const Box *box, rgb tint)
{
    if (box->w < smallest && box->d < smallest && box->h < 2 * smallest)
        return;
    if (list_on)
    {
        box_list(box, tint);
        return;
    }
    int x = box->x * UNIT, z = box->z * UNIT, w = box->w * UNIT, d = box->d * UNIT, top = box->top;
    uint32_t y0 = (uint32_t)(box->y * UNIT) << 16, y1 = (uint32_t)((box->y + box->h) * UNIT) << 16;
    int tw = w * top / 32, td = d * top / 32;
    #define AT(y, x) ((y) | (uint16_t)(x))
    // Körbejárás felülről: a sarkok előbb alul, aztán felül.
    uint32_t low[4] = { AT(y0, x - w), AT(y0, x + w), AT(y0, x + w), AT(y0, x - w) };
    uint32_t high[4] = { AT(y1, x - tw), AT(y1, x + tw), AT(y1, x + tw), AT(y1, x - tw) };
    #undef AT
    int low_z[4] = { z + d, z + d, z - d, z - d }, high_z[4] = { z + td, z + td, z - td, z - td };
    static const uint8_t shades[4] = { 28, 22, 25, 30 };
    gfx_count += top ? 3 : 2; // A többi oldal háttal áll

    (glBegin)(GL_QUADS);
    #define CORNER(tile) ((uint32_t)((tile) >> 3) << 24 | (uint32_t)((tile) & 7) << 8)
    #define RIGHT 255u        // Tizenhat textúrapont, egy hajszállal beljebb
    #define DOWN  (255u << 16)
    uint32_t uv = CORNER(box->front);
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) & 3;
        if (i == 1)
            uv = CORNER(box->side);
        gfx_color(tint, shades[i]);
        SEND_UV(uv + DOWN);
        SEND_VERTEX(low[i], low_z[i]);
        SEND_UV(uv + DOWN + RIGHT);
        SEND_VERTEX(low[j], low_z[j]);
        SEND_UV(uv + RIGHT);
        SEND_VERTEX(high[j], high_z[j]);
        SEND_UV(uv);
        SEND_VERTEX(high[i], high_z[i]);
    }
    if (top > 0)
    {
        gfx_color(tint, 31);
        uv = CORNER(box->cap);
        SEND_UV(uv + DOWN);
        SEND_VERTEX(high[0], high_z[0]);
        SEND_UV(uv + DOWN + RIGHT);
        SEND_VERTEX(high[1], high_z[1]);
        SEND_UV(uv + RIGHT);
        SEND_VERTEX(high[2], high_z[2]);
        SEND_UV(uv);
        SEND_VERTEX(high[3], high_z[3]);
    }
    (glEnd)();
}

// --- Festék ------------------------------------------------------------------

void gfx_paint_set(int who, int place, const uint8_t *art)
{
    // Festék nélkül a vászon is üres: a legtöbbször nincs mit nézni.
    if (!art && !(painted[who] >> place * PAINT_FACES & ((1 << PAINT_FACES) - 1)))
        return;
    for (int face = 0; face < PAINT_FACES; face++)
    {
        int tile = place * PAINT_FACES + face;
        uint8_t *to = canvas[who] + (tile >> 3) * PAINT_SIDE * 64 + (tile & 7) * PAINT_ROW;
        uint8_t any = 0;
        for (int y = 0; y < PAINT_SIDE; y++, to += 64)
        {
            static const uint8_t blank[PAINT_ROW];
            const uint8_t *from = art ? art + face * PAINT_FACE + y * PAINT_ROW : blank;
            for (int i = 0; i < PAINT_ROW; i++)
                any |= from[i];
            if (memcmp(to, from, PAINT_ROW))
            {
                memcpy(to, from, PAINT_ROW);
                __asm__ volatile("" ::: "memory"); // Előbb a kép, aztán a jelzés
                stale |= 1 << who;
            }
        }
        painted[who] = any ? painted[who] | 1u << tile : painted[who] & ~(1u << tile);
    }
}

void gfx_texture_send(int name, int w, int h, const void *pixels)
{
#ifdef ARM9
    // Sem DMA, sem rajzparancs: a fő szál közben épp rajzolhat.
    vu32 *to = glGetTexturePointer(name);
    if (!to || (u32)to < (u32)VRAM_A || (u32)to >= (u32)VRAM_B)
        return;
    const u32 *from = pixels;
    vramSetBankA(VRAM_A_LCD);
    for (int i = w * h / 8; i > 0; i -= 4, to += 4, from += 4)
    {
        u32 a = from[0], b = from[1], c = from[2], d = from[3];
        to[0] = a; to[1] = b; to[2] = c; to[3] = d;
    }
    vramSetBankA(VRAM_A_TEXTURE);
#else
    glBindTexture(0, name);
    glTexImageNtr2D(GL_RGB16, w, h, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, pixels, NULL);
#endif
}

void gfx_paint_upload(void)
{
    // Képkockánként egy: így biztosan belefér a VBlank idejébe.
    for (int i = 0; i < GFX_PAINTERS; i++)
        if (stale >> i & 1)
        {
            stale &= ~(1 << i);
            gfx_texture_send(paint_textures[i], 128, 64, canvas[i]);
            return;
        }
}

void gfx_paint_use(int who) { painter = who; }

bool gfx_face_painted(int place, int face)
{
    return (unsigned)painter < GFX_PAINTERS && (unsigned)place < PAINT_PLACES &&
           (unsigned)face < PAINT_FACES && (painted[painter] & (1u << (place*PAINT_FACES+face)));
}

void gfx_paint_box(const Box *box, int place, const int8_t faces[5])
{
    gfx_paint_part(box, place, faces, 0, box->h, 0, 16);
}

void gfx_paint_part(const Box *box, int place, const int8_t faces[5], int from, int to, int v0, int v1)
{
    if (painter < 0 || !(painted[painter] >> place * PAINT_FACES & ((1 << PAINT_FACES) - 1)))
        return;
    // Hajszállal a tárgy lapjai előtt, különben összevillannának.
    const int lift = 10;
    bool cap = box->top && to == box->h;
    int x = box->x * UNIT, z = box->z * UNIT, y0 = (box->y + from) * UNIT, y1 = (box->y + to) * UNIT + (cap ? lift : 0);
    // A doboz felfelé keskenyedik: a sáv alja és teteje is ezt követi.
    int low = 32 * box->h - (32 - box->top) * from, high = 32 * box->h - (32 - box->top) * to, full = 32 * box->h;
    int w = box->w * UNIT * low / full + lift, d = box->d * UNIT * low / full + lift;
    int tw = box->w * UNIT * high / full + lift, td = box->d * UNIT * high / full + lift;
    v16 bx[4] = { x - w, x + w, x + w, x - w };
    v16 bz[4] = { z + d, z + d, z - d, z - d };
    v16 cx[4] = { x - tw, x + tw, x + tw, x - tw };
    v16 cz[4] = { z + td, z + td, z - td, z - td };
    static const uint8_t shades[4] = { 28, 22, 25, 30 };

    glBindTexture(0, paint_textures[painter]);
    glBegin(GL_QUADS);
    for (int i = 0; i < 5; i++)
    {
        int tile = place * PAINT_FACES + faces[i];
        if (faces[i] < 0 || !(painted[painter] >> tile & 1) || (i == 4 && !cap))
            continue;
        gfx_count++;
        gfx_color(WHITE, i < 4 ? shades[i] : 31);
        if (i == 4)
        {
            for (int k = 0; k < 4; k++)
            {
                gfx_uv(tile, k == 1 || k == 2 ? 16 : 0, k < 2 ? 16 : 0);
                glVertex3v16(cx[k], y1, cz[k]);
            }
            continue;
        }
        int j = (i + 1) & 3;
        gfx_uv(tile, 0, v1);
        glVertex3v16(bx[i], y0, bz[i]);
        gfx_uv(tile, 16, v1);
        glVertex3v16(bx[j], y0, bz[j]);
        gfx_uv(tile, 16, v0);
        glVertex3v16(cx[j], y1, cz[j]);
        gfx_uv(tile, 0, v0);
        glVertex3v16(cx[i], y1, cz[i]);
    }
    glEnd();
    glBindTexture(0, texture);
}

void gfx_set_billboard(int16_t camera_yaw)
{
    right_x = -cosLerp(camera_yaw);
    right_z = sinLerp(camera_yaw);
}

ITCM_CODE void gfx_billboard(int32_t x, int32_t y, int32_t z, int32_t half, int tile)
{
    if (!gfx_level(y))
        return;
    int vx = VIEW_X(x), vy = VIEW_Y(y), vz = VIEW_Z(z);
    int h = half >> 1;
    int rx = fx_mul(right_x, h), rz = fx_mul(right_z, h);

    int u=0,v=0,size=16;
    if(tile>=ICON_OFFER && tile<=ICON_TALK)
    {
        u=((tile-ICON_OFFER)&1)*8;
        v=((tile-ICON_OFFER)>>1)*8;
        size=8;
        tile=TILE_ROLES;
    }
    glBegin(GL_QUADS);
    gfx_uv(tile, u, v+size);
    glVertex3v16(vx - rx, vy - h, vz - rz);
    gfx_uv(tile, u+size, v+size);
    glVertex3v16(vx + rx, vy - h, vz + rz);
    gfx_uv(tile, u+size, v);
    glVertex3v16(vx + rx, vy + h, vz + rz);
    gfx_uv(tile, u, v);
    glVertex3v16(vx - rx, vy + h, vz - rz);
    glEnd();
}

void gfx_beam(const int32_t from[3], const int32_t to[3], int32_t half, int tile)
{
    if (!gfx_level(from[1]) || !gfx_level(to[1]))
        return;
    int ax = VIEW_X(from[0]), ay = VIEW_Y(from[1]), az = VIEW_Z(from[2]);
    int bx = VIEW_X(to[0]), by = VIEW_Y(to[1]), bz = VIEW_Z(to[2]);
    // A szélessége merőleges a képernyőn látszó irányára.
    int along = fx_mul(bx - ax, right_x) + fx_mul(bz - az, right_z), up = by - ay;
    int length = fx_length(along, up);
    if (length == 0)
        length = 1;
    int side = half / 2 * up / length, rise = half / 2 * along / length;
    int wx = fx_mul(right_x, side), wz = fx_mul(right_z, side);

    glBegin(GL_QUADS);
    gfx_uv(tile, 0, 16);
    glVertex3v16(ax - wx, ay + rise, az - wz);
    gfx_uv(tile, 16, 16);
    glVertex3v16(ax + wx, ay - rise, az + wz);
    gfx_uv(tile, 16, 0);
    glVertex3v16(bx + wx, by - rise, bz + wz);
    gfx_uv(tile, 0, 0);
    glVertex3v16(bx - wx, by + rise, bz - wz);
    glEnd();
}

void gfx_number(int32_t x, int32_t y, int32_t z, int32_t half, int value)
{
    if (!gfx_level(y))
        return;
    int digit[5], count = 0;
    do
        digit[count++] = value % 10;
    while ((value /= 10) && count < 5);

    int vx = VIEW_X(x), vy = VIEW_Y(y), vz = VIEW_Z(z), h = half >> 1;
    glBegin(GL_QUADS);
    for (int i = 0; i < count; i++)
    {
        int d = digit[count - 1 - i], tile = TILE_DIGITS + d / 4;
        int u = d % 2 * 8, v = d % 4 / 2 * 8;
        int left = (2 * i - count) * h * 7 / 8, right = left + 2 * h;
        gfx_uv(tile, u, v + 8);
        glVertex3v16(vx + fx_mul(right_x, left), vy - h, vz + fx_mul(right_z, left));
        gfx_uv(tile, u + 8, v + 8);
        glVertex3v16(vx + fx_mul(right_x, right), vy - h, vz + fx_mul(right_z, right));
        gfx_uv(tile, u + 8, v);
        glVertex3v16(vx + fx_mul(right_x, right), vy + h, vz + fx_mul(right_z, right));
        gfx_uv(tile, u, v);
        glVertex3v16(vx + fx_mul(right_x, left), vy + h, vz + fx_mul(right_z, left));
    }
    glEnd();
}
