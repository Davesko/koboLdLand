#include "quest_ink.h"

#include "fx.h"

const uint8_t quest_icons[PIC_COUNT][8] = {
    { 0x00, 0x70, 0xd8, 0x8f, 0xdb, 0x71, 0x00, 0x00 }, // Kulcs
    { 0x7e, 0x42, 0x5a, 0x42, 0x5a, 0x42, 0x4a, 0x7e }, // Nyugta
    { 0x18, 0x18, 0x18, 0x3c, 0x7e, 0x7e, 0x7e, 0x3c }, // Üveg
    { 0x38, 0x38, 0x38, 0x38, 0x3e, 0x7f, 0x7f, 0x00 }, // Csizma
    { 0x06, 0x07, 0x0e, 0x1c, 0x38, 0x70, 0xe0, 0x60 }, // Csont
    { 0x03, 0x1f, 0x3e, 0x7e, 0x7c, 0x78, 0x40, 0x80 }, // Levél
    { 0x3c, 0x7e, 0xdb, 0xff, 0x18, 0x18, 0x3c, 0x00 }, // Gomba
    { 0x00, 0x7c, 0x7f, 0x7d, 0x7f, 0x7c, 0x38, 0x7c }, // Csésze
    { 0x00, 0x00, 0xe7, 0xa5, 0xe7, 0x00, 0x42, 0x3c }, // Fáradt, karikás
    { 0x81, 0x42, 0x66, 0x66, 0x66, 0x00, 0x00, 0x00 }, // Mérges
    { 0x00, 0xe7, 0xe7, 0xe7, 0xe7, 0x00, 0x00, 0x00 }, // Dülledt
    { 0x00, 0x07, 0x05, 0xe7, 0x00, 0x00, 0x00, 0x00 }, // Kacsintó
    { 0x00, 0x00, 0x66, 0xff, 0x99, 0x00, 0x3c, 0x00 }, // Nyírt bajusz
    { 0x00, 0x00, 0x00, 0x81, 0xff, 0x7e, 0x3c, 0x00 }, // Vigyor
    { 0x00, 0x00, 0x00, 0x3c, 0x42, 0x3c, 0x00, 0x00 }, // Csodálkozó
    { 0x00, 0x00, 0xff, 0xff, 0xff, 0x7e, 0x7e, 0x3c }, // Szakáll
    { 0x00, 0x18, 0x18, 0x7e, 0x7e, 0x7e, 0xff, 0x00 }, // Keménykalap gombbal
    { 0xc3, 0xc3, 0xe7, 0x7e, 0x00, 0x00, 0x00, 0x00 }, // Szarv
    { 0x00, 0x49, 0x49, 0x6b, 0x7f, 0x7f, 0x7f, 0x00 }, // Korona
    { 0x08, 0x1c, 0x1c, 0x3e, 0x3e, 0x7f, 0xff, 0x00 }, // Süveg
};

void disc(int cx, int cy, int r, int color)
{
    for (int y = -r; y <= r; y++)
    {
        if (cy + y < TOP - 3 || cy + y >= BOTTOM)
            continue;
        uint8_t *row = ui_row(cy + y);
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r / 2 && cx + x >= 0 && cx + x < UI_WIDTH)
                row[cx + x] = color;
    }
}

void bar(int x0, int y0, int x1, int y1, int r, int color)
{
    int n = fx_length(x1 - x0, y1 - y0) / (r + 1) + 1;
    for (int k = 0; k <= n; k++)
        disc(x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n, r, color);
}

void icon(int kind, int cx, int cy, int scale, int color)
{
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
        {
            int run = 0;
            while (x + run < 8 && quest_icons[kind][y] >> (7 - x - run) & 1)
                run++;
            if (run)
                ui_fill(cx + (x - 4) * scale, cy + (y - 4) * scale, run * scale, scale, color);
            x += run;
        }
}

int picture_at(int picture, int x, int y)
{
    // 0: a Lángmag a csészével, 1: a zongora meg a harmonika, 2: a kabát a hóban
    static const char *const rows[PICTURES][PICTURE_SIDE] = {
        { "000003300000", "000033300000", "000334330000", "003344433000", "003444443000", "003445443000",
          "000345430000", "111111111111", "166111111771", "166611117771", "111111111111", "222222222222" },
        { "000000000000", "022222222200", "022222222220", "022222222220", "055555555500", "058585858500",
          "022222222200", "020000000266", "020033330666", "110331133111", "111333333111", "111111111111" },
        { "777700007777", "770022220077", "700255552007", "702200002207", "002222222200", "022232232220",
          "022222222220", "022322223220", "022222222220", "772222222277", "777222222777", "777777777777" },
    };
    return rows[picture][y][x] - '0';
}
