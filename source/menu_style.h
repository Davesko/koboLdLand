#ifndef MENU_STYLE_H
#define MENU_STYLE_H
#include "ui.h"
#include "net_party.h"
enum { NIGHT=236, INK, SLATE, EDGE, PAPER, MUTE, MINT, DEEP, GOLD, ROSE, BLUE, PLUM };
void menu_colors(void);
void panel_begin(const char *title,const char *step);
void wood(int y,int h); // Deszkafal a teljes szélességen
void card(int x,int y,int w,int h,int color);
void label(int x,int y,int color,const char *text);
const char *class_name(int id);
const char *weapon_name(int id);
#endif
