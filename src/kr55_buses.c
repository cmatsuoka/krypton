/*
 * kr55_buses.c - shared metallic and noise buses for the Krypton library.
 *
 * The KR-55 derives its three metallic voices (cymbal, closed and open hat)
 * from one wideband Ring1 source and its cowbell from a simpler Ring2 source.
 * Both are comparator square-wave oscillators XORed together with CMOS gates;
 * the XOR is a ring modulator, so the output is the product of the two pulse
 * signs plus, for Ring2, a dry feed of the oscillators. The noise source is a
 * reverse-biased transistor junction followed by a Sallen-Key low-pass, which
 * this file models as xorshift32 through two one-pole sections.
 *
 * These generators are shared: one Ring1 sample, one Ring2 sample and one
 * noise sample are produced per sample and handed to the voices, which only
 * apply their own envelopes and VCAs. Nothing here is in the public API.
 *
 * The fixed oscillator frequencies assume a sample rate of at least about
 * 32 kHz: Ring1's top oscillator runs at 14659 Hz, so below ~24 kHz it
 * aliases outright and the two PolyBLEP edge windows overlap, degenerating
 * the pulse. The validated configuration is 44.1 kHz, the sample-set rate;
 * higher rates are supported, lower ones are not.
 *
 * The phase and Q31 conventions are the shared fixed-point DSP layer's. The
 * pulse oscillators, the XOR ring buses and their PolyBLEP edge correction are
 * new in this project: the sibling engine's metallic voices are filtered noise
 * engines, so there was no prior art to vendor.
 */

#include "kr55_internal.h"

/* One full sine/phase cycle is 2^28. */
#define PHASE_FULL (KR55_PHASE_MASK + 1u)

#define Q31_ONE_I64 ((int64_t)1 << 31)
#define Q30_ONE_I64 ((int64_t)KR55_Q30_ONE)

/* Ring1: six XOR-paired pulse oscillators, then a ~5 kHz two-pole high-pass. */
static const uint32_t ring1_hz[6] = {
    8164u, 8320u, 8685u, 9576u, 11834u, 14659u
};

/* Duty cycles in percent, 30-40 % as measured. They are deliberately not all
 * equal: the duty asymmetry keeps each oscillator's fundamental in the XOR
 * product, and a 50 % duty would remove it entirely. */
static const uint32_t ring1_duty_pct[6] = {
    34u, 37u, 31u, 39u, 33u, 36u
};

/* Ring2: a single pair, 716 Hz and 3826 Hz, mixed dry with its XOR. */
static const uint32_t ring2_hz[2] = {
    716u, 3826u
};

/* Ring2 duties. They sit near 50 % (but not at it) because the measured
 * cowbell has weak even harmonics and strong odd ones: a ~45 % pulse keeps
 * the 3f1/3f2 lines (2148/11480 Hz) while suppressing the 2f lines that a
 * narrow pulse would over-emphasise. The two duties differ so the dry mix
 * keeps both fundamentals. */
static const uint32_t ring2_duty_pct[2] = {
    45u, 43u
};

/* Ring2 dry/ring weights. The relative fit is dry1 0.88, dry2 1.0, XOR 1.08;
 * the absolute scale is ~0.22-0.27 so the filtered excursion has headroom and
 * never saturates. The dry terms carry a duty-asymmetry DC term that the
 * 250 Hz high-pass removes; the global scale is absorbed by the cowbell VCA.
 * The product-of-signs form flips only the XOR term here, which the fitted
 * weights absorb. */
#define RING2_DRY1 ((int32_t)(((int64_t)22 * Q30_ONE_I64) / 100))
#define RING2_DRY2 ((int32_t)(((int64_t)25 * Q30_ONE_I64) / 100))
#define RING2_XOR  ((int32_t)(((int64_t)27 * Q30_ONE_I64) / 100))

/* PolyBLEP correction at a pulse edge.
 *
 * `t` and `dt` are in 28-bit phase units, with `dt` one sample's phase
 * advance. The correction is non-zero only within one sample of the edge, so
 * the division inside it runs on roughly 2*dt samples per cycle, not on every
 * sample. */
static int32_t polyblep(uint32_t t, uint32_t dt)
{
    if (dt == 0u) {
        return 0;
    }

    if (t < dt) {
        int64_t u = ((int64_t)t << 31) / (int64_t)dt;   /* 0 .. 2^31 */
        int64_t u2 = (u * u) >> 31;

        return (int32_t)(2 * u - u2 - Q31_ONE_I64);
    }

    if (t > PHASE_FULL - dt) {
        int64_t d = (int64_t)(PHASE_FULL - t);
        int64_t u = -((d << 31) / (int64_t)dt);         /* -2^31 .. 0 */
        int64_t u2 = (u * u) >> 31;

        return (int32_t)(u2 + 2 * u + Q31_ONE_I64);
    }

    return 0;
}

/* One band-limited pulse sample, Q31. */
static int32_t pulse_next(struct kr55_pulse *pulse)
{
    uint32_t phase = pulse->osc.phase;
    uint32_t inc = pulse->osc.inc;
    uint32_t fall;
    int64_t value = (phase < pulse->duty) ? Q31_ONE_I64 : -Q31_ONE_I64;

    /* Rising edge at phase 0, falling edge at phase == duty. */
    value += polyblep(phase, inc);
    fall = (phase + (PHASE_FULL - pulse->duty)) & KR55_PHASE_MASK;
    value -= polyblep(fall, inc);

    pulse->osc.phase = (phase + inc) & KR55_PHASE_MASK;

    return kr55_sat_i64_to_i32(value);
}

/* Ring1 = xor(p0,p1) + xor(p2,p3) + xor(p4,p5), normalised, then high-passed.
 * The product of two +/-1 signs is +1 when they match, which is the XOR of the
 * underlying logic levels with a global polarity flip; all three pairs flip
 * together, so the flip is inaudible after the sum. */
static int32_t ring1_sample(struct kr55_buses *buses)
{
    int32_t p[6];
    int64_t sum;
    unsigned int i;

    for (i = 0u; i < 6u; i++) {
        p[i] = pulse_next(&buses->ring1_osc[i]);
    }

    sum = (int64_t)kr55_mul_q31_sat(p[0], p[1])
        + (int64_t)kr55_mul_q31_sat(p[2], p[3])
        + (int64_t)kr55_mul_q31_sat(p[4], p[5]);

    /* Three pairs sum to at most +/-3 in Q31; divide back to unity. */
    return (int32_t)(sum / 3);
}

/* Ring2 = dry1*p1 + dry2*p2 + xor_gain*xor(p1,p2), then high-passed. Here the
 * product-of-signs form flips only the XOR term, which the fitted weights
 * absorb. */
static int32_t ring2_sample(struct kr55_buses *buses)
{
    int32_t p1 = pulse_next(&buses->ring2_osc[0]);
    int32_t p2 = pulse_next(&buses->ring2_osc[1]);
    int32_t product = kr55_mul_q31_sat(p1, p2);
    int64_t sum;

    sum = (int64_t)kr55_mul_q30_q31(RING2_DRY1, p1)
        + (int64_t)kr55_mul_q30_q31(RING2_DRY2, p2)
        + (int64_t)kr55_mul_q30_q31(RING2_XOR, product);

    return kr55_sat_i64_to_i32(sum);
}

/* One red-noise sample: xorshift32 through two half-gain one-poles. A shift of
 * 1 puts each stage's corner near 5.1 kHz at 44.1 kHz; a larger shift would
 * starve the metallic voices' 3-8 kHz band. The two int64 intermediates absorb
 * the full int32 difference before the shift. The frame also carries the
 * pre-filter white sample for the voices that shape the raw junction noise
 * themselves (the snare rattle). */
static void noise_sample(struct kr55_buses *buses, struct kr55_bus_frame *frame)
{
    uint32_t word = kr55_prng_next(&buses->noise_state);
    int32_t x = (int32_t)word;

    frame->noise_raw = x;

    buses->noise_y1 = (int32_t)((int64_t)buses->noise_y1
        + (((int64_t)x - (int64_t)buses->noise_y1) >> 1));
    buses->noise_y2 = (int32_t)((int64_t)buses->noise_y2
        + (((int64_t)buses->noise_y1 - (int64_t)buses->noise_y2) >> 1));

    frame->noise = buses->noise_y2;
}

static uint32_t duty_from_percent(uint32_t percent)
{
    return (uint32_t)(((uint64_t)percent * (uint64_t)PHASE_FULL) / 100u);
}

void kr55_buses_init(struct kr55_buses *buses, uint32_t sample_rate)
{
    unsigned int i;

    /* Give each oscillator a distinct starting phase so the first samples do
     * not align into a large transient. */
    for (i = 0u; i < 6u; i++) {
        kr55_osc_set_freq(&buses->ring1_osc[i].osc, ring1_hz[i], sample_rate);
        buses->ring1_osc[i].duty = duty_from_percent(ring1_duty_pct[i]);
        buses->ring1_osc[i].osc.phase =
            (uint32_t)(0x1234567u * (i + 1u)) & KR55_PHASE_MASK;
    }
    for (i = 0u; i < 2u; i++) {
        kr55_osc_set_freq(&buses->ring2_osc[i].osc, ring2_hz[i], sample_rate);
        buses->ring2_osc[i].duty = duty_from_percent(ring2_duty_pct[i]);
        buses->ring2_osc[i].osc.phase =
            (uint32_t)(0x2468ACFu * (i + 1u)) & KR55_PHASE_MASK;
    }

    kr55_biquad_set_highpass(&buses->ring1_hp, 5000u, sample_rate);
    kr55_biquad_set_highpass(&buses->ring2_hp, 250u, sample_rate);

    buses->noise_state = 0x9E3779B9u;
    buses->noise_y1 = 0;
    buses->noise_y2 = 0;
}

void kr55_buses_process(struct kr55_buses *buses, struct kr55_bus_frame *frame)
{
    int32_t ring1 = ring1_sample(buses);
    int32_t ring2 = ring2_sample(buses);

    noise_sample(buses, frame);

    frame->ring1 = kr55_biquad_process(&buses->ring1_hp, ring1);
    frame->ring2 = kr55_biquad_process(&buses->ring2_hp, ring2);
}
