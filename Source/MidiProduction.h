#pragma once
// Phase 8 (MIDI-P8-01) MIDI production operations on note lists (message thread, never the audio callback):
// piano-roll editing, quantization (non-destructive at playback or applied), chord and scale tools, humanize,
// controller lanes, MPE channel allocation, the drum / step sequencer, the playback pipeline of a track and
// MIDI recording (overdub, replace, cycle takes).
// All operations are deterministic (humanize, probability and variations use explicit seeds), so a project
// always plays back the same notes and tests can compare exact results.
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <tuple>
#include "MidiEffects.h"

namespace pulse::midi {

inline constexpr Frame minNoteLength = 24;   // 0.5 ms

inline void sortNotes(std::vector<MidiNote>& v) { std::stable_sort(v.begin(), v.end(), [](const MidiNote& a, const MidiNote& b) { return a.start < b.start || (a.start == b.start && a.pitch < b.pitch); }); }
inline void sortControls(std::vector<MidiControl>& v) { std::stable_sort(v.begin(), v.end(), [](const MidiControl& a, const MidiControl& b) { return a.frame < b.frame; }); }
inline MidiNote clampNote(MidiNote n) {
  n.start = std::clamp<Frame>(n.start, 0, timelineLimitFrames - 1);
  n.length = std::clamp<Frame>(n.length, 1, timelineLimitFrames - n.start);
  n.pitch = std::clamp(n.pitch, 0, 127);
  n.velocity = std::isfinite(n.velocity) ? std::clamp(n.velocity, 1.f / 127.f, 1.f) : .8f;
  n.channel = std::clamp(n.channel, 0, 16);
  return n;
}
inline bool validNote(const MidiNote& n) { return n.start >= 0 && n.start < timelineLimitFrames && n.length > 0 && n.length <= timelineLimitFrames - n.start && n.pitch >= 0 && n.pitch <= 127 && std::isfinite(n.velocity) && n.velocity >= 0 && n.velocity <= 1 && n.channel >= 0 && n.channel <= 16; }

// ---------------------------------------------------------------- piano-roll editing
// A selection is a sorted list of note indices into the track's notes.
using Selection = std::vector<int>;
inline Selection selectAll(const std::vector<MidiNote>& v) { Selection s(v.size()); std::iota(s.begin(), s.end(), 0); return s; }
inline Selection selectRange(const std::vector<MidiNote>& v, Frame from, Frame to, int lowPitch, int highPitch) {
  Selection s;
  for (int i = 0; i < (int)v.size(); ++i) { const auto& n = v[(std::size_t)i]; if (n.start < to && n.start + n.length > from && n.pitch >= lowPitch && n.pitch <= highPitch) s.push_back(i); }
  return s;
}
inline int noteAt(const std::vector<MidiNote>& v, Frame at, int pitch) {
  for (int i = (int)v.size() - 1; i >= 0; --i) { const auto& n = v[(std::size_t)i]; if (n.pitch == pitch && at >= n.start && at < n.start + n.length) return i; }
  return -1;
}
// Adds a note and returns its index after sorting.
inline int addNote(std::vector<MidiNote>& v, MidiNote n) {
  n = clampNote(n); v.push_back(n); sortNotes(v);
  for (int i = 0; i < (int)v.size(); ++i) if (sameNote(v[(std::size_t)i], n)) return i;
  return -1;
}
// Re-sorts after an edit and maps the selection to the new positions.
inline Selection resort(std::vector<MidiNote>& v, const Selection& sel) {
  std::vector<std::pair<MidiNote, bool>> tagged; tagged.reserve(v.size());
  std::vector<bool> chosen(v.size(), false); for (int i : sel) if (i >= 0 && i < (int)v.size()) chosen[(std::size_t)i] = true;
  for (std::size_t i = 0; i < v.size(); ++i) tagged.push_back({v[i], chosen[i]});
  std::stable_sort(tagged.begin(), tagged.end(), [](const auto& a, const auto& b) { return a.first.start < b.first.start || (a.first.start == b.first.start && a.first.pitch < b.first.pitch); });
  Selection out;
  for (std::size_t i = 0; i < tagged.size(); ++i) { v[i] = tagged[i].first; if (tagged[i].second) out.push_back((int)i); }
  return out;
}
// Moves the selected notes by `frames` and `semitones`; the whole group stays inside the timeline and 0-127.
inline Selection moveNotes(std::vector<MidiNote>& v, const Selection& sel, Frame frames, int semitones) {
  if (sel.empty()) return sel;
  Frame earliest = timelineLimitFrames, latestEnd = 0; int low = 127, high = 0;
  for (int i : sel) { const auto& n = v[(std::size_t)i]; earliest = std::min(earliest, n.start); latestEnd = std::max(latestEnd, n.start + n.length); low = std::min(low, n.pitch); high = std::max(high, n.pitch); }
  frames = std::clamp<Frame>(frames, -earliest, timelineLimitFrames - latestEnd);
  semitones = std::clamp(semitones, -low, 127 - high);
  for (int i : sel) { auto& n = v[(std::size_t)i]; n.start += frames; n.pitch += semitones; }
  return resort(v, sel);
}
// Changes the length of the selected notes (end edge) by `frames`, never below `minLength`.
inline void resizeNotes(std::vector<MidiNote>& v, const Selection& sel, Frame frames, Frame minLength = minNoteLength) {
  for (int i : sel) { auto& n = v[(std::size_t)i]; n.length = std::clamp<Frame>(n.length + frames, std::max<Frame>(1, minLength), timelineLimitFrames - n.start); }
}
// Moves the start edge of the selected notes (the end stays where it is).
inline Selection resizeStarts(std::vector<MidiNote>& v, const Selection& sel, Frame frames, Frame minLength = minNoteLength) {
  for (int i : sel) { auto& n = v[(std::size_t)i]; const Frame end = n.start + n.length; n.start = std::clamp<Frame>(n.start + frames, 0, end - std::max<Frame>(1, minLength)); n.length = end - n.start; }
  return resort(v, sel);
}
// Copies the selected notes `offset` frames later; returns the selection of the copies.
inline Selection duplicateNotes(std::vector<MidiNote>& v, const Selection& sel, Frame offset) {
  if (sel.empty()) return sel;
  std::vector<MidiNote> copies;
  for (int i : sel) { auto n = v[(std::size_t)i]; n.start += offset; if (n.start >= 0 && n.start < timelineLimitFrames) copies.push_back(clampNote(n)); }
  const std::size_t first = v.size();
  v.insert(v.end(), copies.begin(), copies.end());
  Selection s; for (std::size_t i = first; i < v.size(); ++i) s.push_back((int)i);
  return resort(v, s);
}
// Length of the selection (first start to last end): the natural offset for "duplicate".
inline Frame selectionSpan(const std::vector<MidiNote>& v, const Selection& sel) {
  if (sel.empty()) return 0; Frame a = timelineLimitFrames, b = 0;
  for (int i : sel) { a = std::min(a, v[(std::size_t)i].start); b = std::max(b, v[(std::size_t)i].start + v[(std::size_t)i].length); }
  return b - a;
}
inline void deleteNotes(std::vector<MidiNote>& v, const Selection& sel) {
  std::vector<bool> gone(v.size(), false); for (int i : sel) if (i >= 0 && i < (int)v.size()) gone[(std::size_t)i] = true;
  std::size_t w = 0; for (std::size_t i = 0; i < v.size(); ++i) if (!gone[i]) v[w++] = v[i];
  v.resize(w);
}
inline void setVelocity(std::vector<MidiNote>& v, const Selection& sel, float velocity) { for (int i : sel) v[(std::size_t)i].velocity = std::clamp(velocity, 1.f / 127.f, 1.f); }
inline void scaleVelocity(std::vector<MidiNote>& v, const Selection& sel, float factor, float offset = 0.f) { for (int i : sel) { auto& n = v[(std::size_t)i]; n.velocity = std::clamp(n.velocity * factor + offset, 1.f / 127.f, 1.f); } }
// Velocity ramp across the selection in time order (crescendo / decrescendo).
inline void rampVelocity(std::vector<MidiNote>& v, const Selection& sel, float from, float to) {
  if (sel.empty()) return; Frame a = timelineLimitFrames, b = 0;
  for (int i : sel) { a = std::min(a, v[(std::size_t)i].start); b = std::max(b, v[(std::size_t)i].start); }
  for (int i : sel) { auto& n = v[(std::size_t)i]; const float t = b > a ? (float)(n.start - a) / (float)(b - a) : 0.f; n.velocity = std::clamp(from + (to - from) * t, 1.f / 127.f, 1.f); }
}
// Each selected note lasts until the next selected note starts (legato).
inline void legato(std::vector<MidiNote>& v, const Selection& sel) {
  std::vector<Frame> starts; for (int i : sel) starts.push_back(v[(std::size_t)i].start); std::sort(starts.begin(), starts.end()); starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
  for (int i : sel) { auto& n = v[(std::size_t)i]; auto it = std::upper_bound(starts.begin(), starts.end(), n.start); if (it != starts.end()) n.length = *it - n.start; }
}

// Undo / redo of the piano roll's working copy (the arrangement-level history records applied edits).
class NoteHistory {
 public:
  struct State { std::vector<MidiNote> notes; std::vector<MidiControl> controls; juce::String label; };
  static constexpr std::size_t limit = 200;
  void push(const juce::String& label, const std::vector<MidiNote>& notes, const std::vector<MidiControl>& controls) {
    undo.push_back({notes, controls, label}); redo.clear(); if (undo.size() > limit) undo.erase(undo.begin());
  }
  bool canUndo() const { return !undo.empty(); }
  bool canRedo() const { return !redo.empty(); }
  juce::String undoLabel() const { return undo.empty() ? juce::String() : undo.back().label; }
  bool step(bool back, std::vector<MidiNote>& notes, std::vector<MidiControl>& controls) {
    auto& from = back ? undo : redo; auto& to = back ? redo : undo;
    if (from.empty()) return false;
    to.push_back({notes, controls, from.back().label});
    notes = std::move(from.back().notes); controls = std::move(from.back().controls); from.pop_back();
    return true;
  }
  void clear() { undo.clear(); redo.clear(); }
  void dropLast() { if (!undo.empty()) undo.pop_back(); }
  std::size_t size() const { return undo.size(); }
 private:
  std::vector<State> undo, redo;
};

// ---------------------------------------------------------------- quantization
// Note starts (and optionally ends) moved towards the grid by `strength`; notes outside the capture window
// stay. Tempo and meter changes are followed: the grid is in beats.
inline std::vector<MidiNote> quantizeNotes(std::vector<MidiNote> v, const Quantize& q, const launch::TempoMap& m) {
  if (!q.valid()) return v;
  const double st = stepBeats(q.division, q.triplet);
  for (auto& n : v) {
    const double b0 = beatAtFrame(m, n.start), b1 = beatAtFrame(m, n.start + n.length);
    double nb0 = b0, nb1 = b1;
    if (q.starts) {
      const auto k = nearestLine(q, b0); const double line = gridLine(q, k);
      if (std::abs(line - b0) <= q.window * st * .5 + 1e-9) {
        nb0 = b0 + q.strength * (line - b0);
        if (q.groove > 0) n.velocity = std::clamp(n.velocity * (1.f + q.strength * (grooveVelocity(q.groove, k) - 1.f)), 1.f / 127.f, 1.f);
      }
    }
    if (q.ends) {
      const auto k = nearestLine(q, b1); const double line = gridLine(q, k);
      if (std::abs(line - b1) <= q.window * st * .5 + 1e-9) nb1 = b1 + q.strength * (line - b1);
    } else nb1 = nb0 + (b1 - b0);   // duration kept in beats
    if (nb1 <= nb0 + 1e-6) nb1 = nb0 + st * std::max(.25f, q.strength);   // collapsed by quantizing: one step
    const Frame s = std::max<Frame>(0, frameAtBeat(m, nb0)), e = frameAtBeat(m, nb1);
    n.start = s; n.length = std::max<Frame>(1, e - s);
    n = clampNote(n);
  }
  sortNotes(v);
  return v;
}

// ---------------------------------------------------------------- scale and chord tools
inline void transpose(std::vector<MidiNote>& v, const Selection& sel, int semitones, const Scale* constrain = nullptr) {
  for (int i : sel) { auto& n = v[(std::size_t)i]; int p = n.pitch + semitones; if (constrain && constrain->type != scaleChromatic) p = snapToScale(p, *constrain); n.pitch = std::clamp(p, 0, 127); }
}
// Diatonic transposition: each note moves `steps` degrees of the scale.
inline void transposeInScale(std::vector<MidiNote>& v, const Selection& sel, int steps, const Scale& s) { for (int i : sel) v[(std::size_t)i].pitch = scaleStep(v[(std::size_t)i].pitch, steps, s); }
inline void octaveShift(std::vector<MidiNote>& v, const Selection& sel, int octaves) {
  int low = 127, high = 0; for (int i : sel) { low = std::min(low, v[(std::size_t)i].pitch); high = std::max(high, v[(std::size_t)i].pitch); }
  while (octaves > 0 && high + 12 * octaves > 127) --octaves;
  while (octaves < 0 && low + 12 * octaves < 0) ++octaves;
  for (int i : sel) v[(std::size_t)i].pitch += 12 * octaves;
}
inline void snapSelectionToScale(std::vector<MidiNote>& v, const Selection& sel, const Scale& s) { for (int i : sel) v[(std::size_t)i].pitch = snapToScale(v[(std::size_t)i].pitch, s); }
// Notes sounding together (same start) form a chord; each chord of the selection is inverted (k > 0 up, k < 0 down).
inline void invertChords(std::vector<MidiNote>& v, const Selection& sel, int k) {
  std::map<Frame, std::vector<int>> groups; for (int i : sel) groups[v[(std::size_t)i].start].push_back(i);
  for (auto& [at, idx] : groups) {
    (void)at;
    for (int n = 0; n < std::abs(k); ++n) {
      auto cmp = [&](int a, int b) { return v[(std::size_t)a].pitch < v[(std::size_t)b].pitch; };
      if (k > 0) { auto it = std::min_element(idx.begin(), idx.end(), cmp); if (v[(std::size_t)*it].pitch + 12 <= 127) v[(std::size_t)*it].pitch += 12; }
      else { auto it = std::max_element(idx.begin(), idx.end(), cmp); if (v[(std::size_t)*it].pitch - 12 >= 0) v[(std::size_t)*it].pitch -= 12; }
    }
  }
}
// A chord at `start`; in-scale chords use the track scale (diatonic), otherwise the quality's intervals.
inline Selection addChord(std::vector<MidiNote>& v, int root, int quality, int inversion, Frame start, Frame length, float velocity, const Scale* diatonic = nullptr) {
  std::vector<int> pitches;
  if (diatonic && diatonic->type != scaleChromatic) pitches = invert(diatonicChord(root, *diatonic, (int)chordIntervals(quality).size()), inversion);
  else pitches = chordPitches(root, quality, inversion);
  const auto first = v.size();
  for (int p : pitches) v.push_back(clampNote({start, length, p, velocity, 0}));
  Selection s; for (auto i = first; i < v.size(); ++i) s.push_back((int)i);
  return resort(v, s);
}
inline bool validChord(const ChordEvent& c) { return c.start >= 0 && c.start < timelineLimitFrames && c.length > 0 && c.length <= timelineLimitFrames - c.start && c.root >= 0 && c.root <= 127 && c.quality >= 0 && c.quality < chordQualityCount && c.inversion >= 0 && c.inversion <= 4 && std::isfinite(c.velocity) && c.velocity > 0 && c.velocity <= 1; }
// The chord progression as notes (to add to the track, or to audition).
inline std::vector<MidiNote> renderChords(const std::vector<ChordEvent>& chords) {
  std::vector<MidiNote> out;
  for (auto& c : chords) { if (!validChord(c)) continue; for (int p : chordPitches(c.root, c.quality, c.inversion)) out.push_back({c.start, c.length, p, c.velocity, 0}); }
  sortNotes(out);
  return out;
}
// Progression from text such as "C Am F G" with one chord per `beatsEach` beats from `startBeat`.
inline std::vector<ChordEvent> progressionFromText(const juce::String& text, double startBeat, double beatsEach, const launch::TempoMap& m, juce::String& error) {
  std::vector<ChordEvent> out; double beat = startBeat;
  for (auto& token : juce::StringArray::fromTokens(text, " ,|", "")) {
    if (token.trim().isEmpty()) continue;
    int root = 60, quality = 0;
    if (!parseChord(token, root, quality)) { error = "Unknown chord: " + token; return {}; }
    ChordEvent c; c.root = root; c.quality = quality; c.start = frameAtBeat(m, beat); c.length = frameAtBeat(m, beat + beatsEach) - c.start;
    out.push_back(c); beat += beatsEach;
    if ((int)out.size() > maxChords) { error = "Too many chords."; return {}; }
  }
  return out;
}
// Chooses inversions so each chord moves as little as possible from the previous one (voice leading).
inline void voiceLead(std::vector<ChordEvent>& chords) {
  std::vector<int> prev;
  for (auto& c : chords) {
    if (prev.empty()) { prev = chordPitches(c.root, c.quality, c.inversion); continue; }
    int best = c.inversion; long long bestCost = 1LL << 40; int bestRoot = c.root;
    for (int shift : {-12, 0, 12}) for (int inv = 0; inv < (int)chordIntervals(c.quality).size(); ++inv) {
      const auto p = chordPitches(c.root + shift, c.quality, inv);
      if (p.empty() || p.front() < 24 || p.back() > 108) continue;
      long long cost = 0; for (int x : p) { int d = 1000; for (int y : prev) d = std::min(d, std::abs(x - y)); cost += d; }
      if (cost < bestCost) { bestCost = cost; best = inv; bestRoot = c.root + shift; }
    }
    c.inversion = best; c.root = bestRoot; prev = chordPitches(c.root, c.quality, c.inversion);
  }
}

// ---------------------------------------------------------------- humanize
// Random timing (+/- `timingFrames`) and velocity (+/- `velocityAmount`, 0-1) with a fixed seed.
inline void humanize(std::vector<MidiNote>& v, const Selection& sel, Frame timingFrames, float velocityAmount, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> u(-1.0, 1.0);
  for (int i : sel) {
    auto& n = v[(std::size_t)i];
    const Frame dt = (Frame)std::llround(u(rng) * (double)timingFrames);
    const double dv = u(rng) * velocityAmount;
    n.start = std::clamp<Frame>(n.start + dt, 0, timelineLimitFrames - n.length);
    n.velocity = std::clamp(n.velocity + (float)dv, 1.f / 127.f, 1.f);
  }
  sortNotes(v);
}

// ---------------------------------------------------------------- controllers (sustain, modulation, expression, pitch bend, pressure)
struct ControlLane { int type = 0, number = 1, channel = 0; };
inline const char* controlLaneName(const ControlLane& l) {
  if (l.type == 1) return "Pitch bend";
  if (l.type == 2) return "Channel pressure";
  switch (l.number) { case 1: return "Modulation (CC 1)"; case 2: return "Breath (CC 2)"; case 7: return "Volume (CC 7)"; case 10: return "Pan (CC 10)"; case 11: return "Expression (CC 11)"; case 64: return "Sustain pedal (CC 64)"; case 74: return "Brightness (CC 74)"; default: return "Controller"; }
}
inline int laneMax(const ControlLane& l) { return l.type == 1 ? 16383 : 127; }
inline bool onLane(const MidiControl& c, const ControlLane& l) { return c.type == l.type && (l.type != 0 || c.number == l.number) && c.channel == l.channel; }
// Value of the lane at `frame` (the last event at or before it; default when none).
inline int controlValueAt(const std::vector<MidiControl>& v, const ControlLane& l, Frame frame) {
  int value = l.type == 1 ? 8192 : (l.type == 0 && (l.number == 7 || l.number == 11) ? 127 : 0);
  for (auto& c : v) { if (c.frame > frame) break; if (onLane(c, l)) value = c.value; }
  return value;
}
inline void eraseControls(std::vector<MidiControl>& v, const ControlLane& l, Frame from, Frame to) {
  v.erase(std::remove_if(v.begin(), v.end(), [&](const MidiControl& c) { return onLane(c, l) && c.frame >= from && c.frame < to; }), v.end());
}
// Draws a straight ramp from v0 at `from` to v1 at `to` (one event per `step` frames, repeated values skipped),
// replacing what the lane had in that range. A single point when from == to.
inline void drawControlRamp(std::vector<MidiControl>& v, const ControlLane& l, Frame from, Frame to, int v0, int v1, Frame step = 480) {
  if (to < from) { std::swap(from, to); std::swap(v0, v1); }
  from = std::clamp<Frame>(from, 0, timelineLimitFrames - 1); to = std::clamp<Frame>(to, 0, timelineLimitFrames - 1);
  const int top = laneMax(l); v0 = std::clamp(v0, 0, top); v1 = std::clamp(v1, 0, top);
  eraseControls(v, l, from, to + 1);
  int last = -1;
  for (Frame f = from;; f = std::min(to, f + std::max<Frame>(1, step))) {
    const double t = to > from ? (double)(f - from) / (double)(to - from) : 1.0;
    const int value = (int)std::lround(v0 + (v1 - v0) * t);
    if (value != last) { v.push_back({f, l.type, l.type == 0 ? l.number : 0, value, l.channel}); last = value; }
    if (f >= to) break;
  }
  sortControls(v);
}
// Sustain pedal down from `from` to `to` (CC 64 127 then 0).
inline void addSustain(std::vector<MidiControl>& v, Frame from, Frame to, int channel = 0) {
  ControlLane l{0, 64, channel}; eraseControls(v, l, from, to + 1);
  v.push_back({from, 0, 64, 127, channel}); v.push_back({to, 0, 64, 0, channel}); sortControls(v);
}
// Converts an automation curve (0..1) into controller events on a lane (MIDI controller automation).
inline void automationToControls(std::vector<MidiControl>& v, const ControlLane& l, const std::vector<AutomationPoint>& points, Frame step = 480) {
  if (points.empty()) return;
  const int top = laneMax(l);
  eraseControls(v, l, points.front().frame, points.back().frame + 1);
  int last = -1;
  for (Frame f = points.front().frame; f <= points.back().frame; f += std::max<Frame>(1, step)) {
    const int value = std::clamp((int)std::lround(automationAt(points, f, 0.f) * top), 0, top);
    if (value != last) { v.push_back({f, l.type, l.type == 0 ? l.number : 0, value, l.channel}); last = value; }
  }
  const int end = std::clamp((int)std::lround(points.back().value * top), 0, top);
  if (end != last) v.push_back({points.back().frame, l.type, l.type == 0 ? l.number : 0, end, l.channel});
  sortControls(v);
}
// Removes controller events that repeat the previous value of their lane (thinning after recording).
inline void thinControls(std::vector<MidiControl>& v) {
  std::map<std::tuple<int, int, int>, int> last; std::vector<MidiControl> out;
  for (auto& c : v) { auto key = std::make_tuple(c.type, c.number, c.channel); auto it = last.find(key); if (it != last.end() && it->second == c.value) continue; last[key] = c.value; out.push_back(c); }
  v = std::move(out);
}

// ---------------------------------------------------------------- MPE
// Gives every note without a channel its own member channel (2-16), so per-note pitch bend and pressure can follow
// it. Channels are reused least-recently-released first; with more than 15 overlapping notes the oldest channel
// is shared.
inline void allocateMpe(std::vector<MidiNote>& v) {
  sortNotes(v);
  std::array<Frame, 17> freeAt{}; freeAt.fill(0);
  std::array<Frame, 17> lastUsed{}; lastUsed.fill(-1);
  for (auto& n : v) {
    if (n.channel != 0) continue;
    int best = -1;
    for (int c = 2; c <= 16; ++c) if (freeAt[(std::size_t)c] <= n.start && (best < 0 || lastUsed[(std::size_t)c] < lastUsed[(std::size_t)best])) best = c;
    if (best < 0) { best = 2; for (int c = 3; c <= 16; ++c) if (freeAt[(std::size_t)c] < freeAt[(std::size_t)best]) best = c; }
    n.channel = best; freeAt[(std::size_t)best] = std::max(freeAt[(std::size_t)best], n.start + n.length); lastUsed[(std::size_t)best] = n.start;
  }
}
// MPE configuration (lower zone, 15 member channels) and pitch bend range RPN messages, as raw 3-byte events.
inline std::vector<std::array<std::uint8_t, 3>> mpeConfiguration(int bendRange) {
  std::vector<std::array<std::uint8_t, 3>> m;
  auto rpn = [&](int ch, int msb, int lsb, int value) { const auto s = (std::uint8_t)(0xB0 | (ch - 1)); m.push_back({s, 101, (std::uint8_t)msb}); m.push_back({s, 100, (std::uint8_t)lsb}); m.push_back({s, 6, (std::uint8_t)value}); m.push_back({s, 38, 0}); m.push_back({s, 101, 127}); m.push_back({s, 100, 127}); };
  rpn(1, 0, 6, 15);   // MPE Configuration Message: lower zone with 15 member channels
  for (int ch = 2; ch <= 16; ++ch) rpn(ch, 0, 0, std::clamp(bendRange, 1, 96));   // member pitch bend range
  rpn(1, 0, 0, 2);    // master channel bend range
  return m;
}

// ---------------------------------------------------------------- drum and step sequencer
inline Pattern makeDrumPattern(const juce::String& name = "Pattern 1", int steps = 16) {
  Pattern p; p.name = name; p.steps = std::clamp(steps, 1, maxSteps);
  static const std::pair<const char*, int> kit[] = {{"Kick", 36}, {"Snare", 38}, {"Clap", 39}, {"Closed hat", 42}, {"Open hat", 46}, {"Low tom", 45}, {"High tom", 50}, {"Crash", 49}};
  for (auto& [n, pitch] : kit) { DrumLane l; l.name = n; l.pitch = pitch; l.steps.assign((std::size_t)p.steps, Step()); p.lanes.push_back(std::move(l)); }
  return p;
}
inline bool validPattern(const Pattern& p) {
  if (p.steps < 1 || p.steps > maxSteps || p.division < 1 || p.division > 16 || !std::isfinite(p.gate) || p.gate <= 0 || p.gate > 1 || p.accentBoost < 0 || p.accentBoost > 127 || p.lanes.size() > (std::size_t)maxLanes) return false;
  for (auto& l : p.lanes) { if (l.pitch < 0 || l.pitch > 127 || (int)l.steps.size() != p.steps) return false; for (auto& s : l.steps) if (s.velocity < 1 || s.velocity > 127 || s.probability > 100) return false; }
  return true;
}
inline void resizePattern(Pattern& p, int steps) { p.steps = std::clamp(steps, 1, maxSteps); for (auto& l : p.lanes) l.steps.resize((std::size_t)p.steps); }
inline void setStep(Pattern& p, int lane, int step, bool on, int velocity = 100, bool accent = false, int probability = 100) {
  if (lane < 0 || lane >= (int)p.lanes.size() || step < 0 || step >= p.steps) return;
  auto& s = p.lanes[(std::size_t)lane].steps[(std::size_t)step];
  s.on = on; s.velocity = (std::uint8_t)std::clamp(velocity, 1, 127); s.accent = accent; s.probability = (std::uint8_t)std::clamp(probability, 0, 100);
}
// Deterministic hash for step probability: the same clip seed always plays the same steps.
inline std::uint32_t stepHash(std::uint32_t seed, int repeat, int lane, int step) {
  std::uint32_t h = seed * 0x9E3779B1u ^ (std::uint32_t)(repeat * 73856093) ^ (std::uint32_t)(lane * 19349663) ^ (std::uint32_t)(step * 83492791);
  h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
  return h;
}
// Notes of one pattern clip, starting at the beat of clip.start (tempo map followed).
inline std::vector<MidiNote> renderPattern(const Pattern& p, const PatternClip& c, const launch::TempoMap& m, int channel = 0) {
  std::vector<MidiNote> out;
  if (!validPattern(p) || c.repeats < 1) return out;
  const double b0 = beatAtFrame(m, c.start), st = 1.0 / p.division;
  for (int r = 0; r < c.repeats; ++r)
    for (int li = 0; li < (int)p.lanes.size(); ++li) {
      const auto& lane = p.lanes[(std::size_t)li];
      if (lane.mute) continue;
      for (int s = 0; s < p.steps; ++s) {
        const auto& step = lane.steps[(std::size_t)s];
        if (!step.on) continue;
        if (step.probability < 100 && (int)(stepHash(c.seed, r, li, s) % 100u) >= step.probability) continue;
        const double beat = b0 + r * p.beats() + s * st;
        const Frame start = frameAtBeat(m, beat), end = frameAtBeat(m, beat + st * p.gate);
        if (start >= timelineLimitFrames) continue;
        const int vel = std::clamp((int)step.velocity + (step.accent ? p.accentBoost : 0), 1, 127);
        out.push_back(clampNote({start, std::max<Frame>(1, end - start), lane.pitch, vel / 127.f, channel}));
      }
    }
  sortNotes(out);
  return out;
}
inline Frame patternClipLength(const Pattern& p, const PatternClip& c, const launch::TempoMap& m) {
  const double b0 = beatAtFrame(m, c.start); return frameAtBeat(m, b0 + p.beats() * std::max(1, c.repeats)) - c.start;
}
// A variation: some hits move to neighbouring steps, ghost notes appear, velocities change. `amount` 0-1.
// The first step of each beat keeps its hits, so the pattern stays recognisable.
inline Pattern variation(const Pattern& p, std::uint32_t seed, float amount) {
  Pattern v = p; v.name = p.name + " (var)";
  std::mt19937 rng(seed); std::uniform_real_distribution<float> u(0.f, 1.f);
  for (auto& lane : v.lanes)
    for (int s = 0; s < v.steps; ++s) {
      auto& step = lane.steps[(std::size_t)s];
      const bool downbeat = s % std::max(1, v.division) == 0;
      const float r = u(rng);
      if (step.on && !downbeat && r < amount * .35f) {   // move the hit one step later
        const int to = (s + 1) % v.steps; if (!lane.steps[(std::size_t)to].on) { lane.steps[(std::size_t)to] = step; step = Step(); continue; }
      }
      if (!step.on && !downbeat && r > 1.f - amount * .2f) { step.on = true; step.velocity = (std::uint8_t)std::clamp(30 + (int)(u(rng) * 30), 1, 127); step.probability = 70; continue; }   // ghost note
      if (step.on) step.velocity = (std::uint8_t)std::clamp((int)step.velocity + (int)std::lround((u(rng) * 2.f - 1.f) * 25.f * amount), 1, 127);
    }
  return v;
}

// ---------------------------------------------------------------- playback pipeline
struct Playback { std::vector<MidiNote> notes; std::vector<MidiControl> controls; };
// What a track plays: its notes (quantized non-destructively when enabled) plus its pattern clips, through its
// MIDI effect chain, on its output channel (or one channel per note with MPE). Controllers follow the channel.
inline Playback playback(const std::vector<MidiNote>& notes, const std::vector<MidiControl>& controls, const TrackData& d, const launch::TempoMap& m) {
  Playback out;
  if (!d.processesPlayback()) { out.notes = notes; out.controls = controls; return out; }
  out.notes = d.quantize.enabled ? quantizeNotes(notes, d.quantize, m) : notes;
  for (auto& c : d.patternClips) if (c.pattern >= 0 && c.pattern < (int)d.patterns.size()) { auto add = renderPattern(d.patterns[(std::size_t)c.pattern], c, m); out.notes.insert(out.notes.end(), add.begin(), add.end()); }
  sortNotes(out.notes);
  out.notes = fx::applyOffline(d.effects, d.scale, out.notes, m);
  out.controls = controls;
  if (d.routing.mpe) allocateMpe(out.notes);
  if (d.routing.channel > 0) {
    for (auto& n : out.notes) if (n.channel == 0) n.channel = d.routing.channel;
    for (auto& c : out.controls) if (c.channel == 0) c.channel = d.routing.channel;
  }
  for (auto& n : out.notes) n = clampNote(n);
  if ((int)out.notes.size() > maxNotes) out.notes.resize((std::size_t)maxNotes);
  return out;
}

// ---------------------------------------------------------------- recording
enum RecordMode { recordOverdub = 0, recordReplace, recordTakes };
inline const char* recordModeName(int m) { static const char* n[] = {"Overdub", "Replace", "Cycle takes"}; return m >= 0 && m <= 2 ? n[m] : "Overdub"; }
struct Pass { Frame start = 0, end = 0; std::vector<MidiNote> notes; std::vector<MidiControl> controls; };
// Adds recorded passes to a track.
//  Overdub: every pass is added; existing notes stay.
//  Replace: existing notes and controllers that start inside a pass's range are removed first (punch-in); with
//           several passes (cycle) the last pass wins.
//  Takes:   every pass becomes a MIDI take; the last take plays in the recorded range, existing notes outside it stay.
inline void applyRecording(std::vector<MidiNote>& notes, std::vector<MidiControl>& controls, TrackData& d, const std::vector<Pass>& passes, int mode) {
  if (passes.empty()) return;
  auto clearRange = [&](Frame a, Frame b) {
    notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const MidiNote& n) { return n.start >= a && n.start < b; }), notes.end());
    controls.erase(std::remove_if(controls.begin(), controls.end(), [&](const MidiControl& c) { return c.frame >= a && c.frame < b; }), controls.end());
  };
  if (mode == recordTakes) {
    for (std::size_t i = 0; i < passes.size(); ++i) {
      MidiTake t; t.name = "Take " + juce::String((int)d.takes.size() + 1); t.start = passes[i].start; t.end = passes[i].end; t.notes = passes[i].notes; t.controls = passes[i].controls;
      d.takes.push_back(std::move(t));
      if ((int)d.takes.size() > maxTakes) d.takes.erase(d.takes.begin());
    }
    d.activeTake = (int)d.takes.size() - 1;
    const auto& last = d.takes.back();
    clearRange(last.start, last.end);
    notes.insert(notes.end(), last.notes.begin(), last.notes.end());
    controls.insert(controls.end(), last.controls.begin(), last.controls.end());
  } else if (mode == recordReplace) {
    for (auto& p : passes) clearRange(p.start, p.end);
    const auto& last = passes.back();
    notes.insert(notes.end(), last.notes.begin(), last.notes.end());
    controls.insert(controls.end(), last.controls.begin(), last.controls.end());
  } else {
    for (auto& p : passes) { notes.insert(notes.end(), p.notes.begin(), p.notes.end()); controls.insert(controls.end(), p.controls.begin(), p.controls.end()); }
  }
  for (auto& n : notes) n = clampNote(n);
  sortNotes(notes); sortControls(controls);
}
// Plays take k: the notes in its range are replaced by the take's.
inline bool useTake(std::vector<MidiNote>& notes, std::vector<MidiControl>& controls, TrackData& d, int k) {
  if (k < 0 || k >= (int)d.takes.size()) return false;
  const auto& t = d.takes[(std::size_t)k];
  notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const MidiNote& n) { return n.start >= t.start && n.start < t.end; }), notes.end());
  controls.erase(std::remove_if(controls.begin(), controls.end(), [&](const MidiControl& c) { return c.frame >= t.start && c.frame < t.end; }), controls.end());
  notes.insert(notes.end(), t.notes.begin(), t.notes.end()); controls.insert(controls.end(), t.controls.begin(), t.controls.end());
  sortNotes(notes); sortControls(controls); d.activeTake = k;
  return true;
}

// ---------------------------------------------------------------- validation (project load, commit)
inline juce::String validate(const TrackData& d) {
  if (!d.quantize.valid()) return "Invalid quantize settings.";
  if (!d.scale.valid()) return "Invalid scale.";
  if ((int)d.effects.size() > maxEffects) return "Too many MIDI effects.";
  for (auto& e : d.effects) if (!fx::validEffect(e)) return "Invalid MIDI effect.";
  if (d.routing.channel < 0 || d.routing.channel > 16 || d.routing.bendRange < 1 || d.routing.bendRange > 96) return "Invalid MIDI routing.";
  if ((int)d.chords.size() > maxChords) return "Too many chords.";
  for (auto& c : d.chords) if (!validChord(c)) return "Invalid chord.";
  if ((int)d.patterns.size() > maxPatterns || (int)d.patternClips.size() > maxPatternClips) return "Too many patterns.";
  for (auto& p : d.patterns) if (!validPattern(p)) return "Invalid step pattern.";
  for (auto& c : d.patternClips) if (c.pattern < 0 || c.pattern >= (int)d.patterns.size() || c.start < 0 || c.start >= timelineLimitFrames || c.repeats < 1 || c.repeats > 1024) return "Invalid pattern clip.";
  if ((int)d.takes.size() > maxTakes || d.activeTake < -1 || d.activeTake >= (int)d.takes.size()) return "Invalid MIDI takes.";
  for (auto& t : d.takes) {
    if (t.start < 0 || t.end < t.start || t.end > timelineLimitFrames || (int)t.notes.size() > maxNotes) return "Invalid MIDI take.";
    for (auto& n : t.notes) if (!validNote(n)) return "Invalid MIDI take.";
    for (auto& c : t.controls) if (!validControl(c, timelineLimitFrames)) return "Invalid MIDI take.";
  }
  return {};
}

}  // namespace pulse::midi
