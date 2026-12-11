#pragma once
// Phase 9 (INST-P9-01) DSP building blocks for the native instruments (NativeInstrument.h). Everything here is
// allocation-free after prepare(): buffers are sized on the message thread with the audio stopped, and the audio thread
// only reads and writes them. No locks, no system calls.
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pulse::native::dsp {

constexpr double pi = 3.14159265358979323846, tau = 2.0 * pi;

inline float dbToGain(float db) { return db <= -96.f ? 0.f : std::pow(10.f, db / 20.f); }
inline double noteHz(double note) { return 440.0 * std::exp2((note - 69.0) / 12.0); }
// Per-sample multiplier that decays by 60 dB in `seconds`.
inline float decayCoeff(double seconds, double rate) { return seconds <= 0 ? 0.f : (float)std::exp(-6.907755278982137 / (seconds * rate)); }
inline float flushTiny(float x) { return std::abs(x) < 1e-15f ? 0.f : x; }

// xorshift noise, deterministic per voice.
struct Rng {
  std::uint32_t s = 0x9e3779b9u;
  void seed(std::uint32_t v) { s = v ? v : 0x9e3779b9u; }
  float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s & 0xffffff) / 8388608.f - 1.f; }
};

// ADSR: linear attack, exponential decay and release (60 dB time constants).
struct Adsr {
  enum Stage { Idle, Attack, Decay, Sustain, Release };
  Stage stage = Idle;
  float level = 0.f, attackStep = 1.f, decayMul = 0.f, sustain = 1.f, releaseMul = 0.f;
  void set(double rate, float a, float d, float s, float r) {
    attackStep = (float)(1.0 / std::max(1.0, a * rate));
    decayMul = decayCoeff(std::max(0.001f, d), rate);
    sustain = std::clamp(s, 0.f, 1.f);
    releaseMul = decayCoeff(std::max(0.001f, r), rate);
  }
  void on() { stage = Attack; }
  void off() { if (stage != Idle) stage = Release; }
  void kill() { stage = Idle; level = 0.f; }
  bool active() const { return stage != Idle; }
  float next() {
    switch (stage) {
      case Attack: level += attackStep; if (level >= 1.f) { level = 1.f; stage = Decay; } break;
      case Decay: level = sustain + (level - sustain) * decayMul; if (level - sustain < 1e-4f) { level = sustain; stage = Sustain; } if (level < 1e-5f) { kill(); } break;
      case Sustain: if (sustain <= 0.f) kill(); break;
      case Release: level *= releaseMul; if (level < 1e-5f) kill(); break;
      case Idle: default: break;
    }
    return level;
  }
};

// Topology-preserving state variable filter (Zavalishin). Coefficients are recomputed by the caller as often as it
// needs (every 16 samples in the voices).
struct Svf {
  float g = 0.f, k = 1.f, a1 = 0.f, a2 = 0.f, a3 = 0.f, ic1 = 0.f, ic2 = 0.f;
  float lp = 0.f, bp = 0.f, hp = 0.f;
  void set(double cutoff, double resonance, double rate) {
    const double fc = std::clamp(cutoff, 16.0, rate * 0.45);
    g = (float)std::tan(pi * fc / rate);
    k = (float)(2.0 - 1.96 * std::clamp(resonance, 0.0, 1.0));
    a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
  }
  void reset() { ic1 = ic2 = 0.f; }
  float process(float v0) {
    const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = flushTiny(2.f * v1 - ic1); ic2 = flushTiny(2.f * v2 - ic2);
    lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    return lp;
  }
};

// Band-limited oscillator (polyBLEP saw / pulse, naive triangle and sine are band-limited enough for their spectra).
inline float polyBlep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
struct Osc {
  float phase = 0.f;
  // wave: 0 saw, 1 square, 2 triangle, 3 sine
  float next(int wave, float inc) {
    inc = std::clamp(inc, 0.f, 0.45f);
    float v;
    switch (wave) {
      case 1: v = (phase < .5f ? 1.f : -1.f) + polyBlep(phase, inc) - polyBlep(std::fmod(phase + .5f, 1.f), inc); break;
      case 2: v = 4.f * std::abs(phase - .5f) - 1.f; break;
      case 3: v = std::sin((float)tau * phase); break;
      default: v = 2.f * phase - 1.f - polyBlep(phase, inc); break;
    }
    phase += inc; if (phase >= 1.f) phase -= 1.f;
    return v;
  }
};

// One-pole smoother for control values.
struct Smooth {
  float value = 0.f, coeff = 0.f;
  void setTime(double seconds, double rate) { coeff = (float)std::exp(-1.0 / std::max(1.0, seconds * rate)); }
  void reset(float v) { value = v; }
  float next(float target) { value = target + (value - target) * coeff; return value; }
};

// Fixed-capacity delay line with fractional (linear) reads.
struct DelayLine {
  std::vector<float> data; int mask = 0, write = 0;
  void prepare(int capacity) { int n = 1; while (n < capacity + 4) n <<= 1; data.assign((size_t)n, 0.f); mask = n - 1; write = 0; }
  void reset() { std::fill(data.begin(), data.end(), 0.f); write = 0; }
  void push(float x) { if (data.empty()) return; data[(size_t)write] = x; write = (write + 1) & mask; }
  // delay in samples (>= 1) behind the last pushed sample
  float read(float delay) const {
    if (data.empty()) return 0.f;
    delay = std::clamp(delay, 1.f, (float)(mask - 2));
    const float pos = (float)write - delay; const int i = (int)std::floor(pos); const float f = pos - (float)i;
    const float a = data[(size_t)(i & mask)], b = data[(size_t)((i + 1) & mask)];
    return a + (b - a) * f;
  }
};

// Stereo chorus / ensemble: two modulated delays with quadrature LFOs.
struct Chorus {
  DelayLine l, r; double rate = 48000; float phase = 0.f;
  void prepare(double sr) { rate = sr; l.prepare((int)(sr * 0.05)); r.prepare((int)(sr * 0.05)); phase = 0.f; }
  void reset() { l.reset(); r.reset(); }
  void process(float* L, float* R, int n, float mix, float speedHz, float depthMs) {
    if (mix <= 0.f) return;
    const float inc = (float)(speedHz / rate), base = (float)(0.007 * rate), depth = (float)(depthMs * 0.001 * rate);
    for (int i = 0; i < n; ++i) {
      const float m1 = std::sin((float)tau * phase), m2 = std::cos((float)tau * phase);
      phase += inc; if (phase >= 1.f) phase -= 1.f;
      l.push(L[i]); r.push(R[i]);
      const float wl = l.read(base + depth * (1.f + m1)), wr = r.read(base + depth * (1.f + m2));
      L[i] = L[i] * (1.f - .5f * mix) + wl * mix * .7f;
      R[i] = R[i] * (1.f - .5f * mix) + wr * mix * .7f;
    }
  }
};

// Ping-pong feedback delay.
struct StereoDelay {
  DelayLine l, r; double rate = 48000; Smooth time;
  void prepare(double sr) { rate = sr; l.prepare((int)(sr * 1.6)); r.prepare((int)(sr * 1.6)); time.setTime(0.2, sr); time.reset((float)(0.35 * sr)); }
  void reset() { l.reset(); r.reset(); }
  void process(float* L, float* R, int n, float mix, float seconds, float feedback) {
    if (mix <= 0.f) return;
    const float target = (float)(std::clamp(seconds, 0.02f, 1.5f) * rate); feedback = std::clamp(feedback, 0.f, .85f);
    for (int i = 0; i < n; ++i) {
      const float d = time.next(target);
      const float yl = l.read(d), yr = r.read(d);
      l.push(flushTiny(L[i] * .5f + R[i] * .5f + yr * feedback)); r.push(flushTiny(yl * feedback));
      L[i] += yl * mix; R[i] += yr * mix;
    }
  }
};

// Tremolo / auto-pan (electric piano): depth 0..1, rate Hz; stereo phase offset gives the classic pan.
struct AutoPan {
  float phase = 0.f;
  void process(float* L, float* R, int n, float depth, float hz, double rate) {
    if (depth <= 0.f) return;
    const float inc = (float)(hz / rate);
    for (int i = 0; i < n; ++i) {
      const float s = std::sin((float)tau * phase); phase += inc; if (phase >= 1.f) phase -= 1.f;
      L[i] *= 1.f - depth * .5f * (1.f + s); R[i] *= 1.f - depth * .5f * (1.f - s);
    }
  }
};

// Tonewheel scanner vibrato / chorus: a short modulated delay (V1-V3), mixed with the dry signal for C1-C3.
struct Scanner {
  DelayLine line; double rate = 48000; float phase = 0.f;
  void prepare(double sr) { rate = sr; line.prepare((int)(sr * 0.01)); }
  void reset() { line.reset(); }
  // mode 0 off, 1 V1, 2 C1, 3 V2, 4 C2, 5 V3, 6 C3 (mono signal)
  void process(float* x, int n, int mode) {
    if (mode <= 0) return;
    const float depthMs = mode <= 2 ? .25f : mode <= 4 ? .5f : .85f; const bool chorus = mode % 2 == 0;
    const float inc = (float)(6.9 / rate), base = (float)(0.0012 * rate), depth = (float)(depthMs * 0.001 * rate);
    for (int i = 0; i < n; ++i) {
      const float m = std::sin((float)tau * phase); phase += inc; if (phase >= 1.f) phase -= 1.f;
      line.push(x[i]);
      const float wet = line.read(base + depth * m);
      x[i] = chorus ? .5f * (x[i] + wet) : wet;
    }
  }
};

// Rotary speaker: crossover at 800 Hz; the horn and drum rotate at independent speeds that accelerate and brake with
// their own inertia. Each rotor is a Doppler delay plus amplitude modulation, heard by two microphones (stereo).
struct Rotary {
  DelayLine hornL, hornR, drumL, drumR; Svf split; double rate = 48000;
  float hornPhase = 0.f, drumPhase = .25f, hornHz = .8f, drumHz = .67f;
  void prepare(double sr) { rate = sr; for (auto* d : {&hornL, &hornR, &drumL, &drumR}) d->prepare((int)(sr * 0.01)); split.set(800.0, 0.3, sr); }
  void reset() { for (auto* d : {&hornL, &hornR, &drumL, &drumR}) d->reset(); split.reset(); }
  // speed 0 stop (brake), 1 slow (chorale), 2 fast (tremolo). mix 0 = bypass (mono to both sides)
  void process(const float* x, float* L, float* R, int n, int speed, float mix) {
    const float hornTarget = speed == 2 ? 6.8f : speed == 1 ? .8f : 0.f, drumTarget = speed == 2 ? 5.9f : speed == 1 ? .67f : 0.f;
    // horn reaches its speed in about 1 s, the heavier drum in about 4 s
    const float hornK = (float)(1.0 - std::exp(-1.0 / (0.25 * rate))), drumK = (float)(1.0 - std::exp(-1.0 / (1.1 * rate)));
    const float hornDepth = (float)(0.00035 * rate), drumDepth = (float)(0.0002 * rate), base = (float)(0.0015 * rate);
    for (int i = 0; i < n; ++i) {
      hornHz += (hornTarget - hornHz) * hornK; drumHz += (drumTarget - drumHz) * drumK;
      hornPhase += hornHz / (float)rate; if (hornPhase >= 1.f) hornPhase -= 1.f;
      drumPhase += drumHz / (float)rate; if (drumPhase >= 1.f) drumPhase -= 1.f;
      split.process(x[i]);
      const float low = split.lp, high = x[i] - split.lp;
      const float hs = std::sin((float)tau * hornPhase), hc = std::cos((float)tau * hornPhase);
      const float ds = std::sin((float)tau * drumPhase), dc = std::cos((float)tau * drumPhase);
      hornL.push(high); hornR.push(high); drumL.push(low); drumR.push(low);
      const float hl = hornL.read(base + hornDepth * (1.f + hs)) * (1.f + .45f * hc);
      const float hr = hornR.read(base + hornDepth * (1.f - hs)) * (1.f - .45f * hc);
      const float dl = drumL.read(base + drumDepth * (1.f + ds)) * (1.f + .2f * dc);
      const float dr = drumR.read(base + drumDepth * (1.f - ds)) * (1.f - .2f * dc);
      const float wl = .75f * (hl + dl), wr = .75f * (hr + dr);
      L[i] = x[i] * (1.f - mix) + wl * mix; R[i] = x[i] * (1.f - mix) + wr * mix;
    }
  }
};

// Output safety: transparent below 0.9, then a smooth knee towards +/-1.2 so a pile-up of voices never produces a
// harsh digital clip or an unexpected jump in level downstream.
inline float safety(float x) {
  if (!std::isfinite(x)) return 0.f;
  const float a = std::abs(x);
  if (a <= .9f) return x;
  const float over = a - .9f, y = .9f + .3f * std::tanh(over / .3f);
  return x < 0 ? -y : y;
}

}  // namespace pulse::native::dsp
