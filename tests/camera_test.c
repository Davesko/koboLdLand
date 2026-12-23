// A befogott célpontot követő kamera: sosem pördül a hosszabb úton, és közelről
// sem kapkod.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <nds.h>
#undef sinLerp
#undef cosLerp
static int sinLerp(int a) { return (int)lround(sin(a * 2 * M_PI / 32768) * 4096); }
static int cosLerp(int a) { return (int)lround(cos(a * 2 * M_PI / 32768) * 4096); }
static void gluLookAtf32(int a, int b, int c, int x, int y, int z, int u, int v, int w)
{
    (void)a; (void)b; (void)c; (void)x; (void)y; (void)z; (void)u; (void)v; (void)w;
}
#include "../source/camera.c"

int32_t gfx_origin[3];
static int32_t clear_view = FX(9);
void gfx_set_billboard(int16_t yaw) { (void)yaw; }
void gfx_set_view(int32_t x, int32_t z, int16_t yaw) { (void)x; (void)z; (void)yaw; }
void gfx_set_lookat(const int32_t eye[3], const int32_t to[3]) { (void)eye; (void)to; }
int32_t world_height(int32_t x, int32_t z) { (void)x; (void)z; return 0; }
int32_t world_rough(int32_t x, int32_t z) { (void)x; (void)z; return 0; }
int32_t world_clear_view(int32_t x, int32_t z, int32_t a, int32_t b, int32_t length)
{
    (void)x; (void)z; (void)a; (void)b;
    return clear_view < length ? clear_view : length;
}

#define CHECK(ok, text) do { if (!(ok)) { printf("HIBA %d: %s\n", __LINE__, text); exit(1); } } while (0)

static void turns(void)
{
    // Bármekkora felgyűlt szögről a legrövidebb út.
    for (int from = -32768; from < 32768; from += 111)
        for (int to = -16384; to <= 16384; to += 97)
        {
            int turn = fx_turn(from, to);
            CHECK(turn >= -16384 && turn < 16384, "fél körnél többet fordulna");
            CHECK(((from + turn - to) & 32767) == 0, "nem a célba fordul");
        }
}

// A célpont körbejár: a kamera végig simán követi, észak felé átlépve is.
static void orbit(int way, int16_t start)
{
    Camera camera;
    camera_init(&camera, 0, 0, 0, start);
    camera.locked = true;
    for (int f = 0; f < 3000; f++)
    {
        int angle = way * f * 60;
        camera.target_x = 5 * sinLerp(angle);
        camera.target_z = 5 * cosLerp(angle);
        int16_t before = camera.yaw;
        camera_update(&camera, 0, 0, 0, 0);
        int step = abs(fx_turn(before, camera.yaw));
        CHECK(step <= TURN_MAX, "ugrott a kamera");
        if (f > 120)
            CHECK(abs(fx_turn(camera.yaw, angle)) < 900 && step < 120, "elszakadt a célponttól");
    }
}

static void close_up(void)
{
    // A célpont a hős lábánál ide-oda lép: a kamera nem rángatózik.
    Camera camera;
    camera_init(&camera, 0, 0, 0, 0);
    camera.locked = true;
    for (int f = 0; f < 200; f++)
    {
        camera.target_x = f & 1 ? 700 : -700;
        camera.target_z = f & 2 ? 700 : -700;
        camera_update(&camera, 0, 0, 0, 0);
        CHECK(camera.yaw == 0, "közelről kapkod");
    }
    // Falhoz érve pár képkocka alatt húzódik be.
    camera_init(&camera, 0, 0, 0, 0);
    clear_view = FX(1.2);
    int32_t before = camera.back;
    camera_update(&camera, 0, 0, 0, 0);
    CHECK(camera.back > clear_view && camera.back < before, "egy ugrással húzódott be");
    for (int f = 0; f < 14; f++)
        camera_update(&camera, 0, 0, 0, 0);
    CHECK(camera.back <= clear_view + 2, "a falban maradt");
    clear_view = FX(9);
}

// Repülve messzebb áll, a házak nem húzzák közel, és a hős nem csúszkál a képen.
static void flight(void)
{
    Camera camera;
    camera_init(&camera, 0, 0, 0, 0);
    camera.aloft = true;
    clear_view = FX(1.2);
    int32_t y = FX(6);
    for (int f = 0; f < 240; f++)
        camera_update(&camera, 0, y, 0, 0);
    CHECK(camera.back > FX(6.5), "repülve is közel marad");
    int32_t gap = camera.y - y;
    for (int f = 0; f < 60; f++)
    {
        y += 140;
        camera_update(&camera, 0, y, 0, 0);
        CHECK(abs(camera.y - y - gap) < FX(0.05), "emelkedéskor elmarad a hőstől");
    }
    camera.aloft = false;
    for (int f = 0; f < 240; f++)
        camera_update(&camera, 0, 0, 0, 0);
    CHECK(camera.back <= clear_view + 2 && !camera.air, "leszállva nem állt vissza");
    clear_view = FX(9);
}

int main(void)
{
    turns();
    flight();
    for (int start = -32768; start < 32768; start += 4096)
    {
        orbit(1, start);
        orbit(-1, start);
    }
    close_up();
    printf("A kamera próbája sikerült.\n");
    return 0;
}
