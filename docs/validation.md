# Validation report

This report compares the library renders with the reference one-shot set. The
reference set is kept outside the repository; the measurements below are
recorded here as project data, without embedding or naming the source files.

At this stage **all twelve voices** are implemented: the **bass drum**,
**snare**, **cymbal**, both **hi-hats**, both **congas**, both **toms**, the
**cowbell**, the **rimshot** and the **claves**. The pattern engine is not yet
wired, so this report covers the twelve one-shots in the current build. The
report is updated as each later phase lands.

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
| Tom (bass) | 194 / 163 (centroid) | 158 / 162 | 342 / 336 | 464 / 470 | 0.92 | 0.074 |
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
50 ms centroid is 16.6 % low. The 1/3-octave distance falls to 0.77 and the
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
106/226 ms and 333 ms targets; this is inside the plan's ±15 % conga
tolerance. The conga's low-passed noise attack keeps the high band negligible,
matching the sample; a separate spectral-distance row is not recorded yet.

The high conga is now calibrated to a factory high-conga one-shot. The capture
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
low-passed at 5 kHz at 24 % with a 1 ms ramp: that moves the 50 ms centroid
from 176 to 191 Hz against the capture's 192 Hz (a 0.5 % difference) and
reduces the envelope distance from 1.34 to 1.12 dB while leaving the marks
unchanged. The previous synthetic reference had placed the gate at the
T40 point and ended the voice at ~224 ms.

The low conga remains calibrated to the factory low-conga one-shot (194 → 183
Hz) and keeps its natural envelope with no gate.

### Toms

The two toms were added with the same switched Bridged-T engine as the congas,
without the conga-only pink-noise attack and through the circuit's light
clipping branch. Measured with the same 2 ms harness envelope, the bass tom
sweeps 147.0 → 126.5 Hz (reference 147 → 127 Hz) with T20/T40 162/336 ms and a
470 ms audible end, against the sound model's 144/327 ms and 469 ms targets;
the bass tom is inside the plan's ±15 % tom tolerance. The light clip adds the
measured ~6 % attack third harmonic, and the 99.8 % of energy below 200 Hz
matches the capture. The 10 ms envelope distance is 0.92 dB and the 1/3-octave
spectral L1 is 0.074.

The bass tom's peak and centroid differ from the capture because the reference
onset carries a broadband trigger click that the smooth body attack does not
reproduce: the reference's 50 ms centroid is 194 Hz against the library's
163 Hz even though the body and harmonics match. This is treated as a capture
onset artifact, like the snare's low-frequency pedestal; no separate trigger
burst was added to chase it.

The tom-tom is now calibrated to its own factory tom-tom capture instead of a
fixed `f × 1.10` above the bass tom. The capture is a two-mode resonance: its
attack reads ~219.5 Hz, its settled pitch reads between ~172 and 191 Hz
depending on the analysis window (the two modes beat), and it carries strong
~280–320 Hz partials over a strong low bed. Crucially, its ~200 Hz ridge does
not fall as a flattening exponential: it holds the attack pitch and then bends
down. The body now uses a quadratic bend, `f = end + span·(1 − (t/T)²)` with
T = 105 ms, instead of the one-pole exponential sweep used elsewhere; the
track runs 226 → 210 (40 ms) → 205 (60 ms) → 183 (80 ms), which is the
downward-bending shape of the capture's ridge.

The earlier render also had a clean, well-defined ~200 Hz body and no low end;
the capture instead has a diffuse body and content around and below 100 Hz. The
tom-tom body is therefore run at a low 3 % clip scale (so the ~200 Hz tone is
only a hint) and mixed with an 8 % sub-octave at half the swept pitch
(115 → 92 Hz). The captured red noise bed is fed from the shared bus through an
80 Hz high-pass and a 350 Hz low-pass, shaped by its own 30/450 ms (85/15 %)
envelope, and summed after the body clip; the end gate follows the louder of
body and noise.

The result matches the capture's low-frequency and overall shape: the octave
split is 27.6/72.1/0.2 % against 24.8/75.0/0.2 %, the >1 kHz share is 0.470 %
against 0.454 % (3.5 %), and the audible end is 726 ms against 710 ms
(2.3 %). The 1/3-octave L1 falls from 1.13 to 0.77 and the 10 ms envelope
distance to 3.27 dB. The remaining gaps are the capture's fast broadband
trigger click (its >1 kHz 20 dB point is 20 ms, the bed's ~140 ms) and its
two-mode ~280–320 Hz partials; these keep the 50 ms centroid at 494 vs 592 Hz.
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
- **Cymbal**: the Ring1 grid (8164/8320/8685/9576/11834/14659 Hz) and the
  17485 Hz sum are intact. The 1/3-octave L1 is 0.186. Over the reference
  window the octave bands are 0.0/0.0/0.1/1.6/98.3 % against
  0.0/0.0/0.1/4.3/95.6 %, so the 3–8 kHz share is lower and the air band higher
  after the >10 kHz wash was raised. T20/T40/end are 152/501/1137 ms against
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
  the under-100 Hz content the clean version lacked; the >1 kHz share is now
  0.470 % against 0.454 %. The 1/3-octave L1 falls to 0.77. The remaining 50 ms
  centroid gap (494 vs 592 Hz) is the capture's first-50 ms bright broadband
  click and two-mode ring, not a single low tone.

## Current discrepancies

- **Snare low-frequency pedestal**: the reference's final ~60 ms is a positive,
  nearly DC tail at about −50 dBFS. The library ends with a symmetric fade and
  silence. This is the largest remaining time-domain difference and is treated
  as a capture artifact, not modeled.
- **Snare audible end**: the library's −70 dB point is about 1 ms later than
  the sample's (211 vs 210 ms), and T20/T40 are within 5 %. The gate threshold
  and release were retuned so all three envelope marks fall inside the
  tightened ±5 % duration tolerance instead of ±15 %.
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
- **Rimshot high band**: T20/T40 and the audible end now match. The remaining
  difference is spectral: the library's 800 Hz–3 kHz share is slightly low and
  its 3–8 kHz/air share is about 3× lower than the capture, even with the
  Ring1 bleed. The low-frequency and harmonic balance match.
- **Rimshot grid note**: the rimshot's Ring1 bleed now draws from the
  sheet-structured bus; its faint metallic tail keeps the same character.
- **Claves**: T20 and the duration match; T40 is 1 ms late and the audible end
  1 ms early, both inside the short-voice window resolution.
- **Metallic voices — rebuilt on the service sheet**: the "Cymbal, hi-hat"
  and KLM-199 pages of the service schematic revealed the actual generator:
  Ring1 is three XOR pairs of *high against low* oscillators (nominal
  8529/9073/13500 Hz against 272/633/1458 Hz; the recorded unit's trimmers
  sit 1–4 % flat), summed into the base of Q15, whose junction also mixes
  the pairs against each other. The earlier model treated the six grid
  frequencies as the oscillators themselves, which produced a spectrum that
  was all top octave — the recorded "missing middle" is the cross-pair
  difference family (2257–6495 Hz) that the base junction's IM generates.
  The implementation now computes the pair products at twice the sample
  rate, filters them through the capture chain's ~20.5 kHz antialias pair
  (which is why the sum frequencies above 21.4 kHz are absent from the
  recorded one-shots — they never alias in the analog machine), and decimates
  the cross sum into the bus. The cymbal follows the sheet's single VCA chain
  (4.8 kHz coupling, two-speed envelope) plus the VCA control feedthrough:
  |Ring1| low-passed and DC-blocked amplitude-modulates the metallic path,
  which is what produces the strong ±156/±365 Hz sidebands of the recorded
  sample. The spectral L1 now lands at 0.10 (from 0.43–0.50); the band
  fractions, the line map of the cross-IM family and the octave-band table
  match more closely.
- **Metallic texture, done on the circuit**: the earlier sine pair products
  carried only the `a ± b` and `a ± 3b` lines, so the recorded one-shots'
  inter-partial texture was missing and the render read as a sparse comb. The
  sheet's comparator outputs are squares, so the pair cores are now PolyBLEP
  pulses and each pair product is the real XOR comb (the full `n·a ± m·b`
  family). The same sheet routes the board's noise generator through VR10 into
  the 4070 network; the model feeds it to the summing node band-limited above
  ~6 kHz, so the floor sits on the metallic band and not below 5 kHz. This
  filled the ~6.5 kHz gap and the open hat's broadband floor. The cymbal keeps
  the wide body path and now adds the 2.5 kHz-high-passed red-noise wash; its
  current measurements are in the cymbal bullet below. The open-hat spectrum
  shows the same dense texture as the capture.
- **Remaining metallic deltas**: the cymbal's 3–8 kHz share is now about 2.5
  points low and its 8–22 kHz share about 3 points high because the >10 kHz
  wash was deliberately raised; the sub-6 kHz noise density is close to the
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
  schematic's nominal ratio. It is no longer calibrated to a synthetic
  reference.
- **Tom-tom residual**: the quadratic pitch bend, weaker body, octave-band
  split, low-frequency content and red-noise bed now follow the factory
  capture, and the 1/3-octave L1 is down to 0.77. The remaining differences
  are the capture's two-mode ~280–320 Hz partials and its fast broadband
  trigger click (the bed's own click is slower), which keep the 50 ms centroid
  apart; the quiet body also shortens T40 to 299 ms against 351 ms.
  Reproducing the click/modes would need a second resonator or a wideband
  trigger burst, which the shared tom engine does not have; this is recorded
  rather than chased.
- **Not yet covered**: the pattern engine. All twelve voices are wired and
  measured above.

## Reproduction

The current checks run with:

```sh
make check
```

`krypton_test --instruments build` writes `build/kick.wav`,
`build/snare.wav`, `build/cymbal.wav`, `build/closed_hat.wav`,
`build/open_hat.wav`, `build/low_conga.wav`, `build/high_conga.wav`,
`build/bass_tom.wav`, `build/tom_tom.wav`, `build/cowbell.wav`,
`build/rimshot.wav` and `build/claves.wav`, and `krypton_test --hats` checks
the closed/open interaction. The reference set, the service material and the
ROM dump stay out of the committed repository, as required by the project
notes.
