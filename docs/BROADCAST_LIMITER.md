# Broadcast output limiter — corrective fix (BC-LIM-01)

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
- Broadcast latency: **276 samples** (5.75 ms at 48 kHz, 2.9 ms at 96 kHz; was 48 samples). The Audio
  Devices report shows the value. If video sync was set by ear, reduce the Broadcast A/V delay by
  about 5 ms.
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

## What this does not change

The voice still dips under loud kicks: one full-band limiter pulls the whole mix down when it acts. That
needs a broadcast bus compressor and a separate low band ahead of the limiter (not part of this fix).
The broadcast EQ is still 3 fixed bands, editable with LIVE off. Not yet heard on a real service feed.
