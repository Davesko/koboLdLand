// A rulett posztója az alsó képernyőn: melyik képpont melyik tét helye. A számok
// közötti vonalra bökve kettes, a sarokra négyes, az alsó szélre hármas vagy hatos tét.

#ifndef CASINO_FELT_H
#define CASINO_FELT_H

enum { FELT_X = 21, FELT_Y = 22, FELT_W = 17, FELT_H = 18, FELT_DOZEN = 79, FELT_EVEN = 95, FELT_END = 111 };

int felt_at(int x, int y); // SPOT_, vagy -1
void felt_place(int spot, int *x, int *y); // A tét közepe
const char *felt_name(int spot);

#endif
