# Universal audio device and channel routing (UNI-IO-01)

Branch `universal-audio-routing`, based on `phase12-broadcast-channel-sync` (LIVE removal). Not merged.

## What already existed and was reused

DEV-02 / DEV-02b and AUD-P10-01 already gave: dynamic backend and device discovery, independent input and output
devices on separate-endpoint backends (WASAPI, Core Audio, ALSA), 0..N input and output channel counts from the driver,
per-channel enable/disable (Channels...), routes on physical channel numbers, input-only / output-only / full duplex,
mono fold on a pair with one channel, Main "No output (internal only)", device reconnect monitoring, conflict and
feedback checks. Channel inputs could already take any physical input as left and any other as right (nonconsecutive
input pairs). None of this is device- or manufacturer-specific, and no workaround of that kind was added.

## What UNI-IO-01 adds

| Requirement | Implementation |
|---|---|
| Nonconsecutive stereo outputs | Main, AUX 1-3, Broadcast destinations and Control Room outputs can use any two physical outputs, in either order (`Custom pair or mono...` in every output selector). |
| True mono outputs | Any single physical output plays (L+R)/2, independent of its neighbour (which stays free for another destination). |
| Conflict detection | Checked on physical channels for every destination, bus direct output, hardware insert and project/preset recall; messages name the destination already on the channel. |
| Feedback prevention | The signal graph links custom targets to their real outputs, so loopbacks are checked exactly. |
| Channel aliases | Right-click a channel in Channels... to name it. Names are kept per backend and device (`audio-channel-aliases.xml` next to the device settings) and shown in every input and output list (Mixer, Input patch, Broadcast, output selectors). |
| Physical / virtual / network / internal | Device type from generic transport words only (network: Dante, AES67, RAVENNA, AVB, NetJack, NDI...; virtual: loopback, virtual, cable, monitor of...), overridable per device in Channels... Shown as a `[NETWORK]` / `[VIRTUAL]` tag in the device status. Display only: routing is identical for every kind. Instruments remain internal sources. |
| No confusing disabled controls | Single-driver backends (ASIO style) show one **Device** selector and a sentence where the greyed input box used to be. |
| Project compatibility | Classic pair ids are unchanged. Custom targets are saved as `ioTarget<k>` attributes; older builds ignore them (that destination then plays internally only). Project format unchanged. |

Engine design: output selectors keep storing a pair id. Ids below `io::customBase` (2032) are the classic pairs; ids
2032..2047 are 16 custom slots holding (left, right|-1). The callback binds a custom slot to internal buffers (as Main
"No output" already did) and copies it to its physical channels at the end of the block (`finishLogicalOutputs`), so
the mixing code is untouched. Routes address physical outputs below 4064.

## Acceptance (simulated unless marked physical)

Native group `testUniversalRouting` (`--test-io` runs it with the 14 other device and routing groups):

- 1, 2, 4, 8, 16, 32, 64, 128 and 256 channels, separate-endpoint and single-driver backends: full duplex, input-only,
  output-only; signal only on the assigned outputs, every other output exact zero.
- Nonconsecutive Out 3 + 10 equals the classic Out 3/4 sample for sample; mono Out 5 equals (L+R)/2 exactly.
- Conflicts (stereo, mono, reversed, in-between), missing channels, 16-slot exhaustion and reuse, project recall on a
  smaller device (kept, silent, reported), aliases and device type, loopback feedback refusal, the device panel,
  Channels... and the picker.
- CPU (Linux VM, includes the test driver's own packing): 32 strips, 256-sample blocks: 2x2 about 87 us, 256x256 about
  570-630 us per callback (deadline 5333 us).

Not covered: real macOS and Linux backends, real network and virtual drivers, digital consoles, 2-256-channel hardware.
Physical checks on the show PC (Focusrite USB 2x2 ASIO, Realtek WASAPI, KeyLab Essential 88): pending, requested from
the Phase 12 audit thread; results go in `docs/acceptance/`.

## Known limits

- Instrument outputs are virtual inputs 257-272. With more than 256 enabled physical inputs, instruments are not
  rendered in that block, and physical inputs 257-272 cannot be patched. Moving the instrument inputs above the physical
  range needs a project migration; open item UNI-IO-02.
- Output route changes still need audio idle (routing lock rules from the LIVE removal); custom targets do not change that.
- The device type is a label. Pulse Studio cannot query whether a driver is networked; the operator can correct it.
