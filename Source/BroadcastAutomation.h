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
  bool operator==(const Point& o) const { return t == o.t && db == o.db && mute == o.mute; }
};

constexpr int maxLanes = 256;
constexpr std::size_t maxPoints = 20000;   // per lane; about 11 minutes of unthinned writing
constexpr float minDb = -60.0f, maxDb = 3.52f;
constexpr double maxSeconds = 24.0 * 3600.0;

struct Lane {
  std::string name;              // channel name when recorded, for reconciling
  std::vector<Point> points;     // sorted by t, no duplicates
};

class Lanes {
 public:
  int size() const { return (int)lanes.size(); }
  void resize(int n) { n = std::clamp(n, 0, maxLanes); lanes.resize((std::size_t)n); writers.resize((std::size_t)n); }
  const Lane* lane(int ch) const { return ch >= 0 && ch < size() ? &lanes[(std::size_t)ch] : nullptr; }
  bool has(int ch) const { auto* l = lane(ch); return l && !l->points.empty(); }
  int pointCount() const { std::size_t n = 0; for (auto& l : lanes) n += l.points.size(); return (int)n; }
  unsigned revision() const { return changes; }

  // Value at time t: holds the first/last value outside the recorded range.
  bool valueAt(int ch, double t, float& db, bool& mute) const {
    auto* l = lane(ch);
    if (!l || l->points.empty()) return false;
    const auto& p = l->points;
    auto it = std::upper_bound(p.begin(), p.end(), t, [](double v, const Point& q) { return v < q.t; });
    if (it == p.begin()) { db = p.front().db; mute = p.front().mute; return true; }
    const auto& a = *(it - 1);
    mute = a.mute;
    if (it == p.end()) { db = a.db; return true; }
    const auto& b = *it;
    const double span = b.t - a.t;
    db = span > 0 ? (float)(a.db + (b.db - a.db) * ((t - a.t) / span)) : a.db;
    return true;
  }

  // Records one sample of a writing pass. Points the pass moves over are
  // replaced; a jump of more than half a second (or backwards) starts a new pass.
  bool write(int ch, double t, float db, bool mute, const std::string& name = {}) {
    if (ch < 0 || ch >= size() || !std::isfinite(t) || t < 0 || t > maxSeconds || !std::isfinite(db)) return false;
    db = std::clamp(db, minDb, maxDb);
    auto& l = lanes[(std::size_t)ch];
    auto& w = writers[(std::size_t)ch];
    if (w.active && (t < w.last - 1e-6 || t - w.last > 0.5)) endPass(ch);
    auto& p = l.points;
    if (!w.active) {
      w = {true, t, t};
      if (!name.empty()) l.name = name;
      erase(p, t - 1e-6, t + 1e-6);
    } else {
      erase(p, w.last + 1e-9, t + 1e-6);
    }
    if (p.size() >= maxPoints) return false;
    insert(p, {t, db, mute});
    w.last = t;
    ++changes;
    return true;
  }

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
        const float line = span > 0 ? (float)(a.db + (b.db - a.db) * ((p[i].t - a.t) / span)) : a.db;
        if (a.mute == p[i].mute && b.mute == p[i].mute && std::abs(line - p[i].db) < 0.05f) continue;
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
        if (!used[j] && !lanes[j].points.empty() && lanes[j].name == names[i]) { next[i].points = std::move(lanes[j].points); used[j] = true; break; }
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
      std::snprintf(buf, sizeof buf, "%s%.6f:%.2f:%d", s.empty() ? "" : " ", q.t, q.db, q.mute ? 1 : 0);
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
      double t; float db; int m; char tail;
      if (std::sscanf(token.c_str(), "%lf:%f:%d%c", &t, &db, &m, &tail) != 3) return false;
      if (!std::isfinite(t) || t < 0 || t > maxSeconds || !std::isfinite(db) || db < minDb - 0.01f || db > maxDb + 0.01f || (m != 0 && m != 1)) return false;
      if (!out.empty() && t <= out.back().t) return false;
      out.push_back({t, std::clamp(db, minDb, maxDb), m == 1});
    }
    return true;
  }
  void setLane(int ch, std::string name, std::vector<Point> points) {
    if (ch < 0 || ch >= size()) return;
    lanes[(std::size_t)ch] = {std::move(name), std::move(points)};
    writers[(std::size_t)ch] = {};
    ++changes;
  }

 private:
  struct Writer { bool active = false; double start = 0, last = 0; };
  static void erase(std::vector<Point>& p, double from, double to) {
    p.erase(std::remove_if(p.begin(), p.end(), [&](const Point& q) { return q.t >= from && q.t <= to; }), p.end());
  }
  static void insert(std::vector<Point>& p, Point q) {
    auto it = std::lower_bound(p.begin(), p.end(), q.t, [](const Point& a, double v) { return a.t < v; });
    p.insert(it, q);
  }
  std::vector<Lane> lanes;
  std::vector<Writer> writers;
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
