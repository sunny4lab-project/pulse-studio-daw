#pragma once
// Broadcast timeline automation and ride undo (standard library only; unit
// tested in tests/dsp.cpp).
//
// Lanes: one per broadcast channel, points of (transport seconds, fader dB,
// broadcast mute). Gain is interpolated linearly in dB; mute steps. The
// Broadcast page samples and applies them on the message thread while the
// transport plays; the engine's normal gain smoothing does the rest.
//
// Modes: Off (lanes kept, ignored), Read (play lanes back), Touch (play back,
// but record a channel while its fader is held), Write (record every channel
// while playing). Recording overwrites the stretch of time it passes over and
// is thinned when the pass ends.
//
// RideJournal keeps one gain snapshot per second for the last few minutes of
// automatic riding so the operator can put the faders back as they were.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <sstream>
#include <string>
#include <vector>
#include "LaunchQuantize.h"

// Tempo-relative lanes (format 16, attribute tempo="1"): points are stored in bars from the start
// (fractional, 0 = start of bar 1) and follow the project's tempo map, so a ride recorded over
// "bar 9 to bar 17" stays there when tempo or meter changes. The public API stays in transport
// seconds; only stored point times (Lane::points[i].t) are in lane units, see secondsOf().
// Time-based lanes (the default, and every older project) are unchanged.

namespace pulse::bcauto {

enum class Mode : int { Off = 0, Read = 1, Touch = 2, Write = 3 };
constexpr int modeCount = 4;
inline Mode modeFromInt(int v) { return (Mode)std::clamp(v, 0, modeCount - 1); }
inline const char* modeName(Mode m) {
  switch (m) {
    case Mode::Read: return "Read";
    case Mode::Touch: return "Touch";
    case Mode::Write: return "Write";
    default: return "Off";
  }
}

struct Point {
  double t = 0.0;
  float db = 0.0f;
  bool mute = false;
  float pan = 0.0f;   // -1 left .. +1 right (channel lanes); buses and master leave it at 0
  bool operator==(const Point& o) const { return t == o.t && db == o.db && mute == o.mute && pan == o.pan; }
};

constexpr int maxLanes = 256;
constexpr std::size_t maxPoints = 20000;   // per lane; about 11 minutes of unthinned writing
constexpr float minDb = -60.0f, maxDb = 3.52f;
constexpr double maxSeconds = 24.0 * 3600.0;

struct Lane {
  std::string name;              // channel name when recorded, for reconciling
  std::vector<Point> points;     // sorted by t, no duplicates
  bool panAutomated = false;     // pan was recorded or edited: playback also sets pan (format 16)
  bool tempoRelative = false;    // points in bars, following the tempo map (format 16)
};

class Lanes {
 public:
  int size() const { return (int)lanes.size(); }
  void resize(int n) { n = std::clamp(n, 0, maxLanes); lanes.resize((std::size_t)n); writers.resize((std::size_t)n); }
  const Lane* lane(int ch) const { return ch >= 0 && ch < size() ? &lanes[(std::size_t)ch] : nullptr; }
  bool has(int ch) const { auto* l = lane(ch); return l && !l->points.empty(); }
  int pointCount() const { std::size_t n = 0; for (auto& l : lanes) n += l.points.size(); return (int)n; }
  unsigned revision() const { return changes; }

  // Tempo map used by tempo-relative lanes (message thread; set before reading or writing).
  void setTempo(const launch::TempoMap& m) { if (!(m == tempo)) { tempo = m; ++changes; } }
  const launch::TempoMap& tempoMap() const { return tempo; }
  // Lane units <-> transport seconds.
  double toLane(const Lane& l, double seconds) const { return l.tempoRelative ? tempo.barPosition(seconds) : seconds; }
  double secondsOf(const Lane& l, double t) const { return l.tempoRelative ? tempo.secondsAtBarPosition(t) : t; }
  double pointSeconds(int ch, int index) const { auto* l = lane(ch); return l && index >= 0 && index < (int)l->points.size() ? secondsOf(*l, l->points[(std::size_t)index].t) : 0.0; }
  bool tempoRelative(int ch) const { auto* l = lane(ch); return l && l->tempoRelative; }
  // Switches a lane between seconds and bars; points keep their current time.
  bool setTempoRelative(int ch, bool on) {
    if (ch < 0 || ch >= size() || writing(ch)) return false;
    auto& l = lanes[(std::size_t)ch];
    if (l.tempoRelative == on) return true;
    std::vector<Point> next;
    for (auto q : l.points) { const double s = secondsOf(l, q.t); q.t = on ? tempo.barPosition(s) : s; if (!next.empty() && q.t <= next.back().t + 1e-9) continue; next.push_back(q); }
    l.points.swap(next); l.tempoRelative = on; ++changes;
    return true;
  }

  // Value at time t: holds the first/last value outside the recorded range.
  bool valueAt(int ch, double t, float& db, bool& mute) const { float pan; return valueAt(ch, t, db, mute, pan); }
  // Gain and pan interpolate linearly; mute steps.
  bool valueAt(int ch, double t, float& db, bool& mute, float& pan) const {
    auto* l = lane(ch);
    if (!l || l->points.empty()) return false;
    t = toLane(*l, t);
    const auto& p = l->points;
    auto it = std::upper_bound(p.begin(), p.end(), t, [](double v, const Point& q) { return v < q.t; });
    if (it == p.begin()) { db = p.front().db; mute = p.front().mute; pan = p.front().pan; return true; }
    const auto& a = *(it - 1);
    mute = a.mute;
    if (it == p.end()) { db = a.db; pan = a.pan; return true; }
    const auto& b = *it;
    const double span = b.t - a.t;
    const double k = span > 0 ? (t - a.t) / span : 0.0;
    db = (float)(a.db + (b.db - a.db) * k);
    pan = (float)(a.pan + (b.pan - a.pan) * k);
    return true;
  }

  // Records one sample of a writing pass. Points the pass moves over are
  // replaced; a jump of more than half a second (or backwards) starts a new pass.
  bool write(int ch, double t, float db, bool mute, const std::string& name = {}) { return writePoint(ch, t, db, mute, 0.0f, name, false); }
  // Records gain, mute and pan; the lane then plays pan back as well.
  bool write(int ch, double t, float db, bool mute, float pan, const std::string& name) { return writePoint(ch, t, db, mute, pan, name, true); }
  bool panAutomated(int ch) const { auto* l = lane(ch); return l && l->panAutomated; }
  void setPanAutomated(int ch, bool on) { if (ch >= 0 && ch < size()) { lanes[(std::size_t)ch].panAutomated = on; ++changes; } }

 private:
  bool writePoint(int ch, double t, float db, bool mute, float pan, const std::string& name, bool withPan) {
    if (ch < 0 || ch >= size() || !std::isfinite(t) || t < 0 || t > maxSeconds || !std::isfinite(db) || !std::isfinite(pan)) return false;
    db = std::clamp(db, minDb, maxDb);
    pan = std::clamp(pan, -1.0f, 1.0f);
    auto& l = lanes[(std::size_t)ch];
    auto& w = writers[(std::size_t)ch];
    if (w.active && (t < w.lastSeconds - 1e-6 || t - w.lastSeconds > 0.5)) endPass(ch);   // jumps are judged in seconds
    const double seconds = t;
    t = toLane(l, t);
    auto& p = l.points;
    if (!w.active) {
      w = {true, t, t, seconds};
      if (!name.empty()) l.name = name;
      erase(p, t - 1e-6, t + 1e-6);
    } else {
      erase(p, w.last + 1e-9, t + 1e-6);
    }
    if (p.size() >= maxPoints) return false;
    insert(p, {t, db, mute, pan});
    if (withPan) l.panAutomated = true;
    w.last = t; w.lastSeconds = seconds;
    ++changes;
    return true;
  }

 public:

  bool writing(int ch) const { return ch >= 0 && ch < size() && writers[(std::size_t)ch].active; }

  // Ends a pass: removes points inside it that lie on a straight line between
  // their neighbours (within 0.05 dB, same mute).
  void endPass(int ch) {
    if (ch < 0 || ch >= size()) return;
    auto& w = writers[(std::size_t)ch];
    if (!w.active) return;
    w.active = false;
    auto& p = lanes[(std::size_t)ch].points;
    std::vector<Point> out;
    out.reserve(p.size());
    for (std::size_t i = 0; i < p.size(); ++i) {
      const bool inside = p[i].t > w.start + 1e-9 && p[i].t < w.last - 1e-9;
      if (inside && !out.empty() && i + 1 < p.size()) {
        const auto& a = out.back();
        const auto& b = p[i + 1];
        const double span = b.t - a.t;
        const double k = span > 0 ? (p[i].t - a.t) / span : 0.0;
        const float line = (float)(a.db + (b.db - a.db) * k), panLine = (float)(a.pan + (b.pan - a.pan) * k);
        if (a.mute == p[i].mute && b.mute == p[i].mute && std::abs(line - p[i].db) < 0.05f && std::abs(panLine - p[i].pan) < 0.01f) continue;
      }
      out.push_back(p[i]);
    }
    p.swap(out);
    ++changes;
  }
  void endAllPasses() { for (int i = 0; i < size(); ++i) endPass(i); }

  void clear(int ch) {
    if (ch < 0 || ch >= size()) return;
    lanes[(std::size_t)ch].points.clear();
    lanes[(std::size_t)ch].panAutomated = false;
    writers[(std::size_t)ch] = {};
    ++changes;
  }
  void clearAll() { for (int i = 0; i < size(); ++i) clear(i); }

  // Channels were added, removed or reordered: keep each lane with the channel
  // of the same name (first unused match); unmatched lanes are dropped.
  void reconcile(const std::vector<std::string>& names) {
    endAllPasses();
    std::vector<Lane> next(std::min(names.size(), (std::size_t)maxLanes));
    std::vector<bool> used(lanes.size(), false);
    for (std::size_t i = 0; i < next.size(); ++i) {
      next[i].name = names[i];
      for (std::size_t j = 0; j < lanes.size(); ++j)
        if (!used[j] && !lanes[j].points.empty() && lanes[j].name == names[i]) { next[i].points = std::move(lanes[j].points); next[i].panAutomated = lanes[j].panAutomated; next[i].tempoRelative = lanes[j].tempoRelative; used[j] = true; break; }
    }
    lanes.swap(next);
    writers.assign(lanes.size(), {});
    ++changes;
  }

  // "t:db:m t:db:m ..." with t in seconds (6 decimals), db (2 decimals), m 0/1.
  static std::string encode(const std::vector<Point>& p) {
    std::string s;
    char buf[64];
    for (auto& q : p) {
      if (q.pan != 0.0f) std::snprintf(buf, sizeof buf, "%s%.6f:%.2f:%d:%.3f", s.empty() ? "" : " ", q.t, q.db, q.mute ? 1 : 0, q.pan);
      else std::snprintf(buf, sizeof buf, "%s%.6f:%.2f:%d", s.empty() ? "" : " ", q.t, q.db, q.mute ? 1 : 0);
      s += buf;
    }
    return s;
  }
  // Strict: sorted, finite, in range, at most maxPoints. Returns false on any error.
  static bool decode(const std::string& s, std::vector<Point>& out) {
    out.clear();
    std::istringstream in(s);
    std::string token;
    while (in >> token) {
      if (out.size() >= maxPoints) return false;
      double t; float db; int m; float pan = 0.0f; char tail;
      const int fields = std::sscanf(token.c_str(), "%lf:%f:%d:%f%c", &t, &db, &m, &pan, &tail);   // pan is optional (format 16)
      if (fields != 3 && fields != 4) return false;
      if (fields == 3) { char extra; if (std::sscanf(token.c_str(), "%lf:%f:%d%c", &t, &db, &m, &extra) != 3) return false; pan = 0.0f; }
      if (!std::isfinite(t) || t < 0 || t > maxSeconds || !std::isfinite(db) || db < minDb - 0.01f || db > maxDb + 0.01f || (m != 0 && m != 1)) return false;
      if (!std::isfinite(pan) || pan < -1.001f || pan > 1.001f) return false;
      if (!out.empty() && t <= out.back().t) return false;
      out.push_back({t, std::clamp(db, minDb, maxDb), m == 1, std::clamp(pan, -1.0f, 1.0f)});
    }
    return true;
  }
  // ---- Lane editing (message thread; not while the lane is being written) ----
  // Adds a point, or replaces the one at the same time. Values are clamped.
  bool setPoint(int ch, Point q) {
    if (ch < 0 || ch >= size() || writing(ch) || !std::isfinite(q.t) || q.t < 0 || q.t > maxSeconds || !std::isfinite(q.db) || !std::isfinite(q.pan)) return false;
    auto& p = lanes[(std::size_t)ch].points;
    q.t = toLane(lanes[(std::size_t)ch], q.t);   // q.t is given in seconds
    q.db = std::clamp(q.db, minDb, maxDb); q.pan = std::clamp(q.pan, -1.0f, 1.0f);
    erase(p, q.t - 1e-6, q.t + 1e-6);
    if (p.size() >= maxPoints) return false;
    insert(p, q);
    ++changes;
    return true;
  }
  // Moves point `index` to time t / value db, staying between its neighbours.
  bool movePoint(int ch, int index, double t, float db, float pan) {
    if (ch < 0 || ch >= size() || writing(ch)) return false;
    auto& p = lanes[(std::size_t)ch].points;
    if (index < 0 || index >= (int)p.size() || !std::isfinite(t) || !std::isfinite(db) || !std::isfinite(pan)) return false;
    t = toLane(lanes[(std::size_t)ch], t);
    const double lo = index > 0 ? p[(std::size_t)index - 1].t + 1e-3 : 0.0;
    const double hi = index + 1 < (int)p.size() ? p[(std::size_t)index + 1].t - 1e-3 : maxSeconds;
    if (lo > hi) return false;
    auto& q = p[(std::size_t)index];
    q.t = std::clamp(t, lo, hi); q.db = std::clamp(db, minDb, maxDb); q.pan = std::clamp(pan, -1.0f, 1.0f);
    ++changes;
    return true;
  }
  bool removePoint(int ch, int index) {
    if (ch < 0 || ch >= size() || writing(ch)) return false;
    auto& p = lanes[(std::size_t)ch].points;
    if (index < 0 || index >= (int)p.size()) return false;
    p.erase(p.begin() + index);
    ++changes;
    return true;
  }
  // Removes the points in [from, to].
  int clearRange(int ch, double from, double to) {
    if (ch < 0 || ch >= size() || writing(ch) || !(to >= from)) return 0;
    auto& p = lanes[(std::size_t)ch].points;
    const auto before = p.size();
    if (lanes[(std::size_t)ch].tempoRelative) { from = toLane(lanes[(std::size_t)ch], from); to = to >= maxSeconds ? maxSeconds : toLane(lanes[(std::size_t)ch], to); }
    erase(p, from, to);
    const int removed = (int)(before - p.size());
    if (removed) ++changes;
    return removed;
  }
  // Index of the point nearest to t within `tolerance` seconds, or -1.
  int pointNear(int ch, double t, double tolerance) const {
    auto* l = lane(ch);
    if (!l) return -1;
    int best = -1; double distance = tolerance;
    for (std::size_t i = 0; i < l->points.size(); ++i) { const double d = std::abs(secondsOf(*l, l->points[i].t) - t); if (d <= distance) { distance = d; best = (int)i; } }
    return best;
  }

  void setName(int ch, std::string name) { if (ch >= 0 && ch < size()) lanes[(std::size_t)ch].name = std::move(name); }
  // Points are in lane units (bars when tempoRelative), as stored in the project.
  void setLane(int ch, std::string name, std::vector<Point> points, bool pan = false, bool tempoRelativeLane = false) {
    if (ch < 0 || ch >= size()) return;
    for (auto& q : points) pan = pan || q.pan != 0.0f;
    lanes[(std::size_t)ch] = {std::move(name), std::move(points), pan, tempoRelativeLane};
    writers[(std::size_t)ch] = {};
    ++changes;
  }

 private:
  struct Writer { bool active = false; double start = 0, last = 0, lastSeconds = 0; };   // start/last in lane units
  static void erase(std::vector<Point>& p, double from, double to) {
    p.erase(std::remove_if(p.begin(), p.end(), [&](const Point& q) { return q.t >= from && q.t <= to; }), p.end());
  }
  static void insert(std::vector<Point>& p, Point q) {
    auto it = std::lower_bound(p.begin(), p.end(), q.t, [](const Point& a, double v) { return a.t < v; });
    p.insert(it, q);
  }
  std::vector<Lane> lanes;
  std::vector<Writer> writers;
  launch::TempoMap tempo;
  unsigned changes = 0;
};

// Gains (linear) of all broadcast channels, one snapshot per second while
// automatic riding runs, for "Undo rides".
class RideJournal {
 public:
  static constexpr double keepSeconds = 180.0;

  // Call when Autonomous/Hybrid starts: remembers the faders as they were.
  void markStart(double now, const std::vector<float>& gains) { startGains = gains; startTime = now; snaps.clear(); snaps.push_back({now, gains}); }
  void stop() { startTime = -1; }
  bool active() const { return startTime >= 0; }

  void record(double now, const std::vector<float>& gains) {
    if (!active()) return;
    if (!snaps.empty() && now - snaps.back().time < 1.0) return;
    snaps.push_back({now, gains});
    while (snaps.size() > 1 && now - snaps.front().time > keepSeconds) snaps.pop_front();
  }

  // Gains as they were `secondsAgo` before `now`; secondsAgo < 0 means before
  // riding started. Nothing if the journal does not reach back that far.
  const std::vector<float>* at(double now, double secondsAgo) const {
    if (secondsAgo < 0) return startGains.empty() ? nullptr : &startGains;
    const double when = now - secondsAgo;
    const std::vector<float>* best = nullptr;
    for (auto& s : snaps) { if (s.time <= when + 1e-9) best = &s.gains; else break; }
    return best;
  }
  bool reaches(double now, double secondsAgo) const { return at(now, secondsAgo) != nullptr; }

 private:
  struct Snap { double time; std::vector<float> gains; };
  std::deque<Snap> snaps;
  std::vector<float> startGains;
  double startTime = -1;
};

}  // namespace pulse::bcauto
