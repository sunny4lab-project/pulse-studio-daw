#pragma once
// Phase 1 corrective (P1-ARCH-01): Main and Broadcast are two independent mixers that share only the driver and the
// engine. These checks run through virtual devices (DeviceChannelTests.h), so every result here is SIMULATED; the
// physical checks are listed in docs/HARDWARE_ACCEPTANCE.md.
//
//  1. 16, 32, 48 and 64-channel consoles (and a 48 x 48 WING-like ASIO layout): Auto Sync creates one unmuted -12 dB
//     counterpart per Main channel with its own dry input; both mixers reach their own outputs with no arming,
//     feed switch or LIVE mode; Main-only, Broadcast-only and simultaneous operation; No output on both masters
//     keeps both processing internally.
//  2. Signal isolation: two engines in lockstep; every Main change on one leaves the Broadcast output samples
//     bit-identical, and every Broadcast change leaves the Main output samples bit-identical.
//  3. Independent master mutes, output conflict protection, accurate status text.
//  4. Mono and stereo sources, Broadcast channel create / delete / rename / reorder without touching Main.
//  5. Disconnect and reconnect keep the explicit assignments; a new engine assigns nothing physical on its own.
//  6. Legacy project migration (AUX 1 -> Broadcast Master, unused default AUX outputs released, notes), the new
//     project layout round trip, and routing snapshot v1 -> v2.
#include "DeviceChannelTests.h"
#include "OutputProject.h"
#include "AdvancedRouting.h"

namespace pulse {
namespace mixiso {
using namespace devtest;
inline std::vector<Spec> consoles() {
  return {{"Console 16", 16, 16, {}}, {"Console 32", 32, 32, {}}, {"Console 48", 48, 48, {}}, {"Console 64", 64, 64, {}}, {"WING-like ASIO", 48, 48, {}}};
}
inline juce::String consoleName(int n) { return "Console " + juce::String(n); }
// A managed Auto Sync engine (as a new project) with n mono Main channels on inputs 1..n.
inline bool build(Rig &rig, const juce::String &device, int n) {
  auto &e = *rig.e;
  e.broadcastSync.managed = true;
  e.broadcastSync.mode = pulse::bcinv::Mode::AutoSync;
  std::vector<int> sources;
  for (int i = 0; i < n; ++i)
    sources.push_back(i);
  if (!e.addChannels(sources) || e.channelCount() != n)
    return false;
  juce::BigInteger all;
  all.setRange(0, n, true);
  return rig.openMasks(sharedType, device, device, all, all).isEmpty();
}
// Each input gets its own frequency so a wrong source shows up as a different signal.
inline void pump(Rig &rig, int blocks = 1) {
  for (int k = 0; k < blocks; ++k)
    rig.device()->pump([](int) { return true; });
}
inline bool samePhysical(Rig &a, Rig &b, std::initializer_list<int> outs) {
  for (int o : outs) {
    const auto x = a.device()->outputSamples(o), y = b.device()->outputSamples(o);
    if (x.empty() || x != y)
      return false;
  }
  return true;
}
inline float peakOf(Rig &r, int o) { return r.device()->outputPeak(o); }
} // namespace mixiso

inline bool testIndependentMixers() {
  using namespace mixiso;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("independent mixers: " + s); };

  // 1. Channel-count matrix and the WING-like layout.
  for (const auto &device : juce::StringArray{"Console 16", "Console 32", "Console 48", "Console 64", "WING-like ASIO"}) {
    Rig rig({}, consoles());
    auto &e = *rig.e;
    const int n = device.startsWith("WING") ? 48 : device.fromLastOccurrenceOf(" ", false, false).getIntValue();
    if (!build(rig, device, n))
      return fail(__LINE__);
    // New-project defaults: nothing assigned physically beyond Main, nothing muted, no solo.
    if (e.masterPair.load() != 0 || e.broadcastPair.load() != -1 || e.masterMute.load() || e.broadcastMasterMute.load())
      return fail(__LINE__);
    for (auto &a : e.auxPair)
      if (a.load() != -1)
        return fail(__LINE__);
    if ((int)e.broadcastRows().size() != n || !e.enabled.load())
      return fail(__LINE__);
    for (int i = 0; i < n; ++i) {
      const auto &c = e.ch[i];
      if (c.mute.load() || c.solo.load() || c.broadcastMute.load() || c.broadcastSolo.load() || std::abs(c.broadcastGain.load() - .2511886f) > 1e-6f ||
          c.broadcastSource.load() != i || c.broadcastRightSource.load() != -1)
        return fail(__LINE__);
    }
    // Broadcast Master on No output: it already processes (meters, loudness) with nothing written physically.
    pump(rig, 8);
    if (e.broadcastOutputPeak.load() < .001f || e.masterLeft.load() < .001f || peakOf(rig, 2) != 0.f || peakOf(rig, 3) != 0.f || peakOf(rig, 0) < .001f)
      return fail(__LINE__);
    if (!e.engineStatus().all.contains("Broadcast: No output (internal)"))
      return fail(__LINE__);
    // Simultaneous: assign the Broadcast Master. No arming, no feed switch: the next block carries it.
    if (!e.setBroadcastPair(1))
      return fail(__LINE__);
    pump(rig, 8);
    const float mainRef = peakOf(rig, 0), bcRef = peakOf(rig, 2);
    if (mainRef < .001f || bcRef < .001f || !e.broadcastAvailable.load() || !e.engineStatus().all.contains("Broadcast Output Active"))
      return fail(__LINE__);
    for (int o = 4; o < n; ++o)
      if (peakOf(rig, o) != 0.f)
        return fail(__LINE__); // unassigned outputs stay silent
    // Broadcast-only: Main on No output keeps mixing internally; its outputs go silent; Broadcast is unchanged.
    if (!e.setOutputPair(0, -1))
      return fail(__LINE__);
    pump(rig, 8);
    if (peakOf(rig, 0) != 0.f || peakOf(rig, 1) != 0.f || e.masterLeft.load() < .001f || std::abs(peakOf(rig, 2) - bcRef) > 1e-6f)
      return fail(__LINE__);
    // Main-only: Broadcast Master back to No output, Main back on 1/2.
    if (!e.setOutputPair(0, 0) || !e.setBroadcastPair(-1))
      return fail(__LINE__);
    pump(rig, 8);
    if (std::abs(peakOf(rig, 0) - mainRef) > 1e-6f || peakOf(rig, 2) != 0.f || e.broadcastOutputPeak.load() < .001f)
      return fail(__LINE__);
    // Both masters on No output: every physical output silent, both mixers still processing.
    if (!e.setOutputPair(0, -1))
      return fail(__LINE__);
    pump(rig, 8);
    for (int o = 0; o < n; ++o)
      if (peakOf(rig, o) != 0.f)
        return fail(__LINE__);
    if (e.masterLeft.load() < .001f || e.broadcastOutputPeak.load() < .001f)
      return fail(__LINE__);
    log(device + ": " + juce::String(n) + " Main channels, " + juce::String((int)e.broadcastRows().size()) +
        " Auto Sync counterparts unmuted at -12 dB on their own inputs; Main-only, Broadcast-only, simultaneous and No output/No output all correct (simulated)");
  }

  // 2. Signal isolation in lockstep (32 channels): Main changes never touch Broadcast samples, and the reverse.
  {
    Rig rt({}, consoles()), ru({}, consoles());
    if (!build(rt, "Console 32", 32) || !build(ru, "Console 32", 32))
      return fail(__LINE__);
    Engine &t = *rt.e, &u = *ru.e;
    for (auto *x : {&t, &u}) {
      if (!x->setBroadcastPair(1))
        return fail(__LINE__);
      x->broadcastLimiter.prepare();
    }
    int blocks = 0;
    for (int k = 0; k < 160; ++k, ++blocks) {
      auto &c = u.ch[(size_t)(k % 32)];
      switch (k % 10) {
      case 0: c.gain = (float)(k % 7) / 6.f; break;
      case 1: c.mute = !c.mute.load(); break;
      case 2: c.pan = (float)((k % 5) - 2) / 2.f; break;
      case 3: c.eqGain[1] = (float)((k % 9) - 4) * 3.f; break;
      case 4: u.master = (float)(k % 4) / 3.f; break;
      case 5: u.masterMute = !u.masterMute.load(); break;
      case 6: c.solo = !c.solo.load(); break;
      case 7: u.busGain[(size_t)(k % 4)] = .3f; break;
      case 8: c.trimDb = (float)(k % 6); break;
      case 9: u.limiterEnabled = !u.limiterEnabled.load(); break;
      }
      pump(rt);
      pump(ru);
      if (!samePhysical(rt, ru, {2, 3}))
        return fail(__LINE__);
    }
    if (peakOf(rt, 2) < .001f)
      return fail(__LINE__);
    log("isolation: " + juce::String(blocks) + " blocks of Main changes (fader, mute, pan, EQ, solo, bus, trim, Main Master fader/mute/limiter): Broadcast output samples bit-identical");
  }
  {
    // Reverse direction on a fresh pair of engines: only Broadcast changes on U.
    Rig rt({}, consoles()), ru({}, consoles());
    if (!build(rt, "Console 32", 32) || !build(ru, "Console 32", 32))
      return fail(__LINE__);
    Engine &t = *rt.e, &u = *ru.e;
    for (auto *x : {&t, &u}) {
      if (!x->setBroadcastPair(1))
        return fail(__LINE__);
      x->broadcastLimiter.prepare();
    }
    int blocks = 0;
    for (int k = 0; k < 160; ++k, ++blocks) {
      auto &c = u.ch[(size_t)(k % 32)];
      switch (k % 8) {
      case 0: c.broadcastGain = (float)(k % 7) / 6.f; break;
      case 1: c.broadcastMute = !c.broadcastMute.load(); break;
      case 2: c.broadcastPan = (float)((k % 5) - 2) / 2.f; break;
      case 3: c.broadcastSolo = !c.broadcastSolo.load(); break;
      case 4: u.broadcastMasterGain = (float)(k % 4) / 3.f; break;
      case 5: u.broadcastMasterMute = !u.broadcastMasterMute.load(); break;
      case 6: c.broadcastSource = (k % 32); break;
      case 7: u.broadcastBusGain[(size_t)(k % 4)] = .4f; break;
      }
      pump(rt);
      pump(ru);
      if (!samePhysical(rt, ru, {0, 1}))
        return fail(__LINE__);
    }
    log("isolation: " + juce::String(blocks) + " blocks of Broadcast changes (fader, mute, pan, solo, source, bus, Broadcast Master fader/mute): Main output samples bit-identical");
  }

  // 3. Independent master mutes, conflicts, status.
  {
    Rig rig({}, consoles());
    auto &e = *rig.e;
    if (!build(rig, "Console 16", 16) || !e.setBroadcastPair(1))
      return fail(__LINE__);
    pump(rig, 8);
    const float mainRef = peakOf(rig, 0), bcRef = peakOf(rig, 2);
    e.masterMute = true;
    pump(rig, 4);
    if (peakOf(rig, 0) != 0.f || std::abs(peakOf(rig, 2) - bcRef) > 1e-6f)
      return fail(__LINE__);
    e.masterMute = false;
    e.broadcastMasterMute = true;
    pump(rig, 4);
    if (std::abs(peakOf(rig, 0) - mainRef) > 1e-6f || peakOf(rig, 2) != 0.f || !e.engineStatus().all.contains("Broadcast Master Muted"))
      return fail(__LINE__);
    e.broadcastMasterMute = false;
    if (e.setBroadcastPair(0) || e.setOutputPair(0, 1) || e.setOutputPair(1, 1) || e.setBroadcastCopyPair(0, 1) || e.setControlRoomPair(pulse::cr::speakerA, 1))
      return fail(__LINE__); // nothing can share the Broadcast Master's pair, and it cannot take Main's
    if (!e.outputRouteRefusal(0, 1).contains("Broadcast Master") || !e.outputRouteRefusal(Engine::broadcastLogical, 0).contains("Main"))
      return fail(__LINE__);
    if (e.setBroadcastPair(16) || e.broadcastPair.load() != 1)
      return fail(__LINE__); // not on the device
    // A pair that disappears from the device is reported, not silently re-routed.
    e.broadcastPair = 9; // past the 16 outputs, as a project from a bigger console would load
    pump(rig, 2);
    if (e.broadcastAvailable.load() || !e.engineStatus().all.contains("Broadcast Output Unavailable") || e.broadcastPair.load() != 9)
      return fail(__LINE__);
    e.broadcastPair = 1;
    log("master mutes independent; Broadcast Master pair conflicts refused with the holder named; a missing pair is reported as unavailable and kept");
  }

  // 4. Mono and stereo sources; Broadcast channel operations never touch Main.
  {
    Rig rig({}, consoles());
    auto &e = *rig.e;
    e.broadcastSync.managed = true;
    e.broadcastSync.mode = pulse::bcinv::Mode::Independent;
    juce::BigInteger all;
    all.setRange(0, 16, true);
    if (!e.addChannels({0, 2}) || rig.openMasks(sharedType, "Console 16", "Console 16", all, all).isNotEmpty())
      return fail(__LINE__);
    if (e.patchChannel(1, 2, 3).isNotEmpty() || !e.broadcastRows().empty())
      return fail(__LINE__);
    if (e.setBroadcastSyncMode(pulse::bcinv::Mode::AutoSync) != 2)
      return fail(__LINE__); // switching Auto Sync on creates the counterparts
    if (e.ch[0].broadcastSource.load() != 0 || e.ch[0].broadcastRightSource.load() != -1 || e.ch[1].broadcastSource.load() != 2 || e.ch[1].broadcastRightSource.load() != 3)
      return fail(__LINE__); // mono stays mono, stereo stays stereo
    if (e.syncBroadcastNow() != 0)
      return fail(__LINE__); // no duplicates
    if (!e.setBroadcastPair(1))
      return fail(__LINE__);
    pump(rig, 8);
    if (peakOf(rig, 2) < .001f || peakOf(rig, 3) < .001f)
      return fail(__LINE__);
    const auto mainBefore = std::make_tuple(e.channelCount(), e.ch[0].gain.load(), e.ch[0].mute.load(), e.ch[0].source.load(), e.ch[1].source.load());
    const int extra = e.addBroadcastChannel("Host mic");
    if (extra < 0 || e.channelCount() != 2 || e.broadcastChannel(extra).broadcastMute.load() || !e.isIndependentBroadcast(extra))
      return fail(__LINE__);
    if (!e.removeBroadcastChannel(0))
      return fail(__LINE__); // the counterpart of Main channel 1
    if (std::make_tuple(e.channelCount(), e.ch[0].gain.load(), e.ch[0].mute.load(), e.ch[0].source.load(), e.ch[1].source.load()) != mainBefore)
      return fail(__LINE__); // Main untouched
    if (e.broadcastRows().size() != 2 || e.syncBroadcastNow() != 0)
      return fail(__LINE__); // a counterpart removed by the operator is not recreated
    pump(rig, 8);
    log("mono/stereo counterparts keep their width; adding and deleting Broadcast channels leaves Main unchanged; no duplicates");
  }

  // 5. Disconnect / reconnect, and no automatic physical assignment on a new engine.
  {
    Rig rig({}, consoles());
    auto &e = *rig.e;
    if (!build(rig, "Console 16", 16) || !e.setBroadcastPair(3) || !e.setOutputPair(2, 5))
      return fail(__LINE__);
    pump(rig, 8);
    if (peakOf(rig, 6) < .001f)
      return fail(__LINE__);
    e.devices.closeAudioDevice();
    if (e.broadcastPair.load() != 3 || e.auxPair[1].load() != 5 || e.broadcastAvailable.load())
      return fail(__LINE__);
    juce::BigInteger all;
    all.setRange(0, 16, true);
    if (rig.openMasks(sharedType, "Console 16", "Console 16", all, all).isNotEmpty())
      return fail(__LINE__);
    pump(rig, 8);
    if (e.broadcastPair.load() != 3 || peakOf(rig, 6) < .001f || peakOf(rig, 2) != 0.f || !e.broadcastAvailable.load())
      return fail(__LINE__); // the Broadcast Master resumes on its saved pair, nothing else is written
    Rig fresh({}, consoles());
    if (!build(fresh, "Console 64", 64))
      return fail(__LINE__);
    if (fresh.e->broadcastPair.load() != -1 || fresh.e->auxPair[0].load() != -1 || fresh.e->broadcastCopyPair[0].load() != -1)
      return fail(__LINE__);
    pump(fresh, 4);
    for (int o = 2; o < 64; ++o)
      if (peakOf(fresh, o) != 0.f)
        return fail(__LINE__);
    log("reconnect keeps the explicit assignments and resumes them; a new engine on a 64-output console writes only Main");
  }

  // 6. Project migration and recall; routing snapshot v1 -> v2.
  {
    auto own = std::make_unique<Engine>();
    Engine &e = *own;
    juce::XmlElement legacy("PulseProject");
    legacy.setAttribute("version", 16);
    legacy.setAttribute("masterPair", 0);
    legacy.setAttribute("auxPair0", 1);
    legacy.setAttribute("auxPair1", 2);
    legacy.setAttribute("auxPair2", 6);
    legacy.setAttribute("auxGain0", .5);
    legacy.setAttribute("auxSend3_2", .7); // AUX 3 has a send: it keeps its pair
    const auto notes = OutputProject::load(e, legacy);
    if (e.broadcastPair.load() != 1 || std::abs(e.broadcastMasterGain.load() - .5f) > 1e-6f || e.broadcastMasterMute.load() || e.auxPair[0].load() != -1 || e.auxPair[1].load() != -1 ||
        e.auxPair[2].load() != 6)
      return fail(__LINE__);
    if (notes.size() < 2 || !notes[0].contains("Broadcast Master") || !notes.joinIntoString(" ").contains("AUX 2 had no sends"))
      return fail(__LINE__);
    e.broadcastMasterMute = true;
    e.broadcastCopyPair[0] = 7;
    juce::XmlElement saved("PulseProject");
    OutputProject::save(e, saved);
    auto back = std::make_unique<Engine>();
    const auto none = OutputProject::load(*back, saved);
    if (!none.isEmpty() || back->broadcastPair.load() != 1 || !back->broadcastMasterMute.load() || back->auxPair[2].load() != 6 || back->auxPair[1].load() != -1 ||
        back->broadcastCopyPair[0].load() != 7 || std::abs(back->broadcastMasterGain.load() - .5f) > 1e-6f)
      return fail(__LINE__);
    juce::XmlElement clash("PulseProject");
    clash.setAttribute("masterPair", 1);
    clash.setAttribute("auxPair0", 1);
    auto c = std::make_unique<Engine>();
    const auto clashNotes = OutputProject::load(*c, clash);
    if (c->broadcastPair.load() != -1 || !clashNotes.joinIntoString(" ").contains("collided with Main"))
      return fail(__LINE__);
    // Routing snapshot: a v1 text (AUX 1 = Broadcast) built from the v2 encode of the same routes.
    pulse::routing::Snapshot s;
    s.masterPair = 0;
    s.broadcastPair = 1;
    s.auxPair[1] = 2;
    std::string text = pulse::routing::encode(s, pulse::auxMixCount, Engine::broadcastCopyCount);
    if (text.rfind("v2|0,-1,2,-1,-1,-1,1|", 0) != 0)
      return fail(__LINE__);
    std::string old = "v1|0,1,2,-1,-1,-1|" + text.substr(text.find('|', 3) + 1);
    pulse::routing::Snapshot d;
    if (!pulse::routing::decode(old, pulse::auxMixCount, Engine::broadcastCopyCount, 64, d) || d.broadcastPair != 1 || d.auxPair[0] != -1 || d.auxPair[1] != 2 || !(d == s))
      return fail(__LINE__);
    log("legacy project: AUX 1 on Out 3/4 at -6 dB became the Broadcast Master (same pair and level), unused AUX 2 default released, AUX 3 with sends kept, " +
        juce::String(notes.size()) + " notes; new layout round trip exact; Main/Broadcast collision dropped with a note; routing snapshot v1 migrates to v2");
  }
  return true;
}
} // namespace pulse
