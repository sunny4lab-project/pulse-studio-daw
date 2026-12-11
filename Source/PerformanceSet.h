#pragma once
// Phase 9 (INST-P9-01) performance sets: a stored live setup of the eight-slot rack (for example one per song):
// per slot the sound (native instrument preset), keyboard split, velocity window, transpose, volume and MIDI channel.
// Recalling a set switches sounds without cutting notes that are still sounding (LivePerformance.h). Message thread.
#include "NativeInstrument.h"
#include "TimelineMusic.h"

namespace pulse::perform {

struct SlotState {
  bool used = false;              // false: the slot takes no new notes while this set is active (its tails continue)
  bool hasPreset = false; native::Preset preset;
  int keyLow = 0, keyHigh = 127, velLow = 1, velHigh = 127, transpose = 0, midiChannel = 0;
  float volume = 1.f;
};
struct Set {
  juce::String name;
  std::array<SlotState, instrumentSlots> slots;
};
inline constexpr int maxSets = 128;

inline std::unique_ptr<juce::XmlElement> toXml(const Set& s) {
  auto x = std::make_unique<juce::XmlElement>("PerformanceSet"); x->setAttribute("name", s.name);
  for (int k = 0; k < instrumentSlots; ++k) {
    const auto& t = s.slots[(size_t)k]; if (!t.used) continue;
    auto* y = x->createNewChildElement("Slot"); y->setAttribute("index", k);
    y->setAttribute("keyLow", t.keyLow); y->setAttribute("keyHigh", t.keyHigh); y->setAttribute("velLow", t.velLow); y->setAttribute("velHigh", t.velHigh);
    y->setAttribute("transpose", t.transpose); y->setAttribute("volume", t.volume); y->setAttribute("midiChannel", t.midiChannel);
    if (t.hasPreset) y->addChildElement(t.preset.toXml().release());
  }
  return x;
}
inline bool validSlot(const SlotState& t) {
  return t.keyLow >= 0 && t.keyHigh <= 127 && t.keyLow <= t.keyHigh && t.velLow >= 1 && t.velHigh <= 127 && t.velLow <= t.velHigh && std::abs(t.transpose) <= 48
         && std::isfinite(t.volume) && t.volume >= 0.f && t.volume <= 2.f && t.midiChannel >= 0 && t.midiChannel <= 16;
}
inline juce::String fromXml(const juce::XmlElement& x, Set& out) {
  if (!x.hasTagName("PerformanceSet")) return "Invalid performance set.";
  Set s; s.name = x.getStringAttribute("name").substring(0, 120);
  for (auto* y : x.getChildIterator()) {
    const int k = y->getIntAttribute("index", -1);
    if (!y->hasTagName("Slot") || k < 0 || k >= instrumentSlots || s.slots[(size_t)k].used || y->getNumChildElements() > 1) return "Invalid performance set slot.";
    auto& t = s.slots[(size_t)k]; t.used = true;
    t.keyLow = y->getIntAttribute("keyLow", 0); t.keyHigh = y->getIntAttribute("keyHigh", 127); t.velLow = y->getIntAttribute("velLow", 1); t.velHigh = y->getIntAttribute("velHigh", 127);
    t.transpose = y->getIntAttribute("transpose", 0); t.volume = (float)y->getDoubleAttribute("volume", 1.0); t.midiChannel = y->getIntAttribute("midiChannel", 0);
    if (!validSlot(t)) return "Invalid performance set slot.";
    if (auto* p = y->getChildByName("PulsePreset")) { juce::String e; if (!native::Preset::fromXml(*p, t.preset, e)) return e; t.hasPreset = true; }
    else if (y->getNumChildElements() == 1) return "Invalid performance set slot.";
  }
  out = std::move(s); return {};
}

}  // namespace pulse::perform
