#include "load.h"

#ifdef ARM9
#include <nds.h>
#else
#define REG_VCOUNT 0 // A gépi tesztekben nincs képsor
#endif

#define LINES 263 // Egy képkocka ennyi képsor ideje, kioltással együtt
#define FULL  240 // Efölött már fenyeget, hogy kicsúszik
#define CALM  205
#define SAFE  14  // Ennyi képsor maradjon a képváltás előtt

static int last, spent, ease;

void load_begin(void)
{
    last = REG_VCOUNT;
    spent = 0;
}

void load_mark(void)
{
    int now = REG_VCOUNT;
    spent += now >= last ? now - last : now - last + LINES;
    last = now;
}

void load_end(void)
{
    load_mark();
    // Gyorsan spórol, lassan enged vissza, hogy ne villogjanak a távoli tárgyak.
    static int calm;
    if (spent > FULL)
    {
        ease = ease < 27 ? ease + 4 : 31;
        calm = 0;
    }
    else if (spent >= CALM)
        calm = 0;
    else if (ease && ++calm >= 20)
    {
        ease--;
        calm = 0;
    }
}

bool load_late(void)
{
    load_mark();
    return spent > LINES;
}

bool load_room(int lines) { return load_late() && spent + lines < 2 * LINES - SAFE; }

int load_spent(void) { return spent; }

int load_line(void) { return REG_VCOUNT; }

int load_since(int line)
{
    int now = REG_VCOUNT;
    return now >= line ? now - line : now - line + LINES;
}

int load_ease(void)
{
    return ease;
}
