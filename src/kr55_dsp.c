/*
 * kr55_dsp.c - shared fixed-point DSP primitives for the Krypton library.
 *
 * The oscillator, the staged one-pole envelope, the RBJ biquad and the
 * soft-clip shaper keep the formats of the shared fixed-point DSP layer. A
 * low-pass biquad design is added because only high-pass and band-pass were
 * available before.
 *
 * New in this project:
 *   - the two-stage exponential envelope (kr55_env2),
 *   - the end gate (kr55_end_gate),
 *   - the asymmetric kick saturator (kr55_kick_saturate).
 *
 * All samples are Q31. Envelope values and filter coefficients are Q30,
 * because both need values slightly outside [-1, 1).
 */

#include "kr55_internal.h"

#define Q30_ONE KR55_Q30_ONE
#define Q31_ONE ((int64_t)1 << 31)

/* Attack reaches 1.0 by overshooting to 10/9; decay overshoots to -1/9. */
#define ENV_ATTACK_TARGET ((int32_t)(((int64_t)10 * Q30_ONE) / 9))
#define ENV_DECAY_TARGET (-(Q30_ONE / 9))
#define ENV_HOLD_TARGET Q30_ONE

/* Phase increment for a frequency in Hz. */
void kr55_osc_set_freq(struct kr55_osc *osc, uint32_t freq_hz,
                       uint32_t sample_rate)
{
    uint64_t numerator = ((uint64_t)freq_hz << 28) + (sample_rate / 2u);

    osc->inc = (uint32_t)(numerator / sample_rate);
}

int32_t kr55_sine_sample(const struct kr55_osc *osc)
{
    return kr55_q15_to_q31(kr55_sine_interp(osc->phase));
}

/* Envelope coefficient for a segment time in microseconds.
 *
 * coef = 1 / ((t + 100us) * 0.4 * sample_rate), in Q30. */
int32_t kr55_env_coef_us(uint32_t time_us, uint32_t sample_rate)
{
    int64_t denominator = ((int64_t)time_us + 100) * (int64_t)sample_rate;
    int64_t numerator = (int64_t)2500000 * (int64_t)Q30_ONE;
    int64_t coef = numerator / denominator;

    if (coef > (int64_t)Q30_ONE) {
        coef = Q30_ONE;
    }
    if (coef < 0) {
        coef = 0;
    }
    return (int32_t)coef;
}

void kr55_env_trigger(struct kr55_env *env)
{
    env->value = 0;
    env->target = ENV_ATTACK_TARGET;
    env->coef = env->attack_coef;
    env->stage = KR55_ENV_ATTACK;
    env->attack_to_hold = 0;
}

void kr55_env_trigger_hold(struct kr55_env *env)
{
    env->value = 0;
    env->target = ENV_ATTACK_TARGET;
    env->coef = env->attack_coef;
    env->stage = KR55_ENV_ATTACK;
    env->attack_to_hold = 1;
}

void kr55_env_release(struct kr55_env *env, int32_t release_coef)
{
    env->target = ENV_DECAY_TARGET;
    env->coef = release_coef;
    env->stage = KR55_ENV_RELEASE;
    env->attack_to_hold = 0;
}

int32_t kr55_env_process(struct kr55_env *env)
{
    int32_t diff;

    if (env->stage == KR55_ENV_IDLE) {
        return 0;
    }

    diff = env->target - env->value;
    env->value = kr55_sat_add_q30(env->value, kr55_mul_q30(diff, env->coef));

    if (env->stage == KR55_ENV_ATTACK) {
        if (env->value >= Q30_ONE) {
            env->value = Q30_ONE;
            if (env->attack_to_hold) {
                env->target = ENV_HOLD_TARGET;
                env->coef = 0;
                env->stage = KR55_ENV_HOLD;
            } else {
                env->target = ENV_DECAY_TARGET;
                env->coef = env->decay_coef;
                env->stage = KR55_ENV_DECAY;
            }
        }
    } else if ((env->stage == KR55_ENV_DECAY) ||
               (env->stage == KR55_ENV_RELEASE)) {
        if (env->value <= 0) {
            env->value = 0;
            env->stage = KR55_ENV_IDLE;
            return 0;
        }
    }

    return kr55_clamp_i32(env->value, 0, Q30_ONE);
}

/* Two-stage exponential envelope: a fast and a slow one-pole decay summed at
 * the configured amplitudes.
 *
 * The rates come from the same microsecond helper as the staged envelope, so
 * a time constant is a fit parameter in microseconds rather than a
 * per-sample exp() call. Never call exp() in the audio path. */
void kr55_env2_set_times(struct kr55_env2 *env,
                         uint32_t fast_us, uint32_t slow_us,
                         int32_t fast_amp_q30, int32_t slow_amp_q30,
                         uint32_t sample_rate)
{
    env->fast_coef = kr55_env_coef_us(fast_us, sample_rate);
    env->slow_coef = kr55_env_coef_us(slow_us, sample_rate);
    env->fast_amp = fast_amp_q30;
    env->slow_amp = slow_amp_q30;
    env->fast = 0;
    env->slow = 0;
}

void kr55_env2_trigger(struct kr55_env2 *env)
{
    /* Each term starts at full scale and is scaled by its amplitude on
     * output, so the sum starts at fast_amp + slow_amp. */
    env->fast = Q30_ONE;
    env->slow = Q30_ONE;
}

int32_t kr55_env2_process(struct kr55_env2 *env)
{
    int32_t dec;
    int32_t fast_term;
    int32_t slow_term;

    /* One-pole decay toward zero: value -= value * coef. The state x rate
     * product stays in int64_t inside kr55_mul_q30. Once the product rounds
     * to zero the tail is far below audibility, so the decay snaps to zero
     * instead of stalling there; kr55_env2_idle() relies on this. */
    dec = kr55_mul_q30(env->fast, env->fast_coef);
    env->fast = (dec == 0) ? 0 : env->fast - dec;
    dec = kr55_mul_q30(env->slow, env->slow_coef);
    env->slow = (dec == 0) ? 0 : env->slow - dec;

    fast_term = kr55_mul_q30(env->fast, env->fast_amp);
    slow_term = kr55_mul_q30(env->slow, env->slow_amp);

    /* The sum can reach 2.0 in Q30; int32_t saturates at the top of that
     * range. */
    return kr55_sat_add_q30(fast_term, slow_term);
}

uint8_t kr55_env2_idle(const struct kr55_env2 *env)
{
    return (uint8_t)((env->fast == 0) && (env->slow == 0));
}

/* End gate: open to unity while the input level is above the threshold, then
 * close through the release one-pole and idle the voice. */
void kr55_end_gate_init(struct kr55_end_gate *gate, int32_t threshold_q30,
                        uint32_t release_us, uint32_t sample_rate)
{
    gate->threshold_q30 = threshold_q30;
    gate->release_coef = kr55_env_coef_us(release_us, sample_rate);
    gate->value = 0;
    gate->idle = 1;
}

void kr55_end_gate_reset(struct kr55_end_gate *gate)
{
    gate->value = 0;
    gate->idle = 1;
}

int32_t kr55_end_gate_process(struct kr55_end_gate *gate, int32_t level_q30)
{
    int32_t dec;
    int32_t level = kr55_abs_i32(level_q30);

    if (level >= gate->threshold_q30) {
        gate->value = Q30_ONE;
        gate->idle = 0;
        return gate->value;
    }

    if (gate->idle) {
        return 0;
    }

    /* The one-pole tail stops progressing once the product rounds to zero;
     * snap to closed so the voice actually idles. */
    dec = kr55_mul_q30(gate->value, gate->release_coef);
    gate->value = (dec == 0) ? 0 : gate->value - dec;
    if (gate->value == 0) {
        gate->idle = 1;
    }
    return gate->value;
}

/* Turn a frequency into a table phase for the coefficient calculators. */
static uint32_t filter_phase(uint32_t freq_hz, uint32_t sample_rate)
{
    uint64_t numerator = ((uint64_t)freq_hz << 28) + (sample_rate / 2u);

    return (uint32_t)(numerator / sample_rate) & KR55_PHASE_MASK;
}

void kr55_biquad_clear(struct kr55_biquad *filter)
{
    filter->x1 = 0;
    filter->x2 = 0;
    filter->y1 = 0;
    filter->y2 = 0;
}

/* Compute high-pass coefficients without touching the filter state, so a
 * run-time frequency change does not reset the filter memory. */
void kr55_biquad_set_highpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz,
                                     uint32_t sample_rate)
{
    const int32_t q88 = 181; /* 1/sqrt(2), rounded to Q8.8 */
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)kr55_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)kr55_sine_interp(
        (phase + 0x04000000u) & KR55_PHASE_MASK) * 32768;
    int64_t alpha = ((int64_t)sin30 * 128) / q88;
    int64_t k;
    int32_t half_sum;
    int32_t b0;
    int32_t c;

    k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);
    half_sum = (int32_t)(((int64_t)Q30_ONE + cos30) / 2);
    b0 = kr55_mul_q30(half_sum, (int32_t)k);
    c = kr55_mul_q30(cos30, (int32_t)k);

    filter->b0 = b0;
    filter->b1 = (int32_t)(-2LL * b0);
    filter->b2 = b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = kr55_mul_q30(Q30_ONE - (int32_t)alpha, (int32_t)k);
}

void kr55_biquad_set_highpass(struct kr55_biquad *filter,
                              uint32_t freq_hz,
                              uint32_t sample_rate)
{
    kr55_biquad_set_highpass_coeffs(filter, freq_hz, sample_rate);
    kr55_biquad_clear(filter);
}

/* Compute band-pass coefficients without touching the filter state. */
void kr55_biquad_set_bandpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz,
                                     uint32_t res_q88,
                                     uint32_t sample_rate)
{
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)kr55_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)kr55_sine_interp(
        (phase + 0x04000000u) & KR55_PHASE_MASK) * 32768;
    int64_t alpha;
    int64_t k;
    int32_t qa;
    int32_t b0;
    int32_t c;

    /* A zero resonance would divide by zero below. */
    if (res_q88 == 0u) {
        res_q88 = 1u;
    }

    alpha = ((int64_t)sin30 * 128) / (int64_t)res_q88;
    k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);
    qa = (int32_t)(((int64_t)res_q88 * alpha) / 256);
    b0 = kr55_mul_q30(qa, (int32_t)k);
    c = kr55_mul_q30(cos30, (int32_t)k);

    filter->b0 = b0;
    filter->b1 = 0;
    filter->b2 = -b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = kr55_mul_q30(Q30_ONE - (int32_t)alpha, (int32_t)k);
}

void kr55_biquad_set_bandpass(struct kr55_biquad *filter,
                              uint32_t freq_hz,
                              uint32_t res_q88,
                              uint32_t sample_rate)
{
    kr55_biquad_set_bandpass_coeffs(filter, freq_hz, res_q88, sample_rate);
    kr55_biquad_clear(filter);
}

/* Low-pass design, new in this project. The RBJ low-pass numerator is
 * (1 - cos)/2 for b0 and b2 and (1 - cos) for b1. */
void kr55_biquad_set_lowpass_coeffs(struct kr55_biquad *filter,
                                    uint32_t freq_hz,
                                    uint32_t sample_rate)
{
    const int32_t q88 = 181; /* 1/sqrt(2), rounded to Q8.8 */
    uint32_t phase = filter_phase(freq_hz, sample_rate);
    int32_t sin30 = (int32_t)kr55_sine_interp(phase) * 32768;
    int32_t cos30 = (int32_t)kr55_sine_interp(
        (phase + 0x04000000u) & KR55_PHASE_MASK) * 32768;
    int64_t alpha = ((int64_t)sin30 * 128) / q88;
    int64_t k;
    int32_t half_sum;
    int32_t b0;
    int32_t c;

    k = ((int64_t)Q30_ONE * Q30_ONE) / ((int64_t)Q30_ONE + alpha);
    half_sum = (int32_t)(((int64_t)Q30_ONE - cos30) / 2);
    b0 = kr55_mul_q30(half_sum, (int32_t)k);
    c = kr55_mul_q30(cos30, (int32_t)k);

    filter->b0 = b0;
    filter->b1 = (int32_t)(2LL * b0);
    filter->b2 = b0;
    filter->a1 = (int32_t)(-2LL * c);
    filter->a2 = kr55_mul_q30(Q30_ONE - (int32_t)alpha, (int32_t)k);
}

void kr55_biquad_set_lowpass(struct kr55_biquad *filter,
                             uint32_t freq_hz,
                             uint32_t sample_rate)
{
    kr55_biquad_set_lowpass_coeffs(filter, freq_hz, sample_rate);
    kr55_biquad_clear(filter);
}

int32_t kr55_biquad_process(struct kr55_biquad *filter, int32_t sample_q31)
{
    int64_t acc = 0;

    acc += ((int64_t)filter->b0 * sample_q31) >> 30;
    if (filter->b1 != 0) {
        acc += ((int64_t)filter->b1 * filter->x1) >> 30;
    }
    acc += ((int64_t)filter->b2 * filter->x2) >> 30;
    acc -= ((int64_t)filter->a1 * filter->y1) >> 30;
    acc -= ((int64_t)filter->a2 * filter->y2) >> 30;

    filter->x2 = filter->x1;
    filter->x1 = sample_q31;
    filter->y2 = filter->y1;
    filter->y1 = kr55_sat_i64_to_i32(acc);

    return filter->y1;
}

/* Soft clip over [-3, 3], with the table's /10 scaling undone.
 *
 * The result is Q31 and may exceed 1.0 (up to +/-10), so it is returned as
 * int64_t. */
int64_t kr55_softclip_q31(int64_t sample_q31)
{
    const int64_t limit = 3 * Q31_ONE;
    int64_t u;
    int64_t pos_q;
    int32_t pos;
    uint32_t frac;
    int32_t v0;
    int32_t v1;
    int64_t value;

    if (sample_q31 >= limit) {
        return (int64_t)INT32_MAX * 10;
    }
    if (sample_q31 <= -limit) {
        return -(int64_t)INT32_MAX * 10;
    }

    u = (sample_q31 * 715827883LL) >> 31;
    if (u >= Q31_ONE) {
        return (int64_t)INT32_MAX * 10;
    }
    if (u <= -Q31_ONE) {
        return -(int64_t)INT32_MAX * 10;
    }

    pos_q = (u + Q31_ONE) * (KR55_SOFTCLIP_TABLE_SIZE - 1);
    pos = (int32_t)(pos_q >> 32);
    frac = (uint32_t)(pos_q & 0xFFFFFFFFu);

    if (pos >= KR55_SOFTCLIP_TABLE_SIZE - 1) {
        return (int64_t)kr55_softclip[KR55_SOFTCLIP_TABLE_SIZE - 1] * 10;
    }

    v0 = kr55_softclip[pos];
    v1 = kr55_softclip[pos + 1];
    value = (int64_t)v0 + (((int64_t)(v1 - v0) * (int64_t)frac) >> 32);

    return value * 10;
}

/* Asymmetric kick saturator: y = x + (a * x^2) >> 31 in Q31 units.
 *
 * a is about 0.126 in Q30. The squared term is even, so the second harmonic
 * of a sine input sits at a/2, about 6.3 %, matching the measured kick. The
 * squared term also adds a DC offset, which the kick voice removes with its
 * DC blocker. */
#define KR55_KICK_SAT_Q30 ((int32_t)(((int64_t)129 * Q30_ONE) / 1024))

int32_t kr55_kick_saturate(int32_t sample_q31)
{
    int64_t square = ((int64_t)sample_q31 * (int64_t)sample_q31) >> 31;
    int64_t even = (square * (int64_t)KR55_KICK_SAT_Q30) >> 30;
    int64_t out = (int64_t)sample_q31 + even;

    return kr55_sat_i64_to_i32(out);
}
