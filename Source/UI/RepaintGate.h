#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdint>

// Lean UI: repaint a panel only when what it draws has changed.
//
// A panel's periodic refresh() builds a DisplaySignature from the values its
// paint() shows, rounded to the precision the user can see (0.1 dB text,
// ~0.5 dB for meter bars, and so on), then asks its RepaintGate whether the
// signature moved. An unchanged screen costs nothing. A low-rate safety
// repaint covers any input the signature does not capture, so a missed value
// can be late by at most `safetyMs` and is never stuck.
namespace pulse {

class DisplaySignature {
 std::uint64_t h = 1469598103934665603ull;
public:
 DisplaySignature& add(std::uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return *this; }
 DisplaySignature& flag(bool b) { return add(b ? 0x51u : 0x52u); }
 DisplaySignature& integer(long long v) { return add((std::uint64_t)v); }
 DisplaySignature& num(double v, double step) { return add(std::isfinite(v) ? (std::uint64_t)(long long)std::llround(v / step) : 0x7ff8u); }
 // Linear gain shown as decibels, floored at `floorDb`.
 DisplaySignature& db(float gain, float step = 0.1f, float floorDb = -100.f) {
  const float d = std::isfinite(gain) ? juce::Decibels::gainToDecibels(gain, floorDb) : floorDb;
  return num(d, step);
 }
 DisplaySignature& text(const juce::String& s) { return add((std::uint64_t)s.hashCode64()); }
 DisplaySignature& pointer(const void* p) { return add((std::uint64_t)(juce::pointer_sized_uint)p); }
 std::uint64_t value() const { return h; }
};

class RepaintGate {
 std::uint64_t last = 0; bool primed = false; double lastPaint = 0;
public:
 static constexpr double defaultSafetyMs = 2000.0;
 // True when the caller should repaint: first use, a changed signature, or
 // the safety interval elapsed.
 bool changed(const DisplaySignature& s, double safetyMs = defaultSafetyMs) {
  const double now = juce::Time::getMillisecondCounterHiRes();
  if (primed && s.value() == last && now - lastPaint < safetyMs) return false;
  primed = true; last = s.value(); lastPaint = now; return true;
 }
 // Repaints `c` (or just `area` of it) when changed() is true.
 bool repaintIfChanged(juce::Component& c, const DisplaySignature& s, juce::Rectangle<int> area = {}) {
  if (!changed(s)) return false;
  if (area.isEmpty()) c.repaint(); else c.repaint(area);
  return true;
 }
 void invalidate() { primed = false; }
};

} // namespace pulse
