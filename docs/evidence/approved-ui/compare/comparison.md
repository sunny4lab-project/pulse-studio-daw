# Native capture vs approved image at 1672x941

Each `*-side-by-side.png` shows the approved image (left) and the native capture (right) at the same 1672 x 941 viewport. Each `*-approved-native-diff.png` stacks the approved image (top), the native capture (middle) and the absolute difference (bottom, auto-contrast).

| Screen | Mean pixel diff (0-255) | Pixels diff >32 | Coarse 1/8 diff (0-255) | Coarse blocks >24 | Layout edge overlap (IoU) | Mean colour approved | Mean colour native |
|---|---|---|---|---|---|---|---|
| main-mixer | 10.2 | 6.6% | 7.4 | 7.0% | 48% | #242629 | #232729 |
| broadcast-mixer | 13.6 | 8.4% | 10.9 | 12.0% | 36% | #242629 | #232629 |
| arrangement | 22.1 | 17.2% | 17.0 | 24.5% | 37% | #292d36 | #2e3037 |
| inspector | 10.7 | 7.2% | 7.9 | 8.2% | 41% | #24262b | #232629 |
| plugin-manager | 18.7 | 9.3% | 13.7 | 15.0% | 27% | #202227 | #26282d |
| routing | 10.6 | 5.8% | 7.8 | 7.0% | 31% | #202226 | #232529 |
| input-output | 13.1 | 6.9% | 8.9 | 6.7% | 42% | #1f2328 | #24272c |
| live-performance | 19.5 | 11.0% | 16.2 | 15.6% | 14% | #222529 | #292c2f |

How to read it: the per-pixel numbers include every difference in sample content (meter levels, waveforms, plug-in names, device state, text), so they are an upper bound on visual deviation, not a pass mark. The coarse 1/8 scale columns compare colour blocks and layout regions with text detail averaged out. The edge overlap compares the positions of panel and control outlines after an 8x reduction. The documented, intentional differences are listed in [APPROVED_UI_IMPLEMENTATION.md](../../../APPROVED_UI_IMPLEMENTATION.md).
