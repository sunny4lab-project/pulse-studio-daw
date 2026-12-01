# Arrangement refresh — first native implementation pass

Design reference: Figma file iv9yuqKYCgO6PBKiqD4iVv, Arrangement frame 2:2 (1700 × 1000).
This pass implements the track-lane geometry, colored clip headers, real waveform thumbnails and bar/beat grid, adjustable global lane height (30/55/90/130 px or fit), and a collapsible integrated mixer. Existing routing, playback, FX and broadcast DSP are unchanged. The mixer keeps its original native controls; its arrangement width now adapts to the window.

Acceptance (operator confirmation pending):
- Open an actual audio/MIDI session; no placeholder waveforms or sample data should be shown.
- Check audio clip source offsets and playback-rate changes; scroll through 32+ tracks, including the last row.
- Verify 30/55/90/130 px and fit sizes, horizontal zoom, split, delete, snap and stem playback.
- Hide/show mixer at 864×648, 1360×800 and 1700×1000; check controls, including recording and track editor.
- Return to Broadcast Control: all existing channels, buses, input/output assignments, FX, and A/V delay must remain unchanged.
- Compare 3D-inspired and Low Graphics modes with real sessions; measure CPU, memory and missed audio deadlines.

Remaining: precise global shell redesign, individual track resize, full mixer/inspector layout and instrument browser matching, deeper MIDI editing, full independent broadcast inventory and per-channel FX. No live hardware or measured performance results are claimed.
