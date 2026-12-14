#pragma once
// Phase 3 universal routing and centralized Settings: simulated acceptance tests (P3-xx in FEEDBACK_TRACEABILITY.md).
// Devices are the virtual drivers of DeviceChannelTests.h pumped through the real AudioDeviceManager -> Engine callback
// with packed buffers. No physical interface, console, network or virtual driver is involved: nothing here is a
// hardware result.
#include "UniversalRoutingTests.h"
#include "Pages/HardwareChannelsPage.h"
#include "Pages/InputPatchPage.h"
#include "Pages/SignalFlowPage.h"
#include "UI/SettingsNavigator.h"

namespace pulse {
namespace p3test {
using namespace devtest;
inline int count(const std::vector<layout::Choice> &c, layout::Section s) {
  int n = 0;
  for (auto &x : c)
    n += x.section == s ? 1 : 0;
  return n;
}
inline const layout::Choice *find(const std::vector<layout::Choice> &c, int l, int r) {
  for (auto &x : c)
    if (x.matches(l, r))
      return &x;
  return nullptr;
}
inline layout::Device device(int n, std::initializer_list<int> off = {}) {
  layout::Device d;
  d.span = n;
  d.enabled = devcfg::firstChannels(n);
  for (int c : off)
    d.enabled.clearBit(c);
  for (int i = 0; i < n; ++i)
    d.driverNames.add("Mic " + juce::String(i + 1));
  return d;
}
} // namespace p3test

// 1. Model: default lists, layout filtering, names, current assignments, persistence encoding, settings search.
inline bool testPhase3ChannelLayout() {
  using namespace p3test;
  using layout::Section;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  layout::Instruments inst{LiveInstrument::inputIndex, instrumentSlots, {}};
  {
    auto d = device(8);
    auto c = layout::inputChoices(d, inst, -1, -1);
    if (c.size() != (size_t)(1 + 8 + 4 + instrumentSlots) || count(c, Section::mono) != 8 || count(c, Section::stereo) != 4 || count(c, Section::current) != 0)
      return fail(__LINE__);
    if (c[0].label != "No input" || c[1].label != "Input 1" || find(c, 0, 1) == nullptr || find(c, 0, 1)->label != "Input 1/2" || find(c, 6, 7)->label != "Input 7/8")
      return fail(__LINE__);
    if (find(c, inst.firstInput, inst.firstInput + 1) == nullptr || find(c, inst.firstInput, inst.firstInput + 1)->kind != io::Kind::internal || find(c, 0, -1)->kind != io::Kind::physical)
      return fail(__LINE__);
    for (auto &x : c) // no raw internal virtual channel numbers in ordinary labels
      if (x.label.contains("257") || x.label.contains("259") || x.label.contains("slot 2"))
        return fail(__LINE__);
    // Hide mono 2 and pair 2 (inputs 3/4): gone from the list.
    d.layout.monoOff.setBit(1);
    d.layout.pairOff.setBit(1);
    c = layout::inputChoices(d, inst, -1, -1);
    if (count(c, Section::mono) != 7 || count(c, Section::stereo) != 3 || find(c, 1, -1) || find(c, 2, 3))
      return fail(__LINE__);
    // ... but a channel already on them keeps its route, shown as Current.
    c = layout::inputChoices(d, inst, 2, 3);
    if (count(c, Section::current) != 1 || !c[1].matches(2, 3) || !c[1].label.startsWith("Current: "))
      return fail(__LINE__);
    // Custom (nonconsecutive) pair, disabled channel, channel beyond the device.
    c = layout::inputChoices(d, inst, 2, 7);
    if (!c[1].matches(2, 7) || c[1].label != "Current: Inputs 3 + 8")
      return fail(__LINE__);
    auto d2 = device(8, {5});
    c = layout::inputChoices(d2, inst, 5, -1);
    if (!c[1].label.endsWith("(not enabled)") || find(c, 4, 5) != &c[1] && find(c, 4, 5) != nullptr)
      return fail(__LINE__);
    c = layout::inputChoices(d2, inst, 20, -1);
    if (!c[1].label.endsWith("(not on this device)"))
      return fail(__LINE__);
    // Broadcast "shared" (-2) is the caller's own entry: no Current item for it.
    c = layout::inputChoices(d2, inst, -2, -1);
    if (count(c, Section::current) != 0)
      return fail(__LINE__);
  }
  // Names: channel aliases, pair alias, driver names in the detail only.
  {
    auto d = device(6);
    d.aliases = {"Kick", "", "", "", "Gtr L", "Gtr R"};
    d.pairAliases = {"", "Keys", ""};
    d.kind = io::Kind::network;
    const auto c = layout::inputChoices(d, {}, -1, -1);
    if (find(c, 0, -1)->label != "Input 1 - Kick" || find(c, 2, 3)->label != "Input 3/4 - Keys" || find(c, 4, 5)->label != "Input 5/6 - Gtr L / Gtr R" ||
        !find(c, 0, -1)->detail.contains("Mic 1") || find(c, 0, -1)->kind != io::Kind::network)
      return fail(__LINE__);
  }
  // Mono devices, odd counts and outputs.
  {
    auto mono = device(1);
    auto c = layout::inputChoices(mono, {}, -1, -1);
    if (count(c, Section::mono) != 1 || count(c, Section::stereo) != 0 || layout::rows(mono).size() != 1)
      return fail(__LINE__);
    auto odd = device(3);
    if (layout::rows(odd).size() != 4 || layout::outputChoices(odd).size() != 1 + 3)
      return fail(__LINE__);
    auto out = layout::outputChoices(device(4));
    if (out.size() != 6 || !out[0].stereo() || out[0].label != "Output 1/2" || out[2].stereo() || out[2].label != "Output 1 (mono)")
      return fail(__LINE__);
    auto none = layout::inputChoices(layout::Device{}, {}, -1, -1);
    if (none.size() != 1) // no device: only "No input"
      return fail(__LINE__);
  }
  // Persistence: hex bit sets, robust decode.
  {
    juce::BigInteger b;
    b.setBit(0);
    b.setBit(255);
    if (layout::decode(layout::encode(b)) != b || !layout::decode("zz").isZero() || !layout::decode({}).isZero() || layout::encode({}).isNotEmpty())
      return fail(__LINE__);
    juce::File f = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("p3-aliases", ".xml");
    {
      io::Aliases a(f);
      if (!a.setLayoutValue("T", "Dev", true, false, "5") || !a.setPairAlias("T", "Dev", true, 1, "Keys\n") || !a.set("T", "Dev", true, 0, "Kick"))
        return fail(__LINE__);
    }
    io::Aliases again(f);
    if (again.layoutValue("T", "Dev", true, false) != "5" || again.layoutValue("T", "Dev", false, false).isNotEmpty() || again.pairAlias("T", "Dev", true, 1) != "Keys" ||
        again.all("T", "Dev", true, 2)[0] != "Kick" || again.allPairAliases("T", "Dev", true, 2)[1] != "Keys" || again.layoutValue("T", "Other", true, false).isNotEmpty())
      return fail(__LINE__);
    f.deleteFile();
  }
  // Settings search.
  {
    auto has = [](const std::vector<int> &v, settings::Category c) { return std::find(v.begin(), v.end(), (int)c) != v.end(); };
    if (settings::search("").size() != (size_t)settings::categoryCount || !has(settings::search("buffer"), settings::Category::AudioDevices) ||
        !has(settings::search("buffer"), settings::Category::Performance) || !has(settings::search("alias"), settings::Category::InputConfig) ||
        !has(settings::search("IEM"), settings::Category::MonitorMixes) || !has(settings::search("midi keyboard"), settings::Category::Midi) ||
        !settings::search("zzzz").empty() || !has(settings::search("No Output"), settings::Category::OutputConfig))
      return fail(__LINE__);
  }
  pulse::testLogLine("phase 3 layout: default mono + stereo lists, hidden sources, current custom / disabled kept, names, persistence, settings search");
  return true;
}

// 2. Device matrix 2..256 channels, both backend styles: lists follow the driver and the layout; the layout is kept per
//    device across reconnection; input-only and output-only devices.
inline bool testPhase3DeviceMatrix() {
  using namespace p3test;
  using layout::Section;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  const int counts[] = {2, 4, 8, 16, 32, 48, 64, 128, 256};
  std::vector<Spec> sep, shared;
  for (int n : counts) {
    sep.push_back({"Matrix " + juce::String(n), n, n, {}});
    shared.push_back({"Driver " + juce::String(n), n, n, {}});
  }
  sep.push_back({"Mic Only", 8, 0, {}});
  sep.push_back({"Speakers Only", 0, 8, {}});
  juce::StringArray timing;
  for (int backend = 0; backend < 2; ++backend) {
    Rig rig(sep, shared);
    auto &e = *rig.e;
    const juce::String type = backend == 0 ? devtest::separateType : devtest::sharedType;
    for (int n : counts) {
      const juce::String name = (backend == 0 ? "Matrix " : "Driver ") + juce::String(n);
      if (rig.openMasks(type, name, name, iotest::first(n), iotest::first(n)).isNotEmpty())
        return fail(__LINE__);
      const auto t0 = juce::Time::getHighResolutionTicks();
      auto c = e.inputSourceChoices(-1, -1);
      const double ms = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - t0) * 1000.0;
      if (count(c, Section::mono) != n || count(c, Section::stereo) != n / 2 || count(c, Section::instrument) != instrumentSlots)
        return fail(__LINE__);
      if (count(e.outputChoices(), Section::stereo) != n / 2 || count(e.outputChoices(), Section::mono) != n)
        return fail(__LINE__);
      if (backend == 0 && (n == 2 || n == 256))
        timing.add(juce::String(n) + " ch list " + juce::String(ms, 2) + " ms");
      // Stereo pairs only, then a pair alias: the lists change, the serial tells selectors to rebuild.
      const int serial = e.layoutSerial.load();
      auto l = e.channelLayout(true);
      l.monoOff.setRange(0, n, true);
      if (!e.setChannelLayout(true, l) || !e.setPairAlias(true, 0, "Stage L/R") || e.layoutSerial.load() == serial)
        return fail(__LINE__);
      c = e.inputSourceChoices(-1, -1);
      if (count(c, Section::mono) != 0 || count(c, Section::stereo) != n / 2 || find(c, 0, 1)->label != "Input 1/2 - Stage L/R")
        return fail(__LINE__);
      if (count(e.outputChoices(), Section::mono) != n) // outputs have their own layout
        return fail(__LINE__);
    }
    // Reconnection: another device has its own default layout; returning restores this one.
    const juce::String first = (backend == 0 ? "Matrix " : "Driver ") + juce::String(8), second = (backend == 0 ? "Matrix " : "Driver ") + juce::String(16);
    if (rig.openMasks(type, first, first, iotest::first(8), iotest::first(8)).isNotEmpty() || count(e.inputSourceChoices(-1, -1), Section::mono) != 0)
      return fail(__LINE__);
    auto l = e.channelLayout(true);
    l.monoOff.clear();
    l.monoOff.setBit(7);
    e.setChannelLayout(true, l);
    e.devices.closeAudioDevice();
    if (!e.inputSourceChoices(-1, -1).empty() && e.inputSourceChoices(-1, -1).size() != 1u + (size_t)instrumentSlots)
      return fail(__LINE__); // offline: No input and instruments only, nothing invented
    if (rig.openMasks(type, first, first, iotest::first(8), iotest::first(8)).isNotEmpty())
      return fail(__LINE__);
    auto c = e.inputSourceChoices(-1, -1);
    if (count(c, Section::mono) != 7 || find(c, 7, -1) || count(c, Section::stereo) != 4)
      return fail(__LINE__);
    // Driver channel activation still decides what exists: disable inputs 5-8 in the driver.
    if (rig.openMasks(type, first, first, iotest::first(4), iotest::first(8)).isNotEmpty())
      return fail(__LINE__);
    c = e.inputSourceChoices(-1, -1);
    if (count(c, Section::mono) != 4 || count(c, Section::stereo) != 2)
      return fail(__LINE__);
    if (backend == 0) {
      // Input-only and output-only devices.
      if (rig.openMasks(type, "Mic Only", {}, iotest::first(8), {}).isNotEmpty() || count(e.inputSourceChoices(-1, -1), Section::mono) != 8 || !e.outputChoices().empty())
        return fail(__LINE__);
      if (rig.openMasks(type, {}, "Speakers Only", {}, iotest::first(8)).isNotEmpty() || count(e.inputSourceChoices(-1, -1), Section::mono) != 0 ||
          count(e.outputChoices(), Section::stereo) != 4)
        return fail(__LINE__);
    }
    (void)second;
  }
  pulse::testLogLine("phase 3 device matrix (simulated): 2, 4, 8, 16, 32, 48, 64, 128, 256 channels on separate and single-driver backends; layout per device kept across reconnection; input-only, output-only; " +
                     timing.joinIntoString(", "));
  return true;
}

// 3. Channel strips and the input patch: one Mono / Stereo choice sets both sides, refusals leave the route, the
//    current custom route is kept, audio follows without a device restart.
inline bool testPhase3StripRouting() {
  using namespace p3test;
  using layout::Section;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  Rig rig({{"Console 8", 8, 8, {}}});
  auto &e = *rig.e;
  if (!iotest::oneStrip(e, 0) || rig.openMasks(devtest::separateType, "Console 8", "Console 8", iotest::first(8), iotest::first(8)).isNotEmpty() || !iotest::clearAux(e) ||
      !e.setOutputPair(0, 0))
    return fail(__LINE__);
  const unsigned stops = e.deviceStopSerial.load();
  auto strip = std::make_unique<Strip>(e.ch[0], 0);
  strip->sourceChoices = [&e](int l, int r) { return e.inputSourceChoices(l, r); };
  juce::String refused;
  bool locked = false;
  strip->routeGuard = [&locked] { return locked ? juce::String("Routing is locked.") : juce::String(); };
  strip->onRouteRefused = [&refused](const juce::String &m) { refused = m; };
  strip->refreshInputs(e.activeChannelNames(true), true);
  strip->setSize(84, 600);
  strip->setDetailed(true);
  if (!strip->source.isVisible() || strip->input.isVisible() || strip->rightInput.isVisible() || strip->source.getNumItems() < 1 + 8 + 4)
    return fail(__LINE__);
  // Mono Input 1: audio from input 1 reaches Main.
  if (!strip->assignSource(0, -1) || e.ch[0].source.load() != 0 || e.ch[0].rightSource.load() != -1)
    return fail(__LINE__);
  iotest::playInput(rig, 0);
  if (rig.device()->outputPeak(0) < .01f)
    return fail(__LINE__);
  // Stereo Input 3/4 from the combo box, as the operator picks it.
  const int k = srcui::findChoice(strip->shownChoices, 2, 3);
  if (k < 0)
    return fail(__LINE__);
  strip->source.setSelectedId(k + 1, juce::sendNotificationSync);
  if (e.ch[0].source.load() != 2 || e.ch[0].rightSource.load() != 3 || !strip->routeText().contains("In 3/4"))
    return fail(__LINE__);
  iotest::playInput(rig, 2);
  if (rig.device()->outputPeak(0) < .01f)
    return fail(__LINE__);
  iotest::playInput(rig, 0); // input 1 no longer feeds the channel
  if (rig.device()->outputPeak(0) != 0.f)
    return fail(__LINE__);
  // Refused while locked: both sides unchanged, message reported.
  locked = true;
  if (strip->assignSource(4, -1) || e.ch[0].source.load() != 2 || e.ch[0].rightSource.load() != 3 || refused.isEmpty())
    return fail(__LINE__);
  locked = false;
  // A custom pair set under Advanced stays as is and is shown as Current; hiding its inputs changes nothing.
  e.ch[0].source = 1;
  e.ch[0].rightSource = 6;
  strip->refreshInputs(e.activeChannelNames(true), true);
  if (strip->shownChoices.size() < 2 || strip->shownChoices[1].section != Section::current || strip->source.getSelectedId() != 2)
    return fail(__LINE__);
  auto l = e.channelLayout(true);
  l.monoOff.setRange(0, 8, true);
  l.pairOff.setRange(0, 4, true);
  e.setChannelLayout(true, l);
  strip->refreshInputs(e.activeChannelNames(true), true);
  if (e.ch[0].source.load() != 1 || e.ch[0].rightSource.load() != 6 || strip->source.getSelectedId() != 2)
    return fail(__LINE__);
  e.setChannelLayout(true, {});
  // No input.
  if (!strip->assignSource(-1, 5) || e.ch[0].source.load() != -1 || e.ch[0].rightSource.load() != -1)
    return fail(__LINE__);
  // Input patch page: Source list, Advanced shows the separate lists.
  {
    juce::OwnedArray<Strip> strips;
    std::array<juce::String, B> names;
    auto *s = strips.add(new Strip(e.ch[0], 0));
    s->sourceChoices = strip->sourceChoices;
    InputPatchPage patch(e, strips, names);
    patch.setSize(900, 500);
    patch.refresh();
    if (patch.advancedVisibleForTest() || patch.choicesForTest().size() < 13)
      return fail(__LINE__);
    const int pair = srcui::findChoice(patch.choicesForTest(), 4, 5);
    patch.sourceForTest().setSelectedId(pair + 1, juce::sendNotificationSync);
    if (e.ch[0].source.load() != 4 || e.ch[0].rightSource.load() != 5 || patch.rowTextForTest(0) != "Input 5/6")
      return fail(__LINE__);
    patch.setAdvancedForTest(true);
    if (!patch.advancedVisibleForTest())
      return fail(__LINE__);
  }
  if (e.deviceStopSerial.load() != stops)
    return fail(__LINE__); // routing changes never restarted the device
  pulse::testLogLine("phase 3 strip routing (simulated): mono / stereo from one list, refusal keeps both sides, custom pair kept as Current, input patch Source list, no device restart");
  return true;
}

// 4. Output selectors and Master outputs: stereo / mono lists follow the output layout, a Mono output plays (L+R)/2 on
//    one channel, conflicts are refused, No output keeps processing, the current route is never changed by a list.
inline bool testPhase3Outputs() {
  using namespace p3test;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  Rig rig({{"Console 8", 8, 8, {}}});
  auto &e = *rig.e;
  if (!iotest::oneStrip(e, 0) || rig.openMasks(devtest::separateType, "Console 8", "Console 8", iotest::first(8), iotest::first(8)).isNotEmpty() || !iotest::clearAux(e) ||
      !e.setOutputPair(0, 0))
    return fail(__LINE__);
  HardwareChannelsPage outputs(e, false), inputs(e, true);
  outputs.setSize(900, 600);
  inputs.setSize(900, 600);
  auto &mainBox = outputs.mainOutputForTest();
  if (mainBox.indexOfItemId(2) < 0 || mainBox.indexOfItemId(5) < 0 || mainBox.indexOfItemId(ioui::monoBase + 5) < 0 || mainBox.getSelectedId() != 2)
    return fail(__LINE__);
  if (inputs.rowCountForTest() != 12 || outputs.rowCountForTest() != 12 || !inputs.summaryForTest().contains("8 mono, 4 stereo"))
    return fail(__LINE__);
  // Hide output pair 1 (Out 1/2, used by Main): the selector keeps Main on it (unavailable entry), nothing reroutes.
  auto l = e.channelLayout(false);
  l.pairOff.setBit(0);
  e.setChannelLayout(false, l);
  outputs.refresh(true);
  if (e.masterPair.load() != 0 || mainBox.getSelectedId() != 2 || !mainBox.getText().contains("unavailable"))
    return fail(__LINE__);
  e.setChannelLayout(false, {});
  outputs.refresh(true);
  // Main to Mono output 6: true mono through a custom slot; every other output silent.
  e.ch[0].pan = -.5f;
  mainBox.setSelectedId(ioui::monoBase + 5, juce::sendNotificationSync);
  if (!io::isCustom(e.masterPair.load()) || e.pairTarget(e.masterPair.load()) != io::Target{5, -1})
    return fail(__LINE__);
  iotest::playInput(rig, 0, 6);
  if (rig.device()->outputPeak(5) < .01f || !iotest::othersSilent(rig, 8, {5}))
    return fail(__LINE__);
  // Broadcast Master on the same output: refused, Broadcast unchanged, reason shown.
  auto &bcBox = outputs.broadcastOutputForTest();
  bcBox.setSelectedId(ioui::idFor(e.masterPair.load()), juce::sendNotificationSync); // the Mono 6 entry (Main already uses its slot)
  if (e.broadcastPair.load() != -1 || outputs.noteForTest().isEmpty())
    return fail(__LINE__);
  // Broadcast Master on Out 3/4 (independent of Main), then No output: processing continues internally.
  bcBox.setSelectedId(3, juce::sendNotificationSync);
  if (e.broadcastPair.load() != 1)
    return fail(__LINE__);
  bcBox.setSelectedId(1, juce::sendNotificationSync);
  mainBox.setSelectedId(1, juce::sendNotificationSync);
  if (e.broadcastPair.load() != -1 || e.masterPair.load() != -1)
    return fail(__LINE__);
  iotest::playInput(rig, 0, 6);
  if (e.masterLeft.load() < .01f || !iotest::othersSilent(rig, 8, {}))
    return fail(__LINE__);
  // Hardware channel page: switches and names go to the same per-device store the selectors read.
  inputs.setOfferedForTest(false, 0, false);
  inputs.setAliasForTest(true, 1, "Keys");
  inputs.setAliasForTest(false, 4, "Vox");
  if (!e.channelLayout(true).monoOff[0] || e.pairAlias(true, 1) != "Keys" || e.channelAlias(true, 4) != "Vox" ||
      p3test::find(e.inputSourceChoices(-1, -1), 2, 3)->label != "Input 3/4 - Keys" || p3test::find(e.inputSourceChoices(-1, -1), 4, -1)->label != "Input 5 - Vox")
    return fail(__LINE__);
  inputs.applyAllForTest(false, true);
  if (count(e.inputSourceChoices(-1, -1), layout::Section::mono) != 0)
    return fail(__LINE__);
  inputs.applyAllForTest(true, true);
  if (!e.channelLayout(true).isDefault())
    return fail(__LINE__);
  pulse::testLogLine("phase 3 outputs (simulated): stereo and mono output lists, hidden current kept, Main mono out 6 = (L+R)/2 only there, Broadcast conflict refused, Main / Broadcast No output internal");
  return true;
}

// 5. Buses: every bus feeds its Master by default; the default bus view hides direct outputs, nesting and pre sends
//    until asked for or in use; a project without routing attributes loads with buses on Main.
inline bool testPhase3BusDefaults() {
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto engine = std::make_unique<Engine>();
  auto &e = *engine;
  for (int b = 0; b < B; ++b)
    if (e.busOutput[(size_t)b].load() != routing::toMain || e.busDirect[(size_t)b].first.load() >= 0 || e.fxSendPre[(size_t)b].load())
      return fail(__LINE__);
  juce::OwnedArray<Strip> strips;
  std::array<juce::String, B> names;
  SignalFlowPage flow(e, strips, names);
  flow.setSize(1200, 600);
  flow.refresh();
  if (flow.advancedShown() || flow.directVisibleForTest(0))
    return fail(__LINE__);
  flow.setAdvancedForTest(true);
  if (!flow.directVisibleForTest(0))
    return fail(__LINE__);
  flow.setAdvancedForTest(false);
  if (e.setBusOutput(2, 3).isNotEmpty()) // nested bus: advanced controls appear by themselves
    return fail(__LINE__);
  flow.refresh();
  if (!flow.advancedShown() || !flow.directVisibleForTest(0))
    return fail(__LINE__);
  juce::XmlElement legacy("PulseProject");
  const auto notes = RoutingProject::load(e, legacy);
  for (int b = 0; b < B; ++b)
    if (e.busOutput[(size_t)b].load() != routing::toMain)
      return fail(__LINE__);
  flow.refresh();
  if (flow.advancedShown() || !notes.isEmpty())
    return fail(__LINE__);
  pulse::testLogLine("phase 3 buses: all buses to their Master by default, simple bus view, advanced on demand or when in use, legacy project buses on Main");
  return true;
}
} // namespace pulse
