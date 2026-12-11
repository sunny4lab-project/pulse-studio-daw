#pragma once
// Phase 8 (MIDI-P8-01) MIDI effects: arpeggiator, chord generator, note repeater, transpose, velocity processing
// and channel filter, chained in a configurable order with per-effect bypass.
//
// One implementation serves both uses:
//  - realtime: the instrument rack runs live MIDI input through the chain in the device callback. A Chain is built
//    on the message thread (all tables precomputed, scratch buffers reserved); process() never allocates, locks
//    or blocks; buffers are fixed and overflow is counted, not grown.
//  - offline: Arrangement notes are rendered through the same chain on the message thread (applyOffline), so what
//    plays from the Arrangement matches what the effect does live, sample for sample on the beat grid.
// Stuck notes: the chain tracks every note it has sounding at its output. A note-on for a note already sounding
// is preceded by its note-off; flush() ends everything it has sounding (bypass changes, new chains, transport
// stop, panic).
#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <vector>
#include "MidiTheory.h"

namespace pulse::midi::fx {

inline const char* effectName(int t) {
  static const char* n[] = {"Arpeggiator", "Chord generator", "Note repeater", "MIDI transpose", "Velocity", "Channel filter"};
  return t >= 0 && t < fxTypeCount ? n[t] : "MIDI effect";
}
// Defaults that make each effect do something audible when added.
inline Effect makeEffect(int type) {
  Effect e; e.type = std::clamp(type, 0, fxTypeCount - 1); e.p.fill(0.f);
  switch (e.type) {
    case fxArpeggiator: e.p = {0.f, 4.f, 1.f, .5f, 0.f, 0, 0, 0}; break;
    case fxChord: e.p = {(float)chordMajor, 0.f, 0.f, 0.f, 0, 0, 0, 0}; break;
    case fxRepeat: e.p = {4.f, .5f, .1f, 0.f, 0, 0, 0, 0}; break;
    case fxTranspose: e.p = {0.f, 0.f, 0.f, 0, 0, 0, 0, 0}; break;
    case fxVelocity: e.p = {1.f, 0.f, 1.f, 127.f, 0.f, 0.f, 0, 0}; break;
    case fxChannelFilter: e.p = {65535.f, 0.f, 0, 0, 0, 0, 0, 0}; break;
    default: break;
  }
  return e;
}
inline bool validEffect(const Effect& e) {
  if (e.type < 0 || e.type >= fxTypeCount) return false;
  for (float v : e.p) if (!std::isfinite(v)) return false;
  const auto& p = e.p;
  switch (e.type) {
    case fxArpeggiator: return p[0] >= 0 && p[0] <= 4 && p[1] >= .25f && p[1] <= 16 && p[2] >= 1 && p[2] <= 4 && p[3] >= .05f && p[3] <= 1;
    case fxChord: return p[0] >= 0 && p[0] < chordQualityCount && p[1] >= 0 && p[1] <= 3 && p[3] >= 0 && p[3] <= 1;
    case fxRepeat: return p[0] >= .25f && p[0] <= 16 && p[1] >= .05f && p[1] <= 1 && p[2] >= 0 && p[2] <= 1 && p[3] >= 0 && p[3] <= 64;
    case fxTranspose: return p[0] >= -48 && p[0] <= 48 && p[1] >= -4 && p[1] <= 4;
    case fxVelocity: return p[0] >= 0 && p[0] <= 2 && p[1] >= -127 && p[1] <= 127 && p[2] >= 1 && p[2] <= 127 && p[3] >= 1 && p[3] <= 127 && p[2] <= p[3] && p[4] >= 0 && p[4] <= 127 && p[5] >= 0 && p[5] <= 64;
    case fxChannelFilter: return p[0] >= 0 && p[0] <= 65535 && p[1] >= 0 && p[1] <= 16;
    default: return false;
  }
}

// A MIDI event in seconds. kind: 0 note off, 1 note on, 2 other channel message (status/data1/data2 kept).
// channel 0 = the track's channel (Arrangement notes without a channel), otherwise 1-16.
struct Event {
  double t = 0;
  std::uint8_t kind = 0, channel = 0, data1 = 0, data2 = 0, status = 0;
};
inline bool earlier(const Event& a, const Event& b) { return a.t < b.t || (a.t == b.t && a.kind < b.kind); }   // offs first

// Fixed-capacity event list: never grows after construction.
struct Events {
  std::vector<Event> v; int n = 0; int dropped = 0;
  explicit Events(int capacity = 0) { v.resize((std::size_t)capacity); }
  void clear() { n = 0; }
  void push(const Event& e) { if (n < (int)v.size()) v[(std::size_t)n++] = e; else ++dropped; }
  const Event* begin() const { return v.data(); }
  const Event* end() const { return v.data() + n; }
};

// Pending note-offs (gate) for the time-based effects.
struct PendingOffs {
  static constexpr int cap = 128;
  std::array<Event, cap> e{}; int n = 0;
  void add(const Event& x) { if (n < cap) e[(std::size_t)n++] = x; }
  // Emits offs with t < before (or <= when inclusive), in time order.
  template <class Out> void emitUntil(double before, bool inclusive, Out& out) {
    for (;;) {
      int best = -1;
      for (int i = 0; i < n; ++i) if ((inclusive ? e[(std::size_t)i].t <= before : e[(std::size_t)i].t < before) && (best < 0 || e[(std::size_t)i].t < e[(std::size_t)best].t)) best = i;
      if (best < 0) return;
      out.push(e[(std::size_t)best]);
      e[(std::size_t)best] = e[(std::size_t)--n];
    }
  }
  template <class Out> void emitAll(double at, Out& out) { for (int i = 0; i < n; ++i) { auto x = e[(std::size_t)i]; x.t = std::min(x.t, at); out.push(x); } n = 0; }
};

inline int ch16(int c) { return std::clamp(c, 0, 16); }
inline std::uint8_t clampVel(double v) { return (std::uint8_t)std::clamp((int)std::lround(v), 1, 127); }

// One effect in a chain, with its runtime state.
class Stage {
 public:
  Stage(const Effect& fx, const Scale& s) : cfg(fx), scale(s) {
    if (cfg.type == fxChord) {
      if (cfg.p[2] >= .5f) chordRel.clear();   // in scale: computed per note
      else for (int i : invert(chordIntervals((int)cfg.p[0]), (int)cfg.p[1])) chordRel.push_back(i);
      chordSize = (int)chordIntervals((int)cfg.p[0]).size();
    }
    reset();
  }
  bool bypassed() const { return cfg.bypass; }
  void reset() {
    for (auto& a : map) a.fill(-1);
    for (auto& a : chordCount) a.fill(0);
    held = 0; physical = 0; order = 0; step = 0; sounding = false; offs.n = 0; repeatCount = 0; lastLine = -1e300;
  }

  // Processes `in` (sorted) over [from, to) into `out`, interleaving generated events in time order.
  template <class Out> void run(const Event* in, int n, double from, double to, const launch::TempoMap& m, Out& out) {
    double cursor = from;
    for (int i = 0; i < n; ++i) {
      const auto& e = in[i];
      tick(cursor, e.t, m, out);
      cursor = std::max(cursor, e.t);
      handle(e, m, out);
    }
    tick(cursor, to, m, out);
  }
  // Ends everything this stage generates on its own (arp / repeat notes); the chain ends the rest.
  template <class Out> void stop(double at, Out& out) {
    offs.emitAll(at, out);
    if (sounding) { out.push(off(at, soundCh, soundPitch)); sounding = false; }
    held = 0; physical = 0; repeatCount = 0;
  }

 private:
  static Event off(double t, int c, int p) { Event e; e.t = t; e.kind = 0; e.channel = (std::uint8_t)c; e.data1 = (std::uint8_t)p; return e; }
  static Event on(double t, int c, int p, int v) { Event e; e.t = t; e.kind = 1; e.channel = (std::uint8_t)c; e.data1 = (std::uint8_t)p; e.data2 = (std::uint8_t)std::clamp(v, 1, 127); return e; }
  int channelIndex(int c) const { return std::clamp(c, 0, 16); }

  template <class Out> void handle(const Event& e, const launch::TempoMap& m, Out& out) {
    if (cfg.bypass) { out.push(e); return; }
    const auto& p = cfg.p;
    switch (cfg.type) {
      case fxTranspose: {
        if (e.kind == 2) { out.push(e); return; }
        auto& slot = map[(std::size_t)channelIndex(e.channel)][e.data1];
        if (e.kind == 1) {
          int q = e.data1 + (int)std::lround(p[0]) + 12 * (int)std::lround(p[1]);
          if (p[2] >= .5f) q = snapToScale(q, scale);
          if (q < 0 || q > 127) { slot = -2; return; }   // out of range: dropped, and so is its note-off
          slot = (std::int16_t)q; auto x = e; x.data1 = (std::uint8_t)q; out.push(x);
        } else {
          if (slot == -2) { slot = -1; return; }
          const int q = slot >= 0 ? slot : e.data1; slot = -1; auto x = e; x.data1 = (std::uint8_t)q; out.push(x);
        }
        return;
      }
      case fxVelocity: {
        if (e.kind != 1) { out.push(e); return; }
        double v = p[4] >= 1.f ? (double)p[4] : e.data2 * (double)p[0] + p[1];
        if (p[5] > 0) { rng = rng * 1664525u + 1013904223u; v += ((double)(rng >> 8) / 16777216.0 * 2.0 - 1.0) * p[5]; }
        v = std::clamp(v, (double)p[2], (double)p[3]);
        auto x = e; x.data2 = clampVel(v); out.push(x); return;
      }
      case fxChannelFilter: {
        const int c = std::max(1, (int)e.channel);
        const auto mask = (std::uint32_t)p[0];
        if (e.kind == 2) { if ((mask >> (c - 1)) & 1u) { auto x = e; if (p[1] >= 1) x.channel = (std::uint8_t)p[1]; out.push(x); } return; }
        auto& slot = map[(std::size_t)channelIndex(e.channel)][e.data1];
        if (e.kind == 1) {
          if (!((mask >> (c - 1)) & 1u)) { slot = -2; return; }
          const int oc = p[1] >= 1 ? (int)p[1] : e.channel; slot = (std::int16_t)oc; auto x = e; x.channel = (std::uint8_t)oc; out.push(x);
        } else {
          if (slot == -2) { slot = -1; return; }
          if (slot == -1) { if (!((mask >> (c - 1)) & 1u)) return; auto x = e; if (p[1] >= 1) x.channel = (std::uint8_t)p[1]; out.push(x); return; }
          auto x = e; x.channel = (std::uint8_t)slot; slot = -1; out.push(x);
        }
        return;
      }
      case fxChord: {
        if (e.kind == 2) { out.push(e); return; }
        const auto ci = (std::size_t)channelIndex(e.channel);
        auto& count = chordCount[ci][e.data1];
        auto& stored = chordNotes[ci][e.data1];
        if (e.kind == 1) {
          // retrigger: end what this key started before
          for (int k = 0; k < count; ++k) out.push(off(e.t, e.channel, stored[(std::size_t)k]));
          count = 0;
          std::array<int, 8> pitches{}; int np = 0;
          if (p[2] >= .5f) {
            int q = snapToScale(e.data1, scale); pitches[(std::size_t)np++] = q;
            for (int k = 1; k < chordSize && np < 8; ++k) { q = scaleStep(q, 2, scale); pitches[(std::size_t)np++] = q; }
            for (int inv = 0; inv < (int)p[1] && np > 0; ++inv) { int lo = 0; for (int k = 1; k < np; ++k) if (pitches[(std::size_t)k] < pitches[(std::size_t)lo]) lo = k; pitches[(std::size_t)lo] += 12; }
            // keep the played key as the lowest note's reference: shift so the original key sounds
          } else {
            for (int r : chordRel) if (np < 8) pitches[(std::size_t)np++] = e.data1 + r;
          }
          for (int k = 0; k < np; ++k) {
            const int q = pitches[(std::size_t)k];
            if (q < 0 || q > 127) continue;
            bool dup = false; for (int j = 0; j < count; ++j) dup |= stored[(std::size_t)j] == q;
            if (dup) continue;
            stored[(std::size_t)count++] = (std::uint8_t)q;
            const int v = (q == e.data1 || p[3] <= 0.f) ? e.data2 : (int)std::lround(p[3] * 127.f);
            out.push(on(e.t, e.channel, q, v));
          }
        } else {
          for (int k = 0; k < count; ++k) out.push(off(e.t, e.channel, stored[(std::size_t)k]));
          count = 0;
        }
        return;
      }
      case fxArpeggiator: {
        if (e.kind == 2) { out.push(e); return; }
        const bool latch = p[4] >= .5f;
        if (e.kind == 1) {
          if (latch && physical == 0) held = 0;   // a new chord after releasing replaces the latched one
          ++physical;
          removeHeld(e.channel, e.data1);
          if (held < maxHeld) heldNotes[(std::size_t)held++] = {e.data1, e.data2, e.channel, order++};
        } else {
          physical = std::max(0, physical - 1);
          if (!latch) removeHeld(e.channel, e.data1);
          if (held == 0) {   // last key released: the arpeggio note ends with it
            offs.emitAll(e.t, out);
            if (sounding) { out.push(off(e.t, soundCh, soundPitch)); sounding = false; }
            step = 0;
          }
        }
        return;
      }
      case fxRepeat: {
        if (e.kind == 2) { out.push(e); return; }
        if (e.kind == 1) {
          removeHeld(e.channel, e.data1);
          if (held < maxHeld) heldNotes[(std::size_t)held++] = {e.data1, e.data2, e.channel, 0, e.t};
          const double stepLen = 60.0 / std::max(1.0, m.tempoAt(e.t)) / std::max(.25f, p[0]);
          out.push(on(e.t, e.channel, e.data1, e.data2));
          offs.add(off(e.t + std::max(1e-4, stepLen * p[1]), e.channel, e.data1));
        } else {
          removeHeld(e.channel, e.data1);
          // the gate of the last repeat ends the note; end it now if the key is released earlier
          for (int i = 0; i < offs.n; ++i) if (offs.e[(std::size_t)i].data1 == e.data1 && offs.e[(std::size_t)i].channel == e.channel) offs.e[(std::size_t)i].t = std::min(offs.e[(std::size_t)i].t, e.t);
          offs.emitUntil(e.t, true, out);
        }
        return;
      }
      default: out.push(e); return;
    }
  }

  template <class Out> void tick(double a, double b, const launch::TempoMap& m, Out& out) {
    if (cfg.bypass || b <= a) { if (!cfg.bypass) offs.emitUntil(b, false, out); return; }
    if (cfg.type != fxArpeggiator && cfg.type != fxRepeat) return;
    const double rate = std::max(.25f, cfg.p[0 + (cfg.type == fxArpeggiator ? 1 : 0)]);
    const double stepB = 1.0 / rate;
    double beat = std::ceil(beatAt(m, a) / stepB - 1e-9) * stepB;
    for (int guard = 0; guard < 4096; ++guard) {
      const double t = secondsAtBeat(m, beat);
      if (t >= b) break;
      if (t >= a) {
        offs.emitUntil(t, true, out);
        if (cfg.type == fxArpeggiator) arpStep(t, stepB, m, out);
        else repeatStep(t, stepB, m, out);
      }
      beat += stepB;
    }
    offs.emitUntil(b, false, out);
  }

  template <class Out> void arpStep(double t, double stepB, const launch::TempoMap& m, Out& out) {
    if (sounding) { out.push(off(t, soundCh, soundPitch)); sounding = false; }
    if (held == 0) return;
    std::array<HeldNote, maxHeld> sorted{};
    for (int i = 0; i < held; ++i) sorted[(std::size_t)i] = heldNotes[(std::size_t)i];
    const int mode = (int)cfg.p[0];
    if (mode == 4) std::sort(sorted.begin(), sorted.begin() + held, [](const HeldNote& x, const HeldNote& y) { return x.order < y.order; });
    else std::sort(sorted.begin(), sorted.begin() + held, [](const HeldNote& x, const HeldNote& y) { return x.pitch < y.pitch; });
    const int octaves = std::clamp((int)cfg.p[2], 1, 4);
    const int len = held * octaves;
    int index = 0;
    if (mode == 1) index = len - 1 - (step % len);
    else if (mode == 2) { const int cycle = len > 1 ? 2 * len - 2 : 1; const int s = step % cycle; index = s < len ? s : cycle - s; }
    else if (mode == 3) { rng = rng * 1664525u + 1013904223u; index = (int)((rng >> 8) % (std::uint32_t)len); }
    else index = step % len;
    ++step;
    const auto& h = sorted[(std::size_t)(index % held)];
    const int pitch = h.pitch + 12 * (index / held);
    if (pitch > 127) return;
    out.push(on(t, h.channel, pitch, h.velocity));
    sounding = true; soundPitch = pitch; soundCh = h.channel;
    const double tEnd = secondsAtBeat(m, beatAt(m, t) + stepB * std::clamp((double)cfg.p[3], .05, 1.0));
    offs.add(off(std::max(t + 1e-4, tEnd - 1e-6), h.channel, pitch));
    sounding = false;   // the pending gate off ends the note
  }

  template <class Out> void repeatStep(double t, double stepB, const launch::TempoMap& m, Out& out) {
    const int maxRepeats = (int)cfg.p[3];
    for (int i = 0; i < held; ++i) {
      auto& h = heldNotes[(std::size_t)i];
      if (t <= h.pressed + 1e-6) continue;   // the press itself already sounded
      if (maxRepeats > 0 && h.order >= maxRepeats) continue;
      ++h.order;
      const double v = h.velocity * std::pow(std::max(0.0, 1.0 - (double)cfg.p[2]), (double)h.order);
      out.push(on(t, h.channel, h.pitch, std::max(1, (int)std::lround(v))));
      const double tEnd = secondsAtBeat(m, beatAt(m, t) + stepB * std::clamp((double)cfg.p[1], .05, 1.0));
      offs.add(off(std::max(t + 1e-4, tEnd - 1e-6), h.channel, h.pitch));
    }
  }

  void removeHeld(int c, int pitch) {
    for (int i = 0; i < held; ++i) if (heldNotes[(std::size_t)i].pitch == pitch && heldNotes[(std::size_t)i].channel == c) { for (int j = i; j + 1 < held; ++j) heldNotes[(std::size_t)j] = heldNotes[(std::size_t)(j + 1)]; --held; return; }
  }

  static constexpr int maxHeld = 32;
  struct HeldNote { int pitch = 0, velocity = 0, channel = 0, order = 0; double pressed = 0; };
  Effect cfg;
  Scale scale;
  std::vector<int> chordRel;
  int chordSize = 3;
  std::array<std::array<std::int16_t, 128>, 17> map{};
  std::array<std::array<std::uint8_t, 128>, 17> chordCount{};
  std::array<std::array<std::array<std::uint8_t, 8>, 128>, 17> chordNotes{};
  std::array<HeldNote, maxHeld> heldNotes{};
  int held = 0, physical = 0, order = 0, step = 0;
  bool sounding = false; int soundPitch = 0, soundCh = 0;
  int repeatCount = 0; double lastLine = 0;
  PendingOffs offs;
  std::uint32_t rng = 0x9E3779B9u;
};

class Chain {
 public:
  static constexpr int defaultCapacity = 2048;
  Chain(const std::vector<Effect>& effects, const Scale& s, int capacity = defaultCapacity) : config(effects), scale(s), a(capacity), b(capacity), result(capacity) {
    stages.reserve(effects.size());
    for (auto& e : effects) if (validEffect(e)) stages.push_back(std::make_unique<Stage>(e, s));
  }
  const std::vector<Effect>& effects() const { return config; }
  const Scale& chainScale() const { return scale; }
  bool same(const std::vector<Effect>& e, const Scale& s) const { return e == config && s == scale; }
  bool active() const { for (auto& s : stages) if (!s->bypassed()) return true; return false; }
  int dropped() const { return a.dropped + b.dropped + result.dropped; }

  // Realtime-safe. Events in [from, to) (sorted, earliest first) go through every stage; the result (sorted)
  // is in output(). Output notes are tracked so that flush() can end them.
  const Events& process(const Event* in, int n, double from, double to, const launch::TempoMap& m) {
    a.clear();
    for (int i = 0; i < n; ++i) a.push(in[i]);
    Events* src = &a; Events* dst = &b;
    for (auto& s : stages) { dst->clear(); s->run(src->begin(), src->n, from, to, m, *dst); std::swap(src, dst); }
    result.clear();
    for (const auto& e : *src) track(e);
    return result;
  }
  // Ends every note the chain has sounding, at time `at` (realtime-safe). Stage state is reset.
  const Events& flush(double at) {
    a.clear();
    for (auto& s : stages) s->stop(at, a);
    result.clear();
    for (const auto& e : a) if (e.kind == 0) track(e);
    for (int c = 0; c < 17; ++c) for (int p = 0; p < 128; ++p) if (soundingNotes[(std::size_t)c][(std::size_t)p]) { Event e; e.t = at; e.kind = 0; e.channel = (std::uint8_t)c; e.data1 = (std::uint8_t)p; result.push(e); }
    for (auto& x : soundingNotes) x.reset();
    for (auto& s : stages) s->reset();
    return result;
  }
  const Events& output() const { return result; }
  int soundingCount() const { int n = 0; for (auto& x : soundingNotes) n += (int)x.count(); return n; }

 private:
  void track(const Event& e) {
    if (e.kind == 1) {
      auto& s = soundingNotes[(std::size_t)std::min<int>(e.channel, 16)];
      if (s[e.data1]) { Event o = e; o.kind = 0; o.data2 = 0; result.push(o); }   // retrigger: end it first
      s[e.data1] = true;
    } else if (e.kind == 0) {
      auto& s = soundingNotes[(std::size_t)std::min<int>(e.channel, 16)];
      if (!s[e.data1]) return;   // an off for a note that is not sounding (already ended)
      s[e.data1] = false;
    }
    result.push(e);
  }
  std::vector<Effect> config;
  Scale scale;
  std::vector<std::unique_ptr<Stage>> stages;
  Events a, b, result;
  std::array<std::bitset<128>, 17> soundingNotes{};
};

// Offline: Arrangement notes through the chain (message thread). Notes are converted to events, rendered in short
// windows (so the fixed buffers never overflow) and paired back into notes.
inline std::vector<MidiNote> applyOffline(const std::vector<Effect>& effects, const Scale& scale, const std::vector<MidiNote>& notes, const launch::TempoMap& m) {
  bool any = false; for (auto& e : effects) any |= !e.bypass && validEffect(e);
  if (!any || notes.empty()) return notes;
  Chain chain(effects, scale, 8192);
  std::vector<Event> in; in.reserve(notes.size() * 2);
  double last = 0;
  for (auto& n : notes) {
    Event on; on.t = secondsOf(n.start); on.kind = 1; on.channel = (std::uint8_t)ch16(n.channel); on.data1 = (std::uint8_t)std::clamp(n.pitch, 0, 127); on.data2 = clampVel(n.velocity * 127.0);
    Event off = on; off.t = secondsOf(n.start + n.length); off.kind = 0; off.data2 = 0;
    in.push_back(on); in.push_back(off); last = std::max(last, off.t);
  }
  std::stable_sort(in.begin(), in.end(), earlier);
  std::vector<Event> outEvents;
  const double window = .125, end = last + 1e-3;
  std::size_t i = 0;
  for (double from = 0; from < end; from += window) {
    const double to = std::min(end, from + window);
    std::size_t j = i; while (j < in.size() && in[j].t < to) ++j;
    const auto& r = chain.process(in.data() + i, (int)(j - i), from, to, m);
    outEvents.insert(outEvents.end(), r.begin(), r.end());
    i = j;
  }
  { const auto& r = chain.flush(end); outEvents.insert(outEvents.end(), r.begin(), r.end()); }
  // Pair ons and offs.
  std::vector<MidiNote> out;
  std::array<std::array<int, 128>, 17> open{}; for (auto& x : open) x.fill(-1);
  std::vector<std::pair<double, int>> starts;   // (time, velocity) by open index
  for (auto& e : outEvents) {
    if (e.kind == 2) continue;
    auto& slot = open[(std::size_t)std::min<int>(e.channel, 16)][e.data1];
    if (e.kind == 1) {
      if (slot >= 0) slot = -1;
      slot = (int)starts.size(); starts.push_back({e.t, e.data2});
    } else if (slot >= 0) {
      const Frame s = framesAt(starts[(std::size_t)slot].first), f = framesAt(e.t);
      if (f > s) out.push_back({s, f - s, e.data1, (float)starts[(std::size_t)slot].second / 127.f, e.channel});
      slot = -1;
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const MidiNote& x, const MidiNote& y) { return x.start < y.start; });
  return out;
}

}  // namespace pulse::midi::fx
