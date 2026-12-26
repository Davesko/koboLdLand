// A bossok beszólásai. A szövegük a DSi többletmemóriájában van (delve_text.twl.c).

#ifndef DELVE_TEXT_H
#define DELVE_TEXT_H

enum { BARK_START, BARK_HALF, BARK_LAST, BARK_DEATH, BARKS };

const char *delve_bark(int kind, int when); // Csak DSi módban szabad hívni. Vagy NULL

#endif
