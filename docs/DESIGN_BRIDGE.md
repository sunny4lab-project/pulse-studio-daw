# Pulse Design Bridge: Main Mixer proof of concept

**Status: checkpoint for independent Codex verification and owner visual approval.** Branch `claude/project-thread-gvv20s`,
based on `phase4a-approved-ui` at `d2317e1` (the documented Figma pass `fa7dfb1` plus its evidence commit). Not merged into
main. Phase 4B not started. Only the Main Mixer is converted; the remaining interfaces wait for acceptance.

The bridge itself (tools, inputs, generated files, how it works, commands) is described in
[tools/design-bridge/README.md](../tools/design-bridge/README.md).

## Brief and what was done

| Phase | Result |
|---|---|
| 1 Extract | Frames 3:2 (shell), 4:60 (Main Mixer, Graphite), 9:7354 and the Inspector panel 5:3078 serialised read-only from Figma file `2P6PJve2OqNedRqRsSneHM`: nodes and ids, boxes, constraints, auto layout, fills, gradients, strokes, radii, effects, text styles, fonts, variables (Appearance: 16 tokens x Graphite / Midnight / Silver; Geometry) and the original vector paths. Version recorded as snapshot content hashes `513a23b5` and `fc50fcc5`, 2026-12-18 (the Plugin API has no version id). |
| 2 Generator | `tools/design-bridge/generate.py`, deterministic, standard library only, `--check` mode. Writes `Source/UI/Generated/FigmaTokens.h`, `FigmaStyles.h`, `FigmaIcons.h`, `FigmaLayout.h`, `FigmaComponentMap.h`, the verification manifest and the unsupported-property list. Generated visual code is kept apart from the hand-written renderer and from audio and functional code. |
| 3 Main Mixer | Global header, navigation rail, channel strips with colour bars, pan knobs, faders and meters, bus strips in the bank, compact Master, Sections menu and Inspector chrome drawn from the generated data on the existing JUCE components. Original Figma vectors for every icon. No screenshot backgrounds or bitmaps: everything is vector or cached renders of vector drawing. |
| 4 Qualification | Local Windows build, regression tests, Figma comparison with overlays and heatmaps, control bindings, performance A/B. Results below. |

## Native architecture and bindings

Nothing moved to a web view, Electron or React. No audio-engine file changed. Every control is the same `juce::Slider`,
`juce::TextButton` or `juce::Label` it was before, with the same listeners and engine fields; the bridge changes only paint
and placement:

* `ConsoleLook` (the shared LookAndFeel) draws components that carry the `pulseFigma` property with the bridge parts
  (fader, knob, strip buttons, Sections popup).
* `Strip` (MixerStrip.h), `ConsoleOutputStrip`, `MainStereoMaster`, `HeaderBar`, `NavigationRail`, `SectionsPanel` and
  `ChannelInspector` paint their chrome through `Source/UI/DesignBridge/FigmaParts.h` and take their boxes from
  `FigmaLayout.h`.
* The component map (`FigmaComponentMap.h`) lists each Figma node, the native component and the engine binding.
* `--design-bridge off` starts the app with the earlier approved drawing (A/B and fallback). When the bridge cannot fit (a
  header under 1400 px, a strip shorter than the design) the component falls back to the earlier approved layout.

## Design freeze (owner, 2026-12-18)

The owner's rule: the Main Mixer is the approved Figma frame 4:60 exactly. Nothing is added, removed, moved, resized,
recoloured or substituted without the owner's explicit approval, and Figma is not changed to suit the implementation.
The owner's answers on the differences listed at checkpoint `18df710`, all "as it is in Figma":

| Figma | Native now | Notes |
|---|---|---|
| Master pan knob with L and R (4:1009) | drawn exactly as in Figma, centred | inactive and reserved for future use: not a control, no master balance, the stereo output is unchanged |
| Master shows M only | M only | the full Master (loudness, true peak, limiter, rack, mastering, output) opens from a double-click on the Master name, or its right-click menu |
| Window minimize / maximize / close (8:1070-8:1073) | drawn in the header; the main window has no OS title bar | `findControlAtPoint` reports the three buttons, the header caption and the resize edges to Windows, so moving, Aero Snap, the maximise flyout and resizing stay native; `--design-bridge off` restores the OS title bar |
| No engine status dot | removed from the header | the engine state stays in Settings > Audio Devices and the device menus |
| Sections menu has 9 rows | 9 rows, no "View options..." | the view actions (strip width, bank, Add channel, Tracks, DCA, racks) open from a right-click on Sections; other workspaces keep their row until their screens are converted |
| Fader caps at the frame's positions | caps exactly there | the slider's position law passes through every design cap (`faderLaw`, refit by `tools/design-bridge/fader-law.py`); the value and the engine gain stay in dB. Figma draws -5.2 and -5.8 dB (Snare, Pastor) at one height, and -6.0 and -6.1 (Kick, Lead); a fader must rise with its value, so those pairs are 0.4 and 0.05 px apart. The Master (range to 0 dB) uses the same curve pinned at its own design cap |
| Loop and return-to-start not in the header | hidden in the bridged header | both stay in the tempo menu |
| Broadcast mixer strip | earlier approved strip (DB-01) | the owner approved converting it, but only after the Main Mixer is accepted: no other screen changes before that |

Content the comparison capture now copies from the frame (sample data only, nothing in the app changes): Keys and
Pastor armed, Snare and Lead soloed, each strip's lit meter segments, the channel colours of 4:120, the Master levels,
and timecode 00:00:00:00.

## Remaining measured differences

See the evidence README for the numbers. What is left is rasterisation, not layout or colour:
* Text: the glyphs now sit on Figma's positions and whole-pixel baselines and are filled as outlines, so their weight
  matches. Figma's file appears to use Inter 3 (its variable font reports only weight and slant axes); the app bundles Inter 4.0, whose
  spacing differs slightly (about 1 to 2 px over a long header label). Bundling Inter 3.19 should remove this; it needs a
  font download and the owner's approval.
* Snare / Pastor and Kick / Lead fader caps: 0.4 and 0.05 px apart, because Figma draws two different values at one height.
* Selected strip outline (Inspector frame only): accent token, slightly brighter than the sampled #c8a7fa.
* Readout label box: trimmed 6 px top and bottom where the fader slider reaches into it (components may not overlap);
  the text is drawn in the same place.
* Per-side stroke weights (26 nodes): not drawn, listed in `design/figma/generated/unsupported.md`.
* Inspector controls: chrome only in this checkpoint.

## Unsupported Figma properties

`design/figma/generated/unsupported.md` is generated from the snapshot. In this snapshot: per-side stroke weights (26
nodes). Also, by design: blur radii are used as JUCE shadow radii (approximation of Figma's Gaussian blur), inner shadows
are drawn as an outside shadow clipped to the shape, and the literal colours of the Midnight and
Silver Main Mixer frames (7:1570, 7:2610) come from `design/figma/snapshot/theme-frames.json`; other pages use the
variables and token blends. Figma features not present in the Main Mixer (images, blend modes,
layer blur, background blur, angular / diamond gradients, variable fonts, text on path, boolean operations at run time)
are not implemented; the generator stops on an unknown path command or degenerate gradient rather than guess.

## Qualification results

See [docs/evidence/design-bridge/README.md](evidence/design-bridge/README.md) for the exact source revision, executable
hash, test logs, comparison images and performance runs.
