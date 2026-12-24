// Robotjátékos: az igazi játékot futtatja a saját gépen, a képernyők, a hang és a rádió
// nélkül, véletlen gombokkal és érintésekkel. Azt keresi, mitől fagy le vagy ragad be.
//   robot mag képkockák mappa [kép minden ennyiedik kockánál]
//   robot mag képkockák mappa kép kuld honnan lépés   A küldetéseket járja végig, lásd quester.c

#include "../../source/explore.c"
#include "overlay.h"
#include "ui.h"

#include <stdlib.h>

#include "journal.h"
#include "save.h"

extern bool preview_blind;

static unsigned seed;
static int limit, clock_now, picture;
static const char *folder;
static uint32_t keys, before;
static touchPosition finger;

static int dice(int n)
{
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 8) % (unsigned)n);
}

// --- Pótlékok ---------------------------------------------------------------

static void grow(int slot);
bool disk_open(void)
{
    bool ok = save_open(folder);
    static SaveHero hero;
    for (int slot = save_count(); slot < SAVE_SLOTS; slot++) // Mindegyik helyen más kaszt áll
    {
        Rng rng;
        rng_init(&rng, dice(1 << 20) + 1);
        KoboldLook look = look_random(&rng);
        int kind = content_classes[(slot + seed) % content_class_count].id;
        save_new(&hero, "Robot\0\0", kind, arena_weapon(kind, dice(2)), &look);
        save_write(slot, &hero);
        grow(slot);
    }
    return ok;
}
void vblank_init(void) { }
void vblank_hold(void) { }
void vblank_release(void) { minimap_commit(); map_pins_commit(); gfx_paint_upload(); nameplate_upload(); }
void sfx_init(void) { }
void sfx_play(SfxId id, int32_t distance) { (void)distance; if ((unsigned)id >= SFX_COUNT) abort(); }
void sfx_sing(int beat) { (void)beat; }
void music_init(void) { }
void music_update(SongId song, bool night, int volume) { (void)song; (void)night; (void)volume; }
void voice_say(const char *who, const char *text) { if (!who || !text || !*text) abort(); }
void voice_hush(void) { }
void voice_update(void) { }

void scanKeys(void) { }
uint32_t keysHeld(void) { return keys; }
uint32_t keysDown(void) { return keys & ~before; }
void touchRead(touchPosition *out) { *out = finger; }

// --- A robot ----------------------------------------------------------------

static void press(uint32_t k) { keys = k; }

static void tap(int x, int y)
{
    keys = KEY_TOUCH;
    finger.px = x;
    finger.py = y;
}

static bool inside_world(int x, int z) { return x >= 0 && z >= 0 && x < REGION_WIDTH && z < WORLD_END; }

// Valahová a világban: lakóhoz, küldetés helyére, kapuhoz vagy vaktában.
static void wander(void)
{
    Hero *h = &heroes[local];
    int x, z;
    switch (dice(4))
    {
        case 0:
        {
            const Quest *q = quest_at(dice(quest_count));
            quest_spot(q, 0, &x, &z);
            break;
        }
        case 1:
        {
            const Quest *q = quest_at(dice(quest_count));
            const Npc *npc = town_find(q->giver);
            if (!npc)
                abort();
            x = npc->x, z = npc->z + 1;
            break;
        }
        case 2:
        {
            const Passage *g = &gates[dice(gate_count)];
            x = g->x, z = g->z;
            break;
        }
        default:
        {
            const Settlement *s = &settlements[dice(settlement_count)];
            x = s->x + dice(60) - 30, z = s->z + dice(60) - 30;
        }
    }
    if (inside_world(x, z))
        jump(h, x, z);
}

static void grow(int slot)
{
    static const uint8_t levels[] = { 1, 5, 12, 20, 30, 40, 50 };
    SaveHero hero = *save_hero(slot);
    hero.carry.level = levels[dice(7)];
    if (dice(2))
    {
        hero.craft.prof = 1 + dice(6);
        hero.craft.skill = 1 + dice(300);
        hero.craft.rank = (hero.craft.skill - 1) / RANK_STEP;
        hero.craft.known = 0xffff;
        for (int i = 1; i < MAT_END; i++)
            hero.craft.mats[i] = dice(40);
    }
    hero.mounts = hero.pets = 0xfe;
    hero.chips = dice(5000);
    for (int i = hero.bag_size; i-- > 4;)
        if (!hero.bag[i].base_id)
        {
            static Rng rng;
            rng_init(&rng, dice(1 << 20) + 1);
            loot_roll(&rng, content_mob(MOB_WOLF), hero.carry.level, hero.carry.class_id, &hero.bag[i]);
        }
    save_write(slot, &hero);
}

#include "quester.c"

static void think(void)
{
    static int hold;
    if (quester_on)
    {
        quester_think();
        return;
    }
    if (hold > 0)
    {
        hold--;
        return;
    }
    hold = dice(3);
    if (scene != PLAY)
    {
        if (scene == CAMP && !dice(3))
            grow(campfire_slot());
        switch (dice(6))
        {
            case 0: case 1: press(KEY_A); break;
            case 2: tap(dice(256), dice(150)); break;
            case 3: press(1u << (4 + dice(4))); break;
            case 4: tap(128, 175); break;
            default: press(0);
        }
        if (scene == LOBBY && !dice(3))
            press(KEY_B);
        return;
    }
    int roll = dice(100);
    if (roll < 22) press(KEY_A);
    else if (roll < 28) press(KEY_B);
    else if (roll < 31) press(KEY_X);
    else if (roll < 34) press(KEY_Y);
    else if (roll < 35) press(KEY_SELECT);
    else if (roll < 36 && !dice(8)) press(KEY_START);
    else if (roll < 60) tap(dice(256), dice(192));
    else if (roll < 75) { press(1u << (4 + dice(4)) | (dice(3) ? 0 : KEY_A)); hold = dice(40); }
    else if (roll < 78) { press(KEY_A); hold = 60 + dice(40); }
    else if (roll < 80) press(KEY_L << 0 | KEY_SELECT);
    else press(0);
    if (!dice(260))
        wander();
}

static int crowded;
static void check(void)
{
    if (scene != PLAY)
        return;
    const Hero *h = &heroes[local];
    if (!inside_world(h->x >> 12, h->z >> 12))
    {
        printf("KINT A VILÁGBÓL %d %d\n", h->x >> 12, h->z >> 12);
        abort();
    }
    // Egy-két zsúfolt kép belefér, amíg a távoli tárgyak visszavesznek. A tartós nem.
    crowded = gfx_count > 2048 ? crowded + 1 : 0;
    if (crowded == 60) // A következő képet tényleg megrajzolja, és megszámolja, mi látszik
        printf("SOK LAP %d itt: %d %d\n", gfx_count, h->x >> 12, h->z >> 12);
    if (crowded == 61)
        printf("LÁTSZIK %d itt: %d %d\n", preview_polygons, h->x >> 12, h->z >> 12);
}

void preview_overlay(void);
void cothread_yield_irq(int irq)
{
    (void)irq;
    check();
    if (picture && clock_now && clock_now % picture == 0)
    {
        char path[200];
        snprintf(path, sizeof(path), "%s/%06d_fent.ppm", folder, clock_now);
        preview_overlay();
        preview_save(path);
        snprintf(path, sizeof(path), "%s/%06d_lent.ppm", folder, clock_now);
        preview_save_sub(path);
    }
    if (++clock_now >= limit)
    {
        printf("Kész: mag %u, %d képkocka, szint %d\n", seed, clock_now, heroes[local].progress.level);
        exit(0);
    }
    preview_blind = crowded != 60 && (!picture || clock_now % picture);
    preview_clear(256, 192, 0x9AB4D8);
    before = keys;
    think();
}

int main(int count, char **words)
{
    seed = count > 1 ? atoi(words[1]) : 1;
    limit = count > 2 ? atoi(words[2]) : 3000;
    folder = count > 3 ? words[3] : ".";
    picture = count > 4 ? atoi(words[4]) : 0;
    if (count > 7)
        quester_start(atoi(words[6]), atoi(words[7]));
    setvbuf(stdout, NULL, _IOLBF, 0);
    preview_blind = true;
    preview_clear(256, 192, 0);
    panel_init();
    menu_colors();
    if (!gfx_init())
        return 1;
    overlay_init();
    explore_run();
}
