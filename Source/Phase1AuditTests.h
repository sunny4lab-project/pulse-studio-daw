#pragma once
// Phase 1 independent audit (P1-AUDIT): checks written by the auditor, not by the Phase 1 implementation, against
// 89f7475 "Phase 1 corrective: independent Main and Broadcast mixers". Every result is SIMULATED (synthetic and virtual
// drivers in-process); physical checks stay in docs/HARDWARE_ACCEPTANCE.md section 13.
//
//  testPhase1Isolation   - sample-for-sample isolation on the 8-in / 16-out routing bench, where every input carries its
//                          own frequency (a wrong source shows up as a different signal). Two engines in lockstep; one is
//                          changed every block. Main side: faders, mute, solo, pan, trim, polarity, EQ, dynamics, HPF,
//                          AI gain, DCA, buses, FX sends and returns, AUX sends, Main plug-in inserts with Main PDC,
//                          Main master fader / mute / limiter / rack, Main output assignment, Main channel added live.
//                          Broadcast side: the same set on the Broadcast mixer plus Program Master input gain, EQ, bus
//                          dynamics, ceiling, A/V delay, quality mode with latency plug-ins, Broadcast-only channels
//                          added / removed live, Broadcast Master output changes and copies.
//  testPhase1BroadcastPath - the owner's failure: a 48 x 48 ASIO-style interface with one microphone. The channel is
//                          added first and patched afterwards (the normal console workflow). Broadcast must carry the
//                          microphone with no arming, no feed switch, no AUX 1, Main muted or on No output; status
//                          text must agree with the samples actually written.
//  testPhase1Transients  - assigning the Broadcast Master or a Broadcast copy to a physical output while the programme
//                          already runs must ramp in (no full-scale step on the first sample).
//  testPhase1RealtimeSafety - allocations / frees on the audio thread while both mixers run and Main / Broadcast
//                          channels are added and removed from another thread (structural edits at block boundaries);
//                          Main output bit-identical to an engine that saw no Broadcast edits.
//  testPhase1Latency     - impulse arrival through Main and Broadcast; a high-latency Broadcast plug-in in Quality mode
//                          never delays Main or the Main-source Control Room.
#include "BroadcastPdcTests.h"
#include "IndependentMixerTests.h"
#include "OutputProject.h"
#include "AllocationProbe.h"
#include <thread>

namespace pulse {
namespace p1audit {
using routetest::Bench;
using routetest::DelayEffect;
// A bench as a new project would have it: Auto Sync counterparts on their own dry inputs (unmuted, -12 dB), the
// Broadcast Master on Out 3/4, AUX 2 on Out 5/6 with a send, Broadcast copy 1 on Out 11/12, every input audible.
inline std::unique_ptr<Bench> newProjectBench(int channels = 6) {
  auto b = std::make_unique<Bench>(channels);
  if (!b->ready)
    return b;
  Engine &e = b->e;
  // The bench adds its channels before the project is managed; give them exactly the counterparts a new Auto Sync
  // project creates (own dry input, unmuted, -12 dB).
  e.broadcastSync.managed = true;
  e.broadcastSync.mode = bcinv::Mode::AutoSync;
  for (int c = 0; c < e.channelCount(); ++c)
    e.initCounterpart(c, true);
  e.broadcastRows();
  for (int k = 0; k < routetest::ins; ++k)
    b->amp[(size_t)k] = .05f + .02f * (float)k;
  for (int c = 0; c < e.channelCount(); ++c)
    e.ch[c].bus = c % 4;
  e.auxSend[(size_t)(0 * auxMixCount + 1)] = .5f;
  e.broadcastPair = 1;
  e.broadcastCopyPair[0] = 5;
  e.broadcastLimiter.prepare();
  e.enabled = true;
  return b;
}
inline bool sameOut(const Bench &a, const Bench &b, std::initializer_list<int> outs) {
  for (int o : outs)
    if (!routetest::same(a.out, b.out, o))
      return false;
  return true;
}
inline void put(pulse::InsertRack &rack, int slot, std::unique_ptr<juce::AudioPluginInstance> p) { pdctest::put(rack, slot, std::move(p)); }
} // namespace p1audit

inline bool testPhase1Isolation() {
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  // 1. Main changes; Broadcast Master (Out 3/4) and Broadcast copy (Out 11/12) must stay bit-identical.
  {
    auto tB = newProjectBench(), uB = newProjectBench();
    if (!tB->ready || !uB->ready)
      return fail(__LINE__);
    Engine &u = uB->e;
    bool mainChanged = false;
    const int steps = 26;
    for (int k = 0; k < steps * 8; ++k) {
      auto &c = u.ch[k % u.channelCount()];
      switch (k % steps) {
      case 0: c.gain = (float)(k % 7) / 5.f; break;
      case 1: c.mute = !c.mute.load(); break;
      case 2: c.solo = !c.solo.load(); break;
      case 3: c.pan = (float)((k % 5) - 2) / 2.f; break;
      case 4: c.trimDb = (float)(k % 9) - 3.f; break;
      case 5: c.polarity = !c.polarity.load(); break;
      case 6: c.eqGain[(size_t)(k % eqBandCount)] = (float)((k % 9) - 4) * 3.f; break;
      case 7: c.threshold = -30.f; c.ratio = 4.f; break;
      case 8: c.hp = 120.f; break;
      case 9: c.aiGain = .5f; break;
      case 10: c.dca = 0; u.dcaGain[0] = .3f; break;
      case 11: u.busGain[(size_t)(k % B)] = .4f; break;
      case 12: u.busMute[(size_t)(k % B)] = !u.busMute[(size_t)(k % B)].load(); break;
      case 13: u.busSolo[1] = !u.busSolo[1].load(); break;
      case 14: u.sends.enabled = true; u.sends.reverbSend[(size_t)(k % B)] = .6f; u.sends.delaySend[0] = .4f; break;
      case 15: u.auxSend[(size_t)((k % B) * auxMixCount + 2)] = .7f; break;
      case 16: u.master = (float)(k % 4) / 3.f; break;
      case 17: u.masterMute = !u.masterMute.load(); break;
      case 18: u.limiterEnabled = !u.limiterEnabled.load(); break;
      case 19: if (!u.channelInserts[0].slots[0].plugin) put(u.channelInserts[0], 0, std::make_unique<DelayEffect>(48)); break;
      case 20: if (!u.busInserts[1].slots[0].plugin) put(u.busInserts[1], 0, std::make_unique<DelayEffect>(31)); break;
      case 21: if (!u.masterInserts.slots[0].plugin) put(u.masterInserts, 0, std::make_unique<DelayEffect>(17)); break;
      case 22: u.masterPair = u.masterPair.load() == 0 ? -1 : 0; break; // Main to No output and back
      case 23: c.pan = 1.f; c.gain = 1.4f; break;
      case 24: u.busPan[(size_t)(k % B)] = -.5f; break;
      case 25: c.rightSource = c.rightSource.load() < 0 ? 7 : -1; break; // Main mono <-> stereo source only
      }
      tB->run();
      uB->run();
      if (!sameOut(*tB, *uB, {2, 3, 10, 11}))
        return fail(__LINE__);
      mainChanged |= !sameOut(*tB, *uB, {0, 1});
    }
    if (!mainChanged || tB->peak(2) < 1e-3f || tB->peak(10) < 1e-3f)
      return fail(__LINE__);
    // A Main channel added live joins Broadcast as a silent counterpart (no input): Broadcast unchanged.
    if (!u.addChannel())
      return fail(__LINE__);
    for (int k = 0; k < 8; ++k) {
      tB->run();
      uB->run();
      if (!sameOut(*tB, *uB, {10, 11}))
        return fail(__LINE__);
    }
    // Main PDC is a latency-mode change (controlled engine restart, which also resets the Broadcast processing state).
    // It is refused while anything Broadcast is on a physical output: the Broadcast Master or a Broadcast copy
    // (P1-AUD-03: 89f7475 only checked the Master, so the restart could interrupt a transmitted copy).
    for (auto *b : {tB.get(), uB.get()})
      b->e.broadcastPair = -1;
    tB->run(2);
    uB->run(2);
    if (u.setCompensated(true))
      return fail(__LINE__); // the copy on Out 11/12 is on air
    for (auto *b : {tB.get(), uB.get()})
      b->e.broadcastCopyPair[0] = -1;
    tB->run(2);
    uB->run(2);
    if (!u.setCompensated(true))
      return fail(__LINE__);
    for (auto *b : {tB.get(), uB.get()})
      b->e.broadcastCopyPair[0] = 5, b->e.broadcastPair = 1;
    tB->run(8);
    uB->run(8);
    // An impossible Main latency plan (a Main plug-in beyond the alignment limit) silences Main only; Broadcast plays on.
    put(u.channelInserts[2], 1, std::make_unique<DelayEffect>(4000));
    put(u.channelInserts[2], 2, std::make_unique<DelayEffect>(4000));
    put(u.busInserts[u.ch[2].bus.load()], 1, std::make_unique<DelayEffect>(4000));
    uB->run(8);
    if (!u.alignmentFault.load() || uB->peak(0) != 0.f || uB->peak(2) < 1e-3f || uB->peak(10) < 1e-3f)
      return fail(__LINE__);
    testLogLine("audit isolation: 208 blocks of Main changes (26 kinds incl. Main plug-ins, bus / master racks, FX and AUX sends, DCA, AI gain, Main output) + a Main channel added live: Broadcast Master and copy samples bit-identical; Main PDC change refused while a Broadcast copy is on air; a Main alignment fault silences Main only");
  }
  // 2. Broadcast changes; Main (Out 1/2) and AUX 2 (Out 5/6) must stay bit-identical.
  {
    auto tB = newProjectBench(), uB = newProjectBench();
    if (!tB->ready || !uB->ready)
      return fail(__LINE__);
    Engine &u = uB->e;
    bool bcChanged = false;
    int extra = -1;
    const int steps = 26;
    for (int k = 0; k < steps * 8; ++k) {
      auto &c = u.broadcastChannel(k % u.channelCount());
      switch (k % steps) {
      case 0: c.broadcastGain = (float)(k % 7) / 5.f; break;
      case 1: c.broadcastMute = !c.broadcastMute.load(); break;
      case 2: c.broadcastSolo = !c.broadcastSolo.load(); break;
      case 3: c.broadcastPan = (float)((k % 5) - 2) / 2.f; break;
      case 4: c.broadcastSource = (k % routetest::ins); break; // distinct frequencies: a real source change
      case 5: c.broadcastBus = k % B; break;
      case 6: u.broadcastBusGain[(size_t)(k % B)] = .3f; break;
      case 7: u.broadcastBusMute[(size_t)(k % B)] = !u.broadcastBusMute[(size_t)(k % B)].load(); break;
      case 8: u.broadcastBusSolo[2] = !u.broadcastBusSolo[2].load(); break;
      case 9: u.broadcastMasterGain = (float)(k % 4) / 3.f; break;
      case 10: u.broadcastMasterMute = !u.broadcastMasterMute.load(); break;
      case 11: u.broadcastInputGainDb = (float)((k % 9) * 3 - 12); break;
      case 12: u.broadcastCeilingDb = -(float)(k % 3) * 3.f - 1.f; break;
      case 13: u.broadcastEqEnabled = true; u.broadcastEqGain[0] = 6.f; break;
      case 14: u.setBroadcastDynamics(true, -30.f, -24.f, 3.f); break;
      case 15: u.broadcastDelayMs = 40 * (k % 3); break;
      case 16: c.aiBroadcastGain = .6f; break;
      case 17: u.broadcastBusAiGain[(size_t)(k % B)] = .7f; break;
      case 18: u.broadcastSends.enabled = true; c.broadcastReverbSend = .5f; c.broadcastDelaySend = .3f; break;
      case 19: if (!u.broadcastBusInserts[0].slots[0].plugin) put(u.broadcastBusInserts[0], 0, std::make_unique<DelayEffect>(120)); break;
      case 20: if (!u.broadcastInserts.slots[0].plugin) put(u.broadcastInserts, 0, std::make_unique<DelayEffect>(33)); break;
      case 21: u.broadcastQualityMode = !u.broadcastQualityMode.load(); break;
      case 22: if (extra < 0) { extra = u.addBroadcastChannel("Audit BC"); if (extra >= 0) { u.broadcastChannel(extra).broadcastSource = 6; put(*u.broadcastChannel(extra).inserts, 0, std::make_unique<DelayEffect>(77)); } } else { u.removeBroadcastChannel(extra); extra = -1; } break;
      case 23: u.broadcastPair = u.broadcastPair.load() == 1 ? 6 : 1; break;
      case 24: u.destinations[0].mono = !u.destinations[0].mono.load(); u.destinations[1].trim = .5f; break;
      case 25: u.broadcastCopyPair[0] = u.broadcastCopyPair[0].load() == 5 ? -1 : 5; break;
      }
      u.serviceBroadcastInventory();
      tB->run();
      uB->run();
      if (!sameOut(*tB, *uB, {0, 1, 4, 5}))
        return fail(__LINE__);
      bcChanged |= !sameOut(*tB, *uB, {2, 3});
    }
    if (!bcChanged || tB->peak(0) < 1e-3f || tB->peak(4) < 1e-3f)
      return fail(__LINE__);
    testLogLine("audit isolation: 208 blocks of Broadcast changes (26 kinds incl. own sources, Program Master EQ / dynamics / ceiling / input gain, A/V delay, Quality mode with latency plug-ins on track / bus / master racks, Broadcast-only channel added and removed live, Broadcast Master output moves, copies): Main and AUX samples bit-identical");
  }
  return true;
}

inline bool testPhase1BroadcastPath() {
  using namespace mixiso;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  Rig rig({}, consoles());
  auto &e = *rig.e;
  e.broadcastSync.managed = true; // a new project (Main ctor with device watching)
  e.broadcastSync.mode = bcinv::Mode::AutoSync;
  juce::BigInteger all;
  all.setRange(0, 48, true);
  if (rig.openMasks(sharedType, "WING-like ASIO", "WING-like ASIO", all, all).isNotEmpty())
    return fail(__LINE__);
  // Defaults of a new project on a running device: nothing muted, no solo, nothing assigned beyond Main.
  if (e.masterMute.load() || e.broadcastMasterMute.load() || e.broadcastPair.load() != -1 || e.masterPair.load() != 0 || e.auxPair[0].load() != -1)
    return fail(__LINE__);
  // Console workflow: add a channel, then patch the microphone (input 5) to it.
  if (!e.addChannel() || e.channelCount() != 1)
    return fail(__LINE__);
  if (e.ch[0].mute.load() || e.ch[0].solo.load() || e.ch[0].broadcastMute.load() || e.ch[0].broadcastSolo.load() || std::abs(e.ch[0].broadcastGain.load() - .2511886f) > 1e-6f)
    return fail(__LINE__);
  if (e.patchChannel(0, 4, -1).isNotEmpty())
    return fail(__LINE__);
  e.serviceBroadcastInventory(); // what the UI timer does every tick
  auto mic = [](int p) { return p == 4; };
  auto pumpMic = [&](int blocks) { for (int k = 0; k < blocks; ++k) rig.device()->pump(mic); };
  pumpMic(16);
  if (rig.device()->outputPeak(0) < 1e-3f)
    return fail(__LINE__); // Main hears the microphone
  if (e.broadcastOutputPeak.load() < 1e-3f)
    return fail(__LINE__); // Broadcast processes it internally (No output) with nothing else switched on
  if (!e.setBroadcastPair(1))
    return fail(__LINE__);
  pumpMic(16);
  const auto reference = rig.device()->outputSamples(2);
  if (rig.device()->outputPeak(2) < 1e-3f || rig.device()->outputPeak(3) < 1e-3f)
    return fail(__LINE__); // stereo programme on its own pair
  if (!e.engineStatus().all.contains("Broadcast Output Active"))
    return fail(__LINE__);
  for (int a = 0; a < auxMixCount; ++a)
    if (e.auxPair[(size_t)a].load() != -1)
      return fail(__LINE__); // AUX 1 plays no part
  // Main muted, Main channel muted, Main on No output: Broadcast samples unchanged.
  e.masterMute = true;
  e.ch[0].mute = true;
  pumpMic(8);
  if (rig.device()->outputPeak(0) != 0.f || rig.device()->outputSamples(2) != reference)
    return fail(__LINE__);
  if (!e.setOutputPair(0, -1))
    return fail(__LINE__);
  pumpMic(8);
  if (rig.device()->outputPeak(0) != 0.f || rig.device()->outputSamples(2) != reference)
    return fail(__LINE__);
  // Status must follow the samples: muted Broadcast Master -> no samples and not "Active"; unavailable pair -> no samples.
  e.broadcastMasterMute = true;
  pumpMic(2);
  if (rig.device()->outputPeak(2) != 0.f || e.engineStatus().all.contains("Broadcast Output Active"))
    return fail(__LINE__);
  e.broadcastMasterMute = false;
  e.broadcastPair = 30; // beyond the 48 outputs
  pumpMic(2);
  if (e.engineStatus().all.contains("Broadcast Output Active") || !e.engineStatus().all.contains("Broadcast Output Unavailable"))
    return fail(__LINE__);
  for (int o = 0; o < 48; ++o)
    if (rig.device()->outputPeak(o) != 0.f)
      return fail(__LINE__); // nothing is moved to another physical output
  e.broadcastPair = 1;
  pumpMic(8);
  // A later re-patch on Main follows into a counterpart that still follows Main; an operator-chosen Broadcast input stays.
  if (e.patchChannel(0, 6, -1).isNotEmpty())
    return fail(__LINE__);
  e.serviceBroadcastInventory();
  if (e.ch[0].broadcastSource.load() != 6)
    return fail(__LINE__);
  e.ch[0].broadcastSource = 9; // operator override on the Broadcast strip
  if (e.patchChannel(0, 4, -1).isNotEmpty())
    return fail(__LINE__);
  e.serviceBroadcastInventory();
  if (e.ch[0].broadcastSource.load() != 9)
    return fail(__LINE__);
  testLogLine("audit broadcast path: 48 x 48 ASIO-style, channel added then patched to input 5: Main and Broadcast both carry it with no arming / feed / AUX 1; Main muted or No output leaves Broadcast samples identical; status matches samples (muted, unavailable)");
  return true;
}

inline bool testPhase1Transients() {
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  // T has the output assigned from the start; U assigns it live at the same block. U's first samples must be far below
  // T's (a ramp), not equal to them (a step to full programme level).
  auto tB = newProjectBench(), uB = newProjectBench();
  if (!tB->ready || !uB->ready)
    return fail(__LINE__);
  for (auto *b : {tB.get(), uB.get()}) {
    for (int k = 0; k < routetest::ins; ++k)
      b->amp[(size_t)k] = .3f;
    for (int c = 0; c < b->e.channelCount(); ++c)
      b->e.broadcastChannel(c).broadcastGain = 1.f;
    b->e.broadcastCopyPair[0] = -1;
  }
  Engine &e = uB->e;
  e.broadcastPair = -1;
  tB->run(200);
  uB->run(200); // U's programme runs internally at full level
  auto step = [&](int lo, int hi, float &ratio) {
    float t = 0.f, u = 0.f;
    for (int o = lo; o <= hi; ++o)
      for (int i = 0; i < 4; ++i) {
        t = std::max(t, std::abs(tB->out.getSample(o, i)));
        u = std::max(u, std::abs(uB->out.getSample(o, i)));
      }
    ratio = t > 1e-4f ? u / t : 0.f;
    return t > 1e-3f;
  };
  float ratio = 0.f;
  if (!e.setBroadcastPair(1))
    return fail(__LINE__);
  tB->run();
  uB->run();
  if (!step(2, 3, ratio))
    return fail(__LINE__);
  testLogLine("audit transients: Broadcast Master assigned live, first 4 samples at " + juce::String(100.f * ratio, 1) + "% of the already-assigned programme");
  if (ratio > .1f)
    return fail(__LINE__);
  tB->run(4);
  uB->run(4);
  if (!sameOut(*tB, *uB, {2, 3}))
    return fail(__LINE__); // full level, sample-exact, after the ramp
  // A Broadcast copy assigned live (T's copy has been on its output for 6 blocks).
  tB->e.broadcastCopyPair[0] = 5;
  tB->run(6);
  uB->run(6);
  e.broadcastCopyPair[0] = 5;
  tB->run();
  uB->run();
  if (!step(10, 11, ratio))
    return fail(__LINE__);
  testLogLine("audit transients: Broadcast copy assigned live, first 4 samples at " + juce::String(100.f * ratio, 1) + "% of the already-assigned copy");
  if (ratio > .1f)
    return fail(__LINE__);
  return true;
}

inline bool testPhase1RealtimeSafety() {
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto tB = newProjectBench(), uB = newProjectBench();
  if (!tB->ready || !uB->ready)
    return fail(__LINE__);
  Engine &u = uB->e;
  put(u.channelInserts[1], 0, std::make_unique<DelayEffect>(0));
  put(tB->e.channelInserts[1], 0, std::make_unique<DelayEffect>(0));
  tB->run(4);
  uB->run(4);
  // Steady state with both mixers running: no allocation or free inside the callback.
  long steady = 0;
  for (int k = 0; k < 64; ++k) {
    juce::AudioIODeviceCallbackContext ctx{};
    uB->out.clear();
    allocprobe::Scope probe;
    u.audioDeviceIOCallbackWithContext(uB->ip.data(), routetest::ins, uB->op.data(), routetest::outs, routetest::block, ctx);
    steady += probe.count();
  }
  // Structural edits from another thread (the message thread in the app) while this thread is the audio thread: the
  // engine applies them at block boundaries. Count audio-thread allocations and keep Main bit-identical to T.
  std::atomic<int> phase{0};
  std::atomic<bool> done{false};
  std::thread editor([&] {
    for (int r = 0; r < 6; ++r) {
      if (u.addChannel()) { // a silent Main channel (no input) and its counterpart, then removed again
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        u.removeChannel(u.channelCount() - 1);
      }
      const int bc = u.addBroadcastChannel("RT " + juce::String(r));
      if (bc >= 0)
        u.broadcastChannel(bc).broadcastSource = r % routetest::ins;
      u.serviceBroadcastInventory();
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      if (bc >= 0)
        u.removeBroadcastChannel(bc);
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      u.serviceBroadcastInventory();
      phase = r + 1;
    }
    done = true;
  });
  long during = 0;
  int blocks = 0;
  bool mainSame = true;
  while (!done.load() && blocks < 20000) {
    tB->run();
    juce::AudioIODeviceCallbackContext ctx{};
    uB->in.clear();
    for (int k = 0; k < routetest::ins; ++k)
      for (int i = 0; i < routetest::block; ++i)
        uB->in.setSample(k, i, tB->in.getSample(k, i));
    uB->out.clear();
    {
      allocprobe::Scope probe;
      u.audioDeviceIOCallbackWithContext(uB->ip.data(), routetest::ins, uB->op.data(), routetest::outs, routetest::block, ctx);
      during += probe.count();
    }
    uB->phase += routetest::block;
    mainSame &= sameOut(*tB, *uB, {0, 1, 4, 5});
    ++blocks;
    std::this_thread::sleep_for(std::chrono::microseconds(200));
  }
  editor.join();
  for (int k = 0; k < 200; ++k)
    u.serviceBroadcastInventory(), tB->run(), uB->run();
  testLogLine("audit realtime: " + juce::String(steady) + " audio-thread allocations/frees in 64 steady blocks; " + juce::String(during) + " during " + juce::String(blocks) +
              " blocks with 6 live Main channel add/remove and Broadcast channel add/remove cycles from another thread; Main " + (mainSame ? "bit-identical" : "CHANGED"));
  if (steady != 0 || during != 0 || !mainSame || phase.load() != 6)
    return fail(__LINE__);
  return true;
}

inline bool testPhase1Latency() {
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto tB = newProjectBench(3), uB = newProjectBench(3);
  if (!tB->ready || !uB->ready)
    return fail(__LINE__);
  for (auto *b : {tB.get(), uB.get()}) {
    b->amp.fill(0.f);
    b->e.broadcastPair = -1; // latency-mode changes need the Broadcast Master on No output (on-air guard)
    if (!b->e.setControlRoomPair(cr::speakerA, 7))
      return fail(__LINE__);
    b->e.monitorSource = Engine::monitorMain;
  }
  Engine &u = uB->e;
  put(u.broadcastBusInserts[0], 0, std::make_unique<DelayEffect>(2048));
  put(u.broadcastInserts, 0, std::make_unique<DelayEffect>(480));
  if (!u.setBroadcastCompensated(true))
    return fail(__LINE__);
  for (auto *b : {tB.get(), uB.get()})
    b->e.broadcastPair = 1;
  const int mainT = pdctest::arrival(*tB, 0, 0), mainU = pdctest::arrival(*uB, 0, 0), crT = pdctest::arrival(*tB, 0, 14), crU = pdctest::arrival(*uB, 0, 14);
  const int bcT = pdctest::arrival(*tB, 0, 2, 64), bcU = pdctest::arrival(*uB, 0, 2, 64);
  testLogLine("audit latency (simulated, samples after the impulse at " + juce::String(pdctest::impulseAt) + "): Main " + juce::String(mainT) + " / " + juce::String(mainU) + ", Control Room (Main) " +
              juce::String(crT) + " / " + juce::String(crU) + ", Broadcast " + juce::String(bcT) + " low latency / " + juce::String(bcU) + " with 2528 samples of Broadcast plug-in latency");
  if (mainT != pdctest::impulseAt || mainU != mainT || crU != crT || bcT < 0 || bcU <= bcT)
    return fail(__LINE__);
  return true;
}

// ---- P1-AUD-06: structural edits while the audio driver stalls ----
// The test can be built against the pre-correction engine (bcfb7ca) by defining PULSE_P1AUD06_OLD_ENGINE above the
// include: testPhase1StructuralStall then uses only the old public API and reproduces the unsafe 400 ms fallback
// (the edit ran on the message thread while a callback was still inside the mixer).
namespace p1audit {
// An insert that can hold the audio callback inside a block: stallMs once (a driver / plug-in stall), or dwellUs on
// every block (to widen the window in which a concurrent edit would be seen). probe() reads the engine's channel list
// from inside the callback; a different value before and after the wait means the list changed while a callback was
// running, which is exactly what must never happen.
class StallEffect final : public routetest::TestEffect {
public:
  std::function<int()> probe;
  std::atomic<int> stallMs{0}, dwellUs{0}, before{-1}, after{-1}, stalls{0}, torn{0};
  std::atomic<bool> inside{false};
  StallEffect() : TestEffect(BusesProperties().withInput("In", juce::AudioChannelSet::stereo()).withOutput("Out", juce::AudioChannelSet::stereo())) {}
  const juce::String getName() const override { return "Test stall"; }
  void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override {
    const int ms = stallMs.exchange(0), dwell = dwellUs.load();
    if (ms <= 0 && dwell <= 0)
      return;
    const int b = probe ? probe() : -1;
    if (ms > 0) {
      before = b;
      inside = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    } else
      std::this_thread::sleep_for(std::chrono::microseconds(dwell));
    const int a = probe ? probe() : -1;
    if (a != b)
      ++torn;
    if (ms > 0) {
      after = a;
      inside = false;
      ++stalls;
    }
  }
  void fillInPluginDescription(juce::PluginDescription &d) const override {
    d.name = getName();
    d.pluginFormatName = "Synthetic Routing Test";
    d.fileOrIdentifier = "pulse-test-stall";
    d.uniqueId = 86;
    d.numInputChannels = 2;
    d.numOutputChannels = 2;
  }
};
// The driver's callback thread: calls the bench every ~2 ms. paused = the driver stops calling (a stall outside the
// callback); idle confirms no callback is in progress.
struct DriverThread {
  Bench &b;
  std::atomic<bool> quit{false}, paused{false}, idle{false};
  std::atomic<long> blocks{0}, allocations{0};
  std::thread t;
  explicit DriverThread(Bench &bench) : b(bench), t([this] { loop(); }) {}
  ~DriverThread() {
    quit = true;
    t.join();
  }
  void loop() {
    while (!quit.load()) {
      if (paused.load()) {
        idle = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        continue;
      }
      idle = false;
      {
        allocprobe::Scope probe;
        b.run();
        allocations += probe.count();
      }
      ++blocks;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
  void pause() {
    paused = true;
    idle = false;
    while (!idle.load())
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  bool waitBlocks(long n) {
    const long target = blocks.load() + n;
    for (int k = 0; k < 4000 && blocks.load() < target; ++k)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return blocks.load() >= target;
  }
};
inline bool waitUntil(const std::function<bool()> &ready, int ms) {
  for (int k = 0; k < ms; ++k) {
    if (ready())
      return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return ready();
}
inline double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
inline bool audible(const Bench &b, int o) {
  float p = 0.f;
  for (int i = 0; i < routetest::block; ++i) {
    const float x = b.out.getSample(o, i);
    if (!std::isfinite(x))
      return false;
    p = std::max(p, std::abs(x));
  }
  return p > 1.0e-4f;
}
inline StallEffect *addStall(Engine &e) {
  auto stall = std::make_unique<StallEffect>();
  auto *raw = stall.get();
  raw->probe = [&e] { return e.channelCount(); };
  put(e.channelInserts[0], 0, std::move(stall));
  return raw;
}
} // namespace p1audit

// testPhase1StructuralStall - the callback is stuck inside a block for 700 ms (longer than the 400 ms hand-off) while
// a Main channel is added, then while one is removed. The channel list must not change while that callback runs.
// Run twice: as in the app (audio started, the edit is posted to the audio thread and, before the correction, run on the
// message thread after 400 ms) and with the device just reported stopped while its last callback is still running
// (before the correction the edit ran at once). Before the correction both overlapped the running callback.
inline bool testPhase1StructuralStall() {
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  bool ok = true;
  for (const bool appStarted : {true, false}) {
    auto b = newProjectBench();
    if (!b->ready)
      return fail(__LINE__);
    Engine &e = b->e;
    e.started = appStarted;   // as after startAudio(): edits go through the block-boundary hand-off
    auto *stall = addStall(e);
    b->run(4);
    const int start = e.channelCount();
    bool added = false, removed = false;
    int addBefore = -1, addAfter = -1, removeBefore = -1, removeAfter = -1;
    double addMs = 0, removeMs = 0;
    {
      DriverThread driver(*b);
      if (!driver.waitBlocks(8))
        return fail(__LINE__);
      stall->stallMs = 700;
      if (!waitUntil([&] { return stall->inside.load(); }, 2000))
        return fail(__LINE__);
      double t0 = nowMs();
      added = e.addChannel();
      addMs = nowMs() - t0;
      waitUntil([&] { return stall->stalls.load() >= 1; }, 3000);
      addBefore = stall->before.load();
      addAfter = stall->after.load();
      driver.waitBlocks(8);
      stall->stallMs = 700;
      if (!waitUntil([&] { return stall->inside.load(); }, 2000))
        return fail(__LINE__);
      t0 = nowMs();
      removed = e.removeChannel(e.channelCount() - 1);
      removeMs = nowMs() - t0;
      waitUntil([&] { return stall->stalls.load() >= 2; }, 3000);
      removeBefore = stall->before.load();
      removeAfter = stall->after.load();
      driver.waitBlocks(8);
    }
    e.started = false;
    testLogLine("audit P1-AUD-06 stall (" + juce::String(appStarted ? "audio started, 400 ms hand-off path" : "device reported stopped, last callback still running") +
                "): callback stuck 700 ms; addChannel " + (added ? "applied" : "refused") + " after " + juce::String(addMs, 0) + " ms, channel list inside the stuck callback " +
                juce::String(addBefore) + " -> " + juce::String(addAfter) + "; removeChannel " + (removed ? "applied" : "refused") + " after " + juce::String(removeMs, 0) +
                " ms, " + juce::String(removeBefore) + " -> " + juce::String(removeAfter) + "; edits overlapping a callback: " + juce::String(stall->torn.load()));
    if (stall->torn.load() != 0 || addBefore != addAfter || removeBefore != removeAfter)
      ok = fail(__LINE__);   // a structural edit ran while the audio callback was inside the mixer
    else if (!added || !removed || e.channelCount() != start)
      ok = fail(__LINE__);
  }
  return ok;
}

// testPhase1StructuralRecovery - the rest of P1-AUD-06: a callback stuck past the 2 s give-up (edits refused with an
// accurate message, nothing changed, edits work again after recovery); a callback arriving while an edit holds the
// gate (one silent block, nothing read, no allocation); the driver stopping and resuming around the 400 ms hand-off
// while Main channels are added and deleted (Auto Sync counterparts, Broadcast-only channels, Main and Broadcast
// audio, no callback restart).
inline bool testPhase1StructuralRecovery() {
#if defined(PULSE_P1AUD06_OLD_ENGINE)
  testLogLine("audit P1-AUD-06 recovery: skipped (built against the pre-correction engine)");
  return true;
#else
  using namespace p1audit;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto b = newProjectBench();
  if (!b->ready)
    return fail(__LINE__);
  Engine &e = b->e;
  e.started = true;   // as in the app after startAudio()
  struct Stop {
    Engine &e;
    ~Stop() { e.started = false; }
  } stop{e};
  auto *stall = addStall(e);
  b->run(4);
  auto *device = e.devices.getCurrentAudioDevice();
  const auto stops = e.deviceStopSerial.load();
  const int start = e.channelCount(), startBroadcast = e.broadcastChannelCount();
  juce::String addError, removeError, insertError;
  double refusedMs = 0;
  bool addRefused = false, removeRefused = false, insertRefused = false, keptCounterpart = false, editingCleared = false;
  {
    DriverThread driver(*b);
    if (!driver.waitBlocks(8))
      return fail(__LINE__);
    // 1. Stuck past the give-up: add refused, nothing changed.
    stall->stallMs = 2400;
    if (!waitUntil([&] { return stall->inside.load(); }, 2000))
      return fail(__LINE__);
    const double t0 = nowMs();
    addRefused = !e.addChannel();
    refusedMs = nowMs() - t0;
    addError = e.structuralEditError;
    addRefused &= e.channelCount() == start && e.broadcastChannelCount() == startBroadcast;
    waitUntil([&] { return stall->stalls.load() >= 1; }, 4000);
    driver.waitBlocks(8);
    // 2. Delete refused: the Main channel and its Broadcast counterpart are untouched.
    stall->stallMs = 2400;
    if (!waitUntil([&] { return stall->inside.load(); }, 2000))
      return fail(__LINE__);
    const int last = e.channelCount() - 1;
    removeRefused = !e.removeChannel(last);
    removeError = e.structuralEditError;
    removeRefused &= e.channelCount() == start && !e.ch[last].removing.load();
    keptCounterpart = e.broadcastVisible(last);
    waitUntil([&] { return stall->stalls.load() >= 2; }, 4000);
    driver.waitBlocks(8);
    // 3. Insert reorder on bus 1 refused; the rack is back in the signal path.
    stall->stallMs = 2400;
    if (!waitUntil([&] { return stall->inside.load(); }, 2000))
      return fail(__LINE__);
    const int busRack = e.channelCount();
    insertRefused = !e.reorderInsert(busRack, 0, 1);
    insertError = e.structuralEditError;
    editingCleared = !e.busInserts[0].editing.load();
    waitUntil([&] { return stall->stalls.load() >= 3; }, 4000);
    driver.waitBlocks(8);
  }
  testLogLine("audit P1-AUD-06 give-up: callback stuck 2400 ms; addChannel " + juce::String(addRefused ? "refused" : "APPLIED") + " after " + juce::String(refusedMs, 0) +
              " ms (\"" + addError + "\"); removeChannel " + (removeRefused ? "refused" : "APPLIED") + ", counterpart " + (keptCounterpart ? "kept" : "LOST") +
              "; reorderInsert " + (insertRefused ? "refused" : "APPLIED") + ", rack " + (editingCleared ? "back in path" : "STILL BYPASSED"));
  if (!addRefused || !removeRefused || !insertRefused || !keptCounterpart || !editingCleared)
    return fail(__LINE__);
  if (refusedMs < Engine::blockOpGiveUpMs - 50 || refusedMs > Engine::blockOpGiveUpMs + 500)
    return fail(__LINE__);
  if (!addError.contains("not responding") || !addError.contains("Nothing was changed") || !removeError.contains("not responding") || !insertError.contains("not responding"))
    return fail(__LINE__);

  // 4. A callback that arrives while an edit holds the gate outputs one silent block, reads nothing, allocates nothing.
  {
    const auto gatedBefore = e.gatedBlocks.load();
    e.callbackGate = true;
    for (int o = 0; o < routetest::outs; ++o)
      for (int i = 0; i < routetest::block; ++i)
        b->out.setSample(o, i, .5f);
    juce::AudioIODeviceCallbackContext ctx{};
    long allocations = 0;
    {
      allocprobe::Scope probe;
      e.audioDeviceIOCallbackWithContext(b->ip.data(), routetest::ins, b->op.data(), routetest::outs, routetest::block, ctx);
      allocations = probe.count();
    }
    bool silent = true;
    for (int o = 0; o < routetest::outs; ++o)
      silent &= b->silent(o);
    const bool counted = e.gatedBlocks.load() == gatedBefore + 1, stillHeld = e.callbackGate.load();
    e.callbackGate = false;
    b->run(2);
    const bool resumed = audible(*b, 0) && audible(*b, 2);
    testLogLine("audit P1-AUD-06 gate: callback during an edit -> " + juce::String(silent ? "silent block" : "OUTPUT WRITTEN") + ", " + juce::String(allocations) +
                " allocations, gate " + (stillHeld ? "left with the editor" : "TAKEN") + ", next blocks " + (resumed ? "Main and Broadcast audible" : "SILENT"));
    if (!silent || allocations != 0 || !counted || !stillHeld || !resumed)
      return fail(__LINE__);
  }

  // 5. The driver stops calling and resumes around the hand-off (380..875 ms) while Main channels are added and deleted
  //    and Broadcast-only channels come and go. Every edit applies once, never under a running callback.
  stall->dwellUs = 1500;
  int applied = 0, counterparts = 0, broadcastOnly = 0;
  long driverAllocations = 0;
  bool countsRight = true;
  {
    DriverThread driver(*b);
    if (!driver.waitBlocks(8))
      return fail(__LINE__);
    for (int k = 0; k < 12; ++k) {
      driver.pause();
      const int delay = 380 + 45 * k;
      std::thread resume([&driver, delay] {
        std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        driver.paused = false;
      });
      const int count = e.channelCount();
      if (k % 2 == 0) {
        if (e.addChannel()) {
          ++applied;
          const int m = e.channelCount() - 1;
          if (e.broadcastVisible(m) && !e.ch[m].broadcastMute.load() && std::abs(e.ch[m].broadcastGain.load() - e.broadcastSync.newGain) < 1.0e-6f)
            ++counterparts;
          e.patchChannel(m, k % routetest::ins, -1);
          countsRight &= e.channelCount() == count + 1;
        }
      } else {
        if (e.removeChannel(e.channelCount() - 1)) {
          ++applied;
          countsRight &= e.channelCount() == count - 1;
        }
      }
      const int bc = e.addBroadcastChannel("Stall " + juce::String(k));
      if (bc >= 0) {
        e.broadcastChannel(bc).broadcastSource = k % routetest::ins;
        ++broadcastOnly;
      }
      e.serviceBroadcastInventory();
      resume.join();
      driver.waitBlocks(4);
      if (bc >= 0)
        e.removeBroadcastChannel(bc);
      e.serviceBroadcastInventory();
    }
    driver.waitBlocks(16);
    driverAllocations = driver.allocations.load();
  }
  stall->dwellUs = 0;
  for (int k = 0; k < 200; ++k)
    e.serviceBroadcastInventory(), b->run();
  const bool mainOn = audible(*b, 0) && audible(*b, 1), broadcastOn = audible(*b, 2) && audible(*b, 3);
  const bool sameDevice = e.devices.getCurrentAudioDevice() == device && device->isPlaying() && e.deviceStopSerial.load() == stops;
  testLogLine("audit P1-AUD-06 recovery: 12 driver stops resumed at 380..875 ms during Main add/delete; " + juce::String(applied) + "/12 applied, " +
              juce::String(counterparts) + "/6 Auto Sync counterparts unmuted at -12 dB, " + juce::String(broadcastOnly) + " Broadcast-only channels, edits overlapping a callback: " +
              juce::String(stall->torn.load()) + ", gated blocks " + juce::String((juce::int64)e.gatedBlocks.load()) + ", audio-thread allocations " + juce::String(driverAllocations) +
              ", Main " + (mainOn ? "audible" : "SILENT") + ", Broadcast " + (broadcastOn ? "audible" : "SILENT") + ", callback " + (sameDevice ? "never restarted" : "RESTARTED"));
  if (applied != 12 || counterparts != 6 || broadcastOnly != 12 || !countsRight || e.channelCount() != start)
    return fail(__LINE__);
  if (stall->torn.load() != 0 || driverAllocations != 0 || !mainOn || !broadcastOn || !sameDevice)
    return fail(__LINE__);
  return true;
#endif
}
} // namespace pulse
