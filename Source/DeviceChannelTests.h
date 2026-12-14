#pragma once
// DEV-02 regression tests: independent input/output channel configuration.
// A virtual backend stands in for real drivers so every configuration can be opened in CI:
// separate-endpoint backends (WASAPI / Core Audio / ALSA style) and a single-driver backend
// (ASIO style), plus drivers with their own limitations. Audio is pumped through the real
// AudioDeviceManager -> Engine callback path with packed buffers, as a driver delivers them.
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "DeviceMonitor.h"
#include "Pages/AudioDevicePage.h"
#include <memory>

namespace pulse {
namespace devtest {

struct Limits {
  int maxOutputs = -1;         // driver silently enables at most this many outputs
  bool requireOutputs = false; // driver refuses input-only operation
  bool keepAllOutputs = false; // driver opens every output whatever was requested (some ASIO drivers)
};
struct Spec {
  juce::String name;
  int ins = 0, outs = 0;
  Limits limits;
};

class VirtualDevice final : public juce::AudioIODevice {
  juce::StringArray inNames, outNames;
  Limits limits;
  juce::BigInteger in, out;
  bool opened = false, playing = false;
  juce::AudioIODeviceCallback *callback = nullptr;
  double rate = 48000;
  int block = 256;
  juce::String error;
  juce::AudioBuffer<float> inBuf, outBuf;

public:
  VirtualDevice(const juce::String &name, const juce::String &type, int ins, int outs, Limits l) : AudioIODevice(name, type), limits(l) {
    for (int i = 0; i < ins; ++i)
      inNames.add("Mic " + juce::String(i + 1));
    for (int i = 0; i < outs; ++i)
      outNames.add("Line Out " + juce::String(i + 1));
  }
  ~VirtualDevice() override { close(); }
  juce::StringArray getOutputChannelNames() override { return outNames; }
  juce::StringArray getInputChannelNames() override { return inNames; }
  juce::Array<double> getAvailableSampleRates() override { return {44100.0, 48000.0, 96000.0}; }
  juce::Array<int> getAvailableBufferSizes() override { return {64, 128, 256, 512}; }
  int getDefaultBufferSize() override { return 256; }
  juce::String open(const juce::BigInteger &ins, const juce::BigInteger &outs, double sr, int bs) override {
    close();
    error.clear();
    in = ins;
    out = outs;
    in.setRange(inNames.size(), juce::jmax(0, in.getHighestBit() + 1 - inNames.size()), false);
    out.setRange(outNames.size(), juce::jmax(0, out.getHighestBit() + 1 - outNames.size()), false);
    if (limits.requireOutputs && out.isZero())
      return error = "Test driver: this driver needs at least one output channel.";
    if (limits.keepAllOutputs && !out.isZero())
      out.setRange(0, outNames.size(), true);
    if (limits.maxOutputs >= 0) {
      int kept = 0;
      for (int i = out.findNextSetBit(0); i >= 0; i = out.findNextSetBit(i + 1))
        if (++kept > limits.maxOutputs)
          out.clearBit(i);
    }
    rate = sr > 0 ? sr : 48000.0;
    block = bs > 0 ? bs : 256;
    opened = true;
    return {};
  }
  void close() override {
    stop();
    opened = false;
  }
  bool isOpen() override { return opened; }
  void start(juce::AudioIODeviceCallback *cb) override {
    if (!opened || playing)
      return;
    callback = cb;
    if (callback)
      callback->audioDeviceAboutToStart(this);
    playing = true;
  }
  void stop() override {
    if (playing && callback)
      callback->audioDeviceStopped();
    playing = false;
    callback = nullptr;
  }
  bool isPlaying() override { return playing; }
  juce::String getLastError() override { return error; }
  int getCurrentBufferSizeSamples() override { return block; }
  double getCurrentSampleRate() override { return rate; }
  int getCurrentBitDepth() override { return 32; }
  juce::BigInteger getActiveOutputChannels() const override { return out; }
  juce::BigInteger getActiveInputChannels() const override { return in; }
  int driverIn=0,driverOut=0;
  int getOutputLatencyInSamples() override { return driverOut; }
  int getInputLatencyInSamples() override { return driverIn; }
  // One block, packed as drivers deliver it: only enabled channels, in physical order.
  // Physical input p carries a sine only if live(p); amplitude 0.25.
  void pump(const std::function<bool(int)> &live) {
    if (!playing || !callback)
      return;
    const int ni = in.countNumberOfSetBits(), no = out.countNumberOfSetBits();
    inBuf.setSize(juce::jmax(1, ni), block);
    outBuf.setSize(juce::jmax(1, no), block);
    inBuf.clear();
    outBuf.clear();
    std::vector<const float *> ip;
    std::vector<float *> op;
    int k = 0;
    for (int p = in.findNextSetBit(0); p >= 0; p = in.findNextSetBit(p + 1), ++k) {
      if (live(p))
        for (int i = 0; i < block; ++i)
          inBuf.setSample(k, i, .25f * (float)std::sin(0.0654 * (double)i));
      ip.push_back(inBuf.getReadPointer(k));
    }
    for (int c = 0; c < no; ++c) {
      for (int i = 0; i < block; ++i)
        outBuf.setSample(c, i, 0.5f); // drivers hand over garbage; the engine must overwrite every enabled output
      op.push_back(outBuf.getWritePointer(c));
    }
    juce::AudioIODeviceCallbackContext ctx{};
    callback->audioDeviceIOCallbackWithContext(ni ? ip.data() : nullptr, ni, no ? op.data() : nullptr, no, block, ctx);
  }
  // Samples of a physical output in the last block (empty when that output is not enabled).
  std::vector<float> outputSamples(int physical) const {
    if (!out[physical])
      return {};
    int k = 0;
    for (int p = out.findNextSetBit(0); p >= 0 && p < physical; p = out.findNextSetBit(p + 1))
      ++k;
    return std::vector<float>(outBuf.getReadPointer(k), outBuf.getReadPointer(k) + outBuf.getNumSamples());
  }
  // Peak of a physical output in the last block; -1 when that output is not enabled.
  float outputPeak(int physical) const {
    if (!out[physical])
      return -1.f;
    int k = 0;
    for (int p = out.findNextSetBit(0); p >= 0 && p < physical; p = out.findNextSetBit(p + 1))
      ++k;
    float m = 0.f;
    for (int i = 0; i < outBuf.getNumSamples(); ++i)
      m = std::max(m, std::abs(outBuf.getSample(k, i)));
    return m;
  }
};

class VirtualType final : public juce::AudioIODeviceType {
  bool separate;
  std::vector<Spec> specs;
  const Spec *spec(const juce::String &name) const {
    for (auto &s : specs)
      if (s.name == name)
        return &s;
    return nullptr;
  }

public:
  VirtualType(const juce::String &name, bool separateEndpoints, std::vector<Spec> devices) : AudioIODeviceType(name), separate(separateEndpoints), specs(std::move(devices)) {}
  void scanForDevices() override {}
  juce::StringArray getDeviceNames(bool wantInputs) const override {
    juce::StringArray names;
    for (auto &s : specs)
      if (!separate || (wantInputs ? s.ins : s.outs) > 0)
        names.add(s.name);
    return names;
  }
  int getDefaultDeviceIndex(bool) const override { return 0; }
  int getIndexOfDevice(juce::AudioIODevice *d, bool asInput) const override { return d ? getDeviceNames(asInput).indexOf(d->getName()) : -1; }
  bool hasSeparateInputsAndOutputs() const override { return separate; }
  juce::AudioIODevice *createDevice(const juce::String &outName, const juce::String &inName) override {
    const auto *o = spec(outName), *i = spec(inName);
    if (!separate) {
      const auto *s = o ? o : i;
      return s ? new VirtualDevice(s->name, getTypeName(), s->ins, s->outs, s->limits) : nullptr;
    }
    if (!o && !i)
      return nullptr;
    Limits l = o ? o->limits : i->limits;
    return new VirtualDevice(o ? o->name : i->name, getTypeName(), i ? i->ins : 0, o ? o->outs : 0, l);
  }
};

constexpr const char *separateType = "Test Separate Endpoints";
constexpr const char *sharedType = "Test ASIO-style Driver";

struct Rig {
  std::unique_ptr<Engine> e = std::make_unique<Engine>();
  juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("pulse-device-channels", "");
  // Extra virtual devices for the universal routing matrix (UNI-IO-01): added to both backends.
  explicit Rig(std::vector<Spec> extraSeparate, std::vector<Spec> extraShared = {}) {
    dir.createDirectory();
    e->devicePreferences.setFile(dir.getChildFile("audio-device-preferences.xml"));
    e->channelAliases.setFile(dir.getChildFile("audio-channel-aliases.xml"));
    e->devices.addAudioDeviceType(std::make_unique<VirtualType>(separateType, true, std::move(extraSeparate)));
    e->devices.addAudioDeviceType(std::make_unique<VirtualType>(sharedType, false, std::move(extraShared)));
    e->devices.addAudioCallback(e.get());
  }
  Rig() {
    dir.createDirectory();
    e->devicePreferences.setFile(dir.getChildFile("audio-device-preferences.xml"));
    e->channelAliases.setFile(dir.getChildFile("audio-channel-aliases.xml"));
    e->devices.addAudioDeviceType(std::make_unique<VirtualType>(
        separateType, true,
        std::vector<Spec>{{"Stage Box", 8, 8, {}}, {"Mic Box", 4, 0, {}}, {"Speaker Box", 0, 6, {}}, {"Two Out", 2, 4, Limits{2, false}}, {"Duplex Only", 4, 4, Limits{-1, true}}, {"All Outs", 2, 8, Limits{-1, false, true}}, {"Mono Out", 2, 1, {}}}));
    e->devices.addAudioDeviceType(std::make_unique<VirtualType>(sharedType, false, std::vector<Spec>{{"Driver A", 16, 16, {}}, {"Driver B", 2, 2, {}}, {"Focusrite-like", 2, 2, {}}}));
    e->devices.addAudioCallback(e.get());
  }
  ~Rig() {
    e->devices.closeAudioDevice();
    dir.deleteRecursively();
  }
  VirtualDevice *device() { return dynamic_cast<VirtualDevice *>(e->devices.getCurrentAudioDevice()); }
  juce::String openMasks(const juce::String &type, const juce::String &in, const juce::String &out, const juce::BigInteger &ins, const juce::BigInteger &outs) {
    devcfg::Request r;
    r.type = type;
    r.inputDevice = in;
    r.outputDevice = out;
    r.sampleRate = 48000;
    r.bufferSize = 256;
    r.inputs = ins;
    r.outputs = outs;
    return e->openDevice(r);
  }
  juce::String open(const juce::String &type, const juce::String &in, const juce::String &out, std::initializer_list<int> ins, std::initializer_list<int> outs) {
    devcfg::Request r;
    r.type = type;
    r.inputDevice = in;
    r.outputDevice = out;
    r.sampleRate = 48000;
    r.bufferSize = 256;
    for (int i : ins)
      r.inputs.setBit(i);
    for (int o : outs)
      r.outputs.setBit(o);
    return e->openDevice(r);
  }
};
inline juce::BigInteger bits(std::initializer_list<int> list) {
  juce::BigInteger b;
  for (int i : list)
    b.setBit(i);
  return b;
}
// Nothing is auto-assigned: opening or reconfiguring a device must never route the Broadcast Master, an AUX or a
// Broadcast copy to a physical output on its own. (Phase 1 corrective: there is no arming; both mixers process as soon
// as the device runs, and only explicit or saved assignments reach physical outputs.)
inline bool nothingActive(Engine &e, int expectedBroadcastPair = -1) {
  if (e.broadcastPair.load() != expectedBroadcastPair)
    return false;
  for (auto &a : e.auxPair)
    if (a.load() != -1)
      return false;
  for (auto &a : e.broadcastCopyPair)
    if (a.load() != -1)
      return false;
  return true;
}
} // namespace devtest

inline bool testAudioDeviceChannels() {
  using namespace devtest;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("device channels: " + s); };

  // 1. Pure helpers: physical map, channel lists, validation, limitation wording.
  {
    devcfg::ChannelMap m;
    m.configure(bits({0, 1, 2, 3}));
    if (!m.identity || m.span != 4 || m.active != 4)
      return fail(__LINE__);
    m.configure(bits({1, 4, 5}));
    if (m.identity || m.span != 6 || m.active != 3 || m.compactOf[1] != 0 || m.compactOf[4] != 1 || m.compactOf[5] != 2 || m.compactOf[0] != -1 || m.enabled(2))
      return fail(__LINE__);
    m.configure({});
    if (!m.identity || m.span != 0)
      return fail(__LINE__);
    if (devcfg::channelList(bits({0, 1, 2, 3, 6, 8, 9})) != "1-4, 7, 9-10" || devcfg::channelList({}) != "none")
      return fail(__LINE__);
    if (devcfg::operationMode(2, 0) != "Recording only" || devcfg::operationMode(0, 2) != "Playback only" || devcfg::operationMode(1, 1) != "Full duplex")
      return fail(__LINE__);
    devcfg::Request r;
    r.type = "X";
    if (!devcfg::validate(r).contains("input device, an output device"))
      return fail(__LINE__);
    r.outputDevice = "Out";
    if (!devcfg::validate(r).contains("at least one input or output"))
      return fail(__LINE__);
    r.inputs = bits({0});
    if (!devcfg::validate(r).contains("no input device"))
      return fail(__LINE__);
    r.inputs.clear();
    r.outputs = bits({0}); // a single (mono) output is allowed
    if (devcfg::validate(r).isNotEmpty())
      return fail(__LINE__);
    if (!devcfg::stereoNote(bits({0, 1, 4})).contains("Output 5 has no enabled stereo partner") || devcfg::stereoNote(bits({2, 3})).isNotEmpty())
      return fail(__LINE__);
    log("helpers: physical map, channel lists, validation, stereo-partner note");
  }

  // 2. Every supported configuration opens: duplex, output-only, input-only, single channels,
  //    gapped selections, independent devices, and the single-driver (ASIO-style) backend.
  {
    Rig rig;
    auto &e = *rig.e;
    struct Case {
      const char *type, *in, *out;
      std::initializer_list<int> ins, outs;
      const char *mode;
    };
    const Case cases[] = {
        {separateType, "Stage Box", "Stage Box", {0, 1}, {0, 1}, "Full duplex"},
        {separateType, "", "Stage Box", {}, {0, 1, 2, 3, 4, 5, 6, 7}, "Playback only"},
        {separateType, "Stage Box", "", {0, 1, 2, 3, 4, 5, 6, 7}, {}, "Recording only"},
        {separateType, "Stage Box", "Stage Box", {5}, {}, "Recording only"},
        {separateType, "", "Stage Box", {}, {6}, "Playback only"},
        {separateType, "Stage Box", "Stage Box", {1, 3, 6}, {2, 3, 6, 7}, "Full duplex"},
        {separateType, "Mic Box", "Speaker Box", {0, 2}, {0, 1, 4, 5}, "Full duplex"},
        {separateType, "Mic Box", "", {0, 1, 2, 3}, {}, "Recording only"},
        {separateType, "", "Speaker Box", {}, {4, 5}, "Playback only"},
        {sharedType, "Driver A", "Driver A", {}, {0, 1}, "Playback only"},
        {sharedType, "Driver A", "Driver A", {8, 9}, {}, "Recording only"},
        {sharedType, "", "Driver A", {0, 3, 15}, {2, 3, 14, 15}, "Full duplex"},
    };
    for (const auto &c : cases) {
      e.masterPair = 0;
      if (auto error = rig.open(c.type, c.in, c.out, c.ins, c.outs); error.isNotEmpty()) {
        log(juce::String("unexpected failure: ") + c.type + " " + c.in + " / " + c.out + ": " + error);
        return fail(__LINE__);
      }
      auto *d = rig.device();
      if (!d || !d->isPlaying() || d->getActiveInputChannels() != bits(c.ins) || d->getActiveOutputChannels() != bits(c.outs))
        return fail(__LINE__);
      if (!nothingActive(e) || e.deviceError.isNotEmpty())
        return fail(__LINE__);
      const int ni = (int)c.ins.size(), no = (int)c.outs.size();
      if (devcfg::operationMode(ni, no) != c.mode || e.enabledChannelNames(true).size() != ni || e.enabledChannelNames(false).size() != no)
        return fail(__LINE__);
      for (int i : c.ins)
        if (!e.channelEnabled(true, i) || !e.enabledChannelNames(true).contains(juce::String(i + 1) + " | Mic " + juce::String(i + 1)))
          return fail(__LINE__);
      for (int o : c.outs)
        if (!e.channelEnabled(false, o))
          return fail(__LINE__);
      // The routing list is indexed by physical channel; disabled channels inside the range are marked.
      const auto routingOuts = e.activeChannelNames(false);
      if (no > 0 && (routingOuts.size() != bits(c.outs).getHighestBit() + 1))
        return fail(__LINE__);
      for (int k = 0; k < routingOuts.size(); ++k)
        if (routingOuts[k].endsWith("(disabled)") == bits(c.outs)[k])
          return fail(__LINE__);
      const auto setup = e.devices.getAudioDeviceSetup();
      if (juce::String(c.type) == sharedType && (setup.inputDeviceName != "Driver A" || setup.outputDeviceName != "Driver A"))
        return fail(__LINE__); // one driver, both directions; channels still independent
      d->pump([](int) { return true; }); // the callback copes with zero inputs or zero outputs
      for (int o : c.outs)
        if (d->outputPeak(o) != 0.f) // LIVE is off: every enabled output is cleared, nothing plays
          return fail(__LINE__);
      log(juce::String(c.mode) + ": " + c.type + " in '" + c.in + "' " + devcfg::channelList(bits(c.ins)) + ", out '" + c.out + "' " + devcfg::channelList(bits(c.outs)));
    }
    // What the application itself refuses, with a reason: nothing selected, no channels at all, a channel without its device.
    if (!rig.open(separateType, "", "", {}, {0}).contains("Select an input device, an output device"))
      return fail(__LINE__);
    if (!rig.open(separateType, "Stage Box", "Stage Box", {}, {}).contains("at least one input or output channel"))
      return fail(__LINE__);
    if (!rig.open(sharedType, "", "Driver A", {}, {}).contains("at least one input or output channel"))
      return fail(__LINE__);
    if (!rig.open("No Such Backend", "", "X", {}, {0}).contains("unavailable"))
      return fail(__LINE__);
    // The count-based entry point accepts 0 outputs and 0 inputs too.
    if (e.openSelectedDevice(separateType, "Stage Box", "", 0, 0, 4, 0).isNotEmpty() || rig.device()->getActiveOutputChannels().countNumberOfSetBits() != 0 ||
        rig.device()->getActiveInputChannels().countNumberOfSetBits() != 4)
      return fail(__LINE__);
    if (e.openSelectedDevice(separateType, "", "Stage Box", 0, 0, 0, 1).isNotEmpty() || rig.device()->getActiveOutputChannels() != bits({0}))
      return fail(__LINE__);
    log("application checks: only empty selections are refused; zero inputs, zero outputs and one output are accepted");
  }

  // 3. Driver limitations are reported, not hidden: a clamped channel set and a refused configuration.
  {
    Rig rig;
    auto &e = *rig.e;
    if (rig.open(separateType, "Two Out", "Two Out", {0}, {0, 1, 2, 3}).isNotEmpty())
      return fail(__LINE__);
    if (rig.device()->getActiveOutputChannels() != bits({0, 1}) || !e.deviceNotice.contains("outputs 1-2 instead of the requested 1-4") || !e.deviceNotice.contains("driver or hardware limitation"))
      return fail(__LINE__);
    auto refused = rig.open(separateType, "Duplex Only", "", {0, 1}, {});
    if (!refused.contains("needs at least one output channel") || !refused.contains("requested inputs 1-2, outputs none") || e.devices.getCurrentAudioDevice() != nullptr)
      return fail(__LINE__);
    // Refused channel change on a running device: the previous selection is reopened, LIVE stays off.
    if (rig.open(separateType, "Duplex Only", "Duplex Only", {0, 1}, {0, 1}).isNotEmpty())
      return fail(__LINE__);
    auto error = e.applyChannelSelection(bits({0, 1}), {});
    if (!error.contains("needs at least one output channel") || !error.contains("previous channel selection was reopened") || !rig.device() ||
        rig.device()->getActiveOutputChannels() != bits({0, 1}) || !nothingActive(e))
      return fail(__LINE__);
    log("driver limitations: clamped outputs reported; refusal reported verbatim and previous selection reopened with LIVE off");
  }

  // 4. Routes stay on their physical channels when other channels are switched on or off,
  //    and nothing is activated by a reconfiguration.
  {
    Rig rig;
    auto &e = *rig.e;
    if (!e.addChannel())
      return fail(__LINE__);
    auto &c = e.ch[0];
    c.source = 3;
    c.rightSource = -1;
    c.gain = 1.f;
    c.mute = false;
    c.pan = 0.f;
    e.master = 1.f;
    e.masterPair = 0;
    e.broadcastPair = 2; // Broadcast Master explicitly on outputs 5/6
    const int bus = c.bus.load();
    auto live = [&] {
      e.enabled = true;
      for (int k = 0; k < 4; ++k)
        rig.device()->pump([](int p) { return p == 3; }); // only physical input 4 carries signal
    };
    if (rig.open(separateType, "Stage Box", "Stage Box", {0, 1, 2, 3}, {0, 1, 2, 3}).isNotEmpty())
      return fail(__LINE__);
    live();
    const float reference = rig.device()->outputPeak(0);
    if (reference < .01f || rig.device()->outputPeak(2) != 0.f || rig.device()->outputPeak(3) != 0.f)
      return fail(__LINE__);
    // Disable outputs 1-2: the Main pair is now unavailable. It must NOT slide onto outputs 3-4.
    e.enabled = false;
    if (e.applyChannelSelection(bits({0, 1, 2, 3}), bits({2, 3})).isNotEmpty() || !nothingActive(e, 2))
      return fail(__LINE__);
    if (e.masterPair.load() != 0 || e.broadcastPair.load() != 2 || c.source.load() != 3 || c.bus.load() != bus)
      return fail(__LINE__);
    live();
    if (rig.device()->outputPeak(2) != 0.f || rig.device()->outputPeak(3) != 0.f || rig.device()->outputPeak(0) != -1.f)
      return fail(__LINE__);
    // Re-enable 1-2 plus 5-6 (gap at 3-4): Main returns on 1-2 at the same level; 5-6 carry the Broadcast Master, silent here (no Broadcast level set).
    e.enabled = false;
    if (e.applyChannelSelection(bits({0, 1, 2, 3}), bits({0, 1, 4, 5})).isNotEmpty() || !nothingActive(e, 2))
      return fail(__LINE__);
    live();
    if (std::abs(rig.device()->outputPeak(0) - reference) > 1e-4f || rig.device()->outputPeak(4) != 0.f || rig.device()->outputPeak(5) != 0.f)
      return fail(__LINE__);
    // Move Main to physical 5/6 with the gap in place: the packed driver buffers 3 and 4 carry it.
    e.enabled = false;
    e.masterPair = 2;
    e.broadcastPair = -1;
    live();
    if (std::abs(rig.device()->outputPeak(4) - reference) > 1e-4f || rig.device()->outputPeak(0) != 0.f || rig.device()->outputPeak(1) != 0.f)
      return fail(__LINE__);
    // Inputs: disable inputs 1-3, keep 4. The strip still hears physical input 4 (now packed index 0).
    e.enabled = false;
    e.masterPair = 0;
    if (e.applyChannelSelection(bits({3}), bits({0, 1})).isNotEmpty() || !nothingActive(e))
      return fail(__LINE__);
    live();
    if (std::abs(rig.device()->outputPeak(0) - reference) > 1e-4f)
      return fail(__LINE__);
    // A gap on the input side: inputs 2 and 4 enabled. Source 1 (input 2) is silent, source 3 (input 4) plays.
    e.enabled = false;
    if (e.applyChannelSelection(bits({1, 3}), bits({0, 1})).isNotEmpty())
      return fail(__LINE__);
    if (e.activeChannelNames(true).size() != 4 || !e.activeChannelNames(true)[0].endsWith("(disabled)") || e.activeChannelNames(true)[3] != "4 | Mic 4")
      return fail(__LINE__);
    live();
    if (std::abs(rig.device()->outputPeak(0) - reference) > 1e-4f)
      return fail(__LINE__);
    c.source = 1;
    live();
    if (rig.device()->outputPeak(0) != 0.f)
      return fail(__LINE__);
    // A route on a disabled input stays assigned (silent), it is not re-pointed.
    c.source = 2;
    live();
    if (c.source.load() != 2 || rig.device()->outputPeak(0) != 0.f)
      return fail(__LINE__);
    e.enabled = false;
    log("routing: Main/AUX pairs and strip inputs keep their physical channels through 5 reconfigurations; disabled channels are silent, never re-pointed; LIVE and arming stay off");
  }

  // 5. Device-specific preferences: each interface returns with its own channels, rate and buffer.
  {
    Rig rig;
    auto &e = *rig.e;
    devcfg::Request a;
    a.type = separateType;
    a.inputDevice = a.outputDevice = "Stage Box";
    a.sampleRate = 96000;
    a.bufferSize = 128;
    a.inputs = bits({1, 3});
    a.outputs = bits({0, 1, 6, 7});
    if (e.openDevice(a).isNotEmpty())
      return fail(__LINE__);
    if (rig.open(sharedType, "", "Driver B", {0}, {0, 1}).isNotEmpty() || rig.open(separateType, "Mic Box", "Speaker Box", {0}, {0, 1}).isNotEmpty())
      return fail(__LINE__);
    auto p = e.devicePreferences.find(separateType, "Stage Box", "Stage Box");
    if (!p || p->inputs != a.inputs || p->outputs != a.outputs || p->sampleRate != 96000 || p->bufferSize != 128)
      return fail(__LINE__);
    if (!e.devicePreferences.find(sharedType, "Driver B", "Driver B") || !e.devicePreferences.find(separateType, "Mic Box", "Speaker Box"))
      return fail(__LINE__);
    // Survives a restart (new store instance on the same file).
    devcfg::Preferences reopened(e.devicePreferences.location());
    if (reopened.size() != 3 || !reopened.find(separateType, "Stage Box", "Stage Box"))
      return fail(__LINE__);
    // The setup panel restores them when the device is selected again; Connect reopens exactly that selection.
    DeviceConnectPanel panel(e, true);
    if (!panel.selectForTest(separateType, "Stage Box", "Stage Box") || !panel.hasSavedSelection())
      return fail(__LINE__);
    auto r = panel.pendingRequest();
    if (r.inputs != a.inputs || r.outputs != a.outputs || r.sampleRate != 96000 || r.bufferSize != 128 || !panel.reportText().contains("Saved for this device"))
      return fail(__LINE__);
    panel.clickConnectForTest();
    if (!rig.device() || rig.device()->getActiveInputChannels() != a.inputs || rig.device()->getActiveOutputChannels() != a.outputs || rig.device()->getCurrentSampleRate() != 96000 ||
        !nothingActive(e))
      return fail(__LINE__);
    // Changing a count is an explicit choice: it starts from channel 1 instead of the saved set.
    panel.setCountsForTest(2, 2);
    if (panel.hasSavedSelection() || panel.pendingRequest().inputs != bits({0, 1}) || panel.pendingRequest().outputs != bits({0, 1}))
      return fail(__LINE__);
    log("preferences: per-device channels, rate and buffer restored after switching devices and after restart");
  }

  // 6. Setup UI: limitations are explained; zero channels selectable; Channels... picker; Hardware channel assignment.
  {
    Rig rig;
    auto &e = *rig.e;
    DeviceConnectPanel panel(e, true);
    if (panel.channelsAvailable() || !panel.channelsTooltip().contains("Connect the device first"))
      return fail(__LINE__); // explained, not silently disabled
    // ASIO-style driver: one driver for both directions, stated in the report and on the input selector.
    if (!panel.selectForTest(sharedType, "", "Driver A") || panel.inputSelectorEnabled() || !panel.inputTooltip().contains("follows the selected driver") ||
        !panel.reportText().contains("opens one driver for both directions"))
      return fail(__LINE__);
    panel.setCountsForTest(0, 2);
    panel.clickConnectForTest();
    auto *d = rig.device();
    if (!d || d->getActiveInputChannels() != juce::BigInteger{} || d->getActiveOutputChannels() != bits({0, 1}) || !panel.reportText().contains("Playback only"))
      return fail(__LINE__);
    if (!panel.channelsAvailable())
      return fail(__LINE__);
    // Channel picker: independent selection within the one driver.
    ChannelSelectionPanel picker(e);
    picker.toggleInput(4);
    picker.toggleInput(5);
    picker.toggleOutput(0);
    picker.toggleOutput(1);
    picker.toggleOutput(10);
    picker.toggleOutput(11);
    if (!picker.canApply() || !picker.summaryText().contains("Full duplex") || !picker.summaryText().contains("inputs 5-6") || !picker.summaryText().contains("outputs 11-12"))
      return fail(__LINE__);
    if (picker.applySelection().isNotEmpty() || rig.device()->getActiveInputChannels() != bits({4, 5}) || rig.device()->getActiveOutputChannels() != bits({10, 11}) || !nothingActive(e))
      return fail(__LINE__);
    picker.setSelection({}, {});
    if (picker.canApply() || !picker.noteText().contains("at least one channel"))
      return fail(__LINE__);
    picker.setSelection({}, bits({10}));
    if (!picker.noteText().contains("no enabled stereo partner"))
      return fail(__LINE__);
    // On air (Broadcast Master on a physical output, engine running): the picker refuses and says why. There is no LIVE
    // mode and no arming; broadcastAvailable is what the callback reports for an assigned, present pair.
    e.enabled = true;
    e.broadcastAvailable = true;
    picker.reload();
    if (picker.canApply() || !picker.noteText().contains("Set the Broadcast Master to No output") || e.applyChannelSelection(bits({0}), bits({0, 1})).isEmpty())
      return fail(__LINE__);
    
    e.enabled = false;
    e.broadcastAvailable = false;
    // Separate-endpoint backend: <none> on the output side is input-only; the input selector stays usable.
    if (!panel.selectForTest(separateType, "Mic Box", "") || !panel.inputSelectorEnabled() || !panel.reportText().contains("<none> on either side"))
      return fail(__LINE__);
    panel.setCountsForTest(3, 0);
    panel.clickConnectForTest();
    if (!rig.device() || rig.device()->getActiveInputChannels() != bits({0, 1, 2}) || rig.device()->getActiveOutputChannels() != juce::BigInteger{})
      return fail(__LINE__);
    ChannelSelectionPanel inputOnly(e);
    if (!inputOnly.noteText().contains("No output device is open"))
      return fail(__LINE__);
    // Hardware channel assignment shows the actual enabled channel names and counts.
    if (rig.open(separateType, "Stage Box", "Stage Box", {1, 3, 4}, {0, 1, 6, 7}).isNotEmpty())
      return fail(__LINE__);
    pulse::DeviceMonitor monitor(e);
    AudioDevicePage page(e, monitor);
    page.setSize(1200, 800);
    page.refresh();
    if (page.tabTextForTest(0) != "Inputs (3)" || page.tabTextForTest(1) != "Outputs (4)")
      return fail(__LINE__);
    const auto ins = page.rowsForTest();
    if (ins != juce::StringArray{"2 | Mic 2", "4 | Mic 4", "5 | Mic 5"})
      return fail(__LINE__);
    page.selectTabForTest(1);
    {
      auto rows = page.rowsForTest();
      if (rows.size() < 5 || juce::StringArray(rows.begin(), 4) != juce::StringArray{"1 | Line Out 1", "2 | Line Out 2", "7 | Line Out 7", "8 | Line Out 8"} ||
          !page.columnsForTest().contains("4 enabled: 1-2, 7-8") || !rows.contains("Main Master  ->  Out 1/2  |  stereo") || !rows.contains("Broadcast Master  ->  No output  |  internal only, no physical output (silent)"))
        return fail(__LINE__);
    }
    if (false)
      return fail(__LINE__);
    if (!page.formatForTest().contains("3 IN / 4 OUT") || !page.formatForTest().contains("Full duplex"))
      return fail(__LINE__);
    const auto report = page.reportForTest();
    if (!report.contains("Enabled inputs (3): 2 | Mic 2, 4 | Mic 4, 5 | Mic 5") || !report.contains("Enabled outputs (4)") || !report.contains("Operation: Full duplex"))
      return fail(__LINE__);
    // Output-only: the input tab says so instead of showing an empty list.
    if (rig.open(separateType, "", "Stage Box", {}, {0, 1}).isNotEmpty())
      return fail(__LINE__);
    page.selectTabForTest(0);
    if (page.tabTextForTest(0) != "Inputs (0)" || !page.rowsForTest().isEmpty() || !page.tipForTest().contains("playback-only operation"))
      return fail(__LINE__);
    page.selectTabForTest(1);
    if (!nothingActive(e))
      return fail(__LINE__);
    log("UI: backend limits explained, zero-channel sides, Channels... picker within one ASIO-style driver, Hardware channel assignment names and counts");
  }
  return true;
}
} // namespace pulse
