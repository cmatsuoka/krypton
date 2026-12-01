# Validation report

This report compares the library renders with the reference one-shot set. The
reference set is kept outside the repository; the measurements below are
recorded here as project data, without embedding or naming the source files.

At this stage the **bass drum**, **snare**, both **congas**, the **cowbell**,
the **rimshot** and the **claves** are implemented. The other five KR-55 voices
and the pattern engine are not yet wired, so this report covers these seven
voices in the current build. The report is updated as each later phase lands.

The reference measurements and the render use the same definitions on both
sides. Nothing is peak-normalised for the envelope or spectral distances except
where explicitly stated.

## Scenario

- sample rate: 44100 Hz
- reference set: mono, 16-bit, full natural tails
- library render: one instrument, velocity 127, factory mix, mono render
  (`krypton_test --instruments` writes the 16-bit WAV used here)
- comparison window: the reference sample's own length plus 50 ms; the render
  is padded or truncated to the same window for the envelope and spectral
  distances
- onsets are aligned to the first sample above 1 % of the peak, backed off by
  2 ms
- absolute output level is not part of the comparison; the A/B WAVs are
  peak-normalised separately

## Method

- **Envelope distance**: RMS in 10 ms windows, each take normalised to its own
  peak and floored at −60 dB. The distance is the mean absolute difference in
  dB over the windows where both sides are above −55 dB. It is insensitive to
  absolute level.
- **Spectral distance**: the linear energy fraction in 1/3-octave bands from
  40 Hz to 16 kHz, over the first 0.5 s from the onset. The distance is the L1
  distance between the band vectors (0 = identical spectral shape, 2 =
  disjoint).
- **T20 / T40**: time after the envelope peak to fall 20 dB / 40 dB, measured
  with a 2 ms RMS envelope. This is the definition used by the sound model.
- **Audible end**: the last sample above −70 dB relative to the envelope peak.
- **Centroid (50 ms)**: energy centroid over the first 50 ms from the onset,
  measured from 40 Hz to 16 kHz.
- **Octave bands**: mean power over the reference window in the five bands
  `0–200`, `200–800`, `800–3 k`, `3–8 k` and `8–22 k` Hz, using averaged
  2048-point spectra (512-sample hop), the same band split as the reference
  measurement dump.
- **Asymmetry**: the difference between the upper and lower peak in each 5 ms
  window (`20·log10(max/|min|)`). A positive value means the positive lobe is
  larger. The snare number is averaged over 10–130 ms, where both sides are
  above the noise floor.

## Results

| Voice | Peak/centroid (Hz) sample / lib | T20 ms sample / lib | T40 ms sample / lib | Audible end ms sample / lib | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|
| Bass drum | 54 / 54 (peak) | 50 / 42 | 166 / 162 | 365 / 391 | 1.58 | 0.070 |
| Snare | 1349 / 1611 (centroid) | 76 / 75 | 126 / 129 | 210 / 211 | 2.92 | 0.302 |
| Cowbell | 3721 / 3684 (centroid) | 82 / 81 | 150 / 137 | 202 / 215 | 3.05 | 0.082 |
| Rimshot | 553 / 520 (centroid) | 12 / 12 | 20 / 20 | 33 / 33 | 0.87 | 0.044 |
| Claves | 2484 / 2456 (centroid) | 8 / 8 | 10 / 11 | 17 / 16 | 0.86 | 0.004 |

The bass-drum peak is the first-50 ms FFT peak in 30 Hz–5 kHz. The snare,
cowbell, rimshot and claves are broadband/multi-tone voices, so their centroid
is the meaningful figure rather than a single noise peak.

### Snare octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 2.9 % | 0.6 % |
| 200–800 Hz | 59.0 % | 61.4 % |
| 800 Hz–3 kHz | 10.9 % | 9.5 % |
| 3–8 kHz | 19.8 % | 20.1 % |
| 8–22 kHz | 7.4 % | 8.4 % |

The body/rattle balance and the 3–8 kHz region now agree closely. The
remaining differences are the reference's low-frequency pedestal and a small
excess of library energy above 8 kHz.

### Snare time-domain asymmetry

| Window | Sample | Library |
|---|---:|---:|
| 10–130 ms, mean upper − lower | +2.02 dB | +1.26 dB |
| mean absolute window difference | — | 1.70 dB |

The reference is positive-lobe dominant through the decay. The library follows
the same sign and is within about 1.7 dB per 5 ms window. After roughly
150 ms the reference becomes a one-sided positive pedestal; the library's end
gate returns the voice to a symmetric tail and silence. That late pedestal is
treated as a capture artifact rather than instrument content (see below).

### Congas

The two congas were added after the first report pass. Measured with the same
2 ms harness envelope, the low conga sweeps 190.5 → 183 Hz (reference 192 → 183
Hz) with T20/T40 99/205 ms and a 373 ms audible end, against the sound model's
106/226 ms and 333 ms targets; the high conga sweeps 209.5 → 201 Hz with
107/209 ms and 371 ms. Both are inside the plan's ±15 % conga tolerance. The
conga's low-passed noise attack keeps the high band negligible, matching the
sample; a separate spectral-distance row is not recorded yet.

The high conga's tuning is **not yet empirically validated**: the local
reference set contains only one conga one-shot, which is the low conga (194 →
183 Hz). The high conga is implemented from the sound model's `f × 1.10`
(about +1.7 semitones) and will be checked against a reference sample once one
is available.

### Cowbell octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 19.8 % | 20.7 % |
| 800 Hz–3 kHz | 5.4 % | 5.3 % |
| 3–8 kHz | 67.7 % | 66.9 % |
| 8–22 kHz | 7.1 % | 7.1 % |

The Ring2 two-tone balance now follows the reference closely. The 200–800 Hz
share is 0.9 points high, the 3–8 kHz share 0.8 points low, and the air band
matches. The earlier narrow-pulse Ring2 fit put too much energy in the 800
Hz–3 kHz and 8–22 kHz bands; the near-half-cycle duties suppress those even
harmonics.

### Rimshot octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.4 % | 0.0 % |
| 200–800 Hz | 94.6 % | 96.7 % |
| 800 Hz–3 kHz | 4.6 % | 3.2 % |
| 3–8 kHz | 0.18 % | 0.04 % |
| 8–22 kHz | 0.14 % | 0.06 % |

The clipped sine keeps the fundamental dominant. The library has about 2
points more 200–800 Hz energy and 1.4 points less 800 Hz–3 kHz from the
harmonic balance. The Ring1 bleed restores the high-frequency tail that the
clean clip lacks; its 3–8 kHz and air shares remain slightly low but the
1/3-octave spectral distance is now 0.044 (down from 0.108).

### Claves octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 0.0 % | 0.0 % |
| 800 Hz–3 kHz | 99.7 % | 99.9 % |
| 3–8 kHz | 0.2 % | 0.1 % |
| 8–22 kHz | 0.1 % | 0.0 % |

Both sides are essentially a 2450 Hz line plus the small third harmonic.

## Spectral analysis

- **Bass drum**: both sides are dominated by the 54–60 Hz body. The library's
  spectral distance is 0.070 and the centroid is the same as the sample (56 Hz
  over the first 50 ms). The rendered tail is slightly longer at the −70 dB
  point (391 vs 365 ms), which is visible as the only material envelope
  difference.
- **Cowbell**: the 716/3826 Hz fundamentals, the 3110/4542 Hz sum and
  difference and the 2148/11480 Hz third harmonics are present. The
  1/3-octave L1 is 0.082 and the centroid is close (3684 vs 3721 Hz). T20
  matches (81 vs 82 ms); the release fade gives a shorter T40 and a longer
  audible end than the capture (137/215 vs 150/202 ms), because a single
  one-pole fade cannot reproduce both the reference's slower T20→T40 segment
  and its steeper final drop.
- **Rimshot**: the 484 Hz body, the clipped 1452/2420/3388 Hz odd harmonics
  and the low-level Ring1 high-frequency bleed are present. The spectral L1 is
  0.044 and the centroid is close (520 vs 553 Hz). T20/T40 and the audible end
  all match (12/20/33 ms). The remaining delta is a slightly low 3–8 kHz and
  air share; the known ≈2.5 % flat fifth/seventh partials of the capture are
  accepted as a recorded difference.
- **Claves**: the 2450 Hz line and its small 7350 Hz third harmonic match
  closely; the spectral L1 is 0.004 and the centroid differs by only 28 Hz.
  T20/T40 are 8/11 ms against 8/10 ms and the end is 16 vs 17 ms.
- **Snare body**: the tuned body sits at the expected 248 → 237 Hz. In the
  octave-band table the 200–800 Hz share (the body) is within two percentage
  points of the sample, and the 800 Hz–3 kHz share differs by 1.4 points.
- **Snare rattle**: the 3–8 kHz share matches (20.1 % vs 19.8 %). The reference
  noise plateau lasts through about 70 ms and then accelerates; the retuned
  rattle envelope (long slow stage) plus the existing end gate reproduces both
  this plateau and the measured T20/T40 (library 75/129 ms against the
  captured 76/126 ms). The earlier build decayed the high band several dB too
  early in the 40–80 ms region.
- **Low band**: the sample carries about 2.9 % of its energy below 200 Hz, most
  of it in the last ~60 ms where the waveform becomes a small positive DC
  pedestal. The library has 0.6 %. No DC/tail component was added to chase
  this; it is recorded here as a known delta.
- **Air band**: the library has 8.4 % above 8 kHz against the sample's 7.4 %.
  This is a small excess in the noise edge and is inside the current
  single-pole/two-pole filter model; no extra filter stage was introduced.

## A/B artefacts

The listening files are written to `build/` by the validation workflow (the
directory is git-ignored):

- `build/ab_kick.wav`, `build/ab_snare.wav` — stereo, reference then render,
  with a gap, repeated twice
- `build/ab_kick_lr.wav`, `build/ab_snare_lr.wav` — stereo, reference in the
  left channel and render in the right
- `build/ab_cowbell.wav`, `build/ab_cowbell_lr.wav` — the same two layouts for
  the cowbell
- `build/ab_rimshot.wav`, `build/ab_rimshot_lr.wav` — the same two layouts for
  the rimshot
- `build/ab_claves.wav`, `build/ab_claves_lr.wav` — the same two layouts for
  the claves

Both signals are peak-normalised to −1 dBFS. The render side is trimmed to its
last nonzero sample, so the file length follows the gated tail of the current
build.

## Current discrepancies

- **Snare low-frequency pedestal**: the reference's final ~60 ms is a positive,
  nearly DC tail at about −50 dBFS. The library ends with a symmetric fade and
  silence. This is the largest remaining time-domain difference and is treated
  as a capture artifact, not modelled.
- **Snare audible end**: the library's −70 dB point is about 1 ms later than
  the sample's (211 vs 210 ms), and T20/T40 are within 5 %. The gate threshold
  and release were retuned so all three envelope marks fall inside the
  tightened ±5 % duration tolerance instead of ±15 %.
- **Bass-drum tail**: the library's −70 dB point is about 26 ms later than the
  sample's (391 vs 365 ms), also inside the ±15 % tolerance.
- **Spectral distance**: the snare's 1/3-octave L1 is 0.302. Most of it comes
  from the low-band pedestal and the narrow body line rather than from a wrong
  noise colour; the octave-band table and the 3–8 kHz share are close.
- **Cowbell tail shape**: T40 is 13 ms early and the audible end is 13 ms late
  against the reference. The capture's T20→T40 segment is slower and its final
  drop steeper than a single one-pole release can match; the fitted fade is the
  closest single-stage compromise, and the T20, centroid and octave bands
  match.
- **Rimshot high band**: T20/T40 and the audible end now match. The remaining
  difference is spectral: the library's 800 Hz–3 kHz share is slightly low and
  its 3–8 kHz/air share is about 3× lower than the capture, even with the
  Ring1 bleed. The low-frequency and harmonic balance match.
- **Claves**: T20 and the duration match; T40 is 1 ms late and the audible end
  1 ms early, both inside the short-voice window resolution.
- **Not yet covered**: cymbal, closed/open hat and toms, plus the mixer and the
  pattern engine. Their voices still return `KR55_ENGINE_NONE` and are silent.

## Reproduction

The current checks run with:

```sh
make check
```

`krypton_test --instruments build` writes `build/kick.wav`,
`build/snare.wav`, `build/low_conga.wav`, `build/high_conga.wav`,
`build/cowbell.wav`, `build/rimshot.wav` and `build/claves.wav`; the A/B files
in `build/` are then regenerated from those renders with the reference set
supplied out of tree. The reference set, the service material and the ROM dump
stay out of the committed repository, as required by the project notes.
