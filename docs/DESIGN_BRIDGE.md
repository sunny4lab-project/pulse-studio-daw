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

## Deviations from the Figma frame (intentional, not faked)

| Figma | Native | Why |
|---|---|---|
| Master strip pan knob (4:1005) | no master pan | the engine has no master pan; the contract forbids drawing a control that does nothing |
| Master shows M only | M and `...` (More: expanded master view) | the expanded master view must stay reachable |
| Window minimize / maximize / close (8:1070) | operating system title bar | native window controls stay OS-native |
| Header has no loop or return-to-start | hidden in the bridged header | both stay in the tempo menu (no functionality removed) |
| Header has no engine status dot | dot 22 px left of Sections | engine state must stay visible |
| Sections menu has 9 rows | 9 rows plus "View options..." | the row opens the existing view options |
| Fader caps at the sample positions of the frame | caps follow the engine's dB law | the frame's caps are illustrative and not consistent with one law (Bass -4.0 dB 619 px, Snare -5.2 dB 642 px, Kick -6.0 dB 655 px); the engine scale is unchanged |
| Meter levels in the frame | live meter values (capture: sample levels) | content, not chrome |
| Selected strip outline (Inspector frame, sampled #c8a7fa) | accent token, slightly brighter | the outline follows the theme; Figma's colour is close to the Graphite accent #af8ce6 |
| Readout box 37 px | label box trimmed 6 px top and bottom where the fader slider reaches into it | components may not overlap (UI correction test); the centred text stays in place |
| Broadcast mixer strip (same strip as Main in the contract) | earlier approved strip (DB-01) | only the Main Mixer is converted until the owner accepts it; `testUnifiedMixer` compares the two strips with the bridge off |
| Per-side stroke weights (26 nodes) | not drawn | listed in `design/figma/generated/unsupported.md` |
| Inspector controls | chrome only (panel, swatch, dividers, EQ graph, gain ticks, frequency labels) | the Inspector controls keep their approved drawing in this checkpoint |

## Unsupported Figma properties

`design/figma/generated/unsupported.md` is generated from the snapshot. In this snapshot: per-side stroke weights (26
nodes). Also, by design: blur radii are used as JUCE shadow radii (approximation of Figma's Gaussian blur), inner shadows
are drawn as an outside shadow clipped to the shape, Midnight and Silver come from variables only (their frames were not
extracted), and the window controls are not drawn. Figma features not present in the Main Mixer (images, blend modes,
layer blur, background blur, angular / diamond gradients, variable fonts, text on path, boolean operations at run time)
are not implemented; the generator stops on an unknown path command or degenerate gradient rather than guess.

## Qualification results

See [docs/evidence/design-bridge/README.md](evidence/design-bridge/README.md) for the exact source revision, executable
hash, test logs, comparison images and performance runs.
