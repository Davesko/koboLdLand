#include "music.h"

#include <maxmod9.h>
#include <nds.h>

#include "soundbank.h"
#include "soundbank_bin.h"

#define FULL      64 // Ennyi lépés egy teljes átúszás
#define DRUM_FADE 4  // A csatazene gyorsabban jön
// Az első hat hangcsatorna az sfx modulé, a zenének tíz marad.
#define SFX_CHANNELS 0x003F

static SongId playing = SONG_NONE;
static bool dark; // Az éjszakai változat szól
static bool ready;
static int fade, sent;

void music_init(void)
{
    if (!mmInitDefaultMem((mm_addr)soundbank_bin))
        return;
    mmLockChannels(SFX_CHANNELS);
    ready = mmLoad(MOD_ZENE) == 0;
}

static void start(SongId song, bool night)
{
    if (playing != SONG_NONE)
        mmStop();
    playing = song;
    dark = night;
    if (song == SONG_NONE)
        return;
    fade = song == SONG_FOELLENSEG ? FULL : 0;
    sent = -1;
    mmSetModuleVolume(0);
    mmStart(MOD_ZENE, MM_PLAY_LOOP);
    mmSetPositionEx(song_part(song, night), 0);
}

void music_update(SongId song, bool night, int volume)
{
    static const uint16_t levels[] = { 0, 300, 560, 900 };
    if (!volume || !ready)
        song = SONG_NONE;
    night = night && song_part(song, true);

    if (song == playing && night == dark)
        fade += fade < FULL;
    else if (playing != SONG_NONE && fade > 0)
        fade -= song == SONG_FOELLENSEG ? DRUM_FADE : 1;
    else
        start(song, night);

    if (playing == SONG_NONE)
        return;
    int level = levels[volume & 3] * (fade > 0 ? fade : 0) / FULL;
    if (level != sent)
        mmSetModuleVolume(sent = level);
}
