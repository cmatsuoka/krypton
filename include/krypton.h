/*
 * krypton.h - public API of the Korg KR-55 library.
 *
 * The KR-55 is a twelve-voice analogue drum machine with a masked-ROM rhythm
 * sequencer. This library is an integer-only (32-bit fixed point)
 * reimplementation of its sound generation and rhythm engine. It renders a
 * mono mix into both channels of a caller-supplied interleaved stereo buffer.
 * It has no I/O and no floating point in the audio path or the API.
 *
 * A context is created with krypton_create_context(), which also builds the
 * shared full-period sine table on first use.
 *
 * The library is not thread-safe. A context must be used from one thread at a
 * time; krypton_process() and the setters must never run concurrently.
 */

#ifndef KRYPTON_KRYPTON_H
#define KRYPTON_KRYPTON_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Library version. major/minor/patch are packed as 0x00MMmmpp.
 * The plain integer constant keeps KRYPTON_VERSION_NUMBER usable in #if. */
#define KRYPTON_VERSION_MAJOR 0
#define KRYPTON_VERSION_MINOR 1
#define KRYPTON_VERSION_PATCH 0
#define KRYPTON_VERSION_NUMBER \
    ((KRYPTON_VERSION_MAJOR << 16) | (KRYPTON_VERSION_MINOR << 8) | \
     KRYPTON_VERSION_PATCH)

/* Sample rate used when the caller passes 0 to krypton_create_context() or
 * krypton_set_sample_rate(). The KR-55's sample set is 44.1 kHz mono. */
#define KRYPTON_DEFAULT_SAMPLE_RATE 44100u

/* Opaque context handle. The definition is private to the library. */
typedef void *krypton_context;

/* The twelve voices. The order is the panel order and the MIDI map's
 * instrument order. Voices that are not implemented yet ignore a trigger. */
typedef enum {
    KRYPTON_INSTR_BASS_DRUM = 0,
    KRYPTON_INSTR_SNARE,
    KRYPTON_INSTR_CYMBAL,
    KRYPTON_INSTR_CLOSED_HAT,
    KRYPTON_INSTR_OPEN_HAT,
    KRYPTON_INSTR_LOW_CONGA,
    KRYPTON_INSTR_HIGH_CONGA,
    KRYPTON_INSTR_BASS_TOM,
    KRYPTON_INSTR_TOM_TOM,
    KRYPTON_INSTR_RIMSHOT,
    KRYPTON_INSTR_CLAVES,
    KRYPTON_INSTR_COWBELL,
    KRYPTON_INSTR_COUNT = 12
} krypton_instr;

/* Allocate and initialize a context. A sample_rate of 0 selects
 * KRYPTON_DEFAULT_SAMPLE_RATE. Returns NULL when the context cannot be
 * allocated. The returned handle must be released with
 * krypton_destroy_context(). */
krypton_context krypton_create_context(uint32_t sample_rate);

/* Release a context returned by krypton_create_context(). A null context is
 * ignored. Destroying a context exactly once is the caller's responsibility;
 * using a context after it has been destroyed is undefined behaviour. */
void krypton_destroy_context(krypton_context ctx);

/* Change the sample rate and rebuild the rate-derived state. A sample_rate of
 * 0 selects KRYPTON_DEFAULT_SAMPLE_RATE. The pattern selection is preserved.
 * Must not run while krypton_process() is running on another thread. */
void krypton_set_sample_rate(krypton_context ctx, uint32_t sample_rate);

/* Reset the context to its power-on defaults, keeping the sample rate. */
void krypton_reset(krypton_context ctx);

/* Render `frames` interleaved stereo frames into stereo_out. The engine is
 * mono, so the mono mix is written to both channels. A null context or a null
 * buffer writes silence. Must not run concurrently with a setter. */
void krypton_process(krypton_context ctx, int16_t *stereo_out, size_t frames);

/* Trigger one voice. The hardware has no velocity control and the KR-55's
 * voices key off the leading edge, so `velocity` is accepted and discarded.
 * Triggering a voice that is not implemented yet is ignored. */
void krypton_trigger(krypton_context ctx, krypton_instr instr, uint8_t velocity);

#ifdef __cplusplus
}
#endif

#endif /* KRYPTON_KRYPTON_H */
