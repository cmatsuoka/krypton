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
 * lookup to restore the +/-10 saturation range.
 *
 * The curve is exactly odd, and the lookup always takes the magnitude and
 * applies the sign afterwards, so only the non-negative half (entries
 * 128..255) is stored. Entry 127 is the negated entry 128 and is rebuilt on
 * the fly; this halves the flash footprint without touching the result. */
const int32_t kr55_softclip_half[KR55_SOFTCLIP_HALF_SIZE] = {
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

/* Waltz, group 1 variations A/B/C (3/4, 24 steps). A 3/4 bar uses 12 of the
 * 16 steps in each physical ROM bar; the step counter skips addresses 23-20
 * and 7-4, so the musical order is 31-24, 19-16, 15-12, 11-8, 3-0. The arrays
 * below are stored in that order. */
static const uint8_t kr55_waltz_rom[24] = {
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xff, 0xff,
    0xf9, 0xff, 0xff, 0xff, 0xfa, 0xff, 0xff, 0xff,
    0xf9, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xff, 0xff
};



static const uint8_t kr55_jazz_waltz_rom[24] = {
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xff, 0xfb,
    0xf9, 0xff, 0xff, 0xff, 0xfa, 0xff, 0xfd, 0xff,
    0xfb, 0xff, 0xff, 0xfb, 0xf8, 0xff, 0xff, 0xff
};



static const uint8_t kr55_rock_waltz_rom[24] = {
    0xf2, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf7, 0xff,
    0xf5, 0xff, 0xf7, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf5, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_waltz_intro_rom[16] = {
    0xfc, 0xff, 0xbd, 0xff, 0xfc, 0xff, 0xdd, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xfc, 0xff, 0xfc, 0xff
};



static const uint8_t kr55_waltz_fill_rom[16] = {
    0xfe, 0xff, 0xfd, 0xff, 0xbe, 0xbf, 0xbf, 0xbf,
    0xff, 0xff, 0xff, 0xff, 0xde, 0xdf, 0xdd, 0xdf
};



/* Ballad, group 2 variations A/B/C (6/8, 24 steps). The banks follow the panel
 * order A=bank3, B=bank2, C=bank1. The Ballad uses the same early-reset window
 * as the 3/4 groups: addresses 23-20 and 7-4 are skipped, so the musical order
 * is 31-24, 19-16, 15-12, 11-8, 3-0. Storing that order here removes the two
 * four-step holes the raw 32-step block would leave. */
static const uint8_t kr55_ballad1_rom[24] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0x77, 0xff,
    0xf7, 0xff, 0xf6, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf7, 0xff, 0x77, 0xff, 0xf7, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_ballad2_rom[24] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0xf5, 0xff,
    0xf7, 0xff, 0xf6, 0xff, 0xf6, 0xff, 0xf7, 0xf7,
    0xf7, 0xff, 0xf5, 0xff, 0xf7, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_ballad3_rom[24] = {
    0xfa, 0xff, 0xfb, 0xff, 0xfb, 0xff, 0xf9, 0xff,
    0xfb, 0xff, 0xfa, 0xff, 0xfa, 0xff, 0xfb, 0xfb,
    0xfb, 0xff, 0xf9, 0xff, 0xfb, 0xff, 0xfa, 0xff
};



/* The 6/8 intro and fill-in are one 12-step measure. As with the main pattern
 * they follow the 3/4 window, which drops the four-step hole at address 7-4. */
static const uint8_t kr55_ballad_intro_rom[12] = {
    0xf6, 0xff, 0xb5, 0xbd, 0xb5, 0xff, 0xd5, 0xff,
    0xd5, 0xff, 0xd4, 0xff
};



static const uint8_t kr55_ballad_fill_rom[12] = {
    0xb4, 0xff, 0xb5, 0xff, 0xb5, 0xff, 0xd5, 0xff,
    0xd5, 0xff, 0xd4, 0xff
};



/* 5/4 Beat, group 3 variations A/B/C (5/4, 20 steps). */
static const uint8_t kr55_54_1_rom[20] = {
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xff, 0xfb,
    0xf9, 0xff, 0xff, 0xff, 0xfa, 0xff, 0xff, 0xff,
    0xf9, 0xff, 0xff, 0xff
};



static const uint8_t kr55_54_2_rom[20] = {
    0x72, 0xff, 0xd7, 0xff, 0xb7, 0xff, 0x32, 0xff,
    0xd7, 0xff, 0xf7, 0xff, 0x72, 0xff, 0xb7, 0xff,
    0x32, 0xbf, 0xb7, 0xbf
};



static const uint8_t kr55_54_3_rom[20] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0xf4, 0xff,
    0xf7, 0xff, 0xf7, 0xff, 0xf4, 0xf7, 0xe7, 0xf7,
    0xf4, 0xf7, 0xe7, 0xf7
};



static const uint8_t kr55_54_intro_rom[20] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf6, 0xff, 0xe7, 0xff,
    0xf6, 0xff, 0xe7, 0xff, 0xf4, 0xfd, 0xa5, 0xbd,
    0x96, 0x9f, 0xc7, 0xdf
};



/* Mambo/Rumba/Beguine, group 4 variations A/B/C (4/4, 32 steps). */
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



static const uint8_t kr55_mambo_intro_rom[16] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0xd7, 0xff,
    0x10, 0xb2, 0xff, 0xb2, 0x10, 0xff, 0xd0, 0xff
};



static const uint8_t kr55_mambo_fill_rom[16] = {
    0xfc, 0xff, 0xff, 0xfc, 0xff, 0xff, 0xfc, 0xff,
    0xb8, 0xff, 0xff, 0x98, 0xff, 0xff, 0xd8, 0xff
};



/* Pops group, group 5 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_pops1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xfa, 0xff, 0xfb, 0xff, 0x7b, 0xff, 0xfa, 0xff,
    0xfa, 0xff, 0xfb, 0xff, 0x7b, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xfa, 0xff, 0x7b, 0xff, 0xfa, 0xff,
    0xfa, 0xff, 0xfb, 0xff, 0x7b, 0xff, 0xfa, 0xff
};



static const uint8_t kr55_pops2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xff, 0x77, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0x77, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0x77, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0x77, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_pops3_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xff, 0xf6, 0xf7,
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xff, 0xf6, 0xf7,
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xff, 0xf6, 0xf7,
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xf7, 0xe6, 0xff
};



static const uint8_t kr55_pops_intro_rom[16] = {
    0x7f, 0xff, 0xff, 0xff, 0x7f, 0xff, 0xff, 0xff,
    0x76, 0xf7, 0xe7, 0xff, 0xf4, 0xfd, 0xfd, 0xfd
};



static const uint8_t kr55_pops_fill_rom[16] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xd7, 0xff, 0xd5, 0xff, 0xf6, 0xff
};



/* Rock 4/5/6, group 6 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_rock4_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xfe, 0xf5, 0xff, 0xf7, 0xff,
    0xf7, 0xff, 0xf6, 0xff, 0xf5, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf6, 0xfe, 0xf5, 0xff, 0xf7, 0xff,
    0xf7, 0xff, 0xf6, 0xff, 0xf5, 0xff, 0xe6, 0xff
};



static const uint8_t kr55_rock5_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf7, 0xfe,
    0xf6, 0xff, 0xf6, 0xff, 0xf5, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff,
    0xf7, 0xff, 0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_rock6_rom[KR55_PATTERN_MAX_STEPS] = {
    0x76, 0xff, 0xf7, 0xff, 0x7d, 0xff, 0xf6, 0xff,
    0x7e, 0xff, 0xf7, 0xfe, 0x7d, 0xff, 0xf6, 0xff,
    0x7e, 0xff, 0xf7, 0xff, 0x7d, 0xff, 0xf6, 0xff,
    0x7e, 0xff, 0xe6, 0xff, 0x75, 0xff, 0xe6, 0xff
};



static const uint8_t kr55_rock456_intro_rom[16] = {
    0xfc, 0xfd, 0xff, 0xfd, 0xbe, 0xbf, 0xff, 0xbf,
    0xdc, 0xdd, 0xff, 0xfd, 0xde, 0xfe, 0xfc, 0xde
};



static const uint8_t kr55_rock456_fill_rom[16] = {
    0xf4, 0xfd, 0xe5, 0xfd, 0xb6, 0xbf, 0xa7, 0xbf,
    0xd6, 0xdf, 0xc7, 0xdf, 0xf6, 0xfe, 0xe4, 0xfe
};



/* Rock 10/11/12, group 7 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_rock10_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf2, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xff, 0xff,
    0xfb, 0xff, 0xfe, 0xff, 0xf9, 0xff, 0xfe, 0xff,
    0xfb, 0xff, 0xfe, 0xff, 0xf9, 0xff, 0xfe, 0xff,
    0xfb, 0xff, 0xfe, 0xff, 0xf9, 0xff, 0xe6, 0xff
};



static const uint8_t kr55_rock11_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf5, 0xff, 0xe7, 0xff,
    0xf6, 0xff, 0xe6, 0xff, 0xf5, 0xff, 0xe7, 0xff,
    0xf7, 0xff, 0xe6, 0xff, 0xf5, 0xff, 0xe6, 0xff,
    0xf7, 0xff, 0xe6, 0xff, 0xf5, 0xff, 0xe6, 0xff
};



static const uint8_t kr55_rock12_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xff, 0xf7, 0xf7,
    0xf6, 0xff, 0xf6, 0xf7, 0xf5, 0xff, 0xf7, 0xf7,
    0xf6, 0xff, 0xf7, 0xf7, 0xf5, 0xff, 0xf7, 0xf7,
    0xf6, 0xe7, 0xfe, 0xf7, 0xf5, 0xe7, 0xfe, 0xf7
};



static const uint8_t kr55_rock10_11_12_intro_rom[16] = {
    0xfe, 0xff, 0xff, 0xff, 0xfe, 0xff, 0xff, 0xff,
    0xfe, 0xff, 0xe7, 0xff, 0xf4, 0xfd, 0xdf, 0xdf
};



static const uint8_t kr55_rock10_11_12_fill_rom[16] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf4, 0xfd, 0xe7, 0xfd,
    0xf6, 0xfd, 0xc7, 0xdf, 0xf4, 0xfd, 0xc7, 0xdf
};



/* Disco 4/5/6, group 8 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_disco4_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xf7, 0xf7, 0xf6, 0xf5, 0xf7, 0xf6, 0xf7,
    0xf7, 0xf7, 0xf6, 0xf7, 0xf5, 0xf7, 0xf6, 0xf7,
    0xf6, 0xf7, 0xf7, 0xf6, 0xf5, 0xf7, 0xf6, 0xf7,
    0xf6, 0xe6, 0xff, 0xf7, 0xf4, 0xe6, 0xff, 0xf7
};



static const uint8_t kr55_disco5_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xf6, 0xf5, 0xff, 0xf7, 0xf7,
    0xf6, 0xff, 0xf6, 0xf6, 0xf5, 0xff, 0xf7, 0xf6,
    0xf6, 0xff, 0xf7, 0xf6, 0xf5, 0xff, 0xf7, 0xf7,
    0xf6, 0xe7, 0xfe, 0xf6, 0xf5, 0xe6, 0xff, 0xf6
};



static const uint8_t kr55_disco6_rom[KR55_PATTERN_MAX_STEPS] = {
    0x76, 0xf7, 0xe7, 0xff, 0x74, 0xf7, 0xe7, 0xff,
    0x76, 0xf7, 0xe7, 0xff, 0x74, 0xd7, 0xe7, 0xff,
    0x76, 0xf7, 0xe7, 0xff, 0x74, 0xf7, 0xe7, 0xff,
    0x76, 0xf7, 0xe7, 0xff, 0x75, 0xd6, 0xe7, 0x7e
};



static const uint8_t kr55_disco456_intro_rom[16] = {
    0xfe, 0xff, 0xff, 0xff, 0xfe, 0xff, 0xff, 0xff,
    0xfc, 0xff, 0xff, 0xfe, 0xfc, 0xff, 0xfd, 0xfc
};



static const uint8_t kr55_disco456_fill_rom[16] = {
    0xfc, 0xfd, 0xfb, 0xff, 0xfc, 0xfd, 0xfb, 0xff,
    0xbc, 0xbd, 0xfb, 0xff, 0xdc, 0xff, 0xdd, 0xdc
};



/* Fox Trot/Shuffle/March, group 9 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_fox_trot1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xfe, 0xff, 0xfd, 0xff, 0xfe, 0xff, 0xfd, 0xff,
    0xfe, 0xff, 0xfd, 0xff, 0xfe, 0xff, 0xfd, 0xff,
    0xfe, 0xff, 0xfd, 0xff, 0xfe, 0xff, 0xfd, 0xff,
    0xfe, 0xff, 0xfd, 0xfd, 0xfd, 0xff, 0xfc, 0xff
};



static const uint8_t kr55_shuffle2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xff, 0xf7, 0xf4, 0xff, 0xff, 0xf7,
    0xf6, 0xff, 0xff, 0xf7, 0xf4, 0xff, 0xff, 0xf7,
    0xf6, 0xff, 0xff, 0xf7, 0xf4, 0xff, 0xff, 0xf7,
    0xf6, 0xff, 0xff, 0xf7, 0xf4, 0xff, 0xff, 0xf7
};



static const uint8_t kr55_march3_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff, 0xf5, 0xff,
    0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff, 0xf5, 0xff,
    0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff, 0xf5, 0xff,
    0xf6, 0xff, 0xf5, 0xff, 0xf6, 0xff, 0xf5, 0xff
};



static const uint8_t kr55_fox_shuffle_march_intro_rom[16] = {
    0xfc, 0xff, 0xff, 0xff, 0xfc, 0xff, 0xff, 0xfd,
    0xfc, 0xff, 0xfd, 0xff, 0xfc, 0xff, 0xfd, 0xff
};



static const uint8_t kr55_fox_shuffle_march_fill_rom[16] = {
    0xfc, 0xff, 0xfd, 0xff, 0xfc, 0xfd, 0xfd, 0xfd,
    0xff, 0xff, 0xfc, 0xff, 0xfc, 0xff, 0xff, 0xff
};



/* Swing, group 10 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_swing1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0xf9, 0xff, 0xfb, 0xff
};



static const uint8_t kr55_swing2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xfa, 0xff, 0xff, 0xff, 0x7a, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0xda, 0xff, 0xdb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0x7a, 0xff, 0xfb, 0xff,
    0xfa, 0xff, 0xff, 0xff, 0xda, 0xff, 0xdb, 0xff
};



static const uint8_t kr55_swing3_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf2, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf2, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf2, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf2, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf7, 0xff
};



static const uint8_t kr55_swing_intro_rom[16] = {
    0x7f, 0xff, 0xff, 0xff, 0x7f, 0xff, 0xff, 0xff,
    0x7f, 0xff, 0xff, 0xff, 0x7d, 0xff, 0xfb, 0xff
};



static const uint8_t kr55_swing_fill_rom[16] = {
    0xfa, 0xfd, 0xff, 0xff, 0xf8, 0xff, 0xf9, 0xff,
    0xfa, 0xfd, 0xfd, 0xff, 0xfa, 0xdd, 0xd9, 0xff
};



/* Bossanova, group 11 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_bossanova1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xb6, 0xff, 0xf7, 0xff, 0xf7, 0xff, 0xb6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xb7, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xb7, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xb7, 0xff, 0xf7, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_bossanova2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xb6, 0xff, 0xf7, 0xff, 0xb7, 0xff, 0xf6, 0xff,
    0xb6, 0xff, 0xb7, 0xff, 0xf7, 0xff, 0xb6, 0xff,
    0xf6, 0xff, 0xb7, 0xff, 0xf7, 0xff, 0xb6, 0xff,
    0xf6, 0xff, 0xb7, 0xff, 0xb7, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_bossanova3_rom[KR55_PATTERN_MAX_STEPS] = {
    0x36, 0xff, 0xf7, 0xbf, 0x77, 0xff, 0xb6, 0xff,
    0x76, 0xff, 0xb7, 0xff, 0x57, 0xbf, 0xd6, 0xff,
    0x36, 0xff, 0xf7, 0xbf, 0x77, 0xff, 0xb6, 0xff,
    0x76, 0xe7, 0xb7, 0xff, 0x57, 0xa7, 0xd6, 0xff
};



static const uint8_t kr55_bossanova_intro_rom[16] = {
    0xbe, 0xff, 0xff, 0xff, 0xbf, 0xff, 0xff, 0xff,
    0xbf, 0xff, 0xbf, 0xff, 0xff, 0xff, 0x9e, 0xff
};



static const uint8_t kr55_bossanova_fill_rom[16] = {
    0xf6, 0xff, 0xf7, 0xff, 0xb5, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0x94, 0xff, 0x94, 0xff, 0xe6, 0xff
};



/* Cha-Cha/Samba/Afro, group 12 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_cha_cha_rom[KR55_PATTERN_MAX_STEPS] = {
    0x72, 0xff, 0xf7, 0xff, 0x73, 0xff, 0x76, 0xff,
    0x72, 0xff, 0xf7, 0xff, 0x53, 0xff, 0x56, 0xff,
    0x72, 0xff, 0xf7, 0xff, 0x73, 0xff, 0x76, 0xff,
    0x72, 0xff, 0xf7, 0xff, 0x53, 0xff, 0x56, 0xff
};



static const uint8_t kr55_samba_rom[KR55_PATTERN_MAX_STEPS] = {
    0x76, 0xff, 0xf7, 0xff, 0x33, 0xff, 0xd6, 0xff,
    0x76, 0xff, 0x77, 0xff, 0x97, 0xff, 0x56, 0xff,
    0xf6, 0xff, 0x33, 0xff, 0xf7, 0xff, 0x56, 0xff,
    0x76, 0xff, 0x77, 0xff, 0x16, 0xff, 0xd6, 0xff
};



static const uint8_t kr55_afro_rom[KR55_PATTERN_MAX_STEPS] = {
    0x34, 0xff, 0xf7, 0xff, 0x37, 0xff, 0xf4, 0xff,
    0x54, 0xff, 0xd7, 0xff, 0xb7, 0xff, 0xf4, 0xff,
    0xf6, 0xff, 0x35, 0xff, 0xf7, 0xff, 0x34, 0xff,
    0x54, 0xff, 0x57, 0xff, 0x37, 0xff, 0xb6, 0xff
};



static const uint8_t kr55_cha_cha_samba_afro_intro_rom[16] = {
    0x1e, 0xff, 0xff, 0xff, 0x1e, 0xff, 0xff, 0xff,
    0x1e, 0xff, 0xff, 0xff, 0x1e, 0xff, 0xfe, 0xff
};



static const uint8_t kr55_cha_cha_samba_afro_fill_rom[16] = {
    0x76, 0xff, 0xf5, 0xff, 0x75, 0xff, 0xf4, 0xff,
    0x74, 0xff, 0x57, 0xff, 0x56, 0xff, 0xd6, 0xff
};



/* Enka/Tango/Habanera, group 13 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_enka_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xf7, 0xf7, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf6, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf7, 0xf7, 0xf7, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf6, 0xff, 0xf7, 0xff
};



static const uint8_t kr55_tango_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xff, 0xff,
    0xf6, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf4, 0xff,
    0xf6, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xff, 0xff,
    0xf6, 0xff, 0xff, 0xff, 0xf6, 0xff, 0xf4, 0xff
};



static const uint8_t kr55_habanera_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xff, 0xff, 0xff, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xff, 0xff, 0xf4, 0xff, 0xff, 0xff,
    0xf6, 0xff, 0xf6, 0xff, 0xff, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xff, 0xff, 0xf4, 0xff, 0xff, 0xff
};



static const uint8_t kr55_enka_tango_habanera_intro_rom[16] = {
    0xf0, 0xff, 0xff, 0xff, 0xf0, 0xff, 0xff, 0xf0,
    0xf0, 0xff, 0xf0, 0xff, 0xf0, 0xff, 0xf0, 0xff
};



static const uint8_t kr55_enka_tango_habanera_fill_rom[16] = {
    0xfe, 0xff, 0xf5, 0xf5, 0xfe, 0xff, 0xf5, 0xf5,
    0xfe, 0xff, 0xf5, 0xff, 0xf4, 0xff, 0xf5, 0xff
};



/* Rock 1/2/3, group 14 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_rock1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf5, 0xff, 0xf6, 0xff
};



static const uint8_t kr55_rock2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xfa, 0xff, 0xfb, 0xfb, 0xf9, 0xff, 0xf8, 0xff,
    0xfa, 0xff, 0xfb, 0xff, 0xf9, 0xff, 0xfa, 0xff,
    0xfa, 0xff, 0xfb, 0xfb, 0xf9, 0xff, 0xf8, 0xff,
    0xfa, 0xff, 0xfb, 0xff, 0xf9, 0xff, 0xfa, 0xff
};



static const uint8_t kr55_rock3_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf4, 0xff, 0xe7, 0xff,
    0xf6, 0xff, 0xe6, 0xff, 0xf5, 0xff, 0xe6, 0xff,
    0xf6, 0xff, 0xe7, 0xff, 0xf4, 0xff, 0xe7, 0xff,
    0xf6, 0xff, 0xe6, 0xff, 0xf5, 0xff, 0xe6, 0xff
};



static const uint8_t kr55_rock123_intro_rom[16] = {
    0xfe, 0xff, 0xff, 0xff, 0xfe, 0xff, 0xff, 0xff,
    0xbe, 0xbf, 0xdf, 0xff, 0xfc, 0xff, 0xfd, 0xfd
};



static const uint8_t kr55_rock123_fill_rom[16] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf5, 0xff, 0xe6, 0xff,
    0xf4, 0xff, 0xe5, 0xff, 0xf5, 0xfd, 0xe6, 0xfd
};



/* Rock 7/8/9, group 15 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_rock7_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xf7, 0xf7, 0xf7, 0xf5, 0xf7, 0xf7, 0xf6,
    0xf6, 0xf7, 0xf6, 0xf7, 0xf5, 0xf7, 0xf7, 0xf6,
    0xf6, 0xf7, 0xf7, 0xf7, 0xf5, 0xf7, 0xf7, 0xf6,
    0xf6, 0xe7, 0xfe, 0xf6, 0xf5, 0xe6, 0xff, 0xf6
};



static const uint8_t kr55_rock8_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xfb, 0xfe, 0xf4, 0xff, 0xfb, 0xff,
    0xf6, 0xff, 0xfb, 0xfe, 0xf5, 0xfe, 0xfb, 0xff,
    0xf6, 0xff, 0xfb, 0xfe, 0xf4, 0xff, 0xfb, 0xff,
    0xf6, 0xff, 0xfb, 0xfe, 0xf5, 0xfe, 0xfb, 0xfe
};



static const uint8_t kr55_rock9_rom[KR55_PATTERN_MAX_STEPS] = {
    0x76, 0xf7, 0xe7, 0xf6, 0x74, 0xf7, 0xe7, 0xf7,
    0x76, 0xf7, 0xe7, 0xf6, 0x54, 0xd7, 0xe7, 0xf6,
    0x76, 0xf7, 0xe7, 0xf6, 0x74, 0xf7, 0xe7, 0xf7,
    0x76, 0xf7, 0xe7, 0x76, 0xd4, 0x57, 0x67, 0xf6
};



static const uint8_t kr55_rock789_intro_rom[16] = {
    0xf4, 0xf5, 0xe7, 0xff, 0xb6, 0xb7, 0xe7, 0xff,
    0xd6, 0xd7, 0xe7, 0xff, 0xf4, 0xf7, 0xe5, 0xfd
};



static const uint8_t kr55_rock789_fill_rom[16] = {
    0xf4, 0xfd, 0xc7, 0xff, 0xf4, 0xfd, 0xc7, 0xff,
    0xf4, 0xfd, 0xc7, 0xff, 0xf4, 0xfd, 0xe5, 0xfd
};



/* Disco 1/2/3, group 16 variations A/B/C (4/4, 32 steps). */
static const uint8_t kr55_disco1_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xf7, 0xf7, 0xf7, 0xf4, 0xf7, 0xf7, 0xf7,
    0xf6, 0xf7, 0xf7, 0xf7, 0xf4, 0xf7, 0xe7, 0xff,
    0xf6, 0xf7, 0xf7, 0xf7, 0xf4, 0xf7, 0xf7, 0xf7,
    0xf6, 0xf7, 0xf7, 0xf7, 0xf4, 0xf7, 0xe7, 0xff
};



static const uint8_t kr55_disco2_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xf7, 0xe7, 0xff, 0xf4, 0xf7, 0xe7, 0xff,
    0xf6, 0xf7, 0xe7, 0xff, 0xf4, 0xf7, 0xe7, 0xff,
    0xf6, 0xf7, 0xe7, 0xff, 0xf4, 0xf7, 0xe7, 0xff,
    0xf6, 0xf7, 0xe7, 0xff, 0xf4, 0xf7, 0xe7, 0xff
};



static const uint8_t kr55_disco3_rom[KR55_PATTERN_MAX_STEPS] = {
    0xf6, 0xff, 0xf7, 0xff, 0xf4, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf4, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf4, 0xff, 0xf7, 0xff,
    0xf6, 0xff, 0xf7, 0xff, 0xf4, 0xff, 0xf7, 0xff
};



static const uint8_t kr55_disco123_intro_rom[16] = {
    0xfe, 0xff, 0xbf, 0xff, 0xfe, 0xff, 0x9f, 0xff,
    0xfc, 0xfd, 0xfd, 0xff, 0xfc, 0xff, 0xfd, 0xfd
};



static const uint8_t kr55_disco123_fill_rom[16] = {
    0xf6, 0xff, 0xe7, 0xff, 0xf4, 0xbf, 0xe7, 0xfd,
    0xf4, 0xdf, 0xe7, 0xfd, 0xd6, 0xdf, 0xe5, 0xdf
};



/* Pattern IDs, one per entry in the pattern table. */
enum kr55_pattern_id {
    kr55_pattern_waltz = 0,
    kr55_pattern_jazz_waltz = 1,
    kr55_pattern_rock_waltz = 2,
    kr55_pattern_waltz_intro = 3,
    kr55_pattern_waltz_fill = 4,
    kr55_pattern_ballad1 = 5,
    kr55_pattern_ballad2 = 6,
    kr55_pattern_ballad3 = 7,
    kr55_pattern_ballad_intro = 8,
    kr55_pattern_ballad_fill = 9,
    kr55_pattern_54_1 = 10,
    kr55_pattern_54_2 = 11,
    kr55_pattern_54_3 = 12,
    kr55_pattern_54_intro = 13,
    kr55_pattern_mambo = 14,
    kr55_pattern_rumba = 15,
    kr55_pattern_beguine = 16,
    kr55_pattern_mambo_intro = 17,
    kr55_pattern_mambo_fill = 18,
    kr55_pattern_pops1 = 19,
    kr55_pattern_pops2 = 20,
    kr55_pattern_pops3 = 21,
    kr55_pattern_pops_intro = 22,
    kr55_pattern_pops_fill = 23,
    kr55_pattern_rock4 = 24,
    kr55_pattern_rock5 = 25,
    kr55_pattern_rock6 = 26,
    kr55_pattern_rock456_intro = 27,
    kr55_pattern_rock456_fill = 28,
    kr55_pattern_rock10 = 29,
    kr55_pattern_rock11 = 30,
    kr55_pattern_rock12 = 31,
    kr55_pattern_rock10_11_12_intro = 32,
    kr55_pattern_rock10_11_12_fill = 33,
    kr55_pattern_disco4 = 34,
    kr55_pattern_disco5 = 35,
    kr55_pattern_disco6 = 36,
    kr55_pattern_disco456_intro = 37,
    kr55_pattern_disco456_fill = 38,
    kr55_pattern_fox_trot1 = 39,
    kr55_pattern_shuffle2 = 40,
    kr55_pattern_march3 = 41,
    kr55_pattern_fox_shuffle_march_intro = 42,
    kr55_pattern_fox_shuffle_march_fill = 43,
    kr55_pattern_swing1 = 44,
    kr55_pattern_swing2 = 45,
    kr55_pattern_swing3 = 46,
    kr55_pattern_swing_intro = 47,
    kr55_pattern_swing_fill = 48,
    kr55_pattern_bossanova1 = 49,
    kr55_pattern_bossanova2 = 50,
    kr55_pattern_bossanova3 = 51,
    kr55_pattern_bossanova_intro = 52,
    kr55_pattern_bossanova_fill = 53,
    kr55_pattern_cha_cha = 54,
    kr55_pattern_samba = 55,
    kr55_pattern_afro = 56,
    kr55_pattern_cha_cha_samba_afro_intro = 57,
    kr55_pattern_cha_cha_samba_afro_fill = 58,
    kr55_pattern_enka = 59,
    kr55_pattern_tango = 60,
    kr55_pattern_habanera = 61,
    kr55_pattern_enka_tango_habanera_intro = 62,
    kr55_pattern_enka_tango_habanera_fill = 63,
    kr55_pattern_rock1 = 64,
    kr55_pattern_rock2 = 65,
    kr55_pattern_rock3 = 66,
    kr55_pattern_rock123_intro = 67,
    kr55_pattern_rock123_fill = 68,
    kr55_pattern_rock7 = 69,
    kr55_pattern_rock8 = 70,
    kr55_pattern_rock9 = 71,
    kr55_pattern_rock789_intro = 72,
    kr55_pattern_rock789_fill = 73,
    kr55_pattern_disco1 = 74,
    kr55_pattern_disco2 = 75,
    kr55_pattern_disco3 = 76,
    kr55_pattern_disco123_intro = 77,
    kr55_pattern_disco123_fill = 78,
};

static const struct kr55_pattern kr55_pattern_table[] = {
    [kr55_pattern_waltz] = { 24u, kr55_waltz_rom },
    [kr55_pattern_jazz_waltz] = { 24u, kr55_jazz_waltz_rom },
    [kr55_pattern_rock_waltz] = { 24u, kr55_rock_waltz_rom },
    [kr55_pattern_waltz_intro] = { 16u, kr55_waltz_intro_rom },
    [kr55_pattern_waltz_fill] = { 16u, kr55_waltz_fill_rom },
    [kr55_pattern_ballad1] = { 24u, kr55_ballad1_rom },
    [kr55_pattern_ballad2] = { 24u, kr55_ballad2_rom },
    [kr55_pattern_ballad3] = { 24u, kr55_ballad3_rom },
    [kr55_pattern_ballad_intro] = { 12u, kr55_ballad_intro_rom },
    [kr55_pattern_ballad_fill] = { 12u, kr55_ballad_fill_rom },
    [kr55_pattern_54_1] = { 20u, kr55_54_1_rom },
    [kr55_pattern_54_2] = { 20u, kr55_54_2_rom },
    [kr55_pattern_54_3] = { 20u, kr55_54_3_rom },
    [kr55_pattern_54_intro] = { 20u, kr55_54_intro_rom },
    [kr55_pattern_mambo] = { KR55_PATTERN_MAX_STEPS, kr55_mambo_rom },
    [kr55_pattern_rumba] = { KR55_PATTERN_MAX_STEPS, kr55_rumba_rom },
    [kr55_pattern_beguine] = { KR55_PATTERN_MAX_STEPS, kr55_beguine_rom },
    [kr55_pattern_mambo_intro] = { 16u, kr55_mambo_intro_rom },
    [kr55_pattern_mambo_fill] = { 16u, kr55_mambo_fill_rom },
    [kr55_pattern_pops1] = { KR55_PATTERN_MAX_STEPS, kr55_pops1_rom },
    [kr55_pattern_pops2] = { KR55_PATTERN_MAX_STEPS, kr55_pops2_rom },
    [kr55_pattern_pops3] = { KR55_PATTERN_MAX_STEPS, kr55_pops3_rom },
    [kr55_pattern_pops_intro] = { 16u, kr55_pops_intro_rom },
    [kr55_pattern_pops_fill] = { 16u, kr55_pops_fill_rom },
    [kr55_pattern_rock4] = { KR55_PATTERN_MAX_STEPS, kr55_rock4_rom },
    [kr55_pattern_rock5] = { KR55_PATTERN_MAX_STEPS, kr55_rock5_rom },
    [kr55_pattern_rock6] = { KR55_PATTERN_MAX_STEPS, kr55_rock6_rom },
    [kr55_pattern_rock456_intro] = { 16u, kr55_rock456_intro_rom },
    [kr55_pattern_rock456_fill] = { 16u, kr55_rock456_fill_rom },
    [kr55_pattern_rock10] = { KR55_PATTERN_MAX_STEPS, kr55_rock10_rom },
    [kr55_pattern_rock11] = { KR55_PATTERN_MAX_STEPS, kr55_rock11_rom },
    [kr55_pattern_rock12] = { KR55_PATTERN_MAX_STEPS, kr55_rock12_rom },
    [kr55_pattern_rock10_11_12_intro] = { 16u, kr55_rock10_11_12_intro_rom },
    [kr55_pattern_rock10_11_12_fill] = { 16u, kr55_rock10_11_12_fill_rom },
    [kr55_pattern_disco4] = { KR55_PATTERN_MAX_STEPS, kr55_disco4_rom },
    [kr55_pattern_disco5] = { KR55_PATTERN_MAX_STEPS, kr55_disco5_rom },
    [kr55_pattern_disco6] = { KR55_PATTERN_MAX_STEPS, kr55_disco6_rom },
    [kr55_pattern_disco456_intro] = { 16u, kr55_disco456_intro_rom },
    [kr55_pattern_disco456_fill] = { 16u, kr55_disco456_fill_rom },
    [kr55_pattern_fox_trot1] = { KR55_PATTERN_MAX_STEPS, kr55_fox_trot1_rom },
    [kr55_pattern_shuffle2] = { KR55_PATTERN_MAX_STEPS, kr55_shuffle2_rom },
    [kr55_pattern_march3] = { KR55_PATTERN_MAX_STEPS, kr55_march3_rom },
    [kr55_pattern_fox_shuffle_march_intro] = { 16u, kr55_fox_shuffle_march_intro_rom },
    [kr55_pattern_fox_shuffle_march_fill] = { 16u, kr55_fox_shuffle_march_fill_rom },
    [kr55_pattern_swing1] = { KR55_PATTERN_MAX_STEPS, kr55_swing1_rom },
    [kr55_pattern_swing2] = { KR55_PATTERN_MAX_STEPS, kr55_swing2_rom },
    [kr55_pattern_swing3] = { KR55_PATTERN_MAX_STEPS, kr55_swing3_rom },
    [kr55_pattern_swing_intro] = { 16u, kr55_swing_intro_rom },
    [kr55_pattern_swing_fill] = { 16u, kr55_swing_fill_rom },
    [kr55_pattern_bossanova1] = { KR55_PATTERN_MAX_STEPS, kr55_bossanova1_rom },
    [kr55_pattern_bossanova2] = { KR55_PATTERN_MAX_STEPS, kr55_bossanova2_rom },
    [kr55_pattern_bossanova3] = { KR55_PATTERN_MAX_STEPS, kr55_bossanova3_rom },
    [kr55_pattern_bossanova_intro] = { 16u, kr55_bossanova_intro_rom },
    [kr55_pattern_bossanova_fill] = { 16u, kr55_bossanova_fill_rom },
    [kr55_pattern_cha_cha] = { KR55_PATTERN_MAX_STEPS, kr55_cha_cha_rom },
    [kr55_pattern_samba] = { KR55_PATTERN_MAX_STEPS, kr55_samba_rom },
    [kr55_pattern_afro] = { KR55_PATTERN_MAX_STEPS, kr55_afro_rom },
    [kr55_pattern_cha_cha_samba_afro_intro] = { 16u, kr55_cha_cha_samba_afro_intro_rom },
    [kr55_pattern_cha_cha_samba_afro_fill] = { 16u, kr55_cha_cha_samba_afro_fill_rom },
    [kr55_pattern_enka] = { KR55_PATTERN_MAX_STEPS, kr55_enka_rom },
    [kr55_pattern_tango] = { KR55_PATTERN_MAX_STEPS, kr55_tango_rom },
    [kr55_pattern_habanera] = { KR55_PATTERN_MAX_STEPS, kr55_habanera_rom },
    [kr55_pattern_enka_tango_habanera_intro] = { 16u, kr55_enka_tango_habanera_intro_rom },
    [kr55_pattern_enka_tango_habanera_fill] = { 16u, kr55_enka_tango_habanera_fill_rom },
    [kr55_pattern_rock1] = { KR55_PATTERN_MAX_STEPS, kr55_rock1_rom },
    [kr55_pattern_rock2] = { KR55_PATTERN_MAX_STEPS, kr55_rock2_rom },
    [kr55_pattern_rock3] = { KR55_PATTERN_MAX_STEPS, kr55_rock3_rom },
    [kr55_pattern_rock123_intro] = { 16u, kr55_rock123_intro_rom },
    [kr55_pattern_rock123_fill] = { 16u, kr55_rock123_fill_rom },
    [kr55_pattern_rock7] = { KR55_PATTERN_MAX_STEPS, kr55_rock7_rom },
    [kr55_pattern_rock8] = { KR55_PATTERN_MAX_STEPS, kr55_rock8_rom },
    [kr55_pattern_rock9] = { KR55_PATTERN_MAX_STEPS, kr55_rock9_rom },
    [kr55_pattern_rock789_intro] = { 16u, kr55_rock789_intro_rom },
    [kr55_pattern_rock789_fill] = { 16u, kr55_rock789_fill_rom },
    [kr55_pattern_disco1] = { KR55_PATTERN_MAX_STEPS, kr55_disco1_rom },
    [kr55_pattern_disco2] = { KR55_PATTERN_MAX_STEPS, kr55_disco2_rom },
    [kr55_pattern_disco3] = { KR55_PATTERN_MAX_STEPS, kr55_disco3_rom },
    [kr55_pattern_disco123_intro] = { 16u, kr55_disco123_intro_rom },
    [kr55_pattern_disco123_fill] = { 16u, kr55_disco123_fill_rom },
};
static const struct kr55_pattern *const kr55_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT][KRYPTON_VARIATION_COUNT] = {
        [KRYPTON_GROUP_1_WALTZ][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_waltz],
        [KRYPTON_GROUP_1_WALTZ][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_jazz_waltz],
        [KRYPTON_GROUP_1_WALTZ][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_rock_waltz],
        [KRYPTON_GROUP_2_BALLAD][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_ballad1],
        [KRYPTON_GROUP_2_BALLAD][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_ballad2],
        [KRYPTON_GROUP_2_BALLAD][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_ballad3],
        [KRYPTON_GROUP_3_5_4][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_54_1],
        [KRYPTON_GROUP_3_5_4][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_54_2],
        [KRYPTON_GROUP_3_5_4][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_54_3],
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_mambo],
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_rumba],
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_beguine],
        [KRYPTON_GROUP_5_POPS][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_pops1],
        [KRYPTON_GROUP_5_POPS][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_pops2],
        [KRYPTON_GROUP_5_POPS][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_pops3],
        [KRYPTON_GROUP_6_ROCK_4_5_6][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_rock4],
        [KRYPTON_GROUP_6_ROCK_4_5_6][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_rock5],
        [KRYPTON_GROUP_6_ROCK_4_5_6][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_rock6],
        [KRYPTON_GROUP_7_ROCK_10_11_12][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_rock10],
        [KRYPTON_GROUP_7_ROCK_10_11_12][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_rock11],
        [KRYPTON_GROUP_7_ROCK_10_11_12][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_rock12],
        [KRYPTON_GROUP_8_DISCO_4_5_6][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_disco4],
        [KRYPTON_GROUP_8_DISCO_4_5_6][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_disco5],
        [KRYPTON_GROUP_8_DISCO_4_5_6][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_disco6],
        [KRYPTON_GROUP_9_FOX_TROT_SHUFFLE_MARCH][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_fox_trot1],
        [KRYPTON_GROUP_9_FOX_TROT_SHUFFLE_MARCH][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_shuffle2],
        [KRYPTON_GROUP_9_FOX_TROT_SHUFFLE_MARCH][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_march3],
        [KRYPTON_GROUP_10_SWING][KRYPTON_VARIATION_A] = &kr55_pattern_table[kr55_pattern_swing1],
        [KRYPTON_GROUP_10_SWING][KRYPTON_VARIATION_B] = &kr55_pattern_table[kr55_pattern_swing2],
        [KRYPTON_GROUP_10_SWING][KRYPTON_VARIATION_C] = &kr55_pattern_table[kr55_pattern_swing3],
        [KRYPTON_GROUP_11_BOSSANOVA][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_bossanova1],
        [KRYPTON_GROUP_11_BOSSANOVA][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_bossanova2],
        [KRYPTON_GROUP_11_BOSSANOVA][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_bossanova3],
        [KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_cha_cha],
        [KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_samba],
        [KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_afro],
        [KRYPTON_GROUP_13_ENKA_TANGO_HABANERA][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_enka],
        [KRYPTON_GROUP_13_ENKA_TANGO_HABANERA][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_tango],
        [KRYPTON_GROUP_13_ENKA_TANGO_HABANERA][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_habanera],
        [KRYPTON_GROUP_14_ROCK_1_2_3][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_rock1],
        [KRYPTON_GROUP_14_ROCK_1_2_3][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_rock2],
        [KRYPTON_GROUP_14_ROCK_1_2_3][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_rock3],
        [KRYPTON_GROUP_15_ROCK_7_8_9][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_rock7],
        [KRYPTON_GROUP_15_ROCK_7_8_9][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_rock8],
        [KRYPTON_GROUP_15_ROCK_7_8_9][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_rock9],
        [KRYPTON_GROUP_16_DISCO_1_2_3][KRYPTON_VARIATION_A] =
            &kr55_pattern_table[kr55_pattern_disco1],
        [KRYPTON_GROUP_16_DISCO_1_2_3][KRYPTON_VARIATION_B] =
            &kr55_pattern_table[kr55_pattern_disco2],
        [KRYPTON_GROUP_16_DISCO_1_2_3][KRYPTON_VARIATION_C] =
            &kr55_pattern_table[kr55_pattern_disco3]
    };

static const struct kr55_pattern *const kr55_intro_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT] = {
        [KRYPTON_GROUP_1_WALTZ] = &kr55_pattern_table[kr55_pattern_waltz_intro],
        [KRYPTON_GROUP_2_BALLAD] = &kr55_pattern_table[kr55_pattern_ballad_intro],
        [KRYPTON_GROUP_3_5_4] = &kr55_pattern_table[kr55_pattern_54_intro],
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE] = &kr55_pattern_table[kr55_pattern_mambo_intro],
        [KRYPTON_GROUP_5_POPS] = &kr55_pattern_table[kr55_pattern_pops_intro],
        [KRYPTON_GROUP_6_ROCK_4_5_6] = &kr55_pattern_table[kr55_pattern_rock456_intro],
        [KRYPTON_GROUP_7_ROCK_10_11_12] = &kr55_pattern_table[kr55_pattern_rock10_11_12_intro],
        [KRYPTON_GROUP_8_DISCO_4_5_6] = &kr55_pattern_table[kr55_pattern_disco456_intro],
        [KRYPTON_GROUP_9_FOX_TROT_SHUFFLE_MARCH] =
            &kr55_pattern_table[kr55_pattern_fox_shuffle_march_intro],
        [KRYPTON_GROUP_10_SWING] = &kr55_pattern_table[kr55_pattern_swing_intro],
        [KRYPTON_GROUP_11_BOSSANOVA] = &kr55_pattern_table[kr55_pattern_bossanova_intro],
        [KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO] =
            &kr55_pattern_table[kr55_pattern_cha_cha_samba_afro_intro],
        [KRYPTON_GROUP_13_ENKA_TANGO_HABANERA] =
            &kr55_pattern_table[kr55_pattern_enka_tango_habanera_intro],
        [KRYPTON_GROUP_14_ROCK_1_2_3] = &kr55_pattern_table[kr55_pattern_rock123_intro],
        [KRYPTON_GROUP_15_ROCK_7_8_9] = &kr55_pattern_table[kr55_pattern_rock789_intro],
        [KRYPTON_GROUP_16_DISCO_1_2_3] = &kr55_pattern_table[kr55_pattern_disco123_intro]
    };

static const struct kr55_pattern *const kr55_fill_patterns
    [KRYPTON_RHYTHM_GROUP_COUNT] = {
        [KRYPTON_GROUP_1_WALTZ] = &kr55_pattern_table[kr55_pattern_waltz_fill],
        [KRYPTON_GROUP_2_BALLAD] = &kr55_pattern_table[kr55_pattern_ballad_fill],
        [KRYPTON_GROUP_3_5_4] = &kr55_pattern_table[kr55_pattern_54_intro],
        [KRYPTON_GROUP_4_MAMBO_RUMBA_BEGUINE] = &kr55_pattern_table[kr55_pattern_mambo_fill],
        [KRYPTON_GROUP_5_POPS] = &kr55_pattern_table[kr55_pattern_pops_fill],
        [KRYPTON_GROUP_6_ROCK_4_5_6] = &kr55_pattern_table[kr55_pattern_rock456_fill],
        [KRYPTON_GROUP_7_ROCK_10_11_12] = &kr55_pattern_table[kr55_pattern_rock10_11_12_fill],
        [KRYPTON_GROUP_8_DISCO_4_5_6] = &kr55_pattern_table[kr55_pattern_disco456_fill],
        [KRYPTON_GROUP_9_FOX_TROT_SHUFFLE_MARCH] =
            &kr55_pattern_table[kr55_pattern_fox_shuffle_march_fill],
        [KRYPTON_GROUP_10_SWING] = &kr55_pattern_table[kr55_pattern_swing_fill],
        [KRYPTON_GROUP_11_BOSSANOVA] = &kr55_pattern_table[kr55_pattern_bossanova_fill],
        [KRYPTON_GROUP_12_CHA_CHA_SAMBA_AFRO] =
            &kr55_pattern_table[kr55_pattern_cha_cha_samba_afro_fill],
        [KRYPTON_GROUP_13_ENKA_TANGO_HABANERA] =
            &kr55_pattern_table[kr55_pattern_enka_tango_habanera_fill],
        [KRYPTON_GROUP_14_ROCK_1_2_3] = &kr55_pattern_table[kr55_pattern_rock123_fill],
        [KRYPTON_GROUP_15_ROCK_7_8_9] = &kr55_pattern_table[kr55_pattern_rock789_fill],
        [KRYPTON_GROUP_16_DISCO_1_2_3] = &kr55_pattern_table[kr55_pattern_disco123_fill]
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
