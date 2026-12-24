#include "quest_props.h"

#include "effects.h"
#include "gfx.h"
#include "journal.h"

// Egy darab: hely, fél szélesség, magasság, fél mélység, a teteje mérete, csempe, szín.
// turn: elfordítva a függőleges, lean: megdöntve a mélységi tengely körül (256 a teljes kör).
typedef struct
{
    int8_t x, y, z;
    uint8_t w, h, d, top, tile;
    rgb color;
    int8_t turn, lean;
    uint8_t bright; // A napszak nem sötétíti
} Piece;

#define C(r, g, b) RGB15(r, g, b)
#define WOOD  C(24, 16, 9)
#define DARKW C(16, 10, 6)
#define PALEW C(29, 22, 13)
#define IRON  C(17, 18, 21)
#define STEEL C(24, 25, 28)
#define GOLDY C(31, 25, 8)
#define BRASS C(26, 19, 8)
#define STONE C(19, 18, 19)
#define PALES C(25, 25, 24)
#define BONE  C(30, 29, 24)
#define PAGE  C(30, 28, 22)
#define INKY  C(6, 4, 7)
#define ICY   C(20, 27, 31)
#define REDDY C(28, 8, 7)

// --- Felvehető holmik ---------------------------------------------------------------

static const Piece sack[] = {
    { 0, 0, 0, 8, 7, 7, 34, TILE_CLOTH, C(22, 16, 9) }, { 0, 7, 0, 8, 5, 7, 14, TILE_CLOTH, C(24, 18, 11) },
    { 0, 11, 0, 4, 1, 4, 32, TILE_PLAIN, C(13, 8, 4) }, { 0, 12, 0, 3, 4, 3, 48, TILE_CLOTH, C(27, 21, 13) },
    { 0, 2, 7, 4, 4, 1, 32, TILE_STITCH, C(29, 12, 8) } };
static const Piece bottle[] = {
    { 0, 0, 0, 4, 8, 4, 32, TILE_PLAIN, C(8, 22, 11) }, { 0, 8, 0, 4, 3, 4, 14, TILE_PLAIN, C(11, 26, 14) },
    { 0, 11, 0, 2, 4, 2, 32, TILE_PLAIN, C(11, 26, 14) }, { 0, 15, 0, 2, 2, 2, 32, TILE_LOG, C(27, 20, 11) },
    { 0, 2, 4, 3, 5, 1, 32, TILE_PLAIN, PAGE } };
static const Piece cup[] = {
    { 0, 0, 0, 5, 1, 5, 26, TILE_PLAIN, C(24, 28, 31) }, { 0, 1, 0, 1, 5, 1, 32, TILE_PLAIN, C(24, 28, 31) },
    { 0, 6, 0, 3, 3, 3, 54, TILE_PLAIN, C(20, 26, 31) }, { 0, 9, 0, 5, 5, 5, 36, TILE_PLAIN, C(22, 28, 31) },
    { 0, 13, 0, 4, 2, 4, 32, TILE_PLAIN, C(29, 13, 24), 0, 0, 1 } };
static const Piece cookie[] = {
    { 0, 0, 0, 9, 3, 9, 28, TILE_SAND, C(29, 20, 10) }, { 0, 0, 0, 9, 3, 9, 28, TILE_SAND, C(29, 20, 10), 32 },
    { -4, 3, 2, 2, 1, 2, 32, TILE_PLAIN, C(9, 5, 3) }, { 3, 3, 4, 2, 1, 1, 32, TILE_PLAIN, C(9, 5, 3) },
    { 1, 3, -4, 2, 1, 2, 32, TILE_PLAIN, C(9, 5, 3) }, { 5, 3, -1, 1, 1, 2, 32, TILE_PLAIN, C(29, 8, 9) },
    { -4, 0, -10, 2, 5, 1, 32, TILE_PLAIN, C(20, 13, 6) }, { 4, 0, -10, 2, 5, 1, 32, TILE_PLAIN, C(20, 13, 6) } };
static const Piece cone[] = {
    { 0, 0, 0, 5, 3, 5, 40, TILE_SCALES, C(18, 11, 6) }, { 0, 3, 0, 7, 4, 7, 26, TILE_SCALES, C(22, 14, 7) },
    { 0, 7, 0, 6, 4, 6, 20, TILE_SCALES, C(25, 16, 8) }, { 0, 11, 0, 4, 5, 4, 6, TILE_SCALES, C(27, 18, 9) },
    { 4, 12, 3, 2, 2, 2, 20, TILE_GEM, C(31, 9, 10), 0, 0, 1 }, { -4, 6, 4, 2, 2, 2, 20, TILE_GEM, C(9, 20, 31), 0, 0, 1 } };
static const Piece nut[] = {
    { 0, 0, 0, 6, 8, 6, 36, TILE_PLAIN, GOLDY }, { 0, 8, 0, 7, 4, 7, 16, TILE_SCALES, C(19, 11, 5) },
    { 0, 12, 0, 1, 3, 1, 32, TILE_LOG, C(14, 9, 5) }, { 9, 0, 4, 4, 5, 4, 34, TILE_PLAIN, C(29, 22, 7) },
    { 9, 5, 4, 5, 3, 5, 14, TILE_SCALES, C(17, 10, 5) } };
static const Piece thought[] = {
    { 0, 6, 0, 8, 6, 5, 32, TILE_PLAIN, C(25, 27, 31), 0, 0, 1 }, { 0, 12, 0, 6, 3, 4, 20, TILE_PLAIN, C(29, 30, 31), 0, 0, 1 },
    { 0, 4, 0, 5, 2, 4, 40, TILE_PLAIN, C(20, 22, 29), 0, 0, 1 }, { -5, 1, 2, 2, 2, 2, 32, TILE_PLAIN, C(22, 24, 30), 0, 0, 1 },
    { 0, 8, 5, 1, 4, 1, 32, TILE_PLAIN, C(17, 8, 25) }, { 0, 6, 5, 1, 1, 1, 32, TILE_PLAIN, C(17, 8, 25) } };
static const Piece shard[] = {
    { 0, 1, 0, 9, 3, 2, 32, TILE_PLAIN, BONE, 20 }, { -8, 0, 3, 3, 5, 3, 26, TILE_PLAIN, BONE }, { 8, 0, -3, 3, 5, 3, 26, TILE_PLAIN, BONE },
    { 3, 0, 6, 2, 4, 2, 0, TILE_PLAIN, C(27, 25, 20) } };
static const Piece paper[] = {
    { 0, 1, 0, 8, 1, 10, 32, TILE_PLAIN, PAGE, 10 }, { 2, 2, 1, 7, 1, 9, 32, TILE_PLAIN, C(31, 30, 26), -14 },
    { 2, 3, -4, 5, 1, 1, 32, TILE_PLAIN, INKY, -14 }, { 2, 3, -1, 5, 1, 1, 32, TILE_PLAIN, INKY, -14 },
    { 2, 3, 2, 4, 1, 1, 32, TILE_PLAIN, INKY, -14 }, { 4, 3, 6, 2, 1, 2, 32, TILE_GEM, REDDY } };
static const Piece note[] = {
    { 0, 1, 0, 9, 1, 8, 32, TILE_PLAIN, C(22, 28, 30) }, { -4, 2, 3, 3, 3, 2, 32, TILE_PLAIN, INKY }, { -2, 5, 3, 1, 10, 1, 32, TILE_PLAIN, INKY },
    { 5, 2, 3, 3, 3, 2, 32, TILE_PLAIN, INKY }, { 7, 5, 3, 1, 10, 1, 32, TILE_PLAIN, INKY }, { 2, 13, 3, 5, 3, 1, 32, TILE_PLAIN, INKY } };
static const Piece herb[] = {
    { -4, 0, 0, 2, 11, 2, 10, TILE_LEAVES, C(9, 24, 8), 0, 8 }, { 4, 0, 1, 2, 10, 2, 10, TILE_LEAVES, C(12, 27, 9), 0, -9 },
    { 0, 0, -2, 2, 14, 2, 10, TILE_LEAVES, C(14, 30, 11) }, { 0, 13, -2, 3, 3, 3, 16, TILE_PLAIN, C(31, 21, 29) },
    { -6, 10, 0, 2, 3, 2, 16, TILE_PLAIN, C(31, 26, 9) }, { 6, 9, 1, 2, 3, 2, 16, TILE_PLAIN, C(31, 26, 9) } };
static const Piece shrooms[] = {
    { 0, 0, 0, 8, 8, 7, 30, TILE_CLOTH, C(22, 16, 9) }, { 0, 7, 0, 8, 2, 7, 36, TILE_STITCH, C(26, 20, 12) },
    { -4, 9, 1, 2, 3, 2, 32, TILE_STEM, PAGE }, { -4, 12, 1, 5, 4, 5, 14, TILE_CAP, C(30, 9, 7) },
    { 4, 9, -1, 2, 5, 2, 32, TILE_STEM, PAGE }, { 4, 14, -1, 4, 3, 4, 14, TILE_CAP, C(28, 14, 6) } };
static const Piece crate[] = {
    { 0, 0, 0, 10, 12, 9, 32, TILE_PLANKS, C(26, 18, 9) }, { -9, 0, 0, 2, 13, 10, 32, TILE_LOG, DARKW }, { 9, 0, 0, 2, 13, 10, 32, TILE_LOG, DARKW },
    { 0, 12, 0, 11, 2, 10, 32, TILE_PLANKS, C(30, 22, 12) }, { 0, 4, 9, 4, 5, 1, 32, TILE_PLATE, IRON } };
static const Piece parts_[] = {
    { 0, 0, 0, 10, 9, 8, 34, TILE_PLANKS, C(23, 16, 9) }, { -4, 9, 0, 4, 5, 2, 32, TILE_STUDS, BRASS, 16 }, { 4, 9, 2, 2, 8, 2, 32, TILE_RINGS, STEEL },
    { 5, 9, -4, 3, 4, 3, 20, TILE_RIVET, IRON }, { 0, 3, 8, 11, 2, 1, 32, TILE_PLATE, IRON } };
static const Piece planks[] = {
    { 0, 0, 0, 16, 2, 4, 32, TILE_PLANKS, C(24, 17, 10), 6 }, { 1, 2, 1, 15, 2, 4, 32, TILE_PLANKS, C(28, 20, 12), -12 },
    { -1, 4, 0, 14, 2, 3, 32, TILE_PLANKS, C(21, 15, 9), 20 }, { -8, 6, 1, 1, 1, 1, 32, TILE_PLATE, STEEL } };
static const Piece watch[] = {
    { 0, 1, 0, 8, 3, 8, 30, TILE_PLATE, GOLDY }, { 0, 1, 0, 8, 3, 8, 30, TILE_PLATE, GOLDY, 32 }, { 0, 4, 0, 6, 1, 6, 32, TILE_PLAIN, C(31, 30, 26) },
    { 0, 5, -2, 1, 1, 3, 32, TILE_PLAIN, INKY }, { 2, 5, 0, 2, 1, 1, 32, TILE_PLAIN, INKY }, { 0, 1, -11, 2, 3, 3, 32, TILE_RINGS, BRASS } };
static const Piece slipper[] = {
    { -5, 1, 0, 4, 2, 9, 32, TILE_CLOTH, C(27, 13, 22) }, { -5, 3, 4, 4, 4, 5, 22, TILE_QUILT, C(30, 17, 25) }, { -5, 6, 8, 2, 2, 2, 20, TILE_PLAIN, WHITE },
    { 5, 1, -2, 4, 2, 9, 32, TILE_CLOTH, C(27, 13, 22), 12 }, { 5, 3, 2, 4, 4, 5, 22, TILE_QUILT, C(30, 17, 25), 12 } };
static const Piece pants[] = {
    { 0, 3, -4, 9, 3, 4, 32, TILE_STRIPES, C(21, 24, 31) }, { -5, 2, 5, 4, 3, 6, 32, TILE_STRIPES, C(24, 27, 31), 8 }, { 5, 2, 5, 4, 3, 6, 32, TILE_STRIPES, C(24, 27, 31), -8 },
    { 0, 6, -7, 9, 1, 2, 32, TILE_STITCH, REDDY } };
static const Piece balloons[] = {
    { 0, 0, 0, 7, 8, 6, 28, TILE_CLOTH, C(22, 16, 9) }, { 0, 8, 0, 1, 14, 1, 32, TILE_PLAIN, PAGE }, { 0, 22, 0, 5, 9, 5, 24, TILE_PLAIN, REDDY },
    { -7, 17, 2, 4, 8, 4, 24, TILE_PLAIN, C(9, 18, 30) }, { 7, 19, -1, 4, 8, 4, 24, TILE_PLAIN, C(31, 25, 6) } };

// --- Nyomok --------------------------------------------------------------------------

static const Piece tracks[] = {
    { -6, 0, 10, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), 6 }, { -10, 0, 10, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), -6 },
    { 6, 0, -2, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), 6 }, { 10, 0, -2, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), -6 },
    { -6, 0, -14, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), 6 }, { -10, 0, -14, 2, 1, 4, 20, TILE_PLAIN, C(8, 5, 3), -6 } };
static const Piece feather[] = {
    { 0, 1, 0, 4, 1, 10, 32, TILE_PLAIN, C(31, 31, 29), 16 }, { 0, 2, 0, 1, 1, 13, 32, TILE_PLAIN, C(26, 23, 17), 16 },
    { 10, 1, 8, 3, 1, 7, 32, TILE_PLAIN, C(28, 28, 27), -30 }, { -9, 1, -7, 2, 1, 6, 32, TILE_PLAIN, C(31, 31, 29), 50 } };
static const Piece spill[] = {
    { 0, 0, 0, 14, 1, 10, 26, TILE_WATER, C(28, 15, 5), 9 }, { 12, 0, 8, 6, 1, 5, 26, TILE_WATER, C(28, 15, 5) }, { -6, 1, 2, 2, 2, 2, 24, TILE_PLAIN, C(30, 11, 4) },
    { 4, 1, -3, 3, 2, 2, 24, TILE_PLAIN, C(13, 25, 8) }, { 10, 1, 7, 4, 1, 3, 32, TILE_PLATE, STEEL }, { 17, 1, 7, 5, 1, 1, 32, TILE_LOG, WOOD } };
static const Piece arrow[] = {
    { 0, 0, 0, 1, 24, 1, 32, TILE_LOG, PALEW, 0, 14 }, { -10, 21, 0, 3, 6, 1, 32, TILE_PLAIN, REDDY, 0, 14 }, { -10, 21, 0, 1, 6, 3, 32, TILE_PLAIN, C(31, 30, 27), 0, 14 } };
static const Piece buoy[] = {
    { 0, 0, 0, 8, 3, 8, 32, TILE_PLAIN, C(14, 12, 12) }, { 0, 3, 0, 8, 9, 8, 22, TILE_STRIPES, C(31, 14, 6) }, { 0, 12, 0, 2, 20, 2, 32, TILE_LOG, WOOD },
    { 7, 24, 0, 6, 8, 1, 32, TILE_CHECKS, WHITE } };
static const Piece camp[] = {
    { -14, 0, -6, 12, 18, 12, 0, TILE_CANVAS, C(27, 22, 13) }, { -14, 0, 6, 4, 10, 1, 0, TILE_DARK, C(9, 6, 5) }, { 12, 0, 4, 3, 4, 8, 24, TILE_LOG, DARKW, 24 },
    { 12, 0, 4, 3, 4, 8, 24, TILE_LOG, DARKW, -24 }, { 12, 0, 4, 5, 3, 5, 20, TILE_ROCK, C(10, 9, 10) }, { 10, 0, -12, 6, 7, 5, 28, TILE_LEATHER, C(22, 14, 8) },
    { 10, 7, -12, 5, 3, 4, 26, TILE_STITCH, C(25, 17, 10) } };
static const Piece flag[] = {
    { 0, 0, 0, 7, 4, 7, 22, TILE_ROCK, STONE }, { 0, 4, 0, 2, 52, 2, 28, TILE_LOG, PALEW }, { 0, 56, 0, 3, 4, 3, 12, TILE_PLATE, GOLDY },
    { 11, 38, 0, 10, 16, 1, 32, TILE_CLOTH, REDDY }, { 11, 43, 0, 6, 6, 2, 32, TILE_PLAIN, GOLDY }, { 23, 41, 0, 3, 10, 1, 32, TILE_CLOTH, C(24, 6, 6) } };

// --- Munkahelyek -----------------------------------------------------------------------

static const Piece goat[] = {
    { 0, 22, 0, 20, 3, 13, 32, TILE_PLANKS, WOOD }, { -17, 0, 10, 2, 22, 2, 32, TILE_LOG, DARKW }, { 17, 0, 10, 2, 22, 2, 32, TILE_LOG, DARKW },
    { -17, 0, -10, 2, 22, 2, 32, TILE_LOG, DARKW }, { 17, 0, -10, 2, 22, 2, 32, TILE_LOG, DARKW }, { 0, 25, 0, 9, 1, 14, 32, TILE_CHECKS, REDDY },
    { 0, 3, 0, 6, 9, 11, 28, TILE_HAIR, C(30, 29, 26) }, { 0, 8, 13, 4, 7, 5, 26, TILE_PLAIN, C(30, 29, 26) }, { -3, 15, 11, 1, 6, 1, 10, TILE_RIBS, C(20, 16, 11), 0, 10 },
    { 3, 15, 11, 1, 6, 1, 10, TILE_RIBS, C(20, 16, 11), 0, -10 }, { 0, 5, 16, 2, 4, 2, 10, TILE_HAIR, C(26, 24, 20) }, { 0, 7, 18, 2, 2, 1, 32, TILE_GEM, GOLDY } };
static const Piece sleeper[] = { { 0, 0, -10, 12, 26, 4, 28, TILE_ROCK, STONE }, { -14, 0, -6, 4, 8, 4, 32, TILE_LOG, DARKW }, { -14, 8, -6, 3, 6, 3, 22, TILE_PLAIN, C(9, 23, 12) } };
static const Piece cauldron[] = {
    { 0, 0, 8, 12, 4, 3, 24, TILE_LOG, DARKW }, { 0, 0, -8, 12, 4, 3, 24, TILE_LOG, DARKW }, { 0, 1, 0, 8, 7, 8, 8, TILE_FLAME, C(31, 17, 5), 16, 0, 1 },
    { 0, 9, 0, 10, 5, 10, 46, TILE_PLATE, C(9, 9, 12) }, { 0, 14, 0, 14, 11, 14, 28, TILE_PLATE, C(12, 12, 15) }, { 0, 25, 0, 14, 2, 14, 32, TILE_RIVET, IRON },
    { 0, 26, 0, 11, 2, 11, 32, TILE_WATER, C(14, 29, 8), 0, 0, 1 }, { -16, 19, 0, 2, 4, 3, 32, TILE_RINGS, STEEL }, { 16, 19, 0, 2, 4, 3, 32, TILE_RINGS, STEEL },
    { 4, 26, 0, 1, 20, 1, 32, TILE_LOG, PALEW, 0, -14 }, { -19, 0, 0, 1, 40, 1, 32, TILE_LOG, WOOD, 0, -8 }, { 19, 0, 0, 1, 40, 1, 32, TILE_LOG, WOOD, 0, 8 } };
static const Piece bark[] = {
    { 0, 0, 0, 17, 10, 16, 24, TILE_BARK, C(18, 12, 7) }, { 0, 10, 0, 13, 44, 12, 26, TILE_BARK, C(21, 14, 8) }, { -16, 38, 0, 3, 16, 3, 20, TILE_BARK, C(18, 12, 7), 0, 26 },
    { 16, 34, 0, 3, 16, 3, 20, TILE_BARK, C(18, 12, 7), 0, -28 }, { 0, 54, 0, 22, 14, 20, 20, TILE_LEAVES, C(12, 23, 8) }, { 0, 18, 12, 8, 20, 1, 32, TILE_PLANKS, PALEW },
    { -4, 30, 13, 2, 4, 1, 32, TILE_PLAIN, INKY }, { 4, 30, 13, 2, 4, 1, 32, TILE_PLAIN, INKY }, { 0, 22, 13, 4, 2, 1, 32, TILE_PLAIN, INKY } };
static const Piece drums[] = {
    { -12, 0, 0, 10, 20, 10, 36, TILE_STRIPES, C(26, 9, 7) }, { -12, 20, 0, 12, 3, 12, 32, TILE_PLAIN, C(31, 28, 21) }, { -12, 17, 0, 12, 2, 12, 32, TILE_RINGS, BRASS },
    { 13, 0, 4, 8, 14, 8, 36, TILE_STRIPES, C(8, 16, 26) }, { 13, 14, 4, 9, 3, 9, 32, TILE_PLAIN, C(31, 28, 21) }, { 13, 12, 4, 9, 1, 9, 32, TILE_RINGS, BRASS },
    { -14, 24, 2, 9, 1, 1, 32, TILE_LOG, PALEW, 20 }, { -5, 24, -1, 2, 2, 2, 28, TILE_CLOTH, REDDY }, { -11, 24, -3, 9, 1, 1, 32, TILE_LOG, PALEW, -16 },
    { 6, 0, -14, 6, 26, 5, 30, TILE_LOG, WOOD }, { 6, 26, -14, 7, 2, 6, 32, TILE_LEATHER, C(28, 22, 14) } };
static const Piece tub[] = {
    { 0, 0, 0, 20, 14, 16, 36, TILE_PLANKS, C(25, 16, 9) }, { 0, 3, 0, 21, 2, 17, 32, TILE_PLATE, IRON }, { 0, 10, 0, 22, 2, 18, 32, TILE_PLATE, IRON },
    { 0, 13, 0, 19, 2, 15, 32, TILE_WATER, C(22, 5, 15) }, { -8, 14, 3, 3, 3, 3, 26, TILE_PLAIN, C(25, 7, 19) }, { -2, 14, 7, 3, 3, 3, 26, TILE_PLAIN, C(20, 5, 17) },
    { 7, 14, -4, 3, 3, 3, 26, TILE_PLAIN, C(25, 7, 19) }, { 12, 14, 5, 3, 3, 3, 26, TILE_PLAIN, C(14, 25, 8) }, { 26, 0, 6, 5, 7, 6, 32, TILE_PLANKS, WOOD } };
static const Piece dough[] = {
    { 0, 0, 0, 20, 12, 13, 38, TILE_PLANKS, C(26, 18, 10) }, { 0, 9, 0, 22, 2, 15, 32, TILE_LOG, DARKW }, { 0, 11, 0, 18, 6, 11, 24, TILE_PLAIN, C(31, 29, 22) },
    { -5, 16, 1, 8, 5, 7, 18, TILE_PLAIN, C(31, 30, 25) }, { 20, 0, 12, 4, 10, 4, 30, TILE_PLAIN, C(20, 27, 12) }, { 20, 10, 12, 2, 4, 2, 32, TILE_LOG, PALEW },
    { 20, 3, 16, 3, 4, 1, 32, TILE_PLAIN, PAGE } };
static const Piece safe[] = {
    { 0, 0, 0, 17, 34, 13, 32, TILE_PLATE, C(14, 16, 21) }, { 0, 3, 13, 14, 28, 1, 32, TILE_RIVET, C(18, 20, 26) }, { 0, 14, 14, 5, 7, 2, 28, TILE_RINGS, GOLDY },
    { 0, 16, 16, 1, 3, 1, 32, TILE_PLAIN, REDDY }, { 10, 12, 14, 2, 11, 2, 32, TILE_PLATE, STEEL }, { -15, 6, 13, 1, 6, 2, 32, TILE_PLATE, BRASS },
    { -15, 22, 13, 1, 6, 2, 32, TILE_PLATE, BRASS }, { 0, 34, 0, 18, 2, 14, 32, TILE_PLATE, BRASS }, { -12, 0, 9, 3, 2, 3, 32, TILE_PLATE, INKY } };
static const Piece chest[] = {
    { 0, 0, 0, 16, 11, 10, 32, TILE_PLANKS, C(25, 15, 8) }, { 0, 11, 0, 17, 7, 11, 22, TILE_PLANKS, C(28, 18, 9) }, { -11, 0, 0, 2, 19, 12, 26, TILE_PLATE, BRASS },
    { 11, 0, 0, 2, 19, 12, 26, TILE_PLATE, BRASS }, { 0, 7, 10, 4, 6, 2, 32, TILE_PLATE, GOLDY }, { 0, 8, 12, 1, 3, 1, 32, TILE_PLAIN, INKY },
    { 0, 18, 0, 6, 2, 6, 24, TILE_RINGS, STEEL }, { 0, 20, 0, 1, 1, 4, 32, TILE_PLAIN, REDDY } };
static const Piece doorway[] = {
    { -15, 0, 0, 5, 50, 6, 30, TILE_ROCK, STONE }, { 15, 0, 0, 5, 50, 6, 30, TILE_ROCK, STONE }, { 0, 48, 0, 21, 9, 7, 28, TILE_ROCK, PALES },
    { 0, 0, 0, 10, 48, 2, 32, TILE_PLANKS, C(22, 13, 7) }, { 0, 10, 2, 10, 3, 1, 32, TILE_PLATE, IRON }, { 0, 36, 2, 10, 3, 1, 32, TILE_PLATE, IRON },
    { 5, 20, 2, 3, 7, 2, 32, TILE_PLATE, GOLDY }, { 5, 22, 4, 1, 3, 1, 32, TILE_PLAIN, INKY }, { 0, 51, 7, 3, 4, 1, 32, TILE_GEM, C(12, 25, 31), 0, 0, 1 } };
static const Piece easel[] = {
    { -10, 0, 2, 1, 46, 1, 32, TILE_LOG, WOOD, 0, -6 }, { 10, 0, 2, 1, 46, 1, 32, TILE_LOG, WOOD, 0, 6 }, { 0, 0, -10, 1, 42, 1, 32, TILE_LOG, DARKW },
    { 0, 15, 4, 13, 2, 3, 32, TILE_LOG, WOOD }, { 0, 17, 4, 13, 24, 1, 32, TILE_CANVAS, C(31, 30, 26) }, { 0, 24, 5, 5, 11, 1, 24, TILE_PLAIN, C(12, 23, 9) },
    { -8, 28, 5, 3, 3, 1, 32, TILE_PLAIN, C(10, 20, 8) }, { 8, 28, 5, 3, 3, 1, 32, TILE_PLAIN, C(10, 20, 8) }, { -2, 30, 6, 1, 2, 1, 32, TILE_PLAIN, INKY },
    { 2, 30, 6, 1, 2, 1, 32, TILE_PLAIN, INKY }, { 18, 0, 6, 5, 12, 5, 32, TILE_LOG, WOOD }, { 18, 12, 6, 6, 1, 5, 28, TILE_PLANKS, PALEW },
    { 15, 13, 7, 1, 1, 1, 32, TILE_PLAIN, REDDY }, { 18, 13, 5, 1, 1, 1, 32, TILE_PLAIN, C(8, 15, 29) }, { 21, 13, 7, 1, 1, 1, 32, TILE_PLAIN, GOLDY } };
static const Piece mirror[] = {
    { 0, 0, 0, 24, 6, 14, 32, TILE_PLANKS, C(23, 14, 8) }, { 0, 6, -6, 13, 40, 2, 30, TILE_ENGRAVED, GOLDY }, { 0, 10, -4, 10, 32, 1, 32, TILE_PLATE, C(22, 28, 31), 0, 0, 1 },
    { 0, 46, -6, 6, 5, 2, 10, TILE_GEM, REDDY }, { -4, 26, -3, 2, 14, 1, 32, TILE_PLAIN, WHITE, 0, -14, 1 }, { -21, 6, -8, 3, 34, 3, 32, TILE_CLOTH, C(26, 6, 8) },
    { 21, 6, -8, 3, 34, 3, 32, TILE_CLOTH, C(26, 6, 8) }, { 0, 0, 16, 10, 3, 4, 32, TILE_PLANKS, WOOD } };
static const Piece antler[] = {
    { 0, 0, 0, 14, 6, 11, 36, TILE_ROCK, PALES }, { 0, 5, 0, 13, 2, 10, 32, TILE_WATER, C(14, 25, 31) }, { 0, 6, -2, 3, 14, 3, 24, TILE_LOG, WOOD },
    { -8, 18, -2, 9, 3, 2, 32, TILE_RIBS, C(25, 20, 12), 0, -18 }, { 8, 18, -2, 9, 3, 2, 32, TILE_RIBS, C(25, 20, 12), 0, 18 }, { -15, 24, -2, 2, 18, 2, 12, TILE_RIBS, C(27, 22, 14), 0, 10 },
    { 15, 24, -2, 2, 18, 2, 12, TILE_RIBS, C(27, 22, 14), 0, -10 }, { -9, 22, -2, 2, 13, 2, 10, TILE_RIBS, C(27, 22, 14) }, { 9, 22, -2, 2, 13, 2, 10, TILE_RIBS, C(27, 22, 14) },
    { 12, 6, 8, 5, 3, 3, 30, TILE_PLAIN, C(31, 20, 27), 14 } };
static const Piece board_[] = {
    { -20, 0, 0, 2, 50, 2, 26, TILE_LOG, WOOD }, { 20, 0, 0, 2, 50, 2, 26, TILE_LOG, WOOD }, { 0, 18, 1, 24, 26, 1, 32, TILE_PLANKS, C(27, 20, 12) },
    { 0, 21, 2, 21, 20, 1, 32, TILE_CLOTH, C(31, 30, 26) }, { -8, 33, 3, 9, 3, 1, 32, TILE_PLAIN, REDDY }, { 11, 33, 3, 5, 3, 1, 32, TILE_PLAIN, REDDY },
    { -4, 26, 3, 13, 3, 1, 32, TILE_PLAIN, REDDY }, { 14, 0, 10, 4, 7, 4, 34, TILE_PLATE, STEEL }, { 14, 7, 10, 3, 1, 3, 32, TILE_PLAIN, REDDY }, { 15, 6, 10, 1, 12, 1, 32, TILE_LOG, PALEW, 0, -12 } };
static const Piece beam[] = {
    { -26, 0, 0, 6, 14, 9, 24, TILE_LOG, DARKW }, { 26, 0, 0, 6, 14, 9, 24, TILE_LOG, DARKW }, { 0, 14, 0, 34, 3, 5, 32, TILE_PLANKS, C(28, 20, 12) },
    { -30, 17, 0, 1, 14, 1, 32, TILE_LOG, WOOD }, { -26, 25, 0, 4, 5, 1, 32, TILE_STRIPES, REDDY }, { 30, 17, 0, 1, 14, 1, 32, TILE_LOG, WOOD }, { 34, 25, 0, 4, 5, 1, 32, TILE_STRIPES, REDDY } };
static const Piece cake[] = {
    { 0, 0, 0, 18, 8, 14, 30, TILE_PLANKS, WOOD }, { 0, 8, 0, 16, 1, 14, 32, TILE_PLATE, STEEL }, { 0, 9, 0, 14, 9, 12, 32, TILE_PLAIN, C(31, 24, 26) },
    { 0, 16, 0, 15, 3, 13, 30, TILE_QUILT, WHITE }, { 0, 19, 0, 10, 8, 9, 32, TILE_PLAIN, C(31, 27, 18) }, { 0, 25, 0, 11, 3, 10, 30, TILE_QUILT, C(31, 16, 21) },
    { 0, 28, 0, 6, 7, 6, 32, TILE_PLAIN, C(31, 24, 26) }, { 0, 34, 0, 7, 2, 7, 28, TILE_QUILT, WHITE }, { 0, 36, 0, 3, 4, 3, 16, TILE_PLAIN, REDDY },
    { -11, 19, 8, 2, 3, 2, 16, TILE_PLAIN, REDDY }, { 11, 19, 8, 2, 3, 2, 16, TILE_PLAIN, REDDY } };
static const Piece well[] = {
    { 0, 0, 0, 16, 15, 14, 30, TILE_ROCK, GOLDY }, { 0, 14, 0, 17, 3, 15, 32, TILE_ROCK, C(31, 28, 14) }, { 0, 15, 0, 12, 3, 10, 32, TILE_WATER, C(10, 18, 26) },
    { -14, 17, 0, 2, 24, 2, 32, TILE_LOG, C(29, 23, 8) }, { 14, 17, 0, 2, 24, 2, 32, TILE_LOG, C(29, 23, 8) }, { 0, 34, 0, 13, 2, 2, 32, TILE_LOG, WOOD },
    { 0, 41, 0, 20, 12, 16, 4, TILE_ROOF, C(31, 24, 8) }, { 0, 22, 0, 1, 12, 1, 32, TILE_LOG, PALEW }, { 0, 17, 0, 4, 6, 4, 38, TILE_PLANKS, WOOD }, { 20, 0, 8, 5, 4, 4, 30, TILE_PLAIN, C(31, 20, 27), 10 } };
static const Piece table[] = {
    { 0, 17, 0, 21, 3, 14, 32, TILE_PLANKS, C(27, 18, 10) }, { -17, 0, 10, 2, 17, 2, 32, TILE_LOG, DARKW }, { 17, 0, 10, 2, 17, 2, 32, TILE_LOG, DARKW },
    { -17, 0, -10, 2, 17, 2, 32, TILE_LOG, DARKW }, { 17, 0, -10, 2, 17, 2, 32, TILE_LOG, DARKW }, { -10, 20, 3, 5, 1, 4, 32, TILE_PLAIN, PAGE, 12 },
    { 0, 20, -4, 5, 1, 4, 32, TILE_PLAIN, C(31, 30, 26), -9 }, { 9, 20, 5, 4, 1, 5, 32, TILE_PLAIN, PAGE, 30 }, { 14, 20, -7, 2, 6, 2, 28, TILE_PLAIN, C(31, 29, 22) },
    { 14, 26, -7, 1, 3, 1, 0, TILE_FLAME, C(31, 23, 8), 0, 0, 1 }, { -9, 21, 3, 3, 1, 1, 32, TILE_PLAIN, INKY, 12 }, { 1, 21, -4, 3, 1, 1, 32, TILE_PLAIN, INKY, -9 } };
static const Piece feast[] = {
    { 0, 17, 0, 24, 3, 15, 32, TILE_PLANKS, C(27, 18, 10) }, { 0, 20, 0, 23, 1, 16, 32, TILE_CHECKS, C(31, 14, 12) }, { -20, 0, 10, 2, 17, 2, 32, TILE_LOG, DARKW }, { 20, 0, 10, 2, 17, 2, 32, TILE_LOG, DARKW },
    { -20, 0, -10, 2, 17, 2, 32, TILE_LOG, DARKW }, { 20, 0, -10, 2, 17, 2, 32, TILE_LOG, DARKW }, { 0, 21, 0, 9, 1, 7, 32, TILE_PLATE, STEEL }, { 0, 22, 0, 7, 6, 5, 20, TILE_SKIN, C(27, 14, 6) },
    { 8, 23, 0, 3, 2, 1, 32, TILE_PLAIN, BONE }, { -15, 21, 5, 3, 7, 3, 32, TILE_PLANKS, WOOD }, { -15, 28, 5, 3, 2, 3, 26, TILE_PLAIN, WHITE }, { 15, 21, -5, 5, 5, 4, 20, TILE_CAP, C(30, 11, 8) },
    { 14, 21, 8, 4, 3, 4, 22, TILE_SAND, C(29, 21, 11) }, { 0, 0, 22, 18, 9, 4, 32, TILE_PLANKS, WOOD } };
static const Piece pipes[] = {
    { -16, 0, 0, 4, 34, 4, 32, TILE_RINGS, C(26, 14, 8) }, { -16, 32, 0, 5, 4, 5, 32, TILE_RIVET, BRASS }, { -2, 33, 0, 12, 3, 3, 32, TILE_PLATE, C(26, 14, 8) }, { 10, 30, 0, 5, 7, 5, 32, TILE_RIVET, BRASS },
    { 10, 14, 0, 4, 16, 4, 32, TILE_RINGS, C(26, 14, 8) }, { 10, 10, 0, 5, 5, 5, 32, TILE_RIVET, BRASS }, { 20, 11, 0, 8, 3, 3, 32, TILE_PLATE, C(26, 14, 8) }, { -2, 14, 6, 7, 7, 2, 28, TILE_RINGS, REDDY },
    { -2, 17, 8, 1, 3, 1, 32, TILE_PLATE, STEEL }, { -2, 0, 2, 3, 15, 3, 32, TILE_RINGS, IRON }, { -16, 14, 5, 4, 7, 1, 32, TILE_PLAIN, PAGE }, { -16, 16, 6, 1, 4, 1, 32, TILE_PLAIN, REDDY } };
static const Piece machine[] = {
    { 0, 0, 0, 18, 30, 13, 32, TILE_PLATE, C(27, 10, 7) }, { 0, 30, 0, 14, 8, 11, 24, TILE_PLATE, BRASS }, { 0, 38, 0, 6, 8, 6, 20, TILE_RIVET, STEEL }, { -9, 14, 13, 3, 4, 4, 32, TILE_PLATE, STEEL },
    { 9, 14, 13, 3, 4, 4, 32, TILE_PLATE, STEEL }, { 0, 3, 15, 16, 2, 5, 32, TILE_RINGS, IRON }, { -9, 5, 16, 3, 4, 3, 34, TILE_PLAIN, WHITE }, { 9, 5, 16, 3, 4, 3, 34, TILE_PLAIN, WHITE },
    { 0, 20, 13, 5, 7, 1, 32, TILE_PLAIN, PAGE }, { 1, 22, 14, 1, 4, 1, 32, TILE_PLAIN, REDDY, 0, 10 }, { 20, 12, 0, 3, 22, 3, 32, TILE_RINGS, BRASS } };
static const Piece stove[] = {
    { 0, 0, 0, 18, 4, 14, 32, TILE_ROCK, STONE }, { 0, 4, 0, 16, 24, 12, 32, TILE_PLATE, C(11, 11, 14) }, { 0, 7, 12, 10, 12, 1, 32, TILE_RIVET, IRON }, { 0, 9, 13, 7, 7, 1, 32, TILE_LAVA, C(31, 20, 8), 0, 0, 1 },
    { 0, 28, 0, 18, 2, 14, 32, TILE_PLATE, IRON }, { 9, 30, -6, 4, 26, 4, 32, TILE_RINGS, C(13, 13, 16) }, { 9, 56, -6, 6, 3, 6, 18, TILE_PLATE, IRON }, { -7, 30, 2, 6, 5, 6, 32, TILE_PLATE, STEEL }, { -14, 31, 2, 4, 1, 1, 32, TILE_LOG, WOOD } };
static const Piece runes[] = {
    { 0, 0, 0, 18, 6, 12, 26, TILE_ROCK, C(15, 15, 17) }, { 0, 6, 0, 13, 40, 6, 24, TILE_ROCK, C(20, 20, 23) }, { -5, 32, 5, 1, 9, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, 0, 1 }, { -3, 37, 5, 3, 1, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, 14, 1 },
    { 5, 31, 5, 1, 9, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, 12, 1 }, { 4, 34, 5, 4, 1, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, 0, 1 }, { 0, 18, 6, 1, 10, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, 0, 1 },
    { 0, 22, 6, 5, 1, 1, 32, TILE_PLAIN, C(12, 27, 31), 0, -16, 1 }, { 12, 4, 10, 1, 9, 1, 32, TILE_PLATE, STEEL, 0, -20 }, { -15, 0, 9, 4, 5, 4, 18, TILE_ROCK, STONE } };
static const Piece lamps[] = {
    { -22, 0, 0, 2, 38, 2, 32, TILE_LOG, DARKW }, { 0, 0, -8, 2, 46, 2, 32, TILE_LOG, DARKW }, { 22, 0, 0, 2, 38, 2, 32, TILE_LOG, DARKW }, { -22, 38, 0, 5, 9, 5, 32, TILE_GEM, C(31, 25, 9), 0, 0, 1 },
    { 0, 46, -8, 5, 9, 5, 32, TILE_GEM, C(12, 26, 31), 0, 0, 1 }, { 22, 38, 0, 5, 9, 5, 32, TILE_GEM, C(31, 12, 9), 0, 0, 1 }, { -22, 47, 0, 6, 4, 6, 6, TILE_PLATE, IRON }, { 0, 55, -8, 6, 4, 6, 6, TILE_PLATE, IRON }, { 22, 47, 0, 6, 4, 6, 6, TILE_PLATE, IRON } };
static const Piece strings[] = {
    { 0, 0, 0, 20, 5, 7, 30, TILE_LOG, DARKW }, { -17, 5, 0, 3, 46, 3, 26, TILE_LOG, C(26, 17, 9) }, { 17, 5, 0, 3, 34, 3, 26, TILE_LOG, C(26, 17, 9) }, { 0, 44, 0, 20, 4, 3, 32, TILE_LOG, C(28, 19, 10), 0, -11 },
    { -10, 5, 0, 1, 40, 1, 32, TILE_PLAIN, C(31, 29, 18), 0, 0, 1 }, { -4, 5, 0, 1, 38, 1, 32, TILE_PLAIN, C(31, 29, 18), 0, 0, 1 }, { 2, 5, 0, 1, 35, 1, 32, TILE_PLAIN, C(31, 29, 18), 0, 0, 1 }, { 8, 5, 0, 1, 33, 1, 32, TILE_PLAIN, C(31, 29, 18), 0, 0, 1 },
    { -17, 51, 0, 5, 5, 5, 14, TILE_GEM, C(14, 27, 31) } };
static const Piece guitar[] = {
    { 0, 0, 0, 12, 3, 8, 28, TILE_LOG, DARKW }, { 0, 3, -4, 1, 26, 1, 32, TILE_LOG, DARKW }, { 0, 6, 0, 11, 12, 3, 30, TILE_PLANKS, C(30, 15, 5) }, { 0, 17, 0, 8, 10, 3, 32, TILE_PLANKS, C(30, 15, 5) },
    { 0, 15, 3, 4, 7, 1, 32, TILE_PLAIN, INKY }, { 0, 27, 0, 2, 24, 2, 32, TILE_LOG, DARKW }, { 0, 50, 0, 4, 8, 2, 32, TILE_PLANKS, C(22, 11, 5) }, { 0, 9, 4, 5, 2, 1, 32, TILE_LOG, DARKW }, { -1, 10, 4, 0, 42, 1, 32, TILE_PLAIN, WHITE }, { 1, 10, 4, 0, 42, 1, 32, TILE_PLAIN, WHITE } };
static const Piece piano[] = {
    { 0, 0, -4, 24, 36, 7, 32, TILE_PLANKS, C(13, 7, 6) }, { 0, 14, 7, 24, 5, 6, 32, TILE_PLANKS, C(17, 9, 7) }, { 0, 19, 8, 22, 1, 4, 32, TILE_STRIPES, WHITE }, { -21, 0, 10, 2, 14, 2, 32, TILE_LOG, C(17, 9, 7) }, { 21, 0, 10, 2, 14, 2, 32, TILE_LOG, C(17, 9, 7) },
    { 0, 36, -4, 26, 2, 9, 32, TILE_PLANKS, C(19, 11, 8) }, { 0, 23, 4, 8, 9, 1, 32, TILE_PLAIN, PAGE }, { -18, 38, -4, 2, 7, 2, 32, TILE_PLAIN, C(31, 29, 22) }, { -18, 45, -4, 1, 4, 1, 0, TILE_FLAME, C(31, 23, 8), 0, 0, 1 }, { 0, 0, 23, 9, 11, 6, 32, TILE_LEATHER, C(24, 7, 8) } };
static const Piece organ[] = {
    { 0, 0, 0, 24, 18, 11, 32, TILE_PLANKS, C(21, 13, 8) }, { 0, 14, 13, 18, 3, 4, 32, TILE_STRIPES, WHITE }, { -19, 18, -3, 3, 24, 3, 32, TILE_PLATE, GOLDY }, { -12, 18, -3, 3, 32, 3, 32, TILE_PLATE, GOLDY }, { -4, 18, -3, 3, 40, 3, 32, TILE_PLATE, GOLDY },
    { 4, 18, -3, 3, 40, 3, 32, TILE_PLATE, GOLDY }, { 12, 18, -3, 3, 32, 3, 32, TILE_PLATE, GOLDY }, { 19, 18, -3, 3, 24, 3, 32, TILE_PLATE, GOLDY }, { 0, 18, 1, 24, 6, 1, 32, TILE_ENGRAVED, C(25, 16, 9) }, { 0, 0, 22, 10, 9, 5, 32, TILE_LEATHER, C(24, 7, 8) } };
static const Piece scraps[] = {
    { 0, 0, 0, 22, 4, 16, 28, TILE_ROCK, STONE }, { -10, 4, 5, 6, 2, 5, 32, TILE_GEM, C(18, 10, 27), 8 }, { 4, 4, 7, 6, 2, 5, 32, TILE_GEM, C(28, 13, 22), -12 }, { 13, 4, -3, 5, 2, 6, 32, TILE_GEM, C(12, 22, 30), 20 },
    { -3, 4, -7, 6, 2, 5, 32, TILE_GEM, C(30, 23, 9), 5 }, { -15, 4, -6, 4, 2, 5, 32, TILE_GEM, C(12, 26, 13), -6 }, { 0, 14, 0, 6, 6, 1, 32, TILE_GEM, C(22, 14, 31), 20, 10, 1 } };
static const Piece drips[] = {
    { -14, 0, 0, 8, 22, 8, 10, TILE_ROCK, C(18, 21, 24) }, { 2, 0, -5, 10, 40, 10, 10, TILE_ROCK, C(20, 23, 26) }, { 16, 0, 2, 7, 16, 7, 12, TILE_ROCK, C(18, 21, 24) }, { -4, 0, 12, 10, 3, 7, 32, TILE_WATER, C(12, 23, 29) },
    { 2, 14, 7, 6, 7, 1, 32, TILE_PLAIN, PAGE }, { 3, 17, 8, 1, 3, 1, 32, TILE_PLAIN, INKY }, { -14, 22, 0, 2, 3, 2, 6, TILE_GEM, C(12, 26, 31), 0, 0, 1 }, { 16, 16, 2, 2, 3, 2, 6, TILE_GEM, C(12, 26, 31), 0, 0, 1 } };
static const Piece wall[] = {
    { 0, 0, 0, 30, 34, 5, 32, TILE_ROCK, C(20, 18, 18) }, { -31, 0, 0, 3, 40, 7, 28, TILE_ROCK, STONE }, { 31, 0, 0, 3, 28, 7, 28, TILE_ROCK, STONE }, { -16, 16, 5, 7, 11, 1, 26, TILE_PLAIN, C(12, 26, 8) }, { -16, 13, 5, 1, 5, 1, 32, TILE_PLAIN, C(12, 26, 8) },
    { 2, 14, 5, 2, 12, 1, 32, TILE_PLAIN, C(28, 9, 21) }, { 2, 24, 5, 6, 3, 1, 32, TILE_PLAIN, C(28, 9, 21) }, { 2, 9, 5, 2, 3, 1, 32, TILE_PLAIN, C(28, 9, 21) }, { 18, 10, 5, 7, 14, 1, 20, TILE_PLAIN, C(9, 17, 30) }, { 24, 0, 14, 5, 9, 5, 36, TILE_PLANKS, WOOD }, { 24, 8, 14, 4, 2, 4, 26, TILE_PLAIN, WHITE } };
static const Piece rod[] = {
    { 0, 0, 0, 18, 8, 15, 22, TILE_ROCK, STONE }, { 0, 8, 0, 3, 74, 3, 16, TILE_PLATE, STEEL }, { 0, 82, 0, 4, 12, 4, 0, TILE_GEM, C(16, 26, 31), 0, 0, 1 }, { 0, 34, 0, 8, 2, 8, 32, TILE_RINGS, BRASS }, { 0, 50, 0, 6, 2, 6, 32, TILE_RINGS, BRASS }, { 0, 66, 0, 5, 2, 5, 32, TILE_RINGS, BRASS },
    { -15, 0, 5, 1, 42, 1, 32, TILE_LOG, PALEW, 0, -14 }, { 15, 0, 5, 1, 42, 1, 32, TILE_LOG, PALEW, 0, 14 } };
#define BLOCK(tone) { 0, 0, 0, 22, 4, 18, 26, TILE_SNOW, WHITE }, { 0, 3, 0, 18, 30, 14, 24, TILE_PLATE, tone }, { -15, 0, 9, 7, 16, 7, 14, TILE_PLATE, tone, 12 }, { 14, 0, 10, 7, 12, 7, 12, TILE_PLATE, tone, -14 }
static const Piece iced_letter[] = { BLOCK(ICY), { 0, 14, 14, 9, 11, 1, 32, TILE_PLAIN, PAGE }, { 0, 19, 15, 2, 3, 1, 24, TILE_PLAIN, REDDY }, { 0, 23, 15, 8, 1, 1, 32, TILE_PLAIN, C(22, 20, 15) } };
static const Piece iced_bell[] = { BLOCK(ICY), { 0, 11, 13, 9, 12, 2, 20, TILE_PLATE, GOLDY }, { 0, 10, 14, 10, 2, 1, 32, TILE_PLATE, BRASS }, { 0, 23, 13, 2, 4, 2, 32, TILE_PLATE, BRASS } };
static const Piece iced_hammer[] = { BLOCK(ICY), { 0, 21, 14, 9, 7, 2, 32, TILE_PLATE, IRON }, { 0, 7, 14, 2, 15, 1, 32, TILE_LOG, WOOD } };
static const Piece amber_clock[] = {
    { 0, 0, 0, 20, 4, 16, 26, TILE_ROCK, STONE }, { 0, 3, 0, 18, 32, 14, 24, TILE_PLATE, C(31, 20, 5) }, { -14, 0, 9, 7, 14, 7, 14, TILE_PLATE, C(31, 17, 4), 12 }, { 0, 13, 14, 8, 14, 1, 28, TILE_PLAIN, WHITE }, { 0, 20, 15, 1, 6, 1, 32, TILE_PLAIN, INKY }, { 2, 20, 15, 3, 1, 1, 32, TILE_PLAIN, INKY } };
static const Piece lava_block[] = {
    { 0, 0, 0, 22, 5, 18, 26, TILE_ROCK, C(10, 9, 10) }, { 0, 4, 0, 18, 32, 13, 24, TILE_LAVA, C(20, 13, 11) }, { -14, 0, 9, 7, 16, 7, 14, TILE_ROCK, C(12, 10, 11), 12 }, { 0, 10, 13, 9, 16, 1, 26, TILE_PLATE, STEEL }, { -10, 22, 13, 4, 6, 1, 26, TILE_PLATE, STEEL }, { 10, 22, 13, 4, 6, 1, 26, TILE_PLATE, STEEL }, { 0, 14, 14, 3, 8, 1, 14, TILE_GEM, C(31, 15, 5), 0, 0, 1 } };
static const Piece telescope[] = {
    { 0, 0, 0, 14, 3, 12, 28, TILE_ROCK, STONE }, { -8, 3, 0, 1, 30, 1, 32, TILE_LOG, WOOD, 0, -10 }, { 8, 3, 0, 1, 30, 1, 32, TILE_LOG, WOOD, 0, 10 }, { 0, 28, 0, 4, 6, 4, 32, TILE_RINGS, BRASS }, { 12, 24, 0, 6, 26, 6, 32, TILE_PLATE, C(29, 21, 9), 0, 40 },
    { -13, 47, 0, 8, 8, 8, 32, TILE_RIVET, BRASS, 0, 40 }, { -18, 51, 0, 6, 4, 6, 32, TILE_GEM, C(17, 27, 31), 0, 40, 1 }, { 16, 0, 10, 6, 14, 5, 32, TILE_LOG, WOOD }, { 16, 14, 10, 8, 1, 7, 32, TILE_STARS, C(12, 13, 25) } };
static const Piece anvil[] = {
    { 0, 0, 0, 10, 12, 9, 30, TILE_LOG, WOOD }, { 0, 12, 0, 8, 4, 6, 24, TILE_PLATE, C(13, 13, 16) }, { 0, 16, 0, 14, 6, 6, 32, TILE_PLATE, IRON }, { 16, 17, 0, 5, 4, 4, 8, TILE_PLATE, IRON, 0, -50 }, { 0, 22, 0, 9, 3, 6, 28, TILE_ENGRAVED, GOLDY }, { 0, 25, 0, 3, 1, 3, 28, TILE_GEM, C(12, 27, 31), 0, 0, 1 }, { -9, 22, 7, 7, 2, 1, 32, TILE_LOG, PALEW, 20 }, { -3, 21, 10, 3, 4, 3, 32, TILE_PLATE, STEEL, 20 } };
static const Piece shell[] = {
    { 0, 0, 2, 22, 7, 17, 30, TILE_RIBS, C(29, 19, 23) }, { 0, 6, 2, 19, 2, 14, 32, TILE_PLAIN, C(31, 27, 29) }, { 0, 7, -11, 22, 24, 5, 34, TILE_RIBS, C(31, 21, 25) }, { 0, 30, -11, 22, 8, 5, 14, TILE_RIBS, C(31, 23, 27) }, { 0, 8, 3, 6, 9, 6, 24, TILE_PLAIN, WHITE, 0, 0, 1 }, { -13, 8, 7, 3, 5, 2, 10, TILE_MOSS, C(10, 23, 9) }, { 14, 8, 5, 3, 7, 2, 10, TILE_MOSS, C(10, 23, 9) } };
static const Piece clock_[] = {
    { 0, 0, 0, 15, 8, 10, 30, TILE_PLANKS, C(17, 10, 6) }, { 0, 8, 0, 11, 28, 8, 32, TILE_PLANKS, C(22, 13, 7) }, { 0, 11, 8, 7, 20, 1, 32, TILE_DARK, C(9, 6, 6) }, { 0, 14, 9, 3, 6, 1, 28, TILE_PLATE, GOLDY }, { 0, 20, 9, 1, 12, 1, 32, TILE_PLATE, BRASS }, { 0, 36, 0, 15, 18, 9, 28, TILE_PLANKS, C(25, 15, 8) },
    { 0, 38, 9, 10, 14, 1, 28, TILE_PLAIN, C(31, 30, 26) }, { 0, 45, 10, 1, 6, 1, 32, TILE_PLAIN, INKY }, { 3, 44, 10, 3, 1, 1, 32, TILE_PLAIN, INKY }, { 0, 54, 0, 12, 7, 8, 4, TILE_PLANKS, C(17, 10, 6) } };
static const Piece hourglass[] = {
    { 0, 0, 0, 14, 4, 14, 30, TILE_PLANKS, WOOD }, { 0, 4, 0, 10, 16, 10, 10, TILE_PLAIN, C(20, 26, 29) }, { 0, 4, 0, 8, 8, 8, 12, TILE_SAND, GOLDY }, { 0, 20, 0, 3, 16, 3, 100, TILE_PLAIN, C(20, 26, 29) }, { 0, 36, 0, 14, 4, 14, 28, TILE_PLANKS, WOOD }, { -11, 4, 0, 1, 32, 1, 32, TILE_LOG, PALEW }, { 11, 4, 0, 1, 32, 1, 32, TILE_LOG, PALEW }, { 0, 4, -11, 1, 32, 1, 32, TILE_LOG, PALEW }, { 5, 26, 9, 1, 9, 1, 32, TILE_PLAIN, INKY, 0, 12 } };

// --- Védeni való és hívóhelyek -------------------------------------------------------------

static const Piece gong[] = {
    { -20, 0, 0, 3, 50, 3, 28, TILE_LOG, C(24, 8, 6) }, { 20, 0, 0, 3, 50, 3, 28, TILE_LOG, C(24, 8, 6) }, { 0, 48, 0, 27, 4, 4, 34, TILE_LOG, C(27, 10, 7) }, { 0, 14, 0, 11, 30, 2, 32, TILE_PLATE, GOLDY }, { 0, 19, 0, 15, 20, 2, 32, TILE_PLATE, GOLDY },
    { 0, 24, 2, 6, 10, 2, 26, TILE_RINGS, C(31, 29, 15) }, { -10, 42, 0, 1, 6, 1, 32, TILE_RINGS, IRON }, { 10, 42, 0, 1, 6, 1, 32, TILE_RINGS, IRON }, { 27, 0, 8, 1, 26, 1, 32, TILE_LOG, PALEW, 0, 8 }, { 24, 25, 8, 4, 6, 4, 28, TILE_CLOTH, REDDY } };
static const Piece altar[] = {
    { 0, 0, 0, 24, 5, 18, 30, TILE_ROCK, C(15, 15, 18) }, { 0, 5, 0, 16, 16, 11, 34, TILE_ENGRAVED, PALES }, { 0, 21, 0, 20, 4, 14, 32, TILE_ROCK, STONE }, { 0, 25, 0, 14, 1, 14, 32, TILE_CLOTH, C(17, 7, 24) }, { 0, 26, 0, 6, 4, 6, 40, TILE_PLATE, GOLDY }, { 0, 29, 0, 6, 8, 6, 0, TILE_FLAME, C(20, 12, 31), 16, 0, 1 },
    { -15, 25, 4, 2, 9, 2, 30, TILE_PLAIN, C(31, 29, 22) }, { 15, 25, 4, 2, 9, 2, 30, TILE_PLAIN, C(31, 29, 22) }, { -15, 34, 4, 1, 4, 1, 0, TILE_FLAME, C(31, 23, 8), 0, 0, 1 }, { 15, 34, 4, 1, 4, 1, 0, TILE_FLAME, C(31, 23, 8), 0, 0, 1 } };
static const Piece grave[] = {
    { 0, 0, 6, 14, 3, 20, 28, TILE_PATH, C(15, 10, 7) }, { 0, 2, 8, 9, 2, 14, 32, TILE_DARK, C(4, 3, 5) }, { 0, 0, -16, 13, 28, 4, 30, TILE_ROCK, STONE }, { 0, 28, -16, 13, 8, 4, 14, TILE_ROCK, STONE }, { 0, 13, -12, 1, 14, 1, 32, TILE_PLAIN, C(8, 8, 10) }, { 0, 21, -12, 5, 2, 1, 32, TILE_PLAIN, C(8, 8, 10) },
    { 19, 0, 6, 5, 7, 6, 14, TILE_PATH, C(18, 12, 8) }, { 20, 5, 5, 1, 24, 1, 32, TILE_LOG, PALEW, 0, -10 }, { -5, 3, 14, 1, 9, 1, 24, TILE_PLAIN, BONE, 0, -10 } };
static const Piece bed[] = {
    { 0, 0, 0, 15, 8, 25, 32, TILE_PLANKS, WOOD }, { 0, 8, 0, 14, 5, 23, 30, TILE_CLOTH, C(30, 29, 27) }, { 0, 12, 6, 15, 3, 18, 28, TILE_QUILT, C(13, 17, 29) }, { 0, 12, -17, 9, 5, 5, 24, TILE_PLAIN, WHITE }, { 0, 0, -26, 16, 28, 2, 28, TILE_PLANKS, DARKW }, { 0, 0, 26, 16, 14, 2, 30, TILE_PLANKS, DARKW }, { -13, 28, -26, 3, 4, 3, 16, TILE_PLATE, GOLDY }, { 13, 28, -26, 3, 4, 3, 16, TILE_PLATE, GOLDY } };
static const Piece snowpile[] = {
    { 0, 0, 0, 24, 9, 22, 24, TILE_SNOW, C(28, 30, 31) }, { 0, 9, 0, 17, 13, 16, 22, TILE_SNOW, WHITE }, { 0, 22, 0, 11, 11, 11, 20, TILE_SNOW, WHITE }, { 0, 26, 9, 2, 2, 8, 32, TILE_PLAIN, C(31, 15, 4) }, { -5, 29, 9, 2, 2, 1, 32, TILE_PLAIN, INKY }, { 5, 29, 9, 2, 2, 1, 32, TILE_PLAIN, INKY }, { 22, 12, 0, 1, 18, 1, 32, TILE_LOG, DARKW, 0, -30 }, { -14, 12, 0, 1, 18, 1, 32, TILE_LOG, DARKW, 0, 30 } };
static const Piece wardrobe[] = {
    { 0, 0, 0, 18, 4, 11, 32, TILE_PLANKS, DARKW }, { 0, 4, 0, 17, 44, 10, 32, TILE_PLANKS, C(21, 12, 7) }, { 0, 48, 0, 20, 5, 13, 26, TILE_PLANKS, DARKW }, { 0, 7, 10, 1, 38, 1, 32, TILE_DARK, INKY }, { -8, 9, 10, 6, 15, 1, 32, TILE_PLANKS, C(26, 16, 9) }, { 8, 9, 10, 6, 15, 1, 32, TILE_PLANKS, C(26, 16, 9) }, { -8, 27, 10, 6, 16, 1, 32, TILE_PLANKS, C(26, 16, 9) }, { 8, 27, 10, 6, 16, 1, 32, TILE_PLANKS, C(26, 16, 9) },
    { -3, 24, 11, 1, 4, 1, 32, TILE_PLATE, GOLDY }, { 3, 24, 11, 1, 4, 1, 32, TILE_PLATE, GOLDY }, { 0, 32, 11, 2, 3, 1, 32, TILE_PLAIN, C(31, 27, 6), 0, 0, 1 } };
static const Piece line[] = {
    { -28, 0, 0, 2, 46, 2, 28, TILE_LOG, WOOD }, { 28, 0, 0, 2, 46, 2, 28, TILE_LOG, WOOD }, { 0, 43, 0, 28, 1, 1, 32, TILE_PLAIN, PAGE }, { -18, 30, 0, 3, 13, 1, 32, TILE_STRIPES, REDDY }, { -16, 27, 0, 5, 4, 1, 32, TILE_STRIPES, REDDY }, { -3, 28, 0, 6, 15, 1, 32, TILE_CLOTH, C(29, 29, 31) }, { 9, 30, 0, 3, 13, 1, 32, TILE_CHECKS, C(9, 20, 29) }, { 11, 27, 0, 5, 4, 1, 32, TILE_CHECKS, C(9, 20, 29) }, { 21, 31, 0, 3, 12, 1, 32, TILE_STARS, C(29, 24, 9) } };
static const Piece nest[] = {
    { 0, 0, 0, 24, 8, 22, 34, TILE_STRAW, C(29, 23, 11) }, { 0, 0, 0, 24, 9, 22, 32, TILE_STRAW, C(26, 20, 9), 32 }, { 0, 7, 0, 18, 3, 17, 30, TILE_STRAW, C(20, 15, 7) }, { -6, 9, 3, 5, 10, 5, 18, TILE_PLAIN, C(31, 30, 26) }, { 6, 9, 5, 5, 9, 5, 18, TILE_PLAIN, C(30, 28, 23) }, { 0, 9, -7, 5, 11, 5, 18, TILE_PLAIN, C(31, 30, 26) }, { 19, 8, 0, 2, 1, 7, 32, TILE_PLAIN, WHITE, 20 } };
static const Piece tower[] = {
    { -14, 0, 14, 2, 46, 2, 32, TILE_LOG, WOOD }, { 14, 0, 14, 2, 46, 2, 32, TILE_LOG, WOOD }, { -14, 0, -14, 2, 46, 2, 32, TILE_LOG, WOOD }, { 14, 0, -14, 2, 46, 2, 32, TILE_LOG, WOOD }, { 0, 46, 0, 19, 3, 19, 32, TILE_PLANKS, C(26, 18, 10) }, { 0, 49, 18, 19, 9, 1, 32, TILE_PLANKS, C(22, 14, 8) }, { -18, 49, 0, 1, 9, 18, 32, TILE_PLANKS, C(22, 14, 8) }, { 18, 49, 0, 1, 9, 18, 32, TILE_PLANKS, C(22, 14, 8) }, { 0, 72, 0, 22, 12, 22, 2, TILE_ROOF, C(23, 9, 8) }, { 0, 49, 0, 3, 24, 3, 32, TILE_LOG, DARKW }, { 0, 0, 16, 5, 46, 1, 32, TILE_RINGS, PALEW } };
static const Piece barrels[] = {
    { -14, 0, 0, 10, 12, 10, 38, TILE_PLANKS, C(23, 13, 7) }, { -14, 12, 0, 12, 12, 12, 26, TILE_PLANKS, C(25, 15, 8) }, { -14, 4, 0, 12, 2, 12, 32, TILE_PLATE, IRON }, { -14, 18, 0, 12, 2, 12, 32, TILE_PLATE, IRON }, { 13, 0, 4, 9, 11, 9, 38, TILE_PLANKS, C(23, 13, 7) }, { 13, 11, 4, 11, 10, 11, 26, TILE_PLANKS, C(25, 15, 8) }, { 13, 9, 4, 12, 2, 12, 32, TILE_PLATE, IRON }, { -14, 9, 12, 2, 3, 3, 32, TILE_LOG, PALEW }, { 1, 0, 18, 4, 8, 4, 34, TILE_PLANKS, WOOD }, { 1, 8, 18, 4, 2, 4, 26, TILE_PLAIN, C(26, 5, 13) }, { 0, 24, -6, 8, 8, 8, 34, TILE_PLANKS, C(27, 17, 9) } };
static const Piece desk[] = {
    { -15, 0, 0, 6, 17, 11, 32, TILE_PLANKS, C(19, 12, 7) }, { 15, 0, 0, 6, 17, 11, 32, TILE_PLANKS, C(19, 12, 7) }, { 0, 17, 0, 24, 3, 14, 32, TILE_PLANKS, C(24, 15, 9) }, { -14, 20, -3, 7, 12, 6, 30, TILE_STRIPES, PAGE }, { 2, 20, 4, 6, 1, 5, 32, TILE_PLAIN, C(31, 30, 26), 10 }, { 14, 20, -5, 3, 2, 3, 24, TILE_PLATE, BRASS }, { 14, 22, -5, 1, 8, 1, 32, TILE_PLATE, BRASS }, { 14, 30, -5, 5, 5, 5, 16, TILE_PLAIN, C(12, 28, 13), 0, 0, 1 }, { -15, 6, 11, 4, 2, 1, 32, TILE_PLATE, GOLDY }, { 15, 6, 11, 4, 2, 1, 32, TILE_PLATE, GOLDY } };
static const Piece podium[] = {
    { 0, 0, 0, 22, 6, 18, 30, TILE_ROCK, STONE }, { 0, 6, 0, 10, 26, 7, 38, TILE_PLANKS, C(24, 15, 8) }, { 0, 32, 1, 14, 3, 10, 32, TILE_PLANKS, C(28, 19, 10) }, { 0, 35, 1, 8, 2, 6, 32, TILE_PLAIN, PAGE }, { 0, 14, 7, 5, 10, 1, 24, TILE_ENGRAVED, GOLDY }, { -13, 35, -4, 2, 8, 2, 32, TILE_PLAIN, C(31, 29, 22) }, { -13, 43, -4, 1, 4, 1, 0, TILE_FLAME, C(31, 23, 8), 0, 0, 1 } };
static const Piece treasure[] = {
    { 0, 0, 0, 22, 8, 18, 22, TILE_STUDS, GOLDY }, { 0, 7, -2, 13, 7, 11, 16, TILE_STUDS, C(31, 28, 13) }, { -15, 0, 11, 8, 8, 6, 32, TILE_PLANKS, C(23, 13, 7) }, { -15, 8, 7, 8, 7, 2, 28, TILE_PLANKS, C(26, 16, 9) }, { -15, 8, 11, 7, 2, 5, 24, TILE_STUDS, GOLDY }, { 9, 7, 6, 3, 5, 3, 10, TILE_GEM, REDDY, 0, 0, 1 }, { 3, 12, 2, 3, 4, 3, 10, TILE_GEM, C(9, 22, 31), 0, 0, 1 }, { 14, 5, -4, 2, 14, 2, 32, TILE_PLATE, STEEL, 0, -16 }, { -3, 14, -3, 5, 5, 5, 40, TILE_PLATE, C(31, 26, 9) } };
static const Piece shroom[] = {
    { 0, 0, 0, 12, 26, 11, 24, TILE_STEM, C(30, 27, 21) }, { 0, 24, 0, 27, 6, 25, 32, TILE_CAP, C(21, 9, 24) }, { 0, 30, 0, 27, 12, 25, 16, TILE_CAP, C(26, 12, 29) }, { -4, 13, 10, 2, 4, 1, 32, TILE_PLAIN, INKY }, { 4, 13, 10, 2, 4, 1, 32, TILE_PLAIN, INKY }, { 0, 8, 11, 3, 2, 1, 32, TILE_PLAIN, INKY }, { 21, 0, 8, 4, 9, 4, 24, TILE_STEM, C(30, 27, 21) }, { 21, 8, 8, 9, 7, 9, 14, TILE_CAP, C(26, 12, 29) }, { -20, 0, 10, 3, 6, 3, 24, TILE_STEM, C(30, 27, 21) }, { -20, 5, 10, 7, 6, 7, 14, TILE_CAP, C(21, 9, 24) } };
static const Piece stage_[] = {
    { 0, 0, 0, 40, 8, 26, 32, TILE_PLANKS, C(24, 15, 8) }, { -36, 8, -20, 3, 48, 3, 30, TILE_LOG, DARKW }, { 36, 8, -20, 3, 48, 3, 30, TILE_LOG, DARKW }, { 0, 54, -20, 41, 5, 4, 32, TILE_CLOTH, C(29, 23, 8) }, { -26, 8, -21, 9, 46, 2, 32, TILE_CLOTH, C(26, 6, 9) }, { 26, 8, -21, 9, 46, 2, 32, TILE_CLOTH, C(26, 6, 9) }, { 0, 8, -23, 18, 46, 1, 32, TILE_STARS, C(8, 9, 20) }, { 0, 8, 8, 1, 24, 1, 32, TILE_PLATE, STEEL }, { 0, 32, 8, 3, 5, 3, 24, TILE_RINGS, IRON }, { -22, 8, 21, 3, 4, 3, 24, TILE_GEM, GOLDY, 0, 0, 1 }, { 22, 8, 21, 3, 4, 3, 24, TILE_GEM, GOLDY, 0, 0, 1 }, { 0, 0, 30, 10, 4, 4, 32, TILE_PLANKS, WOOD } };
static const Piece bell[] = {
    { -18, 0, 0, 3, 46, 5, 28, TILE_LOG, WOOD }, { 18, 0, 0, 3, 46, 5, 28, TILE_LOG, WOOD }, { 0, 45, 0, 24, 5, 5, 28, TILE_LOG, DARKW }, { 0, 16, 0, 13, 5, 13, 26, TILE_PLATE, C(17, 22, 27) }, { 0, 21, 0, 10, 16, 10, 20, TILE_PLATE, C(20, 25, 30) }, { 0, 37, 0, 3, 8, 3, 32, TILE_RINGS, STEEL }, { 0, 11, 0, 3, 6, 3, 24, TILE_CLOTH, C(29, 28, 26) } };
static const Piece deejay[] = {
    { 0, 0, 0, 24, 22, 10, 32, TILE_STRIPES, C(14, 8, 27) }, { 0, 22, 0, 26, 3, 12, 32, TILE_PLATE, C(11, 11, 14) }, { -13, 25, 1, 9, 1, 8, 28, TILE_RINGS, INKY }, { 13, 25, 1, 9, 1, 8, 28, TILE_RINGS, INKY }, { -13, 26, 1, 2, 1, 2, 32, TILE_PLAIN, REDDY }, { 13, 26, 1, 2, 1, 2, 32, TILE_PLAIN, C(10, 26, 31) }, { 0, 25, 1, 2, 3, 5, 32, TILE_STUDS, GOLDY }, { -34, 0, -2, 8, 42, 8, 32, TILE_PLANKS, C(9, 8, 11) }, { 34, 0, -2, 8, 42, 8, 32, TILE_PLANKS, C(9, 8, 11) }, { -34, 6, 6, 6, 12, 1, 28, TILE_RINGS, STEEL }, { 34, 6, 6, 6, 12, 1, 28, TILE_RINGS, STEEL }, { -34, 25, 6, 4, 8, 1, 28, TILE_RINGS, STEEL }, { 34, 25, 6, 4, 8, 1, 28, TILE_RINGS, STEEL }, { 0, 8, 10, 8, 8, 1, 32, TILE_GEM, C(31, 10, 25), 0, 0, 1 } };
static const Piece butt[] = {
    { 0, 0, 0, 22, 3, 20, 26, TILE_ASH, C(17, 16, 17) }, { 0, 2, 0, 11, 24, 10, 32, TILE_LEATHER, C(29, 18, 8) }, { 0, 26, 0, 11, 2, 10, 32, TILE_PLATE, GOLDY }, { 0, 28, 0, 11, 26, 10, 32, TILE_PLAIN, C(31, 30, 28) }, { 0, 54, 0, 11, 5, 10, 26, TILE_ASH, C(12, 11, 12) }, { 0, 58, 0, 8, 4, 7, 20, TILE_LAVA, C(31, 14, 4), 0, 0, 1 } };
static const Piece totem[] = {
    { 0, 0, 0, 14, 5, 13, 28, TILE_ROCK, STONE }, { 0, 5, 0, 9, 17, 9, 32, TILE_LOG, C(26, 13, 6) }, { 0, 22, 0, 9, 17, 9, 32, TILE_LOG, C(12, 22, 22) }, { 0, 39, 0, 9, 17, 9, 32, TILE_LOG, C(28, 22, 8) }, { 20, 42, 0, 12, 9, 2, 32, TILE_STRIPES, C(26, 13, 6) }, { -20, 42, 0, 12, 9, 2, 32, TILE_STRIPES, C(26, 13, 6) }, { 0, 44, 12, 3, 4, 5, 8, TILE_PLAIN, C(31, 20, 5) }, { -4, 49, 9, 2, 3, 1, 32, TILE_PLAIN, INKY }, { 4, 49, 9, 2, 3, 1, 32, TILE_PLAIN, INKY }, { 0, 26, 9, 6, 4, 1, 32, TILE_PLAIN, C(30, 28, 22) }, { 0, 9, 9, 6, 3, 1, 32, TILE_PLAIN, INKY }, { 0, 56, 0, 4, 9, 4, 0, TILE_GEM, C(10, 22, 31), 0, 0, 1 } };
static const Piece mug[] = {
    { 0, 0, 0, 22, 5, 16, 28, TILE_ROCK, C(12, 10, 11) }, { 0, 5, 0, 13, 28, 12, 36, TILE_PLANKS, C(27, 17, 8) }, { 0, 10, 0, 14, 3, 13, 32, TILE_PLATE, IRON }, { 0, 26, 0, 15, 3, 14, 32, TILE_PLATE, IRON }, { 0, 32, 0, 14, 5, 13, 28, TILE_LAVA, C(31, 22, 9), 0, 0, 1 }, { 19, 12, 0, 6, 3, 3, 32, TILE_LOG, WOOD }, { 19, 24, 0, 6, 3, 3, 32, TILE_LOG, WOOD }, { 24, 12, 0, 2, 15, 3, 32, TILE_LOG, WOOD }, { -6, 36, 0, 1, 16, 1, 32, TILE_STRIPES, C(31, 12, 18), 0, 10 }, { 7, 37, 4, 6, 1, 6, 0, TILE_PLAIN, C(31, 25, 8) } };
static const Piece iceberg[] = {
    { 0, 0, 0, 34, 10, 26, 24, TILE_SNOW, C(27, 30, 31) }, { 12, 4, -6, 12, 34, 11, 10, TILE_PLATE, ICY, 8 }, { -20, 4, -4, 9, 24, 9, 10, TILE_PLATE, ICY, -10 }, { 0, 8, 6, 8, 20, 18, 32, TILE_PLANKS, C(20, 13, 8) }, { 0, 14, 25, 5, 16, 5, 10, TILE_PLANKS, C(23, 15, 9) }, { 0, 28, 6, 10, 3, 20, 32, TILE_LOG, DARKW }, { 0, 30, 2, 2, 34, 2, 28, TILE_LOG, WOOD }, { 7, 46, 2, 7, 13, 1, 32, TILE_RAGS, C(26, 27, 29) } };

// A THING_ lista sorrendjében. fx: S füst, F tűz, W gőz, G csillogás.
#define MODEL(name, high, fx) { name, sizeof(name) / sizeof(name[0]), high, fx }
static const struct { const Piece *pieces; uint8_t count, height; char fx; } models[THING_COUNT] = {
    [THING_SACK] = MODEL(sack, 16, 0), [THING_BOTTLE] = MODEL(bottle, 17, 0), [THING_CUP] = MODEL(cup, 16, 0), [THING_COOKIE] = MODEL(cookie, 8, 0),
    [THING_CONE] = MODEL(cone, 16, 0), [THING_NUT] = MODEL(nut, 15, 0), [THING_THOUGHT] = MODEL(thought, 16, 0), [THING_SHARD] = MODEL(shard, 6, 0),
    [THING_PAPER] = MODEL(paper, 5, 0), [THING_NOTE] = MODEL(note, 16, 0), [THING_HERB] = MODEL(herb, 16, 0), [THING_SHROOMS] = MODEL(shrooms, 17, 0),
    [THING_CRATE] = MODEL(crate, 14, 0), [THING_PARTS] = MODEL(parts_, 17, 0), [THING_PLANKS] = MODEL(planks, 7, 0), [THING_WATCH] = MODEL(watch, 6, 0),
    [THING_SLIPPER] = MODEL(slipper, 8, 0), [THING_PANTS] = MODEL(pants, 7, 0), [THING_BALLOONS] = MODEL(balloons, 31, 0),
    [THING_TRACKS] = MODEL(tracks, 2, 0), [THING_FEATHER] = MODEL(feather, 3, 0), [THING_SPILL] = MODEL(spill, 4, 'W'), [THING_ARROW] = MODEL(arrow, 26, 0),
    [THING_BUOY] = MODEL(buoy, 32, 0), [THING_CAMP] = MODEL(camp, 18, 'S'), [THING_FLAG] = MODEL(flag, 60, 0),
    [THING_GOAT] = MODEL(goat, 27, 0), [THING_SLEEPER] = MODEL(sleeper, 48, 0), [THING_CAULDRON] = MODEL(cauldron, 42, 'W'), [THING_BARK] = MODEL(bark, 68, 0),
    [THING_DRUMS] = MODEL(drums, 28, 0), [THING_TUB] = MODEL(tub, 18, 0), [THING_DOUGH] = MODEL(dough, 22, 0), [THING_SAFE] = MODEL(safe, 36, 0),
    [THING_CHEST] = MODEL(chest, 21, 0), [THING_DOOR] = MODEL(doorway, 57, 0), [THING_EASEL] = MODEL(easel, 46, 0), [THING_MIRROR] = MODEL(mirror, 51, 'G'),
    [THING_ANTLER] = MODEL(antler, 42, 'G'), [THING_BOARD] = MODEL(board_, 50, 0), [THING_BEAM] = MODEL(beam, 31, 0), [THING_CAKE] = MODEL(cake, 40, 0),
    [THING_WELL] = MODEL(well, 53, 'G'), [THING_TABLE] = MODEL(table, 29, 0), [THING_FEAST] = MODEL(feast, 30, 'W'), [THING_PIPES] = MODEL(pipes, 37, 'W'),
    [THING_MACHINE] = MODEL(machine, 46, 'S'), [THING_STOVE] = MODEL(stove, 59, 'S'), [THING_RUNES] = MODEL(runes, 46, 'G'), [THING_LAMPS] = MODEL(lamps, 59, 0),
    [THING_STRINGS] = MODEL(strings, 56, 'G'), [THING_GUITAR] = MODEL(guitar, 58, 0), [THING_PIANO] = MODEL(piano, 49, 0), [THING_ORGAN] = MODEL(organ, 58, 'S'),
    [THING_SCRAPS] = MODEL(scraps, 22, 'G'), [THING_DRIPS] = MODEL(drips, 40, 0), [THING_WALL] = MODEL(wall, 40, 0), [THING_ROD] = MODEL(rod, 94, 'G'),
    [THING_ICED_LETTER] = MODEL(iced_letter, 33, 0), [THING_ICED_BELL] = MODEL(iced_bell, 33, 0), [THING_ICED_HAMMER] = MODEL(iced_hammer, 33, 0),
    [THING_AMBER_CLOCK] = MODEL(amber_clock, 35, 'G'), [THING_LAVA_BLOCK] = MODEL(lava_block, 36, 'S'), [THING_TELESCOPE] = MODEL(telescope, 58, 'G'),
    [THING_ANVIL] = MODEL(anvil, 26, 'G'), [THING_SHELL] = MODEL(shell, 38, 0), [THING_CLOCK] = MODEL(clock_, 61, 0), [THING_HOURGLASS] = MODEL(hourglass, 40, 0),
    [THING_GONG] = MODEL(gong, 52, 0), [THING_ALTAR] = MODEL(altar, 38, 'S'), [THING_GRAVE] = MODEL(grave, 36, 0), [THING_BED] = MODEL(bed, 32, 0),
    [THING_SNOWPILE] = MODEL(snowpile, 33, 0), [THING_WARDROBE] = MODEL(wardrobe, 53, 0), [THING_LINE] = MODEL(line, 46, 0), [THING_NEST] = MODEL(nest, 20, 0),
    [THING_TOWER] = MODEL(tower, 84, 0), [THING_BARRELS] = MODEL(barrels, 32, 0), [THING_DESK] = MODEL(desk, 35, 0), [THING_PODIUM] = MODEL(podium, 47, 0),
    [THING_TREASURE] = MODEL(treasure, 19, 'G'), [THING_SHROOM] = MODEL(shroom, 42, 0), [THING_STAGE] = MODEL(stage_, 59, 0), [THING_BELL] = MODEL(bell, 50, 0),
    [THING_DEEJAY] = MODEL(deejay, 42, 0), [THING_BUTT] = MODEL(butt, 62, 'S'), [THING_TOTEM] = MODEL(totem, 65, 0), [THING_MUG] = MODEL(mug, 52, 'S'),
    [THING_ICEBERG] = MODEL(iceberg, 64, 0),
};

static int valid(int prop) { return (unsigned)prop < THING_COUNT && models[prop].count ? prop : THING_CRATE; }

int prop_model_height(int prop) { return models[valid(prop)].height; }

int prop_model_quads(int prop) { return models[valid(prop)].count * 5; }

void prop_model_draw(int prop, int32_t x, int32_t y, int32_t z, int frame)
{
    prop = valid(prop);
    int bright = 0;
    for (int i = 0; i < models[prop].count; i++)
    {
        const Piece *p = &models[prop].pieces[i];
        if (p->bright != bright)
            gfx_glow(bright = p->bright);
        Box box = { p->x, p->y, p->z, p->w, p->h, p->d, p->top, p->tile, p->tile, p->tile };
        if (!p->turn && !p->lean)
        {
            gfx_box(&box, p->color);
            continue;
        }
        // Az alja közepe körül fordul, így a hely ugyanaz marad.
        glPushMatrix();
        glTranslatef32(p->x * UNIT, p->y * UNIT, p->z * UNIT);
        if (p->turn)
            glRotateYi(p->turn * 128);
        if (p->lean)
            glRotateZi(p->lean * 128);
        box.x = box.y = box.z = 0;
        gfx_box(&box, p->color);
        glPopMatrix(1);
    }
    if (bright)
        gfx_glow(false);
    int32_t top = y + models[prop].height * UNIT * 2;
    switch (models[prop].fx)
    {
        case 'S': if (frame % 22 == 0) effects_rise(x, top, z, FX(0.2), 1, RGB15(20, 20, 22)); break;
        case 'W': if (frame % 16 == 0) effects_rise(x, top - FX(0.4), z, FX(0.3), 1, RGB15(29, 29, 30)); break;
        case 'G': if (frame % 40 == 0) effects_rise(x, top - FX(0.6), z, FX(0.5), 1, RGB15(31, 29, 18)); break;
        default: break;
    }
}
