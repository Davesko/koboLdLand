// Zenehallgató a saját gépen: a játék moduljaiból WAV-ot készít, úgy keverve, ahogy a DS
// teszi (nincs simítás, 7 bites hangerő, IMA-ADPCM minták, durva hangmagasság-lépcső).
//
// cc -O2 -o build/xm tools/xm_render.c -lm
// build/xm audio/varos.xm ki.wav [kezdő rész] [másodperc]

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OUT 32768

typedef struct { int length, loop, volume, fine, relative; int16_t *data; } Sample;
typedef struct { uint8_t map[96]; int points, x[12], y[12], sustain, fade, count; Sample samples[16]; } Instrument;
typedef struct
{
    const Sample *s;
    const Instrument *in;
    double at, step;
    int volume, pan, env, fade, on, level;
} Voice;

static uint8_t *file;
static int u16(int at) { return file[at] | file[at + 1] << 8; }
static int u32(int at) { return u16(at) | u16(at + 2) << 16; }

// Oda-vissza tömörítés, hogy a DS-en hallható zaja is benne legyen
static void adpcm(int16_t *d, int n)
{
    static const int8_t move[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    int steps[89], value = d[0], index = 0;
    double s = 7;
    for (int i = 0; i < 89; i++, s *= 1.1)
        steps[i] = s;
    for (int i = 1; i < n; i++)
    {
        int diff = d[i] - value, sign = diff < 0, code = 0, step = steps[index], add = step >> 3;
        diff = abs(diff);
        for (int bit = 4, part = step; bit; bit >>= 1, part >>= 1)
            if (diff >= part)
                code |= bit, diff -= part, add += part;
        value += sign ? -add : add;
        value = value > 32767 ? 32767 : value < -32767 ? -32767 : value;
        index += move[code];
        index = index < 0 ? 0 : index > 88 ? 88 : index;
        d[i] = value;
    }
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return fprintf(stderr, "xm modul.xm ki.wav [kezdo resz] [masodperc]\n"), 1;
    FILE *f = fopen(argv[1], "rb");
    if (!f)
        return perror(argv[1]), 1;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    file = calloc(1, size + 4);
    if (fread(file, 1, size, f) != (size_t)size || memcmp(file, "Extended Module: ", 17))
        return fprintf(stderr, "Ez nem XM.\n"), 1;
    fclose(f);

    int orders = u16(64), channels = u16(68), patterns = u16(70), instruments = u16(72);
    int speed = u16(76), bpm = u16(78), at = 60 + u32(60), where[256], rows[256];
    for (int p = 0; p < patterns; p++)
    {
        rows[p] = u16(at + 5);
        where[p] = at + 9;
        at += 9 + u16(at + 7);
    }
    static Instrument ins[64];
    for (int i = 1; i <= instruments; i++)
    {
        Instrument *in = &ins[i];
        in->count = u16(at + 27);
        memcpy(in->map, file + at + 33, 96);
        for (int k = 0; k < 12; k++)
            in->x[k] = u16(at + 129 + 4 * k), in->y[k] = u16(at + 131 + 4 * k);
        in->points = file[at + 233] & 1 ? file[at + 225] : 0;
        in->sustain = file[at + 227];
        in->fade = u16(at + 239) / 32;
        at += u32(at);
        int data = at + 40 * in->count;
        for (int k = 0; k < in->count; k++, at += 40)
        {
            Sample *s = &in->samples[k];
            s->length = u32(at) / 2;
            s->loop = u32(at + 8) / 2;
            s->volume = file[at + 12];
            s->fine = (int8_t)file[at + 13];
            s->relative = (int8_t)file[at + 16];
            s->data = malloc(s->length * 2 + 2);
            int16_t last = 0;
            for (int n = 0; n < s->length; n++, data += 2)
                s->data[n] = last += u16(data);
            adpcm(s->data, s->length);
        }
        at = data;
    }
    if (at != size)
        return fprintf(stderr, "%s: %ld bajt helyett %d\n", argv[1], size, at), 1;

    int order = argc > 3 ? atoi(argv[3]) : 0;
    long limit = (argc > 4 ? atol(argv[4]) : 0) * OUT, total = 0;
    static uint8_t seen[256];
    static Voice v[32];
    for (int c = 0; c < 32; c++)
        v[c].pan = 128;
    f = fopen(argv[2], "wb");
    static uint8_t head[44];
    fwrite(head, 1, 44, f);
    double square = 0, peak = 0, loudest = 0, window = 0;
    long clipped = 0, busy = 0, ticks = 0;
    int most = 0;
    while (order < orders && (limit ? total < limit : !seen[order]))
    {
        seen[order] = 1;
        int p = file[80 + order], data = where[p], jump = order + 1;
        for (int row = 0; row < rows[p]; row++)
        {
            for (int c = 0; c < channels; c++)
            {
                int mask = file[data] & 0x80 ? file[data++] : 31, cell[5] = { 0 };
                for (int k = 0; k < 5; k++)
                    if (mask >> k & 1)
                        cell[k] = file[data++];
                Voice *o = &v[c];
                if (cell[0] == 97)
                {
                    o->on = 0;
                    if (o->in && !o->in->points)
                        o->fade = 0;
                }
                else if (cell[0])
                {
                    o->in = &ins[cell[1]];
                    o->s = &o->in->samples[o->in->map[cell[0] - 1]];
                    double hz = 8363 * pow(2, (cell[0] - 49 + o->s->relative + o->s->fine / 128.0) / 12);
                    o->step = 16756991.0 / (int)(524288 / (int)(hz / 32)) / OUT;
                    o->at = o->env = 0;
                    o->fade = 1024;
                    o->on = 1;
                    o->volume = o->s->volume;
                }
                if (cell[2] >= 0x10 && cell[2] <= 0x50)
                    o->volume = cell[2] - 0x10;
                if (cell[3] == 8)
                    o->pan = cell[4];
                if (cell[3] == 0x0F)
                    *(cell[4] < 32 ? &speed : &bpm) = cell[4];
                if (cell[3] == 0x0B)
                    jump = cell[4];
            }
            for (int tick = 0; tick < speed; tick++)
            {
                int playing = 0;
                for (int c = 0; c < channels; c++)
                {
                    Voice *o = &v[c];
                    if (!o->s)
                        continue;
                    double env = 1;
                    const Instrument *in = o->in;
                    if (in->points)
                    {
                        int k = 0;
                        while (k < in->points - 1 && o->env >= in->x[k + 1])
                            k++;
                        env = in->y[k];
                        if (k < in->points - 1)
                            env += (in->y[k + 1] - in->y[k]) * (double)(o->env - in->x[k]) / (in->x[k + 1] - in->x[k]);
                        env /= 64;
                        if (!o->on || o->env < in->x[in->sustain])
                            o->env++;
                    }
                    if (!o->on && (o->fade -= in->fade) < 0)
                        o->fade = 0;
                    int level = o->volume * 1024 * env * o->fade / 1024;
                    int shift = level < 4096 ? 0 : level < 16384 ? 2 : level < 32768 ? 3 : 4;
                    static const int divider[] = { 16, 0, 4, 2, 1 };
                    o->level = ((level >> (5 + shift)) << 7) / divider[shift]; // 16384: teljes
                    if (level == 0 && !o->on)
                        o->s = NULL;
                    playing += o->s != NULL;
                }
                busy += playing;
                ticks++;
                most = playing > most ? playing : most;
                for (int n = OUT * 5 / (bpm * 2); n--; total++)
                {
                    double mix[2] = { 0, 0 };
                    for (int c = 0; c < channels; c++)
                    {
                        Voice *o = &v[c];
                        if (!o->s)
                            continue;
                        double x = o->s->data[(int)o->at] * (o->level / 16384.0);
                        mix[0] += x * (128 - o->pan / 2) / 128;
                        mix[1] += x * (o->pan / 2) / 128;
                        o->at += o->step;
                        if (o->at >= o->s->length)
                        {
                            if (o->s->loop)
                                o->at -= o->s->loop;
                            else
                                o->s = NULL;
                        }
                    }
                    int16_t out[2];
                    for (int side = 0; side < 2; side++)
                    {
                        double x = mix[side], a = fabs(x);
                        peak = a > peak ? a : peak;
                        square += x * x;
                        window += (x * x - window) / 26000;
                        loudest = window > loudest ? window : loudest;
                        if (a > 32767)
                            clipped++, x = x > 0 ? 32767 : -32767;
                        out[side] = x;
                    }
                    fwrite(out, 2, 2, f);
                }
            }
        }
        order = jump;
    }
    int bytes = total * 4;
    uint32_t words[] = { 0x46464952, bytes + 36, 0x45564157, 0x20746d66, 16, 0x20001, OUT, OUT * 4, 0x100004, 0x61746164, bytes };
    rewind(f);
    fwrite(words, 1, 44, f);
    fclose(f);
    printf("%-24s %4ld mp  atlag %5.1f dB  leghangosabb %5.1f dB  csucs %3.0f%%  vagott %ld  szolam %.1f/%d\n", argv[1],
           total / OUT, 10 * log10(square / (2 * total)) - 90.3, 10 * log10(loudest) - 90.3, peak / 327.67, clipped,
           (double)busy / ticks, most);
    return clipped > 0;
}
