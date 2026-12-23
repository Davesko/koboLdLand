// Egy vállalt munka: mit kell tenni, hol, és hol tart. A maffiák munkái és a fogadók
// véletlen megbízásai is ilyenek. Tiszta szabály, a játékos gépén fut, a mentés része.

#ifndef JOBS_H
#define JOBS_H

#include <stdbool.h>
#include <stdint.h>

#include "rng.h"

typedef enum
{
    JOB_NONE,
    JOB_HUNT,  // target: faj, need: darab. x, z: egy táboruk
    JOB_CARRY, // target: a település sorszáma, a célja a pihenőhelye
    JOB_SCOUT, // target: résztáj, el kell jutni a megadott helyre
    JOB_BEAT,  // target: család, need: ennyi bandáját kell megverni. Helye nincs
    JOBS
} JobType;

typedef struct
{
    uint8_t type, target, need, got;
    uint16_t x, z; // Mező, 0: nincs helye
} Job;

// Egy új munka a hely közelében, ami a szinthez illik, és ahova a történet (story) beenged.
bool job_roll(Rng *rng, JobType type, int x, int z, int level, int story, Job *out);
bool job_kill(Job *job, int kind);     // Igaz, ha ezzel lett kész
bool job_beat(Job *job, int family);
bool job_at(Job *job, int x, int z);   // Ott jár: a szállítás és a felderítés így lesz kész
bool job_done(const Job *job);
void job_clean(Job *job);              // Sérült mentés után is érvényes legyen
void job_text(const Job *job, char *out, int size); // "Vidd el ide: Lidércfalva"

#endif
