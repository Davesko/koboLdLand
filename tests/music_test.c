// Melyik tájon melyik zene szól, és épek-e a zenefájlok.

#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "boss.h"
#include "regions.h"
#include "songs.h"

static const char *names[] = {
#define SONG(name) #name,
    SONG_LIST(SONG)
#undef SONG
};

static void places(void)
{
    assert(song_at(72, 64) == SONG_VAROS);
    assert(song_at(20, 20) == SONG_ZOLDHON);
    assert(song_at(150, 45) == SONG_HAMUFOLD); // Üstváros: csak a fővárosnak van sajátja
    assert(song_at(260, 60) == SONG_FAGYPEREM);
    assert(song_at(50, 250) == SONG_EJERDO);
    assert(song_at(165, 230) == SONG_LANGTOROK);
    assert(song_at(260, 240) == SONG_FEKETEJEG);
    assert(song_at(50, 400) == SONG_ARANYERDO);
    assert(song_at(170, 400) == SONG_SIVATAG);
    assert(song_at(265, 450) == SONG_DZSUNGEL);
    assert(song_at(360, 60) == SONG_TULFUST);
    assert(song_at(360, 230) == SONG_HAMUTAL);
    assert(song_at(400, 400) == SONG_ALVILAG);
    assert(song_at(560, 80) == SONG_TENGERFENEK);
    assert(song_at(TAVERN_X, TAVERN_Z - 4) == SONG_KOCSMA);
    assert(song_at(DEEP_INN_X, DEEP_INN_Z - 4) == SONG_KOCSMA);
    assert(song_at(BAKERY_X, BAKERY_Z - 4) == SONG_VAROS); // Bolt: ami az utcán szól
    assert(song_at(ICE_SMITH_X, ICE_SMITH_Z - 4) == SONG_FAGYPEREM);
    assert(song_at(MINE_X, MINE_Z - 4) == SONG_CSARNOK);
    assert(song_at(inner_x(5), HALL_Z) == SONG_CSARNOK);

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
    // Az Éjerdő határán oda-vissza lépkedve nem ugrál a zene
    SongId now = song_walk(SONG_NONE, 20, SOUTH - 2);
    assert(now == SONG_ZOLDHON);
    for (int i = 0; i < 20; i++)
        assert((now = song_walk(now, 20, SOUTH + (i & 1 ? 2 : -2))) == SONG_ZOLDHON);
    assert((now = song_walk(now, 20, SOUTH + 6)) == SONG_EJERDO);
    assert(song_walk(now, 20, SOUTH - 2) == SONG_EJERDO);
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
    v.mobs[0] = (ArenaMob){ .hp = 50, .x = 500, .y = 500, .kind = MOB_CLOSING };
    assert(song_boss(&v, 31, 31));
    v.mobs[0].kind = 0;
    assert(!boss_kind(0) && !song_boss(&v, 31, 31));
}

static void files(void)
{
    for (int i = 0; i < SONG_COUNT; i++)
    {
        char path[64] = "audio/";
        int n = strlen(path);
        for (const char *c = names[i]; *c; c++)
            path[n++] = tolower(*c);
        strcpy(path + n, ".xm");
        FILE *f = fopen(path, "rb");
        if (!f)
            printf("Hiányzik: %s\n", path);
        assert(f);
        unsigned char head[336];
        assert(fread(head, 1, sizeof(head), f) == sizeof(head) && !memcmp(head, "Extended Module: ", 17));
        fclose(f);
        int orders = head[64] | head[65] << 8, channels = head[68];
        assert(channels <= 10); // Hat csatorna a harci hangoké
        assert(song_night(i) < orders);
    }
    assert(song_night(SONG_ZOLDHON) && !song_night(SONG_ALVILAG) && !song_night(SONG_NONE));
}

int main(void)
{
    places();
    borders();
    bosses();
    files();
    puts("A zenék rendben.");
    return 0;
}
