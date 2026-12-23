// Melyik csarnok melyik főellenségé.
#include "content.h"
#include "hall.h"

// A régi szörnyazonosítók a mentések miatt nem tolódhatnak el.
int hall_boss(int index)
{
    return index<9 ? MOB_MOTHER+index : MOB_ECHO+index-9;
}

int hall_index(int kind)
{
    if(kind>=MOB_MOTHER && kind<=MOB_CLOSING) return kind-MOB_MOTHER;
    if(kind>=MOB_ECHO && kind<=MOB_PRISM) return 9+kind-MOB_ECHO;
    return -1;
}

int hall_level(int index) { return content_mob(hall_boss(index))->min_level; }
