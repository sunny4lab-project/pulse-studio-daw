# Broadcast output: limiter fix (BC-LIM-01) and bus compressor (BC-DYN-01)

Branch `broadcast-output-quality`, based on the frozen release candidate `6478b8c`. The limiter file is
identical on `ai-automix`, so the fix applies to both lines unchanged.

## Defect

The broadcast feed's only level control is the true-peak limiter at the end of the broadcast master
(`BroadcastTruePeakLimiter.h`, −1 dBTP, 100 ms release). Three faults made the broadcast sound
undefined whenever the limiter worked:

1. **Stepped gain.** When a louder peak arrived the gain dropped to the new value in one sample. Each
   step is a click-like modulation of everything in the mix.
2. **1 ms hold.** After 48 samples the gain began to recover. On bass notes (a cycle lasts 10–25 ms) the
   gain rose and fell inside every cycle, distorting the bass and modulating every voice and
   instrument above it.
3. **Under-reading detector.** The 4x / 24-tap interpolator under-read intersample peaks of full-band
   material by up to about 0.7 dB, more than the 0.15 dB margin, so the output could exceed −1 dBTP.

The broadcast limiter's gain reduction was also not shown anywhere, so an operator could not tell that
the limiter was working hard.

## Fix

- The gain now **ramps** down over 4 ms (192 samples at 48 kHz) and the lowest required gain is
  **held for 10 ms** before the 100 ms release, so it does not move within a bass cycle.
- Peaks are detected with a **96-tap Kaiser (β 8) 4x interpolator**. The look-ahead covers the ramp,
  the detector's delay and a 36-sample margin, so the gain applied to each sample accounts for every
  peak detected from 203 samples before it to 85 samples after it. The ceiling keeps 0.25 dB in hand
  (was 0.15 dB).
- Limiter latency: **276 samples** (5.75 ms at 48 kHz, 2.9 ms at 96 kHz; was 48 samples). The Audio
  Devices report shows the value. With the compressor's look-ahead the broadcast path totals 516
  samples (10.75 ms at 48 kHz).
- CPU is unchanged at 48 kHz: the detector runs single-precision partial sums over a mirrored history.
- **Broadcast page → Broadcast analysis** has a third line, *Limiter*: `not limiting`, or the largest
  gain reduction (held about 1.5 s), with a note when it is 3 dB or more. No other layout change.

## Evidence (source revision on this branch; programs in `docs/evidence/broadcast-limiter/`)

Same inputs through the old (`6478b8c`) and new limiter, driven about 6 dB over the ceiling, 48 kHz:

| Measure | Old | New |
| --- | --- | --- |
| Bass THD, 40 Hz | 1.835 % | 0.001 % |
| Bass THD, 60 Hz | 1.197 % | 0.000 % |
| Bass THD, 100 Hz | 0.629 % | 0.000 % |
| 1 kHz voice over 60 Hz bass, sidebands (IMD) | 1.803 % | 0.011 % |
| Voice level dip under kick hits | 8.26 dB | 8.89 dB |

True peak after the limiter (ceiling −1.00 dBTP), measured independently with a 128-tap Kaiser
interpolator at 16x and 32x, 7 signals × 44.1 / 48 / 96 kHz: **old worst +0.59 dBTP (5 of 21 cases over
the ceiling), new worst −1.06 dBTP (none over)**. Full table: `compare-results.txt`.

CPU, limiter plus output true-peak meter, 256-sample blocks: 48 kHz old 0.86–1.44 % / new 0.90–1.45 % of
one core (two runs); 96 kHz old 1.61–1.66 % / new 1.84–2.03 %.

Regression tests:

- `tests/dsp.cpp`: 60 Hz THD below 0.1 % at 6 dB over the ceiling (the old limiter fails this check);
  independent 16x true peak ≤ −1.0 dBTP for full-band noise and an abrupt 19 kHz tone at 44.1, 48 and
  96 kHz; all earlier limiter checks unchanged.
- Native `testOutputMixes`: the reduction reaches the engine value the Broadcast page reads (0 while
  quiet, 16.8 dB on a hot feed).
- DSP tests pass; native 41/41 groups pass locally (Ubuntu, Xvfb).

## Broadcast bus compressor (BC-DYN-01, new feature, off by default)

A single full-band limiter pulls the whole mix down whenever a kick or bass note drives it, so the
vocals dip on every hit. The broadcast master now has a two-band compressor just before the limiter:

- **Crossover** 4th-order Linkwitz-Riley at 120 Hz; the bands sum back flat (measured within 0.01 dB,
  30 Hz – 15 kHz, when not compressing).
- **Low band** (kick, bass): 4:1, 5 ms attack, 150 ms release, 20 ms RMS detector.
- **Glue band** (everything above 120 Hz): 2:1, 30 ms attack, 250 ms release, 10 ms RMS detector.
- Soft 6 dB knee, stereo-linked, **5 ms look-ahead** so the low band acts before a kick reaches the
  limiter. The look-ahead delay is always in the broadcast path (on or off), so A/V sync never jumps
  when the compressor is toggled. Broadcast latency is now 276 + 240 = 516 samples (10.75 ms at 48 kHz).
- Controls in **Broadcast → Setup**, the row under the EQ: **Comp on/off**, **Low** threshold, **Glue**
  threshold (−40 to 0 dBFS, default −18), **Makeup** (0 to +12 dB). Usable during LIVE: switching
  crossfades over 20 ms after a 50 ms silent warm-up; threshold and makeup changes are smoothed.
- **Broadcast analysis** shows *Compressor: low −x / glue −y dB* (held about 1.5 s) under the limiter.
- Saved in the project (`broadcastCompressor*` attributes, project version unchanged). Projects without
  them load with the compressor off; RC2 ignores the attributes.

Measured (`compressor-*-results.txt`, programs alongside), 48 kHz:

| Measure | Result |
| --- | --- |
| Frequency response, not compressing | within 0.01 dB, 30 Hz – 15 kHz |
| Bass THD at about 7 dB low-band reduction (−6 dBFS note) | 30 Hz 0.139 %, 40 Hz 0.072 %, 60 Hz 0.021 %, 100 Hz 0.007 % |
| Voice dip under kicks, kick + bass + voice test, similar loudness | limiter only 9.69 dB (−10.30 dB RMS); compressor + limiter 7.02 dB (−9.65 dB RMS), 5.45 dB (−11.11 dB RMS) |
| CPU, compressor on | 0.22 – 0.29 % of one core (48 kHz), 0.46 – 0.52 % (96 kHz); off: 0.02 % |
| Toggle while playing | largest sample step 0.013 on a 200 Hz sine at 0.5 (no click) |

Tests: `testBroadcastBusDynamics` in `tests/dsp.cpp` (exact delayed pass-through when off, flat when
idle, bass THD limits, smaller voice dip at similar loudness, click-free toggle, clamped settings);
native `testBroadcastCompressor` (page controls → engine; low-band reduction reported on a hot feed;
FOH output unchanged; project save/reload; old projects and invalid values load safely). DSP tests
pass; native 42/42 groups pass locally.

## Limits

- Measured with synthetic signals; not yet heard on a real service feed. A very loud kick still costs
  the voice a few dB; the compressor reduces the dip, it does not remove it.
- The broadcast EQ is still 3 fixed bands, editable with LIVE off.
- If A/V sync was set by ear, reduce the Broadcast A/V delay by about 10 ms (latency 48 → 516 samples).
