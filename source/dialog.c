#include "dialog.h"

#include <stddef.h>

static int ear = -1;
void dialog_listen(int breed) { ear = breed; }

int dialog_next(int line)
{
    do
        line++;
    while (line < dialog_line_count && dialog_lines[line].kin && ear >= 0 && dialog_lines[line].kin != ear + 1);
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
