#pragma once
// Synthetic MIDI instrument for the live-instrument tests: outputs a constant
// 0.25 while any note is held (or NaN in `broken` mode) and logs every note
// event with its absolute sample position.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <bitset>
#include <vector>
#include "AudioEngine.h"
#include "PerformanceBench.h"

namespace pulse {

class TestSynth final : public juce::AudioPluginInstance {
 public:
  struct Event { juce::int64 sample; int pitch; bool on; };
  TestSynth() : AudioPluginInstance(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo())) {
    events.reserve(4096); controls.reserve(4096);
    auto p = std::make_unique<Level>(); level = p.get(); addHostedParameter(std::move(p));   // scales the output (1 = 0.25)
  }
  struct Level final : juce::AudioPluginInstance::HostedParameter {
    std::atomic<float> v{1.f};
    float get() const { return v.load(); }
    float getValue() const override { return v.load(); }
    void setValue(float x) override { v.store(juce::jlimit(0.f, 1.f, x)); }
    float getDefaultValue() const override { return 1.f; }
    juce::String getName(int n) const override { return juce::String("Level").substring(0, n); }
    juce::String getLabel() const override { return {}; }
    float getValueForText(const juce::String& t) const override { return t.getFloatValue(); }
    juce::String getParameterID() const override { return "level"; }
  };
  Level* level = nullptr;
  const juce::String getName() const override { return "Test synth"; }
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override {
    for (const auto meta : m) {
      const auto msg = meta.getMessage();
      if (msg.isNoteOnOrOff() && events.size() < events.capacity()) events.push_back({clock + meta.samplePosition, msg.getNoteNumber(), msg.isNoteOn()});
      if (msg.isController() && controls.size() < 4096) controls.push_back({clock + meta.samplePosition, 0, msg.getControllerNumber(), msg.getControllerValue()});
      if (msg.isPitchWheel() && controls.size() < 4096) controls.push_back({clock + meta.samplePosition, 1, 0, msg.getPitchWheelValue()});
      if (msg.isNoteOn()) held[(size_t)msg.getNoteNumber()] = true;
      else if (msg.isNoteOff()) held[(size_t)msg.getNoteNumber()] = false;
      else if (msg.isAllNotesOff()) held.reset();
    }
    const float v = broken.load() ? std::numeric_limits<float>::quiet_NaN() : held.any() ? 0.25f * level->get() : 0.f;
    for (int c = 0; c < b.getNumChannels(); ++c) juce::FloatVectorOperations::fill(b.getWritePointer(c), v, b.getNumSamples());
    clock += b.getNumSamples();
  }
  using AudioProcessor::processBlock;
  double getTailLengthSeconds() const override { return 0; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  juce::AudioProcessorEditor* createEditor() override { return nullptr; }
  bool hasEditor() const override { return false; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override {}
  void setStateInformation(const void*, int) override {}
  void fillInPluginDescription(juce::PluginDescription& d) const override { d.name = getName(); d.isInstrument = true; d.pluginFormatName = "Test"; d.fileOrIdentifier = "test-synth"; }

  std::vector<Event> events;
  struct Control { juce::int64 sample; int type, number, value; };
  std::vector<Control> controls;
  std::bitset<128> held;
  juce::int64 clock = 0;
  std::atomic<bool> broken{false};
};

// Crash-safe live instrument: MIDI reaches an instrument in a helper process and its sound
// comes back; when the instrument crashes, only it goes silent, the callback stays within
// its deadline, and it can be loaded again.
inline bool testSandboxInstrument() {
  using namespace juce;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  Engine e;
  bench::SyntheticDevice device(48000, 256, 2, 2);
  e.audioDeviceAboutToStart(&device);
  std::vector<float> zero(256), l(256), r(256);
  const float* ins[2]{zero.data(), zero.data()};
  float* outs[2]{l.data(), r.data()};
  double worstMs = 0, worstWaitMs = 0;
  auto block = [&] {
    const auto t0 = Time::getMillisecondCounterHiRes();
    e.audioDeviceIOCallbackWithContext(ins, 2, outs, 2, 256, {});
    const double took = Time::getMillisecondCounterHiRes() - t0;
    if (took > worstMs) { worstMs = took; if (auto* sb = e.instrument.sandboxed()) worstWaitMs = sb->lastWaitMs(); }
    Thread::sleep(5);
  };
  auto now = [] { return Time::getMillisecondCounterHiRes() * 0.001; };
  auto play = [&](bool on) { e.instrument.collector.addMessageToQueue((on ? MidiMessage::noteOn(1, 60, .8f) : MidiMessage::noteOff(1, 60)).withTimeStamp(now())); };
  if (e.instrument.load(e.pluginFormats, sandbox::TestSandboxEffect::description("synth"), true).isNotEmpty() || !e.instrument.sandboxed()) return fail(__LINE__);
  for (int k = 0; k < 5; ++k) block();
  if (e.instrument.peak.load() > 1e-6f) return fail(__LINE__);
  play(true);
  int k = 0;
  for (; k < 50 && std::abs(e.instrument.leftChannel()[128] - .25f) > 1e-6f; ++k) block();
  if (k >= 50) return fail(__LINE__);
  play(false);
  for (k = 0; k < 50 && e.instrument.leftChannel()[128] != 0.f; ++k) block();
  if (k >= 50 || e.instrument.stopped()) return fail(__LINE__);
  testLogLine("sandboxed instrument: note on/off through the helper, worst callback " + String(worstMs, 2) + " ms (block 5.33 ms)");
  // A crashing instrument: the helper dies on the next note; the host keeps running.
  if (e.instrument.load(e.pluginFormats, sandbox::TestSandboxEffect::description("synthcrash"), true).isNotEmpty()) return fail(__LINE__);
  for (int i = 0; i < 5; ++i) block();
  worstMs = 0;
  // The device calls back on a high-priority audio thread; measure the crash the same way, so
  // the timing reflects the callback rather than this test thread losing the CPU while the
  // dying helper (and the OS crash reporter) run.
  struct AudioPriorityRunner : Thread {
    std::function<void()> fn;
    explicit AudioPriorityRunner(std::function<void()> f) : Thread("Test audio callback"), fn(std::move(f)) {}
    void run() override { fn(); }
  } runner([&] { play(true); for (k = 0; k < 200 && !e.instrument.stopped(); ++k) block(); });
  // Scheduled like a device callback thread: one period per block, at most the block to run.
  const bool realtime = runner.startRealtimeThread(Thread::RealtimeOptions{}.withPriority(9).withPeriodMs(256 / 48.0)
                                                     .withProcessingTimeMs(256 / 48.0 * .5).withMaximumProcessingTimeMs(256 / 48.0));
  if (!realtime) runner.startThread(Thread::Priority::highest);
  runner.waitForThreadToExit(-1);
  testLogLine("crashing instrument: stopped after " + String(k) + " blocks, worst callback " + String(worstMs, 2) + " ms (helper wait " + String(worstWaitMs, 2) + " ms)"
              + (realtime ? " (realtime thread)" : " (highest-priority thread; realtime not permitted)"));
  if (!e.instrument.stopped() || e.instrument.leftChannel()[0] != 0.f) return fail(__LINE__);
  if (worstMs > 256 / 48.0 * .9) return fail(__LINE__);                      // never past the device deadline
  if (e.instrument.load(e.pluginFormats, sandbox::TestSandboxEffect::description("synth"), true).isNotEmpty() || e.instrument.stopped()) return fail(__LINE__);
  play(true);
  for (k = 0; k < 50 && std::abs(e.instrument.leftChannel()[128] - .25f) > 1e-6f; ++k) block();
  if (k >= 50) return fail(__LINE__);
  e.instrument.unload();
  e.audioDeviceStopped();
  return true;
}

}  // namespace pulse
