/*
 * kr55_mixer.c - the per-instrument gains and pans, the master volume and the
 * stereo output stage.
 *
 * The KR-55 panel has six instrument-volume controls, not twelve: bass drum;
 * snare drum; cymbal; hi-hat; tom-tom/conga; rim-shot/cow bell/claves. The
 * library stores one gain and one pan per instrument; a group fader writes
 * every instrument of its group, so the panel grouping and the
 * per-instrument settings cannot disagree. There is deliberately no master
 * soft clip; the only protection is the single Q31 -> Q15 saturation at the
 * output.
 */

#include "kr55_internal.h"

/* The panel controls run from silence to four times unity. The upper bound is
 * headroom, not a hardware position; unity is the default. Clamping here also
 * bounds the 64-bit accumulation: even the twelve voices at the maximum gain
 * stay well inside int64_t on both channels. */
#define KR55_VOLUME_MAX_Q16 (4 * KR55_Q16_ONE)

void kr55_mixer_init(struct kr55_mixer *mixer)
{
    unsigned int instr;

    mixer->master_q16 = KR55_Q16_ONE;
    for (instr = 0u; instr < (unsigned int)KRYPTON_INSTR_COUNT; instr++) {
        mixer->instr_gain_q16[instr] = KR55_Q16_ONE;
        mixer->instr_pan_q16[instr] = KR55_Q16_ONE / 2;
        kr55_mixer_pan_coefficients(KR55_Q16_ONE, KR55_Q16_ONE / 2,
                                    &mixer->coef_left_q25[instr],
                                    &mixer->coef_right_q25[instr]);
    }
}

void kr55_mixer_set_master(struct kr55_mixer *mixer, int32_t volume_q16)
{
    mixer->master_q16 = kr55_clamp_i32(volume_q16, 0, KR55_VOLUME_MAX_Q16);
}

void kr55_mixer_set_instr_gain(struct kr55_mixer *mixer, krypton_instr instr,
                               int32_t gain_q16)
{
    if ((instr < 0) || (instr >= KRYPTON_INSTR_COUNT)) {
        return;
    }
    mixer->instr_gain_q16[instr] =
        kr55_clamp_i32(gain_q16, 0, KR55_VOLUME_MAX_Q16);
    kr55_mixer_pan_coefficients(mixer->instr_gain_q16[instr],
                                mixer->instr_pan_q16[instr],
                                &mixer->coef_left_q25[instr],
                                &mixer->coef_right_q25[instr]);
}

void kr55_mixer_set_instr_pan(struct kr55_mixer *mixer, krypton_instr instr,
                              int32_t pan_q16)
{
    if ((instr < 0) || (instr >= KRYPTON_INSTR_COUNT)) {
        return;
    }
    mixer->instr_pan_q16[instr] = kr55_clamp_i32(pan_q16, 0, KR55_Q16_ONE);
    kr55_mixer_pan_coefficients(mixer->instr_gain_q16[instr],
                                mixer->instr_pan_q16[instr],
                                &mixer->coef_left_q25[instr],
                                &mixer->coef_right_q25[instr]);
}

void kr55_mixer_set_group(struct kr55_mixer *mixer, krypton_volume_group group,
                          int32_t volume_q16)
{
    unsigned int instr;

    if ((group < 0) || (group >= KRYPTON_VOLUME_GROUP_COUNT)) {
        return;
    }
    /* The fader carries several instruments: writing each member's gain is
     * what keeps the panel control and the per-instrument settings equal. */
    for (instr = 0u; instr < (unsigned int)KRYPTON_INSTR_COUNT; instr++) {
        if (kr55_mixer_group_for_instr((krypton_instr)instr) ==
            (unsigned int)group) {
            kr55_mixer_set_instr_gain(mixer, (krypton_instr)instr, volume_q16);
        }
    }
}

void kr55_mixer_set_group_pan(struct kr55_mixer *mixer,
                              krypton_volume_group group, int32_t pan_q16)
{
    unsigned int instr;

    if ((group < 0) || (group >= KRYPTON_VOLUME_GROUP_COUNT)) {
        return;
    }
    /* Symmetric with the group fader: the pan writes every instrument its
     * group carries, so the panel grouping and the pans cannot disagree. */
    for (instr = 0u; instr < (unsigned int)KRYPTON_INSTR_COUNT; instr++) {
        if (kr55_mixer_group_for_instr((krypton_instr)instr) ==
            (unsigned int)group) {
            kr55_mixer_set_instr_pan(mixer, (krypton_instr)instr, pan_q16);
        }
    }
}

unsigned int kr55_mixer_group_for_instr(krypton_instr instr)
{
    switch (instr) {
    case KRYPTON_INSTR_BASS_DRUM:
        return KRYPTON_VOLUME_GROUP_BASS_DRUM;

    case KRYPTON_INSTR_SNARE:
        return KRYPTON_VOLUME_GROUP_SNARE;

    case KRYPTON_INSTR_CYMBAL:
        return KRYPTON_VOLUME_GROUP_CYMBAL;

    case KRYPTON_INSTR_CLOSED_HAT:
    case KRYPTON_INSTR_OPEN_HAT:
        return KRYPTON_VOLUME_GROUP_HI_HAT;

    case KRYPTON_INSTR_LOW_CONGA:
    case KRYPTON_INSTR_HIGH_CONGA:
    case KRYPTON_INSTR_BASS_TOM:
    case KRYPTON_INSTR_TOM_TOM:
        return KRYPTON_VOLUME_GROUP_TOM_CONGA;

    case KRYPTON_INSTR_RIMSHOT:
    case KRYPTON_INSTR_CLAVES:
    case KRYPTON_INSTR_COWBELL:
        return KRYPTON_VOLUME_GROUP_RIMSHOT_COWBELL_CLAVES;

    default:
        return KRYPTON_VOLUME_GROUP_BASS_DRUM;
    }
}

void kr55_mixer_pan_coefficients(int32_t gain_q16, int32_t pan_q16,
                                 int32_t *left_q25, int32_t *right_q25)
{
    *left_q25 = (int32_t)(((int64_t)gain_q16 *
                           (int64_t)(KR55_Q16_ONE - pan_q16)) >> 7);
    *right_q25 = (int32_t)(((int64_t)gain_q16 * (int64_t)pan_q16) >> 7);
}

int16_t kr55_mixer_to_q15(const struct kr55_mixer *mixer, int64_t sum_q31)
{
    return (int16_t)kr55_q31_to_q15(
        kr55_sat_i64_to_i32(kr55_mul_q31_gain(sum_q31, mixer->master_q16)));
}
