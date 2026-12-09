# UI responsiveness and screen/engine sync

Measured with `"Pulse Studio" --ui-latency [out.json]` (`Source/UiProbe.h`), a diagnostic that is
never started in normal use. Window size defaults to 1360×800; set `PULSE_PROBE_SIZE=1920x1040` for
another size. Base: `ai-automix` at `479ee48` plus the probe. Machine: shared 2-vCPU Linux VM,
Xvfb, software rendering. Raw data: `docs/evidence/ui-responsiveness/` (three runs at 1360×800, two
at 1920×1040).

## What it does

- Plays audio through the engine in real time (48 kHz, 256 samples, 16 inputs, 11 channels), so
  meters and analysis move as in a show; then turns on AI Mix Live on FOH and Broadcast.
- A sampler thread posts a message every 2 ms and records how late the message thread runs it.
  Mouse and keyboard events wait in the same queue, so this is how long a click can wait.
- Clicks go through the window's peer, the same path as the operating system's mouse input:
  every navigation-rail entry, then 40 mute/solo clicks and 20 fader drags on the mixer. Each is
  timed from mouse-down to the repainted window.
- After every click it checks that the screen and the engine agree (mute, solo, fader dB) and that
  the click had an effect.
- Every 250 ms it also times a full-window repaint and one console refresh tick. These measurements
  run on the message thread themselves, so the waits below include them and are pessimistic.

## Results (worst of all five runs)

| Situation | Input wait p99 | Input wait max | Full repaint | Console tick max | Click → repainted window, max |
| --- | --- | --- | --- | --- | --- |
| Mixer, audio running | 18.1 ms | 24.5 ms | 11–23 ms | 4.5 ms | — |
| Mixer, audio + AI Mix Live | 16.1 ms | 22.0 ms | 11–19 ms | 3.7 ms | — |
| Mixer: mute, solo, fader clicks (audio + AI Live) | 2.0 ms | 19.4 ms | 11–17 ms | 3.0 ms | **7.2 ms** (typ. 1.3–1.6 ms) |
| Opening any page from the rail | 6.7–21.1 ms | 10.9–33.0 ms | 6–22 ms | 0.1–3.5 ms | 11–33 ms |
| Heaviest pages: Arrangement, Broadcast Control | 21.1 ms | 33.0 ms | 11–22 ms | 3.5 ms | 33 ms |

- **Sync:** 0 screen/engine mismatches and 0 clicks without effect in every run (all 11 strips in
  view at 1920×1040; at 1360×800 the strips scrolled behind the master section were not clicked).
- **No waits over 50 ms after start-up** at either window size.
- **Start-up warm-up:** in one of five runs the first 3 seconds after the window opened had 21
  waits over 50 ms (max 93.7 ms) while the first paints filled the drawing caches; it did not recur
  in that run or in the other four.
- Clicks on the mixer are handled and drawn within one 60 Hz frame (under 16.7 ms); opening the
  heaviest pages takes up to about two frames.

## Notes and limits

- Meters and console state refresh at 15 Hz (the main console timer). Engine state changes from a
  click are immediate; meters can trail audio by up to one refresh (~67 ms) plus the audio buffer.
- Figures come from a VM with software rendering. Show-PC confirmation is part of the hardware
  checklist; the same command runs there.
- The probe does not move the real mouse pointer at the OS level, so OS input-queue and compositor
  latency (typically a few ms) are not included.
