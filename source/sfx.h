// Rövid harci hangok. Induláskor számolja ki őket, nincs hozzájuk fájl.

#ifndef SFX_H
#define SFX_H

#include <stdint.h>

typedef enum
{
    SFX_SWING, SFX_SHOT, SFX_CAST, SFX_HIT, SFX_CRIT, SFX_BOOM, SFX_ZAP, SFX_ICE,
    SFX_BLESS, SFX_READY, SFX_DODGE, SFX_HURT, SFX_COUNT
} SfxId;

void sfx_init(void);
void sfx_play(SfxId id, int32_t distance); // Fixpontos mező, messziről halkabb

void sfx_sing(int beat); // Az éneklés soron következő hangja

#endif
