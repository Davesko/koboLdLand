// Rajz a térképen: töréspontok, visszavonás, betelés, hibás mentés.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ink.h"

// Egy társ a csomagok egy részét elveszti, mégis ugyanazt látja a végén.
static void same(int mate)
{
    int a[2], b[2], c[2], d[2], color, tint;
    assert(ink_count(mate) == ink_mine.count);
    for (int i = 0; i < ink_mine.count; i++)
    {
        assert(ink_line(mate, i, a, b, &color) && ink_line(INK_ME, i, c, d, &tint));
        assert(!memcmp(a, c, sizeof(a)) && !memcmp(b, d, sizeof(b)) && color == tint);
    }
}

static void send(int packets, int loss)
{
    static unsigned dice = 7;
    uint8_t page, part, piece[4];
    while (packets--)
        if (ink_next(&page, &part, piece) && (dice = dice * 1103515245 + 12345) / 65536 % 100 >= (unsigned)loss)
            ink_take(2, page, part, piece);
}

static void test_mates(void)
{
    ink_mine.count = 0;
    ink_renew();
    ink_forget(2);
    ink_begin(1, 40, 40);
    for (int i = 1; i < 12; i++)
        ink_to(40 + i * 5, 40 + i % 2 * 30, 1);
    assert(ink_fresh());
    send(14, 0); // A friss vonal soron kívül megy
    same(2);
    send(60, 0);
    assert(!ink_fresh());
    assert(ink_news() == 2 && ink_news() == -1);
    send(400, 30);
    assert(ink_news() == -1); // Az ismétlés nem újdonság
    // Visszavonás után a régi vonal eltűnik náluk is.
    ink_begin(0, 200, 200);
    ink_to(240, 210, 1);
    send(200, 30);
    same(2);
    ink_undo();
    send(2, 0);
    same(2);
    // Betelik, közben elcsúsznak a sorszámok.
    for (int i = 0; i < 700; i++)
    {
        if (i % 40 == 0)
            ink_begin(i / 40 % INK_COLORS, i, 5);
        else
            ink_to(i, 5 + i % 2 * 30, 1);
        send(1, 30);
    }
    send(3000, 30);
    same(2);
    // Az üres rajz híre is odaér, utána csend.
    while (ink_mine.count)
        ink_undo();
    send(12, 30);
    assert(!ink_count(2));
    send(40, 0);
    assert(!ink_wants());
    // Hibás csomag nem árt.
    uint8_t bad[4] = { 255, 255, 255, 255 };
    for (int part = 0; part < 256; part++)
        for (int page = 0; page < 256; page++)
            ink_take(1, page, part, bad);
    assert(!ink_count(1));
}

int main(void)
{
    int a[2], b[2], color;
    assert(!ink_to(5, 5, 1));
    // Az egyenes két pont, a sarok új pont, az apró mozgás nem számít.
    ink_begin(2, 10, 10);
    for (int x = 11; x <= 60; x++)
        ink_to(x, 10, 2);
    assert(ink_mine.count == 2);
    for (int z = 11; z <= 40; z++)
        ink_to(60, z, 2);
    ink_line(INK_ME, ink_mine.count - 1, a, b, &color);
    assert(ink_mine.count <= 4 && b[0] == 60 && b[1] == 40 && color == 2);
    assert(!ink_to(61, 41, 2));
    // Ugyanazon az úton visszafelé is megmarad a fordulópont.
    int count = ink_mine.count;
    ink_to(60, 20, 2);
    assert(ink_mine.count == count + 1);
    // Az új vonal nem kötődik a régihez, és külön vonható vissza.
    ink_begin(0, 300, 300);
    ink_line(INK_ME, ink_mine.count - 1, a, b, &color);
    assert(a[0] == 300 && b[0] == 300 && color == 0);
    ink_to(320, 300, 2);
    ink_undo();
    assert(ink_mine.count == count + 1);
    ink_undo();
    ink_undo();
    assert(!ink_mine.count);
    // Beteléskor a legrégebbi vonal tűnik el, a többi ép marad.
    for (int i = 0; i < 400; i++)
    {
        if (i % 50 == 0)
            ink_begin(i / 50 % INK_COLORS, i, 5);
        else
            ink_to(i, 5 + i % 2 * 30, 1);
        Ink copy = ink_mine;
        ink_clean(&copy);
        assert(ink_mine.count <= INK_POINTS && copy.count == ink_mine.count && !memcmp(&copy, &ink_mine, 4 + 4 * copy.count));
    }
    assert(ink_mine.count > 100);
    // Egyetlen hosszú vonal is folytatható marad.
    ink_mine.count = 0;
    ink_begin(1, 0, 0);
    for (int i = 1; i < 600; i++)
        assert(ink_to(i, i % 2 * 40, 1) && ink_mine.count <= INK_POINTS);
    ink_begin(1, 5000, 0); // A világon kívül semmi
    ink_line(INK_ME, 0, a, b, &color);
    assert(a[0] == b[0] && color == 1);
    Ink bad = ink_mine;
    bad.count = 5000;
    ink_clean(&bad);
    assert(!bad.count);
    bad = ink_mine;
    bad.list[3].x = 0xffff;
    ink_clean(&bad);
    assert(!bad.count && !bad.list[3].x);
    test_mates();
    puts("A térképrajz próbája sikerült.");
}
