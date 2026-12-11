#pragma once
// Phase 8 (MIDI-P8-01) advanced MIDI production: per-track MIDI data stored with an Arrangement track.
// Everything here is a plain description (no audio, no plugin state), copied with the arrangement for undo
// and saved in project format 18. A track whose `midi` is default plays exactly as before Phase 8.
//   - quantize   non-destructive timing correction applied at playback (the recorded notes are kept)
//   - scale      highlighting and optional scale lock in the piano roll
//   - effects    the track's MIDI effect chain (order = vector order, each slot can be bypassed)
//   - routing    output MIDI channel, extra instrument slots (layers), MPE
//   - chords     chord progression events (rendered to notes on demand)
//   - patterns   drum / step sequencer patterns and their Arrangement clips
//   - takes      MIDI takes (cycle recording); the track's notes are what plays
#include <array>
#include <cstdint>
#include <vector>
#include <juce_core/juce_core.h>
#include "TimelineMusic.h"

namespace pulse::midi {

inline constexpr int maxEffects = 8, maxPatterns = 64, maxPatternClips = 4096, maxLanes = 32, maxSteps = 64, maxTakes = 64, maxChords = 4096;
inline constexpr int maxNotes = 200000;
inline constexpr Frame timelineLimitFrames = 48LL * 60 * 60 * 48000;   // = timelineLimit (TimelineSource.h)

struct Quantize {
  bool enabled = false;      // non-destructive: applied when the track plays, notes stay as recorded
  int division = 4;          // grid steps per beat: 1 = 1/4, 2 = 1/8, 4 = 1/16, 8 = 1/32, 16 = 1/64
  bool triplet = false;      // 3 steps in the time of 2
  float swing = 0.f;         // 0..1: every second step is late by swing * half a step (0 = straight, 1 = 75 %)
  float strength = 1.f;      // 0..1: how far a note moves towards the grid
  bool starts = true, ends = false;   // quantize note starts / note ends (duration)
  int groove = 0;            // 0 none, 1.. built-in groove templates (grooveName)
  float window = 1.f;        // 0..1: only notes within window * half a step of a grid line move
  bool operator==(const Quantize& o) const { return enabled == o.enabled && division == o.division && triplet == o.triplet && swing == o.swing && strength == o.strength && starts == o.starts && ends == o.ends && groove == o.groove && window == o.window; }
  bool valid() const { return (division == 1 || division == 2 || division == 3 || division == 4 || division == 6 || division == 8 || division == 12 || division == 16) && swing >= 0.f && swing <= 1.f && strength >= 0.f && strength <= 1.f && groove >= 0 && groove <= 6 && window > 0.f && window <= 1.f; }
};

enum ScaleType { scaleChromatic = 0, scaleMajor, scaleMinor, scaleDorian, scalePhrygian, scaleLydian, scaleMixolydian, scaleLocrian, scaleHarmonicMinor, scaleMelodicMinor, scaleMajorPentatonic, scaleMinorPentatonic, scaleBlues, scaleCount };
struct Scale {
  int root = 0;              // 0 = C .. 11 = B
  int type = scaleChromatic;
  bool highlight = true, lock = false;
  bool operator==(const Scale& o) const { return root == o.root && type == o.type && highlight == o.highlight && lock == o.lock; }
  bool valid() const { return root >= 0 && root < 12 && type >= 0 && type < scaleCount; }
};

enum EffectType { fxArpeggiator = 0, fxChord, fxRepeat, fxTranspose, fxVelocity, fxChannelFilter, fxTypeCount };
// Parameters (p[0..7]) per type:
//   Arpeggiator  p0 mode (0 up, 1 down, 2 up-down, 3 random, 4 as played), p1 steps per beat, p2 octaves 1-4, p3 gate 0.05-1, p4 latch (0/1)
//   Chord        p0 chord (chordQuality), p1 inversion 0-3, p2 0 = fixed intervals, 1 = in the track scale, p3 velocity of added notes 0-1 (0 = same)
//   Repeat       p0 repeats per beat, p1 gate 0.05-1, p2 velocity decay per repeat 0-1, p3 max repeats (0 = while held)
//   Transpose    p0 semitones -48..48, p1 octaves -4..4, p2 constrain to the track scale (0/1)
//   Velocity     p0 scale 0-2, p1 offset -127..127, p2 min 1-127, p3 max 1-127, p4 fixed velocity (0 = off, 1-127), p5 random +/- 0-64
//   Channel      p0 accepted channel mask (bits 0-15), p1 output channel (0 = keep, 1-16)
struct Effect {
  int type = fxTranspose;
  bool bypass = false;
  std::array<float, 8> p{};
  bool operator==(const Effect& o) const { return type == o.type && bypass == o.bypass && p == o.p; }
};

struct Routing {
  int channel = 0;           // output MIDI channel for notes without their own (0 = channel 1 / unchanged)
  std::uint8_t layers = 0;   // extra instrument rack slots that also play this track (bit k = slot k)
  bool mpe = false;          // MPE: one channel per sounding note (2-16), channel 1 is the master channel
  int bendRange = 48;        // MPE per-note pitch bend range in semitones
  bool operator==(const Routing& o) const { return channel == o.channel && layers == o.layers && mpe == o.mpe && bendRange == o.bendRange; }
};

enum ChordQuality { chordMajor = 0, chordMinor, chordDiminished, chordAugmented, chordSus2, chordSus4, chordMajor7, chordMinor7, chordDominant7, chordHalfDim7, chordDim7, chordAdd9, chordMajor9, chordMinor9, chordPower, chordQualityCount };
struct ChordEvent {
  Frame start = 0, length = 96000;
  int root = 60;             // MIDI note of the chord root
  int quality = chordMajor, inversion = 0;
  float velocity = .8f;
  bool operator==(const ChordEvent& o) const { return start == o.start && length == o.length && root == o.root && quality == o.quality && inversion == o.inversion && velocity == o.velocity; }
};

struct Step {
  bool on = false, accent = false;
  std::uint8_t velocity = 100;      // 1-127
  std::uint8_t probability = 100;   // 0-100 %
  bool operator==(const Step& o) const { return on == o.on && accent == o.accent && velocity == o.velocity && probability == o.probability; }
};
struct DrumLane {
  juce::String name;
  int pitch = 36;
  bool mute = false;
  std::vector<Step> steps;          // pattern.steps entries
  bool operator==(const DrumLane& o) const { return name == o.name && pitch == o.pitch && mute == o.mute && steps == o.steps; }
};
struct Pattern {
  juce::String name;
  int steps = 16;                   // 1 - maxSteps
  int division = 4;                 // steps per beat
  float gate = .5f;                 // note length as a fraction of a step
  int accentBoost = 30;             // velocity added by an accent
  std::vector<DrumLane> lanes;
  double beats() const { return (double)steps / std::max(1, division); }
  bool operator==(const Pattern& o) const { return name == o.name && steps == o.steps && division == o.division && gate == o.gate && accentBoost == o.accentBoost && lanes == o.lanes; }
};
struct PatternClip {
  int pattern = 0;
  Frame start = 0;                  // placed on the Arrangement (rendered from the beat at `start`)
  int repeats = 1;
  std::uint32_t seed = 1;           // probability: the same seed always gives the same notes
  bool operator==(const PatternClip& o) const { return pattern == o.pattern && start == o.start && repeats == o.repeats && seed == o.seed; }
};

struct MidiTake {
  juce::String name;
  Frame start = 0, end = 0;         // recorded range (cycle pass)
  std::vector<MidiNote> notes;
  std::vector<MidiControl> controls;
  bool operator==(const MidiTake& o) const;
};

struct TrackData {
  Quantize quantize;
  Scale scale;
  std::vector<Effect> effects;
  Routing routing;
  std::vector<ChordEvent> chords;
  std::vector<Pattern> patterns;
  std::vector<PatternClip> patternClips;
  std::vector<MidiTake> takes;
  int activeTake = -1;
  // True when anything differs from the defaults (the project then needs format 18).
  bool used() const { return quantize.enabled || !(scale == Scale()) || !effects.empty() || !(routing == Routing()) || !chords.empty() || !patterns.empty() || !patternClips.empty() || !takes.empty() || activeTake != -1; }
  // Does playback differ from the plain note list?
  bool processesPlayback() const;
  bool operator==(const TrackData& o) const { return quantize == o.quantize && scale == o.scale && effects == o.effects && routing == o.routing && chords == o.chords && patterns == o.patterns && patternClips == o.patternClips && takes == o.takes && activeTake == o.activeTake; }
};

inline bool sameNote(const MidiNote& a, const MidiNote& b) { return a.start == b.start && a.length == b.length && a.pitch == b.pitch && a.velocity == b.velocity && a.channel == b.channel; }
inline bool sameControl(const MidiControl& a, const MidiControl& b) { return a.frame == b.frame && a.type == b.type && a.number == b.number && a.value == b.value && a.channel == b.channel; }
inline bool MidiTake::operator==(const MidiTake& o) const {
  if (name != o.name || start != o.start || end != o.end || notes.size() != o.notes.size() || controls.size() != o.controls.size()) return false;
  for (std::size_t i = 0; i < notes.size(); ++i) if (!sameNote(notes[i], o.notes[i])) return false;
  for (std::size_t i = 0; i < controls.size(); ++i) if (!sameControl(controls[i], o.controls[i])) return false;
  return true;
}
inline bool TrackData::processesPlayback() const {
  if (quantize.enabled || !patternClips.empty() || routing.channel != 0 || routing.mpe) return true;
  for (auto& f : effects) if (!f.bypass) return true;
  return false;
}

}  // namespace pulse::midi
