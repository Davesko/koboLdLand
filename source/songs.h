// Melyik helyen melyik zene szól. Csak szabályok, hang nélkül, így a saját gépen is tesztelhető.

#ifndef SONGS_H
#define SONGS_H

#include <stdbool.h>

#include "net_party.h"

// A nevük a tools/zenek.py-ból való: SONG_VAROS ott song("varos", ...).
#define SONG_LIST(SONG) \
    SONG(TABORTUZ) SONG(VAROS) SONG(KOCSMA) SONG(CSARNOK) SONG(FOELLENSEG) \
    SONG(ZOLDHON) SONG(HAMUFOLD) SONG(FAGYPEREM) SONG(EJERDO) SONG(LANGTOROK) SONG(FEKETEJEG) \
    SONG(ARANYERDO) SONG(SIVATAG) SONG(DZSUNGEL) SONG(TULFUST) SONG(HAMUTAL) SONG(ALVILAG) \
    SONG(TENGERFENEK)
#define SONG(name) SONG_##name,
typedef enum { SONG_LIST(SONG) SONG_COUNT, SONG_NONE = SONG_COUNT } SongId;
#undef SONG


SongId song_at(int x, int z); // Mezőben
// Határon járkálva a régi zene marad, amíg pár mezőre el nem hagyod a tájat.
SongId song_walk(SongId now, int x, int z);
bool song_boss(const HostPacket *view, int x, int z); // Épp főellenséggel harcolnak itt
// Hányadik résznél kezdődik a modulban. Az éjszakai 0, ha a zenének nincs olyan változata.
int song_part(SongId song, bool night);

#endif
