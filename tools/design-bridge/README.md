# Pulse Design Bridge

A deterministic Figma-to-JUCE conversion system for Pulse Studio. The bridge reads an approved Figma snapshot stored in the
repository and generates C++ headers: tokens, styles, original vectors and layout rules. A small hand-written renderer draws
the generated data on the existing native JUCE components. The application needs no Figma, no network and no web view at
run time.

```
Figma file (approved)                     repository                                    native app
 2P6PJve2OqNedRqRsSneHM  --extract-->  design/figma/snapshot/*.json  --generate.py-->  Source/UI/Generated/*.h
                          (read-only)   design/figma/bridge-map.json                    + Source/UI/DesignBridge/*.h
                                                                                        -> existing JUCE components
```

## Files

| Path | Kind | What it is |
|---|---|---|
| `tools/design-bridge/figma-extract.js` | tool | Figma Plugin API script that serialises the approved frames (run through the Figma MCP `use_figma`, read-only) |
| `tools/design-bridge/figma-extract-supplement.js` | tool | the same for supplementary nodes (Channel Inspector panel 5:3078) |
| `tools/design-bridge/assemble.py` | tool | joins the extracted parts and checks each part's FNV-1a hash against the hash Figma reported |
| `tools/design-bridge/generate.py` | tool | the generator (Python 3 standard library only) |
| `tools/design-bridge/compare.py` | tool | native capture vs Figma render: overlay, heatmap, side by side and metrics (Pillow) |
| `design/figma/snapshot/figma-snapshot.json` | input | approved snapshot: frames 3:2, 4:60, 9:7354, variables, fonts |
| `design/figma/snapshot/inspector-snapshot.json` | input | Inspector panel supplement |
| `design/figma/bridge-map.json` | input, hand-maintained | which Figma nodes map to which generated names and native components |
| `design/figma/frames/main-mixer-graphite.png` | reference | Figma's own render of frame 4:60 at 1672 x 941 |
| `Source/UI/Generated/*.h` | generated | never edit by hand |
| `design/figma/generated/verification-manifest.json` | generated | inputs, output hashes, every mapped box and colour |
| `design/figma/generated/unsupported.md` | generated | Figma properties present in the snapshot that the bridge does not draw |
| `Source/UI/DesignBridge/BridgeTypes.h` | hand-written | plain data types the generated headers use |
| `Source/UI/DesignBridge/BridgeRender.h` | hand-written | theme resolution, paints, gradients, shadows, text, icon drawing, image cache |
| `Source/UI/DesignBridge/FigmaParts.h` | hand-written | Main Mixer parts: strip, fader, knob, meters, buttons, header, rail, Sections menu |

Generated visual code (`Source/UI/Generated`) is separate from the hand-written renderer (`Source/UI/DesignBridge`), and
both are separate from audio and functional code. Components keep their engine bindings; the bridge only changes how they
are painted and where they are placed.

## Commands

Regenerate after the snapshot or the map changes:

```powershell
py -3 tools/design-bridge/generate.py
```

Check that the committed generated files match the inputs (exit code 1 when stale):

```powershell
py -3 tools/design-bridge/generate.py --check
```

Re-extract from Figma (only when the owner approves a new design version): run `figma-extract.js` through the Figma
connector's `use_figma` tool on file `2P6PJve2OqNedRqRsSneHM`, save each returned part to `design/figma/snapshot/parts/`,
then:

```powershell
py -3 tools/design-bridge/assemble.py
```

Capture the native UI and compare it with Figma at the same size and content:

```powershell
& "<build>\Pulse Studio.exe" --capture-approved C:\temp\bridge-on
& "<build>\Pulse Studio.exe" --capture-approved C:\temp\bridge-off --design-bridge off
py -3 tools/design-bridge/compare.py design/figma/frames/main-mixer-graphite.png C:\temp\compare before=C:\temp\bridge-off\appearance-graphite.png bridge=C:\temp\bridge-on\appearance-graphite.png --region header=0,0,1672,54 --region rail=0,54,63,887 --region strips=81,410,1414,484 --region master=1528,410,133,484 --region sections=1269,57,239,354
```

`appearance-graphite.png` is the Main Mixer with the Sections menu open in the Graphite palette, the same content as the
Figma frame. `--design-bridge off` starts the app with the earlier approved drawing, for A/B comparison and as a fallback.

## Version of the design

The Figma Plugin API does not expose a file version id. The approved version is recorded as the content hash of the
snapshot (`figma-snapshot.json` FNV-1a `513a23b5`, `inspector-snapshot.json` `fc50fcc5`) and the extraction date
(2026-12-18). Every generated header names these hashes in its first lines, and `generate.py` refuses a snapshot whose
hash does not match its content.

## How the generator works

* **Tokens.** The `Pulse Studio / Appearance` variable collection becomes three themes (Graphite, Midnight, Silver) of 16
  tokens. The `Pulse Studio / Geometry` collection becomes `geometry::` constants.
* **Colours.** A paint bound to a variable uses that token. A neutral literal colour is matched to a blend of two Graphite
  tokens (within 2/255 per channel), so it follows the theme. Gradient stops of machined parts (knob, fader cap, meter
  segments) keep their literal colours in every theme.
* **Gradients.** Figma's gradient transform is inverted to get the two handle points in the node's unit box.
* **Effects.** Drop and inner shadows become JUCE `DropShadow` drawing (blur radius as radius, offset, spread).
* **Typography.** Font sizes are converted with the bundled Inter metrics (`emToHeight` = (ascender + |descender|) /
  unitsPerEm = 1.21), so a 14 px Figma label is a 14 px Inter label in JUCE.
* **Vectors.** Every icon is the original Figma SVG path data converted to `juce::Path` code, with its fill or stroke
  weight, cap and join. Icons scale with the component and the display scale and are never bitmaps.
* **Layout.** Boxes are emitted relative to their parent component, and the repeated layout rules (strip pitch, rail pitch,
  meter segment pitch, fader tick positions, header anchors, menu rows) are derived from the frame and checked against
  every instance. A rule that does not hold for every instance stops the generator.
* **Determinism.** No timestamps, fixed number formatting, input order kept or sorted. `--check` proves the committed
  output.

Painting uses `pulse::chrome::cache()` for every static part (panels, fader slot, cap, knob body, meter columns), keyed by
size, display scale and theme serial, so a frame repaints from cached images and draws only what changed.
