/*
 * kr55_engines.c - per-voice trigger/process engines for the Krypton library.
 *
 * Each engine is a small state machine that consumes its fixed constants from
 * the table in kr55_voice.c, so nothing here is configurable at run time. This
 * phase implements the bass drum, the snare drum and the two congas: the body
 * voices that carry a pitched resonator, plus the snare's noise path:
 *
 *   Bass drum:  sin(59 -> 54 Hz) * env(48 ms), asymmetric saturator, then a
 *               ~20 Hz DC blocker that removes the saturator's offset.
 *   Snare:      sin(248 -> 237 Hz) * env plus the shared white-noise bus
 *               high-passed at 400 Hz and shaped by its own envelope. The mix
 *               goes through a soft asymmetric saturator (the knee shape and
 *               the strong measured even partial), a ~20 Hz DC blocker, an
 *               ~11 kHz output roll-off and the end gate that bounds the tail.
 *   Conga:      sin(194 -> 183 Hz) * env over a 60 ms pitch sweep, plus a
 *               short low-passed noise attack that also carries the trigger
 *               bleed. The high conga is the same engine tuned up ~1.7 st.
 *   Cowbell:    the shared Ring2 bus (716/3826 Hz XOR plus dry) shaped by a
 *               short two-stage envelope, then bounded by a release fade.
 *   Rimshot:    a fixed 484 Hz sine clipped at full amplitude, mixed with a
 *               dry feed and a low-level Ring1 bleed, with a separate attack
 *               ramp after the clip.
 *   Claves:     a fixed 2450 Hz sine, mildly clipped, with a fast end gate.
 *
 * All samples are Q31; envelope values and filter coefficients are Q30. All
 * products that cross formats go through 64-bit intermediates.
 */

#include "kr55_internal.h"

/* Snare shaper: the captured one-shot shows no railed samples, only a smooth
 * knee, and its half-cycle lobe peaks stay within about 15 % of each other,
 * so the even term ahead of the soft-clip LUT must stay mild (a ~ 0.5): it
 * adds the measured 2nd-harmonic line while the lobes keep the captured
 * balance. Heavier drive half-wave-rectifies the body and inverts the lobe
 * balance, which the measured one-shot does not have. The even term also
 * biases the waveform, which the voice removes with its DC blocker. */
#define KR55_SNARE_CLIP_DRIVE_NUM 1
#define KR55_SNARE_CLIP_DRIVE_DEN 1
#define KR55_SNARE_SOFT_DIV 10
#define KR55_SNARE_SAT_Q30 ((int32_t)(((int64_t)500 * KR55_Q30_ONE) / 1000))

void kr55_engine_kick_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_dc_block_reset(&voice->dc);
}

int32_t kr55_engine_kick_process(struct kr55_voice *voice)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t shaped;
    int32_t out;

    /* The saturator's even term is the measured second harmonic; because it
     * also biases the waveform upward, the DC blocker follows it. */
    shaped = kr55_kick_saturate(body);
    out = kr55_dc_block_process(&voice->dc, shaped);

    if (kr55_body_idle(&voice->body)) {
        voice->active = 0;
    }

    return out;
}

void kr55_engine_snare_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);

    /* The rattle filters are cleared so a retrigger cannot leak the previous
     * hit's state into the new attack. */
    kr55_biquad_clear(&voice->noise_hp);
    kr55_biquad_clear(&voice->out_lp);
    kr55_dc_block_reset(&voice->snare_dc);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_snare_process(struct kr55_voice *voice,
                                  const struct kr55_bus_frame *bus)
{
    int32_t noise = 0;
    int32_t noise_env;
    int32_t rattle;
    int32_t gate;
    int64_t body64;
    int64_t mixed;
    int64_t shaped;
    int32_t shaped_q31;
    int32_t filtered;

    int32_t body = kr55_body_process(&voice->body);

    if (bus != 0) {
        noise = kr55_biquad_process(&voice->noise_hp, bus->noise_raw);
    }

    noise_env = kr55_env2_process(&voice->noise_env);

    rattle = kr55_mul_q30_q31(noise_env, noise);
    rattle = kr55_sat_i64_to_i32(kr55_mul_q31_gain(rattle,
                                                   voice->rattle_gain_q16));

    /* Mix in int64_t: the rattle overdrive is allowed past unity so the
     * shaper sees the same crest the hardware's diode stage sees. */
    body64 = kr55_mul_q31_gain(body, voice->body_gain_q16);
    mixed = body64 + (int64_t)rattle;

    /* The even term ahead of the shaper, then the soft knee at 1.25x drive
     * rescaled to a soft rail; only a saturating clamp finally limits the
     * rarest co-peaks. */
    shaped = mixed
        + ((((mixed * mixed) >> 31) * (int64_t)KR55_SNARE_SAT_Q30) >> 30);
    shaped = kr55_softclip_q31(shaped * KR55_SNARE_CLIP_DRIVE_NUM
                               / KR55_SNARE_CLIP_DRIVE_DEN);
    shaped_q31 = kr55_sat_i64_to_i32(shaped / (int64_t)KR55_SNARE_SOFT_DIV);

    shaped_q31 = kr55_dc_block_process(&voice->snare_dc, shaped_q31);
    filtered = kr55_biquad_process(&voice->out_lp, shaped_q31);

    /* The end gate follows the rattle envelope: it opens on the trigger and
     * closes once the tail falls below the threshold, releasing the whole
     * voice. The body envelope alone cannot produce the measured
     * accelerating tail, which is the gate's job. */
    gate = kr55_end_gate_process(&voice->gate, kr55_env2_level(&voice->noise_env));

    if (kr55_body_idle(&voice->body) &&
        kr55_env2_idle(&voice->noise_env) &&
        (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return kr55_mul_q30_q31(gate, filtered);
}

void kr55_engine_conga_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);

    /* The attack filter is cleared so a retrigger cannot leak the previous
     * hit's noise state into the new strike. */
    kr55_biquad_clear(&voice->out_lp);
}

int32_t kr55_engine_conga_process(struct kr55_voice *voice,
                                  const struct kr55_bus_frame *bus)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t noise = 0;
    int32_t noise_env;
    int32_t attack;
    int64_t mixed;

    if (bus != 0) {
        noise = kr55_biquad_process(&voice->out_lp, bus->noise);
    }
    noise_env = kr55_env2_process(&voice->noise_env);

    attack = kr55_mul_q30_q31(noise_env, noise);
    attack = kr55_sat_i64_to_i32(kr55_mul_q31_gain(attack,
                                                  voice->rattle_gain_q16));

    mixed = kr55_mul_q31_gain(body, voice->body_gain_q16)
          + (int64_t)attack;

    if (kr55_body_idle(&voice->body) && kr55_env2_idle(&voice->noise_env)) {
        voice->active = 0;
    }

    return kr55_sat_i64_to_i32(mixed);
}

void kr55_engine_cowbell_trigger(struct kr55_voice *voice)
{
    kr55_env2_trigger(&voice->cowbell_env);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_cowbell_process(struct kr55_voice *voice,
                                    const struct kr55_bus_frame *bus)
{
    int32_t source = (bus != 0) ? bus->ring2 : 0;
    int32_t env = kr55_env2_process(&voice->cowbell_env);
    int32_t gate;
    int32_t out;

    /* The envelope and its release fade both scale the shared Ring2 bus; the
     * fade is what gives the sample its accelerating tail. */
    out = kr55_mul_q30_q31(env, source);
    gate = kr55_end_gate_process(&voice->gate,
                                 kr55_env2_level(&voice->cowbell_env));
    out = kr55_mul_q30_q31(gate, out);

    if (kr55_env2_idle(&voice->cowbell_env) && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}

/* Claves shaper: drive the body into the symmetric soft clip, then undo the
 * table's 10x range with the voice scale. */
static int32_t clip_shaped_body(struct kr55_voice *voice, int32_t body)
{
    int64_t driven = kr55_mul_q31_gain(body, voice->shaper_drive_q16);
    int64_t shaped = kr55_softclip_q31(driven);

    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(shaped,
                                                 voice->shaper_scale_q16));
}

void kr55_engine_rimshot_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_env2_trigger(&voice->noise_env);
    voice->attack_ramp = 0;
}

int32_t kr55_engine_rimshot_process(struct kr55_voice *voice,
                                    const struct kr55_bus_frame *bus)
{
    uint32_t phase = voice->body.osc.phase;
    int32_t sine = kr55_sine_sample(&voice->body.osc);
    int32_t env = kr55_env2_process(&voice->body.env);
    int32_t body_out;
    int32_t bleed = 0;
    int32_t mixed;
    int32_t attack = voice->attack_ramp;
    int32_t step;

    int32_t shaped;
    int32_t dry;
    int64_t driven;

    voice->body.osc.phase = (phase + voice->body.inc_end) & KR55_PHASE_MASK;

    /* Clip the full-amplitude sine before the VCA, then add a dry feed so the
     * harmonic balance keeps the measured strong fundamental. */
    driven = kr55_mul_q31_gain(sine, voice->shaper_drive_q16);
    shaped = kr55_sat_i64_to_i32(kr55_mul_q31_gain(kr55_softclip_q31(driven),
                                                   voice->shaper_scale_q16));
    dry = kr55_sat_i64_to_i32(kr55_mul_q31_gain(sine,
                                                voice->body_gain_q16));
    body_out = kr55_mul_q30_q31(env, kr55_sat_i64_to_i32((int64_t)shaped
                                                         + (int64_t)dry));

    /* The reference one-shot keeps a low-level Ring1 metallic bleed under the
     * drum, which is what gives its high-frequency tail. The bleed has its
     * own slow envelope so it outlives the clipped body. */
    if (bus != 0) {
        int32_t env = kr55_env2_process(&voice->noise_env);

        bleed = kr55_mul_q30_q31(env, bus->ring1);
        bleed = kr55_sat_i64_to_i32(kr55_mul_q31_gain(bleed,
                                                      voice->rattle_gain_q16));
    } else {
        kr55_env2_process(&voice->noise_env);
    }

    mixed = kr55_sat_i64_to_i32((int64_t)body_out + (int64_t)bleed);

    /* Post-clip attack ramp: the clipped sine keeps its harmonics while the
     * output still starts from silence. */
    step = kr55_mul_q30(KR55_Q30_ONE - attack, voice->attack_ramp_coef);
    voice->attack_ramp = (step == 0) ? KR55_Q30_ONE
                                     : kr55_sat_add_q30(attack, step);

    if (kr55_body_idle(&voice->body) && kr55_env2_idle(&voice->noise_env)) {
        voice->active = 0;
    }

    return kr55_mul_q30_q31(voice->attack_ramp, mixed);
}

void kr55_engine_claves_trigger(struct kr55_voice *voice)
{
    kr55_body_trigger(&voice->body);
    kr55_end_gate_reset(&voice->gate);
}

int32_t kr55_engine_claves_process(struct kr55_voice *voice)
{
    int32_t body = kr55_body_process(&voice->body);
    int32_t out = clip_shaped_body(voice, body);
    int32_t gate = kr55_end_gate_process(&voice->gate,
                                         kr55_env2_level(&voice->body.env));

    out = kr55_mul_q30_q31(gate, out);

    if (kr55_body_idle(&voice->body) && (voice->gate.idle != 0)) {
        voice->active = 0;
    }

    return out;
}
