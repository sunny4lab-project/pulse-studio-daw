#pragma once
// Live virtual instrument (VSTi / AU instrument) played from MIDI inputs and from
// the Arrangement, in the device callback.
//
// - MIDI from every enabled input arrives through `collector` (JUCE's
//   MidiMessageCollector, safe to feed from the MIDI thread).
// - Notes of Arrangement tracks set to "Live instrument" are scheduled from the
//   transport position each block, so playback and live playing share one plugin.
// - The output appears to the mixer as two virtual inputs (inputIndex, +1),
//   "Live instrument L/R", so it gets a channel strip, inserts, buses, broadcast.
// - While overdub is armed and the transport plays, incoming note on/off events
//   are stamped with their timeline frame (minus the output latency, so a note
//   lands where the player heard it) and queued for the message thread.
//
// The plugin runs in-process: loading uses the same crash marker / quarantine
// as insert effects, and a block with invalid output is replaced by silence.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <bitset>
#include <memory>
#include <vector>
#include "TimelineMusic.h"
#include "PluginSafety.h"
#include "InsertRack.h"
#include "PluginSandbox.h"
#include "TimelineSource.h"

namespace pulse {

struct RecordedMidiEvent {
  Frame frame = 0;
  int pitch = 60;
  float velocity = 0.f;
  bool on = false;
  int control = -1;   // -1 note; 0 controller (pitch = CC number, value); 1 pitch bend (value)
  int value = 0;
};

// Instrument rack: independent live instruments (slots). Slot k is played by Arrangement
// tracks whose voice is liveInstrumentVoice + k, appears to the mixer as virtual inputs
// inputFor(k), +1, takes MIDI from its own input assignment, and can run crash-safe.
// (instrumentSlots, instrumentAutomationSlot and isInstrumentVoice() are in TimelineMusic.h.)

class LiveInstrument {
 public:
  static constexpr int inputIndex = 256;  // slot 0 virtual input L; R is inputIndex + 1
  static constexpr int inputFor(int slot) { return inputIndex + 2 * slot; }
  static constexpr int virtualInputs = 2 * instrumentSlots;
  static constexpr int maxBlock = 8192;
  static constexpr double clock = 48000.0;  // timeline frames per second

  juce::MidiMessageCollector collector;

  LiveInstrument() {
    left.assign(maxBlock, 0.f);
    right.assign(maxBlock, 0.f);
    work.setSize(2, maxBlock);
    midi.ensureSize(4096);
    collector.reset(48000.0);
  }
  ~LiveInstrument() { unload(); }

  // ---------------------------------------------------------------- message thread
  // sandboxed: host it in a helper process (PluginSandbox.h) so a crash or hang only silences it.
  // state: restored before the instrument goes live (project recall), so it is never set while it plays.
  juce::String load(juce::AudioPluginFormatManager& formats, const juce::PluginDescription& d, bool sandboxed, const juce::MemoryBlock* state) {
    if (!d.isInstrument) return "Choose a virtual instrument (a VST3 or AU instrument).";
    if (pluginsafety::isQuarantined(d)) return pluginsafety::quarantineMessage(d);
    juce::String error;
    std::unique_ptr<juce::AudioPluginInstance> next;
    if (sandboxed) next = sandbox::SandboxedPlugin::create(d, rate, block, error);
    else {
      pluginsafety::LoadGuard guard(d);
      next = formats.createPluginInstance(d, rate, block, error);
    }
    if (!next) return error.isEmpty() ? juce::String("The instrument could not be opened.") : error;
    if (state && state->getSize() > 0) { next->prepareToPlay(rate, block); next->setStateInformation(state->getData(), (int)state->getSize()); }
    return adopt(std::move(next), d);
  }
  juce::String load(juce::AudioPluginFormatManager& formats, const juce::PluginDescription& d, bool sandboxed = false) {
    return load(formats, d, sandboxed, nullptr);
  }
  // Takes an already created instance (also used by tests with a synthetic synth).
  juce::String adopt(std::unique_ptr<juce::AudioPluginInstance> next, const juce::PluginDescription& d) {
    if (!next) return "No instrument.";
    if (!next->acceptsMidi() || next->getTotalNumOutputChannels() < 1) return "This plugin does not accept MIDI or has no audio outputs.";
    next->prepareToPlay(rate, block);
    const int channels = std::max({2, next->getTotalNumInputChannels(), next->getTotalNumOutputChannels()});
    juce::AudioBuffer<float> buffer(channels, maxBlock);
    std::unique_ptr<juce::AudioPluginInstance> old;
    {
      const juce::SpinLock::ScopedLockType lock(mutex);
      std::swap(work, buffer);
      old = std::move(plugin);
      plugin = std::move(next);
      present = true;
      fault = false;
      resetPlayback = true;
    }
    if (old) old->releaseResources();
    description = d;
    return {};
  }

  void unload() {
    std::unique_ptr<juce::AudioPluginInstance> old;
    {
      const juce::SpinLock::ScopedLockType lock(mutex);
      old = std::move(plugin);
      present = false;
    }
    if (old) old->releaseResources();
    description = {};
    peak = 0.f;
  }

  bool loaded() const { return present.load(std::memory_order_acquire); }
  juce::String name() const { return loaded() ? description.name : juce::String(); }
  juce::AudioPluginInstance* instance() const { return plugin.get(); }
  // Crash-safe hosting state (message thread).
  sandbox::SandboxedPlugin* sandboxed() const { return dynamic_cast<sandbox::SandboxedPlugin*>(plugin.get()); }
  bool stopped() const { auto* s = sandboxed(); return s && s->stopped(); }
  const juce::PluginDescription& loadedDescription() const { return description; }

  // From audioDeviceAboutToStart (message thread, audio stopped).
  void prepare(double sampleRate, int blockSize) {
    rate = sampleRate > 0 ? sampleRate : 48000.0;
    block = std::clamp(blockSize, 16, maxBlock);
    collector.reset(rate);
    const juce::SpinLock::ScopedLockType lock(mutex);
    if (plugin) plugin->prepareToPlay(rate, block);
    resetPlayback = true;
  }

  // The instrument track's mix: gain, pan, mute (mute also covers "another track is soloed"),
  // gain/pan automation and automation of the instrument's own parameters. Defaults are unity.
  struct TrackMix {
    float gain = 1.f, pan = 0.f;
    bool mute = false;
    std::vector<AutomationPoint> gainAutomation, panAutomation;
    std::vector<PluginAutomation> parameters;   // slot == instrumentAutomationSlot
  };
  // Notes the Arrangement plays through this instrument (all tracks set to it).
  void setNotes(std::vector<MidiNote> notes, std::vector<MidiControl> controls = {}) { setNotes(std::move(notes), std::move(controls), TrackMix()); }
  void setNotes(std::vector<MidiNote> notes, std::vector<MidiControl> controls, TrackMix mix) {
    std::sort(notes.begin(), notes.end(), [](const MidiNote& a, const MidiNote& b) { return a.start < b.start; });
    std::stable_sort(controls.begin(), controls.end(), [](const MidiControl& a, const MidiControl& b) { return a.frame < b.frame; });
    auto set = std::make_shared<NoteSet>();
    for (auto& n : notes) set->maxLength = std::max(set->maxLength, n.length);
    set->notes = std::move(notes);
    set->controls = std::move(controls);
    mix.parameters.erase(std::remove_if(mix.parameters.begin(), mix.parameters.end(), [](const PluginAutomation& l) { return l.slot != instrumentAutomationSlot; }), mix.parameters.end());
    if ((int)mix.parameters.size() > maxParameterLanes) mix.parameters.resize((std::size_t)maxParameterLanes);
    set->mix = std::move(mix);
    std::shared_ptr<const NoteSet> old;
    {
      const juce::SpinLock::ScopedLockType lock(mutex);
      old = std::move(playbackNotes);
      playbackNotes = std::move(set);
      resetPlayback = true;
    }
  }
  // Replaces only the track mix and parameter lanes (live automation edits while playing):
  // sounding notes are left alone.
  void setMix(TrackMix mix) {
    mix.parameters.erase(std::remove_if(mix.parameters.begin(), mix.parameters.end(), [](const PluginAutomation& l) { return l.slot != instrumentAutomationSlot; }), mix.parameters.end());
    if ((int)mix.parameters.size() > maxParameterLanes) mix.parameters.resize((std::size_t)maxParameterLanes);
    auto set = std::make_shared<NoteSet>();
    {
      const juce::SpinLock::ScopedLockType lock(mutex);
      if (playbackNotes) { set->notes = playbackNotes->notes; set->controls = playbackNotes->controls; set->maxLength = playbackNotes->maxLength; }
    }
    set->mix = std::move(mix);
    std::shared_ptr<const NoteSet> old;
    const juce::SpinLock::ScopedLockType lock(mutex);
    old = std::move(playbackNotes);
    playbackNotes = std::move(set);
    parametersChanged = true;
  }
  TrackMix trackMix() const { const juce::SpinLock::ScopedLockType lock(mutex); return playbackNotes ? playbackNotes->mix : TrackMix(); }
  int playbackNoteCount() const { return playbackNotes ? (int)playbackNotes->notes.size() : 0; }
  int playbackControlCount() const { return playbackNotes ? (int)playbackNotes->controls.size() : 0; }

  // Recorded events since the last call (message thread).
  void drain(std::vector<RecordedMidiEvent>& out) {
    const auto scope = fifo.read(fifo.getNumReady());
    for (int i = 0; i < scope.blockSize1; ++i) out.push_back(events[(std::size_t)(scope.startIndex1 + i)]);
    for (int i = 0; i < scope.blockSize2; ++i) out.push_back(events[(std::size_t)(scope.startIndex2 + i)]);
  }

  // MIDI input assignment (message thread writes, MIDI thread reads): device identifier hash
  // (0 = every enabled input) and channel (0 = omni, 1-16).
  std::atomic<juce::int64> midiDeviceHash{0};
  std::atomic<int> midiChannel{0};
  juce::String midiDevice;   // identifier, message thread (UI, project)
  void setMidiInput(const juce::String& deviceIdentifier, int channel) {
    midiDevice = deviceIdentifier;
    midiDeviceHash = deviceIdentifier.isEmpty() ? 0 : (juce::int64)deviceIdentifier.hashCode64() | 1;
    midiChannel = std::clamp(channel, 0, 16);
  }
  // MIDI thread: does a message from `sourceHash` belong to this instrument?
  bool acceptsMidi(juce::int64 sourceHash, const juce::MidiMessage& m) const {
    const auto want = midiDeviceHash.load(std::memory_order_relaxed);
    if (want != 0 && want != (sourceHash | 1)) return false;
    const int channel = midiChannel.load(std::memory_order_relaxed);
    return channel == 0 || m.getChannel() == 0 || m.getChannel() == channel;
  }

  std::atomic<bool> recording{false};
  std::atomic<int> outputLatency{0};   // samples, set from the device
  std::atomic<float> peak{0.f};
  std::atomic<bool> fault{false};      // last block had invalid output
  std::atomic<int> droppedEvents{0};

  // ---------------------------------------------------------------- audio thread
  // Renders n samples into left()/right(). `seconds` is the transport position of
  // the first sample of this block.
  // held: the transport is not expected to advance this block (its read-ahead is not ready),
  // so Arrangement notes wait with it instead of running ahead of the audio.
  void render(int n, bool playing, double seconds, bool held = false) {
    if (n <= 0 || n > maxBlock) return;
    std::fill(left.begin(), left.begin() + n, 0.f);
    std::fill(right.begin(), right.begin() + n, 0.f);
    midi.clear();
    collector.removeNextBlockOfMessages(midi, n);

    const Frame start = (Frame)std::llround(seconds * clock);
    const Frame end = start + (Frame)std::llround(n * clock / rate);
    if (recording.load(std::memory_order_relaxed) && playing) {
      const int latency = outputLatency.load(std::memory_order_relaxed);
      for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const Frame at = std::max<Frame>(0, start + (Frame)std::llround((meta.samplePosition - latency) * clock / rate));
        if (m.isNoteOnOrOff()) push({at, m.getNoteNumber(), m.isNoteOn() ? m.getFloatVelocity() : 0.f, m.isNoteOn()});
        else if (m.isController()) push({at, m.getControllerNumber(), 0.f, false, 0, m.getControllerValue()});   // sustain = CC 64
        else if (m.isPitchWheel()) push({at, 0, 0.f, false, 1, m.getPitchWheelValue()});
      }
    }

    const juce::SpinLock::ScopedTryLockType lock(mutex);
    if (!lock.isLocked() || !plugin) { peak = 0.f; wasPlaying = playing; return; }

    // Arrangement notes: stop what is sounding on stop or jump, then schedule this window.
    // A transport waiting for its read-ahead does not advance: hold, don't treat it as a jump.
    // If it advanced less than a block (catching up), schedule only the part not yet covered.
    // A held block is predicted; a block whose start did not move after an unpredicted hold
    // is detected afterwards (the position repeats).
    const bool stalled = playing && wasPlaying && (held || (start == lastStart && !heldLast));
    const Frame behind = expectedStart - start;
    // Lagging: advanced less than a block (catching up). Resumed: the previous block was held
    // but the transport did move (partial read-ahead); cover the part skipped from where we held.
    const bool lagging = playing && wasPlaying && !stalled
                         && ((behind > 2 && behind <= end - start) || (heldLast && behind < -2 && -behind <= heldFrames + (end - start)));
    const bool jumped = playing && wasPlaying && !stalled && !lagging && std::llabs(behind) > 2;
    const Frame from = lagging ? expectedStart : start;
    if (resetPlayback || (wasPlaying && !playing) || jumped) {
      for (int p = 0; p < 128; ++p) if (sounding[(std::size_t)p]) midi.addEvent(juce::MidiMessage::noteOff(1, p), 0);
      sounding.reset();
      if (controlsSent) {   // release sustain and centre pitch bend played back from the Arrangement
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
        midi.addEvent(juce::MidiMessage::pitchWheel(1, 8192), 0);
        controlsSent = false;
      }
      resetPlayback = false;
      lastParameter.fill(-1.f);
    }
    if (parametersChanged) { lastParameter.fill(-1.f); parametersChanged = false; }
    if (playing && !stalled && playbackNotes && !playbackNotes->controls.empty()) {
      const auto& v = playbackNotes->controls;
      auto it = std::lower_bound(v.begin(), v.end(), from, [](const MidiControl& c, Frame f) { return c.frame < f; });
      for (; it != v.end() && it->frame < end; ++it) {
        const int at = std::clamp((int)((it->frame - start) * rate / clock), 0, n - 1);
        midi.addEvent(it->type == 1 ? juce::MidiMessage::pitchWheel(1, it->value) : juce::MidiMessage::controllerEvent(1, it->number, it->value), at);
        controlsSent = true;
      }
    }
    if (playing && !stalled && playbackNotes && !playbackNotes->notes.empty()) {
      const auto& v = playbackNotes->notes;
      auto offset = [&](Frame f) { return std::clamp((int)((f - start) * rate / clock), 0, n - 1); };
      auto first = std::lower_bound(v.begin(), v.end(), from - playbackNotes->maxLength, [](const MidiNote& a, Frame f) { return a.start < f; });
      for (auto it = first; it != v.end() && it->start < end; ++it) {   // note-offs first
        const Frame stop = it->start + it->length;
        if (stop >= from && stop < end && sounding[(std::size_t)it->pitch]) {
          midi.addEvent(juce::MidiMessage::noteOff(1, it->pitch), offset(stop));
          sounding[(std::size_t)it->pitch] = false;
        }
      }
      for (auto it = first; it != v.end() && it->start < end; ++it) {
        if (it->start >= from) {
          midi.addEvent(juce::MidiMessage::noteOn(1, it->pitch, std::clamp(it->velocity, 0.f, 1.f)), offset(it->start));
          sounding[(std::size_t)it->pitch] = it->start + it->length >= end;
          if (!sounding[(std::size_t)it->pitch]) midi.addEvent(juce::MidiMessage::noteOff(1, it->pitch), offset(it->start + it->length));
        }
      }
    }
    if (!stalled) expectedStart = lagging ? std::max(expectedStart, end) : end;
    lastStart = start;
    heldLast = playing && held;
    heldFrames = stalled && held ? heldFrames + (end - start) : 0;
    wasPlaying = playing;

    // Automation of the instrument's own parameters, at the start of the block while playing.
    if (playing && !stalled && playbackNotes && !playbackNotes->mix.parameters.empty()) {
      const auto& params = plugin->getParameters();
      const auto& lanes = playbackNotes->mix.parameters;
      for (std::size_t i = 0; i < lanes.size() && i < lastParameter.size(); ++i) {
        if (!juce::isPositiveAndBelow(lanes[i].parameter, params.size())) continue;
        auto* param = params[lanes[i].parameter];
        const float v = std::clamp(automationAt(lanes[i].points, from, param->getValue()), 0.f, 1.f);
        if (std::abs(v - lastParameter[i]) > 1e-5f) { param->setValue(v); lastParameter[i] = v; }
      }
    }

    juce::AudioBuffer<float> view(work.getArrayOfWritePointers(), work.getNumChannels(), n);
    view.clear();
    plugin->processBlock(view, midi);
    const bool stereo = plugin->getTotalNumOutputChannels() > 1;
    float* ptrs[2] = {view.getWritePointer(0), view.getWritePointer(stereo ? 1 : 0)};
    if (invalidPluginOutput(ptrs, n)) { fault = true; peak = 0.f; return; }
    fault = false;
    std::copy(ptrs[0], ptrs[0] + n, left.begin());
    std::copy(ptrs[1], ptrs[1] + n, right.begin());
    // Track gain / pan / mute (and their automation), ramped across the block. Unity by default,
    // so an instrument without a track sounds exactly as before.
    {
      float g = 1.f, pan = 0.f;
      if (playbackNotes) {
        const auto& mx = playbackNotes->mix;
        g = mx.mute ? 0.f : (playing ? automationAt(mx.gainAutomation, start, mx.gain) : mx.gain);
        pan = std::clamp(playing ? automationAt(mx.panAutomation, start, mx.pan) : mx.pan, -1.f, 1.f);
      }
      const float targetL = g * std::min(1.f, 1.f - pan), targetR = g * std::min(1.f, 1.f + pan);
      if (targetL != 1.f || targetR != 1.f || mixL != 1.f || mixR != 1.f) {
        const float stepL = (targetL - mixL) / (float)n, stepR = (targetR - mixR) / (float)n;
        for (int i = 0; i < n; ++i) { mixL += stepL; mixR += stepR; left[(std::size_t)i] *= mixL; right[(std::size_t)i] *= mixR; }
      }
      mixL = targetL; mixR = targetR;
    }
    float p = 0.f;
    for (int i = 0; i < n; ++i) p = std::max(p, std::max(std::abs(left[(std::size_t)i]), std::abs(right[(std::size_t)i])));
    peak = std::max(p, peak.load() * 0.9f);
  }

  const float* leftChannel() const { return left.data(); }
  const float* rightChannel() const { return right.data(); }

 private:
  static constexpr int maxParameterLanes = 64;
  struct NoteSet { std::vector<MidiNote> notes; std::vector<MidiControl> controls; Frame maxLength = 0; TrackMix mix; };
  float mixL = 1.f, mixR = 1.f;
  bool parametersChanged = false;
  std::array<float, maxParameterLanes> lastParameter = [] { std::array<float, maxParameterLanes> a{}; a.fill(-1.f); return a; }();
  bool controlsSent = false;
  void push(const RecordedMidiEvent& e) {
    const auto scope = fifo.write(1);
    if (scope.blockSize1 > 0) events[(std::size_t)scope.startIndex1] = e;
    else droppedEvents.fetch_add(1, std::memory_order_relaxed);
  }

  mutable juce::SpinLock mutex;
  std::unique_ptr<juce::AudioPluginInstance> plugin;
  std::atomic<bool> present{false};
  juce::PluginDescription description;
  std::shared_ptr<const NoteSet> playbackNotes;
  double rate = 48000.0;
  int block = 512;
  std::vector<float> left, right;
  juce::AudioBuffer<float> work;
  juce::MidiBuffer midi;
  std::bitset<128> sounding;
  Frame expectedStart = 0, lastStart = -1;
  bool heldLast = false;
  Frame heldFrames = 0;
  bool wasPlaying = false, resetPlayback = true;
  juce::AbstractFifo fifo{4096};
  std::array<RecordedMidiEvent, 4096> events{};
};

// Turns recorded on/off events into notes (message thread).
class MidiOverdub {
 public:
  void add(const RecordedMidiEvent& e) {
    if (e.control >= 0) {   // controllers and pitch bend are kept as they arrive
      MidiControl c{e.frame, e.control, e.control == 1 ? 0 : e.pitch, e.value};
      if (validControl(c, timelineLimit)) controls.push_back(c);
      return;
    }
    if (e.pitch < 0 || e.pitch > 127) return;
    auto& h = held[(std::size_t)e.pitch];
    if (h.start >= 0 && e.frame > h.start) take.push_back({h.start, e.frame - h.start, e.pitch, h.velocity});
    h = {};
    if (e.on && e.velocity > 0.f) h = {e.frame, e.velocity};
  }
  // Closes notes still held at `frame` and returns the take.
  std::vector<MidiNote> finish(Frame frame) {
    for (int p = 0; p < 128; ++p) {
      auto& h = held[(std::size_t)p];
      if (h.start >= 0 && frame > h.start) take.push_back({h.start, frame - h.start, p, h.velocity});
      h = {};
    }
    std::vector<MidiNote> out;
    out.swap(take);
    std::sort(out.begin(), out.end(), [](const MidiNote& a, const MidiNote& b) { return a.start < b.start; });
    return out;
  }
  // Controllers recorded since the last call, in time order.
  std::vector<MidiControl> takeControls() {
    std::vector<MidiControl> out;
    out.swap(controls);
    std::stable_sort(out.begin(), out.end(), [](const MidiControl& a, const MidiControl& b) { return a.frame < b.frame; });
    return out;
  }
  bool empty() const {
    if (!take.empty() || !controls.empty()) return false;
    for (auto& h : held) if (h.start >= 0) return false;
    return true;
  }
  int noteCount() const { return (int)take.size(); }
  void clear() { take.clear(); controls.clear(); for (auto& h : held) h = {}; }

 private:
  struct Held { Frame start = -1; float velocity = 0.f; };
  std::array<Held, 128> held{};
  std::vector<MidiNote> take;
  std::vector<MidiControl> controls;
};

}  // namespace pulse
