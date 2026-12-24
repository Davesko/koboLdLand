#include "dialog.h"

#include <stddef.h>

// A DONE() nem tudja, melyik küldetésé: a megelőző QUEST-é.
const DialogLine dialog_lines[] = {
#define QUEST(id, ...) { id, false, NULL, NULL },
#define DONE() { QUEST_BEFORE, true, NULL, NULL },
#define QUEST_BEFORE 0xffff
#define SAY(speaker, text) { 0, false, speaker, text },
#define STAGE(text) { 0, false, NULL, text },
#include "quests/all.def"
};
const int dialog_line_count = sizeof(dialog_lines) / sizeof(dialog_lines[0]);

int dialog_next(int line)
{
    line++;
    return line < dialog_line_count && !dialog_lines[line].quest ? line : -1;
}

int dialog_find(int quest, bool done)
{
    int now = 0;
    for (int i = 0; i < dialog_line_count; i++)
    {
        const DialogLine *l = &dialog_lines[i];
        if (!l->quest)
            continue;
        if (l->quest != QUEST_BEFORE)
            now = l->quest;
        if (now == quest && l->done == done)
            return dialog_next(i);
    }
    return -1;
}
