#include "dialog.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

const DialogLine dialog_lines[] = {
#define SCENE(id, who, first, last) { id, who, first, last, NULL, NULL },
#define SAY(speaker, text) { 0, NULL, 0, 0, speaker, text },
#define STAGE(text) { 0, NULL, 0, 0, NULL, text },
#include "dialogs.def"
#undef SCENE
#undef SAY
#undef STAGE
};
const int dialog_line_count = sizeof(dialog_lines) / sizeof(dialog_lines[0]);

static uint64_t heard; // Jelenetenként egy bit

static bool matches(const DialogLine *line, const char *who, int stage)
{
    return line->scene && stage >= line->first && stage <= line->last && !strcmp(line->who, who);
}

bool dialog_present(const char *who, int stage)
{
    for (int i = 0; i < dialog_line_count; i++)
        if (matches(&dialog_lines[i], who, stage))
            return true;
    return false;
}

int dialog_start(const char *who, int stage, bool again)
{
    uint64_t all = 0;
    for (int i = 0; i < dialog_line_count; i++)
    {
        if (!matches(&dialog_lines[i], who, stage))
            continue;
        uint64_t bit = 1ull << dialog_lines[i].scene;
        all |= bit;
        if (heard & bit)
            continue;
        heard |= bit;
        return dialog_next(i);
    }
    if (!again || !all)
        return -1;
    heard &= ~all;
    return dialog_start(who, stage, false);
}

uint64_t dialog_memory(void) { return heard; }
void dialog_remember(uint64_t memory) { heard = memory; }

int dialog_next(int line)
{
    line++;
    return line < dialog_line_count && !dialog_lines[line].scene ? line : -1;
}
