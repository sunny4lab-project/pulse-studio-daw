#pragma once
// Phase 8 (MIDI-P8-01) MIDI commands: one path for the piano roll, the step sequencer, the instrument rack page and
// the tests. Every edit goes through Engine::commitEdit, so it is undoable in the shared labelled history and is
// refused while the transport plays, LIVE is on or recording runs: live audio, Main and Broadcast are never touched
// by an edit. Heavy work (rendering effects, patterns, files) runs here on the message thread, never in the callback.
#include "AudioEngine.h"
#include "MidiFileIO.h"

namespace pulse::midi {

inline juce::String editTrack(Engine& e, int track, const juce::String& label, const std::function<juce::String(TimelineTrack&)>& fn) {
  if (!e.canEditInserts()) return "Stop playback, live audio and recording before editing MIDI.";
  auto s = e.timelineSession();
  if (!juce::isPositiveAndBelow(track, (int)s.tracks.size())) return "Select a track.";
  auto& t = s.tracks[(std::size_t)track];
  if (auto error = fn(t); error.isNotEmpty()) return error;
  for (auto& n : t.notes) if (!validNote(n)) return "Invalid MIDI note.";
  sortNotes(t.notes); sortControls(t.controls);
  if (auto error = validate(t.midi); error.isNotEmpty()) return error;
  return e.commitEdit(label, std::move(s));
}

// Destructive quantize of the selection (or all notes): the result is written to the notes. Undoable.
inline juce::String quantizeApply(Engine& e, int track, const Quantize& q, const Selection* sel = nullptr) {
  return editTrack(e, track, "Quantize", [&](TimelineTrack& t) -> juce::String {
    if (!q.valid()) return "Invalid quantize settings.";
    const auto map = e.tempo();
    if (!sel) { t.notes = quantizeNotes(t.notes, q, map); return {}; }
    std::vector<MidiNote> chosen; for (int i : *sel) if (juce::isPositiveAndBelow(i, (int)t.notes.size())) chosen.push_back(t.notes[(std::size_t)i]);
    deleteNotes(t.notes, *sel); auto moved = quantizeNotes(chosen, q, map); t.notes.insert(t.notes.end(), moved.begin(), moved.end()); return {};
  });
}
// Non-destructive quantize: stored with the track and applied at playback.
inline juce::String setQuantize(Engine& e, int track, const Quantize& q) {
  return editTrack(e, track, q.enabled ? "Quantize on playback" : "Quantize off", [&](TimelineTrack& t) { t.midi.quantize = q; return juce::String(); });
}
inline juce::String setScale(Engine& e, int track, const Scale& sc) { return editTrack(e, track, "Scale", [&](TimelineTrack& t) { t.midi.scale = sc; return juce::String(); }); }
inline juce::String setEffects(Engine& e, int track, const std::vector<Effect>& fx) {
  return editTrack(e, track, "MIDI effects", [&](TimelineTrack& t) -> juce::String { if ((int)fx.size() > maxEffects) return "A track holds up to 8 MIDI effects."; t.midi.effects = fx; return {}; });
}
inline juce::String setRouting(Engine& e, int track, const Routing& r) { return editTrack(e, track, "MIDI routing", [&](TimelineTrack& t) { t.midi.routing = r; return juce::String(); }); }
inline juce::String humanizeTrack(Engine& e, int track, Frame timing, float velocity, std::uint32_t seed) {
  return editTrack(e, track, "Humanize", [&](TimelineTrack& t) { humanize(t.notes, selectAll(t.notes), timing, velocity, seed); return juce::String(); });
}
// Chord progression: stored on the track and its notes added (replacing notes previously rendered from it).
inline juce::String setProgression(Engine& e, int track, std::vector<ChordEvent> chords, bool voiceLeading) {
  return editTrack(e, track, "Chord progression", [&](TimelineTrack& t) -> juce::String {
    if (voiceLeading) voiceLead(chords);
    const auto old = renderChords(t.midi.chords);
    for (auto& n : old) { auto it = std::find_if(t.notes.begin(), t.notes.end(), [&](const MidiNote& x) { return sameNote(x, n); }); if (it != t.notes.end()) t.notes.erase(it); }
    t.midi.chords = std::move(chords);
    auto add = renderChords(t.midi.chords); t.notes.insert(t.notes.end(), add.begin(), add.end()); return {};
  });
}
inline juce::String setPatterns(Engine& e, int track, std::vector<Pattern> patterns, std::vector<PatternClip> clips, const juce::String& label = "Step pattern") {
  return editTrack(e, track, label, [&](TimelineTrack& t) { t.midi.patterns = std::move(patterns); t.midi.patternClips = std::move(clips); return juce::String(); });
}
// Turns pattern clips into ordinary notes on the track (the clips are removed).
inline juce::String patternsToNotes(Engine& e, int track) {
  return editTrack(e, track, "Patterns to notes", [&](TimelineTrack& t) -> juce::String {
    if (t.midi.patternClips.empty()) return "The track has no pattern clips.";
    for (auto& c : t.midi.patternClips) { auto add = renderPattern(t.midi.patterns[(std::size_t)c.pattern], c, e.tempo()); t.notes.insert(t.notes.end(), add.begin(), add.end()); }
    t.midi.patternClips.clear(); return {};
  });
}
// Recorded passes (CycleRecorder) into the track. The track then plays instrument slot `slot` (if >= 0).
inline juce::String commitRecording(Engine& e, int track, const std::vector<Pass>& passes, int mode, int slot) {
  if (passes.empty()) return "Nothing was recorded.";
  return editTrack(e, track, juce::String("Record MIDI (") + recordModeName(mode) + ")", [&](TimelineTrack& t) {
    applyRecording(t.notes, t.controls, t.midi, passes, mode);
    if (slot >= 0) t.instrument = liveInstrumentVoice + std::clamp(slot, 0, instrumentSlots - 1);
    return juce::String();
  });
}
inline juce::String chooseTake(Engine& e, int track, int take) {
  return editTrack(e, track, "Choose MIDI take", [&](TimelineTrack& t) { return useTake(t.notes, t.controls, t.midi, take) ? juce::String() : juce::String("No such take."); });
}

// MIDI file import: a new track per MIDI track (built-in Electric keys, or instrument slot `slot` when >= 0). With
// adoptTempo the project tempo and meter (and later changes) come from the file.
inline juce::String importFile(Engine& e, const juce::File& f, bool adoptTempo, int slot, int* firstTrack = nullptr) {
  if (!e.canEditInserts()) return "Stop playback, live audio and recording before importing MIDI.";
  file::Imported in; if (auto error = file::readFile(f, in); error.isNotEmpty()) return error;
  if (adoptTempo && in.hasTempo) {
    e.projectBpm = juce::jlimit(40, 240, (int)std::lround(in.tempo.bpm)); e.projectBeats = juce::jlimit(2, 7, in.tempo.beatsPerBar);
    auto changes = in.tempo; e.setTempoChanges(changes);
  }
  auto s = e.timelineSession();
  if (firstTrack) *firstTrack = (int)s.tracks.size();
  for (auto& t : in.tracks) {
    TimelineTrack x; x.name = t.name; x.notes = t.notes; x.controls = t.controls;
    x.instrument = slot >= 0 ? liveInstrumentVoice + std::clamp(slot, 0, instrumentSlots - 1) : 1;
    s.tracks.push_back(std::move(x));
  }
  return e.commitEdit("Import MIDI file", std::move(s));
}
// MIDI file export of the given tracks (all MIDI tracks when empty).
inline juce::String exportFile(Engine& e, const juce::File& f, std::vector<int> tracks, bool asPlayed = true) {
  const auto s = e.timelineSession(); const auto map = e.tempo();
  if (tracks.empty()) for (int i = 0; i < (int)s.tracks.size(); ++i) if (!s.tracks[(std::size_t)i].notes.empty() || !s.tracks[(std::size_t)i].midi.patternClips.empty() || !s.tracks[(std::size_t)i].controls.empty()) tracks.push_back(i);
  if (tracks.empty()) return "There are no MIDI tracks to export.";
  std::vector<file::ExportTrack> out;
  for (int i : tracks) {
    if (!juce::isPositiveAndBelow(i, (int)s.tracks.size())) return "Invalid track.";
    const auto& t = s.tracks[(std::size_t)i];
    file::ExportTrack x; x.name = t.name; x.channel = t.midi.routing.channel;
    if (asPlayed) { auto p = playback(t.notes, t.controls, t.midi, map); x.notes = std::move(p.notes); x.controls = std::move(p.controls); }
    else { x.notes = t.notes; x.controls = t.controls; }
    out.push_back(std::move(x));
  }
  return file::writeFile(f, out, map);
}

}  // namespace pulse::midi
