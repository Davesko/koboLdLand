// Melyik tájon melyik zene szól, és ép-e a zenefájl.

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "boss.h"
#include "land.h"
#include "world.h"
#include "regions.h"
#include "songs.h"

// A rajz mezőjén szóló zene, a világbeli helyén.
static SongId drawn(int x, int z)
{
    land_from_plan(x, z, &x, &z);
    return song_at(x, z);
}

static void places(void)
{
    assert(drawn(72, 64) == SONG_VAROS);
    assert(drawn(20, 20) == SONG_ZOLDHON);
    assert(drawn(150, 45) == SONG_HAMUFOLD); // Üstváros: csak a fővárosnak van sajátja
    assert(drawn(260, 60) == SONG_FAGYPEREM);
    assert(drawn(50, 250) == SONG_EJERDO);
    assert(drawn(165, 230) == SONG_LANGTOROK);
    assert(drawn(260, 240) == SONG_FEKETEJEG);
    assert(drawn(50, 400) == SONG_ARANYERDO);
    assert(drawn(170, 400) == SONG_SIVATAG);
    assert(drawn(265, 450) == SONG_DZSUNGEL);
    assert(drawn(360, 60) == SONG_TULFUST);
    assert(drawn(360, 230) == SONG_HAMUTAL);
    assert(drawn(400, 400) == SONG_ALVILAG);
    assert(drawn(560, 80) == SONG_TENGERFENEK);
    assert(song_at(TAVERN_X, TAVERN_Z - 4) == SONG_KOCSMA);
    assert(song_at(DEEP_INN_X, DEEP_INN_Z - 4) == SONG_KOCSMA);
    assert(song_at(BAKERY_X, BAKERY_Z - 4) == SONG_VAROS); // Bolt: ami az utcán szól
    assert(song_at(ICE_SMITH_X, ICE_SMITH_Z - 4) == SONG_FAGYPEREM);
    assert(song_at(MINE_X, MINE_Z - 4) == SONG_CSARNOK);
    assert(song_at(5 * HALL_PITCH + 40, HALL_TOP + 40) == SONG_CSARNOK);

    // Minden ajtó mindkét oldalán van zene, a menüé és a csatáé sehol
    for (int i = 0; i < gate_count; i++)
    {
        SongId a = song_at(gates[i].x, gates[i].z), b = song_at(gates[i].tx, gates[i].tz);
        assert(a > SONG_TABORTUZ && a < SONG_COUNT && a != SONG_FOELLENSEG);
        assert(b > SONG_TABORTUZ && b < SONG_COUNT && b != SONG_FOELLENSEG);
    }
}

static void borders(void)
{
    // Két táj határán oda-vissza lépkedve nem ugrál a zene.
    int x, z, east = 0;
    land_from_plan(20, 124, &x, &z);
    SongId old = SONG_NONE, here = SONG_NONE;
    for (int row = z - 300; row < z + 300 && !east; row++)
        for (int a = x; a < x + 500 && !east; a++)
        {
            old = song_at(a, row);
            here = song_at(a + 1, row);
            if (old != here && old == song_at(a - 9, row) && here == song_at(a + 9, row) && here == song_at(a + 6, row + 4)
                && here == song_at(a + 6, row - 4))
            {
                x = a;
                z = row;
                east = 1;
            }
        }
    assert(east);
    SongId now = song_walk(SONG_NONE, x - 6, z);
    assert(now == old);
    for (int i = 0; i < 20; i++)
        assert((now = song_walk(now, x + (i & 1 ? 2 : -2), z)) == old);
    assert((now = song_walk(now, x + 6, z)) == here);
    assert(song_walk(now, x - 1, z) == here);
    assert(song_walk(now, TAVERN_X, TAVERN_Z - 4) == SONG_KOCSMA);
}

static void bosses(void)
{
    static HostPacket v;
    int x = BOSS_HOME_X / 16, z = BOSS_HOME_Y / 16;
    assert(!song_boss(&v, x, z));
    v.mobs[BOSS].hp = 100;
    v.boss.state = BOSS_SLEEP;
    assert(!song_boss(&v, x, z)); // Alszik
    v.boss.state = BOSS_CHASE;
    assert(song_boss(&v, x, z));
    assert(!song_boss(&v, x, z + 30)); // Aki messze van, annak marad a táj zenéje
    v.mobs[BOSS].hp = 0;
    v.mobs[0] = (ArenaMob){ .hp = 50, .x = 500, .y = 500, .kind = MOB_CLOSING, .state = MOB_ANGRY };
    assert(song_boss(&v, 31, 31));
    v.mobs[0].kind = 0;
    assert(!boss_kind(0) && !song_boss(&v, 31, 31));
}

static void files(void)
{
    FILE *f = fopen("audio/zene.xm", "rb");
    assert(f);
    unsigned char head[336];
    assert(fread(head, 1, sizeof(head), f) == sizeof(head) && !memcmp(head, "Extended Module: ", 17));
    fclose(f);
    int orders = head[64] | head[65] << 8, channels = head[68];
    assert(channels <= 10); // Hat csatorna a harci hangoké
    bool used[256] = { true }; // A 0. rész csend
    for (int i = 0; i < SONG_COUNT; i++)
        for (int night = 0; night < 2; night++)
        {
            int part = song_part(i, night);
            assert(part < orders && (part || night));
            assert(!part || !used[part]);
            used[part] = true;
        }
    assert(song_part(SONG_ZOLDHON, true) && !song_part(SONG_ALVILAG, true) && !song_part(SONG_NONE, false));
}

int main(void)
{
    world_init();
    places();
    borders();
    bosses();
    files();
    puts("A zenék rendben.");
    return 0;
}
