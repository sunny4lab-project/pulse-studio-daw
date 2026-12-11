#pragma once
// Phase 8 (MIDI-P8-01) musical timing and theory helpers: beats <-> seconds through the project tempo map
// (tempo and meter changes), quantize grids (straight, triplet, swing, groove templates), scales and chords.
// Standard library and the TempoMap only; safe to call from any thread (no allocation in the clock helpers).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "LaunchQuantize.h"
#include "MidiData.h"

namespace pulse::midi {

inline constexpr double clockRate = 48000.0;   // timeline frames per second
inline Frame framesAt(double seconds) { return (Frame)std::llround(seconds * clockRate); }
inline double secondsOf(Frame f) { return (double)f / clockRate; }

// Beats from the start of bar 1 at `seconds`, following every tempo and meter change.
inline double beatAt(const launch::TempoMap& m, double seconds) {
  seconds = std::max(0.0, seconds);
  double start = 0.0, beats = 0.0, bpm = m.bpm > 0 ? m.bpm : 120.0;
  int bar = 1, meter = std::max(1, m.beatsPerBar);
  for (int i = 0; i < m.count; ++i) {
    const double segmentBeats = (double)(m.changes[i].bar - bar) * meter;
    const double next = start + segmentBeats * 60.0 / bpm;
    if (seconds < next) break;
    start = next; beats += segmentBeats; bar = m.changes[i].bar; bpm = m.changes[i].bpm; meter = std::max(1, m.changes[i].beatsPerBar);
  }
  return beats + (seconds - start) * bpm / 60.0;
}
// Inverse of beatAt.
inline double secondsAtBeat(const launch::TempoMap& m, double beat) {
  beat = std::max(0.0, beat);
  double start = 0.0, beats = 0.0, bpm = m.bpm > 0 ? m.bpm : 120.0;
  int bar = 1, meter = std::max(1, m.beatsPerBar);
  for (int i = 0; i < m.count; ++i) {
    const double segmentBeats = (double)(m.changes[i].bar - bar) * meter;
    if (beat < beats + segmentBeats) break;
    start += segmentBeats * 60.0 / bpm; beats += segmentBeats; bar = m.changes[i].bar; bpm = m.changes[i].bpm; meter = std::max(1, m.changes[i].beatsPerBar);
  }
  return start + (beat - beats) * 60.0 / bpm;
}
inline Frame frameAtBeat(const launch::TempoMap& m, double beat) { return framesAt(secondsAtBeat(m, beat)); }
inline double beatAtFrame(const launch::TempoMap& m, Frame f) { return beatAt(m, secondsOf(f)); }
// Beat of the start of the bar containing `beat` (bars follow meter changes).
inline double barStartBeat(const launch::TempoMap& m, double beat) {
  double beats = 0.0; int bar = 1, meter = std::max(1, m.beatsPerBar);
  for (int i = 0; i < m.count; ++i) {
    const double segmentBeats = (double)(m.changes[i].bar - bar) * meter;
    if (beat < beats + segmentBeats) break;
    beats += segmentBeats; bar = m.changes[i].bar; meter = std::max(1, m.changes[i].beatsPerBar);
  }
  return beats + std::floor((beat - beats) / meter + 1e-9) * meter;
}

// ---------------------------------------------------------------- grid
inline double stepBeats(int division, bool triplet) { return (1.0 / std::max(1, division)) * (triplet ? 2.0 / 3.0 : 1.0); }
inline constexpr int grooveCount = 7;   // 0 = none
inline const char* grooveName(int g) {
  static const char* names[] = {"None", "Swing 16 (58%)", "Shuffle 8", "Laid back", "Push", "Hip-hop lazy", "Samba"};
  return g >= 0 && g < grooveCount ? names[g] : "None";
}
// Timing offset of grid step k (fraction of a step, positive = late) and velocity factor.
inline double grooveOffset(int g, long long k) {
  static const double t[grooveCount][4] = {{0, 0, 0, 0}, {0, .16, 0, .16}, {0, .33, 0, .33}, {.06, .12, .06, .12}, {-.05, -.08, -.05, -.08}, {0, .22, .05, .25}, {0, -.06, .1, .04}};
  if (g <= 0 || g >= grooveCount) return 0.0;
  return t[g][(std::size_t)(((k % 4) + 4) % 4)];
}
inline float grooveVelocity(int g, long long k) {
  static const float v[grooveCount][4] = {{1, 1, 1, 1}, {1, .82f, .94f, .82f}, {1, .78f, .92f, .78f}, {.95f, .85f, .9f, .85f}, {1, .9f, .95f, .9f}, {1, .7f, .88f, .75f}, {1, .8f, 1.05f, .85f}};
  if (g <= 0 || g >= grooveCount) return 1.f;
  return v[g][(std::size_t)(((k % 4) + 4) % 4)];
}
// Beat of grid line k (straight / triplet step, swing on every second step, groove).
inline double gridLine(const Quantize& q, long long k) {
  const double st = stepBeats(q.division, q.triplet);
  double b = (double)k * st;
  if ((k & 1) != 0) b += q.swing * st * .5;
  b += grooveOffset(q.groove, k) * st;
  return b;
}
// Nearest grid line to `beat`: returns its index.
inline long long nearestLine(const Quantize& q, double beat) {
  const double st = stepBeats(q.division, q.triplet);
  const long long k0 = (long long)std::floor(beat / st);
  long long best = k0; double bestD = 1e300;
  for (long long k = k0 - 2; k <= k0 + 2; ++k) {
    if (k < 0) continue;
    const double d = std::abs(gridLine(q, k) - beat);
    if (d < bestD) { bestD = d; best = k; }
  }
  return best;
}

// ---------------------------------------------------------------- scales
inline const char* scaleName(int t) {
  static const char* names[] = {"Chromatic", "Major", "Natural minor", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian", "Harmonic minor", "Melodic minor", "Major pentatonic", "Minor pentatonic", "Blues"};
  return t >= 0 && t < scaleCount ? names[t] : "Chromatic";
}
inline const char* pitchClassName(int pc) { static const char* n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; return n[((pc % 12) + 12) % 12]; }
// Bit k set = pitch class root+k belongs to the scale.
inline std::uint16_t scaleMask(int type) {
  static const std::uint16_t m[] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0x9AD, 0xAAD, 0x295, 0x4A9, 0x4E9};
  return type >= 0 && type < scaleCount ? m[type] : (std::uint16_t)0xFFF;
}
inline bool inScale(int pitch, const Scale& s) { const int d = ((pitch - s.root) % 12 + 12) % 12; return (scaleMask(s.type) >> d) & 1; }
// Nearest pitch in the scale (a tie goes down). Out-of-range pitches are clamped to 0-127 first.
inline int snapToScale(int pitch, const Scale& s) {
  pitch = std::clamp(pitch, 0, 127);
  if (inScale(pitch, s)) return pitch;
  for (int d = 1; d < 12; ++d) {
    if (pitch - d >= 0 && inScale(pitch - d, s)) return pitch - d;
    if (pitch + d <= 127 && inScale(pitch + d, s)) return pitch + d;
  }
  return pitch;
}
// Scale degrees (pitch classes relative to the root) in order.
inline std::vector<int> scaleDegrees(int type) { std::vector<int> d; const auto m = scaleMask(type); for (int k = 0; k < 12; ++k) if ((m >> k) & 1) d.push_back(k); return d; }
// Moves `pitch` by `steps` scale steps (a pitch outside the scale is snapped first).
inline int scaleStep(int pitch, int steps, const Scale& s) {
  int p = snapToScale(pitch, s);
  const int dir = steps < 0 ? -1 : 1;
  for (int n = 0; n < std::abs(steps); ++n) { int q = p + dir; while (q >= 0 && q <= 127 && !inScale(q, s)) q += dir; if (q < 0 || q > 127) break; p = q; }
  return p;
}

// ---------------------------------------------------------------- chords
inline const char* chordSymbol(int q) {
  static const char* n[] = {"", "m", "dim", "aug", "sus2", "sus4", "maj7", "m7", "7", "m7b5", "dim7", "add9", "maj9", "m9", "5"};
  return q >= 0 && q < chordQualityCount ? n[q] : "";
}
inline std::vector<int> chordIntervals(int q) {
  switch (q) {
    case chordMinor: return {0, 3, 7};
    case chordDiminished: return {0, 3, 6};
    case chordAugmented: return {0, 4, 8};
    case chordSus2: return {0, 2, 7};
    case chordSus4: return {0, 5, 7};
    case chordMajor7: return {0, 4, 7, 11};
    case chordMinor7: return {0, 3, 7, 10};
    case chordDominant7: return {0, 4, 7, 10};
    case chordHalfDim7: return {0, 3, 6, 10};
    case chordDim7: return {0, 3, 6, 9};
    case chordAdd9: return {0, 4, 7, 14};
    case chordMajor9: return {0, 4, 7, 11, 14};
    case chordMinor9: return {0, 3, 7, 10, 14};
    case chordPower: return {0, 7, 12};
    default: return {0, 4, 7};
  }
}
// Inversion k: the k lowest notes move up an octave (k is taken modulo the chord size).
inline std::vector<int> invert(std::vector<int> pitches, int inversion) {
  std::sort(pitches.begin(), pitches.end());
  if (pitches.empty()) return pitches;
  const int k = ((inversion % (int)pitches.size()) + (int)pitches.size()) % (int)pitches.size();
  for (int i = 0; i < k; ++i) { int p = pitches.front() + 12; pitches.erase(pitches.begin()); pitches.push_back(p); std::sort(pitches.begin(), pitches.end()); }
  pitches.erase(std::remove_if(pitches.begin(), pitches.end(), [](int p) { return p < 0 || p > 127; }), pitches.end());
  return pitches;
}
inline std::vector<int> chordPitches(int root, int quality, int inversion) {
  std::vector<int> p; for (int i : chordIntervals(quality)) p.push_back(root + i);
  return invert(p, inversion);
}
// Diatonic chord on `root` built from stacked thirds of the scale (`size` notes: 3 = triad, 4 = seventh).
inline std::vector<int> diatonicChord(int root, const Scale& s, int size) {
  std::vector<int> p{snapToScale(root, s)};
  for (int i = 1; i < size; ++i) p.push_back(scaleStep(p.back(), 2, s));
  return p;
}
// Chord name such as "Am7" or "F#maj7/C#" for an inversion.
inline juce::String chordName(const ChordEvent& c) {
  juce::String n = juce::String(pitchClassName(c.root)) + chordSymbol(c.quality);
  const auto p = chordPitches(c.root, c.quality, c.inversion);
  if (c.inversion % std::max<std::size_t>(1, chordIntervals(c.quality).size()) != 0 && !p.empty()) n << "/" << pitchClassName(p.front());
  return n;
}
// Parses "C", "Am7", "F#maj7", "Bb7", "Dsus4", "G5" with an octave hint (root placed in octave 4: C4 = 60).
inline bool parseChord(juce::String text, int& root, int& quality) {
  text = text.trim();
  if (text.isEmpty()) return false;
  static const int base[] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
  const auto letter = juce::CharacterFunctions::toUpperCase(text[0]);
  if (letter < 'A' || letter > 'G') return false;
  int pc = base[letter - 'A'];
  int i = 1;
  if (text.length() > 1 && (text[1] == '#' || text[1] == 'b')) { pc += text[1] == '#' ? 1 : -1; ++i; }
  const auto rest = text.substring(i);
  int q = -1;
  for (int k = chordQualityCount - 1; k >= 0 && q < 0; --k) if (rest == chordSymbol(k)) q = k;
  if (q < 0 && (rest == "M" || rest == "maj")) q = chordMajor;
  if (q < 0 && (rest == "min" || rest == "-")) q = chordMinor;
  if (q < 0) return false;
  root = 60 + ((pc % 12) + 12) % 12; quality = q;
  return true;
}

}  // namespace pulse::midi
