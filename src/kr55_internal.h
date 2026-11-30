/*
 * kr55_internal.h - internal structures and declarations of the Krypton
 * library.
 *
 * Nothing in this file is public: the host sees only include/krypton.h. The
 * test harness may include this header for white-box checks.
 *
 * The shared DSP layer uses the kr55_ prefix so this library can be linked
 * alongside other fixed-point DSP code without a symbol collision.
 */

#ifndef KR55_INTERNAL_H
#define KR55_INTERNAL_H

#include <stdint.h>

#include "krypton.h"
#include "kr55_fixed.h"

/* Full sine period, one entry per sample of a 1024-step cycle. The
 * oscillator and the filter coefficient setup interpolate between entries. */
#define KR55_SINE_TABLE_SIZE 1024

/* First quadrant including both endpoints: the zero crossing at index 0 and
 * the peak at index 256. The other quadrants are mirrored and negated. */
#define KR55_SINE_QUAD_SIZE 257

/* Number of points in the soft-clip transfer table. */
#define KR55_SOFTCLIP_TABLE_SIZE 256

/* 28-bit phase accumulator: one full sine cycle is 2^28. */
#define KR55_PHASE_MASK 0x0FFFFFFFu

/* First quadrant of the sine, Q15, for i = 0..256. This is the only sine data
 * in the image, and it is shared by every context and voice. */
extern const int16_t kr55_sine_quad1[KR55_SINE_QUAD_SIZE];

/* The full 1024-entry period, allocated and rebuilt from kr55_sine_quad1 the
 * first time a context is created. NULL until then (and if that allocation
 * fails, in which case lookups fall back to the quadrant, which is bit-exact
 * with the full table). The pointer is published only after the table is
 * complete. */
extern int16_t *kr55_sine;

/* Allocate and rebuild the full sine period. Idempotent. */
void kr55_sine_init(void);

/* Q15 sine at a whole table index, using the rebuilt table when available and
 * the flash-resident quadrant otherwise. */
static inline int16_t kr55_sine_at(uint32_t index)
{
    index &= 0x3FFu;

    if (kr55_sine != 0) {
        return kr55_sine[index];
    }
    if (index <= 256u) {
        return kr55_sine_quad1[index];
    }
    if (index <= 511u) {
        return kr55_sine_quad1[512u - index];
    }
    if (index <= 767u) {
        return (int16_t)-kr55_sine_quad1[index - 512u];
    }
    return (int16_t)-kr55_sine_quad1[1024u - index];
}

/* Q15 sine of a 28-bit phase, linearly interpolated between entries. */
int16_t kr55_sine_interp(uint32_t phase);

/* Soft-clip curve over [-3, 3], indexed through u = x/3 in [-1, 1]. The
 * stored value is softclip(3u) / 10 in Q31; the engine multiplies by 10 after
 * the lookup to recover the +/-10 saturation range. Q31 would overflow at 10,
 * so the caller accumulates in int64_t. */
extern const int32_t kr55_softclip[KR55_SOFTCLIP_TABLE_SIZE];

/* Sine-table phase increment for a frequency in Hz. */
struct kr55_osc {
    uint32_t phase;         /* 28-bit accumulator */
    uint32_t inc;
};

void kr55_osc_set_freq(struct kr55_osc *osc, uint32_t freq_hz,
                       uint32_t sample_rate);
int32_t kr55_sine_sample(const struct kr55_osc *osc);

/* Staged one-pole envelope. HOLD is kept for gated voices. */
enum kr55_env_stage {
    KR55_ENV_IDLE = 0,
    KR55_ENV_ATTACK,
    KR55_ENV_DECAY,
    KR55_ENV_HOLD,
    KR55_ENV_RELEASE
};

struct kr55_env {
    int32_t value;          /* Q30, clamped to [0, 1] on output */
    int32_t target;         /* Q30 */
    int32_t coef;           /* Q30 */
    int32_t attack_coef;    /* Q30 */
    int32_t decay_coef;     /* Q30 */
    uint8_t stage;
    uint8_t attack_to_hold;
};

int32_t kr55_env_coef_us(uint32_t time_us, uint32_t sample_rate);
void kr55_env_trigger(struct kr55_env *env);
void kr55_env_trigger_hold(struct kr55_env *env);
void kr55_env_release(struct kr55_env *env, int32_t release_coef);
int32_t kr55_env_process(struct kr55_env *env);

/* Two-stage exponential envelope: the sum of a fast and a slow one-pole decay,
 * each started at full scale when the voice is triggered.
 *
 *     env(t) = Af * exp(-t / tau_f) + As * exp(-t / tau_s)
 *
 * The state and the amplitudes are Q30. The sum can reach 2.0, which Q30
 * holds and Q31 does not, so the output is saturated in Q30. This is the
 * KR-55 voice envelope; it is new in this project. */
struct kr55_env2 {
    int32_t fast;           /* Q30, decays toward zero */
    int32_t slow;           /* Q30, decays toward zero */
    int32_t fast_coef;      /* Q30 one-pole rate */
    int32_t slow_coef;      /* Q30 one-pole rate */
    int32_t fast_amp;       /* Q30 amplitude of the fast term */
    int32_t slow_amp;       /* Q30 amplitude of the slow term */
};

void kr55_env2_set_times(struct kr55_env2 *env,
                         uint32_t fast_us, uint32_t slow_us,
                         int32_t fast_amp_q30, int32_t slow_amp_q30,
                         uint32_t sample_rate);
void kr55_env2_trigger(struct kr55_env2 *env);
int32_t kr55_env2_process(struct kr55_env2 *env);
uint8_t kr55_env2_idle(const struct kr55_env2 *env);

/* End gate: a threshold comparator followed by a one-pole release and a voice
 * idle flag. The input is a Q30 level. While the level is at or above the
 * threshold the gate opens to unity; once it falls below, the gate closes
 * through the release one-pole and then idles the voice. Used by the voices
 * whose tail is cut by a comparator rather than by the envelope alone. */
struct kr55_end_gate {
    int32_t threshold_q30;
    int32_t release_coef;   /* Q30 */
    int32_t value;          /* Q30 gain, 1.0 == open */
    uint8_t idle;
};

void kr55_end_gate_init(struct kr55_end_gate *gate, int32_t threshold_q30,
                        uint32_t release_us, uint32_t sample_rate);
void kr55_end_gate_reset(struct kr55_end_gate *gate);
int32_t kr55_end_gate_process(struct kr55_end_gate *gate, int32_t level_q30);

/* RBJ direct-form I biquad. Coefficients are Q30; state and output are Q31. */
struct kr55_biquad {
    int32_t b0;
    int32_t b1;
    int32_t b2;
    int32_t a1;
    int32_t a2;
    int32_t x1;
    int32_t x2;
    int32_t y1;
    int32_t y2;
};

void kr55_biquad_clear(struct kr55_biquad *filter);
void kr55_biquad_set_highpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz, uint32_t sample_rate);
void kr55_biquad_set_highpass(struct kr55_biquad *filter,
                              uint32_t freq_hz, uint32_t sample_rate);
void kr55_biquad_set_bandpass_coeffs(struct kr55_biquad *filter,
                                     uint32_t freq_hz, uint32_t res_q88,
                                     uint32_t sample_rate);
void kr55_biquad_set_bandpass(struct kr55_biquad *filter,
                              uint32_t freq_hz, uint32_t res_q88,
                              uint32_t sample_rate);
/* Low-pass design. Only high-pass and band-pass existed in the shared layer;
 * this is new in this project. */
void kr55_biquad_set_lowpass_coeffs(struct kr55_biquad *filter,
                                    uint32_t freq_hz, uint32_t sample_rate);
void kr55_biquad_set_lowpass(struct kr55_biquad *filter,
                             uint32_t freq_hz, uint32_t sample_rate);
int32_t kr55_biquad_process(struct kr55_biquad *filter, int32_t sample_q31);

/* Symmetric soft clip over [-3, 3]. The result is Q31 and may exceed 1.0 (up
 * to +/-10), so it is returned as int64_t. */
int64_t kr55_softclip_q31(int64_t sample_q31);

/* Asymmetric kick saturator: y = x + (a * x^2) >> 31, evaluated in int64_t and
 * saturated to the Q31 range. The x^2 term adds even harmonics; it also adds a
 * DC term, which the kick voice removes with its DC blocker. New in this
 * project. */
int32_t kr55_kick_saturate(int32_t sample_q31);

/* One context. Phase 1 only needs the sample rate; later phases add the voice,
 * bus and sequencer state here. */
struct kr55_context_s {
    uint32_t sample_rate;
};

/* Internal context init, shared by create and reset. `sample_rate` may be 0. */
void kr55_init(struct kr55_context_s *ctx, uint32_t sample_rate);

#endif /* KR55_INTERNAL_H */
