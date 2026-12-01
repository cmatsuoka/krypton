/*
 * kr55_mixer.c - the six panel volume groups, the master volume and the mono
 * output stage.
 *
 * The KR-55 panel has six instrument-volume controls, not twelve: bass drum;
 * snare drum; cymbal; hi-hat; tom-tom/conga; rim-shot/cow bell/claves. The
 * library mirrors that grouping. There is deliberately no master soft clip;
 * the only protection is the single Q31 -> Q15 saturation at the output.
 */

#include "kr55_internal.h"

/* The panel controls run from silence to four times unity. The upper bound is
 * headroom, not a hardware position; unity is the default. Clamping here also
 * bounds the 64-bit accumulation: even the twelve voices at the maximum gain
 * stay well inside int64_t. */
#define KR55_VOLUME_MAX_Q16 (4 * KR55_Q16_ONE)

void kr55_mixer_init(struct kr55_mixer *mixer)
{
    unsigned int group;

    mixer->master_q16 = KR55_Q16_ONE;
    for (group = 0u; group < (unsigned int)KRYPTON_VOLUME_GROUP_COUNT; group++) {
        mixer->group_q16[group] = KR55_Q16_ONE;
    }
}

void kr55_mixer_set_master(struct kr55_mixer *mixer, int32_t volume_q16)
{
    mixer->master_q16 = kr55_clamp_i32(volume_q16, 0, KR55_VOLUME_MAX_Q16);
}

void kr55_mixer_set_group(struct kr55_mixer *mixer, krypton_volume_group group,
                          int32_t volume_q16)
{
    if ((group < 0) || (group >= KRYPTON_VOLUME_GROUP_COUNT)) {
        return;
    }
    mixer->group_q16[group] =
        kr55_clamp_i32(volume_q16, 0, KR55_VOLUME_MAX_Q16);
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

int32_t kr55_mixer_process(const struct kr55_mixer *mixer,
                           const int64_t group_sum[KRYPTON_VOLUME_GROUP_COUNT])
{
    int64_t mix = 0;
    unsigned int group;

    for (group = 0u; group < (unsigned int)KRYPTON_VOLUME_GROUP_COUNT; group++) {
        mix += kr55_mul_q31_gain(group_sum[group], mixer->group_q16[group]);
    }

    return kr55_sat_i64_to_i32(kr55_mul_q31_gain(mix, mixer->master_q16));
}
