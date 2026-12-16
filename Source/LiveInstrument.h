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
#include "SourceId.h"
#include "PluginSafety.h"
#include "InsertRack.h"
#include "PluginSandbox.h"
#include "TimelineSource.h"
#include "MidiEffects.h"

namespace pulse {

struct RecordedMidiEvent {
  Frame frame = 0;
  int pitch = 60;
  float velocity = 0.f;
  bool on = false;
  int control = -1;   // -1 note; 0 controller (pitch = CC number, value); 1 pitch bend (value); 2 channel pressure; 3 poly pressure (pitch, value)
  int value = 0;
  int channel = 0;    // MIDI channel 1-16 it arrived on (Phase 8: MPE and multi-channel recording); 0 = unknown
};

// Phase 8: the MIDI side of an instrument slot besides its notes: the live MIDI effect chain (applied to MIDI
// input; Arrangement notes are rendered through the same chain on the message thread), the tempo map for
// time-based effects, and MPE.
struct LiveMidiSetup {
  std::vector<midi::Effect> effects;
  midi::Scale scale;
  launch::TempoMap tempo;
  bool mpe = false;
  int bendRange = 48;
};

// Phase 9 (INST-P9-01) live performance settings of a rack slot: keyboard split (key range), velocity window,
// transpose, slot volume and whether the slot takes new notes. Written on the message thread, read by the MIDI
// thread(s) and the audio thread. Every note-on records what it was sent as, so its note-off reaches the same note
// even if the range or transpose changed while the key was held (no stuck notes during transitions).
struct SlotPerformance {
  std::atomic<int> keyLow{0}, keyHigh{127}, velLow{1}, velHigh{127}, transpose{0};
  std::atomic<float> volume{1.f};
  std::atomic<bool> enabled{true};   // false: no new notes; sounding notes, pedals and tails continue
  std::array<std::array<std::atomic<int>, 128>, 16> sentAs;
  SlotPerformance() { for (auto& c : sentAs) for (auto& k : c) k.store(-1); }
  bool isDefault() const { return keyLow.load() == 0 && keyHigh.load() == 127 && velLow.load() == 1 && velHigh.load() == 127 && transpose.load() == 0 && volume.load() == 1.f && enabled.load(); }
  void reset() { keyLow = 0; keyHigh = 127; velLow = 1; velHigh = 127; transpose = 0; volume = 1.f; enabled = true; }
  // MIDI thread: false = the message is not for this slot.
  bool route(juce::MidiMessage& m) {
    if (!m.isNoteOnOrOff() && !m.isAftertouch()) return true;
    const int c = m.getChannel() - 1; if (c < 0 || c > 15) return true;
    const int key = m.getNoteNumber(); auto& sent = sentAs[(size_t)c][(size_t)key];
    if (m.isNoteOn()) {
      const int v = m.getVelocity();
      if (!enabled.load(std::memory_order_relaxed) || key < keyLow.load(std::memory_order_relaxed) || key > keyHigh.load(std::memory_order_relaxed) || v < velLow.load(std::memory_order_relaxed) || v > velHigh.load(std::memory_order_relaxed)) return false;
      const int out = key + transpose.load(std::memory_order_relaxed); if (out < 0 || out > 127) return false;
      sent.store(out, std::memory_order_relaxed); m.setNoteNumber(out); return true;
    }
    if (m.isNoteOff()) { const int out = sent.exchange(-1, std::memory_order_relaxed); if (out < 0) return false; m.setNoteNumber(out); return true; }   // only to the note this slot started
    const int out = sent.load(std::memory_order_relaxed); if (out < 0) return false; m.setNoteNumber(out); return true;   // poly aftertouch follows its note
  }
};

// Instrument rack: independent live instruments (slots). Slot k is played by Arrangement
// tracks whose voice is liveInstrumentVoice + k, appears to the mixer as virtual inputs
// inputFor(k), +1, takes MIDI from its own input assignment, and can run crash-safe.
// (instrumentSlots, instrumentAutomationSlot and isInstrumentVoice() are in TimelineMusic.h.)

class LiveInstrument {
 public:
  // P3A-01: instruments live above every hardware channel (typed source ids, SourceId.h); was 256, which collided
  // with physical inputs on devices with more than 256 inputs.
  static constexpr int inputIndex = pulse::src::instrumentBase;  // slot 0 virtual input L; R is inputIndex + 1
  static constexpr int inputFor(int slot) { return inputIndex + 2 * slot; }
  static constexpr int virtualInputs = 2 * instrumentSlots;
  static_assert(instrumentSlots == pulse::src::maxInstrumentSlots && virtualInputs == pulse::src::instrumentChannels, "SourceId.h must match the rack");
  static constexpr int maxBlock = 8192;
  static constexpr double clock = 48000.0;  // timeline frames per second

  juce::MidiMessageCollector collector;

  LiveInstrument() {
    left.assign(maxBlock, 0.f);
    right.assign(maxBlock, 0.f);
    work.setSize(2, maxBlock);
    midi.ensureSize(4096);
    liveMidi.ensureSize(4096);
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
  juce::String name() const { if (!loaded()) return {}; if (description.pluginFormatName == "Pulse Native" && plugin && !sandboxed()) return plugin->getName(); return description.name; }   // native: current sound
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
  void setNotes(std::vector<MidiNote> notes, std::vector<MidiControl> controls, TrackMix mix) { setNotes(std::move(notes), std::move(controls), std::move(mix), LiveMidiSetup()); }
  void setNotes(std::vector<MidiNote> notes, std::vector<MidiControl> controls, TrackMix mix, const LiveMidiSetup& setup) {
    std::sort(notes.begin(), notes.end(), [](const MidiNote& a, const MidiNote& b) { return a.start < b.start; });
    std::stable_sort(controls.begin(), controls.end(), [](const MidiControl& a, const MidiControl& b) { return a.frame < b.frame; });
    auto set = std::make_shared<NoteSet>();
    for (auto& n : notes) set->maxLength = std::max(set->maxLength, n.length);
    set->notes = std::move(notes);
    set->controls = std::move(controls);
    mix.parameters.erase(std::remove_if(mix.parameters.begin(), mix.parameters.end(), [](const PluginAutomation& l) { return l.slot != instrumentAutomationSlot; }), mix.parameters.end());
    if ((int)mix.parameters.size() > maxParameterLanes) mix.parameters.resize((std::size_t)maxParameterLanes);
    set->mix = std::move(mix);
    set->tempo = setup.tempo;
    // The live chain is kept (with its state) when its configuration is unchanged, so held notes keep sounding.
    {
      std::shared_ptr<midi::fx::Chain> keep;
      { const juce::SpinLock::ScopedLockType lock(mutex); if (playbackNotes) keep = playbackNotes->chain; }
      bool anyEffect = false; for (auto& f : setup.effects) anyEffect |= !f.bypass;
      if (keep && keep->same(setup.effects, setup.scale)) set->chain = keep;
      else if (anyEffect) set->chain = std::make_shared<midi::fx::Chain>(setup.effects, setup.scale);
    }
    if (setup.mpe) for (auto& m : midi::mpeConfiguration(setup.bendRange)) set->mpeSetup.push_back(juce::MidiMessage(m[0], m[1], m[2]));
    set->mpe = setup.mpe;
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
      if (playbackNotes) { set->notes = playbackNotes->notes; set->controls = playbackNotes->controls; set->maxLength = playbackNotes->maxLength; set->chain = playbackNotes->chain; set->tempo = playbackNotes->tempo; set->mpe = playbackNotes->mpe; set->mpeSent = true; }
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
  // Phase 8: is a live MIDI effect chain active on this slot? (message thread, for status text and tests)
  bool liveEffectsActive() const { const juce::SpinLock::ScopedLockType lock(mutex); return playbackNotes && playbackNotes->chain && playbackNotes->chain->active(); }
  bool mpeEnabled() const { const juce::SpinLock::ScopedLockType lock(mutex); return playbackNotes && playbackNotes->mpe; }
  // Does the loaded instrument declare MPE support? (MPE data is sent either way; this is shown to the user.)
  bool instrumentSupportsMpe() const { return loaded() && plugin && plugin->supportsMPE(); }

  // Note preview / keyboard audition (message thread): plays through this slot like MIDI input, so it never
  // touches the Arrangement or any output path. previewOff() or panic() ends it.
  void previewNote(int pitch, float velocity, int channel = 1) {
    if (pitch < 0 || pitch > 127) return;
    const int c = std::clamp(channel, 1, 16);
    collector.addMessageToQueue(juce::MidiMessage::noteOn(c, pitch, std::clamp(velocity, 1.f / 127.f, 1.f)).withTimeStamp(juce::Time::getMillisecondCounterHiRes() * .001));
    previewing[(std::size_t)c - 1][(std::size_t)pitch] = true;
  }
  void previewOff(int pitch, int channel = 1) {
    if (pitch < 0 || pitch > 127) return;
    const int c = std::clamp(channel, 1, 16);
    collector.addMessageToQueue(juce::MidiMessage::noteOff(c, pitch).withTimeStamp(juce::Time::getMillisecondCounterHiRes() * .001));
    previewing[(std::size_t)c - 1][(std::size_t)pitch] = false;
  }
  void previewAllOff() { for (int c = 0; c < 16; ++c) for (int p = 0; p < 128; ++p) if (previewing[(std::size_t)c][(std::size_t)p]) previewOff(p, c + 1); }
  // Ends every note this slot has sounding (Arrangement, live input, MIDI effects, previews) at the next block,
  // with sustain released and all-notes-off on every channel.
  void panic() { previewAllOff(); panicRequested.store(true, std::memory_order_release); }
  std::atomic<int> panics{0};   // blocks that executed a panic (tests)
  std::atomic<bool> catchUpJumps{false};   // set while cycle playback is on (Engine::setCycle)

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
  std::atomic<unsigned> midiSeen{0};   // PH12: MIDI messages that matched this slot's input assignment (activity light), loaded or not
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

  SlotPerformance perform;   // Phase 9: split / layer / transpose / volume (LivePerformance.h)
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
        const int c = m.getChannel();
        if (m.isNoteOnOrOff()) push({at, m.getNoteNumber(), m.isNoteOn() ? m.getFloatVelocity() : 0.f, m.isNoteOn(), -1, 0, c});
        else if (m.isController()) push({at, m.getControllerNumber(), 0.f, false, 0, m.getControllerValue(), c});   // sustain = CC 64
        else if (m.isPitchWheel()) push({at, 0, 0.f, false, 1, m.getPitchWheelValue(), c});
        else if (m.isChannelPressure()) push({at, 0, 0.f, false, 2, m.getChannelPressureValue(), c});
        else if (m.isAftertouch()) push({at, m.getNoteNumber(), 0.f, false, 3, m.getAfterTouchValue(), c});
      }
    }

    const juce::SpinLock::ScopedTryLockType lock(mutex);
    if (!lock.isLocked() || !plugin) { peak = 0.f; wasPlaying = playing; return; }

    // Phase 8: live MIDI input through the slot's MIDI effect chain (recording above keeps what was played).
    // Time-based effects follow the transport's beat grid while playing and a free-running clock otherwise; the
    // chain is flushed (all its notes ended) when that changes, on stop/jump and when the chain is replaced.
    {
      midi::fx::Chain* chain = playbackNotes && playbackNotes->chain ? playbackNotes->chain.get() : nullptr;
      const double rateNow = rate > 0 ? rate : 48000.0;
      const bool transportBase = playing;
      const double from = transportBase ? seconds : freeSeconds;
      const double to = from + n / rateNow;
      const bool rebase = transportBase != liveTransportBase || (transportBase && std::abs(from - liveExpected) > 2.0 / rateNow);
      auto sendOffs = [&](const midi::fx::Events& ev) { for (const auto& e : ev) if (e.kind == 0) addLive(e, from, rateNow, n); };
      if (chain != liveChain) {   // replaced (or removed): end what the previous chain started
        // notes played straight through (no chain before) keep sounding until their keys are released
        if (liveChain != nullptr) for (int c = 0; c < 16; ++c) for (int p = 0; p < 128; ++p) if (liveOut[(std::size_t)c][(std::size_t)p]) { liveMidi.addEvent(juce::MidiMessage::noteOff(c + 1, p), 0); liveOut[(std::size_t)c][(std::size_t)p] = false; }
        liveChain = chain;
        if (chain) chain->flush(from);
      } else if (chain && rebase) sendOffs(chain->flush(from));
      liveTransportBase = transportBase; liveExpected = to; freeSeconds += n / rateNow;
      if (chain && chain->active()) {
        int count = 0;
        for (const auto meta : midi) {
          if (count >= (int)liveIn.size()) { droppedEvents.fetch_add(1, std::memory_order_relaxed); continue; }
          const auto m = meta.getMessage();
          midi::fx::Event e; e.t = from + meta.samplePosition / rateNow; e.channel = (std::uint8_t)std::max(1, m.getChannel());
          if (m.isNoteOn()) { e.kind = 1; e.data1 = (std::uint8_t)m.getNoteNumber(); e.data2 = (std::uint8_t)std::max(1, (int)m.getVelocity()); keyDown[(std::size_t)e.channel - 1][e.data1] = true; }
          else if (m.isNoteOff()) { e.kind = 0; e.data1 = (std::uint8_t)m.getNoteNumber(); keyDown[(std::size_t)e.channel - 1][e.data1] = false; }
          else if (m.getRawDataSize() <= 3 && m.getChannel() > 0) { e.kind = 2; const auto* raw = m.getRawData(); e.status = raw[0]; e.data1 = m.getRawDataSize() > 1 ? raw[1] : 0; e.data2 = m.getRawDataSize() > 2 ? raw[2] : 0; }
          else continue;   // system messages are not passed to instruments
          liveIn[(std::size_t)count++] = e;
        }
        const auto& out = chain->process(liveIn.data(), count, from, to, transportBase ? playbackNotes->tempo : freeTempo(playbackNotes->tempo));
        midi.clear();
        for (const auto& e : out) addLive(e, from, rateNow, n);
      } else {
        for (const auto meta : midi) { const auto m = meta.getMessage(); if (m.getChannel() > 0 && m.isNoteOnOrOff()) { keyDown[(std::size_t)m.getChannel() - 1][(std::size_t)m.getNoteNumber()] = m.isNoteOn(); liveOut[(std::size_t)m.getChannel() - 1][(std::size_t)m.getNoteNumber()] = m.isNoteOn(); } }
      }
      if (!liveMidi.isEmpty()) { midi.addEvents(liveMidi, 0, n, 0); liveMidi.clear(); }
    }
    if (panicRequested.exchange(false, std::memory_order_acq_rel)) {
      for (int c = 0; c < 16; ++c) {
        for (int p = 0; p < 128; ++p) if (sounding[(std::size_t)c][(std::size_t)p] || liveOut[(std::size_t)c][(std::size_t)p]) midi.addEvent(juce::MidiMessage::noteOff(c + 1, p), n - 1);
        midi.addEvent(juce::MidiMessage::controllerEvent(c + 1, 64, 0), n - 1);
        midi.addEvent(juce::MidiMessage::allNotesOff(c + 1), n - 1);
        sounding[(std::size_t)c].reset(); liveOut[(std::size_t)c].reset(); keyDown[(std::size_t)c].reset();
      }
      if (liveChain) liveChain->flush(seconds);
      panics.fetch_add(1, std::memory_order_relaxed);
    }
    if (playbackNotes && playbackNotes->mpe && !mpeSentFor(playbackNotes.get())) {
      for (const auto& m : playbackNotes->mpeSetup) midi.addEvent(m, 0);
      mpeSent = playbackNotes.get();
    }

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
    // Cycle playback (Phase 8): after the jump back to the cycle start, notes that began in the part of the block
    // played after the jump are not lost; they start at the beginning of this block.
    // A predicted hold immediately after wrap can still advance if read-ahead
    // finishes during that callback. Remember the first post-seek window so
    // the next render does not skip notes at the loop head.
    const bool cycle = catchUpJumps.load(std::memory_order_relaxed);
    if (cycle && stalled && behind > end - start && heldJump < 0)
      heldJump = start;
    const Frame jumpStart = heldJump >= 0 && start >= heldJump && start - heldJump <= heldFrames
                            ? heldJump : start;
    const Frame from = lagging ? expectedStart : (jumped && cycle ? std::max<Frame>(0, jumpStart - (end - start)) : start);
    if (!cycle || !stalled) heldJump = -1;
    if (resetPlayback || (wasPlaying && !playing) || jumped) {
      for (int c = 0; c < 16; ++c) {
        if (sounding[(std::size_t)c].none()) continue;
        for (int p = 0; p < 128; ++p) if (sounding[(std::size_t)c][(std::size_t)p]) midi.addEvent(juce::MidiMessage::noteOff(c + 1, p), 0);
        sounding[(std::size_t)c].reset();
      }
      if (controlsSent) {   // release sustain and centre pitch bend played back from the Arrangement
        for (int c = 0; c < 16; ++c) if (controlChannels & (1u << c)) {
          midi.addEvent(juce::MidiMessage::controllerEvent(c + 1, 64, 0), 0);
          midi.addEvent(juce::MidiMessage::pitchWheel(c + 1, 8192), 0);
          if (c > 0 || (controlChannels & ~1u)) midi.addEvent(juce::MidiMessage::channelPressureChange(c + 1, 0), 0);
        }
        controlsSent = false; controlChannels = 0;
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
        const int c = std::clamp(it->channel, 0, 16) > 0 ? it->channel : 1;
        if (it->type == 1) midi.addEvent(juce::MidiMessage::pitchWheel(c, it->value), at);
        else if (it->type == 2) midi.addEvent(juce::MidiMessage::channelPressureChange(c, it->value), at);
        else if (it->type == 3) midi.addEvent(juce::MidiMessage::aftertouchChange(c, it->number, it->value), at);
        else midi.addEvent(juce::MidiMessage::controllerEvent(c, it->number, it->value), at);
        controlsSent = true; controlChannels |= 1u << (c - 1);
      }
    }
    if (playing && !stalled && playbackNotes && !playbackNotes->notes.empty()) {
      const auto& v = playbackNotes->notes;
      auto offset = [&](Frame f) { return std::clamp((int)((f - start) * rate / clock), 0, n - 1); };
      auto first = std::lower_bound(v.begin(), v.end(), from - playbackNotes->maxLength, [](const MidiNote& a, Frame f) { return a.start < f; });
      for (auto it = first; it != v.end() && it->start < end; ++it) {   // note-offs first
        const Frame stop = it->start + it->length;
        const int c = it->channel > 0 ? it->channel : 1;
        if (stop >= from && stop < end && sounding[(std::size_t)c - 1][(std::size_t)it->pitch]) {
          midi.addEvent(juce::MidiMessage::noteOff(c, it->pitch), offset(stop));
          sounding[(std::size_t)c - 1][(std::size_t)it->pitch] = false;
        }
      }
      for (auto it = first; it != v.end() && it->start < end; ++it) {
        if (it->start >= from) {
          const int c = it->channel > 0 ? it->channel : 1;
          auto& s = sounding[(std::size_t)c - 1];
          if (s[(std::size_t)it->pitch]) midi.addEvent(juce::MidiMessage::noteOff(c, it->pitch), offset(it->start));   // overlapping same note: end it first
          midi.addEvent(juce::MidiMessage::noteOn(c, it->pitch, std::clamp(it->velocity, 0.f, 1.f)), offset(it->start));
          s[(std::size_t)it->pitch] = it->start + it->length >= end;
          if (!s[(std::size_t)it->pitch]) midi.addEvent(juce::MidiMessage::noteOff(c, it->pitch), offset(it->start + it->length));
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
    // Phase 9 slot volume (live performance), ramped across the block; unity leaves the output untouched.
    {
      const float target = std::clamp(perform.volume.load(std::memory_order_relaxed), 0.f, 2.f);
      if (target != 1.f || slotGain != 1.f) { const float step = (target - slotGain) / (float)n; for (int i = 0; i < n; ++i) { slotGain += step; left[(size_t)i] *= slotGain; right[(size_t)i] *= slotGain; } }
      slotGain = target;
    }
    float p = 0.f;
    for (int i = 0; i < n; ++i) p = std::max(p, std::max(std::abs(left[(std::size_t)i]), std::abs(right[(std::size_t)i])));
    peak = std::max(p, peak.load() * 0.9f);
  }

  const float* leftChannel() const { return left.data(); }
  const float* rightChannel() const { return right.data(); }

 private:
  static constexpr int maxParameterLanes = 64;
  float slotGain = 1.f;
  struct NoteSet {
    std::vector<MidiNote> notes; std::vector<MidiControl> controls; Frame maxLength = 0; TrackMix mix;
    std::shared_ptr<midi::fx::Chain> chain;   // live MIDI effects (state changed only by the audio thread)
    launch::TempoMap tempo;
    bool mpe = false, mpeSent = false;
    std::vector<juce::MidiMessage> mpeSetup;
  };
  // Live input path (audio thread).
  void addLive(const midi::fx::Event& e, double from, double rateNow, int n) {
    const int at = std::clamp((int)std::floor((e.t - from) * rateNow + 1e-6), 0, n - 1);
    const int c = std::clamp((int)e.channel, 1, 16);
    // into liveMidi, merged after the incoming keys are replaced by the chain's output (flush offs survive that)
    if (e.kind == 1) { liveMidi.addEvent(juce::MidiMessage::noteOn(c, e.data1, (juce::uint8)e.data2), at); liveOut[(std::size_t)c - 1][e.data1] = true; }
    else if (e.kind == 0) { liveMidi.addEvent(juce::MidiMessage::noteOff(c, e.data1), at); liveOut[(std::size_t)c - 1][e.data1] = false; }
    else { const juce::uint8 raw[3]{e.status, e.data1, e.data2}; liveMidi.addEvent(raw, juce::MidiMessage::getMessageLengthFromFirstByte(e.status), at); }
  }
  static launch::TempoMap freeTempo(const launch::TempoMap& m) { launch::TempoMap f; f.bpm = m.bpm; f.beatsPerBar = m.beatsPerBar; return f; }
  bool mpeSentFor(const NoteSet* s) const { return s->mpeSent || mpeSent == s; }
  midi::fx::Chain* liveChain = nullptr;
  std::array<midi::fx::Event, 1024> liveIn{};
  std::array<std::bitset<128>, 16> liveOut{}, keyDown{};
  std::array<std::array<bool, 128>, 16> previewing{};
  juce::MidiBuffer liveMidi;
  double freeSeconds = 0, liveExpected = -1;
  bool liveTransportBase = false;
  const NoteSet* mpeSent = nullptr;
  std::atomic<bool> panicRequested{false};
  std::uint32_t controlChannels = 0;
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
  std::array<std::bitset<128>, 16> sounding{};   // Arrangement notes sounding, per MIDI channel
  Frame expectedStart = 0, lastStart = -1, heldJump = -1;
  bool heldLast = false;
  Frame heldFrames = 0;
  bool wasPlaying = false, resetPlayback = true;
  juce::AbstractFifo fifo{4096};
  std::array<RecordedMidiEvent, 4096> events{};
};

// Turns recorded on/off events into notes (message thread). Channel 1 (or unknown) is stored as the track
// channel (0), so a single-channel recording saves exactly as before; channels 2-16 (MPE, multi-channel
// controllers) are kept on the notes and controller events.
class MidiOverdub {
 public:
  static int storedChannel(int c) { return c >= 2 && c <= 16 ? c : 0; }
  void add(const RecordedMidiEvent& e) {
    if (e.control >= 0) {   // controllers, pitch bend and pressure are kept as they arrive
      MidiControl c{e.frame, e.control, (e.control == 1 || e.control == 2) ? 0 : e.pitch, e.value, storedChannel(e.channel)};
      if (validControl(c, timelineLimit)) controls.push_back(c);
      return;
    }
    if (e.pitch < 0 || e.pitch > 127) return;
    const int ch = storedChannel(e.channel);
    auto& h = held[(std::size_t)(ch * 128 + e.pitch)];
    // During a read-ahead hold two successive device blocks can have the
    // same timeline position. Keep a tap even when its off event maps to
    // the same or an earlier sample within that held block.
    if (h.start >= 0) take.push_back({h.start, std::max<Frame>(1, e.frame - h.start), e.pitch, h.velocity, ch});
    h = {};
    if (e.on && e.velocity > 0.f) h = {e.frame, e.velocity};
  }
  // Closes notes still held at `frame` and returns the take.
  std::vector<MidiNote> finish(Frame frame) {
    for (int i = 0; i < (int)held.size(); ++i) {
      auto& h = held[(std::size_t)i];
      if (h.start >= 0 && frame > h.start) take.push_back({h.start, frame - h.start, i % 128, h.velocity, i / 128});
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
  std::array<Held, 17 * 128> held{};
  std::vector<MidiNote> take;
  std::vector<MidiControl> controls;
};

// Phase 8 cycle recording: splits the recorded stream into passes. A pass ends when the transport jumps back
// (the cycle wrapped: an event arrives earlier than the previous one by more than `jumpFrames`) or when
// recording stops. Notes held across the wrap end at the cycle end.
class CycleRecorder {
 public:
  void begin(Frame cycleStart, Frame cycleEnd, bool cycling) { start = cycleStart; end = cycleEnd; cycle = cycling && cycleEnd > cycleStart; passes.clear(); current.clear(); last = -1; passStart = -1; }
  void add(const RecordedMidiEvent& e) {
    if (cycle && last >= 0 && e.frame + jumpFrames < last) closePass(end);
    if (passStart < 0) passStart = cycle ? start : e.frame;
    last = std::max(last, e.frame);
    current.add(e);
  }
  // The transport wrapped without any event in the new pass (called from the message thread poll).
  void wrapped() { if (cycle && !current.empty()) closePass(end); else if (cycle) { passStart = -1; last = -1; } }
  std::vector<midi::Pass> finish(Frame stopFrame) {
    if (!current.empty()) closePass(cycle ? std::min(stopFrame > start ? stopFrame : end, end) : stopFrame);
    return std::move(passes);
  }
  int passCount() const { return (int)passes.size() + (current.empty() ? 0 : 1); }
  int notesSoFar() const { int n = current.noteCount(); for (auto& p : passes) n += (int)p.notes.size(); return n; }
  static constexpr Frame jumpFrames = 4800;   // 100 ms

 private:
  void closePass(Frame at) {
    midi::Pass p;
    p.notes = current.finish(std::max(at, last + 1));
    p.controls = current.takeControls();
    p.start = cycle ? start : (passStart >= 0 ? passStart : 0);
    p.end = cycle ? end : std::max(at, p.start + 1);
    if (!cycle && !p.notes.empty()) { p.start = std::min(p.start, p.notes.front().start); for (auto& n : p.notes) p.end = std::max(p.end, n.start + n.length); }
    if (!p.notes.empty() || !p.controls.empty()) passes.push_back(std::move(p));
    current.clear(); last = -1; passStart = -1;
  }
  Frame start = 0, end = 0, last = -1, passStart = -1;
  bool cycle = false;
  MidiOverdub current;
  std::vector<midi::Pass> passes;
};

}  // namespace pulse
