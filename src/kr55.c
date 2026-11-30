/*
 * kr55.c - context handling and public entry points of the Krypton library.
 *
 * This file follows the shared fixed-point DSP layer's context lifecycle and
 * bounded buffer clear. The internal symbols use the kr55_ prefix; the
 * host-visible entry points use krypton_.
 *
 * The renderer is still silent: the shared Ring1/Ring2/noise buses are part of
 * the context now, and the voices and sequencer that consume them arrive in
 * later phases. krypton_process() already has its final signature.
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

void krypton_process(krypton_context handle, int16_t *stereo_out, size_t frames)
{
    struct kr55_context_s *ctx = (struct kr55_context_s *)handle;

    if (frames == 0u) {
        return;
    }

    /* Phase 1 has no voices yet. A null context or a null buffer writes
     * silence, so the caller can render unconditionally. */
    (void)ctx;
    if (stereo_out == 0) {
        return;
    }

    clear_stereo(stereo_out, frames);
}
