// A dungeonök alaprajzai: minden terem bejárható, a zárt kapuk tényleg zárnak, és van
// sorrend, amiben mindegyik kinyílik. Paraméterrel (rajz) ki is rajzolja őket.

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "delve_plan.h"
#include "fx.h"
#include "regions.h"

static bool reached[DELVE_SIZE][DELVE_SIZE];

static bool open_cell(int x, int z)
{
    PropId prop = world_prop(x, z);
    return prop != PROP_CAVE_WALL && !delve_shut(x, z);
}

static void flood(int hall)
{
    static int16_t queue[DELVE_SIZE * DELVE_SIZE];
    int from = 0, to = 0, x0 = hall * HALL_PITCH;
    memset(reached, 0, sizeof(reached));
    const Passage *door = &gates[HALL_GATE + 2 * hall];
    assert(open_cell(door->tx, door->tz));
    queue[to++] = (door->tz - HALL_TOP) * DELVE_SIZE + door->tx - x0;
    reached[door->tz - HALL_TOP][door->tx - x0] = true;
    while (from < to)
    {
        int at = queue[from++], x = at % DELVE_SIZE, z = at / DELVE_SIZE;
        assert(x && z && x < DELVE_SIZE - 1); // A széle mindig szikla
        for (int k = 0; k < 4; k++)
        {
            int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
            if (nz >= DELVE_SIZE || reached[nz][nx] || !open_cell(x0 + nx, HALL_TOP + nz))
                continue;
            reached[nz][nx] = true;
            queue[to++] = nz * DELVE_SIZE + nx;
        }
    }
}

static bool got(int hall, int room)
{
    int x, z;
    delve_center(hall, room, &x, &z);
    return reached[z - HALL_TOP][x - hall * HALL_PITCH];
}

static void picture(int hall)
{
    printf("%d. %s\n", hall, gates[HALL_GATE + 2 * hall].label);
    for (int z = 0; z < DELVE_SIZE; z += 2)
    {
        for (int x = 0; x < DELVE_SIZE; x++)
        {
            int wx = hall * HALL_PITCH + x, wz = HALL_TOP + z, cx, cz, r = delve_room_at(wx, wz);
            char c = world_prop(wx, wz) == PROP_CAVE_WALL ? '#' : world_prop(wx, wz) ? 'o' : r < 0 ? '.' : ' ';
            if (r >= 0)
                delve_center(hall, r, &cx, &cz);
            if (r >= 0 && cx == wx && cz / 2 == wz / 2)
                c = "EPGTM@S"[delve_room(hall, r)->kind];
            if (delve_shut(wx, wz) || delve_shut(wx, wz + 1))
                c = '=';
            putchar(c);
        }
        putchar('\n');
    }
}

int main(int count, char **args)
{
    (void)args;
    int failed = 0;
    world_init();
    for (int hall = 0; hall < HALL_COUNT; hall++)
    {
        int rooms = delve_room_count(hall), mains = 0, packs = 0, chests = 0, bad = 0;
        const Passage *door = &gates[HALL_GATE + 2 * hall];
        delve_open(hall, 0);
        if (count > 1)
            picture(hall);
        assert(rooms >= 7 && delve_minis(hall) >= 1 && delve_minis(hall) <= 2);
        assert(delve_room_at(door->tx, door->tz) == 0 && habitat(door->tx, door->tz) == FIRST_HALL + hall);
        assert(inner_gate(door->tx - 3, door->tz - 40) == HALL_GATE + 2 * hall);
        for (int i = 0; i < rooms; i++)
        {
            const DelveRoom *r = delve_room(hall, i), *o;
            int x, z, bx, bz;
            mains += r->kind == DELVE_MAIN;
            packs += delve_packs(r);
            chests += r->kind == DELVE_SECRET || (r->kind != DELVE_TRAP && r->extra & LOCKED);
            assert((i == 0 || r->from < rooms) && r->x >= 1 && r->z >= 1 && r->x + r->w < DELVE_SIZE && r->z + r->h < DELVE_SIZE);
            for (int k = 0; (o = delve_room(hall, k)); k++)
                if (k != i && r->x < o->x + o->w + 2 && o->x < r->x + r->w + 2 && r->z < o->z + o->h + 2 && o->z < r->z + r->h + 2)
                    printf("%d: a %d. és a %d. terem összeér\n", hall, i, k), bad++;
            // A folyosó csak a két végén mehet teremben.
            if (i)
            {
                int ax, az;
                delve_center(hall, r->from, &ax, &az);
                delve_bend(hall, i, &bx, &bz);
                delve_center(hall, i, &x, &z);
                for (int t = 0; t <= 200; t++)
                {
                    int px = t < 100 ? ax + (bx - ax) * t / 100 : bx + (x - bx) * (t - 100) / 100;
                    int pz = t < 100 ? az + (bz - az) * t / 100 : bz + (z - bz) * (t - 100) / 100, at = delve_room_at(px, pz);
                    if (at >= 0 && at != i && at != r->from)
                    {
                        printf("%d: a %d. terem folyosója a %d. termen megy át\n", hall, i, at), bad++;
                        break;
                    }
                }
            }
        }
        int fx, fz;
        assert(!delve_fairy(hall, &fx, &fz)); // Amíg a főboss él, nincs ott, de a helye szabad
        for (int k = 0; k < 9; k++)
            assert(!world_prop(fx + k % 3 - 1, fz + k / 3 - 1));
        for (int i = 0; i < rooms; i++)
        {
            const DelveRoom *r = delve_room(hall, i);
            if (r->key && r->key < DELVE_ALL) // A kapu felirata az előtte lévő teremről beszél
                assert(r->key == r->from && delve_room(hall, r->key)->kind == DELVE_GOAL);
            if (r->kind != DELVE_MAIN)
                continue;
            delve_know(0, 1 << i);
            assert(delve_fairy(hall, &fx, &fz) && delve_room_at(fx, fz) == i && !delve_fairy((hall + 1) % HALL_COUNT, &bad, &bad));
            bad = 0;
            int ox, oz;
            way_out(fx - 5, fz, &ox, &oz);
            assert(ox == fx && oz == fz);
            way_out(door->tx, door->tz, &ox, &oz);
            assert(oz > door->tz - 3);
            delve_know(0, 0);
        }
        assert(mains == 1 && packs >= 3 && chests >= 1);
        // Sorban nyílnak a kapuk, ahogy a kulcsos termek elérhetők.
        unsigned open = 0;
        for (int round = 0; round < rooms; round++)
        {
            delve_open(hall, open);
            flood(hall);
            unsigned next = open;
            for (int i = 1; i < rooms; i++)
            {
                const DelveRoom *r = delve_room(hall, i);
                bool here = got(hall, i);
                if (r->key && !(open >> i & 1) && here)
                    printf("%d: a %d. terem zárva is elérhető\n", hall, i), bad++;
                bool ok = r->key == DELVE_CRACK ? got(hall, r->from) : r->key == DELVE_ALL;
                for (int k = 0; r->key == DELVE_ALL && k < rooms; k++)
                    ok &= delve_room(hall, k)->kind != DELVE_MINI || got(hall, k);
                if (r->key && r->key < DELVE_ALL)
                    ok = got(hall, r->key);
                next |= (unsigned)ok << i;
            }
            if (next == open)
                break;
            open = next;
        }
        for (int i = 0; i < rooms; i++)
            if (!got(hall, i))
                printf("%d: a %d. terem nem érhető el\n", hall, i), bad++;
        // Minden láda mellé oda lehet állni.
        for (int i = 0; i < rooms; i++)
        {
            int x, z;
            const DelveRoom *r = delve_room(hall, i);
            delve_chest(hall, i, &x, &z);
            assert(reached[z - HALL_TOP][x - hall * HALL_PITCH] || (r->kind != DELVE_SECRET && (r->kind == DELVE_TRAP || !(r->extra & LOCKED))));
        }
        // A csapdákon van út: minden mező szabad valamikor, és nem egyszerre üt az egész.
        for (int i = 0; i < rooms; i++)
        {
            const DelveRoom *r = delve_room(hall, i);
            if (!delve_trap(r))
                continue;
            for (int clock = 0; clock < 512; clock += 16)
            {
                int hit = 0, all = 0;
                for (int z = 0; z < r->h; z++)
                    for (int x = 0; x < r->w; x++, all++)
                        hit += trap_hits(hall, i, clock, (hall * HALL_PITCH + r->x + x) * 16 + 8, (HALL_TOP + r->z + z) * 16 + 8);
                assert(hit * 5 < all * 3);
            }
        }
        failed += bad;
    }
    if (failed)
        return 1;
    puts("dungeonök: rendben");
    return 0;
}
