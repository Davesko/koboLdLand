// Az alsó, érintős képernyő: harci nézet térképpel és képességekkel, alul fülek.

#ifndef PANEL_H
#define PANEL_H

#include "hero.h"
#include "town.h"

void panel_drag(const Input *input); // A nagy térkép húzása, képkockánként

typedef enum
{
    PANEL_NONE,
    PANEL_CLASS,  // Másik kasztot kér
    PANEL_LOOK,   // Másik kinézetet kér
    PANEL_SKILL,  // index: 0-3
    PANEL_PASSAGE,
    PANEL_STUDY,  // index: a képességfa művelete (LEARN, EQUIP, RESPEC)
    PANEL_ACTION, // index: a gazdának szóló művelet (CLAIM + szál, UPGRADE...)
    PANEL_JOIN,   // index: ehhez a társhoz ugrik
    PANEL_HOME,
    PANEL_SAVE,   // Mentés most
} PanelAction;

void panel_init(void);
PanelAction panel_touch(Hero *hero, int x, int y, int *index);
// Az italgomb: röviden nyomva igaz, hosszan a készleteket nyitja.
int panel_good(void);
bool panel_quick(bool touching);
// A nyereg gombja ugyanígy: röviden fel vagy le, hosszan az állatok listája.
bool panel_pal(bool touching); // Igaz, ha a társat el kell rakni vagy elő kell venni
bool panel_mount(bool touching);
void panel_craft(int page); // A mesterség lapjára ugrik, PAGE_
bool panel_close(void); // Vissza a harci nézetre. Hamis, ha már ott volt.
// Térképes célzás: a választott nagy varázslat hatótávja, vagy 0. A legutóbb
// a térképen megérintett helyet x, y-ba írja, ha ebben a képkockában sült el.
int panel_aim(const Hero *hero, int *x, int *y);
void panel_world(void); // SELECT: a teljes világ térképe bárhol, még egyszer bezárja
void panel_guide(const Hero *hero, int local); // Képkockánként: az útkereső lépése
void panel_changed(void); // Más a felszerelés vagy a kaszt
void panel_signal(const char *text); // Harci jelzés, minden mást megelőz. NULL: nincs
void panel_notice(const char *text); // Rövid üzenet a szalagon
bool panel_free(const char *text); // Nem él rajta másik üzenet
void panel_locked(int x, int z, int need); // Üzenet: mennyi főküldetés hiányzik ide
bool panel_talk(const Npc *npc); // Megszólítja, vagy kinyitja a ládát
bool panel_chest(void);          // A láda van nyitva
bool panel_fighting(void);       // Harcban vagyok
void panel_battle(bool struck); // Képkockánként: az első ütésnél az alapképernyőre ugrik
bool panel_danger(void);         // Csarnok vagy közeli ellenfél: a harc gombjai nem nyitnak menüt
int panel_tracked(void);         // A követett küldetésszál, a mentésbe
void panel_track(int line);
void panel_draw(const Hero heroes[], int count, int local, int16_t camera_yaw);

#endif
