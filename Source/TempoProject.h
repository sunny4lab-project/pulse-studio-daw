#pragma once
// Project format 16: <TempoMap><Change bar="17" bpm="96" beats="3"/>...</TempoMap>
// Tempo changes after bar 1; bar 1 keeps the project "tempo"/"beats" attributes, so
// older projects (no TempoMap) load with a constant tempo exactly as before.
#include <juce_core/juce_core.h>
#include "LaunchQuantize.h"

namespace pulse {

inline void saveTempoMap(juce::XmlElement& root, const launch::TempoMap& m) {
  if (m.count == 0) return;
  auto* x = root.createNewChildElement("TempoMap");
  for (int i = 0; i < m.count; ++i) {
    auto* c = x->createNewChildElement("Change");
    c->setAttribute("bar", m.changes[i].bar);
    c->setAttribute("bpm", m.changes[i].bpm);
    c->setAttribute("beats", m.changes[i].beatsPerBar);
  }
}

// Strict: unknown children, out-of-range values or unsorted bars reject the project.
inline juce::String stageTempoMap(const juce::XmlElement& root, int version, launch::TempoMap& out) {
  out = {};
  auto* x = root.getChildByName("TempoMap");
  if (!x) return {};
  if (version < 16) return "Invalid tempo map section.";
  if (x->getNumChildElements() > launch::TempoMap::maxChanges) return "Too many tempo changes.";
  int last = 1;
  for (auto* c : x->getChildIterator()) {
    if (!c->hasTagName("Change") || !c->hasAttribute("bar") || !c->hasAttribute("bpm") || !c->hasAttribute("beats")) return "Invalid tempo change.";
    const int bar = c->getIntAttribute("bar");
    const double bpm = c->getDoubleAttribute("bpm");
    const int beats = c->getIntAttribute("beats");
    if (bar <= last || bar > 100000 || !launch::TempoMap::validTempo(bpm, beats) || !out.set(bar, bpm, beats)) return "Invalid tempo change.";
    last = bar;
  }
  return {};
}

}  // namespace pulse
