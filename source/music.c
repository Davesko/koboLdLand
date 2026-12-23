#include "music.h"

#include <maxmod9.h>
#include <nds.h>

#include "soundbank.h"
#include "soundbank_bin.h"

#define FULL      64 // Ennyi lépés egy teljes átúszás
#define DRUM_FADE 4  // A csatazene gyorsabban jön
// Az első hat hangcsatorna az sfx modulé, a zenének tíz marad.
#define SFX_CHANNELS 0x003F

static const uint8_t modules[SONG_COUNT] = {
#define SONG(name) [SONG_##name] = MOD_##name,
    SONG_LIST(SONG)
#undef SONG
};

static SongId playing = SONG_NONE;
static bool dark; // Az éjszakai változat szól
static bool ready;
static int fade, sent;

void music_init(void)
{
    if (!mmInitDefaultMem((mm_addr)soundbank_bin))
        return;
    mmLockChannels(SFX_CHANNELS);
    // A modulok úgyis végig a memóriában vannak, a betöltés csak a címüket jegyzi fel.
    ready = true;
    for (int i = 0; i < SONG_COUNT; i++)
        ready = ready && mmLoad(modules[i]) == 0;
}

static void stop(void)
{
    if (playing == SONG_NONE)
        return;
    mmStop();
    playing = SONG_NONE;
}

static void start(SongId song, bool night)
{
    stop();
    if (song == SONG_NONE)
        return;
    playing = song;
    dark = night;
    fade = song == SONG_FOELLENSEG ? FULL : 0;
    sent = -1;
    mmSetModuleVolume(0);
    mmStart(modules[song], MM_PLAY_LOOP);
    if (night)
        mmSetPositionEx(song_night(song), 0);
}

void music_update(SongId song, bool night, int volume)
{
    static const uint16_t levels[] = { 0, 300, 560, 900 };
    if (!volume || !ready)
        song = SONG_NONE;
    night = night && song_night(song);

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
