// A főszál érintős jelenetei. A keretet (idő, pont, vége) a quest_game adja.
//
//  PUZZLE   Kilenc szilánk egymásra húzva cserél helyet. Fent a kész emlék.
//  LAMP     A toll lámpás a sötétben. Amit fent látni, azon meg kell állni.
//  FACE     Fantomkép: az arc fent csak fel-felvillan, a darabokat fel kell húzni.
//  DRUM     Két dob. Akkor kell ütni, amikor a karika összeér.
//  TUNE     Négy húr feszítése, amíg fent a két hullám egybe nem esik.
//  PIPES    Koppintásra forduló csövek a kazántól a kéményig.
//  BALANCE  Tálcát egyensúlyozni a toll ellensúlyával. Fent látni, ki lök meg.
//  MIX      Recept szerint a bográcsba húzni, aztán körkörösen keverni.
//  CRACK    Széftárcsa körbe tekerve. Fent a fül jelzi, ha kattanna.
//  RUNE     Egy vonással végig a pontokon, ahogy fent a varjú lépked.
//  STARS    Csillagok összekötése a fenti csillagkép szerint.
//  SIGN     Aláírást hamisítani egyetlen vonással.

#ifndef STORY_GAME_H
#define STORY_GAME_H

#include "quest_game.h"
#include "rng.h"

enum { STORY_NOTHING, STORY_GOOD, STORY_BAD, STORY_WON, STORY_LOST };

extern const uint16_t story_colors[16];

void story_game_open(QuestClue *clue, Rng *rng, int hard); // A clue->game már ki van töltve
int story_game_update(const Input *input, bool press);     // STORY_
const char *story_game_hint(void);
void story_game_draw(int frame); // Csak a játéktér

#endif
