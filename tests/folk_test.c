// A lakók foglalkozása és hangja. Futtatás: make test
// A hangokat meg is lehet hallgatni: ./build/folk_test mappa  ->  WAV fájlok.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <nds.h>
#undef sinLerp
#undef cosLerp
static int sinLerp(int a) { return (int)lround(sin(a * 2 * M_PI / 32768) * 4096); }
static int cosLerp(int a) { return (int)lround(cos(a * 2 * M_PI / 32768) * 4096); }
enum { SoundFormat_8Bit };
static int played, killed;
static int soundPlaySample(const void *d, int f, uint32_t size, uint16_t hz, uint8_t v, uint8_t p, bool l, uint16_t at)
{
    (void)d; (void)f; (void)size; (void)hz; (void)v; (void)p; (void)l; (void)at;
    return ++played;
}
static void soundKill(int id) { (void)id; killed++; }
#define DC_FlushRange(at, size) ((void)(at), (void)(size))
#define VOICE_ON 1
#include "../source/voice.c"

static int failures;
#define CHECK(ok, what) do { if (!(ok)) { failures++; printf("HIBA %d: %s (%s)\n", __LINE__, #ok, what); } } while (0)

static void put(FILE *f, uint32_t value, int size) { while (size--) { fputc(value & 255, f); value >>= 8; } }

static void wav(const char *folder, int i, const char *name)
{
    char path[300];
    snprintf(path, sizeof(path), "%s/%02d_%s.wav", folder, i, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fputs("RIFF", f); put(f, 36 + total, 4); fputs("WAVEfmt ", f); put(f, 16, 4); put(f, 1, 2); put(f, 1, 2);
    put(f, RATE, 4); put(f, RATE, 4); put(f, 1, 2); put(f, 8, 2); fputs("data", f); put(f, total, 4);
    for (int k = 0; k < total; k++) fputc(samples[k] + 128, f);
    fclose(f);
}

// Mennyire üt el két hang. 1 körül már hallani a különbséget.
static double apart(const Voice *a, const Voice *b)
{
    double pitch = fabs(log((double)a->pitch / b->pitch)) / 0.06;
    return pitch + abs(a->tract - b->tract) / 8.0 + abs(a->pace - b->pace) / 15.0
           + abs(a->rasp - b->rasp) / 8.0 + abs(a->shake - b->shake) / 8.0 + 2 * (a->tongue != b->tongue);
}

int main(int argc, char **argv)
{
    double closest = 99;
    for (int i = 0; i < folk_count; i++)
    {
        const Folk *f = &folk_list[i];
        CHECK(f->voice.pitch >= 60 && f->voice.pitch <= 440 && f->voice.tract >= 80 && f->voice.tract <= 135, f->name);
        CHECK(f->voice.pace >= 70 && f->voice.pace <= 140 && f->voice.rasp < 32 && f->voice.shake < 32, f->name);
        for (int k = 0; k < i; k++)
        {
            CHECK(strcmp(f->name, folk_list[k].name), "kétszer szerepel");
            double d = apart(&f->voice, &folk_list[k].voice);
            if (d < closest) closest = d;
            if (d < 1) { failures++; printf("HIBA: %s és %s hangja túl hasonló (%.2f)\n", f->name, folk_list[k].name, d); }
        }
    }
    int lowest = 999, highest = 0, clipped = 0;
    static const char *const texts[] = { "Felébredtél, baszd meg. Kilenc napja", "Van tüzed? Nincs. Senkinek sincs.",
        "Állj egyenesen, méretet veszek.", "Csepp. Csepp. Hallod?", "NE KIABÁLJ, NEM VAGYOK SÜKET!", "Na, mi van veled, cimbora?" };
    for (int i = 0; i < folk_count; i++)
    {
        const Folk *npc = &folk_list[i];
        const char *text = texts[i % 6];
        memset(samples, 0, sizeof(samples));
        prepare(npc->name, text);
        CHECK(total > MS(200) && total <= LONGEST, npc->name);
        while (mouth.at < total && mouth.phone < phone_count) render(STEP);
        CHECK(mouth.at == total, npc->name);
        double power = 0;
        int peak = 0;
        for (int k = 0; k < total; k++)
        {
            power += samples[k] * samples[k];
            if (abs(samples[k]) > peak) peak = abs(samples[k]);
            clipped += abs(samples[k]) == 127;
        }
        int loud = (int)sqrt(power / total);
        if (loud < lowest) lowest = loud;
        if (loud > highest) highest = loud;
        CHECK(loud >= 12 && loud <= 60 && peak >= 45, npc->name);
        if (loud < 12 || loud > 60 || peak < 45) printf("   hangerő %d, csúcs %d\n", loud, peak);
        CHECK(abs(samples[total - 1]) < 12, "a vége kattan");
        if (argc > 1) wav(argv[1], i, npc->name);
    }
    CHECK(clipped < 400, "recseg");
    // A halandzsa: minden nyelv más, ugyanaz a mondat mindig ugyanúgy szól, és kérdezni is tud.
    char first[200], again[200];
    int spoken[TONGUES] = { 0 };
    for (int i = 0; i < folk_count; i++)
    {
        voice = folk_list[i].voice;
        spoken[voice.tongue]++;
        babble(folk_list[i].name, texts[1], first, sizeof(first));
        babble(folk_list[i].name, texts[1], again, sizeof(again));
        CHECK(!strcmp(first, again) && strchr(first, '?') && strcmp(first, texts[1]), folk_list[i].name);
    }
    for (int t = 0; t < TONGUES; t++) CHECK(spoken[t] >= 5, "minden nyelvnek van beszélője");
    voice_say("Bögre Mama", "Kaja nincs.");
    voice_say("Kampó", "Gá.");
    CHECK(played == 2 && killed == 1, "az új hang elhallgattatja az előzőt");
    for (int f = 0; f < 200; f++) voice_update();
    voice_say("Ismeretlen", "Hát te?");
    CHECK(played == 3 && killed == 1, "a már csöndes csatornához nem nyúl");
    voice_say("Te", "");
    CHECK(played == 3, "üres szövegre nem szól");
    if (!failures) printf("A lakók hangja rendben (%d hang, a két legközelebbi %.1f, hangerő %d-%d, %d levágott minta).\n",
                          folk_count, closest, lowest, highest, clipped);
    return failures != 0;
}
