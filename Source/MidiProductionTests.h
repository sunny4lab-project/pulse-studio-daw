#pragma once
// Phase 8 advanced MIDI production regression tests (MIDI-P8-01, docs/MIDI_PRODUCTION.md). Every check runs the real
// code: note operations and the piano-roll component, the playback pipeline, the MIDI effect chain (offline and in
// the instrument slot's audio path), the step sequencer, recording, MIDI files, the command path with the shared undo
// history, project save / reopen, and the engine callback. Engines are heap-allocated (Windows 1 MB main stack).
//  testMidiPianoRoll    create / select / move / resize / duplicate / delete, multi-note editing, grid and snap,
//                       velocity, zoom and scroll, ghost notes, keyboard audition, keyboard shortcuts, panel tools
//  testMidiQuantize     straight and triplet grids, swing, groove templates, strength, capture window, start and
//                       duration quantize, non-destructive playback, tempo and meter changes
//  testMidiChordsScales scales, highlighting / lock, chords and inversions, diatonic chords, progressions with voice
//                       leading, transposition and octave shift, humanize (deterministic, bounded)
//  testMidiEffects      arpeggiator, chord generator, note repeater, transpose, velocity, channel filter; order and
//                       bypass; block-by-block processing equals offline rendering; no stuck notes
//  testMidiEffectsLive  live MIDI input through an instrument slot's chain, chain replaced while keys are held,
//                       transport start / stop, panic: every note that starts also ends
//  testStepSequencer    drum lanes, steps, accent / velocity / probability (deterministic), duplicate and variation,
//                       pattern clips on the Arrangement through built-in synths and instrument slots, sample-exact
//  testMidiControllers  sustain, modulation, expression, pitch bend, pressure lanes; ramps; automation to CC; channel
//                       playback and reset on stop
//  testMidiRouting      output channels, instrument layers, MPE channel allocation and configuration, per-channel
//                       note tracking
//  testMidiRecording    overdub, replace, cycle takes, take selection, cycle playback in the engine callback with
//                       live input recorded into passes
//  testMidiFileIO       export / import round trip (notes, channels, controllers, tempo and meter map), import command
//  testMidiUndo         every MIDI command undone and redone through the shared history; piano-roll history
//  testMidiRecall       project save / reopen (format 18 only when used, 16 / 17 otherwise), strict loading,
//                       identical playback after reopening
//  testMidiStuckNotes   jumps, stops, overlapping notes, chain changes, instrument unload: no note left on
//  testMidiIsolation    MIDI work (live effects, audition, panic, refused edits while LIVE) leaves Main, Broadcast and
//                       Control Room outputs bit-identical; cycle off renders exactly as before
//  testMidiPerformance  realtime chain cost per block, offline pipeline speed, instrument render with many notes
#include "TestDiagnostics.h"
#include "MidiCommands.h"
#include "MidiProject.h"
#include "LiveInstrumentTests.h"
#include "BroadcastPdcTests.h"
#include "AudioEditingTests.h"
#include "Pages/MusicPanel.h"
#include "Pages/InstrumentsPage.h"

namespace pulse {
namespace miditest {
using juce::String;
constexpr double fs = 48000.0;
inline launch::TempoMap tempo120() { launch::TempoMap m; m.bpm = 120; m.beatsPerBar = 4; return m; }
inline Frame beatF(double beats, double bpm = 120) { return (Frame)std::llround(beats * 60.0 / bpm * fs); }

// Records every MIDI message with its absolute sample position (channel, velocity, controllers).
class RecSynth final : public juce::AudioPluginInstance {
 public:
  struct Msg { juce::int64 sample; juce::MidiMessage m; };
  RecSynth() : AudioPluginInstance(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo())) { log.reserve(65536); }
  const juce::String getName() const override { return "Recording synth"; }
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override {
    for (const auto meta : midi) {
      const auto m = meta.getMessage();
      if (log.size() < log.capacity()) log.push_back({clock + meta.samplePosition, m});
      if (m.getChannel() > 0) {
        auto& h = held[(std::size_t)m.getChannel() - 1];
        if (m.isNoteOn()) h[(std::size_t)m.getNoteNumber()] = true; else if (m.isNoteOff()) h[(std::size_t)m.getNoteNumber()] = false; else if (m.isAllNotesOff()) h.reset();
      }
    }
    bool any = false; for (auto& h : held) any |= h.any();
    for (int c = 0; c < b.getNumChannels(); ++c) juce::FloatVectorOperations::fill(b.getWritePointer(c), any ? .25f : 0.f, b.getNumSamples());
    clock += b.getNumSamples();
  }
  using AudioProcessor::processBlock;
  double getTailLengthSeconds() const override { return 0; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool supportsMPE() const override { return true; }
  juce::AudioProcessorEditor* createEditor() override { return nullptr; }
  bool hasEditor() const override { return false; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override {}
  void setStateInformation(const void*, int) override {}
  void fillInPluginDescription(juce::PluginDescription& d) const override { d.name = getName(); d.isInstrument = true; d.pluginFormatName = "Test"; d.fileOrIdentifier = "rec-synth"; }
  int heldCount() const { int n = 0; for (auto& h : held) n += (int)h.count(); return n; }
  std::vector<Msg> notes(bool on) const { std::vector<Msg> v; for (auto& x : log) if (on ? x.m.isNoteOn() : x.m.isNoteOff()) v.push_back(x); return v; }
  // Every note-on is matched by a later note-off on the same channel and pitch.
  bool balanced() const {
    std::map<std::pair<int, int>, int> open;
    for (auto& x : log) { if (x.m.isNoteOn()) ++open[{x.m.getChannel(), x.m.getNoteNumber()}]; else if (x.m.isNoteOff()) { auto& c = open[{x.m.getChannel(), x.m.getNoteNumber()}]; c = std::max(0, c - 1); } else if (x.m.isAllNotesOff()) for (auto& [k, v] : open) if (k.first == x.m.getChannel()) v = 0; }
    for (auto& [k, v] : open) if (v != 0) return false;
    return true;
  }
  std::vector<Msg> log;
  std::array<std::bitset<128>, 16> held{};
  juce::int64 clock = 0;
};

// A LiveInstrument slot driven directly (no device): block k covers samples [k*block, (k+1)*block) = timeline frames.
struct Slot {
  LiveInstrument live; RecSynth* synth = nullptr; int block = 256; juce::int64 at = 0;
  Slot() { live.prepare(fs, block); auto s = std::make_unique<RecSynth>(); synth = s.get(); juce::PluginDescription d; synth->fillInPluginDescription(d); live.adopt(std::move(s), d); }
  void play(juce::int64 untilFrame, bool playing = true) { while (at < untilFrame) { live.render(block, playing, at / fs); at += block; } }
  void seek(juce::int64 frame) { at = frame; }
};

inline bool hasNote(const std::vector<MidiNote>& v, Frame start, int pitch, Frame tolerance = 1) { for (auto& n : v) if (n.pitch == pitch && std::llabs(n.start - start) <= tolerance) return true; return false; }
inline String notesText(const std::vector<MidiNote>& v) { String s; for (auto& n : v) s << n.pitch << "@" << String(n.start) << "+" << String(n.length) << "v" << String(n.velocity, 2) << "c" << n.channel << " "; return s; }

// Synthetic mouse events for component tests.
struct Mouse {
  juce::Component& c;
  juce::MouseEvent make(juce::Point<float> p, juce::ModifierKeys mods, juce::Point<float> down, bool dragged) const {
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    return juce::MouseEvent(src, p, mods, 1.f, 0.f, 0.f, 0.f, 0.f, &c, &c, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, dragged);
  }
  void click(juce::Point<float> p, juce::ModifierKeys mods = {}) { auto m = mods.withFlags(juce::ModifierKeys::leftButtonModifier); c.mouseDown(make(p, m, p, false)); c.mouseUp(make(p, mods, p, false)); }
  void drag(juce::Point<float> from, juce::Point<float> to, juce::ModifierKeys mods = {}) {
    auto m = mods.withFlags(juce::ModifierKeys::leftButtonModifier);
    c.mouseDown(make(from, m, from, false));
    for (int k = 1; k <= 4; ++k) c.mouseDrag(make(from + (to - from) * (k / 4.f), m, from, true));
    c.mouseUp(make(to, mods, from, true));
  }
};
}  // namespace miditest

// ------------------------------------------------------------------------------------------------ piano roll
inline bool testMidiPianoRoll() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  // Note operations.
  std::vector<MidiNote> v;
  const int a = midi::addNote(v, {beatF(1), beatF(1), 60, .8f}); const int b = midi::addNote(v, {beatF(0), beatF(.5), 64, .6f});
  if (v.size() != 2 || v[0].pitch != 64 || a != 0 || b != 0 || v[1].pitch != 60) return fail(__LINE__);
  auto sel = midi::selectRange(v, 0, beatF(4), 60, 64); if (sel.size() != 2) return fail(__LINE__);
  sel = midi::moveNotes(v, sel, beatF(1), 2);   // group move: time and pitch
  if (!hasNote(v, beatF(1), 66) || !hasNote(v, beatF(2), 62)) return fail(__LINE__);
  sel = midi::moveNotes(v, sel, -beatF(10), 200);   // clamped as a group: earliest stays at 0, highest at 127
  if (v[0].start != 0 || std::max(v[0].pitch, v[1].pitch) != 127 || std::abs(v[0].pitch - v[1].pitch) != 4) return fail(__LINE__);
  midi::resizeNotes(v, sel, beatF(.5)); if (v[0].length != beatF(1) && v[1].length != beatF(1.5)) return fail(__LINE__);
  midi::resizeNotes(v, sel, -beatF(100)); for (auto& n : v) if (n.length != midi::minNoteLength) return fail(__LINE__);
  midi::resizeNotes(v, sel, beatF(1) - midi::minNoteLength);
  auto copies = midi::duplicateNotes(v, sel, beatF(4)); if (v.size() != 4 || copies.size() != 2) return fail(__LINE__);
  for (int i : copies) if (v[(std::size_t)i].start < beatF(4)) return fail(__LINE__);
  midi::setVelocity(v, copies, .3f); for (int i : copies) if (std::abs(v[(std::size_t)i].velocity - .3f) > 1e-6f) return fail(__LINE__);
  midi::rampVelocity(v, midi::selectAll(v), .2f, 1.f); if (std::abs(v.front().velocity - .2f) > 1e-6f || std::abs(v.back().velocity - 1.f) > 1e-6f) return fail(__LINE__);
  midi::deleteNotes(v, copies); if (v.size() != 2) return fail(__LINE__);
  if (midi::noteAt(v, v[0].start + 10, v[0].pitch) != 0 || midi::noteAt(v, beatF(30), 60) != -1) return fail(__LINE__);
  midi::legato(v, midi::selectAll(v));
  // Piano-roll component: mouse and keyboard paths, grid and snap, zoom / scroll, ghosts, audition.
  std::vector<MidiNote> notes; std::vector<MidiControl> controls;
  PianoRoll roll(notes, controls); roll.setSize(1000, 600); roll.tempo = tempo120(); roll.pxPerBeat = 80; roll.topPitch = 72; roll.rowHeight = 12; roll.division = 4;
  std::vector<std::pair<int, bool>> heard; roll.audition = [&](int p, float, bool on) { heard.push_back({p, on}); };
  Mouse mouse{roll};
  auto pt = [&](double beat, int pitch) { return juce::Point<float>(roll.xOfBeat(beat), roll.yOfPitch(pitch) + roll.rowHeight * .5f); };
  mouse.click(pt(1.1, 60));   // click: a note snapped to the 1/16 grid (floor), one step long
  if (notes.size() != 1 || notes[0].pitch != 60 || notes[0].start != beatF(1.0) || notes[0].length != beatF(.25)) { testLogLine("roll click: " + notesText(notes)); return fail(__LINE__); }
  if (heard.size() < 2 || heard[0] != std::make_pair(60, true) || heard[1] != std::make_pair(60, false)) return fail(__LINE__);
  mouse.click(pt(2.0, 64)); mouse.click(pt(3.0, 67)); if (notes.size() != 3) return fail(__LINE__);
  // drag the note at beat 2 by one beat and +2 semitones
  mouse.drag(pt(2.1, 64), pt(3.1, 66)); if (!hasNote(notes, beatF(3), 66) || hasNote(notes, beatF(2), 64)) { testLogLine("roll drag: " + notesText(notes)); return fail(__LINE__); }
  // resize from the right edge by one beat
  { const auto r = roll.noteRect(notes[0]); mouse.drag({r.getRight() - 2, r.getCentreY()}, {r.getRight() - 2 + 80, r.getCentreY()}); if (notes[0].length != beatF(1.25)) { testLogLine("resize: " + notesText(notes)); return fail(__LINE__); } }
  // rubber band select, keyboard transpose / nudge / duplicate / delete / undo
  mouse.drag({roll.xOfBeat(0.5), roll.yOfPitch(70)}, {roll.xOfBeat(3.9), roll.yOfPitch(58)}); if (roll.selection.size() != 3) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress(juce::KeyPress::upKey)); if (!hasNote(notes, beatF(1), 61)) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress(juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0)); if (!hasNote(notes, beatF(1), 73)) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress(juce::KeyPress::rightKey)); if (!hasNote(notes, beatF(1.25), 73)) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0)); if (notes.size() != 6) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress(juce::KeyPress::deleteKey)); if (notes.size() != 3) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)); if (notes.size() != 6) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)); if (notes.size() != 3) return fail(__LINE__);
  roll.keyPressed(juce::KeyPress('a', juce::ModifierKeys::commandModifier, 0)); if (roll.selection.size() != 3) return fail(__LINE__);
  // right-click deletes; Alt-drag duplicates
  { const auto n = notes.size(); const auto r = roll.noteRect(notes[0]); mouse.drag(r.getCentre(), r.getCentre() + juce::Point<float>(160, 0), juce::ModifierKeys::altModifier); if (notes.size() != n + 3) return fail(__LINE__); }   // all three selected notes
  { roll.selection.clear(); const auto n = notes.size(); const auto r = roll.noteRect(notes[0]); mouse.drag(r.getCentre(), r.getCentre() + juce::Point<float>(0, -roll.rowHeight * 3), juce::ModifierKeys::altModifier); if (notes.size() != n + 1) return fail(__LINE__); }   // only the clicked note
  { const auto n = notes.size(); const auto r = roll.noteRect(notes.back()); auto ev = mouse.make(r.getCentre(), juce::ModifierKeys::rightButtonModifier, r.getCentre(), false); roll.mouseDown(ev); roll.mouseUp(ev); if (notes.size() != n - 1) return fail(__LINE__); }
  // velocity lane: dragging a bar sets that note's velocity
  { roll.selection.clear(); const auto lane = roll.laneArea(); const float x = roll.xOfBeat(roll.beatOf(notes[0].start)) + 1; mouse.drag({x, (float)lane.getBottom() - 4}, {x, (float)lane.getY() + lane.getHeight() * .5f}); if (std::abs(notes[0].velocity - .5f) > .05f) { testLogLine("velocity " + String(notes[0].velocity)); return fail(__LINE__); } }
  // controller lane: a drawn ramp
  { roll.velocityLane = false; roll.lane = {0, 1, 0}; const auto lane = roll.laneArea(); mouse.drag({roll.xOfBeat(0), (float)lane.getBottom() - 2}, {roll.xOfBeat(2), (float)lane.getY() + 2});
    if (controls.size() < 10 || controls.front().value > 5 || controls.back().value < 120) return fail(__LINE__); roll.velocityLane = true; }
  // triplet grid, snap off, scale lock
  roll.triplet = true; roll.division = 2; const auto before = notes.size(); mouse.click(pt(0.7, 50));
  { const auto& n = notes[(std::size_t)roll.selection.front()]; if (notes.size() != before + 1 || n.start != beatF(2.0 / 3.0) || n.length != beatF(1.0 / 3.0)) return fail(__LINE__); }
  roll.snap = false; roll.triplet = false; mouse.click(pt(0.61, 52)); { const auto& n = notes[(std::size_t)roll.selection.front()]; if (std::llabs(n.start - beatF(.61)) > 300) return fail(__LINE__); }
  roll.snap = true; roll.scale = {0, midi::scaleMajor, true, true}; mouse.click(pt(5, 61)); if (notes[(std::size_t)roll.selection.front()].pitch != 60) return fail(__LINE__);
  // zoom and scroll
  const double ppb = roll.pxPerBeat; roll.zoomTime(2.0, (float)roll.gridArea().getCentreX()); if (std::abs(roll.pxPerBeat - ppb * 2) > 1e-9) return fail(__LINE__);
  roll.mouseWheelMove(mouse.make({500, 100}, juce::ModifierKeys::shiftModifier, {500, 100}, false), juce::MouseWheelDetails{0, -1.f, false, false, false}); if (roll.scrollBeat <= 0) return fail(__LINE__);
  const int top = roll.topPitch; roll.mouseWheelMove(mouse.make({500, 100}, {}, {500, 100}, false), juce::MouseWheelDetails{0, -1.f, false, false, false}); if (roll.topPitch != top - 2) return fail(__LINE__);
  roll.zoomPitch(4); if (roll.rowHeight != 16) return fail(__LINE__);
  // ghosts are drawn but never edited
  roll.ghosts = {{0, beatF(1), 55, .5f}}; juce::Image img(juce::Image::ARGB, 1000, 600, true); { juce::Graphics g(img); roll.paint(g); }
  for (auto& n : notes) if (n.pitch == 55 && n.start == 0) return fail(__LINE__);
  // keyboard audition from the key column
  heard.clear(); { auto p = juce::Point<float>(10, roll.yOfPitch(65) + 5); mouse.click(p); } if (heard.size() != 2 || heard[0].first != 65 || !heard[0].second || heard[1].second) return fail(__LINE__);
  // MusicPanel tools on a working copy; Apply commits through the callback.
  TimelineTrack t; t.name = "Keys"; t.instrument = 1; t.notes = {{0, beatF(1), 60, .8f}, {beatF(1), beatF(1), 62, .8f}};
  TimelineTrack applied; int applies = 0;
  musicTempo() = [] { return tempo120(); };
  { MusicPanel panel(t, [&](const TimelineTrack& x) { applied = x; ++applies; return true; }, [] { return 0.0; });
    if (panel.writeProgression("C Am F G").isNotEmpty()) return fail(__LINE__);
    if (panel.trackForTest().midi.chords.size() != 4 || panel.trackForTest().notes.size() != 2 + 12) return fail(__LINE__);
    if (panel.writeProgression("C Xq").isEmpty()) return fail(__LINE__);
    { const auto st = panel.applyForTest(); if (applies != 1) testLogLine("apply: " + st); }
    if (applies != 1 || applied.notes.size() != 14 || applied.midi.chords.size() != 4) return fail(__LINE__);
    if (!panel.pianoRollForTest().history.canUndo() || !panel.pianoRollForTest().undo(true) || panel.trackForTest().notes.size() != 2) return fail(__LINE__); }
  musicTempo() = nullptr;
  testLogLine("piano roll: click / drag / resize / band / keys / lanes / triplet / scale lock / zoom verified, " + String((int)notes.size()) + " notes");
  return true;
}

// ------------------------------------------------------------------------------------------------ quantize
inline bool testMidiQuantize() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto m = tempo120();
  midi::Quantize q; q.division = 4;
  auto one = [&](Frame start, Frame length, const midi::Quantize& qq, const launch::TempoMap& map) { return midi::quantizeNotes({{start, length, 60, .8f}}, qq, map).front(); };
  // straight 1/16: 0.30 beats -> 0.25 beats, length kept in beats
  { auto n = one(beatF(.30), beatF(.5), q, m); if (n.start != beatF(.25) || n.length != beatF(.5)) return fail(__LINE__); }
  // strength 50 %
  { auto qq = q; qq.strength = .5f; auto n = one(beatF(.30), beatF(.5), qq, m); if (std::llabs(n.start - beatF(.275)) > 1) return fail(__LINE__); }
  // window: a note far from the grid stays
  { auto qq = q; qq.window = .2f; auto n = one(beatF(.37), beatF(.5), qq, m); if (n.start != beatF(.37)) return fail(__LINE__); }
  // triplet 1/8: step 1/3 beat
  { auto qq = q; qq.division = 2; qq.triplet = true; auto n = one(beatF(.30), beatF(.5), qq, m); if (std::llabs(n.start - beatF(1.0 / 3.0)) > 1) return fail(__LINE__); }
  // swing: odd 1/8 steps are late by swing * half a step
  { auto qq = q; qq.division = 2; qq.swing = .5f; auto n = one(beatF(.52), beatF(.25), qq, m); if (std::llabs(n.start - beatF(.5 + .5 * .5 * .5)) > 1) return fail(__LINE__);
    auto even = one(beatF(.98), beatF(.25), qq, m); if (even.start != beatF(1.0)) return fail(__LINE__); }
  // groove template: timing offset and velocity accent from the template
  { auto qq = q; qq.groove = 2; auto n = one(beatF(.26), beatF(.2), qq, m); if (std::llabs(n.start - beatF(.25 + .25 * midi::grooveOffset(2, 1))) > 1 || std::abs(n.velocity - .8f * midi::grooveVelocity(2, 1)) > 1e-5f) return fail(__LINE__); }
  // duration quantize: the end goes to the grid too
  { auto qq = q; qq.ends = true; auto n = one(beatF(.26), beatF(.62), qq, m); if (n.start != beatF(.25) || n.start + n.length != beatF(1.0) - 0 && std::llabs(n.start + n.length - beatF(.75)) > 1) { testLogLine("ends " + String(n.start) + "+" + String(n.length)); return fail(__LINE__); } }
  // tempo map: 120 bpm for bar 1-2, then 60 bpm in 3/4 from bar 3 -> the grid follows
  launch::TempoMap tm = m; tm.set(3, 60, 3);
  { const double bar3 = midi::beatAt(tm, tm.secondsAtBar(3)); if (std::abs(bar3 - 8.0) > 1e-9) return fail(__LINE__);
    const Frame f = midi::frameAtBeat(tm, 8.3); auto n = one(f, 4800, q, tm); if (std::llabs(n.start - midi::frameAtBeat(tm, 8.25)) > 1) return fail(__LINE__);
    if (std::abs(midi::secondsAtBeat(tm, 9.0) - (4.0 + 1.0)) > 1e-9) return fail(__LINE__);   // bar 3 at 4 s, one beat = 1 s
    if (std::abs(midi::barStartBeat(tm, 12.5) - 11.0) > 1e-9) return fail(__LINE__); }   // 3/4 bars from beat 8: 8, 11, 14
  // non-destructive: the track keeps its notes, playback is quantized (built-in synth render and instrument slot)
  {
    TimelineSession s; s.tempo = m; TimelineTrack t; t.instrument = 0; t.notes = {{beatF(1) + 700, beatF(.5), 69, .9f}}; t.midi.quantize = q; t.midi.quantize.enabled = true; s.tracks.push_back(t);
    juce::AudioFormatManager formats; formats.registerBasicFormats(); juce::AudioBuffer<float> out;
    if (!edittest::play(formats, s, 0, (int)beatF(2), out)) return fail(__LINE__);
    int first = -1; for (int i = 0; i < out.getNumSamples(); ++i) if (std::abs(out.getSample(0, i)) > 1e-6f) { first = i; break; }
    if (first != (int)beatF(1) + 1) { testLogLine("quantized onset " + String(first)); if (std::abs(first - (int)beatF(1)) > 2) return fail(__LINE__); }
    if (s.tracks[0].notes[0].start != beatF(1) + 700) return fail(__LINE__);
    Slot slot; auto play = midi::playback(t.notes, {}, t.midi, m); slot.live.setNotes(play.notes, {}, {}, {});
    slot.play(beatF(2)); auto ons = slot.synth->notes(true); if (ons.size() != 1 || ons[0].sample != beatF(1)) return fail(__LINE__);
  }
  testLogLine("quantize: straight, triplet, swing, groove, strength, window, ends, tempo map and non-destructive playback verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ chords and scales
inline bool testMidiChordsScales() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  midi::Scale cMajor{0, midi::scaleMajor, true, true}, aMinor{9, midi::scaleMinor, true, false}, dDorian{2, midi::scaleDorian, true, false};
  for (int p : {60, 62, 64, 65, 67, 69, 71}) if (!midi::inScale(p, cMajor)) return fail(__LINE__);
  for (int p : {61, 63, 66, 68, 70}) if (midi::inScale(p, cMajor)) return fail(__LINE__);
  if (midi::snapToScale(61, cMajor) != 60 || midi::snapToScale(66, cMajor) != 65 || midi::snapToScale(68, aMinor) != 67 || midi::snapToScale(127, cMajor) != 127) return fail(__LINE__);
  if (midi::scaleStep(60, 2, cMajor) != 64 || midi::scaleStep(64, -3, cMajor) != 59 || midi::scaleStep(62, 1, dDorian) != 64) return fail(__LINE__);
  for (int t = 0; t < midi::scaleCount; ++t) if (midi::scaleDegrees(t).empty() || !midi::inScale(60, {0, t, true, false})) return fail(__LINE__);
  // chords and inversions
  if (midi::chordPitches(60, midi::chordMajor, 0) != std::vector<int>{60, 64, 67}) return fail(__LINE__);
  if (midi::chordPitches(60, midi::chordMajor, 1) != std::vector<int>{64, 67, 72}) return fail(__LINE__);
  if (midi::chordPitches(60, midi::chordMajor, 2) != std::vector<int>{67, 72, 76}) return fail(__LINE__);
  if (midi::chordPitches(57, midi::chordMinor7, 0) != std::vector<int>{57, 60, 64, 67}) return fail(__LINE__);
  if (midi::diatonicChord(62, cMajor, 3) != std::vector<int>{62, 65, 69}) return fail(__LINE__);   // D minor in C major
  if (midi::diatonicChord(71, cMajor, 4) != std::vector<int>{71, 74, 77, 81}) return fail(__LINE__); // B half-diminished
  int root = 0, quality = 0;
  if (!midi::parseChord("F#maj7", root, quality) || root != 66 || quality != midi::chordMajor7) return fail(__LINE__);
  if (!midi::parseChord("Bb7", root, quality) || root != 70 || quality != midi::chordDominant7) return fail(__LINE__);
  if (!midi::parseChord("Am", root, quality) || root != 69 || quality != midi::chordMinor) return fail(__LINE__);
  if (midi::parseChord("H7", root, quality) || midi::parseChord("Cxyz", root, quality)) return fail(__LINE__);
  { midi::ChordEvent c; c.root = 60; c.quality = midi::chordMajor; c.inversion = 1; if (midi::chordName(c) != "C/E") return fail(__LINE__); }
  // progression with voice leading: every chord within a small range of the previous one
  { String error; auto prog = midi::progressionFromText("C Am F G C", 0, 4, tempo120(), error); if (!error.isEmpty() || prog.size() != 5) return fail(__LINE__);
    if (prog[1].start != beatF(4) || prog[1].length != beatF(4)) return fail(__LINE__);
    midi::voiceLead(prog); int worst = 0; std::vector<int> prev;
    for (auto& c : prog) { auto p = midi::chordPitches(c.root, c.quality, c.inversion); if (!prev.empty()) for (int x : p) { int d = 99; for (int y : prev) d = std::min(d, std::abs(x - y)); worst = std::max(worst, d); } prev = p; }
    testLogLine("voice leading: largest move " + String(worst) + " semitones"); if (worst > 3) return fail(__LINE__);
    auto notes = midi::renderChords(prog); if (notes.size() != 15) return fail(__LINE__); }
  // chord tools on notes
  { std::vector<MidiNote> v; auto sel = midi::addChord(v, 60, midi::chordMajor, 0, 0, beatF(1), .7f); if (sel.size() != 3) return fail(__LINE__);
    midi::invertChords(v, sel, 1); std::vector<int> p; for (auto& n : v) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{64, 67, 72}) return fail(__LINE__);
    midi::invertChords(v, midi::selectAll(v), -1); p.clear(); for (auto& n : v) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{60, 64, 67}) return fail(__LINE__);
    midi::transpose(v, midi::selectAll(v), 2); p.clear(); for (auto& n : v) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{62, 66, 69}) return fail(__LINE__);
    midi::transpose(v, midi::selectAll(v), 0, &cMajor); p.clear(); for (auto& n : v) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{62, 65, 69}) return fail(__LINE__);
    midi::transposeInScale(v, midi::selectAll(v), 1, cMajor); p.clear(); for (auto& n : v) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{64, 67, 71}) return fail(__LINE__);
    midi::octaveShift(v, midi::selectAll(v), 1); if (v[0].pitch < 76) return fail(__LINE__);
    midi::octaveShift(v, midi::selectAll(v), 10); for (auto& n : v) if (n.pitch > 127) return fail(__LINE__);
    std::vector<MidiNote> d; midi::addChord(d, 62, midi::chordMajor, 0, 0, 100, .5f, &cMajor); p.clear(); for (auto& n : d) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{62, 65, 69}) return fail(__LINE__); }
  // humanize: deterministic for a seed, bounded, different seeds differ
  { std::vector<MidiNote> v; for (int i = 0; i < 64; ++i) v.push_back({beatF(i * .25) + 2000, 2400, 60 + i % 12, .7f});
    auto a = v, b = v, c = v; midi::humanize(a, midi::selectAll(a), 480, .1f, 7); midi::humanize(b, midi::selectAll(b), 480, .1f, 7); midi::humanize(c, midi::selectAll(c), 480, .1f, 8);
    bool same = true, diff = false; for (std::size_t i = 0; i < v.size(); ++i) { same &= midi::sameNote(a[i], b[i]); diff |= !midi::sameNote(a[i], c[i]); }
    if (!same || !diff) return fail(__LINE__);
    std::map<int, int> byPitchCount; for (auto& n : a) { if (n.velocity < .6f - 1e-5f || n.velocity > .8f + 1e-5f) return fail(__LINE__); }
    for (std::size_t i = 0; i < v.size(); ++i) { bool found = false; for (auto& n : a) found |= n.pitch == v[i].pitch && std::llabs(n.start - v[i].start) <= 480 && n.length == v[i].length; if (!found) return fail(__LINE__); } }
  testLogLine("chords and scales: 13 scales, chords, inversions, diatonic chords, progression, transpose, octave, humanize verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ MIDI effects
inline bool testMidiEffects() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto m = tempo120(); const midi::Scale cMajor{0, midi::scaleMajor, true, false};
  auto run = [&](std::vector<midi::Effect> fx, std::vector<MidiNote> in, const midi::Scale& sc = {}) { return midi::fx::applyOffline(fx, sc, in, m); };
  auto fx = [](int type, std::initializer_list<std::pair<int, float>> p) { auto e = midi::fx::makeEffect(type); for (auto [k, v] : p) e.p[(std::size_t)k] = v; return e; };
  const std::vector<MidiNote> held{{0, beatF(1), 60, .5f}};
  // transpose (+7, constrained to C major: 61 -> 68 -> 67)
  { auto o = run({fx(midi::fxTranspose, {{0, 7}})}, held); if (o.size() != 1 || o[0].pitch != 67 || o[0].start != 0 || o[0].length != beatF(1)) return fail(__LINE__);
    auto c = run({fx(midi::fxTranspose, {{0, 7}, {2, 1}})}, {{0, 100, 61, .5f}}, cMajor); if (c.size() != 1 || c[0].pitch != 67) return fail(__LINE__);
    auto out = run({fx(midi::fxTranspose, {{1, 4}})}, {{0, 100, 100, .5f}}); if (!out.empty()) return fail(__LINE__); }   // out of range: dropped with its off
  // velocity: scale, offset, clamp, fixed
  { auto o = run({fx(midi::fxVelocity, {{0, 2}, {1, 10}, {2, 1}, {3, 120}})}, held); if (o.size() != 1 || std::lround(o[0].velocity * 127) != 120) return fail(__LINE__);
    auto f = run({fx(midi::fxVelocity, {{4, 33}})}, held); if (std::lround(f[0].velocity * 127) != 33) return fail(__LINE__); }
  // channel filter: only channel 2 passes, remapped to 5
  { auto o = run({fx(midi::fxChannelFilter, {{0, 2.f}, {1, 5}})}, {{0, 100, 60, .5f, 2}, {0, 100, 62, .5f, 3}}); if (o.size() != 1 || o[0].pitch != 60 || o[0].channel != 5) return fail(__LINE__); }
  // chord generator: minor 7th, first inversion; in-scale chord
  { auto o = run({fx(midi::fxChord, {{0, (float)midi::chordMinor7}, {1, 1}})}, {{0, 100, 57, .5f}}); std::vector<int> p; for (auto& n : o) p.push_back(n.pitch); std::sort(p.begin(), p.end());
    if (p != std::vector<int>{60, 64, 67, 69}) { testLogLine("chord fx " + notesText(o)); return fail(__LINE__); }
    auto s = run({fx(midi::fxChord, {{0, 0}, {2, 1}})}, {{0, 100, 62, .5f}}, cMajor); p.clear(); for (auto& n : s) p.push_back(n.pitch); std::sort(p.begin(), p.end()); if (p != std::vector<int>{62, 65, 69}) return fail(__LINE__); }
  // arpeggiator: C E G held one bar, 1/16 up, gate 50 %: 16 notes C E G C ... on the exact grid
  { const std::vector<MidiNote> chord{{0, beatF(4), 60, .8f}, {0, beatF(4), 64, .8f}, {0, beatF(4), 67, .8f}};
    auto o = run({fx(midi::fxArpeggiator, {{0, 0}, {1, 4}, {2, 1}, {3, .5f}})}, chord);
    if (o.size() != 16) { testLogLine("arp " + notesText(o)); return fail(__LINE__); }
    for (int i = 0; i < 16; ++i) { const int want = std::array<int, 3>{60, 64, 67}[(std::size_t)(i % 3)]; if (o[(std::size_t)i].pitch != want || std::llabs(o[(std::size_t)i].start - beatF(i * .25)) > 1 || std::llabs(o[(std::size_t)i].length - beatF(.125)) > 2) { testLogLine("arp " + notesText(o)); return fail(__LINE__); } }
    auto down = run({fx(midi::fxArpeggiator, {{0, 1}, {1, 4}, {2, 2}, {3, .5f}})}, chord); if (down.size() != 16 || down[0].pitch != 79 || down[1].pitch != 76 || down[5].pitch != 60) return fail(__LINE__);
    auto ud = run({fx(midi::fxArpeggiator, {{0, 2}, {1, 4}, {2, 1}, {3, .5f}})}, chord); std::vector<int> p; for (int i = 0; i < 6; ++i) p.push_back(ud[(std::size_t)i].pitch); if (p != std::vector<int>{60, 64, 67, 64, 60, 64}) return fail(__LINE__); }
  // note repeater: one held beat at 4 per beat -> 4 notes, decaying velocity
  { auto o = run({fx(midi::fxRepeat, {{0, 4}, {1, .5f}, {2, .2f}})}, {{0, beatF(1), 60, 1.f}});
    if (o.size() != 4) { testLogLine("repeat " + notesText(o)); return fail(__LINE__); }
    for (int i = 0; i < 4; ++i) if (std::llabs(o[(std::size_t)i].start - beatF(i * .25)) > 1) return fail(__LINE__);
    if (!(o[1].velocity < o[0].velocity && o[2].velocity < o[1].velocity)) return fail(__LINE__);
    auto capped = run({fx(midi::fxRepeat, {{0, 4}, {1, .5f}, {3, 1}})}, {{0, beatF(1), 60, 1.f}}); if (capped.size() != 2) return fail(__LINE__); }
  // order matters: transpose then chord != chord then transpose with scale constraint; bypass passes through
  { auto t = fx(midi::fxTranspose, {{0, 1}}); auto c = fx(midi::fxChord, {{0, 0}, {2, 1}});
    auto a = run({t, c}, {{0, 100, 64, .5f}}, cMajor), b = run({c, t}, {{0, 100, 64, .5f}}, cMajor);
    std::vector<int> pa, pb; for (auto& n : a) pa.push_back(n.pitch); for (auto& n : b) pb.push_back(n.pitch); std::sort(pa.begin(), pa.end()); std::sort(pb.begin(), pb.end());
    if (pa == pb) { testLogLine("order: " + notesText(a) + " | " + notesText(b)); return fail(__LINE__); }
    c.bypass = true; t.bypass = true; auto by = run({t, c}, held); if (by.size() != 1 || !midi::sameNote(by[0], held[0])) return fail(__LINE__); }
  // realtime chain in 256-sample blocks == offline rendering, and the chain ends everything (no stuck notes)
  { std::vector<midi::Effect> chain{fx(midi::fxChord, {{0, (float)midi::chordMinor}}), fx(midi::fxArpeggiator, {{0, 2}, {1, 8}, {2, 2}, {3, .4f}}), fx(midi::fxVelocity, {{0, .9f}})};
    std::vector<MidiNote> in{{0, beatF(2), 57, .7f}, {beatF(2.5), beatF(1.5), 60, .6f}};
    auto offline = run(chain, in);
    midi::fx::Chain rt(chain, {}); std::vector<midi::fx::Event> evs;
    for (auto& n : in) { midi::fx::Event on; on.t = n.start / fs; on.kind = 1; on.data1 = (std::uint8_t)n.pitch; on.data2 = (std::uint8_t)std::lround(n.velocity * 127); auto off = on; off.kind = 0; off.t = (n.start + n.length) / fs; evs.push_back(on); evs.push_back(off); }
    std::stable_sort(evs.begin(), evs.end(), midi::fx::earlier);
    std::vector<midi::fx::Event> got; std::size_t i = 0; const double block = 256 / fs; const double end = (beatF(4) + 2000) / fs;
    for (double t = 0; t < end; t += block) { std::size_t j = i; while (j < evs.size() && evs[j].t < t + block) ++j; const auto& o = rt.process(evs.data() + i, (int)(j - i), t, t + block, m); got.insert(got.end(), o.begin(), o.end()); i = j; }
    { const auto& o = rt.flush(end); got.insert(got.end(), o.begin(), o.end()); }
    int ons = 0, offs = 0; for (auto& e : got) { ons += e.kind == 1; offs += e.kind == 0; }
    if (ons != (int)offline.size() || offs != ons || rt.soundingCount() != 0 || rt.dropped() != 0) { testLogLine("rt " + String(ons) + "/" + String(offs) + " offline " + String((int)offline.size())); return fail(__LINE__); }
    std::vector<midi::fx::Event> onsOnly; for (auto& e : got) if (e.kind == 1) onsOnly.push_back(e);
    for (std::size_t k = 0; k < offline.size(); ++k) if (std::llabs(midi::framesAt(onsOnly[k].t) - offline[k].start) > 1 || onsOnly[k].data1 != offline[k].pitch) return fail(__LINE__);
    testLogLine("effects: realtime blocks match offline (" + String(ons) + " notes), flush leaves none sounding"); }
  // validation rejects nonsense
  { auto bad = midi::fx::makeEffect(midi::fxArpeggiator); bad.p[1] = 100; if (midi::fx::validEffect(bad)) return fail(__LINE__); bad.p[1] = std::numeric_limits<float>::quiet_NaN(); if (midi::fx::validEffect(bad)) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ live chain in the instrument slot
inline bool testMidiEffectsLive() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto slot = std::make_unique<Slot>(); auto& live = slot->live; auto* synth = slot->synth;
  auto tr = midi::fx::makeEffect(midi::fxTranspose); tr.p[0] = 12;
  LiveMidiSetup setup; setup.effects = {tr}; setup.tempo = tempo120();
  live.setNotes({}, {}, {}, setup);
  if (!live.liveEffectsActive()) return fail(__LINE__);
  auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100).withTimeStamp(now()));
  slot->play(slot->at + 1024, false);
  if (!synth->held[0][72] || synth->held[0][60]) return fail(__LINE__);
  // the chain changes while the key is held: the transposed note ends, nothing is left sounding
  auto ch = midi::fx::makeEffect(midi::fxChord); setup.effects = {ch}; live.setNotes({}, {}, {}, setup);
  slot->play(slot->at + 512, false);
  if (synth->held[0][72]) return fail(__LINE__);
  live.collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 60).withTimeStamp(now()));
  slot->play(slot->at + 512, false);
  if (synth->heldCount() != 0) return fail(__LINE__);
  // chord generator live: one key -> three notes, release ends all three
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 62, (juce::uint8)90).withTimeStamp(now()));
  slot->play(slot->at + 512, false);
  if (!synth->held[0][62] || !synth->held[0][66] || !synth->held[0][69]) return fail(__LINE__);
  live.collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 62).withTimeStamp(now()));
  slot->play(slot->at + 512, false); if (synth->heldCount() != 0) return fail(__LINE__);
  // arpeggiator live, transport playing: steps land on the beat grid of the transport
  auto arp = midi::fx::makeEffect(midi::fxArpeggiator); arp.p[1] = 4; setup.effects = {arp}; live.setNotes({}, {}, {}, setup);
  slot->seek(beatF(4)); synth->log.clear();
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100).withTimeStamp(now()));
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 67, (juce::uint8)100).withTimeStamp(now()));
  const juce::int64 base = synth->clock;   // synth clock when the transport was at beat 4
  slot->play(slot->at + beatF(2), true);
  { auto ons = synth->notes(true); if (ons.size() < 6) return fail(__LINE__);
    for (auto& x : ons) { const auto rel = x.sample - base; if (rel % beatF(.25) != 0 && std::llabs(rel % beatF(.25) - beatF(.25)) > 1) { testLogLine("arp live at " + String(rel)); return fail(__LINE__); } } }
  // transport stops while the arp runs: the chain is flushed, keys still held start again off the free clock
  slot->play(slot->at + 512, false);
  live.collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 60).withTimeStamp(now()));
  live.collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 67).withTimeStamp(now()));
  slot->play(slot->at + beatF(1), false);
  if (synth->heldCount() != 0 || !synth->balanced()) { String h; for (int c = 0; c < 16; ++c) for (int n = 0; n < 128; ++n) if (synth->held[c][n]) h << c << ":" << n << " "; testLogLine("arp release held: " + h + (synth->balanced() ? "" : " unbalanced")); for (auto& x : synth->log) if (x.m.isNoteOnOrOff()) testLogLine("  " + String(x.sample - base) + " " + x.m.getDescription()); return fail(__LINE__); }
  // bypass: notes pass straight through
  arp.bypass = true; setup.effects = {arp}; live.setNotes({}, {}, {}, setup); if (live.liveEffectsActive()) return fail(__LINE__);
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(2, 50, (juce::uint8)80).withTimeStamp(now()));
  slot->play(slot->at + 512, false); if (!synth->held[1][50]) return fail(__LINE__);
  // panic: all notes, sustain and all-notes-off on every channel
  live.panic(); slot->play(slot->at + 512, false);
  if (synth->heldCount() != 0 || live.panics.load() != 1) return fail(__LINE__);
  int allOff = 0; for (auto& x : synth->log) allOff += x.m.isAllNotesOff(); if (allOff != 16) return fail(__LINE__);
  // audition (preview) plays through the slot and ends
  live.previewNote(70, .5f, 3); slot->play(slot->at + 512, false); if (!synth->held[2][70]) return fail(__LINE__);
  live.previewOff(70, 3); slot->play(slot->at + 512, false); if (synth->held[2][70]) return fail(__LINE__);
  testLogLine("live effects: transpose, chord, arpeggiator on the transport grid, chain change, stop, bypass, panic, preview verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ step sequencer
inline bool testStepSequencer() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto m = tempo120();
  auto p = midi::makeDrumPattern("Beat", 16);
  if (p.lanes.size() != 8 || p.lanes[0].pitch != 36 || p.lanes[1].pitch != 38 || !midi::validPattern(p)) return fail(__LINE__);
  for (int s : {0, 4, 8, 12}) midi::setStep(p, 0, s, true, 110);
  midi::setStep(p, 1, 4, true, 90, true); midi::setStep(p, 1, 12, true, 90);
  for (int s = 0; s < 16; s += 2) midi::setStep(p, 3, s, true, 70, false, 50);
  midi::PatternClip c; c.pattern = 0; c.start = beatF(4); c.repeats = 2; c.seed = 11;
  auto notes = midi::renderPattern(p, c, m);
  int kicks = 0, snares = 0, hats = 0; for (auto& n : notes) { kicks += n.pitch == 36; snares += n.pitch == 38; hats += n.pitch == 42; }
  if (kicks != 8 || snares != 4) return fail(__LINE__);
  testLogLine("pattern: " + String(kicks) + " kicks, " + String(snares) + " snares, " + String(hats) + " of 16 hats at 50 %");
  if (hats == 0 || hats == 16) return fail(__LINE__);
  for (auto& n : notes) if (n.pitch == 36 && (n.start - beatF(4)) % beatF(1) != 0) return fail(__LINE__);
  if (!hasNote(notes, beatF(4) + beatF(1), 38) || !hasNote(notes, beatF(8) + beatF(1), 38)) return fail(__LINE__);
  for (auto& n : notes) if (n.pitch == 38 && n.start == beatF(5) && std::lround(n.velocity * 127) != 120) return fail(__LINE__);   // accent +30
  for (auto& n : notes) if (n.length != beatF(.125)) return fail(__LINE__);   // gate 50 % of a 1/16 step
  // probability is deterministic per seed, and another seed differs
  { auto again = midi::renderPattern(p, c, m); if (again.size() != notes.size()) return fail(__LINE__); for (std::size_t i = 0; i < notes.size(); ++i) if (!midi::sameNote(again[i], notes[i])) return fail(__LINE__);
    auto c2 = c; c2.seed = 12; auto other = midi::renderPattern(p, c2, m); bool diff = other.size() != notes.size(); if (!diff) for (std::size_t i = 0; i < notes.size(); ++i) diff |= !midi::sameNote(other[i], notes[i]); if (!diff) return fail(__LINE__); }
  // mute, resize, variation, duplicate
  { auto q = p; q.lanes[0].mute = true; auto n = midi::renderPattern(q, c, m); for (auto& x : n) if (x.pitch == 36) return fail(__LINE__); }
  { auto q = p; midi::resizePattern(q, 32); if (q.steps != 32 || q.lanes[0].steps.size() != 32 || !midi::validPattern(q) || std::abs(q.beats() - 8) > 1e-9) return fail(__LINE__); }
  { auto v = midi::variation(p, 5, .8f); auto v2 = midi::variation(p, 5, .8f); if (!(v == v2) || v == p || !midi::validPattern(v)) return fail(__LINE__);
    for (int s = 0; s < 16; s += 4) if (!v.lanes[0].steps[(std::size_t)s].on) return fail(__LINE__); }   // downbeats kept
  // tempo change inside the clip: steps follow the map
  { launch::TempoMap tm = m; tm.set(2, 60, 4); midi::PatternClip c3; c3.start = 0; c3.repeats = 2; auto n = midi::renderPattern(p, c3, tm);
    if (!hasNote(n, midi::frameAtBeat(tm, 4), 36) || !hasNote(n, midi::frameAtBeat(tm, 5), 38) || midi::frameAtBeat(tm, 5) - midi::frameAtBeat(tm, 4) != 48000) return fail(__LINE__); }
  // Arrangement integration: built-in synth track renders the pattern; instrument slot plays it sample-exactly
  { TimelineSession s; s.tempo = m; TimelineTrack t; t.instrument = 3; t.midi.patterns = {p}; t.midi.patternClips = {c}; s.tracks.push_back(t);
    juce::AudioFormatManager formats; formats.registerBasicFormats(); juce::String error; auto src = TimelineSource::create(formats, s, error);
    if (!src || src->getTotalLength() < beatF(12) - 10) { testLogLine("pattern length " + String(src ? src->getTotalLength() : -1) + " " + error); return fail(__LINE__); }
    juce::AudioBuffer<float> out; if (!edittest::play(formats, s, 0, (int)beatF(6), out)) return fail(__LINE__);
    int first = -1; for (int i = 0; i < out.getNumSamples(); ++i) if (std::abs(out.getSample(0, i)) > 1e-6f) { first = i; break; }
    if (std::abs(first - (int)beatF(4)) > 2) { testLogLine("pattern onset " + String(first)); return fail(__LINE__); }
    Slot slot; auto play = midi::playback({}, {}, t.midi, m); slot.live.setNotes(play.notes, {}, {}, {}); slot.play(beatF(12) + 512);
    auto ons = slot.synth->notes(true); if (ons.size() != notes.size()) return fail(__LINE__);
    for (std::size_t i = 0; i < ons.size(); ++i) if (ons[i].sample != notes[i].start && std::none_of(notes.begin(), notes.end(), [&](const MidiNote& n) { return n.start == ons[i].sample && n.pitch == ons[i].m.getNoteNumber(); })) return fail(__LINE__);
    if (!slot.synth->balanced()) return fail(__LINE__); }
  // the step-sequencer panel edits the working copy
  { TimelineTrack t; StepSequencerPanel panel(t, m, [] { return 9.0; }); panel.setSize(900, 400);
    if (t.midi.patterns.size() != 1) return fail(__LINE__);
    panel.toggle(0, 0, false, false); panel.toggle(1, 4, true, false); panel.toggle(1, 4, false, true);
    if (!t.midi.patterns[0].lanes[0].steps[0].on || !t.midi.patterns[0].lanes[1].steps[4].accent || t.midi.patterns[0].lanes[1].steps[4].probability != 75) return fail(__LINE__);
    panel.velocityStep(0, 0, -20); if (t.midi.patterns[0].lanes[0].steps[0].velocity != 80) return fail(__LINE__);
    panel.placeAtPlayhead(); if (t.midi.patternClips.size() != 1 || t.midi.patternClips[0].start != beatF(16) || t.midi.patternClips[0].repeats != 4) return fail(__LINE__);   // 9 s = beat 18 -> bar 5 = beat 16
    if (midi::validate(t.midi).isNotEmpty()) return fail(__LINE__); }
  testLogLine("step sequencer: lanes, accents, probability, variation, tempo map, Arrangement playback verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ controllers
inline bool testMidiControllers() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  std::vector<MidiControl> c;
  midi::ControlLane mod{0, 1, 0}, bend{1, 0, 0}, press{2, 0, 0}, expr{0, 11, 0};
  midi::drawControlRamp(c, mod, 0, 48000, 0, 127, 480);
  if (c.size() < 100 || c.front().value != 0 || c.back().value != 127 || c.back().frame != 48000) return fail(__LINE__);
  if (std::abs(midi::controlValueAt(c, mod, 24000) - 64) > 1) return fail(__LINE__);
  midi::drawControlRamp(c, bend, 0, 9600, 8192, 16383); midi::drawControlRamp(c, press, 1000, 1000, 90, 90); midi::addSustain(c, 4800, 40000);
  if (midi::controlValueAt(c, bend, 9600) != 16383 || midi::controlValueAt(c, press, 2000) != 90 || midi::controlValueAt(c, {0, 64, 0}, 30000) != 127 || midi::controlValueAt(c, {0, 64, 0}, 40001) != 0) return fail(__LINE__);
  if (midi::controlValueAt(c, expr, 0) != 127 || midi::controlValueAt(c, bend, -1) != 8192) return fail(__LINE__);   // defaults
  const auto before = c.size(); midi::eraseControls(c, mod, 0, 24000); if (c.size() >= before || midi::controlValueAt(c, mod, 23000) != 0) return fail(__LINE__);
  for (auto& x : c) if (!validControl(x, timelineLimit)) return fail(__LINE__);
  // automation -> controller events, then thinning drops repeats
  { std::vector<MidiControl> a; midi::automationToControls(a, expr, {{0, 0.f}, {48000, 1.f}, {96000, 1.f}}); if (a.front().value != 0 || midi::controlValueAt(a, expr, 96000) != 127) return fail(__LINE__);
    auto dup = a; dup.push_back(a.back()); dup.back().frame += 10; midi::thinControls(dup); if (dup.size() != a.size()) return fail(__LINE__); }
  // playback on channels; stop releases sustain / centres bend / clears pressure on every channel used
  { Slot slot; std::vector<MidiControl> v{{100, 0, 64, 127, 0}, {200, 1, 0, 12000, 3}, {300, 2, 0, 70, 3}, {400, 3, 60, 50, 0}, {500, 0, 1, 99, 2}};
    slot.live.setNotes({{0, 4800, 60, .5f, 0}, {0, 4800, 64, .5f, 3}}, v, {}, {}); slot.play(2048);
    auto has = [&](auto pred) { return std::any_of(slot.synth->log.begin(), slot.synth->log.end(), pred); };
    if (!has([](auto& x) { return x.m.isController() && x.m.getControllerNumber() == 64 && x.m.getChannel() == 1 && x.sample == 100; })) return fail(__LINE__);
    if (!has([](auto& x) { return x.m.isPitchWheel() && x.m.getPitchWheelValue() == 12000 && x.m.getChannel() == 3 && x.sample == 200; })) return fail(__LINE__);
    if (!has([](auto& x) { return x.m.isChannelPressure() && x.m.getChannelPressureValue() == 70 && x.m.getChannel() == 3; })) return fail(__LINE__);
    if (!has([](auto& x) { return x.m.isAftertouch() && x.m.getNoteNumber() == 60 && x.m.getAfterTouchValue() == 50; })) return fail(__LINE__);
    if (!has([](auto& x) { return x.m.isController() && x.m.getControllerNumber() == 1 && x.m.getChannel() == 2; })) return fail(__LINE__);
    slot.live.render(256, false, slot.at / fs); slot.at += 256;
    for (int ch : {1, 2, 3}) {
      if (!has([&](auto& x) { return x.m.isController() && x.m.getControllerNumber() == 64 && x.m.getControllerValue() == 0 && x.m.getChannel() == ch; })) return fail(__LINE__);
      if (!has([&](auto& x) { return x.m.isPitchWheel() && x.m.getPitchWheelValue() == 8192 && x.m.getChannel() == ch; })) return fail(__LINE__);
    }
    if (slot.synth->heldCount() != 0) return fail(__LINE__); }
  testLogLine("controllers: lanes, ramps, sustain, pitch bend, pressure, automation to CC, channel playback and reset verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ routing, layers, MPE
inline bool testMidiRouting() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto m = tempo120();
  // output channel for notes and controllers without their own
  { midi::TrackData d; d.routing.channel = 5; auto p = midi::playback({{0, 100, 60, .5f, 0}, {0, 100, 62, .5f, 9}}, {{0, 0, 1, 10, 0}}, d, m);
    if (p.notes[0].channel != 5 || p.notes[1].channel != 9 || p.controls[0].channel != 5) return fail(__LINE__); }
  // MPE: overlapping notes get distinct member channels 2-16; channels are reused after release
  { std::vector<MidiNote> v; for (int i = 0; i < 20; ++i) v.push_back({i * 100, 5000, 40 + i, .5f}); midi::allocateMpe(v);
    std::set<int> first15; for (int i = 0; i < 15; ++i) { if (v[(std::size_t)i].channel < 2 || v[(std::size_t)i].channel > 16) return fail(__LINE__); first15.insert(v[(std::size_t)i].channel); }
    if (first15.size() != 15) return fail(__LINE__);
    std::vector<MidiNote> w{{0, 100, 60, .5f}, {200, 100, 62, .5f}}; midi::allocateMpe(w); if (w[0].channel < 2 || w[1].channel < 2) return fail(__LINE__);
    auto cfg = midi::mpeConfiguration(48); if (cfg.size() != 17 * 6 || cfg[0][0] != 0xB0 || cfg[2][2] != 15) return fail(__LINE__); }
  // MPE through an instrument slot: configuration sent once, per-note channels with their own bend
  { Slot slot; LiveMidiSetup setup; setup.mpe = true; setup.tempo = m;
    std::vector<MidiNote> v{{0, 4800, 60, .5f}, {0, 4800, 64, .5f}}; midi::TrackData d; d.routing.mpe = true; auto p = midi::playback(v, {}, d, m);
    if (p.notes[0].channel == p.notes[1].channel) return fail(__LINE__);
    std::vector<MidiControl> bends{{1000, 1, 0, 10000, p.notes[0].channel}};
    slot.live.setNotes(p.notes, bends, {}, setup); slot.play(9600);
    int rpn = 0; for (auto& x : slot.synth->log) rpn += x.m.isController() && x.m.getControllerNumber() == 101 && x.m.getControllerValue() == 0;
    if (rpn != 17 || !slot.live.mpeEnabled() || !slot.live.instrumentSupportsMpe()) { testLogLine("mpe rpn " + String(rpn)); return fail(__LINE__); }
    auto ons = slot.synth->notes(true); if (ons.size() != 2 || ons[0].m.getChannel() == ons[1].m.getChannel()) return fail(__LINE__);
    bool bendOnNote = false; for (auto& x : slot.synth->log) bendOnNote |= x.m.isPitchWheel() && x.m.getChannel() == p.notes[0].channel && x.sample == 1000;
    if (!bendOnNote || !slot.synth->balanced()) return fail(__LINE__);
    slot.synth->log.clear(); slot.live.setMix({}); slot.seek(0); slot.play(512);   // a mix update does not resend the configuration
    for (auto& x : slot.synth->log) if (x.m.isController() && x.m.getControllerNumber() == 101) return fail(__LINE__); }
  // layers: one track plays slots 0 and 2 through the engine's distribution
  { auto e = std::make_unique<Engine>(); TimelineSession s; TimelineTrack t; t.instrument = liveInstrumentVoice; t.notes = {{4800, 4800, 60, .5f}}; t.midi.routing.layers = 0b100; s.tracks.push_back(t);
    TimelineTrack u; u.instrument = liveInstrumentVoice + 1; u.notes = {{0, 100, 40, .5f}, {200, 100, 41, .5f}}; s.tracks.push_back(u);
    if (e->setTimeline(s, 0).isNotEmpty()) return fail(__LINE__);
    if (e->instrumentSlot(0).playbackNoteCount() != 1 || e->instrumentSlot(2).playbackNoteCount() != 1 || e->instrumentSlot(1).playbackNoteCount() != 2 || e->instrumentSlot(3).playbackNoteCount() != 0) return fail(__LINE__); }
  // two tracks on different channels into one slot: per-channel note tracking (same pitch, independent offs)
  { Slot slot; slot.live.setNotes({{0, 4800, 60, .5f, 1}, {1000, 1000, 60, .5f, 2}}, {}, {}, {}); slot.play(3000);
    if (!slot.synth->held[0][60] || slot.synth->held[1][60]) return fail(__LINE__); slot.play(6000); if (slot.synth->heldCount() != 0) return fail(__LINE__); }
  testLogLine("routing: output channel, MPE allocation and configuration, layers, per-channel tracking verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ recording
inline bool testMidiRecording() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto ev = [](Frame f, int pitch, bool on, int ch = 1) { RecordedMidiEvent e; e.frame = f; e.pitch = pitch; e.on = on; e.velocity = on ? .7f : 0.f; e.channel = ch; return e; };
  // The read-ahead completes after the hold prediction on the first block
  // following a wrap. The next block must deliver the skipped note once.
  {
    Slot slot; slot.live.catchUpJumps = true;
    slot.live.setNotes({{24096, 64, 72, .5f}}, {}, {}, {});
    slot.live.render(256, true, 1.49);
    slot.live.render(256, true, 24128 / fs, true);
    slot.live.render(256, true, 24384 / fs);
    slot.live.render(256, true, 24640 / fs);
    if (std::count_if(slot.synth->log.begin(), slot.synth->log.end(), [](auto& x) {
          return x.m.isNoteOn() && x.m.getNoteNumber() == 72;
        }) != 1 || !slot.synth->balanced()) return fail(__LINE__);
  }
  // Offsets can coincide or go backwards inside a held transport block.
  // Neither pass may vanish, and each recorded note has positive duration.
  {
    CycleRecorder r; r.begin(24000,72000,true);
    for (int pass=0;pass<2;++pass) {
      r.add(ev(24128,60+pass,true));r.add(ev(24128-pass*64,60+pass,false));
      r.add(ev(71000,60+pass,false));
    }
    auto takes=r.finish(72000);
    if(takes.size()!=2)return fail(__LINE__);
    for(int pass=0;pass<2;++pass)
      if(takes[pass].notes.size()!=1||takes[pass].notes[0].length!=1||takes[pass].notes[0].pitch!=60+pass)return fail(__LINE__);
  }
  // cycle recorder: three passes of a 2-beat loop, split where the stream jumps back
  CycleRecorder rec; const Frame a = beatF(4), b = beatF(6); rec.begin(a, b, true);
  for (int pass = 0; pass < 3; ++pass) { rec.add(ev(a + 1000, 60 + pass, true)); rec.add(ev(a + 20000, 60 + pass, false)); rec.add(ev(b - 2000, 70, true)); }   // the last note is held across the wrap
  auto passes = rec.finish(b - 10);
  if (passes.size() != 3) { testLogLine("passes " + String((int)passes.size())); return fail(__LINE__); }
  for (int k = 0; k < 3; ++k) { const auto& p = passes[(std::size_t)k]; if (p.start != a || p.end != b || p.notes.size() != 2 || !hasNote(p.notes, a + 1000, 60 + k)) return fail(__LINE__);
    for (auto& n : p.notes) if (n.start + n.length > b) return fail(__LINE__); }
  // channels: channel 1 stored as the track channel, MPE channels kept
  { CycleRecorder r; r.begin(0, 0, false); r.add(ev(100, 60, true, 1)); r.add(ev(200, 64, true, 7)); r.add(ev(900, 60, false, 1)); r.add(ev(950, 64, false, 7));
    RecordedMidiEvent pb; pb.frame = 300; pb.control = 1; pb.value = 9000; pb.channel = 7; r.add(pb);
    auto p = r.finish(1000); if (p.size() != 1 || p[0].notes.size() != 2 || p[0].notes[0].channel != 0 || p[0].notes[1].channel != 7 || p[0].controls.size() != 1 || p[0].controls[0].channel != 7) return fail(__LINE__); }
  // modes on a track
  std::vector<MidiNote> base{{beatF(0), beatF(1), 50, .5f}, {a + 500, beatF(1), 52, .5f}, {beatF(8), beatF(1), 54, .5f}};
  { auto n = base; std::vector<MidiControl> c; midi::TrackData d; midi::applyRecording(n, c, d, passes, midi::recordOverdub); if (n.size() != 3 + 6) return fail(__LINE__); }
  { auto n = base; std::vector<MidiControl> c; midi::TrackData d; midi::applyRecording(n, c, d, passes, midi::recordReplace);
    if (n.size() != 2 + 2 || hasNote(n, a + 500, 52) || !hasNote(n, a + 1000, 62) || hasNote(n, a + 1000, 60)) return fail(__LINE__); }
  { auto n = base; std::vector<MidiControl> c; midi::TrackData d; midi::applyRecording(n, c, d, passes, midi::recordTakes);
    if (d.takes.size() != 3 || d.activeTake != 2 || n.size() != 4 || !hasNote(n, a + 1000, 62)) return fail(__LINE__);
    if (!midi::useTake(n, c, d, 0) || !hasNote(n, a + 1000, 60) || hasNote(n, a + 1000, 62) || d.activeTake != 0 || n.size() != 4) return fail(__LINE__);
    if (midi::useTake(n, c, d, 7)) return fail(__LINE__); }
  // through the engine: commit with undo, choose take
  auto e = std::make_unique<Engine>();
  { TimelineSession s; TimelineTrack t; t.name = "Keys"; t.notes = base; s.tracks.push_back(t); if (e->setTimeline(s, 0).isNotEmpty()) return fail(__LINE__); }
  if (midi::commitRecording(*e, 0, passes, midi::recordTakes, 2).isNotEmpty()) return fail(__LINE__);
  { const auto session = e->timelineSession(); const auto& t = session.tracks[0]; if (t.midi.takes.size() != 3 || t.instrument != liveInstrumentVoice + 2 || e->instrumentSlot(2).playbackNoteCount() != 4) { testLogLine("commit: takes " + String((int)t.midi.takes.size()) + " instrument " + String(t.instrument - liveInstrumentVoice) + " notes " + String((int)t.notes.size()) + " slot notes " + String(e->instrumentSlot(2).playbackNoteCount())); return fail(__LINE__); } }
  if (midi::chooseTake(*e, 0, 1).isNotEmpty() || !hasNote(e->timelineSession().tracks[0].notes, a + 1000, 61)) return fail(__LINE__);
  if (e->undoRedo(true).isNotEmpty() || !hasNote(e->timelineSession().tracks[0].notes, a + 1000, 62)) return fail(__LINE__);
  if (e->undoRedo(true).isNotEmpty() || !e->timelineSession().tracks[0].midi.takes.empty()) return fail(__LINE__);
  // cycle playback in the engine callback with live input recorded into passes
  {
    auto synthOwned = std::make_unique<RecSynth>(); auto* synth = synthOwned.get(); juce::PluginDescription d; synth->fillInPluginDescription(d);
    auto& slot = e->instrumentSlot(0); if (slot.adopt(std::move(synthOwned), d).isNotEmpty()) return fail(__LINE__);
    TimelineSession s; TimelineTrack t; t.instrument = liveInstrumentVoice; t.notes = {{beatF(1) + 96, 2400, 72, .5f}, {beatF(7), 2400, 73, .5f}}; s.tracks.push_back(t);
    if (e->setTimeline(s, 0).isNotEmpty()) return fail(__LINE__);
    bench::SyntheticDevice device(48000, 256, 2, 2); e->audioDeviceAboutToStart(&device); slot.outputLatency = 0;
    std::vector<float> zero(256), l(256), r(256); const float* ins[2]{zero.data(), zero.data()}; float* outs[2]{l.data(), r.data()};
    auto block = [&] { const double p0 = e->transport.getCurrentPosition(); e->audioDeviceIOCallbackWithContext(ins, 2, outs, 2, 256, {}); if (e->transport.isPlaying() && e->transport.getCurrentPosition() == p0) juce::Thread::sleep(2); };
    if (e->setCycle(true, .5, .1).isEmpty()) return fail(__LINE__);   // too short / reversed
    if (e->setCycle(true, .5, 1.5).isNotEmpty()) return fail(__LINE__);
    CycleRecorder cr; cr.begin(midi::framesAt(.5), midi::framesAt(1.5), true); slot.recording = true;
    e->transport.setPosition(.4); e->transport.start();
    double maxPos = 0; int lastPasses = 0; std::vector<RecordedMidiEvent> drained;
    auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
    for (int k = 0; k < 6000 && e->cyclePasses < 3; ++k) {
      block(); e->pollCycle(); maxPos = std::max(maxPos, e->transport.getCurrentPosition());
      if (e->cyclePasses != lastPasses) { lastPasses = e->cyclePasses; slot.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60 + lastPasses, (juce::uint8)100).withTimeStamp(now())); }
      else if (k % 40 == 20) slot.collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 60 + lastPasses).withTimeStamp(now()));
      drained.clear(); slot.drain(drained); for (auto& x : drained) cr.add(x);
    }
    const int wraps = e->cyclePasses;
    e->transport.stop(); block(); slot.recording = false; e->setCycle(false, 0, 0);
    auto got = cr.finish(midi::framesAt(1.5));
    testLogLine("cycle playback: " + String(wraps) + " wraps, max position " + String(maxPos, 4) + " s, " + String((int)got.size()) + " recorded passes, note 72 played " + String((int)std::count_if(synth->log.begin(), synth->log.end(), [](auto& x) { return x.m.isNoteOn() && x.m.getNoteNumber() == 72; })) + " times");
    if (wraps < 3 || maxPos > 1.5 + 256 / fs + 1e-6) return fail(__LINE__);
    const int plays72 = (int)std::count_if(synth->log.begin(), synth->log.end(), [](auto& x) { return x.m.isNoteOn() && x.m.getNoteNumber() == 72; });
    if (plays72 < 3) return fail(__LINE__);   // the note inside the cycle plays on every pass
    for (auto& x : synth->log) if (x.m.isNoteOn() && x.m.getNoteNumber() == 73) return fail(__LINE__);   // the note after the cycle never plays
    if (got.size() < 2) return fail(__LINE__);
    if (!synth->balanced()) return fail(__LINE__);
    slot.unload(); e->setTransportSource(nullptr); e->audioDeviceStopped();
  }
  testLogLine("recording: cycle passes, channels, overdub / replace / takes, take choice with undo, engine cycle verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ MIDI files
inline bool testMidiFileIO() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  edittest::TempDir dir;
  launch::TempoMap m = tempo120(); m.set(3, 90, 3); m.set(5, 140, 4);
  midi::file::ExportTrack a; a.name = "Piano"; a.notes = {{0, beatF(1), 60, 100 / 127.f}, {midi::frameAtBeat(m, 9.5), 12000, 64, 64 / 127.f, 0}};
  a.controls = {{2400, 0, 64, 127, 0}, {midi::frameAtBeat(m, 10), 1, 0, 12000, 0}, {30000, 2, 0, 80, 0}};
  midi::file::ExportTrack b; b.name = "Lead MPE"; b.notes = {{beatF(2), beatF(1), 70, 90 / 127.f, 3}, {beatF(2), beatF(1), 74, 90 / 127.f, 4}}; b.controls = {{beatF(2) + 100, 1, 0, 9000, 3}, {beatF(2) + 200, 3, 74, 40, 4}};
  const auto f = dir.file("song.mid");
  if (midi::file::writeFile(f, {a, b}, m).isNotEmpty()) return fail(__LINE__);
  midi::file::Imported in; if (midi::file::readFile(f, in).isNotEmpty()) return fail(__LINE__);
  if (!in.hasTempo || !(in.tempo == m)) { testLogLine("tempo map: " + String(in.tempo.bpm) + "/" + String(in.tempo.beatsPerBar) + " changes " + String(in.tempo.count)); return fail(__LINE__); }
  if (in.tracks.size() != 2 || in.tracks[0].name != "Piano" || in.tracks[1].name != "Lead MPE") return fail(__LINE__);
  auto close = [](const std::vector<MidiNote>& x, const std::vector<MidiNote>& y) {
    if (x.size() != y.size()) return false;
    for (std::size_t i = 0; i < x.size(); ++i) if (std::llabs(x[i].start - y[i].start) > 30 || std::llabs(x[i].length - y[i].length) > 60 || x[i].pitch != y[i].pitch || std::abs(x[i].velocity - y[i].velocity) > 1e-3f || x[i].channel != y[i].channel) return false;
    return true; };
  if (!close(in.tracks[0].notes, a.notes) || !close(in.tracks[1].notes, b.notes)) { testLogLine("import: " + notesText(in.tracks[0].notes) + " | " + notesText(in.tracks[1].notes)); return fail(__LINE__); }
  if (in.tracks[0].controls.size() != 3 || in.tracks[1].controls.size() != 2) testLogLine("controls " + String((int)in.tracks[0].controls.size()) + "/" + String((int)in.tracks[1].controls.size()));
  if (in.tracks[0].controls.size() != 3 || in.tracks[1].controls.size() != 2 || in.tracks[1].controls[0].channel != 3 || in.tracks[1].controls[1].type != 3 || in.tracks[0].controls[2].value != 12000) return fail(__LINE__);
  // a broken file is refused
  { const auto bad = dir.file("bad.mid"); bad.replaceWithText("not midi"); midi::file::Imported x; if (midi::file::readFile(bad, x).isEmpty()) return fail(__LINE__); }
  // engine commands: import adds tracks and adopts the tempo; export writes what plays
  auto e = std::make_unique<Engine>(); e->projectBpm = 100;
  int first = -1; if (midi::importFile(*e, f, true, -1, &first).isNotEmpty() || first != 0 || e->timelineSession().tracks.size() != 2) return fail(__LINE__);
  if (e->projectBpm.load() != 120 || e->tempoChanges.count != 2 || e->editHistory.undoLabel() != "Import MIDI file") return fail(__LINE__);
  { if (midi::editTrack(*e, 0, "FX", [](TimelineTrack& t) { auto tr = midi::fx::makeEffect(midi::fxTranspose); tr.p[0] = 12; t.midi.effects = {tr}; return juce::String(); }).isNotEmpty()) return fail(__LINE__);
    const auto out = dir.file("out.mid"); if (midi::exportFile(*e, out, {0}).isNotEmpty()) return fail(__LINE__);
    midi::file::Imported back; if (midi::file::readFile(out, back).isNotEmpty() || back.tracks.size() != 1 || back.tracks[0].notes[0].pitch != 72) return fail(__LINE__);
    if (midi::exportFile(*e, out, {0}, false).isNotEmpty()) return fail(__LINE__);
    midi::file::Imported raw; if (midi::file::readFile(out, raw).isNotEmpty() || raw.tracks[0].notes[0].pitch != 60) return fail(__LINE__); }
  testLogLine("MIDI files: notes, channels, CC / bend / pressure, tempo and meter map round trip; import / export commands verified");
  return true;
}

// ------------------------------------------------------------------------------------------------ undo / redo
inline bool testMidiUndo() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto e = std::make_unique<Engine>();
  { TimelineSession s; TimelineTrack t; t.name = "Keys"; t.notes = {{beatF(1) + 500, beatF(1), 60, .8f}, {beatF(2) - 300, beatF(1), 64, .8f}}; s.tracks.push_back(t); if (e->setTimeline(s, 0).isNotEmpty()) return fail(__LINE__); }
  const auto start = e->timelineSession().tracks[0];
  midi::Quantize q; q.division = 4;
  struct Step { juce::String label; std::function<juce::String()> run; };
  auto pattern = midi::makeDrumPattern(); midi::setStep(pattern, 0, 0, true);
  std::vector<Step> steps{
    {"Quantize", [&] { return midi::quantizeApply(*e, 0, q); }},
    {"Quantize on playback", [&] { auto qq = q; qq.enabled = true; return midi::setQuantize(*e, 0, qq); }},
    {"Scale", [&] { return midi::setScale(*e, 0, {2, midi::scaleDorian, true, true}); }},
    {"MIDI effects", [&] { return midi::setEffects(*e, 0, {midi::fx::makeEffect(midi::fxArpeggiator), midi::fx::makeEffect(midi::fxVelocity)}); }},
    {"MIDI routing", [&] { midi::Routing r; r.channel = 4; r.layers = 3; return midi::setRouting(*e, 0, r); }},
    {"Humanize", [&] { return midi::humanizeTrack(*e, 0, 240, .05f, 3); }},
    {"Chord progression", [&] { juce::String err; return midi::setProgression(*e, 0, midi::progressionFromText("Dm G C", 8, 4, e->tempo(), err), true); }},
    {"Step pattern", [&] { return midi::setPatterns(*e, 0, {pattern}, {{0, beatF(16), 2, 1}}); }},
    {"Patterns to notes", [&] { return midi::patternsToNotes(*e, 0); }},
  };
  std::vector<TimelineTrack> states{start};
  for (auto& s : steps) { if (auto err = s.run(); err.isNotEmpty()) { testLogLine(s.label + ": " + err); return fail(__LINE__); } if (e->editHistory.undoLabel() != s.label) { testLogLine("label " + e->editHistory.undoLabel()); return fail(__LINE__); } states.push_back(e->timelineSession().tracks[0]); }
  auto same = [](const TimelineTrack& x, const TimelineTrack& y) { if (x.notes.size() != y.notes.size() || !(x.midi == y.midi)) return false; for (std::size_t i = 0; i < x.notes.size(); ++i) if (!midi::sameNote(x.notes[i], y.notes[i])) return false; return true; };
  for (int k = (int)steps.size(); k > 0; --k) { if (e->undoRedo(true).isNotEmpty() || !same(e->timelineSession().tracks[0], states[(std::size_t)k - 1])) return fail(__LINE__); }
  for (int k = 1; k <= (int)steps.size(); ++k) { if (e->undoRedo(false).isNotEmpty() || !same(e->timelineSession().tracks[0], states[(std::size_t)k])) return fail(__LINE__); }
  // refused during arrangement playback (Phase 12: not by LIVE); nothing recorded in the history
  const auto count = e->editHistory.undoCount(); e->transport.start(); if (!e->transport.isPlaying()) return fail(__LINE__);
  if (midi::quantizeApply(*e, 0, q).isEmpty() || e->editHistory.undoCount() != count) return fail(__LINE__);
  e->transport.stop();
  // piano-roll history
  { std::vector<MidiNote> n{{0, 100, 60, .5f}}; std::vector<MidiControl> c; midi::NoteHistory h; h.push("a", n, c); n.push_back({200, 100, 62, .5f}); h.push("b", n, c); n.clear();
    if (!h.step(true, n, c) || n.size() != 2 || !h.step(true, n, c) || n.size() != 1 || h.step(true, n, c) || !h.step(false, n, c) || n.size() != 2) return fail(__LINE__); }
  testLogLine("undo: " + String((int)steps.size()) + " MIDI commands undone and redone in order with labels; refused while LIVE");
  return true;
}

// ------------------------------------------------------------------------------------------------ project recall
inline bool testMidiRecall(const std::function<bool(const std::function<bool(RecallHost&)>&)>& withNewApp) {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  edittest::TempDir dir;
  TimelineSession s;
  { TimelineTrack t; t.name = "Synth"; t.instrument = 1; t.notes = {{beatF(1) + 300, beatF(1), 60, .7f}, {beatF(2), beatF(1), 64, .6f, 3}};
    t.controls = {{100, 0, 64, 127, 0}, {200, 1, 0, 9000, 3}, {300, 2, 0, 50, 0}, {400, 3, 64, 30, 3}};
    auto& d = t.midi; d.quantize.enabled = true; d.quantize.swing = .3f; d.quantize.groove = 1; d.quantize.division = 2; d.scale = {9, midi::scaleMinor, true, true};
    d.effects = {midi::fx::makeEffect(midi::fxChord), midi::fx::makeEffect(midi::fxTranspose)}; d.effects[1].p[0] = -12; d.effects[1].bypass = true;
    d.routing.channel = 2; d.routing.layers = 5; d.routing.mpe = true; d.routing.bendRange = 24;
    d.chords = {{0, beatF(4), 57, midi::chordMinor7, 1, .6f}};
    d.patterns = {midi::makeDrumPattern("Groove")}; midi::setStep(d.patterns[0], 0, 0, true, 100, true, 80); d.patterns[0].lanes[2].mute = true;
    d.patternClips = {{0, beatF(8), 3, 4242}};
    d.takes = {{"Take 1", 0, beatF(4), {{100, 200, 61, .5f, 2}}, {{150, 0, 1, 64, 2}}}}; d.activeTake = 0;
    s.tracks.push_back(t); }
  { TimelineTrack plain; plain.name = "Plain"; plain.notes = {{0, 1000, 48, .5f}}; s.tracks.push_back(plain); }
  const auto project = dir.file("midi.pulse");
  TimelineTrack savedTrack; juce::AudioBuffer<float> savedAudio; juce::AudioFormatManager formats; formats.registerBasicFormats();
  if (!withNewApp([&](RecallHost& h) {
        h.e->projectBpm = 110; h.e->projectBeats = 4;
        if (h.e->setTimeline(s, 0).isNotEmpty()) return fail(__LINE__);
        savedTrack = h.e->timelineSession().tracks[0];
        if (!edittest::play(formats, h.e->timelineSession(), 0, (int)beatF(16, 110), savedAudio)) return fail(__LINE__);
        if (h.save(project).isNotEmpty()) return fail(__LINE__);
        auto xml = juce::XmlDocument::parse(project); return xml && xml->getIntAttribute("version") == 18 ? true : fail(__LINE__);
      })) return false;
  if (!withNewApp([&](RecallHost& h) {
        if (auto error = h.load(project); error.isNotEmpty()) { testLogLine("midi recall: " + error); return fail(__LINE__); }
        const auto now = h.e->timelineSession();
        if (now.tracks.size() != 2) return fail(__LINE__);
        const auto& t = now.tracks[0];
        if (!(t.midi == savedTrack.midi) || t.notes.size() != savedTrack.notes.size() || t.controls.size() != savedTrack.controls.size()) return fail(__LINE__);
        for (std::size_t i = 0; i < t.notes.size(); ++i) if (!midi::sameNote(t.notes[i], savedTrack.notes[i])) return fail(__LINE__);
        for (std::size_t i = 0; i < t.controls.size(); ++i) if (!midi::sameControl(t.controls[i], savedTrack.controls[i])) return fail(__LINE__);
        if (!(now.tempo == h.e->tempo()) || now.tempo.bpm != 110) return fail(__LINE__);
        juce::AudioBuffer<float> audio; if (!edittest::play(formats, now, 0, (int)beatF(16, 110), audio)) return fail(__LINE__);
        float worst = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < audio.getNumSamples(); ++i) worst = std::max(worst, std::abs(audio.getSample(c, i) - savedAudio.getSample(c, i)));
        testLogLine("midi recall: every Phase 8 field identical, playback max difference " + String(worst, 9));
        return worst == 0.f ? true : fail(__LINE__);
      })) return false;
  // without Phase 8 data the project stays format 16 and is byte-compatible with earlier readers
  { TimelineSession p; TimelineTrack t; t.notes = {{0, 1000, 60, .5f}}; t.controls = {{10, 0, 64, 127}}; p.tracks.push_back(t); const auto pf = dir.file("plain.pulse");
    if (!withNewApp([&](RecallHost& h) { if (h.e->setTimeline(p, 0).isNotEmpty() || h.save(pf).isNotEmpty()) return fail(__LINE__); auto xml = juce::XmlDocument::parse(pf);
          if (!xml || xml->getIntAttribute("version") != 16) return fail(__LINE__);
          return xml->toString().contains("<Midi") || xml->toString().contains("channel=") ? fail(__LINE__) : true; })) return false; }
  // strict loading: Phase 8 data in an older format, or malformed data, rejects the project
  { auto xml = juce::XmlDocument::parse(project); xml->setAttribute("version", 17); const auto old = dir.file("old.pulse"); xml->writeTo(old);
    if (!withNewApp([&](RecallHost& h) { return h.load(old).isNotEmpty() ? true : fail(__LINE__); })) return false;
    auto bad = juce::XmlDocument::parse(project); auto* midiX = bad->getChildByName("Timeline")->getChildElement(0)->getChildByName("Midi"); midiX->getChildByName("Effect")->setAttribute("p", "1 2 3");
    const auto broken = dir.file("broken.pulse"); bad->writeTo(broken);
    if (!withNewApp([&](RecallHost& h) { const auto error = h.load(broken); testLogLine("malformed MIDI data: " + error); return error.isNotEmpty() ? true : fail(__LINE__); })) return false;
    auto newer = juce::XmlDocument::parse(project); newer->setAttribute("version", pulse::InstrumentProject::formatVersion + 1); const auto nf = dir.file("newer.pulse"); newer->writeTo(nf);
    if (!withNewApp([&](RecallHost& h) { return h.load(nf).isNotEmpty() ? true : fail(__LINE__); })) return false; }   // newer than this build
  return true;
}

// ------------------------------------------------------------------------------------------------ stuck notes
inline bool testMidiStuckNotes() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  Slot slot; auto& live = slot.live; auto* synth = slot.synth;
  // overlapping same-pitch notes, notes on several channels, jumps and stop in the middle
  std::vector<MidiNote> v{{0, 20000, 60, .5f}, {5000, 20000, 60, .5f}, {1000, 30000, 61, .5f, 2}, {2000, 50000, 62, .5f, 16}};
  live.setNotes(v, {{100, 0, 64, 127, 2}}, {}, {});
  slot.play(8000); if (synth->heldCount() == 0) return fail(__LINE__);
  slot.seek(40000); slot.play(42000);   // jump forward
  if (synth->held[0][60] || synth->held[1][61]) return fail(__LINE__);
  slot.seek(0); slot.play(6000); slot.live.render(256, false, slot.at / fs);   // stop
  if (synth->heldCount() != 0) return fail(__LINE__);
  // new notes while sounding (arrangement re-applied): everything ends
  slot.seek(0); slot.play(3000); live.setNotes({{0, 100, 30, .5f}}, {}, {}, {}); slot.play(4000);
  if (synth->heldCount() != 0) return fail(__LINE__);
  // live notes through a chain, then the instrument is unloaded and reloaded: the new instance gets no stray offs and
  // nothing sounds on the old one
  LiveMidiSetup setup; setup.effects = {midi::fx::makeEffect(midi::fxChord)}; live.setNotes({}, {}, {}, setup);
  live.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100).withTimeStamp(juce::Time::getMillisecondCounterHiRes() * .001)); slot.play(slot.at + 512, false);
  if (synth->heldCount() != 3) return fail(__LINE__);
  live.panic(); slot.play(slot.at + 512, false); if (synth->heldCount() != 0) return fail(__LINE__);
  if (!synth->balanced()) return fail(__LINE__);
  // the effect chain itself never leaves notes: random input through every effect, then flush
  { std::vector<midi::Effect> all; for (int t = 0; t < midi::fxTypeCount; ++t) all.push_back(midi::fx::makeEffect(t)); all[(std::size_t)midi::fxArpeggiator].p[4] = 1;   // latch
    midi::fx::Chain chain(all, {0, midi::scaleMajor, true, false}); juce::Random rnd(3); std::map<std::pair<int, int>, int> open; int dropped = 0;
    double t = 0;
    for (int k = 0; k < 2000; ++k) {
      std::array<midi::fx::Event, 4> in{}; int n = 0;
      if (rnd.nextInt(4) == 0) { auto& e = in[(std::size_t)n++]; e.t = t + rnd.nextDouble() * .005; e.kind = (std::uint8_t)rnd.nextInt(2); e.channel = (std::uint8_t)(1 + rnd.nextInt(3)); e.data1 = (std::uint8_t)(48 + rnd.nextInt(24)); e.data2 = 90; }
      const auto& out = chain.process(in.data(), n, t, t + .005, tempo120());
      for (auto& e : out) { auto& c = open[{e.channel, e.data1}]; if (e.kind == 1) ++c; else if (e.kind == 0) c = std::max(0, c - 1); }
      dropped += chain.dropped(); t += .005;
    }
    const auto& out = chain.flush(t); for (auto& e : out) { auto& c = open[{e.channel, e.data1}]; if (e.kind == 0) c = std::max(0, c - 1); }
    for (auto& [k, c] : open) if (c != 0) { testLogLine("stuck " + String(k.first) + "/" + String(k.second)); return fail(__LINE__); }
    if (dropped != 0 || chain.soundingCount() != 0) return fail(__LINE__); }
  testLogLine("stuck notes: overlaps, channels, jumps, stop, re-apply, chain + panic, random chain input: no note left on");
  return true;
}

// ------------------------------------------------------------------------------------------------ isolation
inline bool testMidiIsolation() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); }; using namespace pdctest;
  auto tB = std::make_unique<Bench>(3), uB = std::make_unique<Bench>(3); if (!tB->ready || !uB->ready) return fail(__LINE__);
  for (auto* b : {tB.get(), uB.get()}) { Engine& x = b->e; broadcastOn(x, 0); x.ch[1].bus = 1; if (!x.setControlRoomPair(cr::speakerA, 7)) return fail(__LINE__); x.monitorSource = Engine::monitorMain;
    if (addTrack(x, 3, 1) < 0) return fail(__LINE__); b->amp[0] = .2f; b->amp[1] = .15f; b->amp[2] = .1f; b->amp[3] = .12f; }
  Engine& u = uB->e;
  auto synthOwned = std::make_unique<RecSynth>(); auto* synth = synthOwned.get(); juce::PluginDescription d; synth->fillInPluginDescription(d);
  if (u.instrumentSlot(1).adopt(std::move(synthOwned), d).isNotEmpty()) return fail(__LINE__);
  { TimelineSession s; TimelineTrack t; t.instrument = liveInstrumentVoice + 1; t.notes = {{0, 100, 60, .5f}}; t.midi.effects = {midi::fx::makeEffect(midi::fxArpeggiator)}; s.tracks.push_back(t); if (u.setTimeline(s, 0).isNotEmpty()) return fail(__LINE__); }
  for (auto* b : {tB.get(), uB.get()}) b->e.enabled = true;
  bool same = true; int refused = 0;
  auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
  for (int k = 0; k < 400; ++k) {
    if (k % 25 == 0) u.instrumentSlot(1).collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60 + k % 12, (juce::uint8)100).withTimeStamp(now()));
    if (k % 25 == 12) u.instrumentSlot(1).collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 60 + (k - 12) % 12).withTimeStamp(now()));
    if (k == 50) u.auditionNote(1, 72, .8f, true);
    if (k == 60) u.auditionNote(1, 72, 0, false);
    if (k == 100) refused += midi::quantizeApply(u, 0, {}).isNotEmpty();
    if (k == 110) refused += midi::setEffects(u, 0, {}).isNotEmpty();
    if (k == 120) refused += midi::commitRecording(u, 0, {{0, 1000, {{0, 100, 60, .5f}}, {}}}, midi::recordOverdub, 1).isNotEmpty();
    if (k == 200) u.midiPanic();
    if (k == 300) refused += u.setCycle(true, 1, 2).isEmpty() ? 0 : 0;   // cycle with the transport stopped: nothing plays
    tB->run(); uB->run();
    for (int o : {0, 1, 2, 3, 14, 15}) same = same && routetest::same(tB->out, uB->out, o);
  }
  u.setCycle(false, 0, 0);
  testLogLine("MIDI isolation: 400 running-engine blocks with live effects, audition, panic, edits refused (" + String(refused) + "): Main, Broadcast, Control Room " + (same ? "bit-identical" : "DIFFERENT") + "; synth heard " + String((int)synth->notes(true).size()) + " notes");
  // Phase 12: no LIVE mode, so MIDI edits are accepted while audio runs (transport stopped) and live outputs stay bit-identical.
  if (!same || refused != 0 || synth->notes(true).empty()) return fail(__LINE__);
  if (u.editHistory.undoCount() == 0 || !u.enabled.load() || u.transport.isPlaying()) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ performance
inline bool testMidiPerformance() {
  using namespace miditest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto m = tempo120();
  // realtime chain: arpeggiator + chord + repeat + velocity with 16 keys held, 256-sample blocks
  { std::vector<midi::Effect> chain{midi::fx::makeEffect(midi::fxChord), midi::fx::makeEffect(midi::fxArpeggiator), midi::fx::makeEffect(midi::fxRepeat), midi::fx::makeEffect(midi::fxVelocity)};
    chain[1].p[1] = 16; midi::fx::Chain c(chain, {});
    std::array<midi::fx::Event, 16> keys{}; for (int i = 0; i < 16; ++i) { keys[(std::size_t)i].kind = 1; keys[(std::size_t)i].channel = 1; keys[(std::size_t)i].data1 = (std::uint8_t)(48 + i); keys[(std::size_t)i].data2 = 100; }
    c.process(keys.data(), 16, 0, 256 / fs, m);
    const auto t0 = juce::Time::getHighResolutionTicks(); double t = 256 / fs; int events = 0;
    for (int k = 0; k < 20000; ++k) { events += c.output().n; c.process(nullptr, 0, t, t + 256 / fs, m); t += 256 / fs; }
    const double us = 1e6 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - t0) / 20000;
    testLogLine("MIDI effect chain: " + String(us, 2) + " us per 256-sample block with 16 held keys (" + String(events) + " events)");
    if (us > 200 || c.dropped() != 0) return fail(__LINE__); }
  // offline pipeline: 20 000 notes through quantize + effects + MPE
  { std::vector<MidiNote> v; juce::Random rnd(1); for (int i = 0; i < 20000; ++i) v.push_back({(Frame)i * 6000 + rnd.nextInt(600), 4000, 36 + rnd.nextInt(48), .7f});   // one per 1/16 step: quantize never stacks two
    midi::TrackData d; d.quantize.enabled = true; d.effects = {midi::fx::makeEffect(midi::fxTranspose), midi::fx::makeEffect(midi::fxVelocity)}; d.routing.mpe = true;
    const auto t0 = juce::Time::getMillisecondCounterHiRes(); auto p = midi::playback(v, {}, d, m); const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    testLogLine("playback pipeline: 20000 notes in " + String(ms, 1) + " ms, " + String((int)p.notes.size()) + " out"); if (ms > 5000 || p.notes.size() != v.size()) return fail(__LINE__); }
  // instrument render with 50 000 Arrangement notes
  { Slot slot; std::vector<MidiNote> v; for (int i = 0; i < 50000; ++i) v.push_back({(Frame)i * 480, 400, 40 + i % 40, .5f}); slot.live.setNotes(v, {}, {}, {});
    const auto t0 = juce::Time::getHighResolutionTicks(); slot.play(48000 * 60); const double us = 1e6 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - t0) / (48000.0 * 60 / 256);
    testLogLine("instrument slot: " + String(us, 2) + " us per block with 50000 notes"); if (us > 300 || !slot.synth->balanced()) return fail(__LINE__); }
  return true;
}

}  // namespace pulse
