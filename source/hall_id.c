// Melyik csarnok melyik főellenségé.
#include "content.h"
#include "delve.h"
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

// Az első tizenkettő sorban a dungeonöké, a többi a 2. dungeontől a második kisboss.
#define MINIS (MOB_BIG_DRAGONET - MOB_COMPOST + 1)
static const uint8_t mini_blows[MINIS] = {
    BLOW_MARKS, BLOW_DONUT, BLOW_CROSS, BLOW_NEAR, BLOW_BELT, BLOW_HALF, BLOW_HALF, BLOW_CROSS, BLOW_MARKS, BLOW_CROSS,
    BLOW_BELT, BLOW_NEAR,
    BLOW_NEAR, BLOW_MARKS, BLOW_MARKS, BLOW_DONUT, BLOW_NEAR, BLOW_MARKS, BLOW_BELT, BLOW_HALF, BLOW_DONUT, BLOW_HALF,
};

int mini_count(int hall) { return hall < 2 ? 1 : 2; }
int mini_boss(int hall, int n) { return n && hall >= 2 ? MOB_BIG_YAK + hall - 2 : MOB_COMPOST + hall; }
bool mini_kind(int kind) { return kind >= MOB_COMPOST && kind <= MOB_BIG_DRAGONET; }
int mini_hall(int kind) { return !mini_kind(kind) ? -1 : kind >= MOB_BIG_YAK ? kind - MOB_BIG_YAK + 2 : kind - MOB_COMPOST; }
int mini_blow(int kind) { return mini_blows[kind - MOB_COMPOST]; }
bool lord_kind(int kind) { return hall_index(kind) >= 0 || mini_kind(kind); }
