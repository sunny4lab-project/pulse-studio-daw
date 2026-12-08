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
