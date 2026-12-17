# Native capture vs approved image at 1672x941

Each sheet in this folder shows the approved image (top), the native capture (middle) and the absolute difference (bottom, auto-contrast).

| Screen | Mean pixel diff (0-255) | Pixels diff >32 | Coarse 1/8 diff (0-255) | Coarse blocks >24 | Layout edge overlap (IoU) | Mean colour approved | Mean colour native |
|---|---|---|---|---|---|---|---|
| main-mixer | 22.4 | 13.3% | 19.5 | 20.4% | 26% | #242629 | #20323e |
| broadcast-mixer | 23.2 | 13.7% | 20.4 | 21.7% | 17% | #242629 | #1f303d |
| arrangement | 22.9 | 16.5% | 18.2 | 23.8% | 36% | #292d36 | #243045 |
| inspector | 20.8 | 12.4% | 18.2 | 18.6% | 19% | #24262b | #1d2e3c |
| plugin-manager | 19.1 | 8.5% | 14.4 | 13.3% | 29% | #202227 | #1c283d |
| routing | 14.4 | 6.2% | 12.2 | 9.5% | 18% | #202226 | #1b273b |
| input-output | 17.1 | 8.7% | 14.1 | 11.0% | 23% | #1f2328 | #1c293e |
| live-performance | 21.0 | 10.9% | 17.9 | 16.0% | 14% | #222529 | #1f2d40 |

How to read it: the per-pixel numbers include every difference in sample content (meter levels, waveforms, plug-in names, device state, text), so they are an upper bound on visual deviation, not a pass mark. The coarse 1/8 scale columns compare colour blocks and layout regions with text detail averaged out. The edge overlap compares the positions of panel and control outlines after an 8x reduction. The documented, intentional differences are listed in [APPROVED_UI_IMPLEMENTATION.md](../../../APPROVED_UI_IMPLEMENTATION.md).
