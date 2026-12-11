#pragma once
// Phase 8 (MIDI-P8-01) Standard MIDI File import and export (message thread).
// Export: format 1, 960 ticks per quarter note. Track 1 carries the tempo map (tempo and time signature at each
// change); each exported Arrangement track becomes a MIDI track with its name, notes (on their MIDI channel) and
// controller data (CC, pitch bend, channel and polyphonic pressure). By default what plays is exported (quantize,
// step patterns and MIDI effects applied); `asPlayed = false` exports the edited notes as they are.
// Import: every MIDI track with notes or controllers becomes a track description; channel 1 maps to the track
// channel (0), other channels are kept on the notes. The file's tempo map (tempo and meter at bar lines) is returned
// so the caller can adopt it.
#include <juce_audio_basics/juce_audio_basics.h>
#include "MidiProduction.h"

namespace pulse::midi::file {

inline constexpr int ppq = 960;
inline constexpr std::int64_t maxFileBytes = 16 * 1024 * 1024;

struct ExportTrack { juce::String name; std::vector<MidiNote> notes; std::vector<MidiControl> controls; int channel = 0; };

inline double ticksAt(const launch::TempoMap& m, Frame f) { return beatAtFrame(m, f) * ppq; }

inline juce::MidiFile write(const std::vector<ExportTrack>& tracks, const launch::TempoMap& m) {
  juce::MidiFile file; file.setTicksPerQuarterNote(ppq);
  juce::MidiMessageSequence tempoTrack;
  auto meta = [&](int k) { return m.segment(k); };
  for (int k = 0; k < m.segments(); ++k) {
    const auto s = meta(k);
    const double tick = beatAt(m, s.start) * ppq;
    tempoTrack.addEvent(juce::MidiMessage::tempoMetaEvent((int)std::lround(60000000.0 / s.bpm)), tick);
    tempoTrack.addEvent(juce::MidiMessage::timeSignatureMetaEvent(s.beats, 4), tick);
  }
  tempoTrack.addEvent(juce::MidiMessage::textMetaEvent(3, "Tempo"), 0);
  tempoTrack.updateMatchedPairs(); tempoTrack.sort();
  file.addTrack(tempoTrack);
  for (auto& t : tracks) {
    juce::MidiMessageSequence seq;
    seq.addEvent(juce::MidiMessage::textMetaEvent(3, t.name.isEmpty() ? juce::String("Track") : t.name), 0);
    const int base = std::clamp(t.channel, 0, 16) > 0 ? t.channel : 1;
    for (auto& c : t.controls) {
      const int ch = c.channel > 0 ? c.channel : base;
      juce::MidiMessage msg = c.type == 1 ? juce::MidiMessage::pitchWheel(ch, c.value) : c.type == 2 ? juce::MidiMessage::channelPressureChange(ch, c.value) : c.type == 3 ? juce::MidiMessage::aftertouchChange(ch, c.number, c.value) : juce::MidiMessage::controllerEvent(ch, c.number, c.value);
      seq.addEvent(msg, ticksAt(m, c.frame));
    }
    for (auto& n : t.notes) {
      const int ch = n.channel > 0 ? n.channel : base;
      seq.addEvent(juce::MidiMessage::noteOn(ch, n.pitch, (juce::uint8)std::clamp((int)std::lround(n.velocity * 127.f), 1, 127)), ticksAt(m, n.start));
      seq.addEvent(juce::MidiMessage::noteOff(ch, n.pitch), ticksAt(m, n.start + n.length));
    }
    seq.sort(); seq.updateMatchedPairs();
    file.addTrack(seq);
  }
  return file;
}
inline juce::String writeFile(const juce::File& f, const std::vector<ExportTrack>& tracks, const launch::TempoMap& m) {
  auto midi = write(tracks, m);
  juce::TemporaryFile temp(f);
  { auto out = temp.getFile().createOutputStream(); if (!out || !midi.writeTo(*out, 1)) return "Could not write " + f.getFullPathName() + "."; }
  return temp.overwriteTargetFileWithTemporary() ? juce::String() : juce::String("Could not write " + f.getFullPathName() + ".");
}

struct Imported {
  std::vector<ExportTrack> tracks;
  launch::TempoMap tempo;    // bpm / meter from the file (bar 1) and changes at later bar lines
  bool hasTempo = false;
  int skippedEvents = 0;     // system exclusive and other events Pulse does not store
};

// Reads a MIDI file already parsed by juce::MidiFile (ticks, before conversion).
inline juce::String read(const juce::MidiFile& source, Imported& out) {
  out = {};
  juce::MidiFile midi = source;
  const short format = midi.getTimeFormat();
  // Tempo map from tempo and time-signature meta events, in quarter-note beats (PPQ files only).
  if (format > 0) {
    struct Change { double tick; int kind; double value; int num = 4, den = 4; };
    std::vector<Change> changes;
    for (int t = 0; t < midi.getNumTracks(); ++t) for (const auto* e : *midi.getTrack(t)) {
      const auto& m = e->message;
      if (m.isTempoMetaEvent()) changes.push_back({m.getTimeStamp(), 0, m.getTempoSecondsPerQuarterNote()});
      else if (m.isTimeSignatureMetaEvent()) { int n = 4, d = 4; m.getTimeSignatureInfo(n, d); changes.push_back({m.getTimeStamp(), 1, 0, n, d}); }
    }
    std::stable_sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) { return a.tick < b.tick; });
    launch::TempoMap map;
    double bpm = 120; int beats = 4; double barTick = 0; int bar = 1;
    for (auto& c : changes) {
      // advance whole bars up to this change
      const double barLen = (double)beats * format;
      while (barTick + barLen <= c.tick + 1e-6) { barTick += barLen; ++bar; }
      const bool onBar = std::abs(c.tick - barTick) < 1e-6;
      const int at = onBar ? bar : bar + 1;   // a change inside a bar takes effect at the next bar line
      if (c.kind == 0) { if (c.value > 0) bpm = std::clamp(std::round(60000.0 / c.value) / 1000.0, 20.0, 400.0); }   // microsecond tempo -> 0.001 BPM (90 BPM stays 90)
      else beats = std::clamp((int)std::lround(c.num * 4.0 / std::max(1, c.den)), 1, 16);
      if (at <= 1) { map.bpm = bpm; map.beatsPerBar = beats; }
      else map.set(at, bpm, beats);
      out.hasTempo = true;
      if (!onBar) { barTick += barLen; ++bar; }
    }
    out.tempo = map;
  }
  midi.convertTimestampTicksToSeconds();
  for (int t = 0; t < midi.getNumTracks(); ++t) {
    auto seq = *midi.getTrack(t);
    seq.updateMatchedPairs();
    ExportTrack track;
    for (const auto* e : seq) {
      const auto& m = e->message;
      if (m.isTrackNameEvent() && track.name.isEmpty()) track.name = m.getTextFromTextMetaEvent();
      const Frame at = std::clamp<Frame>(framesAt(m.getTimeStamp()), 0, timelineLimitFrames - 1);
      const int ch = m.getChannel() >= 2 ? m.getChannel() : 0;
      if (m.isNoteOn()) {
        const double end = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() : m.getTimeStamp() + .5;
        const Frame length = std::max<Frame>(1, framesAt(end) - at);
        track.notes.push_back(clampNote({at, length, m.getNoteNumber(), m.getFloatVelocity(), ch}));
      } else if (m.isController()) track.controls.push_back({at, 0, m.getControllerNumber(), m.getControllerValue(), ch});
      else if (m.isPitchWheel()) track.controls.push_back({at, 1, 0, m.getPitchWheelValue(), ch});
      else if (m.isChannelPressure()) track.controls.push_back({at, 2, 0, m.getChannelPressureValue(), ch});
      else if (m.isAftertouch()) track.controls.push_back({at, 3, m.getNoteNumber(), m.getAfterTouchValue(), ch});
      else if (m.isSysEx()) ++out.skippedEvents;
      if ((int)track.notes.size() > maxNotes || track.controls.size() > 200000) return "The MIDI file has too many events.";
    }
    if (track.notes.empty() && track.controls.empty()) continue;
    if (track.name.isEmpty()) track.name = "MIDI " + juce::String((int)out.tracks.size() + 1);
    bool drums = !track.notes.empty(); for (auto& n : track.notes) drums &= n.channel == 10;
    if (drums && !track.name.containsIgnoreCase("drum")) track.name << " (drums)";
    sortNotes(track.notes); sortControls(track.controls);
    out.tracks.push_back(std::move(track));
  }
  if (out.tracks.empty()) return "The MIDI file has no notes.";
  return {};
}
inline juce::String readFile(const juce::File& f, Imported& out) {
  if (!f.existsAsFile()) return "MIDI file not found.";
  if (f.getSize() > maxFileBytes) return "MIDI file exceeds 16 MB.";
  auto stream = f.createInputStream(); juce::MidiFile midi;
  if (!stream || !midi.readFrom(*stream)) return "Invalid MIDI file.";
  return read(midi, out);
}

}  // namespace pulse::midi::file
