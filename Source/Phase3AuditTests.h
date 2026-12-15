#pragma once
// Phase 3 independent corrective audit (P3A-xx in FEEDBACK_TRACEABILITY.md): targeted regression groups for every
// limitation corrected on audit/phase3-independent. Devices are the virtual drivers of DeviceChannelTests.h pumped
// through the real AudioDeviceManager -> Engine callback; the instrument is the synthetic TestSynth. Nothing here is
// a hardware result.
#include "Phase3Tests.h"
#include "LiveInstrumentTests.h"
#include "SourceId.h"

namespace pulse {
namespace p3atest {
using namespace devtest;
// Loads the synthetic instrument into rack slot `slot`; it plays a constant 0.25 while `held` has a note.
inline TestSynth *loadSynth(Engine &e, int slot) {
  auto owned = std::make_unique<TestSynth>();
  auto *synth = owned.get();
  juce::PluginDescription d;
  synth->fillInPluginDescription(d);
  if (e.instrumentSlot(slot).adopt(std::move(owned), d).isNotEmpty())
    return nullptr;
  return synth;
}
inline bool patchStrip(Engine &e, int c, int left, int right) {
  while (e.channelCount() <= c)
    if (!e.addChannel())
      return false;
  auto &x = e.ch[(size_t)c];
  x.rightSource = -1;
  x.source = left;
  x.rightSource = right;
  x.gain = 1.f;
  x.pan = 0.f;
  x.mute = false;
  return true;
}
inline void pump(Rig &rig, const std::function<bool(int)> &live, int blocks = 4) {
  rig.e->enabled = true;
  for (int k = 0; k < blocks; ++k)
    rig.device()->pump(live);
}
inline bool near(float v, float want, float tol = .01f) { return std::abs(v - want) <= tol; }
inline bool uniqueChoices(const std::vector<layout::Choice> &c) {
  for (size_t i = 0; i < c.size(); ++i)
    for (size_t j = i + 1; j < c.size(); ++j)
      if (c[i].left == c[j].left && c[i].right == c[j].right)
        return false;
  return true;
}
} // namespace p3atest

// P3A-01 / P3A-02: the typed identifier model. Disjoint ranges, stable text form, legacy conversion, routing presets.
inline bool testP3ASourceIds() {
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  using namespace src;
  // Ranges never overlap and do not depend on any device.
  static_assert(instrumentBase >= hardwareLimit && resolvedInputs == instrumentBase + instrumentChannels, "disjoint ranges");
  for (int v = -2; v < resolvedInputs + 4; ++v) {
    if(presetWireSwap(presetWireSwap(v))!=v)return fail(__LINE__);
    const auto id = unpack(v);
    if (isHardware(v) && isInstrument(v))
      return fail(__LINE__);
    if ((isHardware(v) || isInstrument(v) || v == mainShared) && pack(id) != v)
      return fail(__LINE__);
    Id back;
    if (!decode(encode(id), back) || back != id)
      return fail(__LINE__);
  }
  if (encode(hardware(0)) != "hw:0" || encode(hardware(1023)) != "hw:1023" || encode(instrument(3, 1)) != "inst:3:R" || encodePacked(mainShared) != "main" || encodePacked(none) != "none")
    return fail(__LINE__);
  for (auto bad : {"hw:", "hw:4096", "hw:-1", "hw:1x", "inst:8:L", "inst:1", "inst:1:X", "input 3", "", "hw:00000001"})
    if (Id x; decode(bad, x))
      return fail(__LINE__);
  // Legacy integers: 256..271 were the instrument slots, everything else below 4096 is hardware.
  if (legacyToPacked(258) != instrumentInput(1, 0) || legacyToPacked(271) != instrumentInput(7, 1) || legacyToPacked(255) != 255 || legacyToPacked(272) != 272 ||
      legacyToPacked(-2) != none || legacyToPacked(-2, true) != mainShared || legacyToPacked(5000) != none)
    return fail(__LINE__);
  if (packedToLegacy(instrumentInput(1, 0)) != 258 || packedToLegacy(300) != 300 || packedToLegacy(-1) != -1)
    return fail(__LINE__);
  // XML attributes: typed id wins, legacy integer otherwise; an invalid typed id falls back to the integer.
  {
    juce::XmlElement x("Channel");
    writeAttribute(x, "input", instrumentInput(2, 0), 2);
    if (x.getIntAttribute("input") != 256 + 4 + 2 || x.getStringAttribute("inputId") != "inst:2:L" || readAttribute(x, "input", 2, 1) != instrumentInput(2, 0))
      return fail(__LINE__);
    writeAttribute(x, "input", 260, 2); // hardware 261: the legacy integer is ambiguous, the typed id is not
    if (readAttribute(x, "input", 2, 1) != 260)
      return fail(__LINE__);
    x.removeAttribute("inputId");
    if (readAttribute(x, "input", 2, 1) != instrumentInput(2, 0)) // what an old project meant by 262
      return fail(__LINE__);
    x.setAttribute("inputId", "garbage");
    x.setAttribute("input", 9);
    if (readAttribute(x, "input", 2, 1) != 7)
      return fail(__LINE__);
    x.setAttribute("bs", 0);
    x.setAttribute("bsId", "main");
    if (readAttribute(x, "bs", 0, -2, true) != mainShared || readAttribute(x, "bs", 0, -2, false) == mainShared)
      return fail(__LINE__);
  }
  if(presetWireSwap(1024)!=instrumentInput(0)||pack(hardware(4095))!=4095||legacyToPacked(1024)!=1024)return fail(__LINE__);
  for(int n:{666,1100,4096}){
    const auto list=layout::inputChoices(p3test::device(n),{instrumentBase,maxInstrumentSlots,{}},-1,-1);
    if(!p3atest::uniqueChoices(list)||(int)list.size()!=1+n+n/2+maxInstrumentSlots||
       sourceMenuBase+(int)list.size()>sourceMenuAction)return fail(__LINE__);
  }
  // Routing presets: "v2" when unambiguous (older builds read it), "v2t" otherwise; both decode to the same routes.
  {
    using namespace routing;
    Snapshot s;
    s.channels.push_back({instrumentInput(0, 0), instrumentInput(0, 1), 2, instrumentInput(1, 0), instrumentInput(1, 1), 9, -1});
    s.channels.push_back({3, -1, 0, -2, -1, 8, 4});
    auto text = encode(s, 3, 2);
    Snapshot d;
    if (text.rfind("v2|", 0) != 0 || !decode(text, 3, 2, 4096, d) || !(d == s) || text.find("|256,257,") == std::string::npos)
      return fail(__LINE__);
    s.channels.push_back({260, 261, 1, 262, 263, 9, 264}); // hardware inside the old instrument range
    text = encode(s, 3, 2);
    if (text.rfind("v2t|", 0) != 0 || !decode(text, 3, 2, 4096, d) || !(d == s))
      return fail(__LINE__);
    s.channels.push_back({1024,1025,0,4094,4095,9,1039});
    if(!decode(encode(s,3,2),3,2,4096,d)||!(d==s))return fail(__LINE__);
    if (decode("v2t" + text.substr(3, text.rfind('|') - 3) + "|5000,-1,0,-2,-1,9,-1", 3, 2, 4096, d)) // out-of-range typed value
      return fail(__LINE__);
  }
  pulse::testLogLine("p3a source ids: hardware 0..4095, instruments 4096..4111, Broadcast shared -2, none -1; text hw:N / inst:K:L|R / main / none; legacy 256..271 -> instrument; presets v2 (legacy-safe) or v2t");
  return true;
}

// P3A-01: a device with more than 256 inputs no longer silences or hijacks instruments, and the lists never offer the
// same identifier twice. Also covers 1100 inputs (the hardware addressing limit is 4096).
inline bool testP3ALargeDeviceInstruments() {
  using namespace p3atest;
  using layout::Section;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  Rig rig({{"Stagebox 300", 300, 8, {}}, {"MADI 1100", 1100, 8, {}}});
  auto &e = *rig.e;
  if (rig.openMasks(separateType, "Stagebox 300", "Stagebox 300", iotest::first(300), iotest::first(8)).isNotEmpty() || !iotest::clearAux(e) || !e.setOutputPair(0, 0))
    return fail(__LINE__);
  auto *synth = loadSynth(e, 0);
  if (!synth || !patchStrip(e, 0, 256, -1) || !patchStrip(e, 1, src::instrumentInput(0, 0), src::instrumentInput(0, 1)) || !patchStrip(e, 2, 257, -1))
    return fail(__LINE__);
  e.master = 1.f;
  if(!e.setChannelKey(0,src::instrumentInput(7,1))||e.setChannelKey(0,src::resolvedInputs)||
     e.ch[0].keySource.load()!=src::instrumentInput(7,1)||!e.setChannelKey(0,-1))return fail(__LINE__);
  // Instrument plays, hardware 257/258 silent.
  synth->held.set(60);
  pump(rig, [](int) { return false; });
  if (!near(e.ch[1].peak.load(), .25f) || e.ch[0].peak.load() != 0.f || e.ch[2].peak.load() != 0.f)
    return fail(__LINE__);
  // Hardware 257 plays, instrument silent: each source reaches only its own channel.
  synth->held.reset();
  pump(rig, [](int p) { return p == 256; });
  if (!near(e.ch[0].peak.load(), .25f) || e.ch[1].peak.load() != 0.f || e.ch[2].peak.load() != 0.f)
    return fail(__LINE__);
  {
    const auto c = e.inputSourceChoices(-1, -1);
    if (!uniqueChoices(c) || p3test::count(c, Section::mono) != 300 || p3test::count(c, Section::stereo) != 150 || p3test::count(c, Section::instrument) != instrumentSlots)
      return fail(__LINE__);
    for (auto &x : c)
      if ((x.section == Section::instrument) != src::isInstrument(x.left) || (x.section == Section::mono && !src::isHardware(x.left)))
        return fail(__LINE__);
    const auto cur = e.inputSourceChoices(257, -1); // hardware 258 is an ordinary mono choice, not "instrument 1 (one side)"
    if (p3test::count(cur, Section::current) != 0 || !p3test::find(cur, 257, -1) || p3test::find(cur, 257, -1)->section != Section::mono)
      return fail(__LINE__);
  }
  // Inputs 1025 and 1026 overlap the previous rack encoding.
  if (rig.openMasks(separateType, "MADI 1100", "MADI 1100", iotest::first(1100), iotest::first(8)).isNotEmpty())
    return fail(__LINE__);
  e.ch[2].source = 1023;
  synth->held.set(60);
  pump(rig, [](int p) { return p == 1023 || p == 1024 || p == 1025; });
  if (!near(e.ch[1].peak.load(), .25f) || !near(e.ch[2].peak.load(), .25f) || e.ch[0].peak.load() != 0.f)
    return fail(__LINE__);
  {
    const auto c = e.inputSourceChoices(-1, -1);
    if (!uniqueChoices(c) || p3test::count(c, Section::mono) != 1100 || p3test::count(c, Section::instrument) != instrumentSlots)
      return fail(__LINE__);
  }
  synth->held.reset();
  pump(rig, [](int p) { return p >= 1024; }); // unpatched inputs cannot leak into the instrument route
  for (int c = 0; c < 3; ++c)
    if (e.ch[(size_t)c].peak.load() != 0.f)
      return fail(__LINE__);
  e.ch[2].source=1024;
  pump(rig, [](int p){return p==1024;});
  if(!near(e.ch[2].peak.load(),.25f)||e.ch[1].peak.load()!=0.f)return fail(__LINE__);
  e.enabled = false;
  e.instrumentSlot(0).unload();
  pulse::testLogLine("p3a large devices (simulated): 300 and 1100 inputs with an instrument loaded; hardware 257/258 and instrument 1 stay separate; lists unique; input 1025 isolated from instrument 1");
  return true;
}

// P3A-03: an instrument can feed the independent Broadcast mixer (own tap), without reaching Main, and Main /
// Broadcast stay independent.
inline bool testP3AInstrumentBroadcast() {
  using namespace p3atest;
  using layout::Section;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  Rig rig({{"Console 8", 8, 8, {}}});
  auto &e = *rig.e;
  if (rig.openMasks(separateType, "Console 8", "Console 8", iotest::first(8), iotest::first(8)).isNotEmpty() || !iotest::clearAux(e) || !e.setOutputPair(0, 0) || !e.setBroadcastPair(1))
    return fail(__LINE__);
  auto *synth = loadSynth(e, 2);
  if (!synth)
    return fail(__LINE__);
  e.master = 1.f;
  // Broadcast-only channel fed by instrument 3.
  if (e.addBroadcastChannel("Keys stream", 1.f) < 0)
    return fail(__LINE__);
  // Broadcast channel indexes shift when Main channels are added (Main counterparts come first), so the test finds
  // the Broadcast-only channel by name each time, as the UI does by uid.
  auto keys = [&e]() -> BroadcastChannel & {
    for (int i = e.broadcastChannelCount(); --i >= 0;)
      if (e.isIndependentBroadcast(i) && e.broadcastChannel(i).broadcastName == "Keys stream")
        return e.broadcastChannel(i);
    return e.broadcastChannel(0);
  };
  {
    auto &b = keys();
    b.broadcastRightSource = -1;
    b.broadcastSource = src::instrumentInput(2, 0);
    b.broadcastRightSource = src::instrumentInput(2, 1);
    b.broadcastMute = false;
  }
  synth->held.set(64);
  pump(rig, [](int) { return false; }, 16);
  auto &dev = *rig.device();
  if (dev.outputPeak(2) < .01f || dev.outputPeak(3) < .01f)
    return fail(__LINE__); // instrument reached the Broadcast Master output
  if (!iotest::othersSilent(rig, 8, {2, 3}))
    return fail(__LINE__); // and nothing else: Main Out 1/2 silent, no leakage
  if (keys().broadcastSourceMissing.load())
    return fail(__LINE__);
  // A Main channel on the same instrument: Main gets it; muting Main does not touch Broadcast.
  if (!patchStrip(e, 0, src::instrumentInput(2, 0), src::instrumentInput(2, 1)))
    return fail(__LINE__);
  e.ch[0].broadcastMute = true; // its Broadcast counterpart stays out of this check
  pump(rig, [](int) { return false; }, 8);
  if (dev.outputPeak(0) < .01f || dev.outputPeak(2) < .01f)
    return fail(__LINE__);
  e.ch[0].mute = true;
  pump(rig, [](int) { return false; }, 8);
  if (dev.outputPeak(0) != 0.f || dev.outputPeak(2) < .01f)
    return fail(__LINE__);
  // Broadcast mute silences Broadcast only; Main follows its own fader.
  e.ch[0].mute = false;
  keys().broadcastMute = true;
  pump(rig, [](int) { return false; }, 24);
  if (dev.outputPeak(0) < .01f || dev.outputPeak(2) > 1e-4f) {
    pulse::testLogLine("p3a broadcast mute: main " + juce::String(dev.outputPeak(0), 5) + " broadcast " + juce::String(dev.outputPeak(2), 5));
    return fail(__LINE__);
  }
  // Instrument unloaded: the Broadcast route keeps its identifier, reads silence, and plays again after reload.
  keys().broadcastMute = false;
  e.instrumentSlot(2).unload();
  pump(rig, [](int) { return false; }, 24);
  if (keys().broadcastSource.load() != src::instrumentInput(2, 0) || dev.outputPeak(2) > 1e-4f || dev.outputPeak(0) != 0.f)
    return fail(__LINE__);
  synth = loadSynth(e, 2);
  if (!synth)
    return fail(__LINE__);
  synth->held.set(64);
  pump(rig, [](int) { return false; }, 16);
  if (dev.outputPeak(2) < .01f)
    return fail(__LINE__);
  // The Broadcast source lists offer the instruments (they used to be removed for Broadcast).
  {
    const auto c = e.inputSourceChoices(keys().broadcastSource.load(), keys().broadcastRightSource.load());
    if (p3test::count(c, Section::instrument) != instrumentSlots || p3test::count(c, Section::current) != 0)
      return fail(__LINE__);
  }
  // No feedback path can be formed through an instrument (it has no hardware return).
  if (e.feedbackLoop().isNotEmpty())
    return fail(__LINE__);
  e.enabled = false;
  e.instrumentSlot(2).unload();
  pulse::testLogLine("p3a instrument -> Broadcast (simulated): Broadcast-only channel on instrument 3 reaches Broadcast Out 3/4 only; Main independent (mute, Broadcast mute); unload keeps the id, reload plays; no feedback path");
  return true;
}

// P3A-04: assignments survive device changes, disconnection and reconnection unchanged.
inline bool testP3ADeviceChanges() {
  using namespace p3atest;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  Rig rig({{"Console 32", 32, 8, {}}, {"Laptop 2", 2, 2, {}}, {"Stagebox 300", 300, 8, {}}});
  auto &e = *rig.e;
  if (rig.openMasks(separateType, "Console 32", "Console 32", iotest::first(32), iotest::first(8)).isNotEmpty() || !iotest::clearAux(e) || !e.setOutputPair(0, 0))
    return fail(__LINE__);
  auto *synth = loadSynth(e, 1);
  if (!synth || !patchStrip(e, 0, 20, 21) || !patchStrip(e, 1, src::instrumentInput(1, 0), src::instrumentInput(1, 1)) || !patchStrip(e, 2, 5, -1))
    return fail(__LINE__);
  e.ch[2].keySource = src::instrumentInput(1, 0);
  const std::array<int, 5> want{20, 21, src::instrumentInput(1, 0), src::instrumentInput(1, 1), 5};
  auto same = [&] {
    return e.ch[0].source.load() == want[0] && e.ch[0].rightSource.load() == want[1] && e.ch[1].source.load() == want[2] && e.ch[1].rightSource.load() == want[3] &&
           e.ch[2].source.load() == want[4] && e.ch[2].keySource.load() == src::instrumentInput(1, 0);
  };
  synth->held.set(60);
  for (const char *name : {"Laptop 2", "Stagebox 300", "Console 32"}) {
    const int ins = juce::String(name).contains("300") ? 300 : juce::String(name).contains("32") ? 32 : 2;
    if (rig.openMasks(separateType, name, name, iotest::first(ins), iotest::first(2)).isNotEmpty())
      return fail(__LINE__);
    pump(rig, [](int p) { return p == 20 || p == 5; });
    if (!same() || !near(e.ch[1].peak.load(), .25f))
      return fail(__LINE__); // instrument plays on every device; routes unchanged
    const bool has20 = ins > 20;
    if (has20 != near(e.ch[0].peak.load(), .25f))
      return fail(__LINE__); // a missing hardware input is silent, never substituted
    if (!has20) {
      const auto c = e.inputSourceChoices(20, 21);
      if (p3test::count(c, layout::Section::current) != 1 || !c[1].label.contains("not on this device"))
        return fail(__LINE__);
    }
  }
  // Disconnection (device closed) and reconnection.
  e.devices.closeAudioDevice();
  if (!same())
    return fail(__LINE__);
  if (rig.openMasks(separateType, "Console 32", "Console 32", iotest::first(32), iotest::first(8)).isNotEmpty())
    return fail(__LINE__);
  pump(rig, [](int p) { return p == 20; });
  if (!same() || !near(e.ch[0].peak.load(), .25f) || !near(e.ch[1].peak.load(), .25f))
    return fail(__LINE__);
  // Disabled channel in the driver: the route stays assigned and silent, and returns when re-enabled.
  auto mask = iotest::first(32);
  mask.clearBit(20);
  if (rig.openMasks(separateType, "Console 32", "Console 32", mask, iotest::first(8)).isNotEmpty())
    return fail(__LINE__);
  pump(rig, [](int p) { return p == 20; });
  if (!same() || e.ch[0].peak.load() != 0.f)
    return fail(__LINE__);
  if (rig.openMasks(separateType, "Console 32", "Console 32", iotest::first(32), iotest::first(8)).isNotEmpty())
    return fail(__LINE__);
  pump(rig, [](int p) { return p == 20; });
  if (!same() || !near(e.ch[0].peak.load(), .25f))
    return fail(__LINE__);
  e.enabled = false;
  e.instrumentSlot(1).unload();
  pulse::testLogLine("p3a device changes (simulated): 32 -> 2 -> 300 -> 32 inputs, close / reopen, driver-disabled input: hardware, instrument and key ids unchanged; missing input silent and shown as not on this device");
  return true;
}

// P3A-10: the per-stage profile attributes callback time to engine stages and deadline misses to the dominant stage.
inline bool testP3AStageProfile() {
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  using namespace prof;
  { // Attribution model
    StageProfile p;
    std::array<std::int64_t, stageCount> ns{};
    ns[channels] = 900;
    ns[mix] = 100;
    p.record(ns, 0, 1000, 5000); // in time
    ns[channels] = 1000;
    ns[instruments] = 7000;
    p.record(ns, 6500, 8200, 5000); // late, instruments dominant, waited for a helper
    if (p.blocks.load() != 2 || p.misses.load() != 1 || p.dominantOnMiss[instruments].load() != 1 || p.dominantOnMiss[channels].load() != 0 || p.missWithSandboxWait.load() != 1 ||
        p.worstNs.load() != 8200 || p.worstStageNs[instruments].load() != 7000 || p.maxNs[channels].load() != 1000 || p.sumNs[channels].load() != 1900)
      return fail(__LINE__);
  }
  { // Engine: every block profiled, stages add up to the callback, off = nothing recorded.
    bench::Config c;
    c.channels = 16;
    c.seconds = 1;
    c.block = 128;
    c.pluginsPerChannel = 1;
    c.broadcastMix = true;
    c.monitors = 2;
    c.profile = true;
    const auto r = bench::run(c);
    if (!r.failures.isEmpty() || r.profiledBlocks != r.callbacks || r.stageMeanUs[channels] <= 0 || r.stageMeanUs[mix] <= 0 || r.stageMeanUs[monitors] <= 0)
      return fail(__LINE__);
    double sum = 0;
    for (auto v : r.worstStageUs)
      sum += v;
    if (std::abs(sum - r.worstUs) > 1.0)
      return fail(__LINE__);
    auto json = juce::JSON::parse(bench::toJson(r));
    if (!json["stageProfile"].isObject() || !json["stageProfile"]["channels"].isObject())
      return fail(__LINE__);
    c.profile = false;
    const auto off = bench::run(c);
    if (off.profiledBlocks != 0)
      return fail(__LINE__);
    pulse::testLogLine("p3a stage profile (16 ch, 128 smp, 1 insert, Broadcast mix, 2 IEM): mean us prelude " + juce::String(r.stageMeanUs[prelude], 1) + ", channels " +
                       juce::String(r.stageMeanUs[channels], 1) + ", mix " + juce::String(r.stageMeanUs[mix], 1) + ", monitors " + juce::String(r.stageMeanUs[monitors], 1) + ", outputs " +
                       juce::String(r.stageMeanUs[outputs], 1) + "; callback mean " + juce::String(r.mean, 2) + "% with profile, " + juce::String(off.mean, 2) + "% without");
  }
  return true;
}

// P3A-11: plug-in latency is assessed before the effect is published; in Compensated mode an effect that would delay
// FOH goes live bypassed until accepted; the reported latency is remembered and shown before the next load.
inline bool testP3APluginLatency() {
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto e = std::make_unique<Engine>();
  const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("p3a-latency", "");
  dir.createDirectory();
  const auto cacheFile = dir.getChildFile("plugin-latency.xml");
  e->latencyCache.setFile(cacheFile);
  if (!e->addChannel())
    return fail(__LINE__);
  const auto desc = sandbox::TestSandboxEffect::description("delay64");
  const auto prep = e->pluginPreparation();
  if (e->latencyCache.lookup(desc, prep.sampleRate, prep.blockSize).samples != -1 || !e->latencyCache.describe(desc, prep.sampleRate, prep.blockSize).contains("not known"))
    return fail(__LINE__);
  // Low latency mode: the effect is skipped on Main anyway, so it is not held.
  e->setCompensated(false);
  if (auto err = e->changeInsertDescription(0, 0, &desc, true, true); err.isNotEmpty()) {
    pulse::testLogLine("load: " + err);
    return fail(__LINE__);
  }
  if (e->lastInsertHeld.load() || e->rackAt(0).slots[0].bypass.load() || e->latencyCache.lookup(desc, prep.sampleRate, prep.blockSize).samples != 64)
    return fail(__LINE__);
  e->changeInsert(0, 0, juce::File{});
  // Compensated mode: assessed as delaying FOH -> published bypassed; Main is not delayed until it is activated.
  if (!e->setCompensated(true))
    return fail(__LINE__);
  const int before = e->latencyReport().total;
  if (auto err = e->changeInsertDescription(0, 0, &desc, true, true); err.isNotEmpty())
    return fail(__LINE__);
  if (!e->lastInsertHeld.load() || !e->rackAt(0).slots[0].bypass.load() || e->latencyReport().total != before || e->rackAt(0).latency(true) != 0 ||
      !e->insertLatencyAdvice(0, 0).contains("Compensated mode"))
    return fail(__LINE__); // held: the rack adds no delay to the Main path
  e->rackAt(0).slots[0].bypass = false; // operator accepts
  if (e->rackAt(0).latency(true) != 64)
    return fail(__LINE__);
  // Without hold (existing callers, project recall): unchanged behaviour, published active.
  e->changeInsert(0, 0, juce::File{});
  if (auto err = e->changeInsertDescription(0, 0, &desc, true, false); err.isNotEmpty())
    return fail(__LINE__);
  if (e->lastInsertHeld.load() || e->rackAt(0).slots[0].bypass.load())
    return fail(__LINE__);
  e->changeInsert(0, 0, juce::File{});
  // Broadcast rack: Broadcast-only delay never reaches FOH, never held.
  if (auto err = e->changeInsertDescription(e->broadcastRackIndex(), 0, &desc, true, true); err.isNotEmpty())
    return fail(__LINE__);
  if (e->lastInsertHeld.load() || e->rackAt(e->broadcastRackIndex()).slots[0].bypass.load())
    return fail(__LINE__);
  e->changeInsert(e->broadcastRackIndex(), 0, juce::File{});
  e->setCompensated(false);
  // Persisted: a new session knows the latency before opening the plug-in.
  PluginLatencyCache again;
  again.setFile(cacheFile);
  if (again.lookup(desc, prep.sampleRate, prep.blockSize).samples != 64 || !again.describe(desc, prep.sampleRate, prep.blockSize).contains("64 samples"))
    return fail(__LINE__);
  bool exact = true;
  if (again.lookup(desc, 96000, 64, &exact).samples != 64 || exact || !again.describe(desc, 96000, 64).contains("may differ"))
    return fail(__LINE__);
  e.reset();
  dir.deleteRecursively();
  pulse::testLogLine("p3a plug-in latency: assessed before publishing (64 samples); Compensated Main rack -> published bypassed, Main latency unchanged until accepted; Low latency / Broadcast / non-hold loads unchanged; last reported latency persisted per plug-in, rate and block");
  return true;
}

// P3A-12 (PH2-01): the crash-safe helper budget leaves room for the rest of the callback.
inline bool testP3AHelperBudget() {
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  using sandbox::helperBudgetFraction;
  const double period = 64.0 / 48000.0;
  auto near = [](double a, double b) { return std::abs(a - b) < 1e-9; };
  if (!near(helperBudgetFraction(0, period), .7) || !near(helperBudgetFraction(.0005, period), (.9 * period - .0005) / period) || !near(helperBudgetFraction(.002, period), .4) ||
      !near(helperBudgetFraction(std::numeric_limits<double>::quiet_NaN(), period), .7) || !near(helperBudgetFraction(.0001, 0), .7))
    return fail(__LINE__);
  {
    sandbox::WorkReserve reserve;
    reserve.observe(period,period);
    if(!near(reserve.fraction(period),.4))return fail(__LINE__);
    reserve.observe(.1*period,period);
    if(!near(reserve.fraction(period),.4025))return fail(__LINE__);
    for(int i=0;i<200;++i)reserve.observe(.1*period,period);
    if(!near(reserve.fraction(period),.7))return fail(__LINE__);
    for(int i=0;i<2;++i)reserve.observe(period,period);
    reserve.observe(.1*period,period);
    if(!near(reserve.fraction(period),.4025)||!near(reserve.fraction(period*2),.7))return fail(__LINE__);
    reserve.observe(.1*period,period*2);
    if(!near(reserve.fraction(period*2),.7))return fail(__LINE__);
  }
  { // The callback deadline follows the fraction, nested budgets never extend an outer one.
    using C = sandbox::Clock;
    const auto start = C::now();
    sandbox::CallbackBudget outer(64, 48000, start, .4);
    const auto limit = sandbox::callbackDeadline();
    const double got = std::chrono::duration<double>(limit - start).count();
    if (std::abs(got - .4 * period) > 1e-6)
      return fail(__LINE__);
    {
      sandbox::CallbackBudget inner(64, 48000, start, .7);
      if (sandbox::callbackDeadline() != limit)
        return fail(__LINE__);
    }
  }
  if (sandbox::callbackDeadline() != sandbox::Clock::time_point{})
    return fail(__LINE__);
  // Engine: with nothing crash-safe loaded the reserve tracks the callback's own work and stays inside the block.
  {
    bench::Config c;
    c.channels = 16;
    c.seconds = .5;
    c.block = 64;
    const auto r = bench::run(c);
    if (!r.failures.isEmpty() || r.callbacks <= 0)
      return fail(__LINE__);
  }
  pulse::testLogLine("p3a helper budget: 70% with no other work, 90% of the block minus the callback's own recent peak otherwise, never below 40%; nested budgets only shorten");
  return true;
}

} // namespace pulse
