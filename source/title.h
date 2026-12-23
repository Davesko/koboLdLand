#ifndef TITLE_H
#define TITLE_H
#include "input.h"
int title_volume(void); // A zene hangereje, 0-3
int title_camera(void);
int title_update(const Input *in);
void title_draw(void);
#endif
