/*
 * kr55_tables.c - flash-resident tables for the Krypton library.
 *
 * The sine quadrant and the soft-clip curve follow the shared fixed-point DSP
 * layer's one-shared-table policy. The rhythm patterns are stored as
 * active-low ROM step bytes, exactly as the mask ROM holds them.
 *
 * The sine table stores only the first quadrant, as a file-scope `const`
 * array. The full period is rebuilt once, on the first context creation, into
 * a table shared by every context and voice; no context carries a copy.
 *
 * The stored values are exact: every entry equals
 *
 *     floor(32767 * sin(2*pi*i/1024) + 0.5)      for i = 0..256
 *
 * (round-half-up, the same convention the test harness uses). The peak at
 * index 256 is exactly 32767. Mirroring and negation reproduce the remaining
 * quadrants.
 *
 * Regenerate the table with: python3 tools/gen_sine_table.py
 */

#include <stdlib.h>

#include "kr55_internal.h"

const int16_t kr55_sine_quad1[KR55_SINE_QUAD_SIZE] = {
         0,    201,    402,    603,    804,   1005,   1206,   1407,
      1608,   1809,   2009,   2210,   2410,   2611,   2811,   3012,
      3212,   3412,   3612,   3811,   4011,   4210,   4410,   4609,
      4808,   5007,   5205,   5404,   5602,   5800,   5998,   6195,
      6393,   6590,   6786,   6983,   7179,   7375,   7571,   7767,
      7962,   8157,   8351,   8545,   8739,   8933,   9126,   9319,
      9512,   9704,   9896,  10087,  10278,  10469,  10659,  10849,
     11039,  11228,  11417,  11605,  11793,  11980,  12167,  12353,
     12539,  12725,  12910,  13094,  13279,  13462,  13645,  13828,
     14010,  14191,  14372,  14553,  14732,  14912,  15090,  15269,
     15446,  15623,  15800,  15976,  16151,  16325,  16499,  16673,
     16846,  17018,  17189,  17360,  17530,  17700,  17869,  18037,
     18204,  18371,  18537,  18703,  18868,  19032,  19195,  19357,
     19519,  19680,  19841,  20000,  20159,  20317,  20475,  20631,
     20787,  20942,  21096,  21250,  21403,  21554,  21705,  21856,
     22005,  22154,  22301,  22448,  22594,  22739,  22884,  23027,
     23170,  23311,  23452,  23592,  23731,  23870,  24007,  24143,
     24279,  24413,  24547,  24680,  24811,  24942,  25072,  25201,
     25329,  25456,  25582,  25708,  25832,  25955,  26077,  26198,
     26319,  26438,  26556,  26674,  26790,  26905,  27019,  27133,
     27245,  27356,  27466,  27575,  27683,  27790,  27896,  28001,
     28105,  28208,  28310,  28411,  28510,  28609,  28706,  28803,
     28898,  28992,  29085,  29177,  29268,  29358,  29447,  29534,
     29621,  29706,  29791,  29874,  29956,  30037,  30117,  30195,
     30273,  30349,  30424,  30498,  30571,  30643,  30714,  30783,
     30852,  30919,  30985,  31050,  31113,  31176,  31237,  31297,
     31356,  31414,  31470,  31526,  31580,  31633,  31685,  31736,
     31785,  31833,  31880,  31926,  31971,  32014,  32057,  32098,
     32137,  32176,  32213,  32250,  32285,  32318,  32351,  32382,
     32412,  32441,  32469,  32495,  32521,  32545,  32567,  32589,
     32609,  32628,  32646,  32663,  32678,  32692,  32705,  32717,
     32728,  32737,  32745,  32752,  32757,  32761,  32765,  32766,
     32767,
};

int16_t *kr55_sine = 0;

static void rebuild_sine(int16_t *table)
{
    unsigned int i;

    for (i = 0u; i <= 256u; i++) {
        table[i] = kr55_sine_quad1[i];
    }
    for (i = 257u; i <= 511u; i++) {
        table[i] = kr55_sine_quad1[512u - i];
    }
    for (i = 512u; i <= 767u; i++) {
        table[i] = (int16_t)-kr55_sine_quad1[i - 512u];
    }
    for (i = 768u; i < KR55_SINE_TABLE_SIZE; i++) {
        table[i] = (int16_t)-kr55_sine_quad1[1024u - i];
    }
}

/* Linear interpolation over the stored table. `phase` is 28-bit, so the top
 * ten bits select the entry and the low 18 bits are the fraction. The table
 * holds Q15 values, so the interpolation rounds back to Q15. The steepest
 * step is 201, so the 32-bit product with the fraction stays well inside an
 * int32_t. */
int16_t kr55_sine_interp(uint32_t phase)
{
    uint32_t index = (phase >> 18) & 0x3FFu;
    uint32_t frac = phase & 0x3FFFFu;
    int32_t a = kr55_sine_at(index);
    int32_t b = kr55_sine_at((index + 1u) & 0x3FFu);
    int32_t d = (b - a) * (int32_t)frac;

    return (int16_t)(a + ((d + (1 << 17)) >> 18));
}

void kr55_sine_init(void)
{
    static int initialized = 0;
    int16_t *table;

    if (initialized) {
        return;
    }
    initialized = 1;

    table = (int16_t *)malloc((size_t)KR55_SINE_TABLE_SIZE * sizeof(int16_t));
    if (table == 0) {
        /* The quadrant in flash is bit-exact with the full table, so the
         * lookups fall back to it and the library still works. */
        return;
    }

    /* The table is filled before it is published: a second thread that
     * creates a context while this one is building must not find a
     * half-written table. */
    rebuild_sine(table);
    kr55_sine = table;
}

/* Soft-clip transfer curve. Entry i corresponds to u = -1 + 2*i/255 and
 * stores softclip(3*u) / 10 in Q31. The engine multiplies by 10 after the
 * lookup to restore the +/-10 saturation range. */
const int32_t kr55_softclip[KR55_SOFTCLIP_TABLE_SIZE] = {
    -2147483647, -2147483385, -2147481525, -2147476401,
    -2147466264, -2147449288, -2147423556, -2147387067,
    -2147337724, -2147273337, -2147191614, -2147090162,
    -2146966478, -2146817950, -2146641849, -2146435327,
    -2146195410, -2145918996, -2145602849, -2145243595,
    -2144837715, -2144381543, -2143871256, -2143302875,
    -2142672254, -2141975075, -2141206847, -2140362893,
    -2139438350, -2138428158, -2137327059, -2136129585,
    -2134830055, -2133422569, -2131900999, -2130258984,
    -2128489921, -2126586963, -2124543006, -2122350690,
    -2120002383, -2117490183, -2114805907, -2111941085,
    -2108886954, -2105634453, -2102174217, -2098496569,
    -2094591520, -2090448758, -2086057648, -2081407227,
    -2076486201, -2071282940, -2065785481, -2059981520,
    -2053858418, -2047403198, -2040602547, -2033442822,
    -2025910048, -2017989929, -2009667852, -2000928896,
    -1991757842, -1982139184, -1972057146, -1961495693,
    -1950438553, -1938869235, -1926771055, -1914127158,
    -1900920545, -1887134109, -1872750665, -1857752988,
    -1842123852, -1825846075, -1808902565, -1791276367,
    -1772950722, -1753909117, -1734135350, -1713613593,
    -1692328456, -1670265059, -1647409104, -1623746954,
    -1599265706, -1573953279, -1547798492, -1520791150,
    -1492922136, -1464183491, -1434568507, -1404071815,
    -1372689470, -1340419041, -1307259694, -1273212273,
    -1238279383, -1202465458, -1165776837, -1128221827,
    -1089810757, -1050556036, -1010472186,  -969575885,
     -927885984,  -885423524,  -842211742,  -798276054,
     -753644044,  -708345425,  -662411998,  -615877590,
     -568777986,  -521150846,  -473035607,  -424473376,
     -375506810,  -326179987,  -276538263,  -226628121,
     -176497016,  -126193205,   -75765578,   -25263477,
       25263477,    75765578,   126193205,   176497016,
      226628121,   276538263,   326179987,   375506810,
      424473376,   473035607,   521150846,   568777986,
      615877590,   662411998,   708345425,   753644044,
      798276054,   842211742,   885423524,   927885984,
      969575885,  1010472186,  1050556036,  1089810757,
     1128221827,  1165776837,  1202465458,  1238279383,
     1273212273,  1307259694,  1340419041,  1372689470,
     1404071815,  1434568507,  1464183491,  1492922136,
     1520791150,  1547798492,  1573953279,  1599265706,
     1623746954,  1647409104,  1670265059,  1692328456,
     1713613593,  1734135350,  1753909117,  1772950722,
     1791276367,  1808902565,  1825846075,  1842123852,
     1857752988,  1872750665,  1887134109,  1900920545,
     1914127158,  1926771055,  1938869235,  1950438553,
     1961495693,  1972057146,  1982139184,  1991757842,
     2000928896,  2009667852,  2017989929,  2025910048,
     2033442822,  2040602547,  2047403198,  2053858418,
     2059981520,  2065785481,  2071282940,  2076486201,
     2081407227,  2086057648,  2090448758,  2094591520,
     2098496569,  2102174217,  2105634453,  2108886954,
     2111941085,  2114805907,  2117490183,  2120002383,
     2122350690,  2124543006,  2126586963,  2128489921,
     2130258984,  2131900999,  2133422569,  2134830055,
     2136129585,  2137327059,  2138428158,  2139438350,
     2140362893,  2141206847,  2141975075,  2142672254,
     2143302875,  2143871256,  2144381543,  2144837715,
     2145243595,  2145602849,  2145918996,  2146195410,
     2146435327,  2146641849,  2146817950,  2146966478,
     2147090162,  2147191614,  2147273337,  2147337724,
     2147387067,  2147423556,  2147449288,  2147466264,
     2147476401,  2147481525,  2147483385,  2147483647,
};

/* Mambo, Rumba and Beguine, group 4 variations A/B/C. The bytes are the
 * active-low mask-ROM steps in musical order (step 0 first). The ROM counters
 * the other way, so the dump's address for step p is 31 - p. */
static const uint8_t kr55_mambo_rom[KR55_PATTERN_MAX_STEPS] = {
    0x76, 0xff, 0xf7, 0xff, 0x37, 0xff, 0xf6, 0xff,
    0x76, 0xff, 0xb7, 0xff, 0x56, 0xff, 0xd7, 0xff,
    0x76, 0xff, 0xf7, 0xff, 0x37, 0xff, 0x56, 0xff,
    0x76, 0xff, 0xb7, 0xff, 0x56, 0xff, 0x57, 0xff
};

static const uint8_t kr55_rumba_rom[KR55_PATTERN_MAX_STEPS] = {
    0x36, 0xff, 0xf7, 0xf7, 0xf7, 0xff, 0x37, 0xff,
    0xb6, 0xff, 0xf7, 0xff, 0x56, 0xff, 0xd7, 0xff,
    0xb6, 0xff, 0xf7, 0xf7, 0x77, 0xff, 0xb7, 0xff,
    0x36, 0xff, 0xf7, 0xff, 0xd6, 0xff, 0x97, 0xff
};

static const uint8_t kr55_beguine_rom[KR55_PATTERN_MAX_STEPS] = {
    0x56, 0xff, 0xb7, 0xff, 0xf7, 0xff, 0x37, 0xff,
    0xd6, 0xff, 0xb7, 0xff, 0x56, 0xff, 0xb7, 0xff,
    0xd6, 0xff, 0xb7, 0xff, 0x77, 0xff, 0xb7, 0xff,
    0x56, 0xff, 0xb7, 0xff, 0xd6, 0xff, 0xb7, 0xff
};

static const struct kr55_pattern kr55_pattern_mambo = {
    KR55_PATTERN_MAX_STEPS, kr55_mambo_rom
};

static const struct kr55_pattern kr55_pattern_rumba = {
    KR55_PATTERN_MAX_STEPS, kr55_rumba_rom
};

static const struct kr55_pattern kr55_pattern_beguine = {
    KR55_PATTERN_MAX_STEPS, kr55_beguine_rom
};

/* Mambo/Rumba/Beguine intro and fill-in, one measure (16 steps) each. */
static const uint8_t kr55_mambo_intro_rom[16] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0xd7, 0xff,
    0x10, 0xb2, 0xff, 0xb2, 0x10, 0xff, 0xd0, 0xff
};

static const uint8_t kr55_mambo_fill_rom[16] = {
    0xfc, 0xff, 0xff, 0xfc, 0xff, 0xff, 0xfc, 0xff,
    0xb8, 0xff, 0xff, 0x98, 0xff, 0xff, 0xd8, 0xff
};

static const struct kr55_pattern kr55_pattern_mambo_intro = {
    16u, kr55_mambo_intro_rom
};

static const struct kr55_pattern kr55_pattern_mambo_fill = {
    16u, kr55_mambo_fill_rom
};

/* Sparse pattern table: only the transcribed patterns have an entry. */
static const struct kr55_pattern *const kr55_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT][KRYPTON_VARIATION_COUNT] = {
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_A] =
            &kr55_pattern_mambo,
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_B] =
            &kr55_pattern_rumba,
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_C] =
            &kr55_pattern_beguine
    };

static const struct kr55_pattern *const kr55_intro_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT] = {
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE] = &kr55_pattern_mambo_intro
    };

static const struct kr55_pattern *const kr55_fill_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT] = {
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE] = &kr55_pattern_mambo_fill
    };

const struct kr55_pattern *kr55_pattern_lookup(uint8_t group, uint8_t variation)
{
    if ((group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) ||
        (variation >= (uint8_t)KRYPTON_VARIATION_COUNT)) {
        return 0;
    }

    return kr55_patterns[group][variation];
}

const struct kr55_pattern *kr55_pattern_intro(uint8_t group)
{
    if (group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) {
        return 0;
    }
    return kr55_intro_patterns[group];
}

const struct kr55_pattern *kr55_pattern_fill(uint8_t group)
{
    if (group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) {
        return 0;
    }
    return kr55_fill_patterns[group];
}
