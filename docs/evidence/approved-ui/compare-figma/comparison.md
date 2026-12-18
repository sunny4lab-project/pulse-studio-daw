# Native capture vs approved image at 1672x941

Each `*-side-by-side.png` shows the approved image (left) and the native capture (right) at the same 1672 x 941 viewport. Each `*-approved-native-diff.png` stacks the approved image (top), the native capture (middle) and the absolute difference (bottom, auto-contrast).

| Screen | Mean pixel diff (0-255) | Pixels diff >32 | Coarse 1/8 diff (0-255) | Coarse blocks >24 | Layout edge overlap (IoU) | Mean colour approved | Mean colour native |
|---|---|---|---|---|---|---|---|
| main-mixer | 10.5 | 6.2% | 7.8 | 7.1% | 53% | #24282b | #232729 |
| broadcast-mixer | 14.0 | 8.6% | 11.2 | 12.2% | 36% | #25292b | #232629 |
| arrangement | 22.6 | 22.0% | 17.3 | 25.9% | 32% | #2f333a | #2e3037 |
| inspector | 11.6 | 7.3% | 8.8 | 10.0% | 40% | #23272a | #232629 |
| plugin-manager | 17.2 | 8.9% | 12.9 | 14.5% | 27% | #23262a | #26282d |
| routing | 9.3 | 4.5% | 7.2 | 6.7% | 21% | #22252a | #232529 |
| input-output | 12.1 | 5.9% | 9.3 | 7.9% | 26% | #202429 | #24272c |
| live-performance | 15.5 | 9.6% | 12.5 | 14.3% | 25% | #272b2f | #292c2f |

How to read it: the per-pixel numbers include every difference in sample content (meter levels, waveforms, plug-in names, device state, text), so they are an upper bound on visual deviation, not a pass mark. The coarse 1/8 scale columns compare colour blocks and layout regions with text detail averaged out. The edge overlap compares the positions of panel and control outlines after an 8x reduction. The documented, intentional differences are listed in [APPROVED_UI_IMPLEMENTATION.md](../../../APPROVED_UI_IMPLEMENTATION.md).
