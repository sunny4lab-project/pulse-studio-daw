#pragma once
// Quantized launches: "do this at the next beat / bar / end of section".
//
// Standard library only, so tests/dsp.cpp can test it without JUCE. The
// message thread arms a cue with PendingCue::arm(); the audio callback calls
// renderWithCue(), which splits its block at the exact boundary sample,
// optionally moves the transport there, and publishes which cue fired. The
// message thread (CueLauncher) then runs any non-audio action, such as a
// broadcast scene recall, on its next 5 ms poll.
#include <atomic>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace pulse::launch {

enum class Quantize : int { Immediate = 0, Beat = 1, Bar = 2, Section = 3 };
constexpr int quantizeCount = 4;

inline const char* quantizeName(Quantize q) {
  switch (q) {
    case Quantize::Beat: return "Next beat";
    case Quantize::Bar: return "Next bar";
    case Quantize::Section: return "End of section";
    default: return "Immediately";
  }
}

inline Quantize quantizeFromInt(int v) { return (Quantize)std::clamp(v, 0, quantizeCount - 1); }

// Time of the first boundary strictly after `now` (seconds from bar 1, constant
// tempo). Section uses `sectionEnd` when it lies ahead, otherwise the next bar.
inline double boundaryAfter(double now, double bpm, int beatsPerBar, Quantize q, double sectionEnd = -1.0) {
  if (q == Quantize::Immediate || !(bpm > 0.0) || !std::isfinite(now)) return now;
  if (q == Quantize::Section) {
    if (sectionEnd > now + 1e-6) return sectionEnd;
    q = Quantize::Bar;
  }
  const double beat = 60.0 / bpm;
  const double unit = q == Quantize::Beat ? beat : beat * std::max(1, beatsPerBar);
  const double k = std::floor(std::max(0.0, now) / unit + 1e-9) + 1.0;
  return k * unit;
}

// Bar and beat (1-based) at a time, for labels such as "bar 17".
inline int barAt(double seconds, double bpm, int beatsPerBar) {
  if (!(bpm > 0.0)) return 1;
  return (int)std::floor(std::max(0.0, seconds) * bpm / 60.0 / std::max(1, beatsPerBar) + 1e-9) + 1;
}

// Tempo map: the project tempo and meter from bar 1, plus changes that take effect at the
// start of a later bar (a change is always on a bar line, so it is also a beat). Fixed size
// and trivially copyable so the audio thread can read a consistent copy (SharedTempo).
struct TempoChange { int bar = 1; double bpm = 120.0; int beatsPerBar = 4; };

struct TempoMap {
  static constexpr int maxChanges = 64;
  double bpm = 120.0;          // from bar 1
  int beatsPerBar = 4;
  int count = 0;               // changes in use, sorted by bar, each bar > 1 and unique
  TempoChange changes[maxChanges]{};

  static bool validTempo(double b, int beats) { return std::isfinite(b) && b >= 20.0 && b <= 400.0 && beats >= 1 && beats <= 16; }
  bool constant() const { return count == 0; }

  // Segment k (0 = from bar 1): first bar, tempo, meter, start time in seconds.
  struct Segment { int bar; double bpm; int beats; double start; };
  int segments() const { return count + 1; }
  Segment segment(int k) const {
    Segment s{1, bpm, std::max(1, beatsPerBar), 0.0};
    for (int i = 0; i < k && i < count; ++i) {
      const auto& c = changes[i];
      s.start += (double)(c.bar - s.bar) * s.beats * 60.0 / s.bpm;
      s = {c.bar, c.bpm, std::max(1, c.beatsPerBar), s.start};
    }
    return s;
  }
  // Index of the segment containing `seconds`.
  int segmentAt(double seconds) const {
    int k = 0;
    double start = 0.0; int bar = 1; double b = bpm; int beats = std::max(1, beatsPerBar);
    for (int i = 0; i < count; ++i) {
      const double next = start + (double)(changes[i].bar - bar) * beats * 60.0 / b;
      if (seconds + 1e-9 < next) break;
      start = next; bar = changes[i].bar; b = changes[i].bpm; beats = std::max(1, changes[i].beatsPerBar); k = i + 1;
    }
    return k;
  }
  double secondsAtBar(int bar) const {
    const auto s = segment(segmentContainingBar(bar));
    return s.start + (double)(std::max(1, bar) - s.bar) * s.beats * 60.0 / s.bpm;
  }
  int segmentContainingBar(int bar) const { int k = 0; for (int i = 0; i < count; ++i) if (changes[i].bar <= bar) k = i + 1; return k; }

  // Bar and beat (1-based) and fraction of a beat at a time.
  void barBeatAt(double seconds, int& bar, int& beat) const {
    const auto s = segment(segmentAt(std::max(0.0, seconds)));
    const double beatLength = 60.0 / s.bpm;
    const auto total = (long long)std::floor((std::max(0.0, seconds) - s.start) / beatLength + 1e-6);
    bar = s.bar + (int)(total / s.beats);
    beat = (int)(total % s.beats) + 1;
  }
  // Position in bars from bar 1 (0 = start of bar 1), fractional.
  double barPosition(double seconds) const {
    const auto s = segment(segmentAt(std::max(0.0, seconds)));
    return (double)(s.bar - 1) + (std::max(0.0, seconds) - s.start) / (s.beats * 60.0 / s.bpm);
  }
  // Inverse of barPosition: the time of a fractional bar position (0 = start of bar 1).
  double secondsAtBarPosition(double position) const {
    position = std::max(0.0, position);
    const auto s = segment(segmentContainingBar((int)std::floor(position + 1e-9) + 1));
    return s.start + (position - (double)(s.bar - 1)) * s.beats * 60.0 / s.bpm;
  }
  // Nearest bar line to `seconds`.
  double nearestBar(double seconds) const {
    const double p = barPosition(seconds);
    const int lo = (int)std::floor(p) + 1;
    const double a = secondsAtBar(lo), b = secondsAtBar(lo + 1);
    return seconds - a < b - seconds ? a : b;   // a tie goes to the later bar, like floor(x + .5)
  }
  double tempoAt(double seconds) const { return segment(segmentAt(seconds)).bpm; }
  int beatsAt(double seconds) const { return segment(segmentAt(seconds)).beats; }

  // Adds or replaces the change at `bar` (> 1). False if invalid or full.
  bool set(int bar, double b, int beats) {
    if (bar <= 1 || bar > 100000 || !validTempo(b, beats)) return false;
    for (int i = 0; i < count; ++i) if (changes[i].bar == bar) { changes[i] = {bar, b, beats}; return true; }
    if (count >= maxChanges) return false;
    int i = count++;
    while (i > 0 && changes[i - 1].bar > bar) { changes[i] = changes[i - 1]; --i; }
    changes[i] = {bar, b, beats};
    return true;
  }
  bool remove(int bar) {
    for (int i = 0; i < count; ++i) if (changes[i].bar == bar) { for (int j = i; j + 1 < count; ++j) changes[j] = changes[j + 1]; --count; return true; }
    return false;
  }
  bool operator==(const TempoMap& o) const {
    if (bpm != o.bpm || beatsPerBar != o.beatsPerBar || count != o.count) return false;
    for (int i = 0; i < count; ++i) if (changes[i].bar != o.changes[i].bar || changes[i].bpm != o.changes[i].bpm || changes[i].beatsPerBar != o.changes[i].beatsPerBar) return false;
    return true;
  }
};

// First boundary strictly after `now` with a tempo map. With no changes this is exactly
// the constant-tempo boundaryAfter(); otherwise boundaries follow each segment's own beat
// and bar length, and a tempo change (always on a bar line) is itself a boundary.
inline double boundaryAfter(double now, const TempoMap& map, Quantize q, double sectionEnd = -1.0) {
  if (map.constant()) return boundaryAfter(now, map.bpm, map.beatsPerBar, q, sectionEnd);
  if (q == Quantize::Immediate || !std::isfinite(now)) return now;
  if (q == Quantize::Section) {
    if (sectionEnd > now + 1e-6) return sectionEnd;
    q = Quantize::Bar;
  }
  const int k = map.segmentAt(std::max(0.0, now));
  const auto s = map.segment(k);
  const double beat = 60.0 / s.bpm;
  const double unit = q == Quantize::Beat ? beat : beat * s.beats;
  const double n = std::floor((std::max(0.0, now) - s.start) / unit + 1e-9) + 1.0;
  double at = s.start + n * unit;
  if (k + 1 < map.segments()) at = std::min(at, map.segment(k + 1).start);
  return at;
}

// Audio-thread copy of the tempo map: a sequence lock, the reader never waits. If a write
// is in progress the reader keeps the copy it already has.
struct SharedTempo {
  std::atomic<std::uint32_t> seq{0};
  TempoMap map;
  void write(const TempoMap& m) {
    seq.fetch_add(1, std::memory_order_acq_rel);
    std::atomic_thread_fence(std::memory_order_release);
    map = m;
    std::atomic_thread_fence(std::memory_order_release);
    seq.fetch_add(1, std::memory_order_release);
  }
  bool read(TempoMap& out) const {
    const auto s = seq.load(std::memory_order_acquire);
    if (s & 1u) return false;
    out = map;
    std::atomic_thread_fence(std::memory_order_acquire);
    return seq.load(std::memory_order_relaxed) == s;
  }
};

// One pending cue shared between the message thread and the audio callback.
// A small sequence lock keeps the time, target and id consistent: writers and
// the audio thread's "fired" update both claim it by moving seq to odd. The
// audio thread never waits; if the lock is busy it simply retries next block,
// and a boundary that has already passed fires at the start of that block.
struct PendingCue {
  std::atomic<std::uint32_t> seq{0};
  std::atomic<std::uint32_t> armedId{0};   // 0 = nothing armed
  std::atomic<std::uint32_t> firedId{0};   // id of the last cue that fired
  std::atomic<double> at{0.0};             // transport seconds of the boundary
  std::atomic<double> to{-1.0};            // jump target, or <0 for no jump
  std::uint32_t nextId = 0;                // message thread only

  // Message thread. Returns the id of the armed cue.
  std::uint32_t arm(double atSeconds, double jumpTo) {
    lock();
    const auto id = ++nextId == 0 ? ++nextId : nextId;
    at.store(atSeconds, std::memory_order_relaxed);
    to.store(jumpTo, std::memory_order_relaxed);
    armedId.store(id, std::memory_order_relaxed);
    unlock();
    return id;
  }
  void cancel() { lock(); armedId.store(0, std::memory_order_relaxed); unlock(); }
  bool fired(std::uint32_t id) const { return id != 0 && firedId.load(std::memory_order_acquire) == id; }
  bool armed() const { return armedId.load(std::memory_order_acquire) != 0; }

  // Audio thread: consistent snapshot, or false if nothing is armed / busy.
  bool read(double& a, double& t, std::uint32_t& id, std::uint32_t& s) const {
    s = seq.load(std::memory_order_acquire);
    if (s & 1u) return false;
    id = armedId.load(std::memory_order_relaxed);
    a = at.load(std::memory_order_relaxed);
    t = to.load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    return id != 0 && seq.load(std::memory_order_relaxed) == s;
  }
  // Audio thread: mark `id` fired if nobody re-armed since `s` was read.
  bool markFired(std::uint32_t id, std::uint32_t s) {
    auto expected = s;
    if (!seq.compare_exchange_strong(expected, s + 1, std::memory_order_acq_rel)) return false;
    armedId.store(0, std::memory_order_relaxed);
    firedId.store(id, std::memory_order_relaxed);
    seq.store(s + 2, std::memory_order_release);
    return true;
  }

 private:
  void lock() {
    for (;;) {
      auto s = seq.load(std::memory_order_relaxed);
      if (!(s & 1u) && seq.compare_exchange_weak(s, s + 1, std::memory_order_acquire)) return;
    }
  }
  void unlock() { seq.fetch_add(1, std::memory_order_release); }
};

// Audio thread. Renders `frames` samples starting at transport time `position`
// with render(offset, count). When an armed cue's boundary falls inside the
// block, renders up to it, calls seek(target) if the cue has a jump, marks it
// fired and renders the rest. Returns the frame offset where it fired, or -1.
template <class Render, class Seek>
int renderWithCue(PendingCue& cue, bool playing, double position, double rate, int frames, Render&& render, Seek&& seek) {
  double at = 0, to = -1;
  std::uint32_t id = 0, s = 0;
  if (!playing || frames <= 0 || !(rate > 0) || !cue.read(at, to, id, s)) { render(0, frames); return -1; }
  const double ahead = (at - position) * rate;
  const int split = ahead <= 0.0 ? 0 : (int)std::ceil(ahead - 1e-6);
  if (split >= frames) { render(0, frames); return -1; }
  if (!cue.markFired(id, s)) { render(0, frames); return -1; }  // re-armed this instant: try next block
  if (split > 0) render(0, split);
  if (to >= 0.0) seek(to);
  render(split, frames - split);
  return split;
}

}  // namespace pulse::launch
