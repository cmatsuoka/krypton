/*
 * kr55_pattern.c - rhythm selection and the sample-clocked step sequencer.
 *
 * The KR-55 plays a sixteenth-note grid. A pattern is a run of active-low ROM
 * step bytes; this file resolves each byte through the group's instrument
 * select lines and triggers the voices at a step boundary.
 *
 * The panel rules are modelled here too. Several group buttons resolve by the
 * physical priority (upper row, then rightmost), which is the highest group
 * number. WALTZ and BALLAD force triple time and 5/4 forces five-four; their
 * precedence is 5/4, then Ballad, then Waltz. Holding the Swing group button
 * with a group to its right applies the swing amount to that selection.
 *
 * The tempo is a Q16 BPM value. A sixteenth-note step lasts
 * 15 * sample_rate / bpm samples, which is held as an exact whole plus
 * fractional sample count and handed out one sample at a time, so fractional
 * tempos do not drift. Every group, Ballad included, uses the same step clock;
 * the meter only changes how many steps make a measure. Swing lengthens the
 * first step of each pair and shortens the second by the same amount, so a
 * pair keeps the exact straight duration and the clock still does not drift.
 * The control approximates the panel's reverse-log taper with a 17-point
 * piecewise-linear curve: half travel is the 2:1 triplet and full travel is
 * the 71:29 pair (about 2.45:1).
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

static void update_lamps(struct kr55_sequencer *seq);
static void set_main_active(struct kr55_sequencer *seq, uint8_t step);
static void apply_selection(struct kr55_context_s *ctx, uint16_t buttons,
                            uint8_t variation, uint8_t restart);

/* Swing applies to the Swing group in SWING_ONLY mode, to every pattern in
 * ALL_RHYTHMS mode, and always when the Swing button was held together with a
 * group to its right. The amount itself is zero by default, so the switch
 * position alone does not change the timing. */
static int swing_is_active(const struct kr55_sequencer *seq)
{
    if (seq->swing_q16 == 0u) {
        return 0;
    }
    if (seq->swing_auto != 0u) {
        return 1;
    }
    if (seq->swing_mode == (uint8_t)KRYPTON_SWING_ALL_RHYTHMS) {
        return 1;
    }
    return seq->group == (uint8_t)KRYPTON_GROUP_10_SWING;
}

/* The swing displacement as a fraction of a straight step, in Q16. The panel's
 * SWING BEAT pot is a reverse-log (C-taper) control, so its resistance rises
 * steeply at first and then flattens. Model its resistance fraction as
 * f(x) = log(1 + k*x) / log(1 + k), with k chosen so that half travel is the
 * classic 2:1 triplet. The step-length ratio is 1 + (42/29)*f, so full travel
 * is the 71:29 pair (about 2.45:1). The curve is sampled at 17 knob positions
 * and linearly interpolated; only the 16 short segments are evaluated. The
 * displacement is a whole sample count so the samples added to the first step
 * are removed from the second and a pair keeps its exact straight length. */
#define KR55_SWING_TABLE_SIZE 17u

static const uint16_t kr55_swing_displacement_table[KR55_SWING_TABLE_SIZE] = {
    0u, 6214u, 10409u, 13483u, 15861u, 17774u, 19356u, 20694u, 21845u,
    22851u, 23739u, 24532u, 25246u, 25893u, 26483u, 27025u, 27525u
};

static uint32_t swing_displacement_q16(const struct kr55_sequencer *seq)
{
    uint32_t swing = seq->swing_q16;
    uint32_t scaled;
    uint32_t index;
    uint32_t fraction;
    uint32_t displacement;

    /* Keep the table index in bounds for any future writer of swing_q16
     * that skips the public setter's clamp. */
    if (swing > 65536u) {
        swing = 65536u;
    }

    scaled = swing * (KR55_SWING_TABLE_SIZE - 1u);
    index = scaled / 65536u;
    fraction = scaled % 65536u;
    displacement = kr55_swing_displacement_table[index];

    if ((index + 1u) < KR55_SWING_TABLE_SIZE) {
        uint32_t next = kr55_swing_displacement_table[index + 1u];

        displacement += (uint32_t)(
            ((uint64_t)(next - displacement) * fraction + 32768u) / 65536u);
    }
    return displacement;
}

/* Latch the whole-sample length of the step that is starting and hand the
 * accumulated sub-sample fraction one whole sample at a time. The first step
 * of a pair is lengthened and the second shortened when swing is active, by
 * the same displacement in samples. */
static void latch_step(struct kr55_sequencer *seq)
{
    uint32_t length;

    seq->step_remainder += seq->step_fraction;
    if (seq->step_remainder >= seq->step_den) {
        seq->step_remainder -= seq->step_den;
        length = seq->step_whole + 1u;
    } else {
        length = seq->step_whole;
    }

    if (swing_is_active(seq) != 0) {
        uint32_t displacement = (uint32_t)(
            ((uint64_t)seq->step_whole * swing_displacement_q16(seq) + 32768u) /
            65536u);

        if ((seq->step & 1u) != 0u) {
            length = (length > displacement) ? (length - displacement) : 1u;
        } else {
            length += displacement;
        }
    }

    seq->step_samples = length;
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

/* The exact straight sixteenth-note period in samples, as num/den. The panel
 * tempo sets one clock for every group; the Ballad pattern keeps the same
 * sixteenth-note step as the rest of the rhythms. */
static uint64_t step_period_num(const struct kr55_context_s *ctx)
{
    const uint64_t sixteenth = 15u;

    return sixteenth * ctx->sample_rate * 65536u;
}

static void update_step_period(struct kr55_context_s *ctx)
{
    if (ctx == 0) {
        return;
    }
    set_step_period(&ctx->sequencer, step_period_num(ctx),
                    ctx->sequencer.tempo_q16);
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

    update_step_period(ctx);
}

void kr55_pattern_set_swing(struct kr55_context_s *ctx, int32_t swing_q16)
{
    if (ctx == 0) {
        return;
    }
    if (swing_q16 < 0) {
        swing_q16 = 0;
    }
    if (swing_q16 > 65536) {
        swing_q16 = 65536;
    }
    ctx->sequencer.swing_q16 = (uint32_t)swing_q16;
}

void kr55_pattern_set_swing_mode(struct kr55_context_s *ctx, uint8_t mode)
{
    if (ctx == 0) {
        return;
    }
    if (mode >= (uint8_t)KRYPTON_SWING_MODE_COUNT) {
        return;
    }
    ctx->sequencer.swing_mode = mode;
}

void kr55_pattern_set_sample_rate(struct kr55_context_s *ctx)
{
    if (ctx == 0) {
        return;
    }
    kr55_pattern_set_tempo(ctx, ctx->sequencer.tempo_q16);
}

/* The main pattern length after the special beat buttons have had their
 * say. A forced meter resets the hardware step counter before the stored
 * block ends, so the first 24 (3/4 or 6/8) or 20 (5/4) musical steps are
 * used. */
static uint8_t main_steps_for(const struct kr55_sequencer *seq,
                              const struct kr55_pattern *pattern)
{
    uint8_t steps;

    if (pattern == 0) {
        return 0u;
    }
    steps = pattern->steps;
    if ((seq->meter == (uint8_t)KR55_METER_TRIPLE) && (steps > 24u)) {
        steps = 24u;
    } else if ((seq->meter == (uint8_t)KR55_METER_FIVE_FOUR) && (steps > 20u)) {
        steps = 20u;
    }
    return steps;
}

/* The panel's diode chain gives the upper-row button priority over the lower
 * one in the same column, and the rightmost button priority over the rest.
 * The panel layout puts groups 9-16 in the upper row and groups 1-8 below
 * them, so the rule is exactly "the highest group number wins". */
static uint8_t priority_group(uint16_t buttons)
{
    uint8_t group;

    for (group = (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT; group > 0u; group--) {
        if ((buttons & ((uint16_t)1u << (group - 1u))) != 0u) {
            return (uint8_t)(group - 1u);
        }
    }
    return 0u;
}

static uint8_t meter_for(uint16_t buttons, uint8_t selected)
{
    uint16_t five_four = (uint16_t)1u << (uint8_t)KRYPTON_GROUP_3_5_4;
    uint16_t ballad = (uint16_t)1u << (uint8_t)KRYPTON_GROUP_2_BALLAD;
    uint16_t waltz = (uint16_t)1u << (uint8_t)KRYPTON_GROUP_1_WALTZ;

    if ((selected == (uint8_t)KRYPTON_GROUP_3_5_4) ||
        ((buttons & five_four) != 0u)) {
        return (uint8_t)KR55_METER_FIVE_FOUR;
    }
    if (selected == (uint8_t)KRYPTON_GROUP_1_WALTZ) {
        return (uint8_t)KR55_METER_PATTERN;
    }
    if (selected == (uint8_t)KRYPTON_GROUP_2_BALLAD) {
        return ((buttons & waltz) != 0u) ? (uint8_t)KR55_METER_TRIPLE
                                         : (uint8_t)KR55_METER_PATTERN;
    }
    if (((buttons & ballad) != 0u) || ((buttons & waltz) != 0u)) {
        return (uint8_t)KR55_METER_TRIPLE;
    }
    return (uint8_t)KR55_METER_PATTERN;
}

/* Resolve the panel semantics of a group-button combination in one place, so
 * the immediate and deferred call sites cannot drift apart: which group wins
 * the diode priority, which meter the held beat buttons force, and whether
 * Swing was held with a group to its right. */
static void resolve_selection(uint16_t buttons, uint8_t *group, uint8_t *meter,
                              uint8_t *swing_auto)
{
    uint8_t selected = priority_group(buttons);

    *group = selected;
    *meter = meter_for(buttons, selected);
    *swing_auto =
        ((buttons & ((uint16_t)1u << (uint8_t)KRYPTON_GROUP_10_SWING)) != 0u) &&
                (selected > (uint8_t)KRYPTON_GROUP_10_SWING)
            ? 1u
            : 0u;
}

/* Apply a group-button selection. `restart` is zero for a plain selection:
 * while the sequencer is running the playhead stays where it is, so a rhythm
 * change does not reset the position; when stopped the new pattern starts at
 * its first step. A non-zero `restart` is used when a deferred selection is
 * applied at the cycle wrap, which starts the new pattern at step zero but
 * keeps the transport's first-step flag intact because the wrap is already
 * running the clock. */
static void apply_selection(struct kr55_context_s *ctx, uint16_t buttons,
                            uint8_t variation, uint8_t restart)
{
    struct kr55_sequencer *seq = &ctx->sequencer;
    uint8_t selected;
    uint8_t meter;
    uint8_t swing_auto;
    uint8_t was_running;
    uint8_t step;
    uint32_t step_pos;
    uint8_t started;

    if ((variation >= (uint8_t)KRYPTON_VARIATION_COUNT) || (buttons == 0u)) {
        return;
    }

    was_running = seq->running;
    step = seq->step;
    step_pos = seq->step_pos;
    started = seq->started;

    resolve_selection(buttons, &selected, &meter, &swing_auto);
    seq->group = selected;
    seq->variation = variation;
    seq->meter = meter;
    seq->pattern = kr55_pattern_lookup(selected, variation);
    seq->steps = main_steps_for(seq, seq->pattern);
    seq->intro = kr55_pattern_intro(selected);
    seq->fill = kr55_pattern_fill(selected);

    /* The 5/4 intro and fill-in are the same curve, so the left lamp can stay
     * on and either press plays that single curve. */
    if ((seq->meter == (uint8_t)KR55_METER_FIVE_FOUR) && (seq->intro != 0)) {
        seq->fill = seq->intro;
    }

    /* Holding the Swing button with a group to its right selects the right
     * group but also applies the swing amount, as the manual describes. The
     * right group always has a higher number than Swing (group 10). */
    seq->swing_auto = swing_auto;

    set_main_active(seq, 0u);
    seq->fill_pending = 0u;
    seq->short_pending = 0u;
    seq->pending_valid = 0u;

    if ((was_running != 0u) && (restart == 0u)) {
        /* The hardware swaps the ROM address lines under a running step
         * counter: the new rhythm takes over at the current position. A
         * shorter pattern wraps the counter into the new length. */
        if (seq->steps != 0u) {
            seq->step = (uint8_t)(step % seq->steps);
        } else {
            seq->step = 0u;
        }
        seq->active = seq->pattern;
        seq->active_steps = seq->steps;
        seq->step_pos = step_pos;
        seq->started = started;
    } else {
        /* A stopped selection, or a deferred selection landing on the cycle
         * wrap, starts at the first step. The wrap keeps the started flag
         * because the clock is already advancing into that step. */
        seq->step = 0u;
        seq->step_pos = 0u;
        seq->started = (was_running != 0u) ? started : 0u;
    }

    update_step_period(ctx);
    update_lamps(seq);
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
    seq->swing_mode = (uint8_t)KRYPTON_SWING_ONLY;
    apply_selection(ctx,
                    (uint16_t)1u << (uint8_t)KRYPTON_GROUP_1_WALTZ,
                    (uint8_t)KRYPTON_VARIATION_A, 0u);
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
 * two-bar 3/4 or 6/8 pattern 24, and a one-bar 5/4 pattern 20. */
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

    /* In 5/4 the intro and fill-in are the same curve, so the hardware keeps
     * the left lamp on instead of switching to the right one. */
    if (seq->meter == (uint8_t)KR55_METER_FIVE_FOUR) {
        seq->lamps = KR55_LAMP_LEFT_INTRO;
        return;
    }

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

void kr55_pattern_select_buttons(struct kr55_context_s *ctx, uint16_t buttons,
                                 uint8_t variation)
{
    if (ctx == 0) {
        return;
    }
    apply_selection(ctx, buttons, variation, 0u);
}

void kr55_pattern_select_buttons_deferred(struct kr55_context_s *ctx,
                                          uint16_t buttons, uint8_t variation)
{
    struct kr55_sequencer *seq;
    uint8_t selected;
    uint8_t meter;
    uint8_t swing_auto;

    if (ctx == 0) {
        return;
    }
    if ((variation >= (uint8_t)KRYPTON_VARIATION_COUNT) || (buttons == 0u)) {
        return;
    }

    seq = &ctx->sequencer;

    /* There is no current cycle to finish when the sequencer is stopped, so
     * the selection takes effect at once and starts from the first step. */
    if (seq->running == 0u) {
        seq->pending_valid = 0u;
        apply_selection(ctx, buttons, variation, 0u);
        return;
    }

    resolve_selection(buttons, &selected, &meter, &swing_auto);

    seq->pending_buttons = buttons;
    seq->pending_variation = variation;
    seq->pending_valid =
        ((selected != seq->group) || (variation != seq->variation) ||
         (meter != seq->meter) || (swing_auto != seq->swing_auto))
            ? 1u
            : 0u;
}

void kr55_pattern_select(struct kr55_context_s *ctx, uint8_t group,
                         uint8_t variation)
{
    if (ctx == 0) {
        return;
    }
    if (group >= (uint8_t)KRYPTON_RHYTHM_GROUP_COUNT) {
        return;
    }
    apply_selection(ctx, (uint16_t)1u << group, variation, 0u);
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

    /* A queued deferred selection owns the next cycle: retarget its bank
     * instead of applying the change now, so the variation switches together
     * with the pending selection at the wrap. If the retargeted selection
     * becomes identical to the one already running, the pending change is
     * dropped just as it is when the deferred call itself matches. Pending
     * only exists while the clock runs; the running check makes that
     * invariant local, so a stopped call falls through to the immediate
     * change below, which clears any stale pending state with it. */
    if ((seq->pending_valid != 0u) && (seq->running != 0u)) {
        uint8_t group;
        uint8_t meter;
        uint8_t swing_auto;

        resolve_selection(seq->pending_buttons, &group, &meter, &swing_auto);
        if (kr55_pattern_lookup(group, variation) == 0) {
            return;
        }
        seq->pending_variation = variation;
        seq->pending_valid =
            ((group != seq->group) || (variation != seq->variation) ||
             (meter != seq->meter) || (swing_auto != seq->swing_auto))
                ? 1u
                : 0u;
        return;
    }

    pattern = kr55_pattern_lookup(seq->group, variation);
    if (pattern == 0) {
        return;
    }

    /* The bank address lines change in place: no playhead reset. If the new
     * pattern is shorter, wrap the current step into it. Like any immediate
     * change, it cancels a pending selection. */
    seq->pending_valid = 0u;
    seq->variation = variation;
    seq->pattern = pattern;
    seq->steps = main_steps_for(seq, pattern);
    if (seq->mode == (uint8_t)KR55_MODE_MAIN) {
        seq->active = pattern;
        seq->active_steps = seq->steps;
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
    seq->pending_valid = 0u;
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
    seq->pending_valid = 0u;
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

    mask = kr55_pattern_step_voices(
        seq->group, kr55_pattern_rom(seq->active)[seq->step]);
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
        /* A deferred selection finishes the current cycle on the old pattern
         * and takes over at the wrap, starting the new pattern at step zero.
         * This is the same point the hardware changes the ROM address lines
         * and is the deferred form of the immediate selection. */
        if ((seq->pending_valid != 0u) && (next >= seq->steps)) {
            apply_selection(ctx, seq->pending_buttons, seq->pending_variation,
                            1u);
            return;
        }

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

        /* A full fill-in replaces the next whole measure and is the closing
         * bar of the phrase: the basic rhythm always restarts at its first
         * step afterwards. That is why a fill requested in the second measure
         * starts at the next cycle's first measure and still returns to step
         * zero instead of resuming on the second measure. The short intro
         * tail is different: it fills the rest of the current measure and
         * returns on the following bar line. */
        if ((seq->fill_pending != 0u) &&
            ((next % measure_steps(seq)) == 0u)) {
            seq->fill_pending = 0u;
            seq->mode = (uint8_t)KR55_MODE_FILL;
            seq->active = seq->fill;
            seq->active_steps = seq->fill->steps;
            seq->step = 0u;
            seq->return_step = 0u;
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
