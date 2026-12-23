// Kilépés az ajtókon, és hogy a fővárosban nincs szörny.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "arrive.h"
#include "camps.h"
#include "fx.h"
#include "journal.h"
#include "net_party.h"
#include "regions.h"
#include "world.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))

static void doors(void)
{
    int behind = 0, clear = 0, spot = 0, many = 0;
    for (int i = 0; i < gate_count; i++)
    {
        const Passage *g = &gates[i];
        int x = g->tx, z = g->tz;
        world_stream(x * FX_ONE, z * FX_ONE, WORLD_ALL);
        int16_t yaw = arrive_facing(&x, &z);
        assert(yaw % 8192 == 0);
        int32_t px = x * FX_ONE + FX_ONE / 2, pz = z * FX_ONE + FX_ONE / 2;
        spot += world_free(px, pz, FX(0.2));
        // Az átjáró, amin kijött, háta mögött van (vagy épp rajta áll).
        const Passage *back = NULL;
        for (int k = 0; k < gate_count; k++)
            if (abs(gates[k].x - g->tx) + abs(gates[k].z - g->tz) <= 2 && (!back || (gates[k].tx == g->x && gates[k].tz == g->z)))
                back = &gates[k];
        assert(back);
        many++;
        int dx = (yaw == 8192) - (yaw == -8192), dz = (yaw == 0) - (yaw == 16384 || yaw == -16384);
        int ahead = dx * (back->x - x) + dz * (back->z - z);
        if (ahead <= 0) behind++;
        else printf("előtte: %s (%d,%d) -> (%d,%d) yaw %d\n", back->label, back->x, back->z, x, z, yaw);
        clear += near_gate(x, z) == NULL;
    }
    printf("%d átjáró: %d ajtó mögöttünk, %d szabad hely, %d-nál már nem az ajtóban állunk\n", many, behind, spot, clear);
    assert(behind == many && spot == many);
}

static void capital(void)
{
    const Settlement *s = &settlements[0];
    for (int z = s->z; z < s->z + s->h; z++)
        for (int x = s->x; x < s->x + s->w; x++)
            assert(sanctuary(habitat(x, z)));
    int near = 0;
    for (int i = 0; i < camp_count(); i++)
    {
        assert(settlement_at(camp_at(i)->x, camp_at(i)->z) != s);
        near += abs(camp_at(i)->x - s->x - s->w / 2) < s->w && abs(camp_at(i)->z - s->z - s->h / 2) < s->h && camp_at(i)->area == GREEN;
    }
    printf("%d zöld tábor a főváros körül\n", near);
    assert(near >= 40); // Az első vadászküldetéseknek
}

// Az első feladatok szörnye legyen ott, ahová a térkép vezet.
static void hunts(void)
{
    Journal journal = { 0 };
    for (int line = 0; line < LINES; line++)
        for (const Quest *q; (q = journal_current(&journal, line)); journal.stage[line]++)
        {
            int best = 9999;
            for (int c = 0; c < camp_count() && q->mob; c++)
                if (camp_at(c)->kind == q->mob)
                    best = MIN(best, abs(camp_at(c)->x - q->x) + abs(camp_at(c)->z - q->z));
            assert(best == 9999 || best <= 28);
        }
}

// Nyugodtabb tempónál arányosan kevesebb lépés jut ugyanannyi képre, de ütés nem vész el.
static void tempo(void)
{
    static NetParty party;
    static PlayerPacket in[NET_MAX_PLAYERS];
    int steps = 0;
    party.view.live.pace = 92;
    for (int f = 0; f < 1000; f++)
        steps += party_beat(&party, in);
    assert(steps == 920);
    in[0].id = party.view.players[0].id = 5;
    for (int f = 0; f < 50; f++)
    {
        in[0].attack++;
        assert(party_beat(&party, in));
    }
    party.view.live.pace = 0; // Régi gazda: teljes ütem
    assert(party_beat(&party, in));
}

int main(void)
{
    world_init();
    journal_init();
    doors();
    capital();
    hunts();
    tempo();
    return 0;
}
