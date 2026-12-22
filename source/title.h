#ifndef TITLE_H
#define TITLE_H
#include "input.h"
void title_init(void);
void title_music(bool menu);
int title_camera(void);
int title_update(const Input *in);
void title_draw(void);
#endif
