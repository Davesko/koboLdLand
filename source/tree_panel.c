#include "tree_panel.h"

#include <stdio.h>
#include <string.h>

#include "fx.h"
#include "menu_style.h"
#include "skill_text.h"

#define TREE_X  4
#define TABS_Y  24
#define TREE_Y  39
#define CELL_W  46
#define CELL_H  23
#define ROWS    5
#define PANE_X  148
#define PANE_W  104
#define TEXT_X  (PANE_X + 2)
#define LEARN_Y 104
#define KEYS_Y  126

static int branch, chosen = SPOT_S1;
static bool page; // A teljes magyarázat az egész lapon

// Soronként három hely. A mesterfok mellett a pontok állása van.
static const int8_t grid[ROWS][3] = {
    { SPOT_P1, SPOT_S1, SPOT_P2 },
    { SPOT_A1, SPOT_S2, SPOT_B1 },
    { SPOT_P3, SPOT_S3, SPOT_P4 },
    { SPOT_A2, SPOT_P5, SPOT_B2 },
    { -1, SPOT_M, -1 },
};

enum { SWORD, HEART, SHIELD, STAR, DROP, CLOCK, RING, LINK, SKULL, BOOT, FLAG, CROWN, ARROW };

// 11x11-es jelek, soronként a bal szél a legfelső bit.
static const uint16_t glyphs[][11] = {
    [SWORD]  = { 0x003, 0x007, 0x00e, 0x01c, 0x038, 0x470, 0x6e0, 0x3c0, 0x180, 0x2c0, 0x460 },
    [HEART]  = { 0x000, 0x18c, 0x3de, 0x7ff, 0x7ff, 0x7ff, 0x3fe, 0x1fc, 0x0f8, 0x070, 0x020 },
    [SHIELD] = { 0x7ff, 0x7ff, 0x707, 0x707, 0x707, 0x707, 0x38e, 0x3de, 0x1fc, 0x0f8, 0x020 },
    [STAR]   = { 0x020, 0x020, 0x070, 0x070, 0x7ff, 0x3fe, 0x1fc, 0x1fc, 0x3de, 0x306, 0x401 },
    [DROP]   = { 0x020, 0x020, 0x070, 0x0f8, 0x0f8, 0x1fc, 0x3fe, 0x3be, 0x39e, 0x1fc, 0x0f8 },
    [CLOCK]  = { 0x0f8, 0x306, 0x222, 0x421, 0x421, 0x43d, 0x401, 0x401, 0x202, 0x306, 0x0f8 },
    [RING]   = { 0x0f8, 0x306, 0x202, 0x471, 0x4f9, 0x4f9, 0x4f9, 0x471, 0x202, 0x306, 0x0f8 },
    [LINK]   = { 0x000, 0x1e0, 0x330, 0x618, 0x67e, 0x3f3, 0x0c3, 0x0c3, 0x066, 0x03c, 0x000 },
    [SKULL]  = { 0x1fc, 0x3fe, 0x7ff, 0x673, 0x673, 0x7ff, 0x3de, 0x1fc, 0x154, 0x154, 0x000 },
    [BOOT]   = { 0x0f0, 0x0f0, 0x0f0, 0x0f0, 0x0f0, 0x0f8, 0x1fe, 0x3ff, 0x3ff, 0x000, 0x3ff },
    [FLAG]   = { 0x300, 0x3fc, 0x3ff, 0x3ff, 0x3fc, 0x300, 0x300, 0x300, 0x300, 0x300, 0x780 },
    [CROWN]  = { 0x020, 0x421, 0x673, 0x673, 0x7ff, 0x7ff, 0x7ff, 0x3fe, 0x000, 0x3fe, 0x3fe },
    [ARROW]  = { 0x020, 0x070, 0x0f8, 0x1fc, 0x3fe, 0x7ff, 0x070, 0x070, 0x070, 0x070, 0x070 },
};

static int glyph_of(int effect)
{
    switch (effect)
    {
        case TALENT_LIFE: case TALENT_HEALING: case TALENT_CRIT_HEAL: case TALENT_KILL_HEAL: return HEART;
        case TALENT_ARMOR: case TALENT_HEAVY_GUARD: case TALENT_LOW_GUARD: return SHIELD;
        case TALENT_CRIT: return STAR;
        case TALENT_SMOKE: case TALENT_COST: case TALENT_CRIT_MANA: case TALENT_KILL_MANA: return DROP;
        case TALENT_COOL: case TALENT_TIME: return CLOCK;
        case TALENT_AREA: return RING;
        case TALENT_COMBO: return LINK;
        case TALENT_VERSUS: case TALENT_EXECUTE: return SKULL;
        case TALENT_OPENER: case TALENT_DODGE_SLOW: case TALENT_DODGE_HEAL: return BOOT;
        case TALENT_AURA_ATTACK: case TALENT_AURA_GUARD: case TALENT_AURA_LIFE: case TALENT_AURA_SMOKE: return FLAG;
        case TALENT_SKILL: return ARROW;
        default: return effect >= TALENT_M_RUSH ? CROWN : SWORD;
    }
}

static void draw_glyph(int id, int x, int y, int color)
{
    for (int v = 0; v < 11; v++)
    {
        uint8_t *row = ui_row(y + v) + x;
        for (int u = 0; u < 11; u++)
            if (glyphs[id][v] >> (10 - u) & 1)
                row[u] = color;
    }
}

static SkillBook book_of(const NetReward *r)
{
    SkillBook book;
    memcpy(book.rank, r->rank, sizeof(book.rank));
    return book;
}

int tree_panel_points(const NetReward *r)
{
    SkillBook book = book_of(r);
    return skill_points_left(&r->progress, &book);
}

int tree_panel_touch(const NetReward *r, int x, int y)
{
    int node = branch * TREE_SPOTS + chosen;
    if (page)
    {
        page = false;
        return -1;
    }
    if (x < TREE_X + 3 * CELL_W)
    {
        int column = fx_clamp((x - TREE_X) / CELL_W, 0, 2);
        if (y < TREE_Y)
            branch = column;
        else
        {
            int spot = grid[fx_clamp((y - TREE_Y) / CELL_H, 0, ROWS - 1)][column];
            if (spot >= 0)
                chosen = spot;
        }
        return -1;
    }
    if (x < PANE_X)
        return -1;
    if (y >= TABS_Y && y < LEARN_Y)
        page = true;
    if (y >= LEARN_Y && y < LEARN_Y + 18)
        return LEARN + node;
    const SkillDef *s = tree_skill(r->progress.class_id, node);
    if (y >= KEYS_Y && s)
        return EQUIP + fx_clamp((x - PANE_X) / 26, 0, SKILL_SLOTS - 1) * SKILL_NODES + skill_node(s);
    return -1;
}

// Szóhatáron tördelve, legfeljebb a last magasságig. A következő sor helyét adja vissza.
static int wrap_in(int x, int y, int width, int last, int color, const char *text)
{
    char line[64];
    while (*text && y <= last)
    {
        int size = 0, fits = 0;
        while (text[size] && size < (int)sizeof(line) - 1)
        {
            line[size] = text[size];
            line[++size] = 0;
            if (text[size] && text[size] != ' ')
                continue;
            if (ui_text_width(line) > width && fits)
                break;
            fits = size;
        }
        if (!fits)
            fits = size;
        line[fits] = 0;
        label(x, y, color, line);
        y += 11;
        text += fits;
        while (*text == ' ')
            text++;
    }
    return y;
}

static int wrap(int y, int color, const char *text)
{
    return wrap_in(TEXT_X, y, PANE_W - 4, y < LEARN_Y ? LEARN_Y - 11 : 143, color, text);
}

// A fajtája feltűnő sávban: arany, amit el kell sütni, menta, ami magától hat.
static int draw_sort(int x, int y, int width, bool cast, const char *text)
{
    ui_fill(x, y, width, 11, cast ? GOLD : MINT);
    ui_text_center(x + width / 2, y, text, NIGHT, false);
    return y + 12;
}

static void draw_page(const NetReward *r, const SkillDef *s, const Talent *t, int rank, int most)
{
    enum { X = 10, W = 236, LAST = 126 };
    char buf[LESSON_SIZE];
    card(4, 24, 248, 130, INK);
    if (s)
        ui_skill_small(s->id, X, 28);
    else
        draw_glyph(glyph_of(t->effect), X + 5, 33, GOLD);
    label(X + 28, 28, GOLD, s ? ui_name(s->name) : t->name);
    draw_sort(X + 28, 40, 112, s != NULL, s ? skill_sort(s) : TALENT_SORT);
    snprintf(buf, sizeof(buf), "Rang: %d / %d", rank, most);
    label(X + W - ui_text_width(buf), 28, rank ? PAPER : MUTE, buf);
    int y = wrap_in(X, 55, W, LAST, s ? GOLD : MINT, s ? skill_how(s) : TALENT_HOW);
    if (s)
    {
        skill_lesson(s, rank, r->max_mana, buf, sizeof(buf));
        wrap_in(X, y + 2, W, LAST, PAPER, buf);
        label(X, 140, MUTE, rank && rank < most ? "Következő rang: +15% erő vagy hatásidő" : "Bökj ide: vissza");
        return;
    }
    const SkillDef *on = talent_skill(t);
    talent_text(t, rank, on ? ui_name(on->name) : NULL, buf, sizeof(buf));
    y = wrap_in(X, y + 2, W, LAST, PAPER, buf);
    y = wrap_in(X, y + 2, W, LAST, MUTE, talent_lesson(t));
    if (rank && rank < most)
    {
        int used = snprintf(buf, sizeof(buf), "Következő rang: ");
        talent_text(t, rank + 1, on ? ui_name(on->name) : NULL, buf + used, sizeof(buf) - used);
        wrap_in(X, y + 2, W, LAST, BLUE, buf);
    }
    label(X, 140, MUTE, "Bökj ide: vissza");
}

static void draw_cell(const NetReward *r, const SkillBook *book, int spot, int x, int y)
{
    int node = branch * TREE_SPOTS + spot, rank = tree_rank(book, node), max = tree_rank_max(node);
    bool can = skill_can_learn(book, &r->progress, node);
    const SkillDef *s = tree_skill(r->progress.class_id, node);
    card(x, y, CELL_W - 2, CELL_H - 1, spot == chosen ? DEEP : INK);
    if (s)
    {
        ui_skill_small(s->id, x + 10, y);
        if (!rank && !can)
            ui_darken(x + 10, y, 22, 22);
        for (int k = 0; k < 4; k++) // Lejátszás-jel: ezt el lehet sütni
            ui_fill(x + 3 + k, y + 8 + k, 1, 7 - 2 * k, GOLD);
    }
    else
        draw_glyph(glyph_of(talent_at(r->progress.class_id, node)->effect), x + 15, y + 5,
                   rank ? GOLD : can ? PAPER : EDGE);
    for (int k = 0; k < max; k++) // Rang
        ui_fill(x + 38, y + 17 - k * 5, 3, 3, k < rank ? GOLD : UI_EMPTY);
    if (spot == chosen || can)
        ui_outline(x, y, CELL_W - 2, CELL_H - 1, spot == chosen ? PAPER : MINT);
}

static int describe_skill(const NetReward *r, const SkillDef *s, int y)
{
    static const char *needs[STATUS_COUNT] = { [STATUS_STUN] = "kábult", [STATUS_SLOW] = "lassított",
                                               [STATUS_POISON] = "mérgezett", [STATUS_MARK] = "megjelölt" };
    static const char *does[STATUS_COUNT] = {
        [STATUS_STUN] = "Kábít", [STATUS_SLOW] = "Lassít", [STATUS_POISON] = "Mérgez",
        [STATUS_REGEN] = "Gyógyít", [STATUS_ATTACK_UP] = "Erősít", [STATUS_GUARD] = "Véd",
        [STATUS_MARK] = "Megjelöl",
    };
    char buf[64];
    y = draw_sort(PANE_X, y, PANE_W, true, skill_sort(s)) - 11;
    if (s->damage_pct || s->heal_pct)
    {
        snprintf(buf, sizeof(buf), s->damage_pct ? "Sebzés: %d%%" : "Gyógyítás: %d%%",
                 s->damage_pct ? s->damage_pct : s->heal_pct);
        label(TEXT_X, y += 11, PAPER, buf);
    }
    if (s->status == STATUS_STUN)
        snprintf(buf, sizeof(buf), "%s: %d,%d mp", does[s->status], s->status_time / 10, s->status_time % 10);
    else if (s->status)
        snprintf(buf, sizeof(buf), "%s: %d%%, %d mp", does[s->status], s->status_value, s->status_time / 10);
    if (s->status)
        label(TEXT_X, y += 11, PAPER, buf);
    if (s->combo)
    {
        snprintf(buf, sizeof(buf), "%s: +%d%%", needs[s->combo], s->combo_pct);
        label(TEXT_X, y += 11, MINT, buf);
    }
    snprintf(buf, sizeof(buf), "%d füst, %d mp", s->mana_pct * r->max_mana / 100, s->cooldown / 10);
    label(TEXT_X, y += 11, BLUE, buf);
    return y + 11;
}

static void draw_keys(const NetReward *r, const SkillDef *s)
{
    for (int k = 0; k < SKILL_SLOTS; k++)
    {
        int x = PANE_X + k * 26;
        bool here = r->bar[k] == s->id;
        card(x, KEYS_Y, 25, 27, here ? DEEP : SLATE);
        if (r->bar[k])
            ui_skill_small(r->bar[k], x + 1, KEYS_Y + 1);
        else
            ui_text_center(x + 13, KEYS_Y + 7, "+", MUTE, false);
        // Melyik sarokban van a harci képernyőn.
        ui_fill(x + 3 + (k & 1) * 15, KEYS_Y + 23, 4, 2, k < 2 ? GOLD : ROSE);
        if (here)
            ui_outline(x, KEYS_Y, 25, 27, GOLD);
    }
}

// Miért nem tanulható most.
static void reason(const NetReward *r, const SkillBook *book, int node, char *out, int size)
{
    int twin = tree_twin(node), best = tree_main(book), spent = tree_spent(book, branch);
    bool high = tree_gate(node) >= SIDE_MAX - 1;
    if (tree_rank(book, node) >= tree_rank_max(node))
        snprintf(out, size, "Teljes rang");
    else if (twin >= 0 && tree_rank(book, twin))
        snprintf(out, size, "A párja van meg");
    else if (best >= 0 && best != branch && high)
        snprintf(out, size, "Csak fő ágban");
    else if (best != branch && !high && spent >= SIDE_MAX)
        snprintf(out, size, "Mellékág: betelt");
    else if (spent < tree_gate(node))
        snprintf(out, size, "Még %d pont ide", tree_gate(node) - spent);
    else
        snprintf(out, size, skill_points_left(&r->progress, book) > 0 ? "Nem tanulható" : "Nincs pont");
}

void tree_panel_draw(const NetReward *r, bool sure)
{
    SkillBook book = book_of(r);
    int cls = r->progress.class_id, points = skill_points_left(&r->progress, &book), best = tree_main(&book);
    int node = branch * TREE_SPOTS + chosen, rank = tree_rank(&book, node), spent = tree_spent(&book, branch);
    char buf[128];
    if (!content_class(cls))
        return; // Belépéskor egy pillanatig a gazda még nem ismer minket

    snprintf(buf, sizeof(buf), "%d pont", points);
    label(134, 8, points ? MINT : MUTE, buf);
    card(170, 4, 82, 17, sure ? GOLD : SLATE);
    ui_text_center(211, 8, sure ? "Biztos?" : "Újraosztás", sure ? NIGHT : PAPER, false);

    for (int b = 0; b < SKILL_BRANCHES; b++)
    {
        int x = TREE_X + b * CELL_W;
        card(x, TABS_Y, CELL_W - 2, 14, b == branch ? DEEP : SLATE);
        ui_text_center(x + CELL_W / 2 - 1, TABS_Y + 2, skill_branch(cls, b),
                       b == best ? GOLD : b == branch ? PAPER : MUTE, false);
    }
    for (int row = 0; row < ROWS; row++)
        for (int column = 0; column < 3; column++)
            if (grid[row][column] >= 0)
                draw_cell(r, &book, grid[row][column], TREE_X + column * CELL_W, TREE_Y + row * CELL_H);
    int last = TREE_Y + (ROWS - 1) * CELL_H;
    snprintf(buf, sizeof(buf), "%d/%d", spent, best >= 0 && best != branch ? SIDE_MAX : BRANCH_MAX);
    ui_text_center(TREE_X + CELL_W / 2 - 1, last + 6, buf, best == branch ? GOLD : PAPER, true);
    if (best >= 0)
        ui_text_center(TREE_X + 2 * CELL_W + CELL_W / 2 - 1, last + 6, best == branch ? "Fő ág" : "Mellékág",
                       best == branch ? GOLD : PAPER, true);

    const SkillDef *s = tree_skill(cls, node);
    const Talent *t = talent_at(cls, node);
    if (page)
    {
        draw_page(r, s, t, rank, tree_rank_max(node));
        return;
    }
    card(PANE_X - 3, 24, 110, 130, INK);
    int y = wrap(27, GOLD, s ? ui_name(s->name) : t->name);
    if (s)
    {
        y = describe_skill(r, s, y);
        draw_keys(r, s);
    }
    else
    {
        const SkillDef *on = talent_skill(t);
        y = draw_sort(PANE_X, y, PANE_W, false, TALENT_SORT);
        talent_text(t, rank, on ? ui_name(on->name) : NULL, buf, sizeof(buf));
        y = wrap(y, PAPER, buf);
        if (tree_twin(node) >= 0)
        {
            snprintf(buf, sizeof(buf), "vagy: %s", talent_at(cls, tree_twin(node))->name);
            wrap(KEYS_Y, MUTE, buf);
        }
        else if (chosen == SPOT_M)
            wrap(KEYS_Y, MUTE, "Mesterfok: a teljes ág jutalma");
        else
        {
            snprintf(buf, sizeof(buf), "Rang: %d / %d", rank, tree_rank_max(node));
            label(TEXT_X, KEYS_Y, MUTE, buf);
        }
    }

    if (y <= LEARN_Y - 11)
        label(TEXT_X, LEARN_Y - 11, MUTE, "Bökj ide: bővebben");

    bool can = skill_can_learn(&book, &r->progress, node);
    card(PANE_X, LEARN_Y, PANE_W, 18, can ? GOLD : SLATE);
    if (can)
        snprintf(buf, sizeof(buf), rank ? "Fejlesztés" : "Megtanulás");
    else
        reason(r, &book, node, buf, sizeof(buf));
    ui_text_center(PANE_X + PANE_W / 2, LEARN_Y + 4, buf, can ? NIGHT : MUTE, false);
}
