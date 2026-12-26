// Közös segítség a dungeonök teszteléséhez: party, v és in a teszt sajátja.
static int room_of(int hall, int kind)
{
    for (int i = 0; delve_room(hall, i); i++)
        if (delve_room(hall, i)->kind == kind)
            return i;
    return -1;
}

static void room_place(int hall, int room, int *x, int *y)
{
    delve_center(hall, room, x, y);
    *x *= 16;
    *y *= 16;
}

// Az odáig vezető út már ki van takarítva, a főboss terme nyitva.
static void clear_way(int hall)
{
    DelveRun *run = &party.delve.runs[hall];
    for (int i = 0; delve_room(hall, i); i++)
        if (delve_room(hall, i)->kind != DELVE_MAIN)
        {
            run->done |= 1 << i;
            run->dead[i] = 0xffff;
        }
    for (int m = 0; m < DELVE_SLOTS; m++)
        if (delve_mob(&party, m))
        {
            party_remove_mob(&party, m);
            party.camps.camp[m] = -1;
        }
    party_tick(&party, in); // Aki épp harcolt, annak vége
}
