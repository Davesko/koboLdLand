#include "save.h"
#include "vows.h"
#include "fates.h"
#include "lore.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define MAGIC 0x53424f4bu // "KOBS"
#define FILES (SAVE_SLOTS + 1)
#define CHEST SAVE_SLOTS  // Az utolsó fájlpár a láda

typedef struct
{
    uint32_t magic;
    uint16_t version, size;
    uint32_t sequence;
    uint32_t crc; // A fejléc eleje és a tartalom
} Header;

typedef struct
{
    Item items[CHEST_SIZE];
    uint8_t art[CHEST_ART][PAINT_BYTES];
} Chest;

typedef struct
{
    Header header;
    union
    {
        SaveHero hero;
        Chest chest;
        uint8_t bytes[1];
    };
} Record;

typedef enum { COPY_NONE, COPY_OK, COPY_BAD, COPY_NEWER } CopyState;

static char folder[64];
static bool ready;
static SaveHero heroes[SAVE_SLOTS];
static Chest chest;
static struct
{
    SaveState state;
    uint32_t sequence;
    uint8_t next; // Melyik példányba írunk legközelebb
} files[FILES];
static Record record; // Nagy a veremhez

static uint32_t crc32(uint32_t crc, const void *data, int size)
{
    static uint32_t table[16];
    if (!table[1])
        for (int i = 0; i < 16; i++)
        {
            uint32_t v = i;
            for (int bit = 0; bit < 4; bit++)
                v = v & 1 ? v >> 1 ^ 0xedb88320u : v >> 1;
            table[i] = v;
        }
    const uint8_t *p = data;
    crc = ~crc;
    while (size--)
    {
        crc ^= *p++;
        crc = crc >> 4 ^ table[crc & 15];
        crc = crc >> 4 ^ table[crc & 15];
    }
    return ~crc;
}

static uint32_t sum(const Record *r)
{
    return crc32(crc32(0, &r->header, offsetof(Header, crc)), r->bytes, r->header.size);
}

static int body_size(int file)
{
    return file == CHEST ? (int)sizeof(chest) : (int)sizeof(SaveHero);
}

static void path_of(char *out, int size, int file, int copy)
{
    if (file == CHEST)
        snprintf(out, size, "%s/lada_%c.sav", folder, 'a' + copy);
    else
        snprintf(out, size, "%s/kobold%d%c.sav", folder, file + 1, 'a' + copy);
}

// Az első változatban eggyel kevesebb anyag volt, és a Craft 104 bájt.
static void convert(SaveHero *h)
{
    enum { OLD_CRAFT = 104, OLD_MATS = 39 };
    uint8_t *craft = (uint8_t *)&h->craft, *end = (uint8_t *)(h + 1);
    int goods = offsetof(Craft, goods), tail = GOOD_OLD + 1;
    memmove(craft + sizeof(Craft), craft + OLD_CRAFT, end - craft - sizeof(Craft));
    memmove(craft + goods, craft + goods - (MAT_END - OLD_MATS), tail);
    memset(h->craft.mats + OLD_MATS, 0, MAT_END - OLD_MATS);
    memset(h->craft.spare, 0, sizeof(h->craft.spare));
    h->craft.side = 0;
}

// A harmadik változatig a történet naplója a Carry része volt: a második előtt 40, utána
// 48 bájt. A szint, a garas és a holmi marad, a küldetések elölről indulnak.
static void convert_story(SaveHero *h, int old_size)
{
    uint8_t *carry = (uint8_t *)&h->carry, *end = (uint8_t *)(h + 1);
    int old_journal = old_size == 40 ? 13 : 16, at = offsetof(Carry, breed), grade = carry[at + old_journal];
    memmove(carry + sizeof(Carry), carry + old_size, end - carry - old_size);
    memset(end - (old_size - sizeof(Carry)), 0, old_size - sizeof(Carry));
    memset(carry + at, 0, sizeof(Carry) - at);
    h->carry.grade = grade;
    h->tracked = 0;
    h->spare3 = 0;
    memset(&h->daily, 0, sizeof(h->daily) + sizeof(h->lore) + sizeof(h->fates) + sizeof(h->spare4));
    if (h->style == LOOK_CHOSEN)
        h->style = LOOK_OLD; // Fajtát egyszer ingyen választhat
}

static CopyState read_copy(int file, int copy)
{
    char path[96];
    path_of(path, sizeof(path), file, copy);
    memset(&record, 0, sizeof(record));
    FILE *f = fopen(path, "rb");
    if (!f)
        return errno == ENOENT ? COPY_NONE : COPY_BAD;
    size_t got = fread(&record, 1, sizeof(record), f);
    fclose(f);
    const Header *h = &record.header;
    if (got < sizeof(Header) || h->magic != MAGIC)
        return COPY_BAD;
    if (h->version > SAVE_VERSION || h->size > body_size(file))
        return COPY_NEWER;
    if (got < sizeof(Header) + h->size || sum(&record) != h->crc)
        return COPY_BAD;
    // A rövidebb, régi mentés vége 0.
    memset(record.bytes + h->size, 0, sizeof(record) - sizeof(Header) - h->size);
    if (h->version < 2 && file < SAVE_SLOTS)
        convert(&record.hero);
    if (h->version < 4 && file < SAVE_SLOTS)
        convert_story(&record.hero, h->version < 3 ? 40 : 48);
    return COPY_OK;
}

// --- Ellenőrzés --------------------------------------------------------------

static void clean_items(Item *items, int count)
{
    for (int i = 0; i < count; i++)
        if (!item_valid(&items[i]))
            items[i] = (Item){ 0 };
        else if (item_crafted(&items[i])) // A külseje mindig a részeiből jön
        {
            Parts parts;
            parts_of(&items[i], &parts);
            items[i].affixes[EXTRA_SEED].extra = parts_seed(&parts);
        }
        else if (!item_seed(&items[i])) // Régi mentésből: mostantól neki is saját külseje van
            item_set_seed(&items[i], items[i].base_id * 7919 + items[i].level * 104729
                          + items[i].affixes[0].value * 31 + items[i].affixes[1].value * 17 + i);
}

static int starter(int class_id, SlotId slot)
{
    for (int i = 0; i < content_item_count; i++)
        if (content_items[i].slot == slot && content_items[i].min_level == 1
            && class_can_use(content_class(class_id), &content_items[i]))
            return content_items[i].id;
    return 0;
}

static void give(Item *out, int base_id, int rarity)
{
    Rng rng;
    rng_init(&rng, base_id);
    if (base_id)
        item_make(&rng, base_id, rarity, 1, out);
}

static bool clean_hero(SaveHero *h)
{
    const ClassDef *cls = content_class(h->carry.class_id);
    if (!cls)
        return false;
    carry_clean(&h->carry, cls->id);
    if (!h->name[0])
        memcpy(h->name, "Kobold\0", NAME_MAX_LEN);
    if (h->bag_size < 20)
        h->bag_size = 20;
    if (h->bag_size > SAVE_BAG)
        h->bag_size = SAVE_BAG;
    journal_clean(&h->journal);
    if (h->tracked >= LOG_ROOM)
        h->tracked = 0;
    clean_items(h->bag, SAVE_BAG);
    clean_items(h->equipment, SLOT_COUNT);
    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        const ItemDef *def = content_item(h->equipment[slot].base_id);
        if (def && ((int)def->slot != slot || !class_can_use(cls, def)))
            h->equipment[slot] = (Item){ 0 };
    }
    // Fegyver nélkül a gazda nem engedne be.
    if (!h->equipment[SLOT_WEAPON].base_id)
        give(&h->equipment[SLOT_WEAPON], starter(cls->id, SLOT_WEAPON), RARITY_COMMON);

    if (h->style == LOOK_UNSET || h->style > LOOK_CHOSEN)
    {
        h->style = LOOK_OLD;
        h->look = look_legacy(h->old_look);
        memset(&h->paint, 0, sizeof(h->paint));
        paint_starter(&h->paint);
    }
    look_clean(&h->look);
    h->carry.breed = look_breed(&h->look);
    h->paint.stock[0] = 0;
    for (int i = 1; i < PAINT_COLORS; i++)
        if (h->paint.stock[i] > PAINT_MAX)
            h->paint.stock[i] = PAINT_MAX;

    // Az állatok azonosítója 1-7, a 0. bit nem él.
    h->mounts &= 0xfe;
    h->pets &= 0xfe;
    if (h->mount > 7 || !(h->mounts >> h->mount & 1))
        h->mount = 0;
    flock_clean(&h->flock);
    den_clean(&h->den.look);
    for (int k = 0; k < DEN_PLACES; k++)
        if (h->den.look.place[k] && !(h->den.owned >> h->den.look.place[k] & 1))
            h->den.look.place[k] = 0;
    if (h->pet > 7 || !(h->pets >> h->pet & 1))
        h->pet = 0;

    Craft *c = &h->craft;
    if (c->prof >= PROF_COUNT)
        *c = (Craft){ 0 };
    if (!c->prof)
        c->rank = c->skill = c->known = 0;
    if (c->rank > 3)
        c->rank = 3;
    trades_main(&h->trades, c); // Bármikor mentett, a fő mesterség legyen elöl
    if (c->prof && (c->skill < 1 || c->skill > craft_skill_cap(c)))
        c->skill = c->skill < 1 ? 1 : craft_skill_cap(c);
    for (int i = 0; i < MAT_END; i++)
        c->mats[i] = !craft_material(i) ? 0 : c->mats[i] > STACK_MAX ? STACK_MAX : c->mats[i];
    c->goods[0] = 0;
    for (int i = 1; i < GOOD_END; i++)
    {
        uint8_t *n = i < GOOD_OLD ? &c->goods[i] : &c->spare[i - GOOD_OLD];
        int most = craft_good(i) ? craft_stack(GOOD_BASE + i) : 0;
        *n = *n > most ? most : *n;
    }
    if (!craft_good(c->quick))
        c->quick = 0;
    for (int i = 0; i < JUNK_END; i++)
        h->junk[i] = !junk_def(i) ? 0 : h->junk[i] > STACK_MAX ? STACK_MAX : h->junk[i];
    duty_clean(&h->duty, c);
    trades_clean(&h->trades, c);
    book_clean(&h->book, h->book_more);
    h->lore = lore_clean(h->lore);
    h->fates = fates_clean(h->fates);
    h->vow = vow_clean(h->vow);
    h->vow_level = h->vow_level > LEVEL_MAX ? 0 : h->vow_level;
    ties_clean(&h->ties);
    rover_ties_clean(&h->rovers);
    errand_clean(&h->errand);
    maps_clean(&h->maps);
    if (!h->world)
        h->ink.count = 0; // A régi kis világ térképére készült
    ink_clean(&h->ink);
    if (h->chips > CHIPS_MAX)
        h->chips = CHIPS_MAX;
    return true;
}

// --- Beolvasás ---------------------------------------------------------------

static void load(int file)
{
    CopyState found[2];
    uint32_t sequence[2] = { 0, 0 };
    files[file].state = SAVE_EMPTY;
    files[file].sequence = 0;
    files[file].next = 0;
    if (file < SAVE_SLOTS)
        memset(&heroes[file], 0, sizeof(heroes[file]));
    else
        memset(&chest, 0, sizeof(chest));

    for (int copy = 0; copy < 2; copy++)
    {
        found[copy] = read_copy(file, copy);
        sequence[copy] = record.header.sequence;
        if (found[copy] != COPY_OK)
            continue;
        if (files[file].state == SAVE_OK && (int32_t)(sequence[copy] - sequence[0]) < 0)
            continue;
        if (file < SAVE_SLOTS && !clean_hero(&record.hero))
        {
            found[copy] = COPY_BAD;
            continue;
        }
        if (file < SAVE_SLOTS)
            heroes[file] = record.hero;
        else
        {
            chest = record.chest;
            clean_items(chest.items, CHEST_SIZE);
        }
        files[file].state = SAVE_OK;
        files[file].sequence = sequence[copy];
        files[file].next = !copy;
    }
    if (found[0] == COPY_NEWER || found[1] == COPY_NEWER)
        files[file].state = SAVE_NEWER;
    else if (files[file].state != SAVE_OK && (found[0] == COPY_BAD || found[1] == COPY_BAD))
        files[file].state = SAVE_BROKEN;
    // Törölni nem lehet, ezért a mindkét példányában sérült láda üresen indul.
    if (file == CHEST && files[file].state == SAVE_BROKEN)
        files[file].state = SAVE_EMPTY;
    if (file < SAVE_SLOTS && files[file].state >= SAVE_BROKEN)
    {
        memset(&heroes[file], 0, sizeof(heroes[file]));
        memcpy(heroes[file].name, files[file].state == SAVE_NEWER ? "Idegen\0" : "Romlott", NAME_MAX_LEN);
    }
}

bool save_open(const char *where)
{
    memset(files, 0, sizeof(files));
    memset(heroes, 0, sizeof(heroes));
    memset(&chest, 0, sizeof(chest));
    ready = false;
    if (!where || strlen(where) >= sizeof(folder))
        return false;
    strcpy(folder, where);
    struct stat info;
    if (mkdir(folder, 0777) && (stat(folder, &info) || !S_ISDIR(info.st_mode)))
        return false;
    for (int file = 0; file < FILES; file++)
        load(file);
    ready = true;
    return true;
}

bool save_ready(void) { return ready; }

SaveState save_state(int slot)
{
    return slot < 0 || slot >= SAVE_SLOTS ? SAVE_EMPTY : files[slot].state;
}

const SaveHero *save_hero(int slot) { return &heroes[slot]; }

int save_count(void)
{
    int n = 0;
    for (int i = 0; i < SAVE_SLOTS; i++)
        n += files[i].state != SAVE_EMPTY;
    return n;
}

int save_free(void)
{
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (files[i].state == SAVE_EMPTY)
            return i;
    return -1;
}

// --- Kiírás ------------------------------------------------------------------

static bool store(int file, const void *body)
{
    if (files[file].state >= SAVE_BROKEN)
        return false;
    files[file].state = SAVE_OK;
    if (!ready)
        return false;
    int size = body_size(file);
    memset(&record, 0, sizeof(record));
    record.header = (Header){ MAGIC, SAVE_VERSION, size, files[file].sequence + 1, 0 };
    memcpy(record.bytes, body, size);
    record.header.crc = sum(&record);

    char path[96];
    path_of(path, sizeof(path), file, files[file].next);
    // A meglévő fájl helyére írunk: ilyenkor a kártya foglaltsági táblája nem
    // változik, ezért gyorsabb, és áramszünetkor sem sérülhet.
    FILE *f = fopen(path, "r+b");
    if (!f)
        f = fopen(path, "w+b");
    if (!f)
        return false;
    size += sizeof(Header);
    bool ok = fwrite(&record, 1, size, f) == (size_t)size;
    ok = !fclose(f) && ok;
    if (!ok)
        return false; // Ugyanezt a példányt írjuk újra, a másik ép
    files[file].sequence++;
    files[file].next = !files[file].next;
    return true;
}

bool save_write(int slot, const SaveHero *hero)
{
    if (slot < 0 || slot >= SAVE_SLOTS || files[slot].state >= SAVE_BROKEN)
        return false;
    heroes[slot] = *hero;
    return store(slot, hero);
}

bool save_delete(int slot)
{
    if (slot < 0 || slot >= SAVE_SLOTS)
        return false;
    bool ok = true;
    // Előbb a régebbi példány, hogy félbeszakítva ne egy korábbi állapot térjen vissza.
    for (int k = 0; ready && k < 2; k++)
    {
        char path[96];
        path_of(path, sizeof(path), slot, k ? !files[slot].next : files[slot].next);
        if (remove(path) && errno != ENOENT)
            ok = false;
    }
    if (!ok)
        return false;
    memset(&files[slot], 0, sizeof(files[slot]));
    memset(&heroes[slot], 0, sizeof(heroes[slot]));
    return true;
}

Item *save_chest(void) { return chest.items; }
uint8_t *save_chest_art(int index) { return chest.art[index]; }
bool save_chest_ok(void) { return files[CHEST].state < SAVE_BROKEN; }
bool save_chest_write(void) { return store(CHEST, &chest); }

void save_new(SaveHero *h, const char name[NAME_MAX_LEN], int class_id, int weapon, const KoboldLook *look)
{
    memset(h, 0, sizeof(*h));
    memcpy(h->name, name, NAME_MAX_LEN);
    h->look = *look;
    look_clean(&h->look);
    h->style = LOOK_CHOSEN;
    paint_starter(&h->paint);
    h->bag_size = 20;
    h->carry = carry_new(class_id, 1);
    h->carry.breed = look_breed(&h->look);
    h->carry.potions = 3;
    h->carry.garas = START_GARAS;
    give(&h->equipment[SLOT_WEAPON], weapon, RARITY_COMMON);
    give(&h->equipment[SLOT_BODY], starter(class_id, SLOT_BODY), RARITY_COMMON);
    give(&h->equipment[SLOT_LEGS], starter(class_id, SLOT_LEGS), RARITY_COMMON);
    // Az értékük a régi, de csak rongynak látszanak.
    h->equipment[SLOT_BODY].affixes[EXTRA_SEED].extra = SEED_RAG;
    h->equipment[SLOT_LEGS].affixes[EXTRA_SEED].extra = SEED_RAG;
}
