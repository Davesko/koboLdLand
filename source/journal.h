#ifndef JOURNAL_H
#define JOURNAL_H
#include <stdint.h>
#include <stdbool.h>
#define LINES 3
#define STAGES 7
typedef struct {
    uint8_t stage[LINES], count[LINES];
} Journal;
typedef struct {
    const char *title, *story, *goal;
    int mob, count, xp, x, z;
} Quest;
const Quest *journal_current(const Journal *j,int line);
void journal_update(Journal *j,int x,int z,int kill);
int journal_claim(Journal *j,int line);
#endif
