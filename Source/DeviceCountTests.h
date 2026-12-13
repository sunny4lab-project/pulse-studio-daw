#pragma once
// DEV-02b corrective regression tests: Input channels / Output channels controls, counts from the
// interface, the 0/2, 2/0, 1/0, 0/1, 2/2 and multichannel matrix, mono outputs, internal Main/AUX/
// Broadcast processing with no physical output, drivers that keep outputs open, and routing safety.
#include "DeviceChannelTests.h"
#include "DeviceProbe.h"

namespace pulse {
namespace devtest {
inline juce::StringArray range(int from, int to) {
  juce::StringArray s;
  for (int v = from; v <= to; ++v)
    s.add(juce::String(v));
  return s;
}
// One mono strip on physical input 1 to Main; LIVE on for a few blocks with a tone on input 1.
inline void playLive(Rig &rig, int blocks = 4) {
  rig.e->enabled = true;
  for (int k = 0; k < blocks; ++k)
    rig.device()->pump([](int p) { return p == 0; });
  rig.e->enabled = false;
}
} // namespace devtest

inline bool testChannelCountMatrix() {
  using namespace devtest;
  using devcfg::firstChannels;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("channel counts: " + s); };

  // 1. Clearly labelled controls; both directions start at 0; lists come from the interface.
  {
    Rig rig;
    auto &e = *rig.e;
    DeviceConnectPanel panel(e, true);
    if (panel.countLabelForTest(true) != "Input channels" || panel.countLabelForTest(false) != "Output channels")
      return fail(__LINE__);
    if (!panel.selectForTest(separateType, "Stage Box", "Stage Box"))
      return fail(__LINE__);
    const auto unknownIn = panel.countItemsForTest(true), unknownOut = panel.countItemsForTest(false);
    if (unknownIn != unknownOut || unknownIn[0] != "0" || unknownIn[1] != "1") // same list both ways before the driver is read
      return fail(__LINE__);
    panel.setCountsForTest(2, 2);
    panel.clickConnectForTest();
    if (panel.countItemsForTest(true) != range(0, 8) || panel.countItemsForTest(false) != range(0, 8))
      return fail(__LINE__); // the interface's actual 8 in / 8 out
    // Asking for more than the interface has is clamped to what it has.
    panel.setCountsForTest(12, 3);
    if (panel.pendingRequest().inputs != firstChannels(8) || panel.pendingRequest().outputs != firstChannels(3))
      return fail(__LINE__);
    // <none> output: the output count is 0 and disabled; the input list is the input device's own.
    if (!panel.selectForTest(separateType, "Mic Box", "") || panel.countTextForTest(false) != "0" || panel.countEnabledForTest(false))
      return fail(__LINE__);
    panel.setCountsForTest(4, 0);
    panel.clickConnectForTest();
    if (panel.countItemsForTest(true) != range(0, 4) || !rig.device() || rig.device()->getActiveInputChannels() != firstChannels(4))
      return fail(__LINE__);
    // Remembered totals: back to Stage Box (not running) lists 0-8 again without opening the driver.
    if (!panel.selectForTest(separateType, "Stage Box", "Stage Box") || panel.countItemsForTest(false) != range(0, 8) || rig.device()->getName() != "Mic Box")
      return fail(__LINE__);
    // ASIO-style: one driver; input count still independent; 16-channel driver lists 0-16.
    if (!panel.selectForTest(sharedType, "", "Driver A"))
      return fail(__LINE__);
    panel.setCountsForTest(0, 2);
    panel.clickConnectForTest();
    if (panel.countItemsForTest(true) != range(0, 16) || panel.countItemsForTest(false) != range(0, 16) || !panel.countEnabledForTest(true))
      return fail(__LINE__);
    log("labels Input channels / Output channels; both lists start at 0; lists follow the interface (8/8, 4/0, 16/16), remembered per device");
  }

  // 2. The matrix, through the setup panel as an operator would, on both backend kinds.
  {
    struct Case {
      const char *type, *device;
      int ins, outs;
    };
    const Case cases[] = {{separateType, "Stage Box", 0, 2}, {separateType, "Stage Box", 2, 0}, {separateType, "Stage Box", 1, 0}, {separateType, "Stage Box", 0, 1},
                          {separateType, "Stage Box", 2, 2}, {separateType, "Stage Box", 1, 1}, {separateType, "Stage Box", 3, 5}, {separateType, "Stage Box", 8, 8},
                          {sharedType, "Driver A", 0, 2},    {sharedType, "Driver A", 2, 0},    {sharedType, "Driver A", 1, 0},    {sharedType, "Driver A", 0, 1},
                          {sharedType, "Driver A", 2, 2},    {sharedType, "Driver A", 16, 16},  {sharedType, "Focusrite-like", 2, 2}, {sharedType, "Focusrite-like", 0, 2}};
    for (const auto &c : cases) {
      Rig rig;
      auto &e = *rig.e;
      if (!e.addChannel())
        return fail(__LINE__);
      auto &strip = e.ch[0];
      strip.source = 0;
      strip.rightSource = -1;
      strip.gain = 1.f;
      strip.mute = false;
      e.master = 1.f;
      e.masterPair = 0;
      DeviceConnectPanel panel(e, true);
      const bool shared = juce::String(c.type) == sharedType;
      if (!panel.selectForTest(c.type, shared ? "" : (c.ins ? c.device : ""), shared || c.outs ? c.device : ""))
        return fail(__LINE__);
      panel.setCountsForTest(c.ins, c.outs);
      panel.clickConnectForTest();
      auto *d = rig.device();
      if (!d || !d->isPlaying() || d->getActiveInputChannels() != firstChannels(c.ins) || d->getActiveOutputChannels() != firstChannels(c.outs) || !nothingActive(e)) {
        log(juce::String("open failed: ") + c.type + " " + juce::String(c.ins) + "/" + juce::String(c.outs) + ": " + panel.reportText());
        return fail(__LINE__);
      }
      if (shared && e.devices.getAudioDeviceSetup().inputDeviceName != c.device)
        return fail(__LINE__); // ASIO shared selection: the input follows the driver even with 0 inputs
      if (!panel.reportText().contains(devcfg::operationMode(c.ins, c.outs)))
        return fail(__LINE__);
      playLive(rig);
      const float main = e.masterLeft.load();
      const int state = e.logicalState[0].load();
      // Main is mixed whenever there is an input, whatever the outputs (internal processing).
      if (c.ins > 0 && main < .01f)
        return fail(__LINE__);
      if (c.ins == 0 && main != 0.f)
        return fail(__LINE__);
      if (state != (c.outs >= 2 ? Engine::pairStereo : c.outs == 1 ? Engine::pairMono : Engine::pairInternal))
        return fail(__LINE__);
      // Physical outputs: Main on 1/2 (mono fold on 1 when only 1 exists); every other output silent.
      for (int o = 0; o < c.outs; ++o) {
        const float v = d->outputPeak(o);
        if (o < 2 && c.ins > 0 ? v < .01f : v != 0.f)
          return fail(__LINE__);
      }
      if (c.outs == 1 && c.ins > 0 && std::abs(d->outputPeak(0) - main) > .25f * main)
        return fail(__LINE__); // the mono fold of a centred mono source is at Main level
      log(juce::String(c.type) + " '" + c.device + "' " + juce::String(c.ins) + " in / " + juce::String(c.outs) + " out: " + devcfg::operationMode(c.ins, c.outs) + ", Main " +
          Engine::pairStateText(state) + (c.ins ? ", Main meter " + juce::String(main, 3) : juce::String()));
    }
  }

  // 3. Internal Main, AUX and Broadcast processing with no physical outputs (recording-only setup),
  //    independent Main / Broadcast mixing, and routing conflict protection.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!e.addChannel())
      return fail(__LINE__);
    auto &c = e.ch[0];
    c.source = 0;
    c.rightSource = -1;
    c.gain = 1.f;
    c.mute = false;
    c.broadcastGain = 1.f;
    e.master = 1.f;
    if (rig.open(separateType, "Stage Box", "", {0, 1}, {}).isNotEmpty())
      return fail(__LINE__);
    
    e.broadcastMasterGain = 1.f; // Broadcast Master on No output: processed internally, nothing to arm
    e.enabled = true;
    for (int k = 0; k < 6; ++k)
      rig.device()->pump([](int p) { return p == 0; });
    const float main = e.masterLeft.load(), broadcast = e.broadcastLeftPeak.load();
    if (main < .01f || broadcast < .001f || e.broadcastAvailable.load() || e.logicalState[0].load() != Engine::pairInternal || e.logicalState[Engine::broadcastLogicalIndex].load() != Engine::pairInternal)
      return fail(__LINE__);
    // Independent mixes: muting Main leaves Broadcast processing running.
    e.masterMute = true;
    for (int k = 0; k < 6; ++k)
      rig.device()->pump([](int p) { return p == 0; });
    if (e.broadcastLeftPeak.load() < .001f)
      return fail(__LINE__);
    e.masterMute = false;
    e.enabled = false;
    // Conflict protection is unchanged: no output pair can serve two destinations.
    if (rig.open(separateType, "Stage Box", "Stage Box", {0, 1}, {0, 1, 2, 3, 4, 5}).isNotEmpty())
      return fail(__LINE__);
    if (!e.setBroadcastPair(1) || e.setBroadcastPair(e.masterPair.load()) || e.setOutputPair(1, 1) || e.setBroadcastCopyPair(0, e.broadcastPair.load()) || e.setControlRoomPair(0, e.masterPair.load()))
      return fail(__LINE__);
    // Any pair the interface has can be assigned, even if switched off (it then runs internally).
    if (e.applyChannelSelection(bits({0, 1}), bits({0, 1})).isNotEmpty() || !e.setOutputPair(2, 2) || e.pairPhysicalState(2) != Engine::pairInternal)
      return fail(__LINE__);
    // Control Room needs both physical channels: refused on a disabled pair and reported missing.
    if (e.setControlRoomPair(0, 3))
      return fail(__LINE__);
    log("recording-only setup: Main and Broadcast Master mixed and metered internally with 0 outputs; independent Main/Broadcast; conflict protection unchanged");
  }

  // 4. A driver that keeps every output open: only routed outputs carry audio, the rest are silent.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!e.addChannel())
      return fail(__LINE__);
    e.ch[0].source = 0;
    e.ch[0].gain = 1.f;
    e.ch[0].mute = false;
    e.master = 1.f;
    if (rig.open(separateType, "All Outs", "All Outs", {0}, {0, 1}).isNotEmpty())
      return fail(__LINE__);
    if (rig.device()->getActiveOutputChannels() != firstChannels(8) || !e.deviceNotice.contains("instead of the requested 1-2") || !e.deviceNotice.contains("outputs 3-8 open although they were not requested") || !e.deviceNotice.contains("stay silent"))
      return fail(__LINE__);
    rig.device()->pump([](int) { return false; });
    for (int o = 0; o < 8; ++o)
      if (rig.device()->outputPeak(o) != 0.f) // LIVE off: the driver's buffers (pre-filled with garbage) are all cleared
        return fail(__LINE__);
    playLive(rig);
    for (int o = 0; o < 8; ++o)
      if (o < 2 ? rig.device()->outputPeak(o) < .01f : rig.device()->outputPeak(o) != 0.f)
        return fail(__LINE__);
    log("driver kept 8 outputs open for a 2-output request: reported; outputs 3-8 silent, only Main 1/2 plays, and only with LIVE on");
  }

  // 5. Single physical output interface: Main plays mono on it; no stereo pair is required anywhere.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!e.addChannel())
      return fail(__LINE__);
    e.ch[0].source = 0;
    e.ch[0].gain = 1.f;
    e.ch[0].mute = false;
    e.master = 1.f;
    if (rig.open(separateType, "Mono Out", "Mono Out", {0}, {0}).isNotEmpty() || !e.deviceNotice.contains("plays there as mono"))
      return fail(__LINE__);
    if (!e.setOutputPair(0, 0) || e.pairPhysicalState(0) != Engine::pairMono)
      return fail(__LINE__);
    playLive(rig);
    if (rig.device()->outputPeak(0) < .01f || e.logicalState[0].load() != Engine::pairMono)
      return fail(__LINE__);
    log("1-output interface: Main assigned to Out 1/2, plays as a mono fold on output 1");
  }
  // 6. Real-driver probe guard: a driver call that never returns is reported as hung, not waited on.
  {
    auto quick = probeWithTimeout([] { return juce::String("ok"); }, 2000);
    auto slow = probeWithTimeout([] { juce::Thread::sleep(1500); return juce::String("late"); }, 100);
    if (quick.hung || quick.text != "ok" || !slow.hung)
      return fail(__LINE__);
    log("probe guard: a driver call past its time limit is reported as HUNG and skipped");
  }
  return true;
}
} // namespace pulse
