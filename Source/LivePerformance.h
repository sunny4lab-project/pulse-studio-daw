#pragma once
// Phase 9 (INST-P9-01) live performance on the eight-slot rack: keyboard splits and layers (SlotPerformance in
// LiveInstrument.h), independent slot volume (and the existing mixer channel per slot for routing), performance sets
// recalled from the UI or by MIDI program change, and ready-made worship templates. Message thread.
//
// Transitions never cut sound: a recalled native sound is switched in the slot's idle engine (the previous sound
// rings out with its own settings), a slot left out of a set stops taking new notes but its held / sustained notes
// and effect tails continue, and note-offs always reach the note their note-on started (even across splits and
// transposition changes).
#include "AudioEngine.h"
#include "SoundLibrary.h"

namespace pulse::perform {

inline void applySlot(LiveInstrument& s, const SlotState& t) {
  s.perform.keyLow = t.keyLow; s.perform.keyHigh = t.keyHigh; s.perform.velLow = t.velLow; s.perform.velHigh = t.velHigh;
  s.perform.transpose = t.transpose; s.perform.volume = t.volume; s.perform.enabled = true;
  s.setMidiInput(s.midiDevice, t.midiChannel);
}
// Loads (or switches) a native sound into slot k. Tails are kept when the slot already holds a native instrument.
inline juce::String loadSound(Engine& e, int k, const native::Preset& preset) {
  auto& slot = e.instrumentSlot(k);
  if (auto* p = slot.loaded() && !slot.sandboxed() ? native::asNative(slot.instance()) : nullptr) return p->applyPreset(preset);
  const auto error = slot.load(e.pluginFormats, native::describe(preset.type), false);
  if (error.isNotEmpty()) return error;
  auto* p = native::asNative(slot.instance()); if (!p) return "The built-in instrument could not be opened.";
  return p->applyPreset(preset);
}

inline Set capture(Engine& e, const juce::String& name) {
  Set s; s.name = name;
  for (int k = 0; k < instrumentSlots; ++k) {
    auto& slot = e.instrumentSlot(k); auto& t = s.slots[(size_t)k];
    if (!slot.loaded()) continue;
    t.used = true;
    if (auto* p = !slot.sandboxed() ? native::asNative(slot.instance()) : nullptr) { t.hasPreset = true; t.preset = p->currentPreset(); }
    t.keyLow = slot.perform.keyLow; t.keyHigh = slot.perform.keyHigh; t.velLow = slot.perform.velLow; t.velHigh = slot.perform.velHigh;
    t.transpose = slot.perform.transpose; t.volume = slot.perform.volume; t.midiChannel = slot.midiChannel;
  }
  return s;
}
// Returns notices (sounds that could not be loaded); the rest of the set is applied.
inline juce::String recall(Engine& e, const Set& s) {
  juce::StringArray notices;
  for (int k = 0; k < instrumentSlots; ++k) {
    auto& slot = e.instrumentSlot(k); const auto& t = s.slots[(size_t)k];
    if (!t.used) { slot.perform.enabled = false; continue; }
    if (t.hasPreset) { const auto n = loadSound(e, k, t.preset); if (n.isNotEmpty()) notices.add("Instrument " + juce::String(k + 1) + ": " + n); }
    applySlot(slot, t);
  }
  return notices.joinIntoString("\n");
}
inline juce::String recall(Engine& e, int index) {
  if (!juce::isPositiveAndBelow(index, (int)e.performanceSets.size())) return "No performance set " + juce::String(index + 1) + ".";
  e.activePerformanceSet = index; return recall(e, e.performanceSets[(size_t)index]);
}
// Program change -> performance set (when enabled); call from a message-thread timer.
inline bool poll(Engine& e) {
  const int n = e.pendingPerformanceSet.exchange(-1);
  if (n < 0 || n >= (int)e.performanceSets.size()) return false;
  recall(e, n); return true;
}
// Returns every slot to a full-range, unity, enabled layer (sounds untouched).
inline void resetSplits(Engine& e) { for (int k = 0; k < instrumentSlots; ++k) e.instrumentSlot(k).perform.reset(); }

// Ready-made worship setups built from factory sounds.
inline juce::StringArray templateNames() { return {"Piano + pad layer", "Bass / piano split", "Gospel organ + bass split", "Keys + strings layer", "Pad swell + felt keys"}; }
inline Set makeTemplate(int which) {
  Set s; s.name = templateNames()[which];
  const auto factory = native::factoryPresets();
  auto preset = [&](const char* name) { for (auto& p : factory) if (p.name == name) return p; return factory.front(); };
  auto slot = [&](int k, const char* name, int lo = 0, int hi = 127, int transpose = 0, float volume = 1.f) { auto& t = s.slots[(size_t)k]; t.used = true; t.hasPreset = true; t.preset = preset(name); t.keyLow = lo; t.keyHigh = hi; t.transpose = transpose; t.volume = volume; };
  switch (which) {
    case 0: slot(0, "Sunday Grand"); slot(1, "Warm Worship Pad", 0, 127, 0, .55f); break;
    case 1: slot(0, "Gospel Synth Bass", 0, 52, 0, .9f); slot(1, "Bright Worship Grand", 53, 127); break;
    case 2: slot(0, "Sub Bass", 0, 47, 0, .9f); slot(1, "Gospel B3 Full", 48, 127); break;
    case 3: slot(0, "Warm Worship Keys"); slot(1, "Lush Strings", 0, 127, 0, .5f); break;
    default: slot(0, "Ambient Swell Pad", 0, 127, 0, .6f); slot(1, "Felt Keys", 0, 127, 12, .9f); break;
  }
  return s;
}

}  // namespace pulse::perform
