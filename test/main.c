/*
 * main.c - test harness for the Krypton library.
 *
 * Commands:
 *   --init              report the context size, the default sample rate and
 *                       the sine table footprint
 *   --sine              verify the shared sine table against
 *                       floor(32767*sin(2*pi*i/1024) + 0.5)
 *   --gain              verify the Q16 gain multiply, including gains above
 *                       unity
 *   --silence [path]    render silence, check it, and write a WAV file
 *
 * Exit status is 0 when every check passed, 1 otherwise.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "krypton.h"
#include "kr55_fixed.h"
#include "kr55_internal.h"
#include "wav_writer.h"

#ifndef TEST_PI
#define TEST_PI 3.14159265358979323846
#endif

#define TEST_SILENCE_SECONDS 0.25

static int failures = 0;

static void fail(const char *what)
{
    printf("FAIL: %s\n", what);
    failures++;
}

static void ok(const char *what)
{
    printf("ok  : %s\n", what);
}

static struct kr55_context_s *context_new(void)
{
    struct kr55_context_s *ctx =
        (struct kr55_context_s *)malloc(sizeof(struct kr55_context_s));

    if (ctx == 0) {
        printf("FAIL: out of memory\n");
        exit(1);
    }
    return ctx;
}

static int command_init(void)
{
    struct kr55_context_s *ctx = context_new();
    krypton_context handle;

    printf("context size        : %lu bytes\n",
           (unsigned long)sizeof(struct kr55_context_s));
    printf("default sample rate : %u Hz\n", (unsigned)KRYPTON_DEFAULT_SAMPLE_RATE);

    kr55_init(ctx, 0);
    if (ctx->sample_rate != KRYPTON_DEFAULT_SAMPLE_RATE) {
        fail("kr55_init(ctx, 0) did not select the default sample rate");
    } else {
        ok("kr55_init(ctx, 0) selects the default sample rate");
    }

    krypton_set_sample_rate((krypton_context)ctx, 22050);
    if (ctx->sample_rate != 22050u) {
        fail("krypton_set_sample_rate() did not take effect");
    } else {
        ok("krypton_set_sample_rate() takes effect");
    }

    krypton_reset((krypton_context)ctx);
    if (ctx->sample_rate != 22050u) {
        fail("krypton_reset() did not keep the sample rate");
    } else {
        ok("krypton_reset() keeps the sample rate");
    }

    handle = krypton_create_context(0);
    if (handle == 0) {
        fail("krypton_create_context() returned null");
    } else {
        if (((struct kr55_context_s *)handle)->sample_rate !=
            KRYPTON_DEFAULT_SAMPLE_RATE) {
            fail("krypton_create_context(0) did not select the default rate");
        } else {
            ok("krypton_create_context(0) selects the default sample rate");
        }
        krypton_destroy_context(handle);
    }

    printf("sine quadrant       : %u entries, %lu bytes\n",
           (unsigned)KR55_SINE_QUAD_SIZE,
           (unsigned long)(KR55_SINE_QUAD_SIZE * sizeof(int16_t)));
    printf("sine table (shared) : %u entries, %lu bytes\n",
           (unsigned)KR55_SINE_TABLE_SIZE,
           (unsigned long)(KR55_SINE_TABLE_SIZE * sizeof(int16_t)));

    free(ctx);
    return failures == 0 ? 0 : 1;
}

static int command_sine(void)
{
    krypton_context handle = krypton_create_context(KRYPTON_DEFAULT_SAMPLE_RATE);
    unsigned int i;
    int mismatches = 0;
    int worst = 0;
    int fallback_mismatches = 0;

    if (handle == 0) {
        fail("krypton_create_context() returned null");
        return 1;
    }

    if (kr55_sine == 0) {
        fail("context creation did not rebuild the sine table");
        krypton_destroy_context(handle);
        return 1;
    }

    for (i = 0; i < KR55_SINE_TABLE_SIZE; i++) {
        double exact = 32767.0 *
            sin(2.0 * TEST_PI * (double)i / (double)KR55_SINE_TABLE_SIZE);
        int expected = (int)floor(exact + 0.5);
        int got = (int)kr55_sine[i];
        int error = got - expected;

        if (error < 0) {
            error = -error;
        }
        if (error > worst) {
            worst = error;
        }
        if (error != 0) {
            if (mismatches < 8) {
                printf("      i=%u: got %d, expected %d\n", i, got, expected);
            }
            mismatches++;
        }

        if ((int)kr55_sine_at(i) != got) {
            fallback_mismatches++;
        }
    }

    if (mismatches != 0) {
        printf("FAIL: %d of %u rebuilt entries differ (worst %d LSB)\n",
               mismatches, (unsigned)KR55_SINE_TABLE_SIZE, worst);
        failures++;
    } else {
        ok("the rebuilt table matches floor(32767*sin(2*pi*i/1024)+0.5)");
    }

    if (fallback_mismatches != 0) {
        fail("the quadrant fallback disagrees with the rebuilt table");
    } else {
        ok("the quadrant lookup agrees with the rebuilt table");
    }

    if ((KR55_SINE_QUAD_SIZE * sizeof(int16_t)) != 514u) {
        fail("the sine quadrant is not 514 bytes");
    } else {
        ok("the sine quadrant is 514 bytes (257 x int16)");
    }

    /* Interpolation quality over a dense set of fractional phases. */
    {
        unsigned int phases = 4096u;
        int worst_interp = 0;

        for (i = 0u; i < phases; i++) {
            uint32_t phase = (uint32_t)((uint64_t)i << 16);
            double exact = 32767.0 * sin(2.0 * TEST_PI * (double)phase
                / 268435456.0);
            int expected = (int)floor(exact + 0.5);
            int got = (int)kr55_sine_interp(phase);
            int error = got - expected;

            if (error < 0) {
                error = -error;
            }
            if (error > worst_interp) {
                worst_interp = error;
            }
        }
        if (worst_interp > 1) {
            printf("FAIL: sine interpolation is off by %d LSB\n",
                worst_interp);
            failures++;
        } else {
            printf("ok  : sine interpolation tracks sin() (worst %d LSB)\n",
                worst_interp);
        }
        if ((int)kr55_sine_interp(256u << 18) != 32767) {
            fail("sine interpolation is not exact at the peak");
        } else {
            ok("sine interpolation is exact at whole table indices");
        }
    }

    /* The table is shared, not stored in the context. */
    {
        const char *table = (const char *)kr55_sine;
        const char *ctx_start = (const char *)handle;
        const char *ctx_end = ctx_start + sizeof(struct kr55_context_s);

        if ((table >= ctx_start) && (table < ctx_end)) {
            fail("the sine table lives inside the context");
        } else {
            ok("the sine table is shared, not stored in the context");
        }
    }

    krypton_destroy_context(handle);
    return failures == 0 ? 0 : 1;
}

static int command_gain(void)
{
    /* Gain parameters are Q16 units: 1.0 is 65536. The interesting case is
     * a gain above unity, which a Q31 gain could not represent at all. */
    const int32_t unity = 65536;
    const int32_t max_level = 262144;   /* 4.0 */
    int64_t product;

    product = kr55_mul_q31_gain(2147483647, unity);
    if (product != 2147483647) {
        printf("FAIL: unity gain changed the sample (%lld)\n", (long long)product);
        failures++;
    } else {
        ok("unity gain leaves a Q31 sample unchanged");
    }

    product = kr55_mul_q31_gain(2147483647, unity / 2);
    if (product != 2147483647LL / 2) {
        printf("FAIL: half gain gave %lld\n", (long long)product);
        failures++;
    } else {
        ok("half gain halves a Q31 sample");
    }

    if (kr55_mul_q31_gain(2147483647, 0) != 0) {
        fail("zero gain did not silence the sample");
    } else {
        ok("zero gain silences a Q31 sample");
    }

    if (kr55_mul_q31_gain(-2147483647, unity) > 0) {
        fail("a negative sample changed sign");
    } else {
        ok("a negative sample keeps its sign");
    }

    product = kr55_mul_q31_gain(2147483647, max_level);
    if (product != 2147483647LL * 4LL) {
        printf("FAIL: 4.0 gain gave %lld, expected %lld\n",
               (long long)product, 2147483647LL * 4LL);
        failures++;
    } else {
        ok("4.0 gain is exact in 64 bits (a Q31 gain could not hold it)");
    }

    return failures == 0 ? 0 : 1;
}

static int command_silence(const char *path)
{
    krypton_context ctx = krypton_create_context(KRYPTON_DEFAULT_SAMPLE_RATE);
    const uint32_t sample_rate = KRYPTON_DEFAULT_SAMPLE_RATE;
    size_t frames = (size_t)((TEST_SILENCE_SECONDS * (double)sample_rate) + 0.5);
    int16_t *buffer = (int16_t *)malloc(frames * 2u * sizeof(int16_t));
    size_t i;
    int nonzero = 0;

    if ((ctx == 0) || (buffer == 0)) {
        printf("FAIL: out of memory\n");
        free(buffer);
        krypton_destroy_context(ctx);
        return 1;
    }

    memset(buffer, 0xA5, frames * 2u * sizeof(int16_t));

    krypton_process(ctx, buffer, frames);

    for (i = 0; i < frames * 2u; i++) {
        if (buffer[i] != 0) {
            nonzero++;
        }
    }

    if (nonzero != 0) {
        printf("FAIL: %d samples are not silent\n", nonzero);
        failures++;
    } else {
        ok("the renderer writes silence over a non-zero sentinel buffer");
    }

    if (wav_write_stereo16(path, buffer, frames, sample_rate) != 0) {
        printf("FAIL: could not write %s\n", path);
        failures++;
    } else {
        printf("ok  : wrote %s (%lu frames)\n", path, (unsigned long)frames);
    }

    free(buffer);
    krypton_destroy_context(ctx);
    return failures == 0 ? 0 : 1;
}

static void usage(const char *program)
{
    printf("usage: %s <command>\n\n", program);
    printf("  --init             report the context size, the default sample rate\n"
           "                     and the sine table footprint\n"
           "  --sine             verify the shared sine table, index by index\n"
           "  --gain             verify the Q16 gain multiply, including >unity\n"
           "  --silence [path]   render silence, check it and write a WAV file\n"
           "                     (default path: build/silence.wav)\n"
           "  --help             this text\n");
}

int main(int argc, char **argv)
{
    const char *command;
    const char *path = "build/silence.wav";

    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    command = argv[1];

    if (strcmp(command, "--init") == 0) {
        return command_init();
    }
    if (strcmp(command, "--sine") == 0) {
        return command_sine();
    }
    if (strcmp(command, "--gain") == 0) {
        return command_gain();
    }
    if (strcmp(command, "--silence") == 0) {
        if (argc > 2) {
            path = argv[2];
        }
        return command_silence(path);
    }
    if (strcmp(command, "--help") == 0) {
        usage(argv[0]);
        return 0;
    }

    usage(argv[0]);
    return 1;
}
