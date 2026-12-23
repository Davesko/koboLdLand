// Szörnykönyv: minden szörnynek van lapja, a csillagok egyszer járnak.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

#include "bestiary.h"
#include "content.h"

int main(void)
{
    int most = 0;
    for (int i = 0; i < content_mob_count; i++)
    {
        int id = content_mobs[i].id, letters = 0, stars = 0;
        const char *text = book_text(id);
        assert(id < BOOK_SPECIES + BOOK_MORE && text);
        for (; *text; text++)
            letters += (*text & 0xc0) != 0x80;
        assert(letters > 10 && letters <= 90);
        for (int k = 1; k <= book_need(id, BOOK_STARS) + 5; k++)
        {
            int star = book_note(id);
            assert(!star || (star == ++stars && k == book_need(id, star) && book_garas(star)));
            assert(book_kills(id) == k && book_stars(id) == stars);
        }
        assert(stars == BOOK_STARS);
        most += stars;
        assert(book_total() == most);
    }
    assert(most == book_max());
    assert(book_need(MOB_WOLF, 3) == 100 && book_need(MOB_OLD_WOLF, 3) == 8 && book_need(MOB_ECHO, 3) == 8);

    // A számláló nem fordul át, ismeretlen szörny nem ír sehova.
    book_mine.kills[MOB_WOLF] = UINT16_MAX;
    assert(!book_note(MOB_WOLF) && book_kills(MOB_WOLF) == UINT16_MAX);
    assert(!book_note(0) && !book_note(BOOK_SPECIES + BOOK_MORE) && !book_note(-1) && !book_kills(200));
    book_mine.kills[0] = 9; // A többi hely már mind foglalt
    book_more[BOOK_MORE - 1] = 9;
    book_clean(&book_mine, book_more);
    assert(!book_more[BOOK_MORE - 1] && book_kills(MOB_BADGER));
    assert(!book_mine.kills[0] && book_kills(MOB_OLD_WOLF));
    puts("A Szörnykönyv próbája sikerült.");
}
