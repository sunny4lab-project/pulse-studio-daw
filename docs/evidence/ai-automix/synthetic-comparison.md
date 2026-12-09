# AI Mix comparison — SYNTHETIC stems (not a recording; no listening approval)

Folder: `/tmp/aimix-stems`, 10 stems, 180.0 s, profile Worship band, Balanced.

| Mix | Integrated LUFS (before matching) | LRA (LU) | Sample peak (dBFS) | Vocal over the rest (dB) | Choir spread (dB) | Accompaniment with / without voice (dB) | Balance-shape error vs reference (dB) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Manual mix | -18.2 | 0.7 | -5.5 | -12.0 | 5.0 | -16.5 / -17.1 | 4.53 |
| AI-balanced mix | -20.1 | 5.6 | -3.5 | -8.6 | 3.6 | -19.6 / -17.7 | 3.07 |
| Reference mix | -23.1 | 4.5 | -7.6 | -3.5 | 1.9 | -24.3 / -26.1 | 0.00 |

AI movement: max rate 1.00 dB/s, largest cut -5.3 dB, largest raise 5.3 dB, deepest ducking 0.0 dB, 7.00 direction changes per minute, 0 raises on silent or noise-only frames. Engine 59.9 us per 15 Hz tick.

| Stem | Role | Manual dB | Reference dB | AI offset mean / min / max (dB) | Content (last) | Direction changes |
| --- | --- | --- | --- | --- | --- | --- |
| Choir 1 | choir | -6.0 | -10.0 | -0.2 / -2.3 / 0.5 | Silent | 3 |
| Lead | lead | -6.0 | -4.0 | 0.4 / 0.0 / 1.2 | Silent | 1 |
| Spare line | general | -6.0 | -30.0 | 0.0 / 0.0 / 0.0 | Silent | 0 |
| Choir 3 | choir | -6.0 | -7.0 | 1.5 / -2.3 / 2.5 | Silent | 3 |
| Pastor | speech | -6.0 | -3.0 | 0.0 / 0.0 / 0.0 | Silent | 0 |
| Keys | keys | 0.0 | -10.0 | -3.4 / -5.3 / 0.0 | Instrument | 4 |
| Choir 2 | choir | -6.0 | -2.0 | 3.4 / -2.3 / 5.3 | Silent | 3 |
| Bass | bass | -12.0 | -8.0 | 2.0 / 0.0 / 5.3 | Instrument | 4 |
| Spare mic | general | -6.0 | -30.0 | 0.0 / -0.1 / 0.0 | Instrument | 0 |
| Drums | drums | -8.0 | -10.0 | -1.0 / -3.3 / 4.4 | Silent | 3 |

Files `Mix A/B/C.wav` are loudness-matched to -23 LUFS integrated and named blind; the key is in `KEY - open after listening.txt`.

**Objective measurements do not approve a mix. Listen to A/B/C on the show monitors before opening the key and fill in `LISTENING_SHEET.md`.**
