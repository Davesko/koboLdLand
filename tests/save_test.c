// A mentés: oda-vissza, sérülés, áramszünet írás közben, más változat, törlés,
// nevek. Futtatás: make test

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "fates.h"
#include "names.h"
#include "save.h"
#include "vows.h"
#include "grades.h"

static char folder[] = "/tmp/kobXXXXXX";

static char *path(const char *file)
{
    static char out[64];
    snprintf(out, sizeof(out), "%s/%s", folder, file);
    return out;
}

static int size_of(const char *file)
{
    FILE *f = fopen(path(file), "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    int size = ftell(f);
    fclose(f);
    return size;
}

static void poke(const char *file, int at, int value)
{
    FILE *f = fopen(path(file), "r+b");
    assert(f);
    fseek(f, at, SEEK_SET);
    fputc(value, f);
    fclose(f);
}

static const KoboldLook plain;

static SaveHero kobold(const char *name, int class_id, int level)
{
    SaveHero h;
    char text[NAME_LEN];
    name_from(name, text);
    save_new(&h, text, class_id, 0, &plain);
    h.carry = carry_new(class_id, level);
    return h;
}

static void test_names(void)
{
    char name[NAME_LEN], text[NAME_TEXT];
    name_from("Őűáéíóöü és még", name);
    name_text(name, text);
    assert(!strcmp(text, "Őűáéíóöü"));
    char low[NAME_LEN];
    name_from("őŰÁÉÍÓÖÜ", low);
    assert(name_same(name, low) && name_same(low, name));
    name_from("Őű", low);
    assert(!name_same(name, low));
    Rng rng;
    rng_init(&rng, 3);
    for (int i = 0; i < 500; i++)
    {
        char before[NAME_LEN];
        memcpy(before, name, NAME_LEN);
        name_random(&rng, name);
        name_text(name, text);
        assert(!name_same(before, name) && text[0] && !strchr(text, '?'));
    }
    // Másik konzolról szemét is jöhet
    for (int i = 0; i < 256; i++)
    {
        memset(name, i, NAME_LEN);
        name_text(name, text);
        assert(strlen(text) < NAME_TEXT);
    }
}

static void test_start(void)
{
    for (int c = 0; c < content_class_count; c++)
    {
        SaveHero h = kobold("Zokni", content_classes[c].id, 1);
        save_write(0, &h);
        const SaveHero *s = save_hero(0);
        assert(s->carry.level == 1 && s->carry.bar[0] && !s->carry.bar[1]);
        assert(!save_delete(0) == false);
        save_new(&h, "Kobold\0", content_classes[c].id, ITEM_SWORD, &plain);
        assert(item_seed(&h.equipment[SLOT_BODY]) == SEED_RAG && !h.equipment[SLOT_HEAD].base_id);
        assert(h.style == LOOK_CHOSEN && h.paint.stock[1] == 2 * PAINT_JAR);
        assert(item_valid(&h.equipment[SLOT_WEAPON]) && item_valid(&h.equipment[SLOT_BODY])
               && item_valid(&h.equipment[SLOT_LEGS]) && !h.bag[0].base_id);
    }
}

// Hibás zseb és küldetés nem jut be a játékba.
static void test_pocket(void)
{
    assert(save_open(folder));
    SaveHero h = kobold("Zsebes", CLASS_ROGUE, 5);
    craft_choose(&h.craft, PROF_SMITH);
    h.junk[JUNK_BOOT] = 200;
    h.junk[JUNK_END - 1] = 9; // Nincs ilyen limlom
    h.duty = (Duty){ .step = 77, .taken = 1 };
    h.orders = (Orders){ .day = 777, .done = 5 };
    assert(save_write(4, &h) && save_open(folder));
    const SaveHero *back = save_hero(4);
    assert(back->junk[JUNK_BOOT] == STACK_MAX && !back->junk[JUNK_END - 1] && !back->duty.step && !back->duty.taken);
    assert(back->orders.day == 777 && back->orders.done == 5);
    assert(save_delete(4));
}

// Az első mentésváltozat átalakítása: a készletek és a holmik a helyükön maradnak.
static uint32_t plain_crc(uint32_t crc, const uint8_t *p, int size)
{
    crc = ~crc;
    while (size--)
    {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++)
            crc = crc & 1 ? crc >> 1 ^ 0xedb88320u : crc >> 1;
    }
    return ~crc;
}

static void test_old_version(void)
{
    enum { HEAD = 16, OLD = offsetof(SaveHero, daily) - 8, CARRY = 40 }; // A Craft 8 bájttal lett nagyobb
    static uint8_t file[HEAD + sizeof(SaveHero)];
    assert(save_open(folder));
    SaveHero h = kobold("Regi", CLASS_MAGE, 9);
    craft_choose(&h.craft, PROF_COOK);
    h.craft.mats[MAT_NOTE] = 5;
    h.craft.goods[1] = 7;
    h.craft.goods[GOOD_OLD - 1] = 3;
    h.craft.quick = 1;
    h.junk[JUNK_BOOT] = 4;
    h.carry.grade = 2;
    h.carry.level = GRADE_LEVEL;
    assert(save_write(5, &h) && save_open(folder));
    h = *save_hero(5);
    FILE *f = fopen(path("kobold6a.sav"), "rb");
    assert(f && fread(file, 1, sizeof(file), f) == sizeof(file));
    fclose(f);
    assert(h.carry.grade == 2);
    // Visszaalakítás: a hús helye és a tartalék kimarad.
    uint8_t *body = file + HEAD, *craft = body + offsetof(SaveHero, craft);
    int goods = offsetof(Craft, goods);
    memmove(craft + goods - 1, craft + goods, GOOD_OLD + 1);
    memmove(craft + 104, craft + sizeof(Craft), body + sizeof(SaveHero) - craft - sizeof(Craft));
    uint8_t *book = body + offsetof(SaveHero, carry) + offsetof(Carry, breed);
    memset(book, 3, 13); // A régi történet naplója
    book[13] = 2;        // A csarnokfokozat a régi helyén
    uint16_t version = 1, size = OLD;
    memcpy(file + 4, &version, 2);
    memcpy(file + 6, &size, 2);
    uint32_t crc = plain_crc(plain_crc(0, file, 12), body, OLD);
    memcpy(file + 12, &crc, 4);
    f = fopen(path("kobold6a.sav"), "wb");
    assert(fwrite(file, 1, HEAD + OLD, f) == HEAD + OLD);
    fclose(f);
    assert(save_open(folder) && save_state(5) == SAVE_OK);
    h.style = LOOK_OLD; // Fajtát választhat
    assert(!memcmp(save_hero(5), &h, sizeof(h)) && !save_hero(5)->craft.mats[MAT_MEAT]);
    assert(save_delete(5));
}

// A történetes mentések: a 2-es, a kaszinó előtti és utáni 3-as. A szint, a garas és a
// holmi a helyén marad, a napló üres, és a kobold egyszer fajtát választhat.
static void test_before_regions(void)
{
    enum { HEAD = 16, FULL = sizeof(SaveHero), CARRY = 48 };
    static uint8_t file[HEAD + FULL + 8];
    for (int kind = 0; kind < 4; kind++)
    {
        assert(save_open(folder));
        SaveHero h = kobold("Regi", CLASS_MAGE, GRADE_LEVEL);
        h.carry.garas = 4321;
        h.carry.grade = 3;
        h.found[0] = 0x55;
        h.chips = kind == 2 ? 777 : 0;
        assert(save_write(5, &h) && save_open(folder));
        h = *save_hero(5);
        FILE *f = fopen(path("kobold6a.sav"), "rb");
        assert(f && fread(file, 1, HEAD + FULL, f) == HEAD + FULL);
        fclose(f);
        uint8_t *body = file + HEAD, *carry = body + offsetof(SaveHero, carry), *book = carry + offsetof(Carry, breed);
        uint16_t size = offsetof(SaveHero, daily), tag = kind ? 3 : 2;
        if (kind == 3) // A kalandorok előtti mentés: csak a vége hiányzik
        {
            size = offsetof(SaveHero, rovers);
            tag = SAVE_VERSION;
        }
        else if (kind)
        {
            memmove(carry + CARRY, carry + sizeof(Carry), body + FULL - carry - sizeof(Carry));
            size = (kind == 2 ? offsetof(SaveHero, journal) : offsetof(SaveHero, chips)) + CARRY - sizeof(Carry);
        }
        if (kind < 3)
        {
            memset(book, 5, kind ? 16 : 13);
            book[kind ? 16 : 13] = 3;
            body[offsetof(SaveHero, spare3)] = 0x77; // Hallott jelenetek
        }
        memcpy(file + 4, &tag, 2);
        memcpy(file + 6, &size, 2);
        uint32_t sum = plain_crc(plain_crc(0, file, 12), body, size);
        memcpy(file + 12, &sum, 4);
        f = fopen(path("kobold6a.sav"), "wb");
        assert(fwrite(file, 1, HEAD + size, f) == (size_t)HEAD + size);
        fclose(f);
        assert(save_open(folder) && save_state(5) == SAVE_OK);
        const SaveHero *got = save_hero(5);
        assert(got->carry.garas == 4321 && got->carry.grade == 3 && got->found[0] == 0x55 && !journal_used(&got->journal));
        if (kind < 3)
            h.style = LOOK_OLD;
        assert(!memcmp(got, &h, sizeof(h)) && save_delete(5));
    }
}

static void test_round(void)
{
    assert(save_open(folder) && save_ready() && !save_count() && save_free() == 0);
    SaveHero h = kobold("Böffő", CLASS_MAGE, 14);
    h.carry.garas = 312;
    h.carry.xp = 77;
    h.carry.bond = 40;
    assert(!journal_take(&h.journal, 1, 14));
    h.journal.done[1] = 0x1234;
    h.carry.breed = look_breed(&h.look);
    h.x = 123;
    h.z = 45;
    craft_choose(&h.craft, PROF_COOK);
    h.craft.skill = 80;
    h.craft.rank = 1;
    craft_add(&h.craft, MAT_COPPER, 7);
    h.junk[JUNK_CHEWED] = 12;
    h.duty = (Duty){ .step = 3, .taken = 1, .count = 5 };
    Rng rng;
    rng_init(&rng, 5);
    for (int i = 0; i < SAVE_BAG; i++)
        item_make(&rng, content_items[i].id, i % 5, 1 + i, &h.bag[i]);
    item_make(&rng, ITEM_OPAL_BODY, 3, 24, &h.bag[35]);
    h.bag[35].affixes[EXTRA_PAINT].extra=1;
    paint_put(h.paint.art[0],FACE_FRONT,5,3,7);
    item_make(&rng, ITEM_SUN_SHIELD, 4, 25, &h.bag[36]);
    item_make(&rng, ITEM_ECLIPSE, 4, 24, &h.bag[37]);
    h.bag_size = 40;
    h.mounts = 1 << 7 | 1 << 2; // Hátasok és kísérők
    h.pets = 1 << 5;
    h.mount = 7;
    h.pet = 5;
    item_make(&rng, ITEM_STAFF, 2, 9, &h.equipment[SLOT_WEAPON]);
    assert(save_write(2, &h));
    item_make(&rng, ITEM_RING, 3, 9, &save_chest()[39]);
    assert(save_chest_write());
    Item ring = save_chest()[39];

    assert(save_open(folder) && save_count() == 1 && save_state(2) == SAVE_OK && save_free() == 0);
    assert(!memcmp(save_hero(2), &h, sizeof(h)));
    assert(!memcmp(&save_chest()[39], &ring, sizeof(ring)) && !save_chest()[0].base_id);

    // Felváltva írja a két példányt, és mindig az újabb él.
    for (int i = 0; i < 5; i++)
    {
        h.carry.garas = 400 + i;
        assert(save_write(2, &h) && save_open(folder) && save_hero(2)->carry.garas == 400 + i);
    }
    // A fogadalom megmarad, a sérült érték semmivé válik.
    h.vow = VOW_PAPER;
    h.vow_level = 14;
    assert(save_write(2, &h) && save_open(folder) && save_hero(2)->vow == VOW_PAPER && save_hero(2)->vow_level == 14);
    h.vow = VOWS;
    h.vow_level = LEVEL_MAX + 1;
    assert(save_write(2, &h) && save_open(folder) && !save_hero(2)->vow && !save_hero(2)->vow_level);
    h.vow = h.vow_level = 0;
    // A döntések megmaradnak, a nem létező választás elvész.
    h.fates = 5 | 2 << 3;
    assert(save_write(2, &h) && save_open(folder) && save_hero(2)->fates == (5 | 2 << 3));
    h.fates = 3 | 1 << 3 | 1ull << 60;
    assert(save_write(2, &h) && save_open(folder) && save_hero(2)->fates == 1 << 3);
    h.fates = 0;
    assert(save_write(2, &h));
    assert(size_of("kobold3a.sav") == size_of("kobold3b.sav") && size_of("kobold3a.sav") > 1000);
}

// Írás közben elmegy az áram: a félig írt példány helyett az előző él.
static void test_power(void)
{
    static const char *const names[] = { "kobold3a.sav", "kobold3b.sav" };
    SaveHero h = *save_hero(2);
    for (int cut = 0; cut < 2 * (int)sizeof(SaveHero); cut += 487)
    {
        int before = save_hero(2)->carry.garas;
        static char old[2][sizeof(SaveHero) + 64];
        int size = size_of(names[0]);
        for (int k = 0; k < 2; k++)
        {
            FILE *f = fopen(path(names[k]), "rb");
            assert(fread(old[k], 1, size, f) == (size_t)size);
            fclose(f);
        }
        h.carry.garas = before + 1;
        memset(h.bag, 0, cut % 7 * sizeof(Item));
        assert(save_write(2, &h));
        // Melyik változott? Annak a vége legyen még a régi.
        for (int k = 0; k < 2; k++)
        {
            static char now[sizeof(SaveHero) + 64];
            FILE *f = fopen(path(names[k]), "r+b");
            assert(fread(now, 1, size, f) == (size_t)size);
            if (memcmp(now, old[k], size))
            {
                int at = cut % size;
                fseek(f, at, SEEK_SET);
                fwrite(old[k] + at, 1, size - at, f);
            }
            fclose(f);
        }
        assert(save_open(folder) && save_state(2) == SAVE_OK);
        assert(save_hero(2)->carry.garas == before || save_hero(2)->carry.garas == before + 1);
        h = *save_hero(2);
        // Utána is lehet menteni.
        h.carry.garas = before + 1;
        assert(save_write(2, &h) && save_open(folder) && save_hero(2)->carry.garas == before + 1);
        h = *save_hero(2);
    }
}

static void test_broken(void)
{
    // Mindkét példány sérült: nem tűnik el csendben, és nem is írható felül.
    SaveHero h = *save_hero(2);
    poke("kobold3a.sav", 300, 0x5a);
    poke("kobold3a.sav", 301, 0xa5);
    poke("kobold3b.sav", 300, 0x5a);
    poke("kobold3b.sav", 301, 0xa5);
    assert(save_open(folder) && save_state(2) == SAVE_BROKEN && save_count() == 1);
    assert(save_hero(2)->name[0] && !save_write(2, &h));
    assert(save_delete(2) && save_state(2) == SAVE_EMPTY && size_of("kobold3a.sav") < 0);
    assert(save_write(2, &h) && save_open(folder) && save_state(2) == SAVE_OK);

    // Újabb játékváltozaté: nem nyúlunk hozzá.
    poke("kobold3a.sav", 4, SAVE_VERSION + 1);
    assert(save_open(folder) && save_state(2) == SAVE_NEWER && !save_write(2, &h));
    assert(save_delete(2));

    // Csonka és üres fájl
    assert(save_write(2, &h) && !truncate(path("kobold3a.sav"), 700));
    assert(save_open(folder) && save_state(2) == SAVE_BROKEN);
    assert(!truncate(path("kobold3a.sav"), 0) && save_open(folder) && save_state(2) == SAVE_BROKEN);
    assert(save_delete(2) && !save_count());

    // A sérült ládát nem lehet törölni: üresen indul újra, de használható.
    poke("lada_a.sav", 60, 0x77);
    poke("lada_a.sav", 61, 0x13);
    assert(save_open(folder) && save_chest_ok() && !save_chest()[39].base_id);
    assert(save_chest_write() && save_open(folder) && save_chest_ok());
    poke("lada_a.sav", 4, SAVE_VERSION + 1);
    assert(save_open(folder) && !save_chest_ok() && !save_chest_write());
}

// Ép fájl, de lehetetlen értékek: mindent rendbe tesz, nem omlik össze.
static void test_clean(void)
{
    Rng rng;
    rng_init(&rng, 99);
    for (int run = 0; run < 3000; run++)
    {
        SaveHero h = kobold("Retek", 1 + run % 6, 1 + run % 50);
        for (int k = 0; k < 30; k++)
            ((uint8_t *)&h)[rng_range(&rng, 8, sizeof(h) - 1)] = rng_next(&rng);
        h.carry.class_id = 1 + run % 6;
        if (run % 40)
        {
            Carry c = h.carry;
            carry_clean(&c, 1 + run % 6);
            Carry again = c;
            carry_clean(&again, 1 + run % 6);
            assert(!memcmp(&c, &again, sizeof(c)));
            assert(c.level >= 1 && c.level <= LEVEL_MAX && (c.level == LEVEL_MAX || c.xp < xp_to_next(c.level)));
            continue;
        }
        assert(save_write(1, &h) && save_open(folder) && save_state(1) == SAVE_OK);
        const SaveHero *s = save_hero(1);
        assert(s->bag_size >= 20 && s->bag_size <= 40 && s->equipment[SLOT_WEAPON].base_id);
        for (int i = 0; i < SAVE_BAG; i++)
            assert(!s->bag[i].base_id || item_valid(&s->bag[i]));
        assert(s->craft.prof < PROF_COUNT && s->craft.skill <= SKILL_CAP);
    }
    assert(save_delete(1));
}

static uint32_t crc(uint32_t value, const uint8_t *data, int size)
{
    value = ~value;
    while (size--)
    {
        value ^= *data++;
        for (int bit = 0; bit < 8; bit++)
            value = value & 1 ? value >> 1 ^ 0xedb88320u : value >> 1;
    }
    return ~value;
}

// A festés előtti játékváltozat mentése: rövidebb, és egy bájt a külseje.
static void test_old(void)
{
    enum { OLD = 1136, HEAD = 16 };
    static uint8_t file[HEAD + OLD];
    SaveHero h = kobold("Matuzsálem", CLASS_WARRIOR, 30);
    Rng rng;
    rng_init(&rng, 8);
    item_make(&rng, ITEM_PLATE_BODY, 4, 30, &h.equipment[SLOT_BODY]);
    for (int i = 0; i < SLOT_COUNT; i++)
        h.equipment[i].affixes[EXTRA_SEED].extra = 0;
    h.old_look = 2 + 6 * (2 + 3 * (1 + 4 * 1)); // Bozontos, tarajos
    assert(save_write(1, &h));
    FILE *f = fopen(path("kobold2a.sav"), "rb");
    assert(fread(file, 1, sizeof(file), f) == sizeof(file));
    fclose(f);
    file[6] = OLD & 255;
    file[7] = OLD >> 8;
    uint32_t sum = crc(crc(0, file, 12), file + HEAD, OLD);
    memcpy(file + 12, &sum, 4);
    f = fopen(path("kobold2a.sav"), "wb");
    fwrite(file, 1, sizeof(file), f);
    fclose(f);

    assert(save_open(folder) && save_state(1) == SAVE_OK);
    const SaveHero *s = save_hero(1);
    assert(s->carry.level == 30 && s->style == LOOK_OLD);
    assert(s->look.skin == 2 && s->look.hair == HAIR_MOHAWK && s->look.ears == EARS_FLOPPY);
    assert(s->equipment[SLOT_BODY].rarity == 4 && item_seed(&s->equipment[SLOT_BODY]) >= SEED_FIRST);
    assert(s->paint.stock[1] == 2 * PAINT_JAR && !s->paint.stock[PAINT_COLORS - 1]);
    // Amit egyszer kapott, az mentés után is ugyanaz marad.
    h = *s;
    assert(save_write(1, &h) && save_open(folder) && !memcmp(save_hero(1), &h, sizeof(h)));
    assert(save_delete(1));
}

// A limlomzsebes, de társak és odú előtti mentés: ami új, az üres, a többi megmarad.
static void test_before_den(void)
{
    enum { OLD = offsetof(SaveHero, flock), HEAD = 16 };
    static uint8_t file[HEAD + OLD];
    SaveHero h = kobold("Zsebes", CLASS_MAGE, 20);
    h.junk[3] = 7;
    h.flock = (Flock){ .list = { { MOB_WOLF, 1, 5, 0, 0 } }, .active = 1 };
    h.den.owned = 5;
    assert(save_write(1, &h));
    FILE *f = fopen(path("kobold2a.sav"), "rb");
    assert(fread(file, 1, sizeof(file), f) == sizeof(file));
    fclose(f);
    file[6] = OLD & 255;
    file[7] = OLD >> 8;
    uint32_t sum = crc(crc(0, file, 12), file + HEAD, OLD);
    memcpy(file + 12, &sum, 4);
    f = fopen(path("kobold2a.sav"), "wb");
    fwrite(file, 1, sizeof(file), f);
    fclose(f);
    assert(save_open(folder) && save_state(1) == SAVE_OK);
    const SaveHero *s = save_hero(1);
    assert(s->carry.level == 20 && s->junk[3] == 7 && !s->flock.list[0].species && !s->den.owned);
    assert(save_delete(1));
}

static void test_pieces(void)
{
    Carry c = carry_new(CLASS_ROGUE, 22), got;
    uint32_t chips = 0;
    c.garas = 555;
    Outfit outfit = { .look = { .skin = 3, .nose = NOSE_PIG, .mark_color = 5 }, .faces = 0x1000401,
                      .den = { .place = { 1, 7, 21 }, .trophies = 0x1005 } }, seen;
    Item *worn = outfit.worn;
    Rng rng;
    rng_init(&rng, 1);
    item_make(&rng, ITEM_LEATHER_BODY, 3, 9, &worn[SLOT_BODY]);
    item_make(&rng, ITEM_SUN_SHIELD, 4, 22, &worn[SLOT_OFFHAND]);
    parts_make(&rng, ITEM_SWORD, 2, 9, &(Parts){ GROUP_ORE, 2, 3, 9, false, 0, 0 }, &worn[SLOT_WEAPON]);
    parts_make(&rng, ITEM_RING, 4, 9, &(Parts){ GROUP_GEM, 4, 1, 7, true, 0, 0 }, &worn[SLOT_RING]);
    uint8_t wire[PIECE * PIECES];
    // Minden n. csomag ér csak oda: így is összeáll.
    for (int every = 1; every <= 6; every++)
    {
        PieceBox box = { 0 };
        bool done = false, looks = false;
        for (int k = 0; k < PIECES * 7 && !(done && looks); k += every)
        {
            carry_pack(&c, 7654321, &outfit, wire);
            piece_add(&box, k % PIECES, wire + k % PIECES * PIECE);
            done |= piece_carry(&box, &got, &chips);
            looks |= piece_outfit(&box, &seen);
        }
        assert(done && looks && chips == 7654321 && !memcmp(&got, &c, sizeof(c)));
        const Item *body = &seen.worn[SLOT_BODY];
        assert(body->base_id == ITEM_LEATHER_BODY && body->rarity == 3 && !seen.worn[SLOT_HEAD].base_id);
        assert(item_seed(body) == item_seed(&worn[SLOT_BODY]));
        assert(seen.worn[SLOT_OFFHAND].base_id==ITEM_SUN_SHIELD);
        Item *sword = &seen.worn[SLOT_WEAPON];
        assert(item_seed(sword) == item_seed(&worn[SLOT_WEAPON]) && item_crafted(sword) && !item_crafted(body));
        sword->base_id = ITEM_SWORD; // A fajtája a PlayerPacketben jön
        parts_show(sword);
        assert(item_knack(sword) == KNACK_FIRE && item_knack(&seen.worn[SLOT_RING]) == KNACK_TALK);
        assert(!memcmp(&seen.look, &outfit.look, sizeof(seen.look)) && seen.faces == outfit.faces
               && !memcmp(&seen.den, &outfit.den, sizeof(seen.den)));
    }
    // Két állapot keveréke nem megy át.
    PieceBox box = { 0 };
    for (int k = 0; k < PIECE_WORN; k++)
    {
        c.garas = k < 1 ? 1 : 2;
        c.xp = k < 1 ? 5 : 900000;
        carry_pack(&c, 7654321, &outfit, wire);
        piece_add(&box, k, wire + k * PIECE);
    }
    assert(!piece_carry(&box, &got, &chips) && !box.have);
}

int main(void)
{
    // Kártya nélkül a memóriában él.
    assert(!save_open(NULL) && !save_ready());
    test_names();
    test_start();
    SaveHero h = kobold("Hurka", CLASS_WARRIOR, 3);
    assert(!save_write(0, &h) && save_state(0) == SAVE_OK && save_hero(0)->carry.level == 3);
    assert(!save_open("/nincs/ilyen/mappa") && !save_count());

    assert(mkdtemp(folder));
    test_round();
    test_pocket();
    test_old_version();
    test_before_regions();
    test_power();
    test_broken();
    test_clean();
    test_old();
    test_before_den();
    test_pieces();
    char command[64];
    unlink(path("lada_a.sav"));
    unlink(path("lada_b.sav"));
    snprintf(command, sizeof(command), "%s", folder);
    assert(!rmdir(command));
    puts("Mentés: minden rendben");
    return 0;
}
