# Arrangement and mixer refinement

Changes after the verified shell correction (3723f21):
- Existing hardware mixer strip controls now expose the actual first two plugin slots, including bypass state. No invented effects.
- Main master output remains pinned at the right of the mixer even when the channel bank scrolls; actual peak and first three rack slots are displayed when height permits.
- Drag the horizontal divider between Arrangement and Mixer; drag a track header's bottom edge to resize that lane between 30 and 180 pixels. Global Height resets the individual overrides. Heights are view-only and reset on session replacement.
- The existing broadcast console and audio DSP are untouched.

Acceptance: verify plugin names/bypass, empty slots, scrolling through 32+ channels with master pinned, master mute/fader and FX, track-header resizing/scrolling, divider at different window sizes, and low graphics mode. This is a native functional refinement, not yet exact Figma visual parity. Timeline tracks still do not have their own complete mixer strip architecture; spectrum analyzer, exact library/device panel, independent broadcast track inventory and channel racks, hardware and resource measurements remain pending.
