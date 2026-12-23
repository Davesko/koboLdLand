#include "dialog.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

const DialogLine dialog_lines[] = {
#define SCENE(id, who, first, last) { id, who, first, last, 0, NULL, NULL },
#define SCENE_IF(id, who, first, last, chapter, option) { id, who, first, last, 1 + (chapter) * 2 + (option), NULL, NULL },
#define SAY(speaker, text) { 0, NULL, 0, 0, 0, speaker, text },
#define STAGE(text) { 0, NULL, 0, 0, 0, NULL, text },
#include "dialogs.def"
#undef SCENE
#undef SCENE_IF
#undef SAY
#undef STAGE
};
const int dialog_line_count = sizeof(dialog_lines) / sizeof(dialog_lines[0]);

static uint64_t heard[DIALOG_WORDS]; // Jelenetenként egy bit
static int choices;
static bool harsh;

void dialog_choices(int choice, bool ending)
{
    choices = choice;
    harsh = ending;
}

static bool chosen(int code)
{
    int chapter = (code - 1) / 2, option = (code - 1) & 1;
    return !code || option == (chapter == 6 ? harsh : choices >> chapter & 1);
}

static bool matches(const DialogLine *line, const char *who, int stage)
{
    return line->scene && stage >= line->first && stage <= line->last && chosen(line->choice) && !strcmp(line->who, who);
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
    for (int turn = 0; turn < (again ? 2 : 1); turn++)
        for (int i = 0; i < dialog_line_count; i++)
        {
            if (!matches(&dialog_lines[i], who, stage))
                continue;
            int id = dialog_lines[i].scene;
            uint64_t bit = 1ull << (id & 63), *word = &heard[id >> 6];
            // A második körben már mindet hallottuk: elölről kezdi.
            if (turn)
                for (int k = i + 1; k < dialog_line_count; k++)
                    if (matches(&dialog_lines[k], who, stage))
                        heard[dialog_lines[k].scene >> 6] &= ~(1ull << (dialog_lines[k].scene & 63));
            if (*word & bit && !turn)
                continue;
            *word |= bit;
            return dialog_next(i);
        }
    return -1;
}

uint64_t dialog_memory(int word) { return heard[word]; }
void dialog_remember(int word, uint64_t memory) { heard[word] = memory; }

int dialog_next(int line)
{
    line++;
    return line < dialog_line_count && !dialog_lines[line].scene ? line : -1;
}
