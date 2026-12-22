#ifndef PANEL_H
#define PANEL_H
#include "net_party.h"
enum { NIGHT=1, INK, SLATE, EDGE, PAPER, MUTE, MINT, DEEP, GOLD, ROSE, BLUE, PLUM, LEAF, TRAIL, SEA };
void panel_init(void);
void panel_begin(const char *title,const char *step);
void panel_end(void);
void card(int x,int y,int w,int h,int color);
void label(int x,int y,int color,const char *text);
void icon(int x,int y,int color,int kind);
void panel_draw(int local,int page);
const char *class_name(int id);
const char *weapon_name(int id);
#endif
