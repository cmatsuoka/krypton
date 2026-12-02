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

void krypton_process(krypton_context handle, int16_t *stereo_out, size_t frames)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;
    unsigned int bus_need;
    unsigned int active;
    size_t i;
    unsigned int v;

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
     * both channels. */
    for (i = 0u; i < frames; i++) {
        struct kr55_bus_frame bus;
        int64_t group_sum[KRYPTON_VOLUME_GROUP_COUNT] = { 0 };
        int32_t mono;
        int16_t sample;

        /* The sequencer can trigger a voice in the middle of the buffer. When
         * it does, recompute the bus mask so a newly active voice never reads
         * a bus this buffer did not generate. */
        if (ctx->sequencer.running != 0u) {
            if (kr55_pattern_tick(ctx) != 0u) {
                bus_need = context_bus_need(ctx, &active);
            }
        }

        kr55_buses_process_mask(&ctx->buses, &bus, bus_need);

        for (v = 0u; v < (unsigned int)KRYPTON_INSTR_COUNT; v++) {
            if (ctx->voices[v].active != 0) {
                unsigned int group = ctx->voices[v].group;

                group_sum[group] +=
                    (int64_t)kr55_voice_process(&ctx->voices[v], &bus);
            }
        }

        mono = kr55_mixer_process(&ctx->mixer, group_sum);
        sample = (int16_t)kr55_q31_to_q15(mono);
        stereo_out[i * 2u] = sample;
        stereo_out[i * 2u + 1u] = sample;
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
     * and the argument is accepted for API symmetry only. */
    (void)velocity;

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
