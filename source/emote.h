// Ácsorgás, cigizés és tánc, fajtánként a sajátja. A tétlenséget mindenki a saját
// gépén veszi észre, csak a tánc utazik a hálózaton (WORK_DANCE).

#ifndef EMOTE_H
#define EMOTE_H

#include "grip.h"
#include "kobold.h"

enum { EMOTE_NONE, EMOTE_IDLE, EMOTE_SMOKE, EMOTE_DANCE };

typedef struct
{
    int16_t turn, tilt, lean;      // Az egész test: forgás, oldalra és előre dőlés
    int16_t nod, shake, tip;       // A fej: bólint, rázza, oldalra billenti
    int16_t left, right;           // A lábak
    int32_t hop;                   // Ennyivel van a föld fölött
} EmoteBody;

void emote_pose(const KoboldLook *look, const KoboldPose *pose, Grip *grip, EmoteBody *out);
void emote_body(const KoboldLook *look, const KoboldPose *pose, const Grip *grip); // Ami a kezében van
void emote_head(const KoboldLook *look, const KoboldPose *pose);                   // Ami a fején

// Képkockánként a heroes[slot] mellé: dances, ha épp táncol. busy: harcol, beszél, dolgozik.
void emote_update(struct KoboldPose *pose, const KoboldLook *look, int slot, int32_t x, int32_t y, int32_t z, int16_t yaw, bool dances, bool busy);

void emote_dance(void);        // A saját táncom indul vagy leáll: ez a bulijel
bool emote_dancing(void);
const char *emote_dance_name(int breed);

#endif
