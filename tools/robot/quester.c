// A küldetésrobot: mindegyik küldetést az igazi gombokkal veszi fel, csinálja meg és
// adja le. Az utat átugorja, sebezhetetlen, és egy ütéssel öl: azt nézi, hogy a feladat
// érthető és elvégezhető-e, nem azt, hogy nehéz-e. A robot.c része.

enum { TAKING, DOING, CLAIMING };
static struct
{
    const Quest *q;
    int index, last, step, phase, clock, idle, fails, played, beats;
    const char *trouble;
} job;

static bool quester_on;

static NetParty *host(void) { return (NetParty *)net_party(); } // A view az első mezője

static void trouble(const char *what)
{
    int x = heroes[local].x >> 12, z = heroes[local].z >> 12;
    printf("BAJ %d \"%s\" (%s, fajta %d): %s itt: %d %d\n", job.q->id, job.q->title, job.q->giver, job.q->kind, what, x, z);
}

#include "bag.h"
#include "craft_work.h"

// KARRIER=<kaszt>: egyetlen kobold első szintről, csalás nélkül: igazi életerő és ütések, a
// legalacsonyabb szintű elérhető küldetéssel. A jobb tárgyat felveszi, a pontjait elkölti.
static struct { int on, falls, down, start, quests, skipped[32]; } career;

static void career_next(void)
{
    const Progress *g = &host()->view.rewards[local].progress;
    if (job.q)
        printf("KARRIER %3d. %d \"%s\" ajánlott %d: szint %d, xp %u, garas %d, napló %d, %d mp, esés %d\n", ++career.quests, job.q->id, job.q->title, job.q->level,
               g->level, (unsigned)g->xp, (int)host()->view.rewards[local].garas, journal_used(&journal_mine), (clock_now - career.start) / 60, career.falls);
    if (career.quests % 10 == 9)
    {
        const Hero *me = &heroes[local];
        const int *v = host()->heroes[local].stats.value;
        printf("ALKAT szint %d erő %d ügy %d ért %d áll %d támadás %d páncél %d krit %d élet %d mana %d |", g->level, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
        for (int i = 0; i < SLOT_COUNT; i++)
            if (me->equipment[i].base_id)
                printf(" %s(%d)", content_item(me->equipment[i].base_id)->name, me->equipment[i].level);
        printf(" | képesség:");
        for (int i = 0; i < SKILL_SLOTS; i++)
            if (me->skills.id[i])
                printf(" %s", content_skill(me->skills.id[i])->name);
        puts("");
    }
    const Quest *best = NULL;
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        if (journal_offered(&journal_mine, q->id, g->level) && !(career.skipped[q->id / 32] >> q->id % 32 & 1) && (!best || q->level < best->level))
            best = q;
    }
    for (int i = 0; i < LOG_ROOM; i++) // Amit közben elvállalt, azt előbb megcsinálja
    {
        const Quest *q = quest_def(journal_mine.log[i].id);
        if (q && !(career.skipped[q->id / 32] >> q->id % 32 & 1) && (!best || q->level <= best->level))
            best = q;
    }
    if (!best)
    {
        printf("Kész: %d képkocka, szint %d, nincs több küldetés\n", clock_now, g->level);
        exit(0);
    }
    job.q = best;
    career.skipped[best->id / 32] |= 1u << best->id % 32;
    job.phase = TAKING;
    job.clock = job.idle = job.played = 0;
    career.start = clock_now;
    career.falls = 0;
    NetReward *r = &host()->view.rewards[local]; // Útközben feltölti az italát
    while (r->potions < DRINK_MAX && r->garas >= DRINK_PRICE)
        r->potions++, r->garas -= DRINK_PRICE;
}

// Mint egy játékos: a támadás többet ér egy kis mananál. Csak a tisztán jobbat felvéve
// a 31. szinten is az első buzogányával járna.
static bool worth(const Hero *h, const Item *item)
{
    BagVerdict v = bag_verdict(h, item);
    if (v != BAG_MIXED)
        return v == BAG_BETTER;
    const Item *worn = &h->equipment[content_item(item->base_id)->slot];
    if (content_item(item->base_id)->slot == SLOT_WEAPON && worn->base_id && weapon_family(worn->base_id) != weapon_family(item->base_id))
    {
        int was = weapon_family(worn->base_id);
        if (was == ITEM_BOW || was == ITEM_STAFF || was == ITEM_WAND)
            return false;
    }
    static const uint8_t weight[STAT_COUNT] = { [STAT_ATTACK] = 3, [STAT_ARMOR] = 1, [STAT_HP] = 2 };
    const int *mine = host()->heroes[local].stats.value;
    int gain = 0;
    for (int i = 0; i < STAT_COUNT; i++)
        gain += bag_versus(h, item, i) * 1000 / (mine[i] > 0 ? mine[i] : 1) * weight[i];
    return gain > 0;
}

static void career_care(Hero *h, Fighter *f)
{
    bool down = f->hp <= 0;
    career.falls += down && !career.down;
    if (down && !career.down)
    {
        const HostPacket *v = net_party();
        printf("  elesett %d,%d, élet %d, ellenfelei:", h->x >> 12, h->z >> 12, f->stats.value[STAT_HP]);
        for (int i = 0; i < MOB_COUNT; i++)
            if (v->mobs[i].hp && v->mobs[i].state & MOB_ANGRY && !fx_beyond(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z, FX(12)))
                printf(" %s(%d. szint, %d élet)", content_mob(mob_base(v->mobs[i].kind))->name, mob_level(&v->mobs[i]), v->mobs[i].hp);
        puts("");
    }
    career.down = down;
    if (clock_now % 60)
        return;
    for (int i = 0; i < BAG_MAX; i++)
        if (h->bag[i].base_id && hero_can_wear(h, &h->bag[i]) && worth(h, &h->bag[i]))
        {
            int slot = content_item(h->bag[i].base_id)->slot;
            Item old = h->equipment[slot];
            h->equipment[slot] = h->bag[i];
            h->bag[i] = old;
            net_gear(h->equipment, true);
            panel_changed();
            break;
        }
    int full = 0;
    for (int i = 0; i < BAG_MAX; i++)
        full += h->bag[i].base_id != 0;
    if (full > BAG_MAX / 2 || !craft_bag_room) // Ami nem jobb, azt eladja
    {
        for (int i = 0; i < BAG_MAX; i++)
            if (h->bag[i].base_id && !worth(h, &h->bag[i]))
                h->bag[i] = (Item){ 0 };
        // Csupa olyan holmi maradt, amit nem vehet fel: a játékos is kidobna egyet, hogy a jutalom beférjen.
        if (craft_free_slot(h) < 0)
            h->bag[0] = (Item){ 0 };
        net_gear(h->equipment, true);
        panel_changed();
    }
    NetParty *p = host();
    for (int node = 0; node < TREE_NODES; node++)
        if (skill_can_learn(&p->books[local], &p->view.rewards[local].progress, node) && !party_in_fight(p, local))
        {
            const SkillDef *k = tree_skill(p->view.rewards[local].progress.class_id, node);
            skill_learn(&p->books[local], &p->view.rewards[local].progress, node);
            for (int b = 0; k && b < SKILL_SLOTS && tree_rank(&p->books[local], node) == 1; b++)
                if (!p->bars[local].id[b])
                {
                    skillbar_equip(&p->bars[local], &p->books[local], p->view.rewards[local].progress.class_id, b, k->id);
                    break;
                }
            break;
        }
}

static void quester_next(void)
{
    if (career.on && job.q)
    {
        career_next();
        return;
    }
    static SaveHero hero;
    if (job.index >= job.last)
    {
        printf("Kész: %d képkocka\n", clock_now);
        exit(0);
    }
    const char *only = getenv("KULD_ID"); // Csak ezt az egyet
    while (only && job.index < job.last - 1 && quest_at(job.index)->id != atoi(only))
        job.index++;
    const Quest *q = quest_at(job.index);
    job.index += job.step;
    job.q = q;
    job.phase = TAKING;
    job.clock = job.idle = job.played = 0;
    Rng rng;
    rng_init(&rng, q->id);
    KoboldLook look = look_random(&rng);
    int kind = career.on ? career.on : quest_class(q->id) ? quest_class(q->id) : content_classes[q->id % content_class_count].id;
    save_new(&hero, "Robot\0\0", kind, arena_weapon(kind, 0), &look);
    hero.carry.level = career.on ? 1 : fx_clamp(q->level, 1, 50);
    for (int i = 0; i < quest_count && !career.on; i++)
        hero.journal.done[quest_at(i)->id / 32] |= 1u << quest_at(i)->id % 32;
    for (int id = q->id, more = !career.on; more;) // Ami erre épül, még nincs kész
    {
        more = 0;
        hero.journal.done[id / 32] &= ~(1u << id % 32);
        for (int i = 0; i < quest_count; i++)
            if (quest_at(i)->after == id)
                id = quest_at(i)->id, more = 1, i = quest_count;
    }
    if (!career.on)
        hero.renown.paid = ~0;
    hero.prefs.tips = ~0;
    save_write(0, &hero);
    if (scene == PLAY)
        net_leave();
    go(CAMP);
    campfire_open(0);
    multiplayer = side > 0;
    set_out();
}

static void stand(int x, int z)
{
    if (heroes[local].x >> 12 != x || heroes[local].z >> 12 != z)
        jump(&heroes[local], x, z);
}

// A lakó mellé, arra az oldalára, ahol hely is van.
static void stand_by(const Npc *npc)
{
    static const int8_t sides[4][2] = { { 0, 1 }, { 1, 0 }, { -1, 0 }, { 0, -1 } };
    int k = 0;
    world_stream(npc->x * FX_ONE, npc->z * FX_ONE, WORLD_ALL);
    while (k < 3 && !world_free(npc->x * FX_ONE + FX(0.5) + sides[k][0] * FX(1.2), npc->z * FX_ONE + FX(0.5) + sides[k][1] * FX(1.2), FX(0.3)))
        k++;
    stand(npc->x + sides[k][0], npc->z + sides[k][1]);
}

// Minden n. képkockán egy A nyomás
static void tick(int n) { press(clock_now % n ? 0 : KEY_A); }

// Aki tud játszani: iszik, ha fogy az élete, kigurul a jelzett csapás elől, és használja a képességeit.
static bool skilled(const ArenaMob *m, int far)
{
    static const uint8_t spots[PREF_PLACES][2] = { { 28, 20 }, { 228, 20 }, { 28, 75 }, { 228, 75 }, { 28, 122 }, { 228, 122 } };
    Hero *h = &heroes[local];
    NetParty *p = host();
    const Fighter *f = &p->heroes[local];
    NetReward *r = &p->view.rewards[local];
    static int wait, aim;
    if (aim)
    {
        aim = 0;
        tap(128, 60);
        return true;
    }
    if (wait > 0 && wait--)
        return false;
    bool thirsty = f->hp * 2 < f->stats.value[STAT_HP] && r->potions && !r->potion_wait;
    for (int i = 0; i < PREF_PLACES; i++)
    {
        int what = prefs_place(i);
        const SkillDef *k = what >= PUT_SKILL && what < PUT_SKILL + 4 ? content_skill(h->skills.id[what - PUT_SKILL]) : NULL;
        if (what == PUT_POTION ? !thirsty : thirsty || !k || h->skills.cooldown[what - PUT_SKILL] || f->mana < skill_mana_cost(k, f))
            continue;
        wait = 20;
        aim = k && k->target == TARGET_GROUND;
        tap(spots[i][0], spots[i][1]);
        return true;
    }
    if (m->warning && m->warning < 14 && far < FX(4) && !h->pose.roll)
    {
        wait = 10;
        press(KEY_Y | (clock_now & 64 ? KEY_LEFT : KEY_RIGHT));
        return true;
    }
    return false;
}

// Aki a feladathoz kell, vagy aki ránk támad. Igaz, ha van kit ütni.
static bool tough; // Rendes életerővel: így a főellenségek trükkjei is sorra kerülnek
// A dungeonben a következő be nem járt terem felé visz, a rajzolt úton. Hamis, ha nincs hova.
#define SPAN DELVE_SIZE
static struct { int hall, room, wait, renew; uint16_t tried; } way;

static bool open_way(int hall, int room)
{
    for (int k = room; k; k = delve_room(hall, k)->from)
        if (delve_room(hall, k)->key && !(net_party()->live.delve.open >> k & 1))
            return false;
    return true;
}

// Szélességi keresés a cél felől: a játékos mezőjéről a harmadik lépés iránya.
static bool solid(int x, int z)
{
    return delve_cell(x, z).prop != PROP_NONE || delve_shut(x, z);
}

// room: ennyi mezőre marad a falaktól és a tárgyaktól
static bool step_by(const Hero *h, int tx, int tz, int *nx, int *nz, int room)
{
    static uint16_t far[SPAN * SPAN], queue[SPAN * SPAN];
    int hall = delve_hall(h->x >> 12, h->z >> 12), x0 = hall * HALL_PITCH, z0 = HALL_TOP, head = 0, tail = 0;
    memset(far, 0xff, sizeof(far));
    if ((unsigned)(tx - x0) >= SPAN || (unsigned)(tz - z0) >= SPAN)
        return false;
    queue[tail++] = (tz - z0) * SPAN + tx - x0;
    far[queue[0]] = 0;
    while (head < tail)
    {
        int at = queue[head++];
        for (int k = 0; k < 4; k++)
        {
            int x = at % SPAN + (k == 0) - (k == 1), z = at / SPAN + (k == 2) - (k == 3), to = z * SPAN + x;
            if ((unsigned)x >= SPAN || (unsigned)z >= SPAN || far[to] != 0xffff)
                continue;
            bool shut = false, near = abs(x + x0 - (h->x >> 12)) + abs(z + z0 - (h->z >> 12)) < 3;
            for (int a = near ? 0 : -room; a <= (near ? 0 : room) && !shut; a++)
                for (int b = near ? 0 : -room; b <= (near ? 0 : room); b++)
                    shut |= solid(x + x0 + a, z + z0 + b);
            if (shut && !(near && x + x0 == h->x >> 12 && z + z0 == h->z >> 12))
                continue;
            far[to] = far[at] + 1 ;
            queue[tail++] = to;
        }
    }
    int x = (h->x >> 12) - x0, z = (h->z >> 12) - z0;
    if ((unsigned)x >= SPAN || (unsigned)z >= SPAN || far[z * SPAN + x] == 0xffff)
        return false;
    for (int n = 0; n < 3 && far[z * SPAN + x]; n++)
        for (int k = 0; k < 4; k++)
        {
            int a = x + (k == 0) - (k == 1), b = z + (k == 2) - (k == 3);
            if ((unsigned)a < SPAN && (unsigned)b < SPAN && far[b * SPAN + a] < far[z * SPAN + x])
            {
                x = a, z = b;
                break;
            }
        }
    *nx = x + x0;
    *nz = z + z0;
    return true;
}

static bool step_to(const Hero *h, int tx, int tz, int *nx, int *nz)
{
    return step_by(h, tx, tz, nx, nz, 1) || step_by(h, tx, tz, nx, nz, 0);
}

static bool delve_go(Hero *h)
{
    const DelveView *d = &net_party()->live.delve;
    if (choice_shown() || town_talking() || quest_game_shown()) // Ami nyitva maradt, azt előbb becsukja
    {
        press(clock_now % 10 ? 0 : KEY_B);
        return true;
    }
    int hall = delve_hall(h->x >> 12, h->z >> 12);
    if (hall < 0 || d->hall != hall + 1)
        return true; // A gazda még nem látta, hogy beléptem
    if (way.hall != hall + 1 || (way.room && !open_way(hall, way.room)))
        way.hall = hall + 1, way.room = 0, way.tried = 1, way.wait = 0;
    if (!way.room)
    {
        const DelveRoom *r;
        for (int i = 1; (r = delve_room(hall, i)); i++)
        {
            if (r->key == DELVE_CRACK && !(d->open >> i & 1) && open_way(hall, r->from) && !(d->looted >> i & 1) && !(way.tried >> i & 1))
            {
                // Titkos terem: a fal elé áll, és áttöri.
                int x, z;
                bool across;
                delve_gate(hall, i, &x, &z, &across);
                way.tried |= 1 << i;
                net_craft_action(DELVE, DELVE_BREAK, i);
                printf("  repedt fal: %d/%d itt %d %d\n", hall, i, x, z);
            }
            if (!(way.tried >> i & 1) && open_way(hall, i))
            {
                way.room = i;
                way.wait = 0;
                break;
            }
        }
        if (!way.room)
        {
            int next = delve_next(hall);
            if (next < 0)
                return !(d->state[hall] & DELVE_WON);
            way.room = next; // Valami még él ott
        }
    }
    int tx, tz, nx, nz;
    delve_center(hall, way.room, &tx, &tz);
    if (!fx_beyond(h->x - tx * FX_ONE, h->z - tz * FX_ONE, FX(1.6)))
    {
        const DelveRoom *r = delve_room(hall, way.room);
        if (delve_has_chest(r) && !(d->looted >> way.room & 1) && way.wait == 30)
            net_craft_action(DELVE, DELVE_CHEST, way.room);
        if (++way.wait > 90)
            way.tried |= 1 << way.room, way.room = 0;
        press(0);
        return true;
    }
    if (!career.on)
    {
        jump(h, tx, tz);
        return true;
    }
    if (!step_to(h, tx, tz, &nx, &nz))
    {
        way.tried |= 1 << way.room, way.room = 0;
        press(0);
        return true;
    }
    h->yaw = camera.yaw = fx_heading(nx * FX_ONE + FX_ONE / 2 - h->x, nz * FX_ONE + FX_ONE / 2 - h->z);
    press(KEY_UP);
    return true;
}

static bool fight(bool any)
{
    Hero *h = &heroes[local];
    NetParty *p = host();
    int found = -1, best = FX(14);
    for (int i = 0; i < MOB_COUNT; i++)
    {
        ArenaMob *m = &p->view.mobs[i];
        if (!m->hp || mafia_peace(&p->view.live.mafia, i)) // A békés bandát nem fogja az ütés
            continue;
        if (in_hall(h->z >> 12) && !delve_clear(h->x >> 8, h->z >> 8, m->x, m->y)) // Falon és kapun át nem
            continue;
        bool wanted = any || m->state & MOB_ANGRY || (job.q && mob_base(m->kind) == job.q->mob);
        int far = fx_length(m->x * 256 - h->x, m->y * 256 - h->z);
        if (wanted && far < best)
            best = far, found = i;
    }
    if (found < 0)
        return false;
    ArenaMob *m = &p->view.mobs[found];
    if (best < FX(3) && m->hp > 1 && !tough && !career.on)
        m->hp = p->enemy[found].hp = 1;
    static int side, turns; // Nem a clock_now: annak a többszörösét átlépheti, és egy tárgynak feszülve ragadna
    int family = weapon_family(h->equipment[SLOT_WEAPON].base_id);
    bool shooter = career.on && (family == ITEM_BOW || family == ITEM_STAFF || family == ITEM_WAND); // Ő távolról lő, és nem várja be
    if (best > (shooter ? FX(7) : FX(5)) || ++turns % (h->pose.swimming ? 15 : 75) == 0) // Különben megvárja, amíg odaér
    {
        // Mindig más oldalról: fa vagy víz ne legyen köztük
        side++;
        int32_t from_x = h->x, from_z = h->z;
        bool delved = in_hall(h->z >> 12);
        h->x = m->x * 256 + sinLerp(side * 4096 & 32767) * (shooter ? 50 : 11) / 10;
        h->z = m->y * 256 + cosLerp(side * 4096 & 32767) * (shooter ? 50 : 11) / 10;
        world_stream(h->x, h->z, WORLD_ALL);
        world_push_out(&h->x, &h->z, FX(0.25));
        if (delved && (!in_hall(h->z >> 12) || solid(h->x >> 12, h->z >> 12) || !delve_clear(from_x >> 8, from_z >> 8, h->x >> 8, h->z >> 8))) // Falon át nem
            h->x = from_x, h->z = from_z;
        h->y = world_floor(h->x, h->z, h->y + FX_ONE);
    }
    h->yaw = camera.yaw = fx_heading(m->x * 256 - h->x, m->y * 256 - h->z);
    if (getenv("KULD_HARC") && clock_now % 30 == 0)
        printf("  cel %d fajta %d allapot %d agy %d hp %d/%d tav %d.%02d blokk %d proba %d kerul %d lendul %d jelez %d uszik %d talaj %d/%d tolt %d hu %d, enyem %d %d az ove %d %d\n", found, m->kind, m->state, p->minds[found].state, m->hp, p->enemy[found].hp,
               best >> 12, (best & 4095) * 100 >> 12, p->minds[found].blocked, p->minds[found].tries, p->minds[found].detour, p->swing[found], m->warning, h->pose.swimming, world_ground(h->x >> 12, h->z >> 12), world_ground(m->x / 16, m->y / 16), h->pose.charge, p->cooldown[local], h->x / 256, h->z / 256, m->x, m->y);
    if (choice_shown())
    {
        press(clock_now % 10 ? 0 : KEY_B);
        return true;
    }
    // A Záróra szűkülő köre: a képernyő is kiírja, hogy középre kell állni.
    const TrickView *trick = &p->view.live.trick;
    if (career.on && trick->kind == TRICK_SHRINK && in_hall(h->z >> 12))
    {
        int mid_x, mid_z;
        delve_focus(&p->view, &mid_x, &mid_z);
        int32_t cx = mid_x * 256, cz = mid_z * 256;
        if (fx_beyond(h->x - cx, h->z - cz, FX(1.5)))
        {
            h->yaw = camera.yaw = fx_heading(cx - h->x, cz - h->z);
            press(KEY_UP);
            return true;
        }
    }
    if (career.on && skilled(m, best))
        return true;
    // Messzire csalva hazafutna, és meggyógyulna (camps.c, LEASH).
    bool near_home = fx_length(m->x - p->minds[found].home_x, m->y - p->minds[found].home_y) < 7 * 16;
    press((clock_now % 12 ? 0 : KEY_A) | (best > (shooter ? FX(5) : FX(1.5)) ? KEY_UP : shooter && best < FX(3.5) && near_home ? KEY_DOWN : 0)); // Hátralökték: visszasétál
    job.beats++;
    return true;
}

// GYALOG=1: ugrás helyett az arany nyomot követi, az igazi gombokkal és mozgással.
static void trace(void);

// A főboss után a tündérhez áll, és az A gombbal megy ki, ahogy egy játékos.
static bool fairy_out(Hero *h)
{
    static int tries;
    int x, z, hall = delve_hall(h->x >> 12, h->z >> 12);
    if (hall < 0 || net_party()->live.delve.hall != hall + 1 || !delve_fairy(hall, &x, &z))
    {
        if (tries)
            printf("  tündér: kivitt %d kocka alatt, itt %d %d\n", tries, h->x >> 12, h->z >> 12);
        tries = 0;
        return false;
    }
    if (++tries > 600)
    {
        if (tries == 601)
        {
            const HostPacket *v = net_party();
            trouble("a tündér nem vitt ki");
            for (int i = 0; i < MOB_COUNT; i++)
                if (v->mobs[i].hp && fx_length(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z) < FX(8))
                    printf("    ott van: %d fajta %d élet, állapot %d%s\n", v->mobs[i].kind, v->mobs[i].hp, v->mobs[i].state,
                           delve_clear(h->x >> 8, h->z >> 8, v->mobs[i].x, v->mobs[i].y) ? "" : ", fal mögött");
        }
        return false;
    }
    if (!delve_fairy_near(h, net_party())) // Ugyanonnan szólítja meg, ahonnan a játékos is tudja
    {
        printf("  tündér: %d %d, innen: %d %d\n", x, z, h->x >> 12, h->z >> 12);
        jump(h, x, z + 1);
    }
    press(tries % 10 ? 0 : choice_shown() || town_talking() ? KEY_B : KEY_A);
    return true;
}

static bool on_foot(int slot)
{
    static int asked = -2, wanted, best, since, still, waiting, brawl, spent;
    static int32_t was_x, was_z;
    static bool lost;
    Hero *h = &heroes[local];
    int x = h->x >> 12, z = h->z >> 12, tx, tz;
    if (!getenv("GYALOG") || town_talking() || quest_game_shown() || in_hall(z) || !town_goal(slot, x, z, &tx, &tz))
        return false;
    int now = (job.q->id * 4 + job.phase) * 8192 + (tx * 7 + tz) % 8192;
    if (asked != now)
    {
        asked = now;
        best = 1 << 30;
        since = waiting = brawl = spent = 0;
        lost = false;
    }
    if (lost)
        return false;
    if (indoor(z))
    {
        if (indoor(tz) && inner_gate(x, z) == inner_gate(tx, tz))
            return false;
        const Passage *g = &gates[inner_gate(x, z)]; // Kilép az ajtón
        jump(h, g->x, g->z + 1);
    }
    int gx = tx, gz = tz;
    if (indoor(tz))
        gx = gates[inner_gate(tx, tz)].x, gz = gates[inner_gate(tx, tz)].z;
    int round = job.q->kind == Q_PICK || job.q->kind == Q_DEFEND || job.q->kind == Q_SUMMON ? 16 : 6;
    if (abs(gx - x) <= round && abs(gz - z) <= round)
        return false;
    if (job.phase == DOING && (job.q->kind == Q_KILL || job.q->kind == Q_DROP || job.q->kind == Q_SKIN) && abs(gx - x) < 25 && abs(gz - z) < 25)
        return false;
    job.clock--;
    if (choice_shown() || tavern_shown() || casino_shown() || hall_gate_shown() || market_shown())
    {
        press(clock_now % 10 ? 0 : KEY_B);
        return true;
    }
    const TrailPoint *p;
    if (!trail_leads(tx, tz) || !trail_points(&p))
    {
        press(0);
        if (++waiting > 900)
        {
            trouble("gyalog: nincs nyom");
            lost = true;
        }
        return true;
    }
    waiting = 0;
    const Passage *g = trail_gate();
    if (g && !fx_beyond(g->x * FX_ONE + FX_ONE / 2 - h->x, g->z * FX_ONE + FX_ONE / 2 - h->z, FX(2)))
    {
        jump(h, g->tx, g->tz + 1);
        best = 1 << 30;
        since = -200; // A hossz csak később frissül
        return true;
    }
    if (since > 0 && best < 1 << 30 && trail_far() > best + 60) // Harc közben arrébb került: onnan méri újra, a spent így is megállítja
        best = trail_far(), since = 0;
    if (since >= 0 && trail_far() < best)
    {
        best = trail_far();
        since = 0;
    }
    for (int i = 0; i < MOB_COUNT; i++) // Aki fogva tartja a harcban, az nem elakadás
    {
        const ArenaMob *m = &net_party()->mobs[i];
        since -= since > 0 && m->hp && m->state & MOB_ANGRY && !fx_beyond(m->x * 256 - h->x, m->y * 256 - h->z, FX(8));
    }
    if (++since > 2500 || ++spent > 60000) // A második: a harc se tarthassa itt örökké
    {
        char what[120];
        snprintf(what, sizeof(what), "gyalog elakadt, cél %d %d, hátra %d (legjobb %d), pont %d,%d,", tx, tz, trail_far(), best, p->x >> 12, p->z >> 12);
        trouble(what);
        trace();
        lost = true;
        return false;
    }
    still = fx_beyond(h->x - was_x, h->z - was_z, 100) ? 0 : still + 1;
    was_x = h->x;
    was_z = h->z;
    if (still > 20)
    {
        wanted = 30, still = 0;
        brawl = 150; // Ha dühös szörny állja el az útját, visszaüt
        for (int i = 0; i < MOB_COUNT; i++) // Az úton álldogáló maffiát kikerüli: a nyom következő pontján folytatja
        {
            const ArenaMob *m = &net_party()->mobs[i];
            if (m->hp && !(m->state & MOB_ANGRY) && !fx_beyond(m->x * 256 - h->x, m->y * 256 - h->z, FX(0.7)) && !fx_beyond(p->x - h->x, p->z - h->z, FX(10)))
            {
                h->x = p->x, h->z = p->z;
                break;
            }
        }
        world_push_out(&h->x, &h->z, FX(0.25)); // A stand() falba is tehette
    }
    if (brawl > 0 && brawl-- && fight(false))
        return true;
    if (getenv("KULD_LEP") && since % 60 == 0)
        printf("  lép %d: %.1f,%.1f y%.1f úszik %d hátra %d pont %.1f,%.1f\n", since, h->x / 4096., h->z / 4096., h->y / 4096., h->pose.swimming, trail_far(), p->x / 4096., p->z / 4096.);
    camera.yaw = h->yaw = fx_heading(p->x - h->x, p->z - h->z);
    press(KEY_UP | (wanted > 0 ? since / 200 % 2 ? KEY_LEFT : KEY_RIGHT : 0));
    wanted--;
    return true;
}

static void quester_do(int slot)
{
    const Quest *q = job.q;
    Hero *h = &heroes[local];
    int x, z;
    int32_t px, pz;
    if (quest_game_shown())
    {
        // A kisjátékok megnyerhetőségét a quest_game_test nézi. Itt csak babrálja.
        if (++job.played < 300)
            drag();
        else
        {
            quest_game_close();
            quests_solve(slot);
            press(0);
        }
        return;
    }
    QuestBody body;
    if (quests_body(&body))
    {
        if (quests_threat(h) && fight(false))
            return;
        stand(body.x >> 12, body.z >> 12);
        tick(20);
        return;
    }
    if (q->hall)
    {
        const Passage *g = &gates[HALL_GATE + 2 * (q->hall - 1)];
        HallView *puzzle = &host()->view.hall;
        puzzle->done = puzzle->need; // A csarnokok fejtörőit a rules_test játssza végig
        if (!in_hall(h->z >> 12) && way.renew) // A kapuban vár, amíg a gazda látja, és a társai kijönnek
        {
            if (fx_beyond(h->x - g->x * FX_ONE, h->z - (g->z + 1) * FX_ONE, FX(2)))
                jump(h, g->x, g->z + 1);
            if (--way.renew == 30)
                net_craft_action(DELVE, DELVE_NEW, q->hall - 1);
            press(0);
        }
        else if (!in_hall(h->z >> 12))
            jump(h, g->tx, g->tz);
        else if (!fight(true) && !delve_go(h))
        {
            // Kitakarítva, és még kell valami: új menet a kapunál.
            printf("  új menet: %d. dungeon\n", q->hall - 1);
            way.renew = 90;
            jump(h, g->x, g->z + 1);
        }
        return;
    }
    if (q->kind != Q_PICK && quests_threat(h) && (fight(false) || fight(true)))
        return;
    switch (q->kind)
    {
        case Q_VISIT: case Q_TRAIL:
            quest_spot(q, journal_mine.log[slot].count, &x, &z);
            stand(x, z);
            press(0);
            break;
        case Q_KILL: case Q_DROP: case Q_SKIN:
            if (fight(false))
                break;
            if (!quests_goal(slot, &x, &z)) // Oda megy, ahová a játék vezeti
                break;
            if (prowl_wait(q)) // A felirat odébb küldi, amíg visszajönnek
            {
                if (abs((h->x >> 12) - x) < 40 && abs((h->z >> 12) - z) < 40)
                    jump(h, x + 45, z);
                static int waited;
                job.clock -= ++waited % 4 > 0; // A várakozás negyedannyit számít az időkorlátba
                press(0);
                break;
            }
            if (job.clock % 240 == 0) // Körbejár a táborban
                jump(h, x + (job.clock / 240 % 3 - 1) * 6, z + (job.clock / 720 % 3 - 1) * 6);
            press(0);
            break;
        case Q_PICK:
            if (!quests_hint(h) && quests_threat(h) && fight(true))
                break;
            for (int k = 0, there; (there = quests_item(slot, k, &px, &pz)) >= 0; k++)
                if (there)
                {
                    stand(px >> 12, pz >> 12);
                    if (quests_hint(h))
                        tick(16);
                    else if (!fight(true))
                        press(0);
                    break;
                }
            break;
        case Q_PLAY: case Q_DEFEND: case Q_SUMMON:
            if (journal_mine.log[slot].state & LOG_BUSY)
            {
                if (fight(false))
                    break;
                press(0);
                if (quests_astray(slot, h->x >> 12, h->z >> 12) && quests_place(slot, &px, &pz)) // A felirat visszahívja
                    jump(h, px >> 12, (pz >> 12) + 1);
                break;
            }
            if (!quests_place(slot, &px, &pz))
                break;
            if (fx_beyond(px - h->x, pz - h->z, FX(2)))
            {
                jump(h, px >> 12, (pz >> 12) + 1);
                job.idle = 0;
            }
            tick(20);
            break;
        case Q_ESCORT:
            if (!(journal_mine.log[slot].state & LOG_BUSY))
            {
                const Npc *npc = town_find(q->giver);
                stand_by(npc);
                press(clock_now % 20 ? 0 : KEY_B);
                job.idle = 0;
                break;
            }
            quest_spot(q, 0, &x, &z);
            if (job.idle++ == 60)
            {
                const Npc *npc = town_find(q->giver);
                jump(h, x + (npc->x - x) / 3, z + (npc->z - z) / 3);
            }
            else if (job.idle >= 400 && job.idle % 200 == 0) // Harc közben elsodródhat
                jump(h, x, z + 1);
            press(0);
            break;
        default: // Harci fogások: a robot nem ügyes, csak a számlálót nézi
            quests_note(q->kind);
            press(0);
    }
}

// KULD_LEP=1: a gyaloglás lépései. KULD_ID=370: csak az az egy küldetés, 0-tól 999-es lépéssel indítva. KULD_NYOM=1: másodpercenként kiírja, mit lát a robot.
static void trace(void)
{
    const Hero *h = &heroes[local];
    int slot = journal_slot(&journal_mine, job.q->id), angry = 0, near = 0, wanted = 0;
    const HostPacket *v = net_party();
    for (int i = 0; i < MOB_COUNT; i++)
        if (v->mobs[i].hp && fx_length(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z) < FX(14))
            near++, angry += !!(v->mobs[i].state & MOB_ANGRY), wanted += mob_base(v->mobs[i].kind) == job.q->mob;
    const char *a = quests_hint(h), *b = quest_work_hint(h);
    printf("%d/%d ablak %d %d,%d.%d naplo %d db %d/%d allapot %d beszel %d fenyeget %d harc %d kozel %d duhos %d kell %d attack %d | %s | %s\n", job.phase,
           job.clock, choice_shown() | tavern_shown() << 1 | casino_shown() << 2 | hall_gate_shown() << 3 | market_shown() << 4, h->x >> 12, h->z >> 12, (h->z & 4095) * 10 >> 12, slot, slot < 0 ? 0 : journal_mine.log[slot].count, job.q->count,
           slot < 0 ? 0 : journal_mine.log[slot].state, town_talking(), quests_threat(h), panel_fighting(), near, angry, wanted,
           h->pose.attack, a ? a : "-", b ? b : "-");
    const Npc *near_npc = town_near(h->x >> 12, h->z >> 12);
    printf("  lakó: %s, foglalt %d, táskahely %d, kapcsolat %d, hátas %d, repül %d, célpont %d, ablak %d, A-ra: %s\n", near_npc ? near_npc->name : "-", net_craft_busy(), craft_bag_room, net_state(),
           h->mount, h->aloft, locked, panel_chest(), offered(h, v) ? "felirat" : doors_here(h->x, h->z) ? "ajtó" : enemy_near(h) ? "ellenfél" : "-");
    int gx, gz;
    if (slot >= 0 && quests_goal(slot, &gx, &gz))
        printf("  cel %d,%d hirdetett ures tabor %d, maszk %x\n", gx, gz, v->camps.fallen, v->camps.mask);
    if (job.q->mob)
        for (int c = 0; c < camp_count(); c++)
            if (camp_at(c)->kind == job.q->mob && abs(camp_at(c)->x - (h->x >> 12)) < 40 && abs(camp_at(c)->z - (h->z >> 12)) < 40)
                printf("  tabor %d: %d,%d lakoi %d halott %x ora %d\n", c, camp_at(c)->x, camp_at(c)->z, camp_at(c)->count, host()->camps.dead[c], host()->camps.timer[c]);
    const WaveBrain *w = &host()->waves;
    for (int m = w->first; m < w->first + w->count; m++)
        printf("  hullam %d: fajta %d hp %d agy %d allapot %d hely %d,%d kapott %d\n", m, v->mobs[m].kind, v->mobs[m].hp, host()->minds[m].state, v->mobs[m].state, v->mobs[m].x / 16, v->mobs[m].y / 16, host()->minds[m].blocked);
}

static void lobby_think(void);

// Több konzolnál a gazda csak áll, és a csatlakozók küldetéseit teszi könnyűvé: mindenki
// sebezhetetlen, egy csatlakozó közelében egy ütés elég. Minden más a rádión át megy.
static void quester_host(void)
{
    if (scene == LOBBY)
    {
        lobby_think();
        return;
    }
    if (scene != PLAY)
    {
        if (scene == CAMP && !save_count())
        {
            press(clock_now % 8 ? 0 : KEY_B);
            return;
        }
        multiplayer = true;
        press(clock_now % 8 ? 0 : KEY_A);
        return;
    }
    NetParty *p = host();
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        p->heroes[i].hp = p->heroes[i].stats.value[STAT_HP];
    p->view.hall.done = p->view.hall.need;
    bool follow = in_hall(heroes[local].z >> 12); // Amíg valaki bent van, a gazda is ott marad
    for (int i = 1; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *guest = &p->view.players[i];
        if (!guest->id)
            continue;
        for (int m = 0; m < MOB_COUNT; m++)
            if (p->enemy[m].hp > 1 && abs(p->view.mobs[m].x - guest->x) < 48 && abs(p->view.mobs[m].y - guest->y) < 48)
                p->view.mobs[m].hp = p->enemy[m].hp = 1;
        follow &= habitat(guest->x / 16, guest->y / 16) != habitat(heroes[local].x >> 12, heroes[local].z >> 12);
        if (in_hall(guest->y / 16) && !in_hall(heroes[local].z >> 12)) // A csarnokba együtt mennek
            jump(&heroes[local], guest->x / 16, guest->y / 16);
        if (getenv("KULD_NYOM") && clock_now % 60 == 0 && i == 1)
        {
            printf("  gazda: dungeon %d hullam %d feladat %d/%d vegzett %x, bent", dungeon(p->area), p->view.wave, p->view.hall.done, p->view.hall.need, p->cleared);
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
                printf(" %d", p->view.players[k].id ? dungeon(habitat(p->view.players[k].x / 16, p->view.players[k].y / 16)) : -1);
            printf("\n");
            printf("  gazda: esemeny %d allapot %d hullam %d elso %d; hullam %d+%d kie %d, banda %d+3, helyek", p->view.live.happen.kind, p->view.live.happen.state, p->view.live.happen.wave, p->happen.first, p->waves.first, p->waves.count, p->waves.who, p->view.live.mafia.gang ? p->view.live.mafia.first : 0);
            for (int m = 0; m < CAMP_SLOTS; m++)
                printf(" %d:%d/%d/%d", p->camps.camp[m], p->view.mobs[m].kind, p->view.mobs[m].hp, p->minds[m].state);
            printf("\n");
        }
        if (getenv("KULD_NYOM") && clock_now % 60 == 0)
            for (int c = 0; c < camp_count(); c++)
                if (p->camps.dead[c] && abs(camp_at(c)->x - guest->x / 16) < 40 && abs(camp_at(c)->z - guest->y / 16) < 40)
                    printf("  gazda: ures tabor %d: %d,%d fajta %d lakoi %d halott %x ora %d, szorva %d\n", c, camp_at(c)->x, camp_at(c)->z,
                           camp_at(c)->kind, camp_at(c)->count, p->camps.dead[c], p->camps.timer[c], p->view.camps.fallen);
    }
    for (int i = 1; i < NET_MAX_PLAYERS && follow; i++)
        if (p->view.players[i].id)
        {
            jump(&heroes[local], p->view.players[i].x / 16, p->view.players[i].y / 16);
            break;
        }
    press(0);
}

static void quester_think(void)
{
    if (side == 1)
    {
        quester_host();
        return;
    }
    static int tracing = -1;
    if (tracing < 0)
        tracing = getenv("KULD_NYOM") != NULL;
    if (tracing && job.q && scene == PLAY && clock_now % 60 == 0)
        trace();
    Hero *h = &heroes[local];
    const Quest *q = job.q;
    if (q && scene == LOBBY)
    {
        lobby_think();
        return;
    }
    if (!q || scene != PLAY)
    {
        quester_next();
        return;
    }
    NetParty *p = host();
    if (!p->view.rewards[local].progress.level || job.clock++ < 30)
    {
        press(0);
        return;
    }
    Fighter *f = &p->heroes[local];
    if (career.on)
        career_care(h, f);
    else
        f->hp = f->stats.value[STAT_HP];
    int slot = journal_slot(&journal_mine, q->id);
    if (slot >= 0 && clock_now % 10 == 0) // A felső sáv 256 képpont széles, két soros
    {
        char line[96], way[64], wide[200];
        quest_guide_text(h, slot, line, sizeof(line), way, sizeof(way));
        if (ui_text_width(line) > 252 || ui_text_width(way) > 252)
        {
            snprintf(wide, sizeof(wide), "nem fér ki: %s | %s", line, way);
            trouble(wide);
        }
    }
    if (in_hall(heroes[local].z >> 12) && job.clock % (career.on ? 5000 : 1000) == (career.on ? 4999 : 999)) // Sokáig bent: hol tart
    {
        const HostPacket *v = net_party();
        const DelveView *d = &v->live.delve;
        printf("  nyitva: választás %d beszéd %d játék %d, élet %d, úszik %d, töltés %d\n", choice_shown(), town_talking(), quest_game_shown(), v->rewards[local].hp, heroes[local].pose.swimming, heroes[local].pose.charge);
        printf("  bent %d: itt %d %d, cél terem %d vár %d próbált %x | terem %d boss %d nyitva %x kész %x állás %x feladat %d %d/%d |", job.clock, heroes[local].x >> 8, heroes[local].z >> 8,
               way.room, way.wait, way.tried, d->room, d->boss, d->open, d->done, d->hall ? d->state[d->hall - 1] : 0, v->hall.goal, v->hall.done, v->hall.need);
        for (int i = 0; i < MOB_COUNT; i++)
            if (v->mobs[i].hp)
                printf(" %d:%d %d/%d a%d (%d,%d)%s", i, v->mobs[i].kind, v->mobs[i].hp, v->mobs[i].max_hp, v->mobs[i].state, v->mobs[i].x, v->mobs[i].y,
                       delve_clear(heroes[local].x >> 8, heroes[local].z >> 8, v->mobs[i].x, v->mobs[i].y) ? "" : " fal");
        puts("");
    }
    // Egy többtermes dungeonhöz sok idő kell, főleg ha a társak közben le-lecsatlakoznak.
    if (job.clock > (career.on ? 40000 : in_hall(heroes[local].z >> 12) ? 20000 : getenv("GYALOG") ? 9000 : 5000))
    {
        if (career.on && journal_used(&journal_mine) >= LOG_ROOM)
            for (int i = 0; i < LOG_ROOM; i++)
                printf("  naplóban: %d %s, %d. szint, állapot %d, kész %d\n", journal_mine.log[i].id, quest_def(journal_mine.log[i].id)->title, quest_def(journal_mine.log[i].id)->level, journal_mine.log[i].state, journal_ready(&journal_mine, i));
        static const char *const stuck[] = { "nem tudta felvenni", "nem tudta megcsinálni", "nem tudta leadni" };
        trouble(stuck[job.phase]);
        quester_next();
        return;
    }
    if (job.phase != DOING && quest_game_shown()) // Harc közben egy tetembe kutatott bele
    {
        press(clock_now % 10 ? 0 : KEY_B);
        return;
    }
    static int ajar; // Mióta van nyitva egy választó ablak
    ajar = choice_shown() ? ajar + 1 : 0;
    if (job.phase != DOING && ajar > 120) // Olyan sornál áll, amit nem választhat
    {
        if (ajar == 121)
            printf("ABLAK %d. sor, itt: %d %d, %s\n", choice_current(), h->x >> 12, h->z >> 12, q->title);
        press(clock_now % 10 ? 0 : KEY_B);
        return;
    }
    if (job.phase != DOING && town_talking() && job.clock % 900 > 840) // Rossz emberrel állt szóba, vagy nem haladnak
    {
        press(clock_now % 10 ? 0 : KEY_B);
        return;
    }
    if (job.phase == DOING && slot >= 0 && journal_mine.log[slot].state & LOG_FAILED)
    {
        if (!town_talking())
            stand_by(town_find(q->giver));
        tick(10);
        return;
    }
    if (job.phase == TAKING)
    {
        if (slot >= 0)
        {
            char line[96] = "", way[96] = "";
            job.phase = DOING;
            job.clock = 30;
            quest_guide_text(h, slot, line, sizeof(line), way, sizeof(way));
            if (!line[0])
                trouble("üres a teendő sora");
            press(KEY_B);
            return;
        }
        const Npc *npc = town_find(q->giver);
        if (!town_talking())
        {
            if (quests_threat(h) && fight(true))
                return;
            stand_by(npc);
        }
        tick(10);
        return;
    }
    if (job.phase == DOING)
    {
        if (slot < 0)
        {
            trouble("eltűnt a naplóból");
            quester_next();
        }
        else if (journal_ready(&journal_mine, slot))
        {
            job.phase = CLAIMING;
            job.clock = 30;
            press(0);
        }
        else if (town_talking())
            press(clock_now % 10 ? 0 : KEY_B);
        else if (!on_foot(slot))
            quester_do(slot);
        return;
    }
    if (slot < 0)
    {
        quester_next();
        return;
    }
    if (fairy_out(&heroes[local]) || on_foot(slot))
        return;
    const char *name = journal_host(&journal_mine, slot);
    const Npc *npc = name ? town_find(name) : NULL;
    if (!npc)
    {
        trouble("nincs kinek leadni");
        quester_next();
        return;
    }
    if (!town_talking())
    {
        if (quests_threat(h) && fight(true))
            return;
        stand_by(npc);
    }
    tick(10);
}

// A dungeonöket járja: sima, csapatos, fokozatos és kincses térképes menetek.
static bool hall_think(void)
{
    static int inside, stage;
    Hero *h = &heroes[local];
    NetParty *p = host();
    Fighter *f = &p->heroes[local];
    if (!p->view.rewards[local].progress.level)
        return false;
    f->hp = f->stats.value[STAT_HP];
    if (!in_hall(h->z >> 12))
    {
        inside = 0;
        tough = side || dice(3) == 0;
        if (!maps_count() || !dice(400))
            maps_add(50 + dice(11), dice(1 << 30), NULL);
        if (stage++ % 500 == 0)
        {
            static int tour = -1; // Sorban, különben egyes csarnokok kimaradnak
            if (tour < 0)
                tour = first_turn * 5;
            const Passage *g = &gates[HALL_GATE + 2 * (tour++ % HALL_COUNT)];
            jump(h, g->x, g->z + 1);
            if (dice(2)) // Hol a régi menetet folytatja, hol újat kér
                net_craft_action(DELVE, DELVE_NEW, (tour - 1) % HALL_COUNT);
        }
        if (dice(3))
            tick(9);
        else
            tap(dice(256), dice(192));
        return true;
    }
    if (tough && p->view.wave == 2 && p->view.mobs[0].hp && p->tricks.wait > 200)
        p->tricks.wait = dice(200); // Sűrűn trükközik, hogy mindegyik sorra kerüljön
    TrickView *trick = &p->view.live.trick;
    if (tough && side <= 1 && trick->kind && trick->left == trick->span - 1 && dice(2)) // Bármelyik főnök bármelyiket
        trick->kind = 1 + dice(TRICK_COUNT - 1);
    if (tough && p->view.wave == 2 && p->view.mobs[0].hp > 9 && !dice(900))
        p->view.mobs[0].hp = p->enemy[0].hp = p->enemy[0].hp * 3 / 4;
    if (++inside > (tough ? 9000 : 3000) || (p->view.wave == 3 && !dice(300)))
    {
        const Passage *g = &gates[dice(gate_count)];
        printf("menet: hullam %d fokozat %d mod %d uj lapok %d\n", p->view.wave, p->view.live.grade.grade, p->view.trial.mode, maps_count());
        jump(h, g->x, g->z);
        stage = 0;
        return true;
    }
    if (side == 1) // Ketten a csapatpróbát járják
    {
        p->view.trial.mode = TRIAL_GROUP;
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            if (p->view.players[i].id && dice(4))
                p->heroes[i].hp = p->heroes[i].stats.value[STAT_HP];
        if (p->view.wave == 2 && p->trial.grab > 400)
            p->trial.grab = dice(400);
        if (p->view.wave == 2 && p->trial.chant > 600)
            p->trial.chant = dice(600);
    }
    if (inside > 60 && dice(60) == 0)
        p->view.hall.done = p->view.hall.need;
    return dice(6) && (fight(true) || (dice(3) && delve_go(h))); // Néha csak kapkod
}

static void quester_start(int from, int step)
{
    quester_on = true;
    career.on = getenv("KARRIER") ? atoi(getenv("KARRIER")) : 0;
    job.index = from;
    if (getenv("KULD_ID")) // Csak ez az egy
        for (job.index = 0; quest_at(job.index)->id != atoi(getenv("KULD_ID")); job.index++) { }
    if (getenv("KULD_ID"))
        step = quest_count;
    job.last = quest_count;
    job.step = step;
}
