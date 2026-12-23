#include "voice.h"

#include <nds.h>
#include <string.h>

#include "folk.h"
#include "fx.h"

// A lakók egyelőre némák: a kiszámolt hang nem lett elég jó. 1: megszólalnak.
#ifndef VOICE_ON
#define VOICE_ON 0
#endif

#define RATE    11025
#define LONGEST (RATE * 2)
#define BLOCK   32   // Ennyi mintánként áll át a torok
#define STEP    768  // Képkockánként ennyi készül. A lejátszás 184-et fogyaszt.
#define PHONES  64
#define LOUD    112

#define MS(ms) ((ms) * RATE / 1000)

typedef enum { SILENT, VOWEL, HUM, STOP, HISS } Kind;

typedef struct
{
    uint16_t f1, f2; // Hz
    uint16_t length; // Minta
    uint8_t kind, amp;
} Phone;

static int8_t samples[LONGEST] __attribute__((aligned(32)));
static Phone phones[PHONES];
static int phone_count, total;
static bool asking; // Kérdés: a végén felmegy a hangja
static Voice voice;

static struct
{
    int at, phone, left, spoken;
    int32_t f1, f2, amp;
    uint32_t phase, step, seed;
    int32_t wave[3][2], gain[3], turn[3];
    int hiss, noise;
} mouth;

static int sound = -1, playing; // A csatorna, és hány képkockáig szól még

// --- Szövegből hangok ---------------------------------------------------------

// A következő betű kisbetűként. Az ékezetesek a Latin-1 kódjukat kapják, ő: 1, ű: 2.
static int letter(const char **text)
{
    const uint8_t *s = (const uint8_t *)*text;
    if (s[0] < 0x80 || !s[1])
    {
        *text += 1;
        return s[0] >= 'A' && s[0] <= 'Z' ? s[0] + 32 : s[0];
    }
    *text += 2;
    if (s[0] == 0xc3)
        return 0xc0 | (s[1] & 0x3f) | 0x20;
    return s[0] == 0xc5 ? ((s[1] | 1) == 0x91 ? 1 : 2) : ' ';
}

static Phone phone_of(int c)
{
    switch (c)
    {
        case 'a':  return (Phone){ 610, 1020, MS(78), VOWEL, 31 };
        case 0xe1: return (Phone){ 820, 1420, MS(118), VOWEL, 31 };
        case 'e':  return (Phone){ 590, 1800, MS(76), VOWEL, 30 };
        case 0xe9: return (Phone){ 410, 2220, MS(112), VOWEL, 29 };
        case 'i': case 'y': return (Phone){ 300, 2280, MS(68), VOWEL, 27 };
        case 0xed: return (Phone){ 285, 2380, MS(108), VOWEL, 27 };
        case 'o':  return (Phone){ 470, 860, MS(76), VOWEL, 30 };
        case 0xf3: return (Phone){ 430, 780, MS(112), VOWEL, 30 };
        case 0xf6: return (Phone){ 450, 1520, MS(74), VOWEL, 29 };
        case 1:    return (Phone){ 410, 1580, MS(112), VOWEL, 29 };
        case 'u':  return (Phone){ 330, 760, MS(72), VOWEL, 28 };
        case 0xfa: return (Phone){ 305, 700, MS(110), VOWEL, 28 };
        case 0xfc: return (Phone){ 315, 1780, MS(72), VOWEL, 27 };
        case 2:    return (Phone){ 290, 1860, MS(110), VOWEL, 27 };
        case 'm': case 'n': return (Phone){ 260, 1150, MS(52), HUM, 15 };
        case 'l': case 'r': case 'j': case 'v': return (Phone){ 340, 1350, MS(44), HUM, 18 };
        case 'b': case 'd': case 'g': return (Phone){ 280, 1200, MS(38), HUM, 6 };
        case 'p': case 't': case 'k': case 'q': return (Phone){ 400, 1400, MS(48), STOP, 13 };
        case 's': case 'z': case 'c': case 'x': return (Phone){ 400, 1600, MS(58), HISS, 10 };
        case 'f': case 'h': return (Phone){ 450, 1500, MS(46), HISS, 5 };
        case '.': case '!': case '?': case ':': case ',': return (Phone){ 500, 1400, MS(110), SILENT, 0 };
        case ' ': return (Phone){ 500, 1400, MS(16), SILENT, 0 };
        default:  return (Phone){ .kind = SILENT };
    }
}

static bool pair(int a, int b) // A második betű nem külön hang
{
    return (b == 'z' && a == 's') || (b == 's' && (a == 'z' || a == 'c'))
           || (b == 'y' && (a == 'g' || a == 'n' || a == 't' || a == 'l')) || a == b;
}

// --- Halandzsa ------------------------------------------------------------------

// Nyelvenként a szótagok, és hogy szótagról szótagra hova ugrik a hang, százalékban.
#define SYLLABLES 12
static const struct { const char *parts[SYLLABLES]; int8_t tune[8]; uint8_t vowel; } tongues[TONGUES] = {
    [TONGUE_MAN]     = { { "bo", "dum", "gor", "ba", "rog", "mó", "dar", "hum", "go", "bár", "lom", "dú" }, { 6, -2, 3, -6, 0, -9, 4, -4 }, 104 },
    [TONGUE_WOMAN]   = { { "la", "mi", "lé", "na", "si", "lí", "né", "va", "je", "mí", "ló", "ri" }, { 0, 14, 5, 20, -4, 9, 16, -8 }, 116 },
    [TONGUE_KOBOLD]  = { { "jip", "krek", "nyi", "tek", "ki", "csik", "pá", "rik", "je", "kip", "tyi", "rek" }, { 0, 24, -8, 30, 12, -14, 26, 4 }, 84 },
    [TONGUE_ELDER]   = { { "öm", "hö", "mó", "na", "höm", "ej", "mam", "ő", "hum", "jaj", "no", "mö" }, { 4, -6, 0, -10, 7, -12, -3, -8 }, 132 },
    [TONGUE_NOBLE]   = { { "trü", "lá", "fű", "ző", "ré", "pű", "né", "dö", "lű", "vő", "zé", "mű" }, { 18, 6, -4, 22, 10, -8, 15, 0 }, 122 },
    [TONGUE_BRUTE]   = { { "ug", "gra", "bu", "urg", "dok", "gru", "ak", "mog", "hu", "brá", "ga", "ruk" }, { 0, -8, 5, -12, 2, -6, -14, 8 }, 112 },
    [TONGUE_WHISPER] = { { "szi", "fe", "hisz", "su", "fü", "se", "csi", "hó", "szé", "if", "ha", "szu" }, { 0, 3, -3, 5, -5, 2, -2, 4 }, 108 },
};

// A szöveg minden magánhangzójára egy szótag, az írásjelek a helyükön maradnak. Mindenki
// a nyelve szótagjainak csak a felét használja, így két azonos nyelvű is mást mond.
static void babble(const char *who, const char *text, char *out, int size)
{
    uint32_t own = 2166136261u, seed;
    while (*who)
        own = (own ^ (uint8_t)*who++) * 16777619u;
    seed = own;
    int used = 0, last = -1;
    bool vowel_before = false;
    while (*text && used < size - 6)
    {
        int c = letter(&text);
        seed = (seed ^ c) * 16777619u;
        bool vowel = phone_of(c).kind == VOWEL;
        if (vowel && !vowel_before)
        {
            int k = (own + (seed >> 9) % (SYLLABLES / 2)) % SYLLABLES;
            if (k == last) // Dadogás ne legyen belőle
                k = (k + 1) % SYLLABLES;
            last = k;
            for (const char *s = tongues[voice.tongue].parts[k]; *s; s++)
                out[used++] = *s;
        }
        else if (c == ' ' || c == '.' || c == ',' || c == '!' || c == '?' || c == ':')
            out[used++] = c;
        vowel_before = vowel;
    }
    out[used] = 0;
}

static void plan(const char *who, const char *text)
{
    static char spoken[PHONES * 3];
    voice = folk_voice(who);
    if (!voice.cry)
        babble(who, text, spoken, sizeof(spoken));
    text = voice.cry ? voice.cry : spoken;
    phone_count = total = 0;
    asking = false;
    int last = 0;
    while (*text && phone_count < PHONES)
    {
        int c = letter(&text);
        bool twin = pair(last, c) && !voice.cry; // A kiáltásban a kettőzött betű hosszú
        last = c;
        Phone p = phone_of(c);
        if (!voice.cry && p.kind == VOWEL) // Kiénekeli, a mássalhangzókat csak odaejti
            p.length = p.length * tongues[voice.tongue].vowel / 100;
        p.length = p.length * 100 / voice.pace;
        if (twin || !p.length || (p.kind == SILENT && !phone_count))
            continue;
        if (total + p.length > LONGEST - MS(40))
            break;
        phones[phone_count++] = p;
        total += p.length;
        // Egy rövid mondat elég, egy hosszúból a szóvégig.
        bool end = c == '.' || c == '!' || c == '?';
        asking = c == '?';
        if ((end && total > MS(650)) || (p.kind == SILENT && total > MS(1500)))
            break;
    }
    if (phone_count)
    {
        phones[phone_count - 1].length += MS(35); // Lecsengés
        total += MS(35);
    }
}

// --- Hangokból minták ----------------------------------------------------------

static int random_of(int range) // -range..range
{
    mouth.seed = mouth.seed * 1664525 + 1013904223;
    return range ? (int)(mouth.seed >> 16) % (2 * range + 1) - range : 0;
}

// Egy rezonátor a megadott Hz-re: ilyen üregei vannak a szájnak.
static void tune(int k, int hz)
{
    int angle = fx_clamp(hz, 120, 5000) * 32768 / RATE;
    mouth.turn[k] = 7906 * cosLerp(angle) >> 12;
    mouth.gain[k] = 290 * sinLerp(angle) >> 12;
}

static void set_pitch(void)
{
    // Lefelé hajló dallam, a kérdés vége felszalad. A remegés lassú hullám.
    int gone = mouth.at * 100 / (total + 1);
    int percent = 112 - gone / 4 + (asking && gone > 65 ? gone - 65 : 0)
                  + (voice.cry ? (mouth.spoken * 5 % 7 - 3) * 2 : tongues[voice.tongue].tune[mouth.spoken & 7]);
    int wave = sinLerp((mouth.at * 22) & 32767) * voice.shake / 5;
    int hz = voice.pitch * (percent * 4096 / 100 + wave / 4) >> 12;
    hz += random_of(hz * voice.rasp / 260);
    mouth.step = (uint32_t)(hz < 40 ? 40 : hz) * 65536 / RATE;
}

static void render(int count)
{
    while (count > 0 && mouth.at < total)
    {
        const Phone *p = &phones[mouth.phone];
        if (!mouth.left)
        {
            mouth.left = p->length;
            mouth.spoken += p->kind == VOWEL;
        }
        // Simán csúszik át egyik hangból a másikba.
        mouth.f1 += (p->f1 * voice.tract / 100 - mouth.f1) / 4;
        mouth.f2 += (p->f2 * voice.tract / 100 - mouth.f2) / 4;
        bool burst = p->kind == STOP && mouth.left < MS(12);
        bool voiced = p->kind == VOWEL || p->kind == HUM;
        bool fading = mouth.at > total - MS(35);
        int amp = fading || !voiced ? 0 : p->amp * 128;
        if (voice.shake)
            amp -= (amp * voice.shake >> 7) * (sinLerp((mouth.at * 22 + 9000) & 32767) + 4096) >> 12;
        mouth.amp += (amp - mouth.amp) / 3;
        int hiss = !fading && (p->kind == HISS || burst) ? p->amp : 0;
        tune(0, mouth.f1);
        tune(1, mouth.f2);
        tune(2, 2750 * voice.tract / 100);
        int n = mouth.left < BLOCK ? mouth.left : BLOCK;
        for (int i = 0; i < n; i++)
        {
            uint32_t before = mouth.phase;
            mouth.phase = (mouth.phase + mouth.step) & 65535;
            if (mouth.phase < before)
                set_pitch(); // Hangszalagonként új rezgés
            mouth.seed = mouth.seed * 1664525 + 1013904223;
            int white = (int)(mouth.seed >> 20) - 2048, sharp = white - mouth.noise;
            mouth.noise = white;
            int source = 16384 - (int)(mouth.phase >> 1);
            source = (source * (48 - voice.rasp / 2) + white * 6 * voice.rasp) / 48 * mouth.amp >> 12;
            int32_t out = 0;
            static const uint8_t mix[3] = { 8, 7, 4 };
            for (int k = 0; k < 3; k++)
            {
                int32_t y = (mouth.gain[k] * source + mouth.turn[k] * mouth.wave[k][0] - 3815 * mouth.wave[k][1]) >> 12;
                mouth.wave[k][1] = mouth.wave[k][0];
                mouth.wave[k][0] = y;
                out += k == 1 ? -y * mix[k] : y * mix[k];
            }
            mouth.hiss += (hiss * 16 - mouth.hiss) / 8;
            out = (out >> 9) + (sharp * mouth.hiss >> 14);
            // Lágyan telítődik, nem recseg.
            out = out > 90 ? 90 + (out - 90) / 4 : out < -90 ? -90 + (out + 90) / 4 : out;
            samples[mouth.at + i] = fx_clamp(out, -127, 127);
        }
        mouth.at += n;
        mouth.left -= n;
        count -= n;
        if (!mouth.left && ++mouth.phone >= phone_count)
            break;
    }
}

static void prepare(const char *who, const char *text)
{
    plan(who, text);
    memset(&mouth, 0, sizeof(mouth));
    mouth.seed = 77 + voice.pitch * 31 + total;
    mouth.f1 = 500;
    mouth.f2 = 1400;
    set_pitch();
}

// --- Lejátszás -----------------------------------------------------------------

void voice_hush(void)
{
    // Ha már elhallgatott, a csatornája azóta másé lehet.
    if (playing && sound >= 0)
        soundKill(sound);
    playing = 0;
    sound = -1;
    phone_count = 0;
}

void voice_say(const char *who, const char *text)
{
    voice_hush();
    if (!VOICE_ON)
        return;
    prepare(who, text);
    if (!phone_count)
        return;
    memset(samples, 0, sizeof(samples));
    render(STEP);
    DC_FlushRange(samples, sizeof(samples));
    sound = soundPlaySample(samples, SoundFormat_8Bit, (total + 3) & ~3, RATE, LOUD, 64, false, 0);
    playing = total * 60 / RATE + 1;
}

void voice_update(void)
{
    if (!playing)
        return;
    playing--;
    int from = mouth.at & ~31;
    if (mouth.phone >= phone_count || mouth.at >= total)
        return;
    render(STEP);
    DC_FlushRange(samples + from, mouth.at - from);
}
