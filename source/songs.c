#include "songs.h"

#include <stdlib.h>
#include <string.h>

#include "net_party.h"
#include "regions.h"

#define BORDER 4      // Mező
#define BOSS_NEAR 288 // 18 mező, 16 egység egy mező

static SongId landscape(int x, int z)
{
    switch (mood(x, z))
    {
        case MOOD_FIRE:    return SONG_HAMUFOLD;
        case MOOD_ICE:     return SONG_FAGYPEREM;
        case MOOD_NIGHT:   return SONG_EJERDO;
        case MOOD_LAVA:    return SONG_LANGTOROK;
        case MOOD_BLACK:   return SONG_FEKETEJEG;
        case MOOD_SMOKE:   return SONG_TULFUST;
        case MOOD_ASHTRAY: return SONG_HAMUTAL;
        case MOOD_GOLD:    return SONG_ARANYERDO;
        case MOOD_DESERT:  return SONG_SIVATAG;
        case MOOD_JUNGLE:  return SONG_DZSUNGEL;
        case MOOD_DEEP:    return SONG_ALVILAG;
        case MOOD_ABYSS:   return SONG_TENGERFENEK;
        case MOOD_CAVE:    return SONG_CSARNOK;
        default:           return SONG_ZOLDHON;
    }
}

SongId song_at(int x, int z)
{
    // A boltokban és házakban az szól, ami az ajtajuk előtt.
    for (int door = 0; indoor(z) && mood(x, z) == MOOD_ROOM && door < 3; door++)
    {
        switch (room_index(x, z))
        {
            case ROOM_TAVERN: case ROOM_VELVET: case ROOM_CASINO: case ROOM_GOLDBUTT: case ROOM_BALLROOM: case ROOM_SHIPBAR:
            case ROOM_FIRE_INN: case ROOM_ICE_INN: case ROOM_GOLD_INN: case ROOM_SAND_INN: case ROOM_DEEP_INN:
                return SONG_KOCSMA;
        }
        const Passage *gate = &gates[inner_gate(x, z)];
        x = gate->x;
        z = gate->z;
    }
    const Settlement *town = settlement_at(x, z);
    if (town && !strcmp(town->name, "Alsókorty"))
        return SONG_VAROS;
    return landscape(x, z);
}

SongId song_walk(SongId now, int x, int z)
{
    SongId here = song_at(x, z);
    if (here == now || now == SONG_NONE || indoor(z))
        return here;
    for (int i = 0; i < 4; i++)
        if (song_at(x + (i == 0 ? BORDER : i == 1 ? -BORDER : 0), z + (i == 2 ? BORDER : i == 3 ? -BORDER : 0)) == now)
            return now;
    return here;
}

static bool close_to(int x, int z, int mob_x, int mob_z)
{
    return abs(x * 16 - mob_x) < BOSS_NEAR && abs(z * 16 - mob_z) < BOSS_NEAR;
}

bool song_boss(const HostPacket *view, int x, int z)
{
    if (view->mobs[BOSS].hp && boss_fighting(&view->boss) && close_to(x, z, BOSS_HOME_X, BOSS_HOME_Y))
        return true;
    for (int i = 0; i < BOSS; i++)
    {
        const ArenaMob *m = &view->mobs[i];
        if (m->hp && lord_kind(m->kind) && m->state & MOB_ANGRY && close_to(x, z, m->x, m->y))
            return true;
    }
    return false;
}

int song_part(SongId song, bool night)
{
    static const uint8_t parts[SONG_COUNT][2] = {
#define PARTS(name, day, night) [SONG_##name] = { day, night },
#include "music_parts.def"
#undef PARTS
    };
    return song < SONG_COUNT ? parts[song][night] : 0;
}
