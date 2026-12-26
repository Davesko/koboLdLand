#include "quest_guide.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chart.h"
#include "content.h"
#include "creature.h"
#include "gfx.h"
#include "ground.h"
#include "nameplate.h"
#include "net_party.h"
#include "overlay.h"
#include "packs.h"
#include "panel.h"
#include "prowl.h"
#include "quest_game.h"
#include "quest_props.h"
#include "quest_work.h"
#include "quests.h"
#include "regions.h"
#include "town.h"
#include "trail.h"
#include "ui.h"
#include "world.h"

#define GOLDEN   RGB15(31, 25, 7)
#define SHY      36 // Ennél közelebb állva a kiürült tábor nem népesül be, lásd camps.c, GONE
#define NEAR_BY  20 // Mező: ennyin belül már a környéken vagyunk
#define WIDE     250

static char shown_line[96], shown_way[64];
static bool shown_here;

void quest_guide_reset(void)
{
    shown_line[0] = shown_way[0] = 0;
    shown_here = false;
    prowl_reset();
}

static int span(int dx, int dz)
{
    int shift = abs(dx) > 30000 || abs(dz) > 30000 ? 6 : 0; // A világ túlsó vége különben túlcsordulna
    dx >>= shift;
    dz >>= shift;
    return fx_sqrt_int(dx * dx + dz * dz) << shift;
}

static bool hunting(int slot, const Quest *q)
{
    return q && (q->kind == Q_KILL || q->kind == Q_DROP || (q->kind == Q_SKIN && !journal_game(&journal_mine, slot)))
        && !journal_ready(&journal_mine, slot);
}

// A legközelebbi élő szörny, amelyik a küldetéshez kell. -1: nincs a láthatáron.
static int prey(const Hero *h, const Quest *q)
{
    const HostPacket *v = net_party();
    int best = -1;
    int32_t close = FX(40);
    for (int i = 0; i < MOB_COUNT; i++)
    {
        if (!v->mobs[i].hp || !quest_wants(q, v->mobs[i].kind, quests_hall(h->x >> 12, h->z >> 12)))
            continue;
        int32_t far = fx_length(v->mobs[i].x * 256 - h->x, v->mobs[i].y * 256 - h->z);
        if (far < close)
        {
            close = far;
            best = i;
        }
    }
    return best;
}

bool quest_guide_first(const Hero *h)
{
    if (town_talking())
        return false;
    const char *item = quests_hint(h), *work = quest_work_hint(h);
    if ((!item || strncmp(item, "A:", 2)) && (!work || strncmp(work, "A:", 2)))
        return false;
    const Npc *npc = town_near(h->x >> 12, h->z >> 12);
    if (!npc)
        return true;
    // Lakó mellett a kézre eső tárgyé az A. Aki a lakóhoz lép közelebb, az beszélgetni akar.
    int32_t near = FX(100), x, z;
    QuestBody body;
    if (quests_body(&body))
        near = fx_length(body.x - h->x, body.z - h->z);
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        if (quests_place(slot, &x, &z))
            near = fx_clamp(fx_length(x - h->x, z - h->z), 0, near);
        for (int k = 0, there; (there = quests_item(slot, k, &x, &z)) >= 0; k++)
            if (there)
                near = fx_clamp(fx_length(x - h->x, z - h->z), 0, near);
    }
    return near < fx_length(npc->x * FX_ONE + FX_ONE / 2 - h->x, npc->z * FX_ONE + FX_ONE / 2 - h->z);
}

const Npc *quest_guide_talk(const Hero *h) { return quest_guide_first(h) ? NULL : town_near(h->x >> 12, h->z >> 12); }

// --- A felső sor -----------------------------------------------------------------------

// Mennyi az út a célig, és ha kapun át vezet, melyiken.
static void tell_way(const Hero *h, int tx, int tz, char *way, int size)
{
    int x = h->x >> 12, z = h->z >> 12;
    bool known = !indoor(z) && trail_leads(tx, tz);
    const char *gate = waypoint(x, z, &tx, &tz);
    int far = span(tx - x, tz - z);
    if (known && trail_gate())
        gate = trail_gate()->kind == PASS_FERRY ? "Rév" : trail_gate()->label;
    if (known && (far > 20 || trail_gate())) // A kanyargó út hossza, közel a célhoz légvonalban
        far = trail_far();
    if (far > 60)
        far = (far + 5) / 10 * 10; // Messziről ne pörögjön
    if (!strcmp(gate, "Cél") || !strcmp(gate, "Helyben"))
        snprintf(way, size, far < 3 ? "itt" : "%d m", far);
    else
        snprintf(way, size, "%s felé, %d m", gate, far);
}

void quest_guide_text(const Hero *h, int slot, char *line, int size, char *way, int way_size)
{
    const Quest *q = journal_at(&journal_mine, slot);
    const LogEntry *e = &journal_mine.log[slot];
    int x = h->x >> 12, z = h->z >> 12, tx, tz;
    line[0] = way[0] = 0;
    if (!q)
        return;
    if (town_goal(slot, x, z, &tx, &tz))
        tell_way(h, tx, tz, way, way_size);
    if (e->state & LOG_FAILED)
        snprintf(line, size, "Lejárt! Kezdd újra nála: %s", q->giver);
    else if (q->kind == Q_TALK)
    {
        snprintf(line, size, "%s, átadod neki: %s", q->thing, q->taker);
        if (ui_text_width(line) > WIDE)
            snprintf(line, size, "Átadod neki: %s", q->taker);
    }
    else if (q->kind == Q_RUSH)
        snprintf(line, size, "Siess! %d:%02d, átadod: %s", e->left / 60, e->left % 60, q->taker);
    else if (journal_ready(&journal_mine, slot))
        snprintf(line, size, "Kész! Leadod neki: %s", q->taker);
    else if (hunting(slot, q))
    {
        const char *mob = ui_name(content_mob(q->mob)->name);
        bool moved = prowl_spot(q, &tx, &tz);
        bool there = quests_inside(q, x, z) || span(tx - x, tz - z) <= NEAR_BY;
        if (q->hall && there && net_party()->wave >= 3) // Aki közben vette fel, annak kevés jutott
            snprintf(line, size, "Üres a dungeon: a kapunál kérj új menetet!");
        else if (q->hall && q->count > 1 && !there)
            snprintf(line, size, "Be a kapun, bent bármelyik szörny jó: %d/%d", e->count, q->count);
        else if (q->hall && q->count > 1 && q->kind == Q_KILL)
            snprintf(line, size, "Győzz le bent bárkit: %d/%d", e->count, q->count);
        else if (q->hall && q->count > 1)
            snprintf(line, size, "%s %d/%d, bent bárkitől", q->thing, e->count, q->count);
        else if (q->hall && !there)
            snprintf(line, size, "Be a kapun, bent legyőzöd: %s", mob);
        else if (q->kind == Q_DROP)
            snprintf(line, size, "%s %d/%d, ettől: %s", q->thing, e->count, q->count, mob);
        else
            snprintf(line, size, there ? "Győzd le: %s %d/%d" : "Vadászat: %s %d/%d", mob, e->count, q->kind == Q_SKIN ? q->count - 1 : q->count);
        int wait = prowl_wait(q);
        if (prey(h, q) >= 0)
            snprintf(way, way_size, "nyíl a feje fölött");
        else if (wait && span(tx - x, tz - z) < SHY)
            snprintf(way, way_size, "elfogytak, menj odébb, és visszajönnek");
        else if (wait)
            snprintf(way, way_size, "elfogytak, újak: %d mp", (wait + 4) / 5 * 5);
        else if (there && !q->hall)
            snprintf(way, way_size, "nézz körül itt");
        else if (moved && !there && way[0])
        {
            char far[64];
            snprintf(far, sizeof(far), "%s", way);
            snprintf(way, way_size, "van még: %s", far);
        }
    }
    else
        switch (quests_astray(slot, x, z) ? Q_KINDS : q->kind)
        {
            case Q_KINDS: snprintf(line, size, "Ne hagyd ott, menj vissza! %s %d/%d", q->thing, e->count, q->count); break;
            case Q_SKIN: snprintf(line, size, "Menj a megjelölt tetemhez, és nyomj A-t!"); break;
            case Q_PICK: snprintf(line, size, "Szedd fel: %s %d/%d", q->thing, e->count, q->count); break;
            case Q_TRAIL: snprintf(line, size, "Következő: %s %d/%d", q->thing, e->count + 1, q->count); break;
            case Q_ESCORT: snprintf(line, size, e->state & LOG_BUSY ? "Kísérd ide: %s" : "Lépj oda hozzá: %s", e->state & LOG_BUSY ? q->thing : q->giver); break;
            case Q_DEFEND:
                snprintf(line, size, e->state & LOG_BUSY ? "Védd meg: %s! %d/%d" : "Védd meg itt: %s", q->thing, e->count, q->count);
                break;
            case Q_SUMMON:
                if (e->state & LOG_BUSY)
                    snprintf(line, size, "Győzd le: %s! %d/%d", ui_name(content_mob(q->mob)->name), e->count, q->count);
                else
                    snprintf(line, size, "Hívd ki itt: %s", q->thing);
                break;
            case Q_EVENT: snprintf(line, size, way[0] ? "Világesemény: menj a lila ponthoz!" : "Várj egy világeseményre (lila pont)!"); break;
            case Q_CAST: snprintf(line, size, "Bökj képességre szörny mellett! %d/%d", e->count, q->count); break;
            case Q_COMBO: snprintf(line, size, "Bökj az arany keretes képességre! %d/%d", e->count, q->count); break;
            case Q_DODGE: snprintf(line, size, "Y: gurulj el, amikor ütnének! %d/%d", e->count, q->count); break;
            case Q_BREAK: snprintf(line, size, "Üss töltött A-val, amikor ő készül ütni! %d/%d", e->count, q->count); break;
            default: snprintf(line, size, "Menj ide: %s", q->thing ? q->thing : q->title); break;
        }
}

// Ahol épp állok, annak a teendője a legfontosabb, még ha nem is azt követem.
static bool tell_here(const Hero *h, char *line, int size)
{
    const char *hint = quest_work_hint(h);
    if (!hint)
        hint = quests_hint(h);
    if (!hint)
        return false;
    for (int i = 0; i < LOG_ROOM; i++)
    {
        const Quest *q = journal_at(&journal_mine, i);
        int32_t x, z;
        if (!q || q->kind != Q_PLAY || hint[0] != 'A' || !quests_place(i, &x, &z) || fx_beyond(x - h->x, z - h->z, QUEST_REACH))
            continue;
        snprintf(line, size, "A: %s", q->goal);
        return true;
    }
    snprintf(line, size, "%s", hint);
    return true;
}

static void say(const char *line, const char *way, bool here)
{
    if (!strcmp(line, shown_line) && !strcmp(way, shown_way) && here == shown_here)
        return;
    snprintf(shown_line, sizeof(shown_line), "%s", line);
    snprintf(shown_way, sizeof(shown_way), "%s", way);
    shown_here = here;
    overlay_clear(STRIP_TARGET, 0, overlay_height(STRIP_TARGET));
    if (!line[0])
        return;
    int wide = ui_text_width(line), more = way[0] ? ui_text_width(way) + 8 : 0;
    bool two = wide + more > WIDE; // Ha nem fér mellé, alá kerül
    int left = (256 - wide - (two ? 0 : more)) / 2;
    overlay_text(STRIP_TARGET, left < 2 ? 2 : left, 2, 1, here ? OVER_GOLD : OVER_PAPER, line);
    if (way[0])
        overlay_text(STRIP_TARGET, two ? (264 - more) / 2 : left + wide + 8, two ? 15 : 2, 1, OVER_GREEN, way);
}

void quest_guide_update(const Hero *h, bool quiet)
{
    static uint8_t clock;
    char line[96], way[64];
    int players = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        players += net_party()->players[i].id != 0;
    prowl_tick(players);
    if (quiet)
    {
        shown_line[0] = shown_way[0] = 0; // A sávot a célpont táblája törli és írja
        shown_here = false;
        return;
    }
    if (++clock % 8)
        return;
    line[0] = way[0] = 0;
    int x = h->x >> 12, z = h->z >> 12, tx, tz, slot = journal_busy(&journal_mine);
    if (!h->fighter.hp || h->aloft || town_talking())
        ;
    else if (tell_here(h, line, sizeof(line)))
    {
        say(line, way, line[0] == 'A' && line[1] == ':');
        return;
    }
    if (slot < 0)
        slot = panel_tracked();
    if (!h->fighter.hp || town_talking())
        ;
    else if (chart_marked() && chart_goal(net_local_slot(), slot, &tx, &tz))
    {
        snprintf(line, sizeof(line), "Saját jel a térképen");
        tell_way(h, tx, tz, way, sizeof(way));
    }
    else if (journal_at(&journal_mine, slot))
        quest_guide_text(h, slot, line, sizeof(line), way, sizeof(way));
    else if (!journal_used(&journal_mine) && town_goal(slot, x, z, &tx, &tz))
    {
        snprintf(line, sizeof(line), "Új küldetés vár (sárga !)");
        tell_way(h, tx, tz, way, sizeof(way));
    }
    say(line, way, false);
}

// --- A világban ------------------------------------------------------------------------

static bool in_view(const Hero *h, int32_t x, int32_t z, int32_t margin)
{
    return !fx_beyond(x - h->x, z - h->z, gfx_sight) && gfx_visible(x, z, margin);
}

// Lefelé mutató, forgó, lebegő nyíl. size: fél szélesség
static void arrow(int32_t x, int32_t y, int32_t z, int size, rgb color, int frame)
{
    int32_t scale = gfx_mark_size(x, z);
    if (!scale)
        return;
    glPushMatrix();
    gfx_translate(x, y + size * UNIT * 3 + sinLerp((frame * 260) & 32767) / 8, z);
    glRotateYi((frame * 130) & 32767);
    glRotateXi(16384);
    glScalef32(scale, scale, scale);
    gfx_box(&(Box){ 0, 0, 0, size, size * 2, size, 0, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, color);
    glPopMatrix(1);
}

// A hely a megbízó felől néz ránk: onnan jön a játékos.
static int16_t facing(const Quest *q, int32_t x, int32_t z)
{
    const Npc *npc = town_find(q->giver);
    if (!npc || indoor(npc->z) || q->kind == Q_TRAIL)
        return 0;
    int32_t dx = npc->x - (x >> 12), dz = npc->z - (z >> 12);
    return dx || dz ? (fx_heading(dx * 64, dz * 64) + 2048) & ~4095 : 0;
}

static const char *deed(int slot, const Quest *q)
{
    switch (q->kind)
    {
        case Q_PLAY: return quest_work_name(journal_game(&journal_mine, slot));
        case Q_DEFEND: return "Védelem";
        case Q_SUMMON: return "Kihívás";
        case Q_ESCORT: return "Ide kísérd";
        default: return "Nyom";
    }
}

static void draw_places(const Hero *h, int frame)
{
    int followed = panel_tracked();
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        int32_t x, z;
        if (!quests_place(slot, &x, &z) || !in_view(h, x, z, FX(3)))
            continue;
        int32_t y = world_height(x, z), top = quest_prop_height(q->prop), far = fx_length(x - h->x, z - h->z);
        gfx_detail(x, z, FX_ONE);
        if (q->game != TASK_PAINT) // A sorompó magától is áll
            quest_prop_draw(q->prop, x, y, z, facing(q, x, z), frame);
        gfx_detail_all();
        bool busy = journal_mine.log[slot].state & LOG_BUSY && q->kind != Q_ESCORT && !quests_astray(slot, h->x >> 12, h->z >> 12);
        if (quest_game_shown() || busy)
            continue;
        bool here = far < QUEST_REACH;
        rgb color = slot == followed ? GOLDEN : RGB15(17, 27, 31);
        nameplate_add(q->thing, deed(slot, q), x, y + top + FX(0.75), z, RGB15(31, 30, 25), color, 0, here);
        gfx_glow(true);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
        arrow(x, y + top + FX(0.1), z, slot == followed ? 5 : 4, color, frame);
        // Közelről a kör: ezen belül az A gomb a küldetésé. Messzebb fokozatosan tűnik el.
        int alpha = fx_clamp((FX(14) - far) * 24 / FX(5), 0, 24);
        if (alpha && q->kind != Q_TRAIL)
        {
            glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(44) | POLY_FOG);
            ground_ring(x, z, QUEST_REACH - (here ? FX(0.3) : FX(0.16)), QUEST_REACH, 230, here ? RGB15(31, 31, 18) : color);
            if (here)
            {
                glPolyFmt(POLY_ALPHA(6) | POLY_CULL_NONE | POLY_ID(45) | POLY_FOG);
                ground_ring(x, z, 0, QUEST_REACH, 200, color);
            }
        }
        gfx_glow(false);
    }
}

static void draw_items(const Hero *h, int frame)
{
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        int32_t x, z;
        int state;
        if (!q || q->kind != Q_PICK)
            continue;
        for (int k = 0; (state = quests_item(slot, k, &x, &z)) >= 0; k++)
        {
            if (!state)
                continue;
            if (fx_beyond(x - h->x, z - h->z, FX(60)))
                break; // Egy kupacban vannak: a többi is messze lesz
            if (!in_view(h, x, z, FX(1)))
                continue;
            int32_t y = world_height(x, z);
            gfx_detail(x, z, FX_ONE);
            quest_prop_draw(q->prop, x, y, z, (k * 5000 + slot * 900) & 32767, frame);
            gfx_detail_all();
            glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
            gfx_glow(true);
            arrow(x, y + quest_prop_height(q->prop) + FX(0.1), z, 3, GOLDEN, frame + k * 9);
            gfx_glow(false);
        }
    }
}

// Aki a küldetéshez kell, annak nyíl van a feje fölött.
static void draw_prey(const Hero *h, int frame)
{
    const HostPacket *v = net_party();
    const Quest *wanted[LOG_ROOM];
    int hall = quests_hall(h->x >> 12, h->z >> 12);
    int count = 0;
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        if (hunting(slot, q) || (q && (q->kind == Q_DEFEND || q->kind == Q_SUMMON) && journal_mine.log[slot].state & LOG_BUSY))
            wanted[count++] = q;
    }
    if (!count)
        return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
    gfx_glow(true);
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &v->mobs[i];
        int32_t x, z;
        bool sought = false;
        for (int k = 0; k < count && m->hp; k++)
            sought |= quest_wants(wanted[k], m->kind, hall);
        if (!sought)
            continue;
        creature_place(i, &x, &z);
        if (in_view(h, x, z, FX(2)))
            arrow(x, world_height(x, z) + creature_height(m->kind) * (mob_elite(m) ? 5 : 4) / 4 + FX(0.45), z, 4, RGB15(31, 14, 6), frame + i * 7);
    }
    gfx_glow(false);
}

// Halvány arany nyílhegyek futnak előre az úton, amerre menni kell.
static void draw_trail(const Hero *h, int frame)
{
    enum { MOST = 9 };
    static const int32_t gap = FX(1.7);
    int tx, tz, slot = journal_busy(&journal_mine);
    if (slot < 0)
        slot = panel_tracked();
    const Quest *q = journal_at(&journal_mine, slot);
    if (indoor(h->z >> 12) || h->aloft || quest_game_shown() || !chart_goal(net_local_slot(), slot, &tx, &tz) || !trail_leads(tx, tz))
        return;
    if (!chart_marked() && hunting(slot, q) && !q->hall && prey(h, q) >= 0)
        return; // Már a szörny fölötti nyíl vezet
    TrailMark marks[MOST];
    int count = trail_marks(marks, MOST, gap, 0);
    rgb color = chart_marked() ? RGB15(31, 14, 16) : GOLDEN;
    gfx_glow(true);
    for (int i = 0; i < count; i++)
    {
        const TrailMark *m = &marks[i];
        // Elöl és hátul elhalványul, és egy fényhullám fut rajta végig.
        int alpha = fx_clamp(fx_clamp((m->far - FX(0.8)) / 200, 0, 17), 0, (FX(17) - m->far) / 900);
        int wave = (frame * 2 - (m->far >> 8)) & 63;
        alpha += wave < 16 && alpha > 2 ? 8 - abs(wave - 8) : 0;
        if (alpha < 1 || !gfx_visible(m->x, m->z, FX_ONE))
            continue;
        glPolyFmt(POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(48) | POLY_FOG);
        ground_arrow(m->x, m->z, m->dx, m->dz, FX(0.5), 210, gfx_mix(color, WHITE, 9));
    }
    gfx_glow(false);
}

// Magas, halvány fényoszlop a cél fölött. A látóhatáron túli célt az irányában mutatja.
static void draw_pillar(const Hero *h, int frame)
{
    int x = h->x >> 12, z = h->z >> 12, tx, tz, slot = journal_busy(&journal_mine);
    const Quest *q = journal_at(&journal_mine, slot < 0 ? slot = panel_tracked() : slot);
    if (indoor(z) || quest_game_shown() || !chart_goal(net_local_slot(), slot, &tx, &tz))
        return;
    int near = 3;
    if (!chart_marked() && hunting(slot, q) && !q->hall)
        near = prey(h, q) >= 0 ? 24 : 6;
    bool led = trail_leads(tx, tz);
    int32_t gx, gz;
    if (led && trail_bend(&gx, &gz))
    {
        // Az oszlop a következő kanyarban áll, és csak a végén a célnál.
        if (!trail_ends())
            near = 1;
    }
    else
    {
        waypoint(x, z, &tx, &tz);
        gx = tx * FX_ONE + FX_ONE / 2;
        gz = tz * FX_ONE + FX_ONE / 2;
    }
    int32_t dx = gx - h->x, dz = gz - h->z;
    int32_t far = span(dx >> 8, dz >> 8) << 8, reach = gfx_sight - FX(4);
    int fade = fx_clamp((far - near * FX_ONE) * 31 / FX(3), 0, 31); // Közelről a jel elég
    if (!fade)
        return;
    if (far > reach)
    {
        gx = h->x + (int64_t)dx * reach / far;
        gz = h->z + (int64_t)dz * reach / far;
    }
    if (!gfx_visible(gx, gz, FX(2)))
        return;
    int32_t y = world_height(gx, gz) - FX(0.5);
    rgb color = chart_marked() ? RGB15(31, 12, 14) : GOLDEN;
    int beat = sinLerp((frame * 150) & 32767) * 2 >> 12;
    gfx_glow(true);
    glPushMatrix();
    gfx_translate(gx, y, gz);
    glScalef32(FX_ONE, FX(1.8), FX_ONE);
    for (int i = 0; i < 2; i++)
    {
        glPolyFmt(POLY_ALPHA(fx_clamp((i ? 7 + beat : 15 + beat) * fade / 31, 1, 31)) | POLY_CULL_BACK | POLY_ID(46 + i));
        gfx_box(&(Box){ 0, 0, 0, i ? 12 : 5, 250, i ? 12 : 5, 14, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, i ? color : gfx_mix(color, WHITE, 14));
    }
    glPopMatrix(1);
    gfx_glow(false);
}

void quest_guide_draw(const Hero *h, int frame)
{
    draw_places(h, frame);
    draw_items(h, frame);
    draw_prey(h, frame);
    draw_trail(h, frame);
    draw_pillar(h, frame);
}

void quest_guide_push(int32_t *x, int32_t *z)
{
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        int32_t px, pz;
        if (!quests_place(slot, &px, &pz))
            continue;
        int32_t body = quest_prop_body(journal_at(&journal_mine, slot)->prop), dx = *x - px, dz = *z - pz;
        if (!body || fx_beyond(dx, dz, body))
            continue;
        int32_t far = fx_length(dx, dz);
        if (!far)
            dz = far = 1;
        *x += (int64_t)dx * (body - far) / far;
        *z += (int64_t)dz * (body - far) / far;
    }
}
