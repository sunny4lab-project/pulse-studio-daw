#pragma once
// UNI-IO-01 universal audio device and channel routing: simulated acceptance tests.
// Every device here is a virtual driver (DeviceChannelTests.h) pumped through the real AudioDeviceManager -> Engine
// callback path with packed buffers, as drivers deliver them. Nothing here is a physical hardware result.
#include "DeviceCountTests.h"
#include "Pages/OutputTargetPicker.h"
#include "Pages/ChannelSelectionPanel.h"
#include <chrono>

namespace pulse {
namespace iotest {
using namespace devtest;
// A few blocks with a tone on the given physical input; audio is processed as during a show.
inline void playInput(Rig &rig, int input, int blocks = 4) {
  rig.e->enabled = true;
  for (int k = 0; k < blocks; ++k)
    rig.device()->pump([input](int p) { return p == input; });
  rig.e->enabled = false;
}
inline bool oneStrip(Engine &e, int input) {
  if (e.channelCount() == 0 && !e.addChannel())
    return false;
  auto &c = e.ch[0];
  c.source = input;
  c.rightSource = -1;
  c.gain = 1.f;
  c.pan = 0.f;
  c.mute = false;
  e.master = 1.f;
  return true;
}
inline bool clearAux(Engine &e) {
  if (!e.setBroadcastPair(-1))
    return false;
  for (int a = 0; a < pulse::auxMixCount; ++a)
    if (!e.setOutputPair(1 + a, -1))
      return false;
  for (int c = 0; c < Engine::broadcastCopyCount; ++c)
    if (!e.setBroadcastCopyPair(c, -1))
      return false;
  return true;
}
inline juce::BigInteger first(int n) { return devcfg::firstChannels(n); }
// Physical outputs other than `allowed` carry exact silence.
inline bool othersSilent(Rig &rig, int outs, std::initializer_list<int> allowed) {
  for (int o = 0; o < outs; ++o) {
    bool ok = false;
    for (int a : allowed)
      ok |= a == o;
    if (!ok && rig.device()->outputPeak(o) != 0.f)
      return false;
  }
  return true;
}
} // namespace iotest

inline bool testUniversalRouting() {
  using namespace iotest;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("universal routing (simulated): " + s); };

  // 1. Model: kinds from generic words only, targets, refusals.
  {
    using io::Kind;
    if (io::classify("Windows Audio", "CABLE Input (Virtual Audio Cable)") != Kind::virtualDevice || io::classify("ALSA", "Monitor of Built-in Audio") != Kind::virtualDevice ||
        io::classify("ASIO", "Dante Virtual Soundcard") != Kind::network || io::classify("JACK", "netjack2 remote") != Kind::network ||
        io::classify("CoreAudio", "Studio Interface 18i20") != Kind::physical || io::classify("ASIO", "Focusrite USB ASIO") != Kind::physical)
      return fail(__LINE__);
    io::Target nc{2, 5}, mono{4, -1}, reg{2, 3};
    if (!nc.valid() || nc.regular() || !reg.regular() || !mono.mono() || !mono.valid() || io::Target{3, 3}.valid() || io::Target{-1, 2}.valid())
      return fail(__LINE__);
    if (!nc.overlaps(reg) || nc.overlaps(mono) || !io::Target{5, -1}.overlaps(nc) || io::Target::decode(nc.encode()) != nc || io::Target::decode("x,1").valid() ||
        io::Target::decode(mono.encode()) != mono)
      return fail(__LINE__);
    if (io::targetRefusal(io::Target{2, 9}, 8).isEmpty() || io::targetRefusal(nc, 8).isNotEmpty() || io::targetLabel(nc, {}).isEmpty())
      return fail(__LINE__);
    log("kinds (virtual / network / physical) and stereo, nonconsecutive and mono targets");
  }

  // 2. Channel-count matrix 1..256 on separate-endpoint and single-driver backends: full duplex, input-only, output-only.
  //    The last input feeds Main on the last output pair (mono fold for a single output); every other output stays silent.
  {
    std::vector<Spec> sep, shared;
    const int counts[] = {1, 2, 4, 8, 16, 32, 64, 128, 256};
    for (int n : counts) {
      sep.push_back({"Matrix " + juce::String(n), n, n, {}});
      shared.push_back({"Driver " + juce::String(n), n, n, {}});
    }
    juce::StringArray summary;
    for (int backend = 0; backend < 2; ++backend)
      for (int n : counts) {
        Rig rig(sep, shared);
        auto &e = *rig.e;
        const juce::String type = backend == 0 ? separateType : sharedType, name = (backend == 0 ? "Matrix " : "Driver ") + juce::String(n);
        if (!oneStrip(e, n - 1))
          return fail(__LINE__);
        // Full duplex, every channel.
        if (auto err = rig.openMasks(type, name, name, first(n), first(n)); err.isNotEmpty())
          return fail(__LINE__);
        if (e.enabledChannelNames(true).size() != n || e.enabledChannelNames(false).size() != n || !clearAux(e))
          return fail(__LINE__);
        const int pair = n >= 2 ? (n - 2) / 2 : 0;
        if (!e.setOutputPair(0, pair))
          return fail(__LINE__);
        playInput(rig, n - 1);
        const int l = 2 * pair, r = 2 * pair + 1;
        if (rig.device()->outputPeak(l) < .01f || (n >= 2 && rig.device()->outputPeak(r) < .01f) || !othersSilent(rig, n, {l, r}))
          return fail(__LINE__);
        // Input-only: Main still mixed and metered internally.
        if (rig.openMasks(type, name, backend == 0 ? juce::String() : name, first(n), {}).isNotEmpty())
          return fail(__LINE__);
        e.ch[0].source = n - 1;
        playInput(rig, n - 1);
        if (e.masterLeft.load() < .01f || devcfg::operationMode(e.enabledChannelNames(true).size(), e.enabledChannelNames(false).size()) != "Recording only")
          return fail(__LINE__);
        // Output-only: opens, nothing plays (no input), every output exact silence.
        if (rig.openMasks(type, backend == 0 ? juce::String() : name, name, {}, first(n)).isNotEmpty())
          return fail(__LINE__);
        playInput(rig, 0);
        if (!othersSilent(rig, n, {}) || devcfg::operationMode(e.enabledChannelNames(true).size(), e.enabledChannelNames(false).size()) != "Playback only")
          return fail(__LINE__);
      }
    log("1, 2, 4, 8, 16, 32, 64, 128 and 256 channels, separate and single-driver backends: full duplex, input-only and output-only");
  }

  // 3. Nonconsecutive stereo and true mono: sample-for-sample the same signal the classic pair carries.
  {
    Rig rig({{"Console 16", 16, 16, {}}});
    auto &e = *rig.e;
    if (!oneStrip(e, 0) || rig.openMasks(separateType, "Console 16", "Console 16", first(16), first(16)).isNotEmpty() || !clearAux(e))
      return fail(__LINE__);
    e.ch[0].pan = -.4f; // unequal L/R so a swapped or folded copy is caught
    if (!e.setOutputPair(0, 1))
      return fail(__LINE__);
    playInput(rig, 0, 8);
    const auto refL = rig.device()->outputSamples(2), refR = rig.device()->outputSamples(3);
    juce::String why;
    const int nc = e.outputTargetPair({2, 9}, &why);
    if (!io::isCustom(nc) || e.outputTargetPair({2, 9}) != nc || e.outputTargetPair({4, 5}) != 2 || !e.setOutputPair(0, nc))
      return fail(__LINE__);
    if (e.targetName(nc) != "Outputs 3 + 10" || !e.logicalRoutingRows()[0].contains("Outputs 3 + 10") || !e.logicalRoutingRows()[0].contains("stereo"))
      return fail(__LINE__);
    playInput(rig, 0, 8);
    if (rig.device()->outputSamples(2) != refL || rig.device()->outputSamples(9) != refR || refL == refR || !othersSilent(rig, 16, {2, 9}))
      return fail(__LINE__);
    if (e.logicalState[0].load() != Engine::pairStereo)
      return fail(__LINE__);
    // True mono on Out 5, with Out 6 free for AUX 2 as another true mono output.
    const int m5 = e.outputTargetPair({4, -1}), m6 = e.outputTargetPair({5, -1});
    if (!e.setOutputPair(0, m5) || !e.setOutputPair(2, m6) || e.logicalState[0].load() == Engine::pairNone)
      return fail(__LINE__);
    playInput(rig, 0, 8);
    const auto mono = rig.device()->outputSamples(4);
    for (size_t i = 0; i < mono.size(); ++i)
      if (std::abs(mono[i] - .5f * (refL[i] + refR[i])) > 1e-6f)
        return fail(__LINE__);
    if (e.logicalState[0].load() != Engine::pairMonoOutput || e.pairPhysicalState(m5) != Engine::pairMonoOutput || !othersSilent(rig, 16, {4, 5}))
      return fail(__LINE__);
    log("Main on Out 3 + 10 (nonconsecutive) equals Out 3/4 sample for sample; true mono on Out 5 is (L+R)/2 exactly; AUX 2 alone on Out 6");
  }

  // 4. Conflicts are checked on physical channels, with messages that name the destination.
  {
    Rig rig({{"Console 16", 16, 16, {}}});
    auto &e = *rig.e;
    if (!oneStrip(e, 0) || rig.openMasks(separateType, "Console 16", "Console 16", first(16), first(16)).isNotEmpty() || !clearAux(e))
      return fail(__LINE__);
    const int nc = e.outputTargetPair({2, 5});
    if (!e.setOutputPair(0, nc))
      return fail(__LINE__);
    if (e.setOutputPair(1, 1) || e.setOutputPair(1, 2) || e.setBroadcastCopyPair(0, e.outputTargetPair({5, -1})))
      return fail(__LINE__); // Out 3/4, Out 5/6 and mono Out 6 all share a channel with Main
    if (!e.outputRouteRefusal(1, 1).contains("Main") || !e.outputRouteRefusal(1, e.outputTargetPair({5, -1})).contains("Main"))
      return fail(__LINE__);
    if (!e.setOutputPair(1, e.outputTargetPair({3, 4})) || e.setControlRoomPair(pulse::cr::headphones, e.outputTargetPair({4, 7})))
      return fail(__LINE__); // AUX 1 fits between; headphones on Out 5 + 8 collide with AUX 1
    if (!e.setControlRoomPair(pulse::cr::headphones, e.outputTargetPair({7, 6})) || e.controlRoomRoute(pulse::cr::headphones) != pulse::cr::Route::ready)
      return fail(__LINE__); // reversed channel order (Out 8 left, Out 7 right) is a valid stereo target
    if (e.setOutputPair(2, 3)) // Out 7/8 now carries the headphones
      return fail(__LINE__);
    // Bus direct outputs see custom targets too.
    if (!e.outputChannelTaken(5) || !e.outputChannelTaken(3) || e.outputChannelTaken(10))
      return fail(__LINE__);
    if (!e.routingWarnings().isEmpty()) {
      for (auto &w : e.routingWarnings())
        log("unexpected warning: " + w);
      return fail(__LINE__);
    }
    // A target the device does not have is refused with the device's output count.
    if (e.setOutputPair(2, e.outputTargetPair({2, 40})) || !e.outputRouteRefusal(2, e.outputTargetPair({20, 40})).contains("not on"))
      return fail(__LINE__);
    log("Main on Out 3 + 6 refuses Out 3/4, Out 5/6 and mono Out 6 for others; reversed and in-between targets accepted; missing channels refused");
  }

  // 5. Custom slots: shared by identical targets, recycled when unreferenced, refused when all are in use.
  {
    Rig rig({{"Wide 64", 2, 64, {}}});
    auto &e = *rig.e;
    if (rig.openMasks(separateType, "Wide 64", "Wide 64", first(2), first(64)).isNotEmpty() || !clearAux(e) || !e.setOutputPair(0, -1))
      return fail(__LINE__);
    std::vector<int> ids;
    for (int k = 0; k < io::customSlots; ++k)
      ids.push_back(e.outputTargetPair({k, -1}));
    for (int k = 0; k < io::customSlots; ++k)
      if (!io::isCustom(ids[(size_t)k]) || (k > 0 && ids[(size_t)k] == ids[(size_t)k - 1]))
        return fail(__LINE__);
    // Unreferenced: the 17th target recycles a slot.
    if (!io::isCustom(e.outputTargetPair({40, 41 + 2})))
      return fail(__LINE__);
    // Reference every slot, then a new target is refused with a reason.
    for (int k = 0; k < io::customSlots; ++k)
      e.restoreCustomSlot(k, {20 + 2 * k + 1, 20 + 2 * k + 4 > 63 ? -1 : 20 + 2 * k + 4});
    e.masterPair = io::customBase;
    for (int a = 0; a < pulse::auxMixCount; ++a)
      e.auxPair[(size_t)a] = io::customBase + 1 + a;
    for (int c = 0; c < Engine::broadcastCopyCount; ++c)
      e.broadcastCopyPair[(size_t)c] = io::customBase + 4 + c;
    for (int s = 0; s < pulse::cr::slotCount; ++s)
      e.setControlRoomPairUnchecked(s, io::customBase + 6 + s);
    for (int i = 0; i < pulse::routing::presetCount && i < 6; ++i) {
      e.routingPresets[(size_t)i].used = true;
      e.routingPresets[(size_t)i].routes.masterPair = io::customBase + 10 + i;
    }
    juce::String why;
    if (e.outputTargetPair({60, 62}, &why) != -1 || !why.contains("in use"))
      return fail(__LINE__);
    log("16 custom output targets: identical targets share a slot, unreferenced slots are reused, exhaustion is explained");
  }

  // 6. Project recall: custom targets survive save and load; on a smaller device they stay assigned, silent and reported.
  {
    juce::XmlElement root("PulseProject");
    {
      Rig rig({{"Console 16", 16, 16, {}}});
      auto &e = *rig.e;
      if (rig.openMasks(separateType, "Console 16", "Console 16", first(16), first(16)).isNotEmpty() || !clearAux(e))
        return fail(__LINE__);
      const int nc = e.outputTargetPair({11, 14});
      if (!e.setOutputPair(0, nc))
        return fail(__LINE__);
      e.saveOutputTargets(root);
      root.setAttribute("masterPair", e.masterPair.load());
    }
    Rig rig({{"Small 4", 4, 4, {}}});
    auto &e = *rig.e;
    e.loadOutputTargets(root);
    e.masterPair = root.getIntAttribute("masterPair");
    if (e.pairTarget(e.masterPair.load()) != io::Target{11, 14})
      return fail(__LINE__);
    if (!oneStrip(e, 0) || rig.openMasks(separateType, "Small 4", "Small 4", first(4), first(4)).isNotEmpty() || !clearAux(e))
      return fail(__LINE__);
    playInput(rig, 0);
    bool reported = false;
    for (auto &w : e.routingWarnings())
      reported |= w.startsWith("Main") && w.contains("12 + 15");
    if (!reported || !othersSilent(rig, 4, {}) || e.masterLeft.load() < .01f)
      return fail(__LINE__);
    // A fresh load clears targets the project does not define.
    e.loadOutputTargets(juce::XmlElement("PulseProject"));
    if (e.pairTarget(io::customBase).valid())
      return fail(__LINE__);
    log("custom targets saved and recalled; on a 4-output device Main on Out 12 + 15 stays mixed internally, silent and reported");
  }

  // 7. Channel aliases: shown wherever channels are listed, persisted per backend and device, sanitised.
  {
    Rig rig({{"Stage 8", 8, 8, {}}});
    auto &e = *rig.e;
    if (rig.openMasks(separateType, "Stage 8", "Stage 8", first(8), first(8)).isNotEmpty())
      return fail(__LINE__);
    if (!e.setChannelAlias(true, 2, "  Lead | Vocal\n") || !e.setChannelAlias(false, 6, "Wedge 1"))
      return fail(__LINE__);
    if (e.activeChannelNames(true)[2] != "3 | Lead   Vocal" || e.enabledChannelNames(false)[6] != "7 | Wedge 1" || e.activeChannelNames(true)[1] != "2 | Mic 2")
      return fail(__LINE__);
    io::Aliases reread(rig.dir.getChildFile("audio-channel-aliases.xml"));
    if (reread.get(separateType, "Stage 8", true, 2) != "Lead   Vocal" || reread.get(separateType, "Other", true, 2).isNotEmpty())
      return fail(__LINE__);
    if (!e.setChannelAlias(true, 2, "") || e.activeChannelNames(true)[2] != "3 | Mic 3")
      return fail(__LINE__);
    if (!e.channelAliases.setKindOverride(separateType, "Stage 8", (int)io::Kind::network) || e.deviceKind(false) != io::Kind::network)
      return fail(__LINE__);
    log("aliases replace driver names in every channel list, persist per device, and can be cleared; device kind can be overridden");
  }

  // 8. Feedback: a loopback from a custom target's output back into the mix is refused.
  {
    Rig rig({{"Console 16", 16, 16, {}}});
    auto &e = *rig.e;
    if (!oneStrip(e, 0) || rig.openMasks(separateType, "Console 16", "Console 16", first(16), first(16)).isNotEmpty() || !clearAux(e))
      return fail(__LINE__);
    if (!e.setOutputPair(0, e.outputTargetPair({2, 9})))
      return fail(__LINE__);
    if (e.declareLoopback(0, 9).isEmpty())
      return fail(__LINE__); // input 1 feeds Main, which plays on Out 10
    if (e.declareLoopback(5, 9).isNotEmpty() || e.patchChannel(0, 5, -1).isEmpty())
      return fail(__LINE__); // the loopback is allowed while input 6 is unused, then patching it into Main is refused
    log("loopbacks from Out 10 (custom target) back to a channel feeding Main are refused");
  }

  // 9. Operator interface: one Device selector on single-driver backends, aliases and device type in Channels..., the
  //    custom output picker and the shared output list.
  {
    Rig rig({{"Console 16", 16, 16, {}}}, {{"Network Bridge 64", 64, 64, {}}});
    auto &e = *rig.e;
    {
      DeviceConnectPanel panel(e);
      if (!panel.selectForTest(sharedType, "", "Network Bridge 64") || panel.inputSelectorEnabled() || !panel.sharedDeviceNoteShown() || panel.deviceLabelForTest() != "Device")
        return fail(__LINE__);
      if (!panel.statusText().contains("[NETWORK]"))
        return fail(__LINE__);
      if (!panel.selectForTest(separateType, "Console 16", "Console 16") || !panel.inputSelectorEnabled() || panel.sharedDeviceNoteShown() || panel.deviceLabelForTest() != "Output")
        return fail(__LINE__);
    }
    if (!oneStrip(e, 0) || rig.openMasks(separateType, "Console 16", "Console 16", first(16), first(8)).isNotEmpty() || !clearAux(e))
      return fail(__LINE__);
    {
      ChannelSelectionPanel channels(e);
      channels.toggleOutput(12); // pending change survives a rename
      if (!channels.setAlias(false, 3, "Wedge L") || !channels.rowTextForTest(false, 3).contains("Wedge L") || !channels.rowTextForTest(false, 3).contains("Line Out 4") ||
          !channels.outputSelection()[12] || !channels.canApply())
        return fail(__LINE__);
      channels.setKindForTest(false, (int)io::Kind::virtualDevice);
      if (e.deviceKind(false) != io::Kind::virtualDevice)
        return fail(__LINE__);
      channels.setKindForTest(false, -1);
      if (e.deviceKind(false) != io::Kind::physical)
        return fail(__LINE__);
    }
    {
      if (!e.setOutputPair(1, 1))
        return fail(__LINE__); // AUX 1 on Out 3/4
      ioui::Picker picker(e, 0, e.masterPair.load());
      picker.chooseForTest(3, 6);
      if (picker.canUseForTest() || !picker.hintForTest().contains("Output 4 already carries AUX 1"))
        return fail(__LINE__);
      picker.chooseForTest(4, 12);
      if (!picker.canUseForTest() || !picker.hintForTest().contains("not enabled"))
        return fail(__LINE__); // Out 13 exists but is disabled: allowed, and said so
      int chosen = -1;
      picker.onChosen = [&chosen](int p) { chosen = p; };
      picker.chooseForTest(6, -1);
      picker.confirmForTest();
      if (!io::isCustom(chosen) || e.pairTarget(chosen) != io::Target{6, -1} || !e.setOutputPair(0, chosen))
        return fail(__LINE__);
      juce::ComboBox box;
      const auto outs = e.activeChannelNames(false);
      ioui::fill(box, e, outs, "No output (internal only)");
      ioui::select(box, e, e.masterPair.load(), outs);
      if (box.indexOfItemId(ioui::pickerId) < 0 || !box.getText().startsWith("Output 7 (mono)") /* Phase 3 label: "Output 7 (mono)" */ || box.indexOfItemId(ioui::idFor(1)) < 0 || !box.getItemText(2).contains("Wedge L"))
        return fail(__LINE__);
    }
    log("one Device selector (no disabled input box) on single-driver backends with a [NETWORK] tag; aliases and device type in Channels...; custom output picker refuses Out 4 (AUX 1), accepts disabled Out 13 with a note, and sets Main to mono Out 7");
  }

  // 10. CPU: 256-in / 256-out callback cost with 32 strips, versus 2/2 (simulated device, this machine).
  {
    auto cost = [](int n) {
      Rig rig({{"Bench", n, n, {}}});
      auto &e = *rig.e;
      for (int c = 0; c < 32; ++c) {
        e.addChannel();
        e.ch[(size_t)c].source = c % n;
        e.ch[(size_t)c].gain = .5f;
        e.ch[(size_t)c].mute = false;
      }
      if (rig.openMasks(separateType, "Bench", "Bench", first(n), first(n)).isNotEmpty())
        return -1.0;
      e.enabled = true;
      for (int k = 0; k < 20; ++k)
        rig.device()->pump([](int) { return true; });
      const auto t0 = std::chrono::steady_clock::now();
      for (int k = 0; k < 200; ++k)
        rig.device()->pump([](int) { return true; });
      e.enabled = false;
      return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 200.0;
    };
    const double small = cost(2), big = cost(256);
    if (small < 0 || big < 0)
      return fail(__LINE__);
    log("callback incl. test-driver packing, 32 strips, 256 samples: 2x2 " + juce::String(small, 1) + " us, 256x256 " + juce::String(big, 1) + " us (deadline 5333 us)");
    if (big > 2000.0)
      return fail(__LINE__);
  }
  return true;
}
} // namespace pulse

namespace pulse {
// --capture-io: device setup, Channels... and the custom output picker on simulated devices (PNG files in the working folder).
inline bool captureUniversalRouting() {
  using namespace iotest;
  juce::PNGImageFormat png;
  bool ok = true;
  auto save = [&](juce::Component &c, const juce::String &name) {
    auto img = c.createComponentSnapshot(c.getLocalBounds(), true, 1.f);
    auto f = juce::File::getCurrentWorkingDirectory().getChildFile("PulseStudio-IO-" + name + ".png");
    f.deleteFile();
    auto s = f.createOutputStream();
    ok = s != nullptr && png.writeImageToStream(img, *s) && ok;
  };
  Rig rig({{"Stage Rack 32", 32, 32, {}}, {"Virtual Loopback 2", 2, 2, {}}}, {{"Dante Network 64", 64, 64, {}}, {"USB Interface 2x2", 2, 2, {}}});
  auto &e = *rig.e;
  {
    DeviceConnectPanel panel(e);
    panel.setSize(640, 360);
    panel.selectForTest(sharedType, "", "Dante Network 64");
    panel.setCountsForTest(16, 16);
    save(panel, "DeviceSetup-SingleDriver");
    panel.selectForTest(separateType, "Stage Rack 32", "Stage Rack 32");
    save(panel, "DeviceSetup-SeparateEndpoints");
  }
  if (rig.openMasks(separateType, "Stage Rack 32", "Stage Rack 32", first(16), first(12)).isNotEmpty())
    return false;
  e.setChannelAlias(true, 0, "Kick");
  e.setChannelAlias(true, 1, "Snare top");
  e.setChannelAlias(true, 4, "Lead vocal");
  e.setChannelAlias(false, 4, "Wedge 1");
  e.setChannelAlias(false, 9, "Stream encoder");
  {
    ChannelSelectionPanel channels(e);
    save(channels, "Channels-Aliases");
  }
  clearAux(e);
  e.setOutputPair(0, 0);
  e.setBroadcastPair(1);
  {
    ioui::Picker picker(e, 2, -1);
    picker.chooseForTest(4, 9);
    save(picker, "CustomPair-Picker");
    picker.chooseForTest(2, 7);
    save(picker, "CustomPair-Conflict");
  }
  e.setOutputPair(2, e.outputTargetPair({4, 9}));
  e.setBroadcastCopyPair(0, e.outputTargetPair({10, -1}));
  {
    // The shared output list, drawn as its popup would show it.
    juce::ComboBox box;
    const auto outs = e.activeChannelNames(false);
    ioui::fill(box, e, outs, "Disabled");
    ioui::select(box, e, e.auxPair[1].load(), outs);
    juce::Component list;
    list.setSize(360, 22 * (box.getNumItems() + 4));
    juce::Image img(juce::Image::ARGB, list.getWidth(), list.getHeight(), true);
    juce::Graphics g(img);
    g.fillAll(PulseTheme::bgPrimary);
    g.setFont(PulseTheme::font(12));
    int y = 4;
    for (int i = 0; i < box.getNumItems(); ++i, y += 22) {
      const bool sel = box.getItemId(i) == box.getSelectedId();
      if (sel) {
        g.setColour(PulseTheme::active);
        g.fillRect(0, y, list.getWidth(), 22);
      }
      g.setColour(box.getItemId(i) == ioui::pickerId ? PulseTheme::cyan : PulseTheme::text);
      g.drawText(box.getItemText(i), 10, y, list.getWidth() - 20, 22, juce::Justification::centredLeft);
    }
    auto f = juce::File::getCurrentWorkingDirectory().getChildFile("PulseStudio-IO-OutputList.png");
    f.deleteFile();
    if (auto s = f.createOutputStream())
      ok = png.writeImageToStream(img, *s) && ok;
  }
  return ok;
}
} // namespace pulse
