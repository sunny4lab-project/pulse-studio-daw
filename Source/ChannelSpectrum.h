#pragma once
// Per-channel frequency analysis for the AI Engineer, on demand.
//
// Instead of analysing every channel on every audio block, one channel at a time is
// captured (4096 samples, about 85 ms at 48 kHz) by the audio callback - a plain copy,
// nothing else - and the FFT runs on the message thread. A scheduler visits channels
// that have signal, newest-unanalysed first, then oldest result first, and results are
// cached and reused until they are refreshed. Nothing runs while analysis is off or the
// AI Engineer page is hidden.
//
// Standard library only (own radix-2 FFT), so tests/dsp.cpp can test it without JUCE.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace pulse::spectrum {

constexpr int fftOrder = 12;
constexpr int fftSize = 1 << fftOrder;
constexpr int bandCount = 9;
// Band edges in Hz: sub, low, low-mid, mud, mid, upper-mid, presence, sibilance, air.
constexpr std::array<float, bandCount + 1> bandEdges{20.f, 80.f, 160.f, 315.f, 630.f, 1250.f, 2500.f, 5000.f, 10000.f, 20000.f};
inline const char* bandName(int b) {
  static const char* names[bandCount] = {"20-80 Hz", "80-160 Hz", "160-315 Hz", "315-630 Hz", "630 Hz-1.25 kHz", "1.25-2.5 kHz", "2.5-5 kHz", "5-10 kHz", "10-20 kHz"};
  return b >= 0 && b < bandCount ? names[b] : "";
}

struct Result {
  std::array<float, bandCount> power{};  // mean power per band (linear, window-compensated)
  float meanSquare = 0.f, peak = 0.f, centroidHz = 0.f;
  double time = 0.0;                     // when it was measured (seconds, caller's clock)
  bool valid = false;
  float total() const { float t = 0.f; for (float p : power) t += p; return t; }
  float share(int first, int last) const {  // fraction of total power in bands [first, last]
    const float t = total();
    if (t <= 1e-20f) return 0.f;
    float s = 0.f;
    for (int b = std::max(0, first); b <= std::min(bandCount - 1, last); ++b) s += power[(size_t)b];
    return s / t;
  }
  // The engine's legacy three bands: <250 Hz, 250 Hz-2 kHz, >2 kHz (approximate by bands).
  std::array<float, 3> threeBands() const {
    return {power[0] + power[1] + power[2] * .6f, power[2] * .4f + power[3] + power[4] + power[5] * .75f, power[5] * .25f + power[6] + power[7] + power[8]};
  }
};

// Hann-windowed FFT and band integration. Tables are built once.
class Analyzer {
 public:
  Analyzer() : window((size_t)fftSize), twiddle((size_t)fftSize / 2), data((size_t)fftSize) {
    for (int i = 0; i < fftSize; ++i) window[(size_t)i] = .5f - .5f * std::cos(6.283185307179586f * (float)i / (float)(fftSize - 1));
    for (int i = 0; i < fftSize / 2; ++i) twiddle[(size_t)i] = std::polar(1.0f, -6.283185307179586f * (float)i / (float)fftSize);
  }
  Result analyze(const float* mono, int n, double rate) {
    Result r;
    if (!mono || n < fftSize || !(rate >= 8000.0)) return r;
    double squares = 0.0;
    float peak = 0.f;
    for (int i = 0; i < fftSize; ++i) {
      float x = mono[i];
      if (!std::isfinite(x)) x = 0.f;
      squares += (double)x * x;
      peak = std::max(peak, std::abs(x));
      data[(size_t)i] = {x * window[(size_t)i], 0.f};
    }
    transform();
    const float binHz = (float)rate / (float)fftSize;
    double weighted = 0.0, sum = 0.0;
    const float norm = 1.f / ((float)fftSize * (float)fftSize * .1875f);  // Parseval with Hann power gain 3/8, one-sided
    for (int k = 1; k < fftSize / 2; ++k) {
      const float hz = (float)k * binHz;
      const float p = std::norm(data[(size_t)k]) * norm;
      sum += p;
      weighted += (double)p * hz;
      if (hz < bandEdges[0] || hz >= bandEdges[bandCount]) continue;
      int b = 0;
      while (b < bandCount - 1 && hz >= bandEdges[(size_t)b + 1]) ++b;
      r.power[(size_t)b] += p;
    }
    r.meanSquare = (float)(squares / fftSize);
    r.peak = peak;
    r.centroidHz = sum > 1e-20 ? (float)(weighted / sum) : 0.f;
    r.valid = r.meanSquare > 1e-12f;
    return r;
  }

 private:
  void transform() {  // iterative radix-2, in place
    const int n = fftSize;
    for (int i = 1, j = 0; i < n; ++i) {
      int bit = n >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) std::swap(data[(size_t)i], data[(size_t)j]);
    }
    for (int len = 2; len <= n; len <<= 1) {
      const int step = n / len;
      for (int i = 0; i < n; i += len)
        for (int k = 0; k < len / 2; ++k) {
          const auto w = twiddle[(size_t)(k * step)];
          const auto u = data[(size_t)(i + k)], v = data[(size_t)(i + k + len / 2)] * w;
          data[(size_t)(i + k)] = u + v;
          data[(size_t)(i + k + len / 2)] = u - v;
        }
    }
  }
  std::vector<float> window;
  std::vector<std::complex<float>> twiddle, data;
};

// One capture slot shared by the audio callback and the message thread.
// Idle -> (message: request) Capturing -> (audio: buffer full) Ready -> (message: take) Idle.
class Capture {
 public:
  enum State : int { idle = 0, capturing = 1, ready = 2 };
  bool request(int channel) {  // message thread
    if (state.load(std::memory_order_acquire) != idle || channel < 0) return false;
    target.store(channel, std::memory_order_relaxed);
    filled.store(0, std::memory_order_relaxed);
    state.store(capturing, std::memory_order_release);
    return true;
  }
  // Audio thread: cheap copy (mono sum) only for the requested channel.
  void push(int channel, const float* left, const float* right, int n) noexcept {
    if (state.load(std::memory_order_acquire) != capturing || channel != target.load(std::memory_order_relaxed) || !left || n <= 0) return;
    const int f = filled.load(std::memory_order_relaxed);
    const int k = std::min(n, fftSize - f);
    for (int i = 0; i < k; ++i) buffer[(size_t)(f + i)] = right ? .5f * (left[i] + right[i]) : left[i];
    filled.store(f + k, std::memory_order_relaxed);
    if (f + k >= fftSize) state.store(ready, std::memory_order_release);
  }
  // Message thread: the captured channel, or -1 if nothing is ready.
  int ready_channel() const { return state.load(std::memory_order_acquire) == ready ? target.load(std::memory_order_relaxed) : -1; }
  const float* data() const { return buffer.data(); }
  void release() { state.store(idle, std::memory_order_release); }
  // A request that never completes (channel gone or silent path skipped): give up.
  bool busy() const { return state.load(std::memory_order_acquire) == capturing; }
  void cancel() {
    int expected = capturing;
    state.compare_exchange_strong(expected, idle, std::memory_order_acq_rel);
  }
  int channel() const { return target.load(std::memory_order_relaxed); }

 private:
  std::array<float, fftSize> buffer{};
  std::atomic<int> state{idle}, target{-1}, filled{0};
};

// Chooses which channel to capture next and keeps the cached results.
class Scheduler {
 public:
  static constexpr double captureTimeout = 0.5;   // seconds before a request is abandoned
  static constexpr double maxAge = 10.0;          // results older than this are no longer used

  // `active[i]`: channel i has signal and is worth analysing. Returns the channel to
  // capture next, or -1. Unanalysed channels first, then the oldest result.
  int next(const std::vector<bool>& active, double now) const {
    int best = -1;
    double bestTime = 1e300;
    for (int i = 0; i < (int)active.size(); ++i) {
      if (!active[(size_t)i]) continue;
      const double t = i < (int)results.size() && results[(size_t)i].valid ? results[(size_t)i].time : -1e300;
      if (t < bestTime) { bestTime = t; best = i; }
    }
    if (best >= 0 && bestTime > -1e299 && now - bestTime < minInterval) return -1;  // everything fresh: rest
    return best;
  }
  void store(int channel, Result r) {
    if (channel < 0) return;
    if ((int)results.size() <= channel) results.resize((size_t)channel + 1);
    results[(size_t)channel] = r;
    ++analysed;
  }
  const Result* get(int channel, double now) const {
    if (channel < 0 || channel >= (int)results.size() || !results[(size_t)channel].valid) return nullptr;
    return now - results[(size_t)channel].time <= maxAge ? &results[(size_t)channel] : nullptr;
  }
  void resize(int channels) { results.resize((size_t)std::max(0, channels)); }
  void clear() { results.clear(); }
  std::uint64_t analysedCount() const { return analysed; }
  double minInterval = 1.0;  // don't re-capture a channel more often than this

 private:
  std::vector<Result> results;
  std::uint64_t analysed = 0;
};

}  // namespace pulse::spectrum
