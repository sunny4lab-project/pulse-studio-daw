#pragma once
// Phase 3 independent audit (P3A-01): stable, typed audio source identifiers.
//
// Before this change a channel source was a bare integer in one shared namespace: 0..N-1 meant the device's physical
// inputs and 256..271 meant instrument rack slots. A device with more than 256 inputs therefore collided with the
// instruments (the engine dropped every instrument, menus offered the same number twice and a saved "input 258" meant
// a hardware channel on one device and an instrument on another).
//
// A source is now a typed identifier: { type, channel }.
//   none        no source
//   mainShared  Broadcast only: the Main channel's processed signal (stored as -2, unchanged)
//   hardware    physical input channel `channel` of the current device (0-based, physical order, 0..hardwareLimit-1)
//   instrument  instrument rack slot channel/2, side channel%2 (0 = L, 1 = R)
//
// The engine keeps a lock-free std::atomic<int> per assignment, so the identifier is packed into one int with
// disjoint ranges that never depend on the device: hardware [0, hardwareLimit), instrument [instrumentBase,
// instrumentBase + instrumentChannels). The packed value is the index into the callback's resolved input table, so the
// audio thread does exactly what it did before (one bounds check and one pointer load).
//
// Projects store the typed text form ("hw:12", "inst:3:L", "main", "none") next to the legacy integer, so older
// builds still open new projects and new builds read old projects (see legacyToPacked for the one ambiguous range).
#include <juce_core/juce_core.h>
#include "SourceIdCore.h"

namespace pulse::src {

// ---- stable text form (projects, scenes, diagnostics) ----
inline juce::String encode(const Id &id) {
  switch (id.type) {
  case Type::hardware: return id.valid() ? "hw:" + juce::String(id.channel) : "none";
  case Type::instrument: return id.valid() ? "inst:" + juce::String(id.slot()) + (id.side() ? ":R" : ":L") : "none";
  case Type::mainShared: return "main";
  default: return "none";
  }
}
inline juce::String encodePacked(int v) { return encode(unpack(v)); }
// Returns false for text that is not a valid identifier (the caller then falls back to the legacy integer).
inline bool decode(const juce::String &text, Id &out) {
  const auto s = text.trim();
  if (s == "none") { out = {}; return true; }
  if (s == "main") { out = {Type::mainShared, -1}; return true; }
  auto number = [](const juce::String &n, int &v) {
    if (n.isEmpty() || n.length() > 6 || !n.containsOnly("0123456789"))
      return false;
    v = n.getIntValue();
    return true;
  };
  int v = -1;
  if (s.startsWith("hw:")) {
    if (!number(s.substring(3), v) || v >= hardwareLimit)
      return false;
    out = hardware(v);
    return true;
  }
  if (s.startsWith("inst:")) {
    const auto rest = s.substring(5);
    const auto slotText = rest.upToFirstOccurrenceOf(":", false, false), sideText = rest.fromFirstOccurrenceOf(":", false, false);
    if (!number(slotText, v) || v >= maxInstrumentSlots || (sideText != "L" && sideText != "R"))
      return false;
    out = instrument(v, sideText == "R" ? 1 : 0);
    return true;
  }
  return false;
}

// ---- legacy integer form ----
// Old builds stored the bare int. Values 256..271 were what the old menus labelled and offered as instruments (the
// old engine only ever played them as instruments when the device had 256 inputs or fewer), so they load as
// instruments. Everything else in 0..hardwareLimit-1 is a physical input. Out-of-range values become none.
inline int legacyToPacked(int legacy, bool allowShared = false) {
  if (allowShared && legacy == mainShared)
    return mainShared;
  if (legacy >= legacyInstrumentBase && legacy < legacyInstrumentEnd)
    return instrumentBase + (legacy - legacyInstrumentBase);
  if (legacy >= 0 && legacy < hardwareLimit)
    return legacy;
  return none;
}
// The integer an older build understands for this value (instrument -> 256+, hardware -> itself).
inline int packedToLegacy(int v) {
  if (isInstrument(v))
    return legacyInstrumentBase + (v - instrumentBase);
  return v;
}

// Reads one assignment: the typed attribute `name + "Id"` when present and valid, else the legacy integer `name`
// (minus `legacyOffset`, e.g. Main channels store input + 2). `fallback` is the legacy integer default.
inline int readAttribute(const juce::XmlElement &x, const juce::String &name, int legacyOffset, int fallback, bool allowShared = false) {
  const auto typed = name + "Id";
  if (x.hasAttribute(typed)) {
    Id id;
    if (decode(x.getStringAttribute(typed), id) && (allowShared || id.type != Type::mainShared))
      return pack(id);
  }
  const int raw = x.getIntAttribute(name, fallback);
  return legacyToPacked(raw - legacyOffset, allowShared);
}
inline void writeAttribute(juce::XmlElement &x, const juce::String &name, int packed, int legacyOffset) {
  x.setAttribute(name, packedToLegacy(packed) + legacyOffset);
  x.setAttribute(name + "Id", encodePacked(packed));
}

// Operator-facing name of a non-hardware source (hardware names come from the device and aliases).
inline juce::String instrumentLabel(int v) {
  const int k = instrumentSlotOf(v);
  if (k < 0)
    return {};
  return k == 0 ? juce::String("Live instrument") : "Instrument " + juce::String(k + 1);
}

} // namespace pulse::src
