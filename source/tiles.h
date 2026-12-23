// A textúralap csempéi. A sorrend megegyezik a tools/make_atlas.py listáival.

#ifndef TILES_H
#define TILES_H

typedef enum
{
    TILE_GRASS, TILE_GRASS2, TILE_FLOWERS, TILE_PATH, TILE_MOSS, TILE_ROCK, TILE_ASH, TILE_SNOW,
    TILE_SAND, TILE_WATER, TILE_PLANKS, TILE_BARK, TILE_LEAVES, TILE_WALL, TILE_ROOF, TILE_DOOR,
    TILE_CAP, TILE_STEM, TILE_DARK, TILE_CANVAS, TILE_ORE, TILE_LAVA, TILE_SNOW_LEAVES, TILE_LOG,
    TILE_SKIN, TILE_EYES, TILE_RASTA, TILE_CLOTH, TILE_LEATHER, TILE_MAIL, TILE_PLATE, TILE_BLADE,
    TILE_SMOKE, TILE_FLAME, TILE_SPARK, TILE_PLAIN, TILE_GEM, TILE_SHIELD, TILE_HAIR, TILE_STRAW,
    TILE_TENT_DOOR,
    TILE_DIGITS, // Három csempe, bennük négy-négy számjegy
    // A felszerelés szürke mintái a távoli hegyek melletti helyeken (GEAR)
    TILE_RIVET = 44, TILE_RIBS, TILE_ENGRAVED, TILE_SCALES,
    TILE_RINGS = 52, TILE_STUDS, TILE_STITCH, TILE_QUILT,
    TILE_RAGS = 60, TILE_STRIPES, TILE_STARS, TILE_CHECKS,
    // A koboldok külseje, a look.h listáinak sorrendjében
    TILE_PATTERN = 64,            // + mintázat - 1
    TILE_EYE = TILE_PATTERN + 7,
    TILE_PUPIL = TILE_EYE + 14,
    TILE_BROW = TILE_PUPIL + 8,
    TILE_MOUTH = TILE_BROW + 7,
    TILE_MARK = TILE_MOUTH + 12,  // + arcdísz - 1
    TILE_CURLS = TILE_MARK + 13,
    TILE_STRANDS,
    TILE_ROLES,
    // Négy 8x8-as részlet a gfx_billboard számára.
    ICON_OFFER, ICON_REWARD, ICON_SHOP, ICON_TALK,
} TileId;

#endif
