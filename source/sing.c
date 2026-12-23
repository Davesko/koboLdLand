#include "sing.h"

#include "combat.h"
#include "craft_net.h"
#include "sfx.h"

#define REST  (8 * COMBAT_FPS) // Rontás után ennyi ideig nem próbálhatja újra
#define SHAME 60               // Ennyi ideig látszik a rontás, hogy a gazda biztosan megkapja

static bool shown, ready;
static int clock, next, faults, streak, voice, shame, rest;

// Három sor és egy refrén, 32 ütemenként ismétlődik. A nulla szünet.
bool sing_note(int beat)
{
    static const char song[] = "11101110111011111110111011011111";
    return song[beat & 31] == '1';
}

static int time_of(int beat) { return SING_LEAD + beat * SING_BEAT; }

bool sing_offered(void) { return ready && !shown; }
bool sing_shown(void) { return shown; }
int sing_clock(void) { return clock; }
int sing_faults(void) { return faults; }

int sing_work(void)
{
    return shame ? WORK_SING_BAD : shown && voice ? WORK_SING : WORK_NONE;
}

void sing_start(void)
{
    if (!sing_offered())
        return;
    shown = true;
    clock = next = faults = streak = voice = 0;
}

bool sing_close(void)
{
    bool was = shown;
    shown = false;
    voice = 0;
    return was;
}

static void fault(void)
{
    streak = voice = 0;
    sfx_play(SFX_HURT, 0);
    if (++faults < SING_FAULTS)
        return;
    sing_close();
    shame = SHAME;
    rest = REST;
    ready = false;
}

void sing_tap(void)
{
    if (!shown)
        return;
    int off = clock - time_of(next);
    if (off < -SING_WINDOW || !sing_note(next))
    {
        // Bevezetés közben még nem számít, az első ütemre várunk.
        if (clock >= SING_LEAD / 2)
            fault();
        return;
    }
    sfx_sing(next);
    next++;
    voice = SING_BEAT * 5 / 2;
    if (++streak % 4 == 0 && faults)
        faults--;
}

void sing_update(const BossView *boss, bool near)
{
    ready = near && boss_fighting(boss) && boss->phase == 3 && !rest;
    if (rest)
        rest--;
    if (shame)
        shame--;
    if (!shown)
        return;
    if (!ready)
    {
        sing_close();
        return;
    }
    if (voice)
        voice--;
    clock++;
    if (clock <= time_of(next) + SING_WINDOW)
        return;
    // Elment az ütem: a szünet rendben van, a kihagyott hang nem.
    if (sing_note(next++))
        fault();
}
