#pragma once
// Synthetic MIDI instrument for the live-instrument tests: outputs a constant
// 0.25 while any note is held (or NaN in `broken` mode) and logs every note
// event with its absolute sample position.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <bitset>
#include <vector>

namespace pulse {

class TestSynth final : public juce::AudioPluginInstance {
 public:
  struct Event { juce::int64 sample; int pitch; bool on; };
  TestSynth() : AudioPluginInstance(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo())) { events.reserve(4096); }
  const juce::String getName() const override { return "Test synth"; }
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override {
    for (const auto meta : m) {
      const auto msg = meta.getMessage();
      if (msg.isNoteOnOrOff() && events.size() < events.capacity()) events.push_back({clock + meta.samplePosition, msg.getNoteNumber(), msg.isNoteOn()});
      if (msg.isNoteOn()) held[(size_t)msg.getNoteNumber()] = true;
      else if (msg.isNoteOff()) held[(size_t)msg.getNoteNumber()] = false;
      else if (msg.isAllNotesOff()) held.reset();
    }
    const float v = broken.load() ? std::numeric_limits<float>::quiet_NaN() : held.any() ? 0.25f : 0.f;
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
  std::bitset<128> held;
  juce::int64 clock = 0;
  std::atomic<bool> broken{false};
};

}  // namespace pulse
