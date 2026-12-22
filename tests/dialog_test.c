// A párbeszédek és a lakók helyének ellenőrzése. Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "dialog.h"
#include "journal.h"
#include "regions.h"
#include "world.h"

static int failures;

#define CHECK(cond, what) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s (%s)\n", __FILE__, __LINE__, #cond, what); } } while (0)

// A képernyő betűkészlete: ASCII és a magyar ékezetes betűk.
static void check_text(const char *text)
{
    static const char *accents = "áéíóöőúüűÁÉÍÓÖŐÚÜŰ";
    int length = 0;
    for (const char *s = text; *s; length++)
    {
        if ((unsigned char)*s < 0x80)
        {
            CHECK(*s >= 32 && *s < 127, text);
            s++;
            continue;
        }
        char letter[3] = { s[0], s[1], 0 };
        CHECK(strstr(accents, letter), text);
        s += s[1] ? 2 : 1;
    }
    CHECK(length > 0 && length <= DIALOG_TEXT_MAX, text);
}

static void test_lines(void)
{
    CHECK(dialog_lines[0].scene, "az első sor jelenet");
    for (int i = 0; i < dialog_line_count; i++)
    {
        const DialogLine *line = &dialog_lines[i];
        if (line->scene)
        {
            CHECK(dialog_next(i) >= 0, "üres jelenet");
            CHECK(line->first >= 0 && line->first <= line->last && (line->last <= STAGES || line->last == STAGE_END), "szakasz");
            for (int j = 0; j < i; j++)
                CHECK(dialog_lines[j].scene != line->scene, "kétszer kiosztott jelenet");
            continue;
        }
        check_text(line->text);
        if (!line->speaker)
            continue;
        check_text(line->speaker);
        // A demo csattanója: Vazul soha nem káromkodik.
        static const char *swears[] = { "bazmeg", "basz", "BAZMEG", "szar", "kurv", "fasz",
                                        "geci", "picsá", "segg" };
        if (!strcmp(line->speaker, "Tiszta Vazul"))
            for (unsigned j = 0; j < sizeof(swears) / sizeof(swears[0]); j++)
                CHECK(!strstr(line->text, swears[j]), line->text);
    }
}

static void test_residents(void)
{
    for (int i = 0; i < resident_count; i++)
    {
        const Resident *who = &residents[i];
        CHECK(who->id > 0 && who->id < 256, who->name);
        int32_t x = who->x * FX_ONE + FX_ONE / 2, z = who->z * FX_ONE + FX_ONE / 2;
        world_stream(x, z, 25);
        GroundId ground = world_ground(who->x, who->z);
        CHECK(ground != GROUND_WATER && ground != GROUND_LAVA, who->name);

        // Aki látszik, az ne álljon tárgyban.
        int32_t px = x, pz = z;
        world_push_out(&px, &pz, FX(0.25));
        if (who->body != BODY_VOICE)
            CHECK(px == x && pz == z, who->name);

        for (int j = 0; j < i; j++)
        {
            CHECK(residents[j].id != who->id, who->name);
            CHECK(residents[j].x != who->x || residents[j].z != who->z, who->name);
        }
        if (who->body == BODY_EXTRA)
            continue;

        // Az átjárók felirata elnyomja a lakót: mellette állva ne legyen kapu.
        CHECK(!near_gate(who->x, who->z), who->name);
        for (int j = 0; j < gate_count; j++)
            CHECK(dialog_near(gates[j].x * FX_ONE + FX_ONE / 2, gates[j].z * FX_ONE + FX_ONE / 2, STAGES)
                  != who, who->name);

        int heard = 0;
        for (int stage = 0; stage <= STAGES; stage++)
        {
            int present = dialog_present(who, stage);
            CHECK((dialog_near(x, z, stage) == who) == present, who->name);
            CHECK((dialog_start(who, stage, 0) >= 0) == present, who->name);
            heard += present;
        }
        CHECK(heard, who->name);
        // A történet végén se némuljon el senki.
        CHECK(dialog_present(who, STAGES), who->name);
    }
    CHECK(!dialog_near(0, 0, 0), "a világ sarka üres");
}

static void test_turns(void)
{
    // Minden jelenet sorra kerül, mielőtt az első megismétlődik.
    for (int i = 0; i < resident_count; i++)
    {
        const Resident *who = &residents[i];
        if (who->body == BODY_EXTRA)
            continue;
        int first = dialog_start(who, STAGES, 0), turn = 1, last = first;
        while (dialog_start(who, STAGES, turn) != first)
        {
            CHECK(dialog_start(who, STAGES, turn) > last, who->name);
            last = dialog_start(who, STAGES, turn++);
        }
        CHECK(dialog_start(who, STAGES, turn * 255) == first, who->name);
    }
}

int main(void)
{
    world_init();
    test_lines();
    test_residents();
    test_turns();
    if (failures)
        printf("%d hiba a párbeszédekben\n", failures);
    else
        printf("A párbeszédek próbája sikerült (%d lakó).\n", resident_count);
    return failures != 0;
}
