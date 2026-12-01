/*
 * kr55_pattern.c - rhythm selection and the sample-clocked step sequencer.
 *
 * The KR-55 plays a sixteenth-note grid. A pattern is a run of active-low ROM
 * step bytes; this file resolves each byte through the group's instrument
 * select lines and triggers the voices at a step boundary.
 *
 * The tempo is a Q16 BPM value. A sixteenth-note step lasts
 * 15 * sample_rate / bpm samples, which is held as an exact whole plus
 * fractional sample count and handed out one sample at a time, so fractional
 * tempos do not drift. Swing, intro and fill-in patterns are not part of this
 * basic sequencer yet.
 */

#include <string.h>

#include "kr55_internal.h"

/* The a/b/c instrument-select lines of each front-panel group, decoded from
 * the diode matrix. c selects congas (high) or toms (low); a and b select the
 * two multiplexed ROM outputs. */
struct kr55_group_route {
    uint8_t a;
    uint8_t b;
    uint8_t c;
};

static const struct kr55_group_route kr55_group_routes
    [KRYPTON_RHYTHM_GROUP_COUNT] = {
        /* 1  Waltz                     */ { 0u, 0u, 0u },
        /* 2  Ballad                    */ { 0u, 0u, 0u },
        /* 3  5/4 Beat                  */ { 0u, 0u, 1u },
        /* 4  Mambo/Rumba/Beguine       */ { 0u, 1u, 1u },
        /* 5  Pops                      */ { 0u, 0u, 0u },
        /* 6  Rock 4/5/6                */ { 1u, 0u, 0u },
        /* 7  Rock 10/11/12             */ { 0u, 0u, 0u },
        /* 8  Disco 4/5/6               */ { 1u, 0u, 0u },
        /* 9  Fox Trot/Shuffle/March    */ { 0u, 0u, 0u },
        /* 10 Swing                     */ { 0u, 0u, 1u },
        /* 11 Bossanova                 */ { 1u, 1u, 1u },
        /* 12 Cha-Cha/Samba/Afro        */ { 1u, 1u, 1u },
        /* 13 Enka/Tango/Habanera       */ { 0u, 0u, 0u },
        /* 14 Rock 1/2/3                */ { 0u, 0u, 0u },
        /* 15 Rock 7/8/9                */ { 1u, 0u, 0u },
        /* 16 Disco 1/2/3               */ { 0u, 0u, 0u }
    };

/* Latch the whole-sample length of the step that is starting and hand the
 * accumulated sub-sample fraction one whole sample at a time. */
static void latch_step(struct kr55_sequencer *seq)
{
    seq->step_remainder += seq->step_fraction;
    if (seq->step_remainder >= seq->step_den) {
        seq->step_remainder -= seq->step_den;
        seq->step_samples = seq->step_whole + 1u;
    } else {
        seq->step_samples = seq->step_whole;
    }
}

/* Store the exact step period num/den samples. The sub-sample phase is kept
 * across a tempo change, rescaled to the new denominator. */
static void set_step_period(struct kr55_sequencer *seq, uint64_t num,
                            uint32_t den)
{
    uint32_t whole = (uint32_t)(num / den);
    uint32_t fraction = (uint32_t)(num % den);

    if (seq->step_den != 0u) {
        uint64_t scaled =
            (((uint64_t)seq->step_remainder * den) + (seq->step_den / 2u)) /
            seq->step_den;

        seq->step_remainder = (scaled < den) ? (uint32_t)scaled : 0u;
    } else {
        seq->step_remainder = den / 2u;
    }

    if (whole == 0u) {
        whole = 1u;
        fraction = 0u;
    }

    seq->step_den = den;
    seq->step_whole = whole;
    seq->step_fraction = fraction;
    latch_step(seq);

    if (seq->step_pos > seq->step_samples) {
        seq->step_pos = seq->step_samples;
    }
}

void kr55_pattern_set_tempo(struct kr55_context_s *ctx, uint32_t tempo_q16)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    seq = &ctx->sequencer;

    if (tempo_q16 < KR55_MIN_TEMPO_Q16) {
        tempo_q16 = KR55_MIN_TEMPO_Q16;
    }
    if (tempo_q16 > KR55_MAX_TEMPO_Q16) {
        tempo_q16 = KR55_MAX_TEMPO_Q16;
    }
    seq->tempo_q16 = tempo_q16;

    /* A sixteenth note is a quarter of a beat: 60 / (bpm * 4) seconds. */
    set_step_period(seq,
                    ((uint64_t)15u * ctx->sample_rate) * 65536u, tempo_q16);
}

void kr55_pattern_set_sample_rate(struct kr55_context_s *ctx)
{
    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_tempo(ctx, ctx->sequencer.tempo_q16);
}

void kr55_pattern_init(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    seq = &ctx->sequencer;

    memset(seq, 0, sizeof(*seq));
    seq->tempo_q16 = KR55_DEFAULT_TEMPO_Q16;
    seq->group = (uint8_t)KRYPTON_GROUP_1_WALTZ;
    seq->variation = (uint8_t)KRYPTON_VARIATION_A;
    seq->pattern = kr55_pattern_lookup(seq->group, seq->variation);
    seq->steps = (seq->pattern != 0) ? seq->pattern->steps : 0u;
    seq->active = seq->pattern;
    seq->active_steps = seq->steps;
    seq->intro = kr55_pattern_intro(seq->group);
    seq->fill = kr55_pattern_fill(seq->group);

    kr55_pattern_set_tempo(ctx, KR55_DEFAULT_TEMPO_Q16);
}

unsigned int kr55_pattern_step_voices(uint8_t group, uint8_t rom_byte)
{
    struct kr55_group_route route;
    krypton_instr out7;
    krypton_instr out8;
    unsigned int mask = 0u;

    if (group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) {
        return 0u;
    }
    route = kr55_group_routes[group];

    /* Active-low: a clear bit fires the voice. */
    if ((rom_byte & 0x01u) == 0u) {
        mask |= 1u << (unsigned int)KRYPTON_INSTR_BASS_DRUM;
    }
    if ((rom_byte & 0x02u) == 0u) {
        mask |= 1u << (unsigned int)KRYPTON_INSTR_SNARE;
    }
    if ((rom_byte & 0x04u) == 0u) {
        mask |= 1u << (unsigned int)KRYPTON_INSTR_CYMBAL;
    }
    if ((rom_byte & 0x08u) == 0u) {
        mask |= 1u << (unsigned int)KRYPTON_INSTR_CLOSED_HAT;
    }
    if ((rom_byte & 0x10u) == 0u) {
        mask |= 1u << (unsigned int)KRYPTON_INSTR_OPEN_HAT;
    }
    if ((rom_byte & 0x20u) == 0u) {
        mask |= 1u << (unsigned int)(route.c != 0u
                                         ? KRYPTON_INSTR_LOW_CONGA
                                         : KRYPTON_INSTR_BASS_TOM);
    }

    if ((route.a == 0u) && (route.b == 0u)) {
        out7 = KRYPTON_INSTR_HIGH_CONGA;
        out8 = KRYPTON_INSTR_RIMSHOT;
    } else if ((route.a != 0u) && (route.b == 0u)) {
        out7 = KRYPTON_INSTR_HIGH_CONGA;
        out8 = KRYPTON_INSTR_COWBELL;
    } else if ((route.a == 0u) && (route.b != 0u)) {
        out7 = KRYPTON_INSTR_HIGH_CONGA;
        out8 = KRYPTON_INSTR_CLAVES;
    } else {
        out7 = KRYPTON_INSTR_RIMSHOT;
        out8 = KRYPTON_INSTR_COWBELL;
    }

    if ((route.c == 0u) && (out7 == KRYPTON_INSTR_HIGH_CONGA)) {
        out7 = KRYPTON_INSTR_TOM_TOM;
    }

    if ((rom_byte & 0x40u) == 0u) {
        mask |= 1u << (unsigned int)out7;
    }
    if ((rom_byte & 0x80u) == 0u) {
        mask |= 1u << (unsigned int)out8;
    }

    return mask;
}

/* One measure of a main pattern. A two-bar 4/4 pattern is 32 sixteenths, a
 * two-bar 3/4 pattern 24, and a one-bar 5/4 pattern 20. */
static uint8_t measure_steps(const struct kr55_sequencer *seq)
{
    if (seq->steps == 32u) {
        return 16u;
    }
    if (seq->steps == 24u) {
        return 12u;
    }
    return seq->steps;
}

/* Step where the short fill window opens: the third beat of the second
 * measure of a two-measure pattern. A beat is four sixteenths, so two beats
 * are eight steps and the window is the last eight steps of the pattern. The
 * one-measure 5/4 pattern has no second measure and therefore no short fill;
 * the hardware keeps its intro and fill curve identical for that meter. */
static uint8_t short_fill_start(const struct kr55_sequencer *seq)
{
    if ((seq->steps == 32u) || (seq->steps == 24u)) {
        return (uint8_t)(seq->steps - 8u);
    }
    return seq->steps;
}

/* The panel lamps above the Intro/Fill-in button. The left lamp means the
 * intro curve is available (stopped, or the short fill window while running);
 * the right lamp means the fill-in curve is available. Per the owner's manual
 * the left lamp lights again once the playhead reaches the third beat of the
 * second measure, and the right lamp lights for the rest of the pattern. */
static void update_lamps(struct kr55_sequencer *seq)
{
    uint8_t lamps = 0u;

    if (seq->running == 0u) {
        if (seq->intro != 0) {
            lamps |= KR55_LAMP_LEFT_INTRO;
        }
    } else if (seq->mode == (uint8_t)KR55_MODE_MAIN) {
        if ((seq->intro != 0) && (seq->step >= short_fill_start(seq))) {
            lamps |= KR55_LAMP_LEFT_INTRO;
        } else if (seq->fill != 0) {
            lamps |= KR55_LAMP_RIGHT_FILL;
        }
    } else if (seq->mode == (uint8_t)KR55_MODE_INTRO) {
        lamps |= KR55_LAMP_LEFT_INTRO;
    } else {
        lamps |= KR55_LAMP_RIGHT_FILL;
    }

    seq->lamps = lamps;
}

static void set_main_active(struct kr55_sequencer *seq, uint8_t step)
{
    seq->mode = (uint8_t)KR55_MODE_MAIN;
    seq->active = seq->pattern;
    seq->active_steps = seq->steps;
    seq->step = step;
}

void kr55_pattern_select(struct kr55_context_s *ctx, uint8_t group,
                         uint8_t variation)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    if ((group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) ||
        (variation >= (uint8_t)KRYPTON_VARIATION_COUNT)) {
        return;
    }
    seq = &ctx->sequencer;

    seq->group = group;
    seq->variation = variation;
    seq->pattern = kr55_pattern_lookup(group, variation);
    seq->steps = (seq->pattern != 0) ? seq->pattern->steps : 0u;
    seq->intro = kr55_pattern_intro(group);
    seq->fill = kr55_pattern_fill(group);
    set_main_active(seq, 0u);
    seq->fill_pending = 0u;
    seq->short_pending = 0u;

    /* A selection restarts the playhead at the first step. */
    seq->started = 0u;
    seq->step_pos = 0u;
    update_lamps(seq);
}

void kr55_pattern_set_variation(struct kr55_context_s *ctx, uint8_t variation)
{
    struct kr55_sequencer *seq;
    const struct kr55_pattern *pattern;

    if (ctx == 0) {
        return;
    }
    if (variation >= (uint8_t)KRYPTON_VARIATION_COUNT) {
        return;
    }
    seq = &ctx->sequencer;
    pattern = kr55_pattern_lookup(seq->group, variation);
    if (pattern == 0) {
        return;
    }

    /* The bank address lines change in place: no playhead reset. If the new
     * pattern is shorter, wrap the current step into it. */
    seq->variation = variation;
    seq->pattern = pattern;
    seq->steps = pattern->steps;
    if (seq->mode == (uint8_t)KR55_MODE_MAIN) {
        seq->active = pattern;
        seq->active_steps = pattern->steps;
        if (seq->step >= seq->steps) {
            seq->step = 0u;
        }
    } else if (seq->return_step >= seq->steps) {
        seq->return_step = 0u;
    }
    update_lamps(seq);
}

void kr55_pattern_start(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    seq = &ctx->sequencer;

    seq->running = 1u;
    seq->started = 0u;
    seq->fill_pending = 0u;
    seq->short_pending = 0u;
    seq->return_step = 0u;
    set_main_active(seq, 0u);
    seq->step_pos = 0u;
    seq->step_remainder = seq->step_den / 2u;
    latch_step(seq);
    update_lamps(seq);
}

void kr55_pattern_stop(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    seq = &ctx->sequencer;

    seq->running = 0u;
    seq->started = 0u;
    seq->fill_pending = 0u;
    seq->short_pending = 0u;
    seq->return_step = 0u;
    set_main_active(seq, 0u);
    seq->step_pos = 0u;
    update_lamps(seq);
}

void kr55_pattern_intro_fill(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq;

    if (ctx == 0) {
        return;
    }
    seq = &ctx->sequencer;

    if (seq->running == 0u) {
        if (seq->intro == 0) {
            /* No intro transcribed for this group: the button starts the main
             * pattern instead, and does nothing when the group has neither. */
            if (seq->pattern != 0) {
                kr55_pattern_start(ctx);
            }
            return;
        }

        seq->running = 1u;
        seq->started = 0u;
        seq->mode = (uint8_t)KR55_MODE_INTRO;
        seq->active = seq->intro;
        seq->active_steps = seq->intro->steps;
        seq->step = 0u;
        seq->step_pos = 0u;
        seq->return_step = 0u;
        seq->fill_pending = 0u;
        seq->short_pending = 0u;
        seq->step_remainder = seq->step_den / 2u;
        latch_step(seq);
        update_lamps(seq);
        return;
    }

    /* A running press only acts on the main pattern; ignore it while an intro
     * or fill is already playing. */
    if (seq->mode != (uint8_t)KR55_MODE_MAIN) {
        return;
    }

    if ((seq->intro != 0) && (seq->step >= short_fill_start(seq))) {
        seq->short_pending = 1u;
        seq->fill_pending = 0u;
    } else if (seq->fill != 0) {
        seq->fill_pending = 1u;
        seq->short_pending = 0u;
    }
}

static uint8_t fire_step(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq = &ctx->sequencer;
    unsigned int mask;
    unsigned int instr;

    if (seq->active == 0) {
        return 0u;
    }

    mask = kr55_pattern_step_voices(seq->group, seq->active->rom[seq->step]);
    if (mask == 0u) {
        return 0u;
    }

    for (instr = 0u; instr < (unsigned int)KRYPTON_INSTR_COUNT; instr++) {
        if ((mask & (1u << instr)) != 0u) {
            kr55_trigger(ctx, (krypton_instr)instr);
        }
    }
    return 1u;
}

/* Move the playhead at a step boundary, handling the intro/fill transitions. */
static void advance_step(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq = &ctx->sequencer;
    uint8_t next = (uint8_t)(seq->step + 1u);

    if (seq->mode == (uint8_t)KR55_MODE_MAIN) {
        /* The short fill plays the tail of the intro curve in place of the
         * rest of the current measure. The tail is aligned so its last step
         * falls on the bar line, which is how the owner's manual describes it:
         * the left lamp lights at the third beat of the second measure, and
         * the main pattern resumes at the third measure. A press on the final
         * step leaves no room for a short fill, so it becomes a full fill
         * request for the next measure instead of being dropped. */
        if (seq->short_pending != 0u) {
            uint8_t pos = (uint8_t)(seq->step + 1u);
            uint8_t phase = (uint8_t)(pos % measure_steps(seq));

            seq->short_pending = 0u;
            seq->fill_pending = 0u;
            if (phase != 0u) {
                uint8_t len = (uint8_t)(measure_steps(seq) - phase);
                uint8_t start = (seq->intro->steps >= len)
                                    ? (uint8_t)(seq->intro->steps - len)
                                    : 0u;

                seq->mode = (uint8_t)KR55_MODE_INTRO;
                seq->active = seq->intro;
                seq->active_steps = seq->intro->steps;
                seq->step = start;
                seq->return_step = (uint8_t)((pos + len) % seq->steps);
                update_lamps(seq);
                return;
            }
            seq->fill_pending = (seq->fill != 0) ? 1u : 0u;
        }

        if (next >= seq->steps) {
            next = 0u;
        }

        /* A full fill-in replaces the next whole measure. It runs for the
         * length of the fill curve in the ROM, and the main pattern resumes
         * where the playhead would have reached, so the pattern keeps its
         * phase even when a group's fill curve is not exactly one bar long. */
        if ((seq->fill_pending != 0u) &&
            ((next % measure_steps(seq)) == 0u)) {
            seq->fill_pending = 0u;
            seq->mode = (uint8_t)KR55_MODE_FILL;
            seq->active = seq->fill;
            seq->active_steps = seq->fill->steps;
            seq->step = 0u;
            seq->return_step =
                (uint8_t)((next + seq->fill->steps) % seq->steps);
            update_lamps(seq);
            return;
        }

        seq->step = next;
        update_lamps(seq);
        return;
    }

    /* An intro or fill runs to its end: when it finishes, return to the main
     * pattern at the step computed when it started. Without a main pattern
     * there is nothing to return to, so the sequencer stops. */
    if (next >= seq->active_steps) {
        if (seq->pattern == 0) {
            seq->running = 0u;
            seq->active = 0;
            seq->active_steps = 0u;
            seq->step = 0u;
        } else {
            set_main_active(seq, seq->return_step);
        }
        update_lamps(seq);
        return;
    }

    seq->step = next;
    update_lamps(seq);
}

uint8_t kr55_pattern_tick(struct kr55_context_s *ctx)
{
    struct kr55_sequencer *seq;
    uint8_t fired;

    if (ctx == 0) {
        return 0u;
    }
    seq = &ctx->sequencer;

    if ((seq->running == 0u) || (seq->active == 0) ||
        (seq->active_steps == 0u)) {
        return 0u;
    }

    if (seq->started == 0u) {
        seq->started = 1u;
        fired = fire_step(ctx);
        seq->step_pos = seq->step_samples - 1u;
        return fired;
    }

    if (seq->step_pos != 0u) {
        seq->step_pos--;
        return 0u;
    }

    advance_step(ctx);
    latch_step(seq);

    fired = fire_step(ctx);
    seq->step_pos = seq->step_samples - 1u;
    return fired;
}
