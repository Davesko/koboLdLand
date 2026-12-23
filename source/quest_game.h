// A küldetések érintős kisjátékai az alsó képernyőn. Mindegyik a saját
// történetéhez tartozik, és másfajta mozdulatot kér. Ahol a megoldás kulcsa a
// felső képernyőn látszik, azt a quest_draw rajzolja ki a QuestClue alapján.
//
//  SCRUB  Kidörgölni a nyálkából a gatyát, mielőtt visszafolyik. Fent átlátszik.
//  ICE    Kikalapálni a szívet a jégből. Fent látszik, hol dereng.
//  BONES  Összerakni a csontvázat. Fent látszik, melyik színű csont hova való.
//  LOCK   Bőrönd számzára. A kód a felső képernyőn van.
//  PEEL   Lehúzni a bőrt egyenletes tempóban: gyorsan szakad, lassan leég.
//  PAINT  Sorompófestés a fenti minta szerint.
//  SNEAK  Kulcsot kicsenni egy alvótól. Ha fent kinyitja a szemét, ne mozdulj!
// A többit, a főszál tizenkét játékát a story_game.h írja le.

#ifndef QUEST_GAME_H
#define QUEST_GAME_H

#include "input.h"
#include "journal.h"

#define QG_RUNNING (-1)
#define QG_QUIT    (-2) // Abbahagyta, a tetem megmarad

#define GATE_W 10
#define GATE_H 5
#define ICE_W   12
#define ICE_H   7
#define LIMBS   4
#define STARS   9
#define LINKS   6

typedef struct
{
    uint8_t game;
    uint8_t code[3], round;            // LOCK: 0-5
    uint8_t want[GATE_H][GATE_W];    // PAINT: 1-3
    uint8_t have[GATE_H][GATE_W];
    uint8_t heart_x, heart_y;          // ICE: a 2x2-es szív bal felső mezője
    uint8_t at_x, at_y;                // SCRUB, ICE: hol a keresett holmi közepe, a tábla 256-odában
    uint8_t tag[LIMBS], placed;        // BONES: a két kar és a két láb színe, a helyére tett darabok bitjei
    uint8_t eye;                       // SNEAK: 0 csukva, 1 rebben, 2 nyitva
    // A főszál játékaié, lásd story_game.h.
    uint8_t list[12], length, step;    // A sorra kerülő képek, rúnapontok vagy ütések
    bool show;                         // FACE, CRACK: most mutat valamit
    int16_t now, goal;                 // Hangmagasság, dőlés, nyomás, a tű állása
    uint8_t star[STARS][2], link[LINKS][2], linked;
} QuestClue;

// hard: 0-3. loot: nem küldetés, hanem egy elit zsebei, másról szól a szöveg.
void quest_game_open(int game, uint32_t seed, int hard, bool loot);
void quest_game_close(void);
bool quest_game_shown(void);
const QuestClue *quest_game_clue(void);
// Képkockánként egyszer. QG_, vagy a végén a pontszám (0-100).
int quest_game_update(const Input *input);
void quest_game_draw(void); // A teljes alsó képernyő

#endif
