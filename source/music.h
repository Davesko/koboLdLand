// Háttérzene. A táj, a napszak és a főellenség szerint vált, átúszással.
// Minden zene az audio/zene.xm-ben van, a tools/make_music.py írja.

#ifndef MUSIC_H
#define MUSIC_H

#include "songs.h"

void music_init(void); // Az sfx_init előtt
void music_update(SongId song, bool night, int volume); // Képkockánként. volume: 0-3

#endif
