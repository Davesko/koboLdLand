// A kobold külseje: amit a játékos a születésekor választ. Csak adat és
// szabály, rajzolni a kobold modul rajzolja. A viselt tárgyak külseje: gear.h.

#ifndef LOOK_H
#define LOOK_H

#include <stdbool.h>

#include "rng.h"

// Mentésbe és hálózatra is így megy, bájtonként egy választás. A sorrend a
// LOOK_ listáé. Új választék csak a listák végére kerülhet.
typedef struct
{
    uint8_t skin, pattern, build, tail;
    uint8_t hair, hair_color, beard;
    uint8_t eyes, eye_size, eye_color, pupil, brows;
    uint8_t nose, nose_size, mouth;
    uint8_t ears, horns, horn_color;
    uint8_t marks, mark_color;
} KoboldLook;

_Static_assert(sizeof(KoboldLook) == 20, "A külső mérete a mentés és a protokoll része");

enum
{
    LOOK_SKIN, LOOK_PATTERN, LOOK_BUILD, LOOK_TAIL,
    LOOK_HAIR, LOOK_HAIR_COLOR, LOOK_BEARD,
    LOOK_EYES, LOOK_EYE_SIZE, LOOK_EYE_COLOR, LOOK_PUPIL, LOOK_BROWS,
    LOOK_NOSE, LOOK_NOSE_SIZE, LOOK_MOUTH,
    LOOK_EARS, LOOK_HORNS, LOOK_HORN_COLOR,
    LOOK_MARKS, LOOK_MARK_COLOR,
    LOOK_OPTIONS,
};

enum { BUILD_NORMAL, BUILD_THIN, BUILD_ROUND, BUILD_BIG, BUILD_TINY, BUILD_COUNT };

enum { TAIL_PLAIN, TAIL_THICK, TAIL_SPIKED, TAIL_TUFT, TAIL_STUB, TAIL_DEVIL, TAIL_FOX, TAIL_NONE, TAIL_COUNT };

enum
{
    HAIR_BALD, HAIR_SHORT, HAIR_SPIKY, HAIR_MOHAWK, HAIR_DREADS, HAIR_LONG, HAIR_PONYTAIL, HAIR_PIGTAILS,
    HAIR_BUN, HAIR_AFRO, HAIR_BOWL, HAIR_SWEPT, HAIR_BRAID, HAIR_MONK, HAIR_EMO, HAIR_CURLY,
    HAIR_PUNK, HAIR_MANE, HAIR_SAMURAI, HAIR_MESSY, HAIR_COUNT
};

enum
{
    BEARD_NONE, BEARD_GOAT, BEARD_FULL, BEARD_MUSTACHE, BEARD_BRAIDED, BEARD_SIDES, BEARD_CATFISH,
    BEARD_WIZARD, BEARD_COUNT
};

enum
{
    NOSE_SNUB, NOSE_BALL, NOSE_POTATO, NOSE_LONG, NOSE_HOOK, NOSE_PIG, NOSE_BEAK, NOSE_DOG, NOSE_HORN,
    NOSE_TRUNK, NOSE_FLAT, NOSE_NONE, NOSE_COUNT
};

enum
{
    EARS_NONE, EARS_BIG, EARS_FLOPPY, EARS_CAT, EARS_MOUSE, EARS_ELF, EARS_BAT, EARS_FIN, EARS_TORN,
    EARS_RABBIT, EARS_COUNT
};

enum
{
    HORNS_NONE, HORNS_SHORT, HORNS_CURVED, HORNS_RAM, HORNS_DEVIL, HORNS_UNICORN, HORNS_ANTLER,
    HORNS_ROW, HORNS_BROKEN, HORNS_BULL, HORNS_CROWN, HORNS_COUNT
};

#define EYES_COUNT   14
#define PUPIL_COUNT  8
#define BROWS_COUNT  8  // Az utolsó: nincs
#define MOUTH_COUNT  12
#define MARKS_COUNT  14 // Az első: nincs
#define SKINS_COUNT  8  // Mintázat, az első a sima
#define SIZES        5  // Szem- és orrméret, a 0 a közepes

typedef struct
{
    const char *title;
    uint8_t count;
    const char *const *names;
    const uint16_t *colors; // Színválasztéknál a színek, különben NULL
} LookOption;

extern const LookOption look_options[LOOK_OPTIONS];

static inline uint8_t *look_field(KoboldLook *look, int option) { return (uint8_t *)look + option; }
static inline int look_value(const KoboldLook *look, int option) { return ((const uint8_t *)look)[option]; }
uint16_t look_color(const KoboldLook *look, int option); // RGB15
int look_scale(int size); // SIZES közül: százalék

void look_clean(KoboldLook *look);        // Hibás érték helyett az első
KoboldLook look_first(void);              // Ezzel nyílik a karakterkészítő
KoboldLook look_random(Rng *rng);
void look_step(KoboldLook *look, int option, int d);   // A fajtájának járó következő érték
KoboldLook look_legacy(int old);          // Az 1. játékváltozatok egybájtos külseje

// A városlakók néhány szóval leírt külseje, a többit a sorszámuk adja.
// A három nép. A fő jegyéről ismerni meg: szarva csak a Szarvasnak van, nagy füle csak a
// Nagyfülűnek, a Bozontos pedig csupa szőr. Így a külső magában is megmondja.
typedef enum { BREED_HORNED, BREED_SHAGGY, BREED_EARED, BREED_COUNT } BreedId;
typedef enum { STYLE_BEANIE, STYLE_DREADS, STYLE_MOHAWK, STYLE_COUNT } StyleId;
BreedId look_breed(const KoboldLook *look);
void look_set_breed(KoboldLook *look, int breed);      // Megkapja a jegyét, a másikét elveszti
bool look_fits(int breed, int option, int value);      // Választhatja-e
KoboldLook look_folk(int breed, int style, int skin, int number);

#endif
