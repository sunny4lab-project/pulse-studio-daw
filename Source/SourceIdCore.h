#pragma once
// Phase 3 independent audit (P3A-01): packed typed source identifiers, JUCE-free part (see SourceId.h for the design).
#include <algorithm>

namespace pulse::src {

inline constexpr int maxInstrumentSlots = 8;                          // == pulse::instrumentSlots (checked in LiveInstrument.h)
inline constexpr int hardwareLimit = 4096;                             // physical inputs addressable by a route
inline constexpr int instrumentBase = hardwareLimit;                   // packed value of instrument slot 0, L
inline constexpr int instrumentChannels = 2 * maxInstrumentSlots;
inline constexpr int resolvedInputs = instrumentBase + instrumentChannels; // size of the callback's input table
// v2t presets originally used 1024..1039 for rack sides. Preserve their wire
// numbers. Physical 1024..1039 occupy the new tail instead. The swap is its own inverse.
inline constexpr int presetWireSwap(int v) {
  constexpr int first=1024;
  return v>=first && v<first+instrumentChannels ? instrumentBase+(v-first)
       : v>=instrumentBase && v<resolvedInputs ? first+(v-instrumentBase) : v;
}
inline constexpr int sourceMenuBase=40000, sourceMenuAction=50000;
static_assert(sourceMenuBase+hardwareLimit+hardwareLimit/2+maxInstrumentSlots+2<sourceMenuAction);
inline constexpr int none = -1, mainShared = -2;

// Legacy (format <= 18, Phase 3 at dc3f2a7 and earlier) integer layout.
inline constexpr int legacyInstrumentBase = 256;
inline constexpr int legacyInstrumentEnd = legacyInstrumentBase + instrumentChannels;

enum class Type { none = 0, mainShared, hardware, instrument };

struct Id {
  Type type = Type::none;
  int channel = -1; // hardware: physical channel; instrument: 2 * slot + side
  bool operator==(const Id &o) const { return type == o.type && channel == o.channel; }
  bool operator!=(const Id &o) const { return !(*this == o); }
  bool valid() const {
    switch (type) {
    case Type::hardware: return channel >= 0 && channel < hardwareLimit;
    case Type::instrument: return channel >= 0 && channel < instrumentChannels;
    default: return true;
    }
  }
  int slot() const { return type == Type::instrument ? channel / 2 : -1; }
  int side() const { return type == Type::instrument ? channel % 2 : -1; }
};

inline Id hardware(int c) { return {Type::hardware, c}; }
inline Id instrument(int slot, int side = 0) { return {Type::instrument, 2 * slot + side}; }

// ---- packed int (engine atomics, resolved input table index) ----
inline int pack(const Id &id) {
  if (!id.valid())
    return none;
  switch (id.type) {
  case Type::hardware: return id.channel;
  case Type::instrument: return instrumentBase + id.channel;
  case Type::mainShared: return mainShared;
  default: return none;
  }
}
inline Id unpack(int v) {
  if (v == mainShared)
    return {Type::mainShared, -1};
  if (v >= 0 && v < hardwareLimit)
    return hardware(v);
  if (v >= instrumentBase && v < instrumentBase + instrumentChannels)
    return {Type::instrument, v - instrumentBase};
  return {};
}
inline bool isHardware(int v) { return v >= 0 && v < hardwareLimit; }
inline bool isInstrument(int v) { return v >= instrumentBase && v < instrumentBase + instrumentChannels; }
inline int instrumentSlotOf(int v) { return isInstrument(v) ? (v - instrumentBase) / 2 : -1; }
inline int instrumentSideOf(int v) { return isInstrument(v) ? (v - instrumentBase) % 2 : -1; }
inline constexpr int instrumentInput(int slot, int side = 0) { return instrumentBase + 2 * slot + side; }
// True when `v` is a value the engine can hold (none, Broadcast shared, hardware or instrument).
inline bool packedValid(int v, bool allowShared = false) {
  return v == none || (allowShared && v == mainShared) || isHardware(v) || isInstrument(v);
}

} // namespace pulse::src
