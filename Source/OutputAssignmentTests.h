#pragma once
// Phase 10 audio acceptance: explicit No output assignments, Main processed internally with no physical
// output, a stereo-only interface carrying Broadcast instead of Main, no unexpected physical output
// activation, mono (odd) pair labels, and output-conflict messages that name the destination involved.
#include "DeviceCountTests.h"

namespace pulse {
inline bool testOutputAssignment() {
  using namespace devtest;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("output assignment: " + s); };
  auto oneMonoStrip = [](Engine &e) {
    if (!e.addChannel())
      return false;
    auto &c = e.ch[0];
    c.source = 0;
    c.rightSource = -1;
    c.gain = 1.f;
    c.mute = false;
    c.broadcastGain = 1.f;
    e.master = 1.f;
    return true;
  };

  // 1. Main set to No output on an 8-output interface: Main is still mixed and metered, and no physical output plays.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!oneMonoStrip(e) || rig.open(separateType, "Stage Box", "Stage Box", {0, 1}, {0, 1, 2, 3, 4, 5, 6, 7}).isNotEmpty())
      return fail(__LINE__);
    for (int a = 0; a < pulse::auxMixCount; ++a)
      if (!e.setOutputPair(1 + a, -1))
        return fail(__LINE__);
    if (!e.setOutputPair(0, -1) || e.masterPair.load() != -1)
      return fail(__LINE__);
    if (!e.logicalRoutingRows()[0].contains("No output") || !e.logicalRoutingRows()[0].contains("internal only"))
      return fail(__LINE__);
    playLive(rig, 6);
    if (e.masterLeft.load() < .01f)
      return fail(__LINE__); // Main still mixed internally
    for (int o = 0; o < 8; ++o)
      if (rig.device()->outputPeak(o) != 0.f)
        return fail(__LINE__); // nothing reaches a physical output
    for (auto &w : e.routingWarnings())
      if (w.startsWith("Main"))
        return fail(__LINE__); // No output is not reported as a missing or shared physical pair
    // Back to Out 1/2: Main plays there again.
    if (!e.setOutputPair(0, 0))
      return fail(__LINE__);
    playLive(rig);
    if (rig.device()->outputPeak(0) < .01f)
      return fail(__LINE__);
    log("Main on No output: mixed and metered internally, all 8 physical outputs silent; back on 1/2 it plays");
  }

  // 2. Stereo-only ASIO-style interface (2 in / 2 out): Main on No output frees Out 1/2 for the Broadcast Master.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!oneMonoStrip(e) || rig.open(sharedType, "Focusrite-like", "Focusrite-like", {0, 1}, {0, 1}).isNotEmpty())
      return fail(__LINE__);
    if (e.setBroadcastPair(0))
      return fail(__LINE__); // occupied by Main
    if (!e.outputRouteRefusal(Engine::broadcastLogical, 0).contains("already carry Main"))
      return fail(__LINE__);
    if (!e.setOutputPair(0, -1) || !e.setBroadcastPair(0))
      return fail(__LINE__);
    e.broadcastMasterGain = 1.f;
    playLive(rig, 8);
    if (!e.broadcastAvailable.load() || rig.device()->outputPeak(0) < .001f || e.masterLeft.load() < .01f)
      return fail(__LINE__);
    if (e.setOutputPair(0, 0) || !e.outputRouteRefusal(0, 0).contains("Broadcast Master"))
      return fail(__LINE__); // Main cannot take the pair back while the Broadcast Master holds it
    log("2x2 driver: Main on No output, Broadcast Master plays on Out 1/2, Main still metered; Main refused on 1/2 naming Broadcast Master");
  }

  // 3. Conflict messages name the destination that holds the pair, the device limit, and the routing lock.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!oneMonoStrip(e) || rig.open(separateType, "Stage Box", "Stage Box", {0, 1}, {0, 1, 2, 3, 4, 5, 6, 7}).isNotEmpty())
      return fail(__LINE__);
    // Main 1/2 (default); Broadcast Master 3/4, AUX 2 5/6 and AUX 3 7/8 assigned explicitly (no default AUX or Broadcast outputs).
    if (!e.setBroadcastPair(1) || !e.setOutputPair(2, 2) || !e.setOutputPair(3, 3))
      return fail(__LINE__);
    const juce::String toAux2 = e.outputRouteRefusal(0, 2), toBc1 = e.outputRouteRefusal(4, 1), toMain = e.outputRouteRefusal(3, 0), beyond = e.outputRouteRefusal(0, 9);
    if (!toAux2.contains("Outputs 5/6") || !toAux2.contains("AUX 2") || !toBc1.contains("Broadcast Master") || !toMain.contains("Main") || !beyond.contains("not on Stage Box"))
      return fail(__LINE__);
    if (!e.setOutputPair(3, -1) || !e.setControlRoomPair(pulse::cr::speakerA, 3) || !e.outputRouteRefusal(2, 3).contains("Control Room speaker A"))
      return fail(__LINE__);
    if (e.outputRouteRefusal(0, 0).isNotEmpty() || e.outputRouteRefusal(0, -1).isNotEmpty())
      return fail(__LINE__); // its own pair and No output are always acceptable
    e.routingLock = true; // Phase 12: no LIVE mode; the routing lock refuses output changes
    if (!e.outputRouteRefusal(0, -1).contains("Routing is locked") || e.setOutputPair(0, -1))
      return fail(__LINE__);
    e.routingLock = false;
    log("refusals name the holder (AUX 2, Broadcast Master, Main, Control Room speaker A), the device limit and the routing lock");
  }

  // 4. Pair labels include an odd last channel as a mono destination; No output survives a routing snapshot.
  {
    const auto three = Engine::pairLabels(juce::StringArray{"Out 1", "Out 2", "Out 3"});
    const auto one = Engine::pairLabels(juce::StringArray{"Speaker"});
    if (three.size() != 2 || three[0] != "Out 1 / Out 2" || three[1] != "Out 3 (mono)" || one.size() != 1 || one[0] != "Speaker (mono)")
      return fail(__LINE__);
    pulse::routing::Snapshot s, back;
    s.masterPair = -1;
    const auto text = pulse::routing::encode(s, pulse::auxMixCount, Engine::broadcastCopyCount);
    if (!pulse::routing::decode(text, pulse::auxMixCount, Engine::broadcastCopyCount, 64, back) || back.masterPair != -1)
      return fail(__LINE__);
    log("pair labels: 3 outputs -> 'Out 1 / Out 2', 'Out 3 (mono)'; routing snapshot keeps Main on No output");
  }
  return true;
}
} // namespace pulse
