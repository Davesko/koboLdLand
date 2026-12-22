// Az alsó, érintős képernyő: térkép, felszerelés és a négy képesség.

#ifndef PANEL_H
#define PANEL_H

#include "hero.h"

typedef enum
{
    PANEL_NONE,
    PANEL_CLASS,        // A kaszt nevére bökött
    PANEL_LOOK,         // A térképre bökött
    PANEL_SLOT,         // index: SLOT_
    PANEL_SKILL,        // index: 0-3
} PanelAction;

void panel_init(void);
PanelAction panel_touch(int x, int y, int *index);
void panel_changed(void); // Más a felszerelés vagy a kaszt
void panel_draw(const Hero heroes[], int count, int local);
// A kaszt n. képessége, vagy NULL.
const SkillDef *panel_skill(int class_id, int index);

#endif
