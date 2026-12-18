# Native capture vs approved image at 1672x941

Each `*-side-by-side.png` shows the approved image (left) and the native capture (right) at the same 1672 x 941 viewport. Each `*-approved-native-diff.png` stacks the approved image (top), the native capture (middle) and the absolute difference (bottom, auto-contrast).

| Screen | Mean pixel diff (0-255) | Pixels diff >32 | Coarse 1/8 diff (0-255) | Coarse blocks >24 | Layout edge overlap (IoU) | Mean colour approved | Mean colour native |
|---|---|---|---|---|---|---|---|
| main-mixer | 10.2 | 6.5% | 7.4 | 7.1% | 48% | #242629 | #232629 |
| broadcast-mixer | 13.5 | 8.3% | 10.7 | 11.7% | 37% | #242629 | #232629 |
| arrangement | 21.8 | 16.8% | 17.0 | 24.4% | 36% | #292d36 | #2d2f37 |
| inspector | 10.7 | 7.2% | 7.9 | 8.2% | 40% | #24262b | #232629 |
| plugin-manager | 19.0 | 9.5% | 13.9 | 15.1% | 28% | #202227 | #27292e |
| routing | 12.1 | 6.5% | 10.0 | 9.6% | 18% | #202226 | #24262a |
| input-output | 15.7 | 9.0% | 12.5 | 11.1% | 23% | #1f2328 | #25282d |
| live-performance | 19.5 | 11.0% | 16.3 | 15.7% | 14% | #222529 | #282c2f |

How to read it: the per-pixel numbers include every difference in sample content (meter levels, waveforms, plug-in names, device state, text), so they are an upper bound on visual deviation, not a pass mark. The coarse 1/8 scale columns compare colour blocks and layout regions with text detail averaged out. The edge overlap compares the positions of panel and control outlines after an 8x reduction. The documented, intentional differences are listed in [APPROVED_UI_IMPLEMENTATION.md](../../../APPROVED_UI_IMPLEMENTATION.md).

## Before and after the corrective pass

Same method and images. `428111c` numbers are kept in [comparison-428111c.md](comparison-428111c.md). Lower coarse difference and higher edge overlap mean closer to the image.

| Screen | Coarse 1/8 diff, `428111c` → `2d31fd1` | Layout edge overlap, `428111c` → `2d31fd1` |
|---|---|---|
| main-mixer | 19.5 → 7.4 | 26 % → 48 % |
| broadcast-mixer | 20.4 → 10.7 | 17 % → 37 % |
| inspector | 18.2 → 7.9 | 19 % → 40 % |
| arrangement | 18.2 → 17.0 | 36 % → 36 % |
| plugin-manager | 14.4 → 13.9 | 29 % → 28 % |
| routing | 12.2 → 10.0 | 18 % → 18 % |
| input-output | 14.1 → 12.5 | 23 % → 23 % |
| live-performance | 17.9 → 16.3 | 14 % → 14 % |

## Remaining differences, by screen

- **Main Mixer:** sample meter levels; the Main Master has no pan knob (no master pan in the engine), so its pan row is empty; the header carries the existing loop button and engine dot; the macOS-style window dots in the image are replaced by Windows chrome.
- **Broadcast Mixer:** the image shows 14 strips and Bus 1 / Bus 2 with pan knobs; the capture shows the sample project's 12 channels and two buses with a Sends button in the pan row (no Broadcast bus pan). The Program Master knob is the real Program input gain, with "OFFLINE" because captures open no device. Channel strips show M S L (L is the existing lock) where the image shows M S R.
- **Inspector:** source and bus read "No input" and "Other" in the sample project; the inserts are capture-only stand-ins; the "More" button stays for the existing advanced EQ controls. With more channels than fit, the bank keeps its scroll bar.
- **Arrangement:** sample clips are synthetic shapes, not the image's recorded waveforms; there is no marquee tool; the dock meters are idle.
- **Plugin Manager:** the library is the synthetic sample library (15 VST3 entries plus the built-in instruments), so names, counts and vendors differ from the image's illustrative list; rack slots hold capture-only stand-ins.
- **Routing / Input / Output:** sample device names; the Output column is read only (see the implementation record).
- **Live Performance:** sample setlist and cue names; DCA names are the existing ones; DCA strips have no pan and bus strips no record arm; Click replaces Link; the Analysis bar sits at the bottom edge.
