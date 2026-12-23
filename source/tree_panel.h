// A képességfa az alsó képernyőn: egyszerre egy ág, mellette a leírás.
// A fejlécet (Újraosztás, Mesterség gomb) a panel.c kezeli.

#ifndef TREE_PANEL_H
#define TREE_PANEL_H

#include "net_party.h"

// A gazdának szóló művelet (LEARN, EQUIP), vagy -1.
int tree_panel_touch(const NetReward *reward, int x, int y);
void tree_panel_draw(const NetReward *reward, bool sure); // sure: az Újraosztás megerősítésre vár
int tree_panel_points(const NetReward *reward); // Elkölthető pontok

#endif
