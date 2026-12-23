#include "names.h"

#include <string.h>

#define ACCENTS 9
static const char accents[2 * ACCENTS][3] = {
    "á", "é", "í", "ó", "ö", "ő", "ú", "ü", "ű", "Á", "É", "Í", "Ó", "Ö", "Ő", "Ú", "Ü", "Ű",
};

void name_text(const char name[NAME_LEN], char out[NAME_TEXT])
{
    for (int i = 0; i < NAME_LEN && name[i]; i++)
    {
        uint8_t c = name[i];
        if (c >= 128 && c < 128 + 2 * ACCENTS)
        {
            *out++ = accents[c - 128][0];
            *out++ = accents[c - 128][1];
        }
        else
            *out++ = c >= 32 && c < 127 ? c : '?'; // Más konzolról bármi jöhet
    }
    *out = 0;
}

void name_from(const char *text, char name[NAME_LEN])
{
    memset(name, 0, NAME_LEN);
    for (int i = 0; i < NAME_LEN && *text; i++)
    {
        int found = -1;
        for (int k = 0; k < 2 * ACCENTS; k++)
            if (!strncmp(text, accents[k], 2))
                found = k;
        name[i] = found < 0 ? *text : (char)(128 + found);
        text += found < 0 ? 1 : 2;
    }
}

char name_upper(char letter)
{
    uint8_t c = letter;
    if (c >= 'a' && c <= 'z')
        c -= 32;
    else if (c >= 128 && c < 128 + ACCENTS)
        c += ACCENTS;
    return c;
}

bool name_same(const char a[NAME_LEN], const char b[NAME_LEN])
{
    for (int i = 0; i < NAME_LEN; i++)
        if (name_upper(a[i]) != name_upper(b[i]))
            return false;
    return true;
}

void name_random(Rng *rng, char name[NAME_LEN])
{
    static const char *const funny[] = {
        "Böffő", "Pukkancs", "Zokni", "Hörgő", "Retek", "Prüttyő", "Bögyör", "Kacat",
        "Füstös", "Lötyő", "Morzsi", "Dudva", "Csámpás", "Görcs", "Hurka", "Pempő",
        "Szutyok", "Büdöske", "Nyamvi", "Tepertő", "Bütyök", "Kókadt", "Pondró", "Mócsing",
        "Csuklás", "Pocak", "Rosszvér", "Sercli", "Trotty", "Vakarcs", "Zsíros", "Gombóc",
        "Kifli", "Hamvas", "Pöcök", "Durrogó", "Köpcös", "Másnap", "Lustika", "Uborka",
    };
    char old[NAME_LEN];
    memcpy(old, name, NAME_LEN);
    do
        name_from(funny[rng_range(rng, 0, sizeof(funny) / sizeof(funny[0]) - 1)], name);
    while (name_same(old, name));
}
