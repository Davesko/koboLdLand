// A térkép és a névtáblák közös jelei: minden fajta boltnak, mesternek és helynek
// saját 7x7-es képe van, és mindegyikről megvan egy mondatban, mire jó.

#ifndef MARKS_H
#define MARKS_H

#include <stdbool.h>

typedef enum { MARK_ASK, MARK_DONE, MARK_BAG, MARK_HAMMER, MARK_FOLK, MARK_DOOR, MARK_BOAT, MARK_PORTAL, MARK_CAVE,
               MARK_SKULL, MARK_MATE, MARK_STAR, MARK_GEM, MARK_LOCK, MARK_ALL,
               MARK_BIRD, MARK_FLAG, MARK_CROSS,
               MARK_STALL, MARK_SWORD, MARK_BOW, MARK_SHIRT, MARK_WAND, MARK_RING, MARK_CANDLE, MARK_MUG, MARK_PAW,
               MARK_CHEST, MARK_BRUSH, MARK_ORB, MARK_BED, MARK_HAT, MARK_ICONS } ChartIcon;
#define MARK_SIDE 7

int mark_row(int icon, int y);            // A jel egy sora, a 0. bit a bal szélső képpont
bool mark_ink(int icon, int x, int y);    // Van-e tinta a jel egy képpontján
int mark_trade(int trade);                // A TRADE_ jele
const char *mark_trade_text(int trade);   // Mit lehet nála, egy sorban
const char *mark_gate_text(int kind);     // A PASS_ átjáró

#endif
