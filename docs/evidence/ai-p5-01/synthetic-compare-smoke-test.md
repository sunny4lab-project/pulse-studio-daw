> **SYNTHETIC SMOKE TEST ONLY.** Generated stems (band-limited noise with syllable gating as a "vocal", sine chords, sine bass, a 60 Hz kick with noise bursts, band-limited noise as a "guitar"), 20 s. This checks that `--automix-compare` runs and writes the Phase 5 columns. It is **not** a validation of the AI mixing engine and says nothing about real recordings.

# AI Mix comparison

Folder: `/tmp/syn/stems`, 5 stems, 20.0 s, profile Worship band, Balanced.

| Mix | Integrated LUFS (before matching) | LRA (LU) | Sample peak (dBFS) | Vocal over the rest (dB) | Choir spread (dB) | Accompaniment with / without voice (dB) | Balance-shape error vs reference (dB) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Manual mix | -15.2 | 0.1 | -2.3 | -12.0 | 0.0 | -12.4 / -12.5 | 4.12 |
| AI-balanced mix | -18.5 | 1.6 | -4.8 | -8.5 | 0.0 | -15.9 / -16.3 | 2.47 |
| Reference mix | -18.7 | 0.3 | -5.2 | -3.7 | 0.0 | -16.7 / -16.9 | 0.00 |

| Mix | Vocal clarity index (0-1) | Time the leading voice is masked (%) | Tonal balance error vs profile 'Contemporary worship' (dB) | Peak-to-loudness (dB) | Clipped samples |
| --- | --- | --- | --- | --- | --- |
| Manual mix | 0.195 | 90.0 | 4.7 | 12.9 | 0 |
| AI-balanced mix | 0.296 | 90.0 | 4.4 | 13.8 | 0 |
| Reference mix | 0.466 | 75.0 | 4.0 | 13.5 | 0 |

Clarity index: importance-weighted voice-to-accompaniment ratio per band (ANSI S3.5 octave weights), not a calibrated SII and not a listening result.

| Stem | Expected (role / name) | Recognised without role | Vote share |
| --- | --- | --- | --- |
| Lead vocal | Vocal | Speech | 86% |
| Guitar | Guitar | Vocal | 100% |
| Keys | Keys | Keys | 100% |
| Bass | Bass | Bass | 100% |
| Drums | Drums | Bass | 100% |

Recognition agreement: 2 of 5 stems with a known source.

AI movement: max rate 1.00 dB/s, largest cut -5.3 dB, largest raise 0.0 dB, deepest ducking 0.0 dB, 0.00 direction changes per minute, 0 raises on silent or noise-only frames. Engine 20.4 us per 15 Hz tick.

| Stem | Role | Manual dB | Reference dB | AI offset mean / min / max (dB) | Content (last) | Direction changes |
| --- | --- | --- | --- | --- | --- | --- |
| Lead vocal | lead | -4.0 | 0.0 | 0.0 / 0.0 / 0.0 | Speech | 0 |
| Guitar | keys | 0.0 | -6.0 | -4.6 / -5.3 / 0.0 | Instrument | 0 |
| Keys | keys | 2.0 | -6.0 | -4.6 / -5.3 / 0.0 | Instrument | 0 |
| Bass | bass | -2.0 | -4.0 | -2.7 / -2.9 / 0.0 | Instrument | 0 |
| Drums | drums | -3.0 | -5.0 | -2.7 / -2.9 / 0.0 | Instrument | 0 |

Files `Mix A/B/C.wav` are loudness-matched to -23 LUFS integrated and named blind; the key is in `KEY - open after listening.txt`.

**Objective measurements do not approve a mix. Listen to A/B/C on the show monitors before opening the key and fill in `LISTENING_SHEET.md`.**
