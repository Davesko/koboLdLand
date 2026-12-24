// Rajzolás az alsó képernyőre: a graphics/uisheet.png lap részei, átszínezés és
// ékezetes szöveg. Memóriába rajzol, az ui_flush() csak a változott sorokat küldi ki.

#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#define UI_WIDTH  256
#define UI_HEIGHT 192

// Hol mi van a lapon. A tools/make_ui.py szerint.
enum
{
    SHEET_PLAY = 0,      // 256x192-es háttér
    SHEET_BAG = 192,     // 256x192-es háttér
    SHEET_SKILLS = 384,  // 32x32, a képesség azonosítója szerint
    SHEET_ITEMS = 480,   // 24x24, soronként 10
    SHEET_QUICK = 528,   // 32x32: ital, társállat
    SHEET_MARKS = 560,   // 8x8 térképjelek
    SHEET_DOLL = 576,    // 24x32 rétegek, soronként 10
    SHEET_FONT = 672,    // 8x11, soronként 32
    SHEET_TABS = 720,    // 22x22, 24 képpontonként
    SHEET_WOOD = 744,    // 256x48-as, függőlegesen ismételhető deszkák
    WOOD_H = 48,
    SHEET_SKILLS_MORE = 792, // 32x32, a 25. azonosítótól
    SHEET_CRAFT = 920,   // 16x16 anyagok és készletek, soronként 16
};

// Színsorok: a lap festhető (1-4.) színei helyére kerülnek.
enum
{
    RAMP_IRON,
    RAMP_MAIL,
    RAMP_LEATHER,
    RAMP_CLOTH,
    RAMP_WOOD,
    RAMP_GOLD,
    RAMP_GHOST,
    RAMP_RARITY, // + RARITY_
    RAMP_SKIN = RAMP_RARITY + 5, // Hat sor, az anyagok ikonjai is ezt használják
    RAMP_FREE = RAMP_SKIN + 6, // Négy sor, a színeit az éppen látszó képernyő adja: ui_color()
};

#define UI_RAMP(ramp, shade) (8 + (ramp) * 4 + (shade)) // shade: 0-3, sötéttől világosig

enum
{
    UI_INK = 96,
    UI_CREAM,
    UI_TAN,
    UI_GOLD,
    UI_GREEN,
    UI_RED,
    UI_LIFE,
    UI_LIFE_DARK,
    UI_SMOKE,
    UI_SMOKE_DARK,
    UI_EMPTY,
    UI_GROUND,              // Talajonként két árnyalat, a GroundId sorrendjében
    UI_WHITE = UI_GROUND + 18,
    UI_FRIEND,
    UI_FREE = 248, // Nyolc további szabad szín a ui_color() számára
};

void ui_init(void);
void ui_flush(void);
void ui_color(int index, uint16_t color); // RGB15. Futás közben csak a szabad helyekre

uint8_t *ui_row(int y); // Közvetlen rajzoláshoz: a sort változottnak jelöli
uint8_t ui_sheet(int x, int y); // A lap egy képpontja

void ui_background(int sheet_y, int x, int y, int w, int h);
void ui_tile(int sheet_y, int tile_h, int y, int h); // Teljes szélességű, ismétlődő minta
void ui_sprite(int sheet_x, int sheet_y, int w, int h, int x, int y, int ramp);
void ui_sprite_double(int sheet_x, int sheet_y, int w, int h, int x, int y, int ramp);
void ui_skill(int skill_id, int x, int y); // 32x32-es képességikon
void ui_skill_small(int skill_id, int x, int y); // 22x22
void ui_fill(int x, int y, int w, int h, int color);
void ui_outline(int x, int y, int w, int h, int color);
void ui_darken(int x, int y, int w, int h);

// UTF-8 szöveg. A shadow színe UI_INK, ha kell árnyék. A szöveg szélességét adja vissza.
int ui_text(int x, int y, const char *text, int color, bool shadow);
void ui_text_clip(int x, int y, const char *text, int color, int left, int right); // Csak a left és right közti része
int ui_text_width(const char *text);
int ui_glyph(const char **text, int *width); // A következő betű sorszáma a lapon, a text a betű utánra lép
void ui_text_dots(const char *text, void (*dot)(int x, int y)); // A betűk képpontjai, máshová rajzoláshoz
// A szöveg betűi 1-esként egy saját rajzba, pitch széles sorokkal. A szélességét adja vissza.
int ui_text_mask(uint8_t *to, int pitch, int max_width, const char *text);
void ui_text_center(int x, int y, const char *text, int color, bool shadow);

// A content nevei ékezet nélküliek a beépített betűk miatt. Itt kapnak ékezetet.
const char *ui_name(const char *name);

#endif
