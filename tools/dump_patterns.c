/*
 * dump_patterns.c - print the decoded rhythm grids for the validation tool.
 *
 * This helper is not part of the library. It exposes the internal pattern
 * table through kr55_pattern_step_voices() so tools/validate_rhythms.py can
 * compare the library with the chart transcription in docs/rhythms.md.
 *
 * Build it against libkrypton.a:
 *
 *   cc -std=c99 -Iinclude -Isrc tools/dump_patterns.c libkrypton.a \
 *      -o build/dump_patterns
 */
#include <stdio.h>

#include "kr55_internal.h"

static const char *const group_names[KRYPTON_RHYTHM_GROUP_COUNT] = {
    "Waltz", "Ballad", "5/4 Beat", "Mambo/Rumba/Beguine", "Pops",
    "Rock 4/5/6", "Rock 10/11/12", "Disco 4/5/6", "Fox Trot/Shuffle/March",
    "Swing", "Bossanova", "Cha-Cha/Samba/Afro", "Enka/Tango/Habanera",
    "Rock 1/2/3", "Rock 7/8/9", "Disco 1/2/3"
};

static const char *const variation_names[KRYPTON_RHYTHM_GROUP_COUNT]
                                        [KRYPTON_VARIATION_COUNT] = {
    { "Waltz", "Jazz Waltz", "Rock Waltz" },
    { "Ballad 1", "Ballad 2", "Ballad 3" },
    { "5/4 Beat 1", "5/4 Beat 2", "5/4 Beat 3" },
    { "Mambo", "Rumba", "Beguine" },
    { "Pops 1", "Pops 2", "Pops 3" },
    { "Rock 4", "Rock 5", "Rock 6" },
    { "Rock 10", "Rock 11", "Rock 12" },
    { "Disco 4", "Disco 5", "Disco 6" },
    { "Fox Trot 1", "Shuffle 2", "March 3" },
    { "Swing 1", "Swing 2", "Swing 3" },
    { "Bossanova 1", "Bossanova 2", "Bossanova 3" },
    { "Cha-Cha", "Samba", "Afro" },
    { "Enka", "Tango", "Habanera" },
    { "Rock 1", "Rock 2", "Rock 3" },
    { "Rock 7", "Rock 8", "Rock 9" },
    { "Disco 1", "Disco 2", "Disco 3" }
};

static const struct {
    const char *code;
    krypton_instr instr;
} voice_codes[] = {
    { "BD", KRYPTON_INSTR_BASS_DRUM },
    { "SD", KRYPTON_INSTR_SNARE },
    { "CY", KRYPTON_INSTR_CYMBAL },
    { "HH1", KRYPTON_INSTR_CLOSED_HAT },
    { "HH2", KRYPTON_INSTR_OPEN_HAT },
    { "LC", KRYPTON_INSTR_LOW_CONGA },
    { "HC", KRYPTON_INSTR_HIGH_CONGA },
    { "BT", KRYPTON_INSTR_BASS_TOM },
    { "TT", KRYPTON_INSTR_TOM_TOM },
    { "RS", KRYPTON_INSTR_RIMSHOT },
    { "CL", KRYPTON_INSTR_CLAVES },
    { "CB", KRYPTON_INSTR_COWBELL }
};

static void dump_bytes(const struct kr55_pattern *pattern)
{
    unsigned int step;

    printf("BYTES");
    for (step = 0u; step < pattern->steps; step++) {
        printf(" %02x", kr55_pattern_rom(pattern)[step]);
    }
    putchar('\n');
}

static void dump_rows(unsigned int group, const struct kr55_pattern *pattern)
{
    unsigned int row;
    unsigned int step;

    if (pattern == 0) {
        return;
    }
    for (row = 0u; row < sizeof(voice_codes) / sizeof(voice_codes[0]); row++) {
        int any = 0;

        for (step = 0u; step < pattern->steps; step++) {
            unsigned int mask =
                kr55_pattern_step_voices((uint8_t)group,
                                         kr55_pattern_rom(pattern)[step]);

            if (((mask >> (unsigned int)voice_codes[row].instr) & 1u) != 0u) {
                any = 1;
                break;
            }
        }
        if (any == 0) {
            continue;
        }
        printf("ROW %s ", voice_codes[row].code);
        for (step = 0u; step < pattern->steps; step++) {
            unsigned int mask =
                kr55_pattern_step_voices((uint8_t)group,
                                         kr55_pattern_rom(pattern)[step]);

            putchar((((mask >> (unsigned int)voice_codes[row].instr) & 1u) != 0u)
                        ? 'O'
                        : '-');
        }
        putchar('\n');
    }
}

int main(void)
{
    unsigned int group;
    unsigned int variation;

    for (group = 0u; group < (unsigned int)KRYPTON_RHYTHM_GROUP_COUNT;
         group++) {
        for (variation = 0u;
             variation < (unsigned int)KRYPTON_VARIATION_COUNT; variation++) {
            /* krypton_variation is a button bitmask (A=1, B=2, C=4); bank
             * index i is the value 1u << i. */
            const struct kr55_pattern *pattern = kr55_pattern_lookup(
                (uint8_t)group, (uint8_t)(1u << variation));

            printf("PATTERN %u %u \"%s %s\" steps=%u\n", group + 1u,
                   variation, group_names[group],
                   variation_names[group][variation],
                   (pattern != 0) ? (unsigned int)pattern->steps : 0u);
            if (pattern != 0) {
                dump_bytes(pattern);
            }
            dump_rows(group, pattern);
        }

        printf("PATTERN %u intro \"%s Intro\" steps=%u\n", group + 1u,
               group_names[group],
               (kr55_pattern_intro((uint8_t)group) != 0)
                   ? (unsigned int)kr55_pattern_intro((uint8_t)group)->steps
                   : 0u);
        if (kr55_pattern_intro((uint8_t)group) != 0) {
            dump_bytes(kr55_pattern_intro((uint8_t)group));
        }
        dump_rows(group, kr55_pattern_intro((uint8_t)group));

        printf("PATTERN %u fill \"%s Fill-in\" steps=%u\n", group + 1u,
               group_names[group],
               (kr55_pattern_fill((uint8_t)group) != 0)
                   ? (unsigned int)kr55_pattern_fill((uint8_t)group)->steps
                   : 0u);
        if (kr55_pattern_fill((uint8_t)group) != 0) {
            dump_bytes(kr55_pattern_fill((uint8_t)group));
        }
        dump_rows(group, kr55_pattern_fill((uint8_t)group));
    }
    return 0;
}
