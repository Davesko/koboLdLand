// A küldetések kisjátékai: emberi tempójú botokkal végigjátszhatók, vaktában
// nem nyerhetők. Futtatás: make test

#include <assert.h>
#include <stdio.h>

#include <math.h>
#include <nds.h>

// A csonk nullát adna, de itt valóban körbe kell járni.
#undef sinLerp
#undef cosLerp
static int32_t wave(double turn) { return (int32_t)lrint(sin(turn * 6.283185307179586) * 4096); }
#define sinLerp(angle) wave((angle) / 32768.0)
#define cosLerp(angle) wave((angle) / 32768.0 + 0.25)

#include "../source/quest_game.c"
#include "../source/quest_ink.c"
#include "../source/story_game.c"

// A rajzolás itt nem kell, de a határok igen: a képernyőn kívülre semmi nem mehet.
static uint8_t row[UI_WIDTH];
uint8_t *ui_row(int y) { assert(y >= 0 && y < UI_HEIGHT); return row; }
void ui_fill(int x, int y, int w, int h, int c)
{
    (void)c;
    assert(w <= 0 || h <= 0 || (x > -UI_WIDTH && y > -UI_HEIGHT && x < 2 * UI_WIDTH && y < 2 * UI_HEIGHT));
}
void ui_outline(int x, int y, int w, int h, int c) { ui_fill(x, y, w, h, c); }
void ui_color(int index, uint16_t color) { (void)index; (void)color; }
void ui_text_center(int x, int y, const char *text, int c, bool s) { (void)x; (void)y; (void)c; (void)s; assert(text); }
void card(int x, int y, int w, int h, int c) { ui_fill(x, y, w, h, c); }
void label(int x, int y, int c, const char *text) { (void)x; (void)y; (void)c; assert(text); }
void wood(int y, int h) { assert(y >= 0 && y + h <= UI_HEIGHT); }
void sfx_play(SfxId sound, int32_t distance) { (void)sound; (void)distance; }

static Input pen;
static int target_x, target_y, pause_left;

static int frame(void)
{
    if (g.frame % 32 == 0)
        quest_game_draw();
    int result = quest_game_update(&pen);
    pen.pressed = 0;
    return result;
}

static void touch(int x, int y)
{
    pen = (Input){ .pressed = KEY_TOUCH, .held = KEY_TOUCH, .touching = true, .touch_x = x, .touch_y = y };
}

// Egy emberi tempójú lépés a cél felé. Igaz, ha odaért.
static bool glide(int speed)
{
    int dx = target_x - pen.touch_x, dy = target_y - pen.touch_y, d = fx_length(dx, dy);
    if (d <= speed)
    {
        pen.touch_x = target_x;
        pen.touch_y = target_y;
        return true;
    }
    pen.touch_x += dx * speed / d;
    pen.touch_y += dy * speed / d;
    return false;
}

static void aim(int x, int y) { target_x = x; target_y = y; }
static void lift(int frames) { pen = (Input){ 0 }; pause_left = frames; }

// Körbe viszi a tollat egy középpont körül. A szög lépésenként nő.
static int orbit;
static void circle(int cx, int cy, int r, int step)
{
    orbit = (orbit + step) & 32767;
    int x = cx + (sinLerp(orbit) * r >> 12), y = cy + (cosLerp(orbit) * r >> 12);
    if (!pen.touching) touch(x, y);
    pen.touch_x = x;
    pen.touch_y = y;
}

static void drag(int ax, int ay, int bx, int by)
{
    touch(ax, ay);
    aim(bx, by);
}

// Mélységi keresés: melyik csőnek merre kell állnia.
static bool pipe_way(uint8_t goal[PIPES_H][PIPES_W], int x, int y, int in)
{
    static const int dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
    if (x < 0 || y < 0 || x >= PIPES_W || y >= PIPES_H || goal[y][x])
        return false;
    int p = s.pipe[y][x];
    for (int k = 0; k < 4; k++, p = spin(p))
    {
        if (!(p & in))
            continue;
        goal[y][x] = p;
        for (int d = 0; d < 4; d++)
        {
            if (!(p >> d & 1) || 1 << d == in)
                continue;
            if ((x == PIPES_W - 1 && y == s.to && d == 1) || pipe_way(goal, x + dx[d], y + dy[d], 1 << (d + 2) % 4))
                return true;
        }
    }
    goal[y][x] = 0;
    return false;
}

static void pipe_plan(uint8_t goal[PIPES_H][PIPES_W])
{
    memset(goal, 0, PIPES_W * PIPES_H);
    assert(pipe_way(goal, 0, s.from, 8));
}

static void story_bot(void)
{
    const QuestClue *c = s.clue;
    bool carries = c->game == TASK_PUZZLE || c->game == TASK_FACE || c->game == TASK_STARS || c->game == TASK_TUNE
                   || (c->game == TASK_MIX && !s.poured);
    if (carries && pen.touching)
    {
        bool there = pen.touch_x == target_x && pen.touch_y == target_y; // Egy pillanatra megáll, csak utána emeli fel
        if (glide(c->game == TASK_TUNE ? 2 : 6) && there) lift(c->game == TASK_TUNE ? 25 : 15);
        return;
    }
    switch (c->game)
    {
        case TASK_PUZZLE:
            for (int i = 0; i < 9; i++)
                if (s.tile[i] != i)
                {
                    int at = 0;
                    while (s.tile[at] != i) at++;
                    drag(TILE_X + at % 3 * TILE + 20, TILE_Y + at / 3 * TILE + 20, TILE_X + i % 3 * TILE + 20, TILE_Y + i / 3 * TILE + 20);
                    break;
                }
            break;
        case TASK_LAMP:
            for (int i = 0; i < THINGS; i++)
                for (int k = 0; k < 3; k++)
                    if (s.thing[i].x && s.kind[i] == c->list[k])
                    {
                        if (!pen.touching) touch(20, 40);
                        aim(s.thing[i].x, s.thing[i].y); // A többin átsiklik
                        glide(3);
                        return;
                    }
            break;
        case TASK_FACE:
            for (int i = 0; i < 12; i++)
                if (s.path[i] % 4 == 0 && s.slot[s.path[i] / 4])
                {
                    drag(tray_at(i).x, tray_at(i).y, FACE_X + 6, face_y[s.path[i] / 4] - 5);
                    break;
                }
            break;
        case TASK_DRUM: // Pár képkockát mindig késik vagy siet
            if (pen.touching) { pen = (Input){ 0 }; break; }
            if (s.next < s.beats && s.clock >= s.beat[s.next] - 6 + s.next * 7 % 12) touch(66 + s.side[s.next] * 124, 100);
            break;
        case TASK_TUNE:
            for (int i = 0; i < STRINGS; i++)
                if (!(s.tuned >> i & 1))
                {
                    drag(STRING_X(i), STRING_TOP + s.pitch[i], STRING_X(i) + 4, STRING_TOP + s.target[i] + 1);
                    break;
                }
            break;
        case TASK_PIPES: // Nyersen végigpróbálja: megjegyzett megoldás nincs, ezért keres
        {
            if (pen.touching) { lift(14); break; }
            static uint8_t goal[PIPES_H][PIPES_W];
            if (s.clock < 70) pipe_plan(goal);
            for (int k = 0; k < PIPES_W * PIPES_H; k++)
                if (goal[k / PIPES_W][k % PIPES_W] && s.pipe[k / PIPES_W][k % PIPES_W] != goal[k / PIPES_W][k % PIPES_W])
                {
                    touch(PIPE_X + k % PIPES_W * PIPE + 16, PIPE_Y + k / PIPES_W * PIPE + 16);
                    break;
                }
            break;
        }
        case TASK_BALANCE:
            if (!s.down && pen.touching) { lift(12); break; }
            if (!pen.touching) touch(128, 130);
            aim(fx_clamp(128 - s.lean / 12 - s.swing / 5 - s.gust, 12, 244), 130);
            glide(5);
            break;
        case TASK_MIX:
            if (s.poured)
            {
                circle(POT_X, POT_Y, 30, c->list[c->step] & 128 ? 500 : -500);
                break;
            }
            for (int i = 0; i < JARS; i++)
                if (s.kind[i] == (c->list[c->step] & 127))
                {
                    if (pen.touching) lift(15);
                    else drag(jars[i].x, jars[i].y, POT_X + 9, POT_Y - 6);
                    break;
                }
            break;
        case TASK_CRACK: // Csak a tűt figyeli: gyorsan teker, közel lassít, a végén megáll
            circle(DIAL_CX, DIAL_CY, 45, c->show ? 0 : c->now > 75 ? 90 : c->now ? 170 : 420);
            break;
        case TASK_RUNE:
            if (!s.down)
            {
                if (pen.touching) lift(20);
                else touch(DOT_X(c->list[0]), DOT_Y(c->list[0]));
                break;
            }
            aim(DOT_X(c->list[c->step]), DOT_Y(c->list[c->step]));
            glide(4);
            break;
        case TASK_STARS:
            for (int k = 0; k < LINKS; k++)
                if (!(c->linked >> k & 1))
                {
                    const uint8_t *a = c->star[c->link[k][0]], *b = c->star[c->link[k][1]];
                    drag(a[0], a[1], b[0] + 4, b[1] - 3);
                    break;
                }
            break;
        default:
            if (!s.down)
            {
                if (pen.touching) lift(20);
                else touch(s.loop[0].x, s.loop[0].y);
                break;
            }
            aim(s.loop[s.next].x, s.loop[s.next].y);
            glide(3);
            break;
    }
}

static void bot(void)
{
    if (pause_left && --pause_left)
        return;
    int cx = g.pants.x + PANTS_W * GOO / 2, cy = g.pants.y + PANTS_H * GOO / 2;
    switch (g.clue.game)
    {
        case TASK_SCRUB:
            if (g.loose)
            {
                if (!g.down) { if (pen.touching) lift(10); else { touch(cx, cy); aim(cx > 128 ? cx - 90 : cx + 90, cy); } }
                else glide(6);
                break;
            }
            if (!pen.touching) { touch(g.pants.x, g.pants.y); aim(g.pants.x + 48, g.pants.y); g.drag = 0; }
            else if (glide(9)) // Cikcakkban fel-le
            {
                g.drag = (g.drag + 1) % 12;
                aim(g.pants.x + (g.drag & 1 ? 0 : 48), g.pants.y + g.drag % 6 * 8);
            }
            break;
        case TASK_ICE:
            if (pen.touching) { lift(9); break; }
            for (int k = 0; k < 4; k++)
                if (g.ice[g.clue.heart_y + k / 2][g.clue.heart_x + k % 2])
                {
                    touch(ICE_X + (g.clue.heart_x + k % 2) * BLOCK + 9, ICE_Y + (g.clue.heart_y + k / 2) * BLOCK + 9);
                    break;
                }
            break;
        case TASK_BONES:
            if (pen.touching)
            {
                if (glide(7)) lift(20);
                break;
            }
            for (int i = 0; i < PARTS; i++)
            {
                if (g.clue.placed >> i & 1) continue;
                int at = i;
                for (int k = 0; k < LIMBS && i >= 3; k++) if (g.clue.tag[k] == i - 3) at = 3 + k;
                touch(g.bone[i].x, g.bone[i].y);
                aim(slots[at].x + 5, slots[at].y - 4);
                break;
            }
            break;
        case TASK_LOCK:
            if (pen.touching)
            {
                if (glide(3)) lift(15);
                break;
            }
            for (int i = 0; i < DIALS; i++)
            {
                int turn = (g.dial[i] - g.clue.code[i] + 6) % 6;
                if (!turn) continue;
                if (turn > 3) turn -= 6;
                touch(DIAL_X(i), DIAL_Y);
                aim(DIAL_X(i), DIAL_Y + turn * 18 + (turn > 0 ? 3 : -3));
                break;
            }
            break;
        case TASK_PEEL:
        {
            int dir = g.strip & 1 ? -1 : 1, start = g.strip & 1 ? STRIP_B : STRIP_A;
            if (!g.down)
            {
                if (pen.touching) lift(15);
                else { touch(start + dir * g.along, STRIP_Y(g.strip)); aim(dir > 0 ? 250 : 4, STRIP_Y(g.strip) + 5); }
            }
            else glide(2);
            break;
        }
        case TASK_PAINT:
            if (pen.touching)
            {
                lift(g.color && pen.touch_x > 180 ? 12 : 4);
                break;
            }
            for (int c = 0; c < 3; c++) // Előbb a kézben lévő színnel végez
            {
                int want = (g.color - 1 + c) % 3 + 1;
                for (int k = 0; k < GATE_W * GATE_H; k++)
                {
                    int x = k % GATE_W, y = k / GATE_W;
                    if (g.clue.want[y][x] != want || g.clue.have[y][x] == want) continue;
                    if (want != g.color) touch(218, CELL_Y - 8 + (want - 1) * 34 + 15);
                    else touch(CELL_X + x * CELL + 8, CELL_Y + y * CELL + 8);
                    return;
                }
            }
            break;
        default:
            story_bot();
            break;
        case TASK_SNEAK:
            if (g.clue.eye && pen.touching) break; // Megáll, amint mocorog
            if (!g.down)
            {
                if (pen.touching) lift(15);
                else touch(g.key.x, g.key.y);
                break;
            }
            aim(g.stop[g.passed + 1].x, g.stop[g.passed + 1].y);
            glide(2);
            break;
    }
}

int main(void)
{
    Rng rng;
    rng_init(&rng, 9);
    for (int game = TASK_NONE + 1; game < TASK_COUNT; game++)
    {
        int slowest = 0, worst = 100, great = 0, blind = 0, tries = 0;
        for (int hard = 0; hard < 4; hard++)
            for (int seed = 1; seed <= 60; seed++, tries++)
            {
                int score;
                quest_game_open(game, seed * 7919, hard, seed & 1);
                assert(quest_game_shown() && quest_game_clue()->game == game);
                pen = (Input){ 0 };
                pause_left = 60; // Elolvassa, mit kell csinálni
                while (!g.over) { bot(); assert(frame() == QG_RUNNING); }
                score = g.score;
                if (!score) printf("játék %d mag %d nehézség %d: a bot elbukott (%d hiba, %d. lépés, %d)\n", game, seed, hard, g.faults, g.clue.step, g.clue.now);
                assert(score >= SEARCH_PASS && score <= 100);
                if (g.frame > slowest) slowest = g.frame;
                if (score < worst) worst = score;
                great += score >= SEARCH_GREAT;
                pen = (Input){ .pressed = KEY_A };
                quest_game_draw();
                assert(frame() == score);

                // Tétlenül lejár, onnan újra lehet próbálni vagy ott lehet hagyni.
                quest_game_open(game, seed, hard, seed & 1);
                pen = (Input){ 0 };
                while (!g.over) assert(frame() == QG_RUNNING);
                assert(!g.score);
                quest_game_draw();
                pen = (Input){ .pressed = KEY_A };
                assert(frame() == QG_RUNNING && !g.over && g.clue.game == game);
                pen = (Input){ .pressed = KEY_B };
                assert(frame() == QG_QUIT);

                // Vaktában firkálva.
                quest_game_open(game, seed, hard, seed & 1);
                while (!g.over)
                {
                    int x = rng_range(&rng, 0, 255), y = rng_range(&rng, 0, 191);
                    if (rng_chance(&rng, 1, 8)) y = rng_chance(&rng, 1, 2) ? 0 : 191; // A legszélére húzva is
                    if (y < 22) x = x * 3 / 4; // Ott jobbra a B gomb van
                    if (rng_chance(&rng, 1, 40)) pen = (Input){ 0 };
                    else if (!pen.touching) { touch(x, y); aim(y, x * 3 / 4); }
                    else if (glide(8)) aim(x, y);
                    assert(frame() == QG_RUNNING);
                }
                blind += g.score > 0;
            }
        printf("kisjáték %d: leglassabb %d mp, legrosszabb %d pont, mesteri %d/%d, vakon %d\n", game, slowest / 60, worst,
               great, tries, blind);
        // A nyálkánál a vad dörgölés maga a játék, máshol nem visz messzire.
        assert(game == TASK_SCRUB || blind * 10 <= tries);
        assert(slowest > 3 * 60 || game == TASK_ICE || game == TASK_FACE);
    }
    quest_game_close();
    assert(!quest_game_shown());
    puts("quest_game_test: rendben");
    return 0;
}
