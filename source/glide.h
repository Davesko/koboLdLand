// Egyenletes mozgás ritkán érkező helyzetek között. A hálózat másodpercenként
// csak tizenöt-húsz helyzetet hoz: ez méri, milyen sűrűn jönnek, és épp annyi
// képkocka alatt visz a következőig, hogy ne legyen se rándulás, se megállás.

#ifndef GLIDE_H
#define GLIDE_H

#include <stdint.h>

typedef struct
{
    int32_t x, z;             // Ahová tart
    uint8_t since, gap, left; // Képkockák: az utolsó új cél óta, két cél közt, hátravan
} Glide;

// Képkockánként egyszer. Az x, z a megjelenített hely, ez közelít a célhoz.
// Visszaadja, hányad részét tette most meg a hátralévő útnak (1: odaért).
int glide_step(Glide *glide, int32_t *x, int32_t *z, int32_t to_x, int32_t to_z);

#endif
