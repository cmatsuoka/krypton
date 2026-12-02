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
- absolute output level is not part of the comparison

## Method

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

## Results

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
rows carry the full Ring1 grid (8164/8320/8685/9576/11834/14659 Hz). Their Env dB
and Spec L1 columns are the same 10 ms envelope and 1/3-octave distances defined
above. The open hat's T20 is the same-method RMS value (225 ms); the summary's
184 ms uses a waveform-peak reference. Its T40 is reported for the record but
not gated by the test, because the capture's trim sets it.

The high conga and tom-tom rows use their factory one-shots. The high conga is
essentially identical on every metric. The tom-tom's raw T20 is the capture's
broadband click rather than a body measurement; its body decay agrees with the
bass tom and its octave-band split matches the capture (see the Toms section).

### Calibrated voice tolerance

Relative differences (`|lib − ref| / ref`) for the metrics above:

| Metric | High conga ref → lib | Diff | Tom-tom ref → lib | Diff |
|---|---:|---:|---:|---:|
| Start pitch | 173.5 → 172.5 Hz | 0.6 % | 219.5 → 226.5 Hz | 3.2 % |
| Settled pitch | 166.5 → 166.5 Hz | 0.0 % | 191 → 184 Hz† | 3.7 % |
| T20 | 108 → 108 ms | 0.0 % | 44 → 131 ms* | — |
| T40 | 231 → 231 ms | 0.0 % | 351 → 299 ms | 14.8 % |
| Audible end | 281 → 281 ms | 0.0 % | 710 → 726 ms | 2.3 % |
| 50 ms centroid | 192 → 191 Hz | 0.5 % | 592 → 494 Hz | 16.6 % |
| 0–200 Hz share | 99.9 → 99.9 % | 0.0 % | 24.8 → 27.6 % | 11.3 % |
| 200–800 Hz share | 0.1 → 0.1 % | 0.0 % | 75.0 → 72.1 % | 3.9 % |
| >1 kHz share | 0.00 → 0.00 % | — | 0.454 → 0.470 % | 3.5 % |

*The tom-tom's raw T20 is the capture's click. †Settled pitch is the body
track; the harness reports 172 Hz from the weak body plus the bed. High conga
is inside 5 % on every metric. Tom-tom is inside 5 % on start and settled
pitch, end, the 200–800 Hz share and the >1 kHz share. The 0–200 Hz share is
11.3 % high and T40 is 14.8 % short (the quadratic bend and the deliberately
quiet body spread the energy lower and let the tail cross −40 dB sooner); the
50 ms centroid is 16.6 % low. The 1/3-octave distance is 0.77 and the
remaining difference is the capture's two-mode ~280–320 Hz partials and bright
click, not the pitch bend or the bed.

### Snare octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 2.9 % | 0.6 % |
| 200–800 Hz | 59.0 % | 61.4 % |
| 800 Hz–3 kHz | 10.9 % | 9.5 % |
| 3–8 kHz | 19.8 % | 20.1 % |
| 8–22 kHz | 7.4 % | 8.4 % |

The body/rattle balance and the 3–8 kHz region agree closely. The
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

Measured with the same 2 ms harness envelope, the low conga sweeps 190.5 → 183
Hz (reference 192 → 183 Hz) with T20/T40 99/205 ms and a 373 ms audible end,
against the sound model's 106/226 ms and 333 ms targets; this is inside the
plan's ±15 % conga tolerance. The conga's low-passed noise attack keeps the
high band negligible, matching the sample; a separate spectral-distance row is
not recorded.

The high conga is calibrated to a factory high-conga one-shot. The capture
is a clean single tone that sweeps 173.5 → 166.5 Hz (172 → 164 Hz by a
narrow-band peak read), and its natural tail is trimmed while still audible:
same-method T20/T40 108/231 ms and a 281 ms end. The render sweeps
172.5 → 166.5 Hz with T20/T40 107/231 ms and a 281 ms end, an envelope distance
of 1.12 dB and a 1/3-octave spectral L1 of 0.009. The octave-band split is
99.9/0.1 % against the capture's 99.9/0.1 % (0–200 / 200–800 Hz), i.e. the
voice is essentially a single low partial on both sides. The shared end gate
closes at 0.5 % (about −46 dB, after T40) with a ~4 ms effective release to
bound the render at the captured length. The capture's onset has a short
mid/high click that the low conga lacks, so the high conga's noise attack is
low-passed at 5 kHz at 24 % with a 1 ms ramp: that gives a 50 ms centroid of
191 Hz against the capture's 192 Hz (a 0.5 % difference) and an envelope
distance of 1.12 dB while leaving the marks unchanged.

The low conga is calibrated to the factory low-conga one-shot (194 → 183 Hz)
and keeps its natural envelope with no gate.

### Toms

The two toms use the same switched Bridged-T engine as the congas, without the
conga-only pink-noise attack and through the circuit's light clipping branch.
Measured with the same 2 ms harness envelope, the bass tom
sweeps 147.0 → 126.5 Hz (reference 147 → 127 Hz) with T20/T40 147/331 ms and a
466 ms audible end, against the sound model's 144/327 ms and 469 ms targets;
the bass tom is inside the plan's ±15 % tom tolerance. The light clip adds the
measured attack third harmonic, and the 99.8 % of energy below 200 Hz matches
the capture. The 10 ms envelope distance is 0.88 dB and the 1/3-octave spectral
L1 is 0.072.

The captured strike is not a clean sine onset: its first cycle runs above the
swept pitch and carries a bright 200–700 Hz transient, which the spectrogram
shows as a higher-frequency attack. The render reproduces it on the body itself
with a 240 Hz / 0.8 ms pitch overshoot, a 0.20-cycle start phase and a 0.27 ms
amplitude ramp. The 3 ms octave-band split is 0.44 / 0.51 / 0.05 against the
capture's 0.45 / 0.50 / 0.05 (0–200 / 200–400 / 400–700 Hz), and the first-cycle
peak time matches. The 50 ms centroid stays at 163 Hz against the capture's
194 Hz because the recording also contains a very-broadband trigger edge above
this band; the coherent 200–700 Hz part is what the model carries.

The tom-tom is calibrated to its own factory tom-tom capture. The capture is a
two-mode resonance: its attack reads ~219.5 Hz, its settled pitch reads between
~172 and 191 Hz
depending on the analysis window (the two modes beat), and it carries strong
~280–320 Hz partials over a strong low bed. Crucially, its ~200 Hz ridge does
not fall as a flattening exponential: it holds the attack pitch and then bends
down. The body uses a quadratic bend, `f = end + span·(1 − (t/T)²)` with
T = 105 ms, rather than the one-pole exponential sweep the other body voices
use; the track runs 226 → 210 (40 ms) → 205 (60 ms) → 183 (80 ms), which is
the downward-bending shape of the capture's ridge.

The capture has a diffuse body and content around and below 100 Hz. The
tom-tom body is therefore run at a low 3 % clip scale (so the ~200 Hz tone is
only a hint) and mixed with an 8 % sub-octave at half the swept pitch
(115 → 92 Hz). The captured red noise bed is fed from the shared bus through an
80 Hz high-pass and a 350 Hz low-pass, shaped by its own 30/450 ms (85/15 %)
envelope, and summed after the body clip; the end gate follows the louder of
body and noise.

The result matches the capture's low-frequency and overall shape: the octave
split is 27.6/72.1/0.2 % against 24.8/75.0/0.2 %, the >1 kHz share is 0.470 %
against 0.454 % (3.5 %), and the audible end is 726 ms against 710 ms
(2.3 %). The 1/3-octave L1 is 0.77 and the 10 ms envelope distance is 3.27 dB.
The remaining gaps are the capture's fast broadband trigger click (its >1 kHz
20 dB point is 20 ms, the bed's ~140 ms) and its two-mode ~280–320 Hz
partials; these keep the 50 ms centroid at 494 vs 592 Hz.
The deliberately quiet body also lets the total tail cross −40 dB at 299 ms
against the capture's 351 ms.

### Cowbell octave bands

| Band | Sample | Library |
|---|---:|---:|
| 0–200 Hz | 0.0 % | 0.0 % |
| 200–800 Hz | 19.8 % | 20.7 % |
| 800 Hz–3 kHz | 5.4 % | 5.3 % |
| 3–8 kHz | 67.7 % | 66.9 % |
| 8–22 kHz | 7.1 % | 7.1 % |

The Ring2 two-tone balance follows the reference closely. The 200–800 Hz share
is 0.9 points high, the 3–8 kHz share 0.8 points low, and the air band
matches. The near-half-cycle duties suppress the even harmonics that would
otherwise put too much energy in the 800 Hz–3 kHz and 8–22 kHz bands.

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
1/3-octave spectral distance is 0.044.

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
- **Cymbal**: the Ring1 grid (8164/8320/8685/9576/11834/14659 Hz) and the
  17485 Hz sum are intact. The 1/3-octave L1 is 0.186. Over the reference
  window the octave bands are 0.0/0.0/0.1/1.6/98.3 % against
  0.0/0.0/0.1/4.3/95.6 %, so the 3–8 kHz share is lower and the air band
  higher. T20/T40/end are 152/501/1137 ms against
  156/457/1056 ms. The attack-only 1.5 kHz body high-pass removes the sub-3 kHz
  thump without thinning the sustain, and the 2.5–6 kHz red-noise wash matches
  the capture's low-frequency noise density (200–800 Hz RMS 0.00129 vs 0.00119;
  800 Hz–2 kHz 0.00171 vs 0.00161). The audible end is about 80 ms longer
  because the noise tail outlasts the metallic VCA.
- **Closed hat**: the band-passed Ring1 keeps the grid and the high flatness
  close to the capture. Octave bands are 0.0/0.0/0.1/5.5/94.4 % against
  0.0/0.0/0.1/5.2/94.7 %. T20/T40/end are 61/85/99 ms against 62/94/106 ms;
  the end gate supplies the faster T40 and the bounded tail. The 1/3-octave
  L1 is 0.278 and the 10 ms envelope distance 1.27 dB.
- **Open hat**: the same grid through the held VCA; the Ring1 noise feed keeps
  the 120 ms plateau from reading as a sparse beating comb. Octave bands are
  0.0/0.0/0.1/5.4/94.5 % against 0.0/0.0/0.1/4.7/95.2 %. T20/T40/end are
  239/277/321 ms against 225/275/303 ms; the T20 is the same-method RMS value
  (the summary's 184 ms uses a waveform peak). The 1/3-octave L1 is 0.297 and
  the envelope distance 1.19 dB.
- **Snare body**: the tuned body sits at the expected 248 → 237 Hz. In the
  octave-band table the 200–800 Hz share (the body) is within two percentage
  points of the sample, and the 800 Hz–3 kHz share differs by 1.4 points.
- **Snare rattle**: the 3–8 kHz share matches (20.1 % vs 19.8 %). The reference
  noise plateau lasts through about 70 ms and then accelerates; the rattle
  envelope (long slow stage) plus the end gate reproduces both this plateau and
  the measured T20/T40 (library 75/129 ms against the captured 76/126 ms).
- **Low band**: the sample carries about 2.9 % of its energy below 200 Hz, most
  of it in the last ~60 ms where the waveform becomes a small positive DC
  pedestal. The library has 0.6 %. No DC/tail component models this; it is
  recorded here as a known delta.
- **Air band**: the library has 8.4 % above 8 kHz against the sample's 7.4 %.
  This is a small excess in the noise edge and is inside the
  single-pole/two-pole filter model; no extra filter stage is used.
- **High conga**: both sides are a single low partial that sweeps from about
  173 to 166 Hz, with essentially no energy above 800 Hz. The 1/3-octave L1 is
  0.009 and the 10 ms envelope distance 1.34 dB. The capture's onset carries a
  short mid/high click, so the high conga's brighter 5 kHz/24 % attack brings
  the 50 ms centroid to 191 Hz against 192 Hz (a 0.5 % difference) and the
  envelope distance to 1.12 dB, while T20/T40/end agree (107/231/281 ms).
- **Tom-tom**: the capture's energy sits almost entirely below 800 Hz
  (24.8/75.0/0.2 % in 0–200 / 200–800 / 800 Hz–3 kHz); the render is
  27.6/72.1/0.2 %. The quadratic pitch bend, the 3 % body scale, the 8 %
  sub-octave and the 80/350 Hz bed give the diffuse, downward-bending body and
  the under-100 Hz content; the >1 kHz share is 0.470 % against 0.454 %. The
  1/3-octave L1 is 0.77. The remaining 50 ms
  centroid gap (494 vs 592 Hz) is the capture's first-50 ms bright broadband
  click and two-mode ring, not a single low tone.

## Rhythm patterns

The rhythm data is compared against the chart transcription in
[rhythms.md](rhythms.md).

Each pattern is compared voice by voice and step by step. A hit is a
(voice, step) cell where the chart shows `O`. `extra` counts library
hits the chart does not show and `missing` counts chart hits the
library does not fire; `compared` is their sum plus `match`, so
`accuracy` is the share of scored cells that agree.

### Main rhythms

| Rhythm | Steps | compared | match | extra | missing | accuracy |
|---|---:|---:|---:|---:|---:|---:|
| 1. Waltz | 24 | 10 | 10 | 0 | 0 | 100.0% |
| 1. Jazz Waltz | 24 | 12 | 12 | 0 | 0 | 100.0% |
| 1. Rock Waltz | 24 | 16 | 16 | 0 | 0 | 100.0% |
| 2. Ballad 1 | 32 | 19 | 19 | 0 | 0 | 100.0% |
| 2. Ballad 2 | 32 | 19 | 19 | 0 | 0 | 100.0% |
| 2. Ballad 3 | 32 | 18 | 18 | 0 | 0 | 100.0% |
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

Across the 48 main rhythms, **1549 of 1549 compared hits match**:
no extra or missing hits, and every A/B/C variation agrees with the
chart. The 3/4 patterns use 24 steps and the 5/4 patterns 20; all
other main patterns use the full two-bar 32-step grid.

### Intro and fill-in

| Group | Rhythm family | Steps | Intro compared / match | Fill-in compared / match | Accuracy |
|---|---|---:|---:|---:|---:|
| 1 | Waltz | 16 | 12 / 12 | 13 / 13 | 100.0% |
| 2 | Ballad | 16 | 20 / 20 | 20 / 20 | 100.0% |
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

Across the 16 intros and 16 fill-ins, **629 of 629 compared hits
match**. The 5/4 group uses one 20-step figure for both, as the chart
notes, so its intro and fill-in rows are identical.

### ROM cross-check

Every library pattern was also matched byte for byte against the
mask-ROM image. A main pattern occupies one of its group's three
32-byte variation blocks in banks 3, 2 and 1; the 3/4 blocks use
addresses 8-31 and the 5/4 blocks addresses 12-31. The intro and
fill-in come from the lower and upper halves of bank 0 respectively
(the 5/4 group uses the whole 20-step bank-0 window for both). Each
pattern is stored in the library in the chart's A/B/C order, which is
the order the validation compares. All 48 main patterns, 16 intros and
16 fill-ins are found in the image with no differences, which confirms
the chart transcription as well as the library table.

`tools/validate_rhythms.py` produces the tables above and, with
`--rom <image>`, performs the ROM cross-check.

## Current discrepancies

- **Snare low-frequency pedestal**: the reference's final ~60 ms is a positive,
  nearly DC tail at about −50 dBFS. The library ends with a symmetric fade and
  silence. This is the largest remaining time-domain difference and is treated
  as a capture artifact, not modeled.
- **Snare audible end**: the library's −70 dB point is about 1 ms later than
  the sample's (211 vs 210 ms), and T20/T40 are within 5 %. The gate threshold
  and release place all three envelope marks inside the ±5 % duration
  tolerance.
- **Bass-drum tail**: the library's −70 dB point is about 26 ms later than the
  sample's (391 vs 365 ms), also inside the ±15 % tolerance.
- **Spectral distance**: the snare's 1/3-octave L1 is 0.302. Most of it comes
  from the low-band pedestal and the narrow body line rather than from a wrong
  noise color; the octave-band table and the 3–8 kHz share are close.
- **Cowbell tail shape**: T40 is 13 ms early and the audible end is 13 ms late
  against the reference. The capture's T20→T40 segment is slower and its final
  drop steeper than a single one-pole release can match; the fitted fade is the
  closest single-stage compromise, and the T20, centroid and octave bands
  match.
- **Rimshot high band**: T20/T40 and the audible end match. The remaining
  difference is spectral: the library's 800 Hz–3 kHz share is slightly low and
  its 3–8 kHz/air share is about 3× lower than the capture, even with the
  Ring1 bleed. The low-frequency and harmonic balance match.
- **Rimshot grid note**: the rimshot's Ring1 bleed draws from the
  sheet-structured bus; its faint metallic tail keeps the same character.
- **Claves**: T20 and the duration match; T40 is 1 ms late and the audible end
  1 ms early, both inside the short-voice window resolution.
- **Metallic voices — built on the service sheet**: the "Cymbal, hi-hat"
  and KLM-199 pages of the service schematic give the actual generator:
  Ring1 is three XOR pairs of *high against low* oscillators (nominal
  8529/9073/13500 Hz against 272/633/1458 Hz; the recorded unit's trimmers
  sit 1–4 % flat), summed into the base of Q15, whose junction also mixes
  the pairs against each other. The six grid frequencies are not the
  oscillators themselves; the cross-pair difference family (2257–6495 Hz)
  is the "missing middle" that the base junction's IM generates. The
  implementation computes the pair products at twice the sample rate,
  filters them through the capture chain's ~20.5 kHz antialias pair
  (which is why the sum frequencies above 21.4 kHz are absent from the
  recorded one-shots — they never alias in the analog machine), and decimates
  the cross sum into the bus. The cymbal follows the sheet's single VCA chain
  (4.8 kHz coupling, two-speed envelope) plus the VCA control feedthrough:
  |Ring1| low-passed and DC-blocked amplitude-modulates the metallic path,
  which is what produces the strong ±156/±365 Hz sidebands of the recorded
  sample. The spectral L1 is 0.10; the band fractions, the line map of the
  cross-IM family and the octave-band table match closely.
- **Metallic texture, done on the circuit**: the recorded one-shots carry
  inter-partial texture that a sparse pair product cannot produce. The
  sheet's comparator outputs are squares, so the pair cores are PolyBLEP
  pulses and each pair product is the real XOR comb (the full `n·a ± m·b`
  family). The same sheet routes the board's noise generator through VR10 into
  the 4070 network; the model feeds it to the summing node band-limited above
  ~6 kHz, so the floor sits on the metallic band and not below 5 kHz. This
  fills the ~6.5 kHz gap and the open hat's broadband floor. The cymbal keeps
  the wide body path and adds the 2.5 kHz-high-passed red-noise wash; its
  measurements are in the cymbal bullet above. The open-hat spectrum shows the
  same dense texture as the capture.
- **Remaining metallic deltas**: the cymbal's 3–8 kHz share is about 2.5
  points low and its 8–22 kHz share about 3 points high because the >10 kHz
  wash is deliberately boosted; the sub-6 kHz noise density is close to the
  capture. The 1/3-octave L1 is 0.186. The junction-capacitance weighting
  brings the 14–21 kHz sum family (`f0+f1` = 16480 Hz, `f0+f4` = 20520 Hz) to
  within about 1 dB of the capture.
- **Mixer**: `krypton_test --mixer` checks that each panel group fader
  controls only its own voices, that the master is monotonic and linear, that
  a loud multi-voice render saturates without wrapping, and that the mono mix
  is duplicated to both output channels.
- **High conga pitch is unit-specific**: the factory capture measures
  176→166 Hz, below the low conga, even though the 56 nF/68 nF capacitor
  change should raise the high conga. The model follows the capture, so its
  absolute pitch is the trimmer position of that recorded unit rather than the
  schematic's nominal ratio.
- **Tom-tom residual**: the quadratic pitch bend, weaker body, octave-band
  split, low-frequency content and red-noise bed follow the factory capture,
  and the 1/3-octave L1 is 0.77. The remaining differences are the capture's
  two-mode ~280–320 Hz partials and its fast broadband trigger click (the bed's
  own click is slower), which keep the 50 ms centroid apart; the quiet body
  also shortens T40 to 299 ms against 351 ms.
  Reproducing the click/modes would need a second resonator or a wideband
  trigger burst, which the shared tom engine does not have; this is recorded
  rather than chased.
- **Patterns**: the 48 main rhythms and the 16 intro/fill-in figures match the
  chart transcription and the mask-ROM image step for step (see the
  [Rhythm patterns](#rhythm-patterns) section). All twelve voices are wired and
  measured above.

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
the closed/open interaction. The pattern tables are checked with:

```sh
tools/validate_rhythms.py                   # chart transcription vs library
tools/validate_rhythms.py --rom <image>     # also cross-check the ROM bytes
```

The reference set, the service material and the ROM dump stay out of the
committed repository, as required by the project notes.
