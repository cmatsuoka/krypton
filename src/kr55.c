/*
 * kr55.c - context handling and public entry points of the Krypton library.
 *
 * This file follows the shared fixed-point DSP layer's context lifecycle and
 * bounded buffer clear. The internal symbols use the kr55_ prefix; the
 * host-visible entry points use krypton_.
 *
 * The shared Ring1/Ring2/noise buses, all twelve voices, the six-group panel
 * mixer and the basic rhythm sequencer live in the context. krypton_process()
 * advances the step clock, sums the active voices into six group buses,
 * applies the panel and master gains, and writes the mono result to both
 * output channels.
 */

#include <stdlib.h>
#include <string.h>

#include "kr55_internal.h"

/* The output buffer is cleared in bounded chunks so that the byte count
 * (frames * 2 channels * 2 bytes) cannot overflow size_t on a 32-bit
 * target. */
#define KR55_CLEAR_CHUNK_FRAMES 1024u

/* Largest run of samples processed between two sequencer step events. The
 * per-block path generates this many bus frames into a scratch array, then
 * runs each active voice over the whole run, so the voice dispatch and its
 * bus read are hoisted out of the inner sample loop. The sequencer can fire a
 * step in the middle of a caller's buffer, which starts new voices and can
 * change the bus mask, so a run is cut at every step boundary. */
#define KR55_BLOCK_FRAMES 64u

static void clear_stereo(int16_t *stereo_out, size_t frames)
{
    while (frames > 0u) {
        size_t chunk = (frames > KR55_CLEAR_CHUNK_FRAMES)
                           ? KR55_CLEAR_CHUNK_FRAMES
                           : frames;

        memset(stereo_out, 0, chunk * 2u * sizeof(int16_t));
        stereo_out += chunk * 2u;
        frames -= chunk;
    }
}

/* Prepare a context. Internal: krypton_create_context(), krypton_reset() and
 * krypton_set_sample_rate() drive it. This zeroes the whole context. */
void kr55_init(struct kr55_context_s *ctx, uint32_t sample_rate)
{
    if (ctx == 0) {
        return;
    }

    kr55_sine_init();

    memset(ctx, 0, sizeof(*ctx));

    if (sample_rate == 0u) {
        sample_rate = KRYPTON_DEFAULT_SAMPLE_RATE;
    }
    ctx->sample_rate = sample_rate;
    kr55_buses_init(&ctx->buses, sample_rate);
    kr55_voice_init_all(ctx);
    kr55_mixer_init(&ctx->mixer);
    kr55_pattern_init(ctx);
}

krypton_context krypton_create_context(uint32_t sample_rate)
{
    struct kr55_context_s *ctx =
        (struct kr55_context_s *)malloc(sizeof(struct kr55_context_s));

    if (ctx == 0) {
        return 0;
    }

    kr55_init(ctx, sample_rate);

    return (krypton_context)ctx;
}

void krypton_destroy_context(krypton_context handle)
{
    free(handle);
}

void krypton_set_sample_rate(krypton_context handle, uint32_t sample_rate)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }

    if (sample_rate == 0u) {
        sample_rate = KRYPTON_DEFAULT_SAMPLE_RATE;
    }
    ctx->sample_rate = sample_rate;
    kr55_buses_init(&ctx->buses, sample_rate);
    kr55_voice_init_all(ctx);
    kr55_pattern_set_sample_rate(ctx);
}

void krypton_reset(krypton_context handle)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;
    uint32_t sample_rate;

    if (ctx == 0) {
        return;
    }

    sample_rate = ctx->sample_rate;
    kr55_init(ctx, sample_rate);
}

/* Keep in sync with the bus reads in kr55_engines.c: an engine that reads a
 * bus without a case here gets zeroes, silently. */
static unsigned int bus_need_for_engine(uint8_t engine)
{
    switch (engine) {
    case KR55_ENGINE_SNARE:
        return KR55_BUS_NEED_NOISE_RAW;
    case KR55_ENGINE_CONGA:
        return KR55_BUS_NEED_NOISE;
    case KR55_ENGINE_TOM:
        return KR55_BUS_NEED_NOISE;
    case KR55_ENGINE_CYMBAL:
        return KR55_BUS_NEED_RING1 | KR55_BUS_NEED_NOISE;
    case KR55_ENGINE_CLOSED_HAT:
    case KR55_ENGINE_OPEN_HAT:
    case KR55_ENGINE_RIMSHOT:
        return KR55_BUS_NEED_RING1;
    case KR55_ENGINE_COWBELL:
        return KR55_BUS_NEED_RING2;
    default:
        return 0u;
    }
}

/* The buses needed by the voices that are active at the start of the call.
 * Triggers are not allowed to run concurrently with krypton_process(), so no
 * voice can become active mid-buffer and this is an upper bound throughout. */
static unsigned int context_bus_need(const struct kr55_context_s *ctx,
                                     unsigned int *active_count)
{
    unsigned int need = 0u;
    unsigned int active = 0u;
    unsigned int v;

    for (v = 0u; v < (unsigned int)KRYPTON_INSTR_COUNT; v++) {
        if (ctx->voices[v].active != 0) {
            active++;
            need |= bus_need_for_engine(ctx->voices[v].engine);
        }
    }
    *active_count = active;
    return need;
}

/* True when every panel gain is unity. The mixer then reduces to a plain sum
 * of the voices followed by a single Q31 saturation, so the fast block path can
 * accumulate into one mono row instead of six per-group rows. */
static int mixer_is_unity(const struct kr55_mixer *mixer)
{
    unsigned int group;

    if (mixer->master_q16 != KR55_Q16_ONE) {
        return 0;
    }
    for (group = 0u; group < (unsigned int)KRYPTON_VOLUME_GROUP_COUNT; group++) {
        if (mixer->group_q16[group] != KR55_Q16_ONE) {
            return 0;
        }
    }
    return 1;
}

/* Render one block with the unity-gain fast path: sum the voices into a single
 * row and saturate once. This is bit-identical to the group mixer at unity. */
static void render_block_unity(struct kr55_context_s *ctx,
                               const struct kr55_bus_frame *bus,
                               int16_t *stereo_out, size_t frames)
{
    int64_t mix[KR55_BLOCK_FRAMES];
    size_t i;
    unsigned int v;

    memset(mix, 0, frames * sizeof(mix[0]));

    for (v = 0u; v < (unsigned int)KRYPTON_INSTR_COUNT; v++) {
        struct kr55_voice *voice = &ctx->voices[v];

        if (voice->active == 0) {
            continue;
        }
        for (i = 0u; i < frames; i++) {
            if (voice->active == 0) {
                break;
            }
            mix[i] += (int64_t)kr55_voice_process(voice, &bus[i]);
        }
    }

    for (i = 0u; i < frames; i++) {
        int16_t sample = (int16_t)kr55_q31_to_q15(kr55_sat_i64_to_i32(mix[i]));

        stereo_out[i * 2u] = sample;
        stereo_out[i * 2u + 1u] = sample;
    }
}

/* Render one block through the six panel groups. Needed whenever a group or the
 * master gain is not unity. */
static void render_block_groups(struct kr55_context_s *ctx,
                                const struct kr55_bus_frame *bus,
                                int16_t *stereo_out, size_t frames)
{
    int64_t group_sum[KR55_BLOCK_FRAMES][KRYPTON_VOLUME_GROUP_COUNT];
    size_t i;
    unsigned int v;

    memset(group_sum, 0, frames * sizeof(group_sum[0]));

    for (v = 0u; v < (unsigned int)KRYPTON_INSTR_COUNT; v++) {
        struct kr55_voice *voice = &ctx->voices[v];
        unsigned int group;

        if (voice->active == 0) {
            continue;
        }
        group = voice->group;
        for (i = 0u; i < frames; i++) {
            if (voice->active == 0) {
                break;
            }
            group_sum[i][group] +=
                (int64_t)kr55_voice_process(voice, &bus[i]);
        }
    }

    for (i = 0u; i < frames; i++) {
        int32_t mono = kr55_mixer_process(&ctx->mixer, group_sum[i]);
        int16_t sample = (int16_t)kr55_q31_to_q15(mono);

        stereo_out[i * 2u] = sample;
        stereo_out[i * 2u + 1u] = sample;
    }
}

/* Render `frames` (<= KR55_BLOCK_FRAMES) samples with a fixed bus mask. The
 * buses are generated once into a scratch row, every active voice is run over
 * the whole row, and the per-sample mixer stage follows. Voices that fall
 * idle inside the row simply stop contributing. */
static void render_block(struct kr55_context_s *ctx, unsigned int bus_need,
                         int16_t *stereo_out, size_t frames)
{
    struct kr55_bus_frame bus[KR55_BLOCK_FRAMES];
    size_t i;

    for (i = 0u; i < frames; i++) {
        kr55_buses_process_mask(&ctx->buses, &bus[i], bus_need);
    }

    if (mixer_is_unity(&ctx->mixer)) {
        render_block_unity(ctx, bus, stereo_out, frames);
    } else {
        render_block_groups(ctx, bus, stereo_out, frames);
    }
}

void krypton_process(krypton_context handle, int16_t *stereo_out, size_t frames)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;
    unsigned int bus_need;
    unsigned int active;
    size_t i;

    if (frames == 0u) {
        return;
    }

    /* A null context or a null buffer writes silence, so the caller can render
     * unconditionally. */
    if (stereo_out == 0) {
        return;
    }
    if (ctx == 0) {
        clear_stereo(stereo_out, frames);
        return;
    }

    bus_need = context_bus_need(ctx, &active);

    /* No voice is active and the sequencer cannot start one mid-buffer, so
     * the whole call is silence. Skip the per-sample work entirely. */
    if ((active == 0u) && (ctx->sequencer.running == 0u)) {
        clear_stereo(stereo_out, frames);
        return;
    }

    /* The engine is mono: the voices sum into six group buses, the panel
     * gains scale each group, and the same master-scaled sample is written to
     * both channels. Runs are cut at sequencer step events, because a step can
     * start voices and change the bus mask. */
    i = 0u;
    while (i < frames) {
        size_t remain = frames - i;
        size_t block = (remain < KR55_BLOCK_FRAMES) ? remain
                                                   : KR55_BLOCK_FRAMES;

        if (ctx->sequencer.running != 0u) {
            struct kr55_sequencer *seq = &ctx->sequencer;
            int started = (seq->active != 0) && (seq->active_steps != 0u) &&
                          (seq->started != 0u);
            size_t fire_sample = 0u;

            if ((seq->active != 0) && (seq->active_steps != 0u) &&
                ((seq->started == 0u) || (seq->step_pos == 0u))) {
                /* This run begins on a step boundary. Tick first so the
                 * triggered voices are included in the bus mask and the run
                 * length is bounded by the new step. */
                if (kr55_pattern_tick(ctx) != 0u) {
                    bus_need = context_bus_need(ctx, &active);
                }
                started = (seq->started != 0u);
                fire_sample = 1u;
            }

            if (started != 0) {
                size_t available = fire_sample + (size_t)seq->step_pos;

                if (block > available) {
                    block = available;
                }
                seq->step_pos -= (uint32_t)(block - fire_sample);
            }
        }

        render_block(ctx, bus_need, stereo_out + i * 2u, block);
        i += block;
    }
}

void kr55_trigger(struct kr55_context_s *ctx, krypton_instr instr)
{
    if ((ctx == 0) || ((int)instr < 0) || (instr >= KRYPTON_INSTR_COUNT)) {
        return;
    }

    kr55_voice_trigger(&ctx->voices[instr]);

    /* The hats' flip-flop is a cross-voice interaction: a closed hit releases
     * a still-ringing open hat. */
    if (instr == KRYPTON_INSTR_CLOSED_HAT) {
        kr55_voice_cut_open_hat(&ctx->voices[KRYPTON_INSTR_OPEN_HAT]);
    }
}

void krypton_trigger(krypton_context handle, krypton_instr instr,
                     uint8_t velocity)
{
    /* The KR-55 has no velocity control: the voice keys off the leading edge
     * and the argument is accepted for API symmetry only. Velocity 0 stays
     * reserved for the gated voices if any are added later. */
    (void)velocity;

    kr55_trigger((struct kr55_context_s *)handle, instr);
}

/* The fixed MIDI note map, pinned in docs/api.md. The KR-55 predates MIDI, so
 * this is a host-convenience choice following the General MIDI percussion
 * assignment; a note the library cannot play falls out of the switch. */
void krypton_trigger_note(krypton_context handle, uint8_t note,
                          uint8_t velocity)
{
    krypton_instr instr;

    (void)velocity;

    switch (note) {
    case KRYPTON_NOTE_BASS_DRUM:
        instr = KRYPTON_INSTR_BASS_DRUM;
        break;
    case KRYPTON_NOTE_SNARE:
        instr = KRYPTON_INSTR_SNARE;
        break;
    case KRYPTON_NOTE_CYMBAL:
        instr = KRYPTON_INSTR_CYMBAL;
        break;
    case KRYPTON_NOTE_CLOSED_HAT:
        instr = KRYPTON_INSTR_CLOSED_HAT;
        break;
    case KRYPTON_NOTE_OPEN_HAT:
        instr = KRYPTON_INSTR_OPEN_HAT;
        break;
    case KRYPTON_NOTE_LOW_CONGA:
        instr = KRYPTON_INSTR_LOW_CONGA;
        break;
    case KRYPTON_NOTE_HIGH_CONGA:
        instr = KRYPTON_INSTR_HIGH_CONGA;
        break;
    case KRYPTON_NOTE_BASS_TOM:
        instr = KRYPTON_INSTR_BASS_TOM;
        break;
    case KRYPTON_NOTE_TOM_TOM:
        instr = KRYPTON_INSTR_TOM_TOM;
        break;
    case KRYPTON_NOTE_RIMSHOT:
        instr = KRYPTON_INSTR_RIMSHOT;
        break;
    case KRYPTON_NOTE_CLAVES:
        instr = KRYPTON_INSTR_CLAVES;
        break;
    case KRYPTON_NOTE_COWBELL:
        instr = KRYPTON_INSTR_COWBELL;
        break;
    default:
        return;
    }

    kr55_trigger((struct kr55_context_s *)handle, instr);
}

void krypton_select_rhythm(krypton_context handle, krypton_rhythm_group group,
                           krypton_variation variation)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_select(ctx, (uint8_t)group, (uint8_t)variation);
}

void krypton_select_rhythms(krypton_context handle, uint16_t group_buttons,
                            krypton_variation variation)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_select_buttons(ctx, group_buttons, (uint8_t)variation);
}

void krypton_set_variation(krypton_context handle, krypton_variation variation)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_variation(ctx, (uint8_t)variation);
}

void krypton_start(krypton_context handle)
{
    kr55_pattern_start((struct kr55_context_s *)handle);
}

void krypton_stop(krypton_context handle)
{
    kr55_pattern_stop((struct kr55_context_s *)handle);
}

void krypton_intro_fill(krypton_context handle)
{
    kr55_pattern_intro_fill((struct kr55_context_s *)handle);
}

unsigned int krypton_intro_fill_lamps(const krypton_context handle)
{
    const struct kr55_context_s *ctx =
        (const struct kr55_context_s *)handle;

    if (ctx == 0) {
        return 0u;
    }
    return ctx->sequencer.lamps;
}

void krypton_set_tempo(krypton_context handle, uint16_t bpm, uint16_t frac_q16)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_tempo(ctx, ((uint32_t)bpm * 65536u) + (uint32_t)frac_q16);
}

void krypton_set_swing(krypton_context handle, int32_t swing_q16)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_swing(ctx, swing_q16);
}

void krypton_set_swing_mode(krypton_context handle, krypton_swing_mode mode)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_swing_mode(ctx, (uint8_t)mode);
}

int krypton_running(const krypton_context handle)
{
    const struct kr55_context_s *ctx =
        (const struct kr55_context_s *)handle;

    if (ctx == 0) {
        return 0;
    }
    return (ctx->sequencer.running != 0u) ? 1 : 0;
}

void krypton_set_master_volume(krypton_context handle, int32_t volume_q16)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_mixer_set_master(&ctx->mixer, volume_q16);
}

void krypton_set_group_volume(krypton_context handle, krypton_volume_group group,
                              int32_t volume_q16)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (ctx == 0) {
        return;
    }
    kr55_mixer_set_group(&ctx->mixer, group, volume_q16);
}

/* Quarter-note beats in one measure of the effective pattern. The length is
 * the meter-trimmed play length held by the sequencer: 32 steps are two 4/4
 * bars, 24 steps are two 3/4 bars and 20 steps are one 5/4 bar. Anything else
 * is a one-measure pattern of steps / 4 beats. */
static unsigned int view_beats_per_measure(uint8_t steps)
{
    if (steps == 32u) {
        return 4u;
    }
    if (steps == 24u) {
        return 3u;
    }
    if (steps == 20u) {
        return 5u;
    }
    return (unsigned int)steps / 4u;
}

int krypton_get_pattern_view(const krypton_context handle,
                             struct krypton_pattern_view *view)
{
    const struct kr55_context_s *ctx =
        (const struct kr55_context_s *)handle;
    const struct kr55_pattern *pattern;
    unsigned int step;
    uint8_t group;

    if ((ctx == 0) || (view == 0)) {
        return 0;
    }

    group = ctx->sequencer.group;
    pattern = ctx->sequencer.pattern;

    view->group = (krypton_rhythm_group)group;
    view->variation = (krypton_variation)ctx->sequencer.variation;
    view->step_count = ctx->sequencer.steps;
    view->beats_per_measure = view_beats_per_measure(ctx->sequencer.steps);

    /* Availability mirrors what the Intro/Fill-in button can play for this
     * selection, including the 5/4 group whose fill-in is its intro curve. */
    view->intro_available = (ctx->sequencer.intro != 0) ? 1u : 0u;
    view->fill_available = (ctx->sequencer.fill != 0) ? 1u : 0u;

    for (step = 0u; step < (unsigned int)KRYPTON_PATTERN_MAX_STEPS; step++) {
        if ((pattern != 0) && (step < (unsigned int)view->step_count)) {
            view->step_voices[step] =
                kr55_pattern_step_voices(group, pattern->rom[step]);
        } else {
            view->step_voices[step] = 0u;
        }
    }

    return 1;
}
