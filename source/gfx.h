// 3D rajzolás alapjai: textúralap, fényerő, dobozok és kamera felé forduló lapok.

#ifndef GFX_H
#define GFX_H

#include <nds.h>

#include "fx.h"
#include "tiles.h"
#ifdef GFX_LISTS
#include "list.h" // Innentől a rajzparancsok listába is mehetnek
#endif


// 1/32 mező egységben. A w és a d fél szélesség, a h teljes magasság, az y az
// alja. A top a teteje mérete: 32 egyenes doboz, 0 csúcsos.
typedef struct
{
    int8_t x, y, z;
    uint8_t w, h, d, top;
    uint8_t side, front, cap; // TILE_
} Box;

#define UNIT 64 // Egy Box-egység a GPU koordinátáiban

#define WHITE RGB15(31, 31, 31)

bool gfx_init(void);
void gfx_exit(void);
void gfx_begin_frame(void);
// Sík színpad a világ helyett: egy képpont 1/64, az y fölfelé nő, a nagyobb z van közelebb (-8..8).
void gfx_stage(void);

// A világ pontjai a gazdapont körül kerülnek a GPU-hoz, mert az csak -8..8-ig lát.
void gfx_set_origin(int32_t x, int32_t y, int32_t z);
static inline v16 gfx_view(int32_t value, int32_t origin)
{
    return (value - origin) >> 1;
}
extern int32_t gfx_origin[3];
extern int gfx_count; // Nagyjából ennyi látható lap ment ki ebben a képkockában
#define VIEW_X(v) gfx_view(v, gfx_origin[0])
#define VIEW_Y(v) gfx_view(v, gfx_origin[1])
#define VIEW_Z(v) gfx_view(v, gfx_origin[2])
// Elfér-e ilyen magasan egy csúcs. Repülve a talaj már messzebb van, mint amit a
// számábrázolás bír: onnan az ég aljára fordulna át.
static inline bool gfx_level(int32_t y) { return y - gfx_origin[1] < FX(15) && gfx_origin[1] - y < FX(15); }
void gfx_translate(int32_t x, int32_t y, int32_t z); // Világkoordinátába tol

// Látszhat-e, ami a hely körül margin sugarú körben van. A lista elemeit rajzolás
// előtt érdemes vele kiszűrni. A gfx_set_view adja meg, honnan nézünk.
#define GFX_FAR FX(44) // Kint eddig látni, a köd épp előtte zár
extern int32_t gfx_sight; // Most eddig: zsúfolt helyen a köd közelebb jön, a world_draw állítja
#define GFX_CLOSE FX(15) // Eddig pontosak a világ mezőin álló csúcsok (v16)
void gfx_set_view(int32_t x, int32_t z, int16_t yaw);
void gfx_set_drop(int32_t drop); // Ennyivel van a táj a kamera alatt: a magasból szélesebben látni
bool gfx_visible(int32_t x, int32_t z, int32_t margin);
int32_t gfx_depth(int32_t x, int32_t z); // Milyen messze van a kamera előtt
// Lebegő jelek mérete: a kamera előtt összemennek, hogy ne takarják el a képet. FX_ONE a teljes, 0: nem kell.
int32_t gfx_mark_size(int32_t x, int32_t z);

void gfx_set_light(int r, int g, int b); // 0-31
rgb gfx_light(void); // A mostani fény. Az ennél készült lista színe jó.
// Feliratok a képernyő képpontjain, a világban elfoglalt mélységükkel. A gfx_set_lookat
// után és a képkocka vetítésével használható. Hamis: a kamera mögött van.
void gfx_set_lookat(const int32_t eye[3], const int32_t target[3]);
bool gfx_project(int32_t x, int32_t y, int32_t z, int *px, int *py, int32_t *depth);
void gfx_screen_quad(int px, int py, int w, int h, int32_t depth, int u, int v, int uw, int vh); // u, v: textúrapont
int gfx_fullness(void); // Az előző kép ennyi százalékát töltötte meg annak, ami a hardverbe fér
int gfx_room(void);     // Ennyi lapnál tele a kép, ha a táj után jövőknek is hely kell
int gfx_spare(void); // Ennyi lap jut még a szereplőknek
void gfx_world_done(void); // Idáig tartott a táj, innen a szereplők jönnek
bool gfx_torn(void);    // Az előző képnél nem győzte sorról sorra a 3D chip
void gfx_end_frame(void);
void gfx_atlas(void); // Vissza a közös textúralapra

void gfx_glow(bool on);                  // Igaz: a napszak nem sötétíti
void gfx_haze(rgb color, int amount);    // Távoli tárgyak párája, 0: nincs
void gfx_color(rgb tint, int shade);     // 0-31
rgb gfx_mix(rgb a, rgb b, int t);        // t: 0-31

// A csempe széle egy hajszállal beljebb van, különben a szomszéd csempe színe
// vékony vonalként átüt.
static inline void gfx_uv(int tile, int u, int v) // u, v: 0-16
{
    glTexCoord2t16(inttot16((tile & 7) * 16 + u) - (u == 16), inttot16((tile >> 3) * 16 + v) - (v == 16));
}

void gfx_box(const Box *box, rgb tint);
// Messziről a két képpontnál kisebb dobozok nem látszanak: ezek kimaradnak. A size a
// modell nagyítása. A modell után vissza kell állítani: gfx_detail_all.
void gfx_detail(int32_t x, int32_t z, int32_t size);
void gfx_detail_all(void);
void gfx_crush(int step); // Végső tartalék, ha a táj már nem tud többet engedni
void gfx_smallest(int half); // Ugyanez egy megadott mérettel, ha a lista több távolságra kell

// A festett felszerelés rétege. Egy kobold öt tárgyának öt-öt oldala egy
// textúrán van, lásd paint.h. A 0. szín átlátszó: alatta a tárgy anyaga látszik.
#define GFX_PAINTERS 6
void gfx_paint_set(int who, int place, const uint8_t *art); // NULL: nincs rajta festék
void gfx_paint_upload(void);  // Megszakításból, lásd vblank.h
// Kész, 16 színű textúra újraírása a képváltás szünetében. Megszakításból is hívható.
void gfx_texture_send(int name, int w, int h, const void *pixels);
void gfx_paint_use(int who);  // A következő kobold ezé, -1: senkié
// faces: elöl, bal oldal (+x), hátul, jobb oldal, fölül. Oldalszám vagy -1.
bool gfx_face_painted(int place, int face);
void gfx_paint_box(const Box *box, int place, const int8_t faces[5]);
// Csak a doboz egy sávja, from-tól to-ig a saját aljától mérve, a kép v0-v1 sorával (0-16).
// Így a rajz a látszó részre kerül, és több egymásra tett dobozon is folytatódhat.
void gfx_paint_part(const Box *box, int place, const int8_t faces[5], int from, int to, int v0, int v1);

void gfx_set_billboard(int16_t camera_yaw);
// Kamera felé forduló sáv két pont között: nyíl, villám, csóva.
void gfx_beam(const int32_t from[3], const int32_t to[3], int32_t half, int tile);
void gfx_number(int32_t x, int32_t y, int32_t z, int32_t half, int value);
void gfx_billboard(int32_t x, int32_t y, int32_t z, int32_t half, int tile); // Világkoordináta

#endif
