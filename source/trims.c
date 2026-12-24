#define GFX_LISTS
#include "gfx.h"
#include "trims.h"

#include <nds.h>

#define BRASS RGB15(28, 22, 8)
#define DARK  RGB15(21, 15, 10)

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void lean(int x, int y, int z, int rx, int rz, int w, int h, int d, int top, int tile, rgb color)
{
    glPushMatrix();
    glTranslatef32(x * UNIT, y * UNIT, z * UNIT);
    if (rz)
        glRotateZi(rz);
    if (rx)
        glRotateXi(rx);
    part(0, 0, 0, w, h, d, top, tile, color);
    glPopMatrix(1);
}

static rgb bloom(int seed)
{
    static const rgb colors[4] = { RGB15(31, 9, 14), RGB15(31, 25, 6), RGB15(26, 12, 30), RGB15(31, 18, 24) };
    return colors[seed & 3];
}

static void house(int seed, rgb roof)
{
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 35, -8, 31, 3, 46, 3, 32, TILE_LOG, WHITE);         // Sarokgerenda
        part(s * 23, 10, 35, 8, 4, 3, 34, TILE_PLANKS, DARK);        // Virágláda az ablak alatt
        part(s * 23, 14, 35, 7, 3, 2, 26, TILE_LEAVES, bloom(seed + s));
        part(s * 30, 13, 33, 2, 12, 1, 32, TILE_PLANKS, roof);       // Zsalu
        part(s * 16, 13, 33, 2, 12, 1, 32, TILE_PLANKS, roof);
    }
    part(0, 34, 32, 37, 4, 3, 32, TILE_LOG, WHITE);
    part(0, -4, 38, 11, 4, 6, 30, TILE_ROCK, WHITE); // Küszöb
    part(20, 74, -12, 6, 3, 6, 32, TILE_ROCK, RGB15(20, 18, 18));
}

static void hall(int seed)
{
    part(0, -6, 74, 24, 5, 10, 30, TILE_ROCK, WHITE);
    part(0, 46, 70, 22, 4, 9, 24, TILE_CLOTH, bloom(seed)); // Előtető az ajtó fölött
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 24, -4, 74, 5, 9, 5, 34, TILE_PLANKS, WHITE); // Cserepes bokor
        part(s * 24, 5, 74, 7, 13, 7, 8, TILE_LEAVES, RGB15(24, 31, 20));
        part(s * 36, 18, 65, 10, 3, 3, 32, TILE_PLANKS, DARK);
    }
    part(40, 78, -20, 7, 34, 7, 30, TILE_ROCK, WHITE);
}

static void tower(void)
{
    for (int s = -1; s <= 1; s += 2)
        part(s * 19, 80, 22, 6, 8, 5, 32, TILE_ROCK, WHITE); // Pártázat
    part(0, 80, 23, 5, 8, 4, 32, TILE_ROCK, WHITE);
    part(0, 56, 24, 8, 3, 3, 32, TILE_LOG, WHITE);
    gfx_box(&(Box){ 0, -4, 25, 10, 30, 2, 28, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    part(0, -6, 0, 28, 8, 28, 29, TILE_ROCK, RGB15(22, 21, 21));
}

static void stall(int seed)
{
    static const rgb goods[4] = { RGB15(31, 9, 7), RGB15(31, 20, 5), RGB15(15, 28, 9), RGB15(25, 15, 29) };
    for (int i = 0; i < 3; i++) // Rekeszek az áruval
    {
        part(i * 12 - 12, 14, 2, 5, 3, 6, 34, TILE_PLANKS, DARK);
        part(i * 12 - 12, 16, 2, 4, 3, 5, 18, i == seed % 3 ? TILE_CURLS : TILE_CAP, goods[(seed + i) & 3]);
    }
    for (int i = 0; i < 4; i++) // Csipkés ponyvaszél
        part(i * 12 - 18, 34, 16, 5, 5, 1, 40, TILE_CLOTH, i & 1 ? WHITE : goods[seed & 1]);
    part(-14, 0, 14, 5, 9, 4, 34, TILE_STRAW, RGB15(29, 23, 14)); // Zsák a pult előtt
}

static void well(void)
{
    part(-14, 8, 0, 2, 34, 2, 32, TILE_LOG, WHITE);
    part(0, 34, 0, 15, 3, 2, 32, TILE_LOG, DARK); // Tengely, kötél, vödör
    part(0, 23, 0, 1, 12, 1, 32, TILE_PLAIN, RGB15(25, 20, 12));
    part(0, 17, 0, 4, 7, 4, 40, TILE_PLANKS, WHITE);
    part(0, 14, 0, 17, 3, 17, 30, TILE_ROCK, RGB15(25, 24, 24));
    part(17, 20, 0, 2, 2, 5, 32, TILE_LOG, DARK); // Kurbli
}

static void board(int seed)
{
    part(0, 34, 0, 21, 5, 4, 16, TILE_ROOF, RGB15(20, 26, 19));
    part(7, 23, 2, 5, 9, 1, 32, TILE_PLAIN, RGB15(31, 27, 14));
    part(8, 15, 2, 6, 6, 1, 32, TILE_PLAIN, RGB15(27, 30, 31));
    part(-5, 27, 3, 1, 1, 1, 32, TILE_PLAIN, RGB15(31, 6, 5)); // Rajzszögek
    part(7, 30, 3, 1, 1, 1, 32, TILE_PLAIN, seed & 1 ? RGB15(8, 14, 31) : RGB15(31, 6, 5));
}

static void campfire(void)
{
    for (int i = 0; i < 6; i++)
    {
        glPushMatrix();
        glRotateYi(i * 5461);
        part(0, -1, 14, 4, 5, 3, 20, TILE_ROCK, i & 1 ? WHITE : RGB15(23, 22, 22));
        glPopMatrix(1);
    }
    lean(4, 1, 0, 0, 2600, 2, 12, 2, 26, TILE_LOG, RGB15(16, 11, 9));
    lean(-4, 1, 1, 0, -2600, 2, 12, 2, 26, TILE_LOG, RGB15(16, 11, 9));
}

static void table(int seed)
{
    for (int s = -1; s <= 1; s += 2) // Korsók
    {
        part(s * 12, 15, s * 4, 2, 5, 2, 32, TILE_LOG, RGB15(27, 20, 13));
        part(s * 12, 20, s * 4, 2, 1, 2, 28, TILE_PLAIN, WHITE);
    }
    part(-5, 15, -4, 5, 1, 4, 30, TILE_PLAIN, RGB15(28, 27, 24)); // Tányér, rajta valami
    part(-5, 16, -4, 3, 2, 2, 22, TILE_CAP, seed & 1 ? RGB15(29, 16, 6) : RGB15(24, 10, 6));
    part(0, 0, 0, 10, 2, 7, 28, TILE_LOG, DARK);
}

static void shelf(void)
{
    static const rgb spines[6] = { RGB15(28, 8, 8), RGB15(9, 19, 28), RGB15(28, 23, 9), RGB15(11, 23, 12), RGB15(22, 11, 26), RGB15(30, 28, 22) };
    for (int row = 0; row < 3; row++)
    {
        part(0, 2 + row * 11, 7, 12, 1, 2, 32, TILE_LOG, DARK);
        for (int i = 0; i < 3; i++)
            part(i * 8 - 8, 3 + row * 11, 7, 3, 6 + (row + i) % 3, 1, 30, TILE_PLAIN, spines[(row * 3 + i * 2) % 6]);
    }
}

static void big_mushroom(int seed)
{
    part(0, 37, 0, 24, 3, 24, 38, TILE_RIBS, RGB15(30, 27, 22)); // Lemezek a kalap alatt
    part(0, 28, 0, 8, 4, 8, 44, TILE_STEM, WHITE);               // Gallér
    part(11, -2, 8, 3, 12, 3, 24, TILE_STEM, WHITE);
    part(11, 9, 8, 8, 6, 8, 10, TILE_CAP, bloom(seed));
    part(0, -3, 0, 9, 6, 9, 20, TILE_STEM, RGB15(26, 24, 20));
}

void trims_draw(PropId prop, int seed, rgb roof)
{
    switch (prop)
    {
        case PROP_HOUSE: house(seed, roof); break;
        case PROP_HALL: hall(seed); break;
        case PROP_TOWER: tower(); break;
        case PROP_STALL: stall(seed); break;
        case PROP_WELL: well(); break;
        case PROP_BOARD: board(seed); break;
        case PROP_CAMPFIRE: campfire(); break;
        case PROP_TABLE: table(seed); break;
        case PROP_SHELF: shelf(); break;
        case PROP_BIG_MUSHROOM: big_mushroom(seed); break;
        case PROP_TREE: part(0, -4, 0, 7, 9, 7, 16, TILE_BARK, RGB15(27, 26, 25)); break; // Gyökérfő
        case PROP_ROCK:
            part(13, -4, 7, 8, 12, 7, 18, TILE_ROCK, RGB15(26, 26, 27));
            part(-12, -4, 9, 5, 7, 5, 16, TILE_ROCK, RGB15(23, 23, 24));
            break;
        case PROP_TENT:
            part(0, 37, 0, 2, 10, 2, 28, TILE_LOG, WHITE);
            part(6, 41, 0, 5, 5, 1, 20, TILE_CLOTH, bloom(seed)); // Zászló a csúcsán
            for (int s = -1; s <= 1; s += 2)
                part(s * 27, -2, 27, 2, 6, 2, 20, TILE_LOG, DARK); // Cövekek
            part(0, -2, 34, 11, 1, 7, 32, TILE_STRIPES, bloom(seed + 1)); // Lábtörlő
            break;
        case PROP_BARREL:
            part(0, 14, 0, 10, 2, 10, 32, TILE_PLATE, RGB15(15, 14, 14));
            part(0, 18, 0, 7, 2, 7, 32, TILE_PLANKS, RGB15(25, 20, 14));
            if (seed & 1)
            {
                part(0, 4, 10, 1, 2, 2, 32, TILE_PLATE, BRASS); // Csap
                part(0, 1, 13, 3, 3, 3, 34, TILE_PLANKS, DARK);
            }
            break;
        case PROP_FENCE:
            part(0, 4, 0, 16, 3, 1, 32, TILE_PLANKS, RGB15(26, 24, 21));
            part(0, 20, 0, 4, 3, 4, 12, TILE_LOG, DARK);
            break;
        case PROP_GRAVE:
            part(0, -3, 0, 12, 4, 5, 28, TILE_ROCK, RGB15(20, 21, 23));
            part(0, 12, 3, 5, 2, 1, 32, TILE_PLAIN, RGB15(14, 14, 16)); // Véset
            part(0, 8, 3, 4, 2, 1, 32, TILE_PLAIN, RGB15(14, 14, 16));
            part(-5, 1, 18, 2, 5, 2, 20, TILE_LEAVES, bloom(seed));
            break;
        case PROP_PRIVY:
            part(0, 28, 14, 3, 5, 1, 12, TILE_PLAIN, RGB15(4, 3, 5)); // Kis ablak az ajtón
            part(8, 14, 14, 1, 2, 1, 32, TILE_PLATE, BRASS);
            part(0, -4, 17, 10, 3, 5, 30, TILE_PLANKS, WHITE);
            break;
        case PROP_LAMP:
            part(0, -2, 0, 5, 5, 5, 20, TILE_ROCK, WHITE);
            part(0, 38, 0, 6, 2, 6, 32, TILE_PLATE, RGB15(14, 13, 15));
            break;
        case PROP_BOAT:
            part(-14, 4, 25, 5, 8, 1, 32, TILE_DARK, WHITE);
            part(0, -6, 27, 8, 21, 2, 24, TILE_DOOR, WHITE);
            part(33, 0, 25, 1, 14, 2, 32, TILE_PLATE, RGB15(17, 18, 21)); // Horgony
            part(33, 0, 25, 6, 3, 2, 20, TILE_PLATE, RGB15(17, 18, 21));
            break;
        case PROP_DUMMY:
            part(0, 34, 0, 10, 1, 9, 30, TILE_STRAW, RGB15(28, 21, 9)); // Kalap
            part(0, 35, 0, 5, 6, 5, 20, TILE_STRAW, RGB15(28, 21, 9));
            part(0, 14, 5, 4, 7, 1, 30, TILE_PLAIN, WHITE); // Céltábla a hasán
            part(0, 16, 6, 2, 3, 1, 30, TILE_PLAIN, RGB15(30, 6, 5));
            break;
        case PROP_BEACON:
            part(0, -5, 0, 16, 8, 16, 26, TILE_ROCK, RGB15(24, 23, 24));
            part(0, 38, 0, 9, 4, 9, 30, TILE_ENGRAVED, BRASS);
            break;
        case PROP_BAR:
            for (int i = -1; i <= 1; i++)
            {
                if ((seed + i) % 3)
                    continue;
                part(i * 9, 27, i * 3, 2, 5, 2, 32, TILE_LOG, RGB15(28, 21, 13));
                part(i * 9, 32, i * 3, 2, 1, 2, 28, TILE_PLAIN, WHITE);
            }
            break;
        case PROP_CACTUS:
            for (int i = 0; i < 4; i++) // Tüskék és virágok
                part(i & 1 ? 7 : -7, 6 + i * 6, i & 2 ? 5 : -4, 2, 1, 1, 32, TILE_PLAIN, RGB15(30, 29, 20));
            for (int i = 0; i < 3; i++)
                part(i * 4 - 4, 5 + i * 7, 7, 1, 1, 2, 32, TILE_PLAIN, RGB15(30, 29, 20));
            part(-6, -3, 9, 5, 5, 4, 18, TILE_ROCK, RGB15(29, 23, 15));
            break;
        case PROP_CORAL:
            part(0, -4, 0, 12, 6, 10, 20, TILE_ROCK, RGB15(16, 22, 24));
            part(-8, 0, 6, 3, 8, 3, 40, TILE_CAP, bloom(seed));
            part(8, 0, -4, 2, 11, 2, 44, TILE_CAP, bloom(seed + 1));
            break;
        case PROP_MENHIR:
            part(0, -4, 0, 16, 7, 12, 20, TILE_ROCK, RGB15(23, 22, 20));
            part(-13, -4, 9, 5, 8, 5, 18, TILE_ROCK, RGB15(25, 24, 22));
            part(0, 8, 9, 5, 2, 1, 32, TILE_ENGRAVED, BRASS);
            break;
        case PROP_STALAGMITE:
            part(-11, -4, 6, 5, 13, 5, 3, TILE_ROCK, RGB15(24, 21, 23));
            part(0, -4, 0, 15, 5, 14, 22, TILE_ROCK, RGB15(17, 15, 17));
            break;
        case PROP_BUSH:
            for (int i = 0; i < 5; i++) // Bogyók
                part((i * 7 + seed) % 17 - 8, 6 + i * 5 % 9, i & 1 ? 9 : 11, 1, 2, 1, 26, TILE_PLAIN, bloom(seed));
            break;
        case PROP_STUMP:
            part(8, 8, 6, 5, 2, 4, 20, TILE_CAP, bloom(seed)); // Tapló az oldalán
            part(-7, -2, 9, 4, 5, 6, 12, TILE_BARK, WHITE);
            part(8, -2, -8, 4, 5, 5, 12, TILE_BARK, WHITE);
            break;
        case PROP_PEW:
            part(0, 11, -1, 14, 2, 5, 30, TILE_CLOTH, RGB15(24, 6, 10));
            break;
        case PROP_STOOL:
            part(0, 0, 0, 5, 2, 5, 28, TILE_LOG, DARK);
            break;
        case PROP_MUD_HOUSE:
            for (int s = -1; s <= 1; s += 2) // Agyagkorsók az ajtónál
            {
                part(s * 27, -4, 40, 4, 10, 4, 38, TILE_PLAIN, RGB15(27, 14, 7));
                part(s * 27, 6, 40, 3, 2, 3, 40, TILE_PLAIN, RGB15(22, 10, 5));
            }
            break;
        case PROP_TEMPLE:
            part(0, -6, 74, 26, 6, 8, 30, TILE_ROCK, WHITE);
            for (int s = -1; s <= 1; s += 2)
                part(s * 34, 5, 40, 7, 9, 6, 40, TILE_ENGRAVED, BRASS); // Tűztál a lángok alatt
            break;
        default: break;
    }
}
