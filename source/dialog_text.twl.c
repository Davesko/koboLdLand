// A párbeszédek szövege a DSi többletmemóriájában, mert a DS mód memóriájába nem fér be.
// Csak a dialog.c nyúlhat hozzá, és az is csak DSi módban.
#include "dialog.h"

#include <stddef.h>

#include "look.h"

const DialogLine dialog_lines[] = {
#define QUEST(id, ...) { id, false, 0, NULL, NULL },
#define DONE() { QUEST_BEFORE, true, 0, NULL, NULL },
#define SAY(speaker, text) { 0, false, 0, speaker, text },
#define KIN(breed, speaker, text) { 0, false, BREED_##breed + 1, speaker, text },
#define STAGE(text) { 0, false, 0, NULL, text },
#include "quests/all.def"
};
const int dialog_line_count = sizeof(dialog_lines) / sizeof(dialog_lines[0]);
