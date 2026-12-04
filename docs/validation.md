# Validation report

This report compares the library renders with the reference one-shot set. The
reference set is kept outside the repository; the measurements below are
recorded here as project data, without embedding or naming the source files.

All twelve voices are implemented: the **bass drum**, **snare**, **cymbal**,
both **hi-hats**, both **congas**, both **toms**, the **cowbell**, the
**rimshot** and the **claves**. The pattern engine is wired for all sixteen
rhythm groups, their three variations and their intro/fill-in figures. The
report covers the twelve one-shots and the decoded patterns.

The reference measurements and the render use the same definitions on both
sides. Nothing is peak-normalized for the envelope or spectral distances except
where explicitly stated.

## Instrument sounds

### Scenario

- sample rate: 44100 Hz
- reference set: mono, 16-bit, full natural tails
- library render: one instrument, velocity 127, factory mix, mono render
  (`krypton_test --instruments` writes the 16-bit WAV used here)
- comparison window: the reference sample's own length plus 50 ms; the render
  is padded or truncated to the same window for the envelope and spectral
  distances
- onsets are aligned to the first sample above 1 % of the peak, backed off by
  2 ms
- absolute output level is not part of the comparison

### Method

- **Envelope distance**: RMS in 10 ms windows, each take normalized to its own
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

### Validation

#### Envelope and spectral summary

| Voice | Peak/centroid (Hz) sample / lib | T20 ms sample / lib | T40 ms sample / lib | Audible end ms sample / lib | Env dB | Spec L1 |
|---|---:|---:|---:|---:|---:|---:|
| Bass drum | 54 / 54 (peak) | 50 / 42 | 166 / 162 | 365 / 391 | 1.58 | 0.070 |
| Snare | 1349 / 1611 (centroid) | 76 / 75 | 126 / 129 | 210 / 211 | 2.92 | 0.302 |
| Cowbell | 3721 / 3684 (centroid) | 82 / 81 | 150 / 137 | 202 / 215 | 3.05 | 0.082 |
| Rimshot | 553 / 520 (centroid) | 12 / 12 | 20 / 20 | 33 / 33 | 0.87 | 0.044 |
| Claves | 2484 / 2456 (centroid) | 8 / 8 | 10 / 11 | 17 / 16 | 0.86 | 0.004 |
| Cymbal | — | 156 / 152 | 457 / 501 | 1056 / 1137 | 3.64 | 0.186 |
| Closed hat | — | 62 / 61 | 94 / 85 | 106 / 99 | 1.27 | 0.278 |
| Open hat | — | 225 / 239 | 275 / 277 | 303 / 321 | 1.19 | 0.297 |
| Tom (bass) | 194 / 163 (centroid) | 158 / 147 | 342 / 331 | 464 / 466 | 0.88 | 0.072 |
| High conga | 192 / 191 (centroid) | 108 / 107 | 231 / 231 | 281 / 281 | 1.12 | 0.009 |
| Tom-tom | 592 / 494 (centroid) | 44 / 117 | 351 / 299 | 710 / 726 | 3.27 | 0.768 |

The bass-drum peak is the first-50 ms FFT peak in 30 Hz–5 kHz. The snare,
cowbell, rimshot, claves and tom are broadband/multi-tone voices, so their
centroid is the meaningful figure rather than a single noise peak. The metallic
rows carry the full six-frequency metallic grid
(8164/8320/8685/9576/11834/14659 Hz). The open hat's T20 is the same-method RMS
value; a waveform-peak reference reads 184 ms. Its T40 is reported for the
record but not gated by the test, because the capture's trim sets it.

The high conga and tom-tom rows use their factory one-shots. The high conga is
essentially identical on every metric. The tom-tom's raw T20 is the capture's
broadband click rather than a body measurement; its body decay agrees with the
bass tom and its octave-band split matches the capture (see [Toms](#toms)).

The gated comparisons use a per-instrument tolerance because the short voices
are dominated by window resolution and the captures are unit-specific. The
sustained voices (bass drum, congas, both toms, cowbell, cymbal, closed hat)
are held to ±15 % of the reference on pitch, T20, T40 and audible end, except
that the tom-tom's raw T20 is reported but not gated because the capture onset
is a broadband click. The snare uses a tightened ±5 % on T20, T40 and
duration; the short voices (rimshot, claves) use absolute windows of a few
milliseconds; and the open hat gates T20 and duration only, because the
capture's trim sets T40.

#### Octave bands

**Snare**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 2.9 % | 0.6 % |
| 200–800 Hz | 59.0 % | 61.4 % |
| 800 Hz–3 kHz | 10.9 % | 9.5 % |
| 3–8 kHz | 19.8 % | 20.1 % |
| 8–22 kHz | 7.4 % | 8.4 % |

The body/rattle balance and the 3–8 kHz region agree closely. The remaining
differences are the reference's low-frequency pedestal and a small excess of
library energy above 8 kHz.

**Cowbell**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 19.8 % | 20.7 % |
| 800 Hz–3 kHz | 5.4 % | 5.3 % |
| 3–8 kHz | 67.7 % | 66.9 % |
| 8–22 kHz | 7.1 % | 7.1 % |

The 200–800 Hz share is 0.9 points high, the 3–8 kHz share 0.8 points low, and
the air band matches. The even harmonics are suppressed on both sides, keeping
energy out of the 800 Hz–3 kHz and 8–22 kHz bands.

**Rimshot**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.4 % | 0.0 % |
| 200–800 Hz | 94.6 % | 96.7 % |
| 800 Hz–3 kHz | 4.6 % | 3.2 % |
| 3–8 kHz | 0.18 % | 0.04 % |
| 8–22 kHz | 0.14 % | 0.06 % |

The spectrum keeps the fundamental dominant. The library has about 2 points
more 200–800 Hz energy and 1.4 points less 800 Hz–3 kHz from the harmonic
balance. It also carries a high-frequency tail that keeps the 3–8 kHz and air
shares only slightly low; the 1/3-octave spectral distance is 0.044.

**Claves**

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 0.0 % | 0.0 % |
| 800 Hz–3 kHz | 99.7 % | 99.9 % |
| 3–8 kHz | 0.2 % | 0.1 % |
| 8–22 kHz | 0.1 % | 0.0 % |

Both sides are essentially a 2450 Hz line plus the small third harmonic.

#### Snare time-domain asymmetry

| Window | Sample | Library |
|---|---:|---:|
| 10–130 ms, mean upper − lower | +2.02 dB | +1.26 dB |
| mean absolute window difference | — | 1.70 dB |

The reference is positive-lobe dominant through the decay. The library follows
the same sign and is within about 1.7 dB per 5 ms window. After roughly
150 ms the reference becomes a one-sided positive pedestal; the library's tail
stays symmetric and then falls silent. That late pedestal is treated as a
capture artifact rather than instrument content (see
[Instrument discrepancies](#instrument-discrepancies)).

#### Congas

The low conga sweeps 190.5 → 183 Hz (reference 192 → 183 Hz) with T20/T40
99/205 ms and a 373 ms end, inside the ±15 % tolerance and the 106/226/333 ms
targets, with negligible energy above 800 Hz.

The high conga sweeps 172.5 → 166.5 Hz (capture 173.5 → 166.5 Hz), has a
99.9/0.1 % octave split (0–200 / 200–800 Hz) on both sides, and a brighter
onset giving a 0.5 % centroid difference; it is inside 5 % on every metric.

#### Toms

The bass tom sweeps 147.0 → 128.5 Hz (reference 147 → 127 Hz), inside the
±15 % tolerance and the 144/327/469 ms targets; 99.8 % of its energy is below
200 Hz, the attack third harmonic is present, and its bright 200–700 Hz attack
splits 0.44/0.51/0.05 against 0.45/0.50/0.05.

The tom-tom is a two-mode ring whose ~200 Hz ridge bends down; the render
tracks 226 → 210 → 205 → 183 Hz. Its octave split is 27.6/72.1/0.2 % against
24.8/75.0/0.2 %, and the >1 kHz share is 0.470 % against 0.454 %; start and
settled pitch, the end, and the 200–800 Hz and >1 kHz shares agree within 5 %
(the 0–200 Hz share is 11.3 % high). The remaining gaps are the capture's
broadband click and ~280–320 Hz modes.

#### Mixer and hat interaction

`krypton_test --mixer` checks that each panel group fader controls only its own
voices, that the master is monotonic and linear, that a loud multi-voice render
saturates without wrapping, and that the mono mix is duplicated to both output
channels. `krypton_test --hats` checks the closed/open interaction.

### Analysis

- **Bass drum**: both sides are dominated by the 54–60 Hz body. The library's
  spectral distance is 0.070 and the centroid matches (56 Hz over the first
  50 ms). The rendered tail is slightly longer at the −70 dB point (391 vs
  365 ms), the only material envelope difference.
- **Snare body**: the tuned body sits at the expected 248 → 237 Hz. The
  200–800 Hz share (the body) is within two points of the sample, and the
  800 Hz–3 kHz share differs by 1.4 points.
- **Snare rattle**: the 3–8 kHz share matches (20.1 % vs 19.8 %). The reference
  noise plateau lasts through about 70 ms and then accelerates; the render
  reproduces both the plateau and the measured T20/T40 (75/129 ms against
  76/126 ms).
- **Snare low band**: the sample carries about 2.9 % of its energy below 200 Hz,
  most of it in the last ~60 ms where the waveform becomes a small positive DC
  pedestal. The library has 0.6 %; this is recorded as a known delta.
- **Snare air band**: the library has 8.4 % above 8 kHz against the sample's
  7.4 %, a small excess in the noise edge.
- **Cowbell**: the 716/3826 Hz fundamentals, the 3110/4542 Hz sum and
  difference and the 2148/11480 Hz third harmonics are present. The
  1/3-octave L1 is 0.082 and the centroid is close (3684 vs 3721 Hz). T20
  matches (81 vs 82 ms); T40 is shorter and the audible end longer than the
  capture (137/215 vs 150/202 ms), because the reference's T20→T40 segment is
  slower and its final drop steeper than the render's release shape.
- **Rimshot**: the 484 Hz body, the clipped 1452/2420/3388 Hz odd harmonics
  and the low-level high-frequency metallic tail are present. The spectral L1 is
  0.044 and the centroid is close (520 vs 553 Hz). T20/T40 and the audible end
  all match (12/20/33 ms). The remaining delta is a slightly low 3–8 kHz and
  air share; the capture's ≈2.5 % flat fifth/seventh partials are a recorded
  difference.
- **Claves**: the 2450 Hz line and its small 7350 Hz third harmonic match
  closely; the spectral L1 is 0.004 and the centroid differs by only 28 Hz.
  T20/T40 are 8/11 ms against 8/10 ms and the end is 16 vs 17 ms.
- **Cymbal**: the six-frequency metallic grid (8164/8320/8685/9576/11834/14659 Hz)
  and the 17485 Hz sum are intact. The 1/3-octave L1 is 0.186. Over the reference
  window the octave bands are 0.0/0.0/0.1/1.6/98.3 % against
  0.0/0.0/0.1/4.3/95.6 %, so the 3–8 kHz share is lower and the air band
  higher. T20/T40/end are 152/501/1137 ms against 156/457/1056 ms. The
  2.5–6 kHz noise density matches the capture
  (200–800 Hz RMS 0.00129 vs 0.00119; 800 Hz–2 kHz 0.00171 vs 0.00161); the
  audible end is about 80 ms longer.
- **Closed hat**: the grid and the high flatness match the capture closely.
  Octave bands are 0.0/0.0/0.1/5.5/94.4 % against 0.0/0.0/0.1/5.2/94.7 %.
  T20/T40/end are 61/85/99 ms against 62/94/106 ms. The 1/3-octave L1 is 0.278
  and the 10 ms envelope distance 1.27 dB.
- **Open hat**: the sustained plateau and dense texture match the capture.
  Octave bands are 0.0/0.0/0.1/5.4/94.5 % against 0.0/0.0/0.1/4.7/95.2 %.
  T20/T40/end are 239/277/321 ms against 225/275/303 ms; the T20 is the
  same-method RMS value (a waveform-peak reference reads 184 ms). The
  1/3-octave L1 is 0.297 and the envelope distance 1.19 dB. The 900 Hz
  high-pass holds the 300–500 Hz and 500–800 Hz bands within about 1 dB of
  the capture; without it the Ring1 difference products leave several dB of
  sub-800 Hz haze through the long plateau.
- **High conga**: both sides are a single low partial that sweeps from about
  173 to 166 Hz, with essentially no energy above 800 Hz. The 1/3-octave L1 is
  0.009 and the 10 ms envelope distance 1.12 dB. The capture has a short
  mid/high onset click; the render's brighter attack brings the 50 ms centroid
  to 191 Hz against 192 Hz (0.5 %) while T20/T40/end agree (107/231/281 ms).
- **Tom-tom**: the capture's energy sits almost entirely below 800 Hz
  (24.8/75.0/0.2 % in 0–200 / 200–800 / 800 Hz–3 kHz); the render is
  27.6/72.1/0.2 %. The >1 kHz share is 0.470 % against 0.454 %, and the
  1/3-octave L1 is 0.77. The remaining 50 ms centroid gap (494 vs 592 Hz) is
  the capture's bright broadband click and two-mode ring, not a single low
  tone.

### Circuit fidelity

The engines are calibrated against the reference one-shots rather than built
component-for-component. Where the service sheet gives the generator, the model
follows it; where a literal analog stage would be costly or would match the
capture less well, a behavioural equivalent was chosen. The full production is
described in `docs/instruments.md`; the table records the fidelity decision for
each voice.

| Voice | Follows the circuit | Different strategy | Reasoning |
|---|---|---|---|
| Bass drum | Asymmetric off-centre-bias clipping (second harmonic and DC offset) | Bridged-T resonance replaced by a swept sine with fitted pitch and decay | The one-shot fixes pitch and decay; the resonant network itself is not simulated |
| Snare | Pitched body, output even-harmonic shaper, 11 kHz roll-off | Rattle is independently enveloped instead of gated by the body's Bridged-T output, so it lacks the body-pitch gating | Simplifies the voice; the measured spectrum and envelope still match |
| Congas | Swept body and the conga-only low-passed noise attack/trigger bleed | Switched Bridged-T replaced by a swept sine; noise is the shared red model low-passed | Fits both factory captures; a resonator alternative exists but is unused |
| Toms | Light diode clipping (third harmonic), bass tom's upper mode, tom-tom's red-noise bed | Bridged-T replaced by a swept sine; tom-tom's ~280–320 Hz modes and fast click are not modeled, and its bend is fitted | A single sine-plus-clip cannot produce the extra modes or click; recorded rather than chased |
| Cowbell | Ring2 two-pulse dry/XOR mix and high-pass from the sheet | An end-gate fade replaces the natural tail | The exponential sum cannot reproduce the capture's accelerating T40-to-end drop |
| Cymbal | Ring1 source, two-speed VCA and VCA control feedthrough (beat sidebands) | Bridged-T body replaced by HP/LP/air-shelf filters; linear VCA; additive red-noise wash not in the circuit | A circuit-derived nonlinear VCA improves the late body, but a literal schematic read matches the capture less well; the wash fits the recorded noise floor |
| Hi-hats | Ring1 through the ~10 kHz Bridged-T band-pass, flip-flop hold, closed-hit cut | End gate accelerates the far-too-long decay | Bounds T40 and duration to the capture |
| Rimshot | Fixed body and output clipping diodes (odd harmonics) | Low-level Ring1 bleed added; the circuit has no Ring1 path | Empirical fit to the sample's high-frequency tail |
| Claves | Fixed pitch and small third harmonic from clipping | Two chained Bridged-T stages and the diode noise corer replaced by one clipped sine plus a gate | Behavioural equivalent for a very short voice |
| Noise source | — | Reverse-biased transistor junction replaced by xorshift plus two-pole red shaping | Matches the Sallen-Key noise slope; a digital PRNG is cheaper and deterministic |
| Ring1 / Ring2 | Three XOR comparator pairs, base-junction intermodulation, VR10 noise injection, two-pulse Ring2 mix | — | The metallic sources are the most literal part of the model |
| Envelopes / VCAs | Two-stage decay shape | Two-stage exponential plus an end gate; the analog envelope and VCAs are not simulated | The gate bounds tails the analog circuit does not accelerate |

Overall the metallic buses are the most faithful: their oscillator pairs,
XOR comb, junction intermodulation and Ring2 mix come from the KLM-199 sheet.
The pitched voices are the most approximated: they share a swept-sine body
where the hardware uses Bridged-T resonators, with pitch and decay fitted to
the captures. The end gate is a model invention that appears in no circuit; it
bounds tails the reference was trimmed to. The cymbal is the one voice where a
more faithful circuit model was investigated but not adopted, because a literal
schematic simulation matched the reference worse than the calibrated model.

### Instrument discrepancies

- **Snare low-frequency pedestal**: the reference's final ~60 ms is a positive,
  nearly DC tail at about −50 dBFS. The library ends with a symmetric fade and
  silence. This is the largest remaining time-domain difference and is treated
  as a capture artifact, not modeled.
- **Snare audible end**: the library's −70 dB point is about 1 ms later than
  the sample's (211 vs 210 ms), and T20/T40 are within 5 %; all three envelope
  marks are inside the ±5 % duration tolerance.
- **Snare spectral distance**: the snare's 1/3-octave L1 is 0.302. Most of it
  comes from the low-band pedestal and the narrow body line rather than from a
  wrong noise color; the octave-band table and the 3–8 kHz share are close.
- **Bass-drum tail**: the library's −70 dB point is about 26 ms later than the
  sample's (391 vs 365 ms), also inside the ±15 % tolerance.
- **Cowbell tail shape**: T40 is 13 ms early and the audible end is 13 ms late
  against the reference. The capture's T20→T40 segment is slower and its final
  drop steeper than the render's release shape; the T20, centroid and octave
  bands match.
- **Rimshot high band**: T20/T40 and the audible end match. The remaining
  difference is spectral: the library's 800 Hz–3 kHz share is slightly low and
  its 3–8 kHz/air share is about 3× lower than the capture, despite the faint
  metallic tail. The low-frequency and harmonic balance match.
- **Claves**: T20 and the duration match; T40 is 1 ms late and the audible end
  1 ms early, both inside the short-voice window resolution.
- **Remaining metallic deltas**: the cymbal's 3–8 kHz share is about 2.5
  points low and its 8–22 kHz share about 3 points high; the sub-6 kHz noise
  density is close to the capture. The 1/3-octave L1 is 0.186.
- **High conga pitch is unit-specific**: the factory capture measures
  176→166 Hz, below the low conga, so the library's absolute pitch follows that
  recorded unit rather than the nominal ratio.
- **Tom-tom residual**: the octave-band split, low-frequency content and
  red-noise bed follow the factory capture, and the 1/3-octave L1 is 0.77. The
  remaining differences are the capture's two-mode ~280–320 Hz partials and its
  fast broadband trigger click (the bed's own click is slower), which keep the
  50 ms centroid apart; the quiet body also shortens T40 to 299 ms against
  351 ms. This is recorded rather than chased.

## Rhythm patterns

The rhythm data is compared against the chart transcription in
[rhythms.md](rhythms.md).

### Validation

Each pattern is compared voice by voice and step by step. A hit is a
(voice, step) cell where the chart shows `O`. `extra` counts library
hits the chart does not show and `missing` counts chart hits the
library does not fire; `compared` is their sum plus `match`, so
`accuracy` is the share of scored cells that agree.

#### Main rhythms

| Rhythm | Steps | compared | match | extra | missing | accuracy |
|---|---:|---:|---:|---:|---:|---:|
| 1. Waltz | 24 | 12 | 12 | 0 | 0 | 100.0% |
| 1. Jazz Waltz | 24 | 15 | 15 | 0 | 0 | 100.0% |
| 1. Rock Waltz | 24 | 20 | 20 | 0 | 0 | 100.0% |
| 2. Ballad 1 | 24 | 18 | 18 | 0 | 0 | 100.0% |
| 2. Ballad 2 | 24 | 19 | 19 | 0 | 0 | 100.0% |
| 2. Ballad 3 | 24 | 19 | 19 | 0 | 0 | 100.0% |
| 3. 5/4 Beat 1 | 20 | 11 | 11 | 0 | 0 | 100.0% |
| 3. 5/4 Beat 2 | 20 | 31 | 31 | 0 | 0 | 100.0% |
| 3. 5/4 Beat 3 | 20 | 23 | 23 | 0 | 0 | 100.0% |
| 4. Mambo | 32 | 43 | 43 | 0 | 0 | 100.0% |
| 4. Rumba | 32 | 40 | 40 | 0 | 0 | 100.0% |
| 4. Beguine | 32 | 41 | 41 | 0 | 0 | 100.0% |
| 5. Pops 1 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 5. Pops 2 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 5. Pops 3 | 32 | 37 | 37 | 0 | 0 | 100.0% |
| 6. Rock 4 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 6. Rock 5 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 6. Rock 6 | 32 | 34 | 34 | 0 | 0 | 100.0% |
| 7. Rock 10 | 32 | 22 | 22 | 0 | 0 | 100.0% |
| 7. Rock 11 | 32 | 35 | 35 | 0 | 0 | 100.0% |
| 7. Rock 12 | 32 | 37 | 37 | 0 | 0 | 100.0% |
| 8. Disco 4 | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 8. Disco 5 | 32 | 43 | 43 | 0 | 0 | 100.0% |
| 8. Disco 6 | 32 | 56 | 56 | 0 | 0 | 100.0% |
| 9. Fox Trot 1 | 32 | 18 | 18 | 0 | 0 | 100.0% |
| 9. Shuffle 2 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 9. March 3 | 32 | 32 | 32 | 0 | 0 | 100.0% |
| 10. Swing 1 | 32 | 20 | 20 | 0 | 0 | 100.0% |
| 10. Swing 2 | 32 | 26 | 26 | 0 | 0 | 100.0% |
| 10. Swing 3 | 32 | 24 | 24 | 0 | 0 | 100.0% |
| 11. Bossanova 1 | 32 | 29 | 29 | 0 | 0 | 100.0% |
| 11. Bossanova 2 | 32 | 33 | 33 | 0 | 0 | 100.0% |
| 11. Bossanova 3 | 32 | 50 | 50 | 0 | 0 | 100.0% |
| 12. Cha-Cha | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 12. Samba | 32 | 47 | 47 | 0 | 0 | 100.0% |
| 12. Afro | 32 | 50 | 50 | 0 | 0 | 100.0% |
| 13. Enka | 32 | 26 | 26 | 0 | 0 | 100.0% |
| 13. Tango | 32 | 22 | 22 | 0 | 0 | 100.0% |
| 13. Habanera | 32 | 20 | 20 | 0 | 0 | 100.0% |
| 14. Rock 1 | 32 | 28 | 28 | 0 | 0 | 100.0% |
| 14. Rock 2 | 32 | 32 | 32 | 0 | 0 | 100.0% |
| 14. Rock 3 | 32 | 38 | 38 | 0 | 0 | 100.0% |
| 15. Rock 7 | 32 | 48 | 48 | 0 | 0 | 100.0% |
| 15. Rock 8 | 32 | 33 | 33 | 0 | 0 | 100.0% |
| 15. Rock 9 | 32 | 72 | 72 | 0 | 0 | 100.0% |
| 16. Disco 1 | 32 | 44 | 44 | 0 | 0 | 100.0% |
| 16. Disco 2 | 32 | 44 | 44 | 0 | 0 | 100.0% |
| 16. Disco 3 | 32 | 28 | 28 | 0 | 0 | 100.0% |

#### Intro and fill-in

| Group | Rhythm family | Steps | Intro compared / match | Fill-in compared / match | Accuracy |
|---|---|---|---:|---:|---:|
| 1 | Waltz | 16 | 12 / 12 | 13 / 13 | 100.0% |
| 2 | Ballad | 12 | 20 / 20 | 20 / 20 | 100.0% |
| 3 | 5/4 Beat | 20 | 32 / 32 | 32 / 32 | 100.0% |
| 4 | Mambo/Rumba/Beguine | 16 | 33 / 33 | 19 / 19 | 100.0% |
| 5 | Pops group | 16 | 14 / 14 | 16 / 16 | 100.0% |
| 6 | Rock 4/5/6 | 16 | 21 / 21 | 32 / 32 | 100.0% |
| 7 | Rock 10/11/12 | 16 | 11 / 11 | 26 / 26 | 100.0% |
| 8 | Disco 4/5/6 | 16 | 10 / 10 | 22 / 22 | 100.0% |
| 9 | Fox Trot/Shuffle/March | 16 | 11 / 11 | 12 / 12 | 100.0% |
| 10 | Swing | 16 | 6 / 6 | 19 / 19 | 100.0% |
| 11 | Bossanova | 16 | 8 / 8 | 23 / 23 | 100.0% |
| 12 | Cha-Cha/Samba/Afro | 16 | 17 / 17 | 25 / 25 | 100.0% |
| 13 | Enka/Tango/Habanera | 16 | 28 / 28 | 18 / 18 | 100.0% |
| 14 | Rock 1/2/3 | 16 | 10 / 10 | 22 / 22 | 100.0% |
| 15 | Rock 7/8/9 | 16 | 29 / 29 | 29 / 29 | 100.0% |
| 16 | Disco 1/2/3 | 16 | 13 / 13 | 26 / 26 | 100.0% |

#### ROM cross-check

Every library pattern was also matched byte for byte against the
mask-ROM image. A main pattern occupies one of its group's three
32-byte variation blocks in banks 3, 2 and 1. A 3/4 or 6/8 bar uses
12 of the 16 steps in each physical ROM bar and skips addresses
23-20 and 7-4, so those patterns are read in the order 31-24, 19-16,
15-12, 11-8, 3-0; 5/4 blocks use addresses 12-31. The intro and
fill-in come from the lower and upper halves of bank 0 respectively
(the 5/4 group uses the whole 20-step bank-0 window for both, and the
6/8 Ballad uses the same 12-step triple window as its main pattern). Each
pattern is stored in the library in the chart's A/B/C order, which is
the order the validation compares. All 48 main patterns, 16 intros and
16 fill-ins are found in the image with no differences, which confirms
the chart transcription as well as the library table.

### Analysis

Across the 48 main rhythms, **1558 of 1558 compared hits match**:
no extra or missing hits, and every A/B/C variation agrees with the
chart. The 3/4 and 6/8 patterns use 24 steps and the 5/4 patterns 20;
all other main patterns use the full two-bar 32-step grid.

Across the 16 intros and 16 fill-ins, **629 of 629 compared hits
match**. The 6/8 Ballad intros and fill-ins use the same 12-step window
as its main pattern. The 5/4 group uses one 20-step figure for both, as the
chart notes, so its intro and fill-in rows are identical.

The byte-for-byte ROM match confirms both the chart transcription and the
library table independently of the step-by-step comparison.

### Panel rules

`krypton_test --panel` drives the panel logic directly rather than through the
chart:

- the highest group number wins the multi-button priority (the upper row, then
  the rightmost button);
- Waltz/Ballad combined with another group force triple time and 5/4 forces
  five-four, with `5/4` ahead of Ballad and Waltz when several are held;
- Ballad alone keeps its stored 6/8 pattern, uses the 24-step window and the
  panel step period;
- the tempo clamps at 38 and 380 BPM;
- `SWING ONLY` leaves a non-swing group straight, `ALL RHYTHMS` swings it, and
  the Swing group always swings; holding Swing with a group to its right
  selects that group with the swing amount applied;
- 5/4 shares one intro/fill curve and keeps the left lamp on;
- selecting a pattern while running keeps the playhead; a stopped selection
  starts at the first step, and the deferred form changes at the cycle wrap;
- a later deferred selection replaces an earlier pending one, and a deferred
  selection that matches the pattern already running clears the pending change;
- a variation change while a deferred selection is pending retargets that
  selection's bank and takes effect with it at the cycle wrap; a retarget that
  makes the pending selection match the running one clears it.

### Pattern discrepancies

- **Patterns**: none. The 48 main rhythms and the 16 intro/fill-in figures
  match the chart transcription and the mask-ROM image step for step. All
  twelve voices are wired and measured in [Instrument sounds](#instrument-sounds).

## Reproduction

The checks run with:

```sh
make check
```

`krypton_test --instruments build` writes `build/kick.wav`,
`build/snare.wav`, `build/cymbal.wav`, `build/closed_hat.wav`,
`build/open_hat.wav`, `build/low_conga.wav`, `build/high_conga.wav`,
`build/bass_tom.wav`, `build/tom_tom.wav`, `build/cowbell.wav`,
`build/rimshot.wav` and `build/claves.wav`, and `krypton_test --hats` checks
the closed/open interaction. `krypton_test --panel` checks the panel
combination, beat, swing and tempo rules, and `krypton_test --rhythms` checks
that every main pattern, intro and fill-in table decodes and plays. The pattern
tables are also checked against the chart with:

```sh
tools/validate_rhythms.py                   # chart transcription vs library
tools/validate_rhythms.py --rom <image>     # also cross-check the ROM bytes
```

The reference set, the service material and the ROM dump stay out of the
committed repository, as required by the project notes.
