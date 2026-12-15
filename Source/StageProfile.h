#pragma once
// Phase 3 audit (P3A-10, PH2-01): per-stage profile of the real-time callback.
//
// CallbackDeadline says whether a block was late and whether the thread was running (CPU-bound / pre-empted). This
// says where the time went inside the callback, so a deadline miss can be attributed to a stage instead of being read
// from average CPU use:
//   prelude      gate, physical channel maps, logical output binding, monitor set-up
//   instruments  instrument rack render (in-process and crash-safe helpers)
//   channels     recorders, input meters and the Main channel loop (channel DSP, channel inserts, Broadcast taps)
//   mix          buses, sends, Main master, Broadcast mixer and master chain, Control Room
//   monitors     musician monitor (IEM) mixes
//   outputs      logical output copies to the driver, gate release
// plus the time spent waiting for crash-safe plug-in helpers (included in the stage that called them).
//
// Off by default. When off a callback costs one relaxed load. When on, seven steady_clock reads per callback.
// Single writer (the audio thread); any thread may read. No allocation, no lock.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace pulse::prof {

enum Stage { prelude = 0, instruments, channels, mix, monitors, outputs, stageCount };
inline const char *stageName(int s) {
  static const char *names[stageCount] = {"prelude", "instruments", "channels", "mix", "monitors", "outputs"};
  return s >= 0 && s < stageCount ? names[s] : "?";
}

// Time the calling thread spent waiting for crash-safe plug-in helpers during the current callback.
inline std::int64_t &sandboxWaitNs() noexcept {
  thread_local std::int64_t ns = 0;
  return ns;
}

struct StageProfile {
  std::atomic<bool> enabled{false};
  std::atomic<std::uint64_t> blocks{0}, misses{0};
  std::array<std::atomic<std::uint64_t>, stageCount> sumNs{}, maxNs{}, missSumNs{};
  std::array<std::atomic<std::uint32_t>, stageCount> dominantOnMiss{};
  std::atomic<std::uint64_t> sandboxSumNs{0}, sandboxMaxNs{0}, sandboxOnMissNs{0};
  std::atomic<std::uint32_t> missWithSandboxWait{0};
  // Breakdown of the single longest callback.
  std::atomic<std::uint64_t> worstNs{0}, worstSandboxNs{0};
  std::array<std::atomic<std::uint64_t>, stageCount> worstStageNs{};

  void reset() noexcept {
    blocks.store(0, std::memory_order_relaxed);
    misses.store(0, std::memory_order_relaxed);
    for (int s = 0; s < stageCount; ++s) {
      sumNs[(size_t)s].store(0, std::memory_order_relaxed);
      maxNs[(size_t)s].store(0, std::memory_order_relaxed);
      missSumNs[(size_t)s].store(0, std::memory_order_relaxed);
      dominantOnMiss[(size_t)s].store(0, std::memory_order_relaxed);
      worstStageNs[(size_t)s].store(0, std::memory_order_relaxed);
    }
    for (auto *a : {&sandboxSumNs, &sandboxMaxNs, &sandboxOnMissNs, &worstNs, &worstSandboxNs})
      a->store(0, std::memory_order_relaxed);
    missWithSandboxWait.store(0, std::memory_order_relaxed);
  }
  static void raise(std::atomic<std::uint64_t> &a, std::uint64_t v) noexcept {
    if (v > a.load(std::memory_order_relaxed))
      a.store(v, std::memory_order_relaxed); // single writer
  }
  void record(const std::array<std::int64_t, stageCount> &ns, std::int64_t sandbox, std::int64_t wall, std::int64_t budget) noexcept {
    blocks.fetch_add(1, std::memory_order_relaxed);
    int top = 0;
    for (int s = 0; s < stageCount; ++s) {
      const auto v = (std::uint64_t)std::max<std::int64_t>(0, ns[(size_t)s]);
      sumNs[(size_t)s].fetch_add(v, std::memory_order_relaxed);
      raise(maxNs[(size_t)s], v);
      if (ns[(size_t)s] > ns[(size_t)top])
        top = s;
    }
    const auto sb = (std::uint64_t)std::max<std::int64_t>(0, sandbox);
    sandboxSumNs.fetch_add(sb, std::memory_order_relaxed);
    raise(sandboxMaxNs, sb);
    if (wall > budget) {
      misses.fetch_add(1, std::memory_order_relaxed);
      dominantOnMiss[(size_t)top].fetch_add(1, std::memory_order_relaxed);
      for (int s = 0; s < stageCount; ++s)
        missSumNs[(size_t)s].fetch_add((std::uint64_t)std::max<std::int64_t>(0, ns[(size_t)s]), std::memory_order_relaxed);
      sandboxOnMissNs.fetch_add(sb, std::memory_order_relaxed);
      if (sb > 0)
        missWithSandboxWait.fetch_add(1, std::memory_order_relaxed);
    }
    if ((std::uint64_t)wall > worstNs.load(std::memory_order_relaxed)) {
      worstNs.store((std::uint64_t)wall, std::memory_order_relaxed);
      worstSandboxNs.store(sb, std::memory_order_relaxed);
      for (int s = 0; s < stageCount; ++s)
        worstStageNs[(size_t)s].store((std::uint64_t)std::max<std::int64_t>(0, ns[(size_t)s]), std::memory_order_relaxed);
    }
  }
};

// One callback. mark(s) attributes the time since the previous mark to stage s; the rest goes to `outputs` when the
// scope ends. Nested code reaches the active scope through current() (audio thread only).
struct Scope {
  using Clock = std::chrono::steady_clock;
  StageProfile *profile = nullptr;
  Scope *previous = nullptr;
  Clock::time_point start{}, last{};
  std::array<std::int64_t, stageCount> ns{};
  std::int64_t budgetNs = 0, sandboxAtStart = 0;
  static Scope *&current() noexcept {
    thread_local Scope *s = nullptr;
    return s;
  }
  Scope(StageProfile &p, int frames, double rate) noexcept {
    if (!p.enabled.load(std::memory_order_relaxed) || frames <= 0 || !(rate > 0))
      return;
    profile = &p;
    previous = current();
    current() = this;
    budgetNs = (std::int64_t)(1e9 * frames / rate);
    sandboxAtStart = sandboxWaitNs();
    start = last = Clock::now();
  }
  void mark(Stage s) noexcept {
    if (!profile)
      return;
    const auto t = Clock::now();
    ns[(size_t)s] += std::chrono::duration_cast<std::chrono::nanoseconds>(t - last).count();
    last = t;
  }
  ~Scope() noexcept {
    if (!profile)
      return;
    mark(outputs);
    profile->record(ns, sandboxWaitNs() - sandboxAtStart, std::chrono::duration_cast<std::chrono::nanoseconds>(last - start).count(), budgetNs);
    current() = previous;
  }
  Scope(const Scope &) = delete;
  Scope &operator=(const Scope &) = delete;
};
inline void mark(Stage s) noexcept {
  if (auto *c = Scope::current())
    c->mark(s);
}

} // namespace pulse::prof
