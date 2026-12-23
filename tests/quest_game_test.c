// A küldetések kisjátékai: emberi tempójú botokkal végigjátszhatók, vaktában
// nem nyerhetők. Futtatás: make test

#include <assert.h>
#include <stdio.h>

#include "../source/quest_game.c"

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
                if (!score) printf("játék %d mag %d nehézség %d: a bot elbukott (%d hiba)\n", game, seed, hard, g.faults);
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
                    int x = rng_range(&rng, 0, 255), y = rng_range(&rng, 22, 191);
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
        assert(slowest > 3 * 60 || game == TASK_ICE);
    }
    quest_game_close();
    assert(!quest_game_shown());
    puts("quest_game_test: rendben");
    return 0;
}
