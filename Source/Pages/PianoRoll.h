#pragma once
// Phase 8 (MIDI-P8-01) piano-roll editor. Edits a working copy of one track (MusicPanel applies it to the
// Arrangement through the shared undo history). Every action has a mouse and a keyboard path and goes through the
// note operations in MidiProduction.h, which the tests exercise directly.
//  Mouse: click empty grid = new note (snapped, scale lock respected); drag on empty grid = rubber-band select;
//  drag a note = move (all selected; Alt-drag duplicates); drag its right edge = resize, left edge = move start;
//  Shift-click = add/remove from selection; right-click a note = delete; click the keyboard = audition.
//  Lower lane: velocity bars (drag sets velocity) or a controller lane (drag draws a ramp).
//  Wheel scrolls (Shift = horizontally); Ctrl/Cmd-wheel zooms time, Alt-wheel zooms pitch.
//  Keys: Delete, Ctrl+D duplicate, Ctrl+A select all, Up/Down transpose (Shift = octave), Left/Right move one grid
//  step, Q quantize, Ctrl+Z / Ctrl+Shift+Z undo / redo, Esc deselect.
#include <optional>
#include "../MidiProduction.h"
#include "../UI/EnterpriseTheme.h"

class PianoRoll final : public juce::Component {
 public:
  using Frame = pulse::Frame;
  PianoRoll(std::vector<pulse::MidiNote>& n, std::vector<pulse::MidiControl>& c) : notes(n), controls(c) { setWantsKeyboardFocus(true); }

  // ------------------------------------------------------------ view and editing state
  pulse::launch::TempoMap tempo;
  pulse::midi::Scale scale;
  int division = 4;           // grid steps per beat
  bool triplet = false, snap = true;
  float newVelocity = .8f;
  double newLengthSteps = 1;  // new notes last this many grid steps
  double pxPerBeat = 64, scrollBeat = 0;
  int topPitch = 84, rowHeight = 12;
  bool velocityLane = true;   // false: controller lane `lane`
  pulse::midi::ControlLane lane{0, 1, 0};
  std::vector<pulse::MidiNote> ghosts;          // notes of other MIDI tracks (read only)
  pulse::midi::Selection selection;
  pulse::midi::NoteHistory history;
  std::function<void(int pitch, float velocity, bool on)> audition;
  std::function<void(const juce::String&)> onMessage;
  std::function<void()> onChanged;

  static constexpr int keyboardWidth = 52, laneHeight = 84;
  double stepBeats() const { return pulse::midi::stepBeats(division, triplet); }
  Frame frameAt(double beat) const { return pulse::midi::frameAtBeat(tempo, std::max(0.0, beat)); }
  double beatOf(Frame f) const { return pulse::midi::beatAtFrame(tempo, f); }
  double snapBeat(double b) const { if (!snap) return std::max(0.0, b); const double s = stepBeats(); return std::max(0.0, std::round(b / s) * s); }
  double floorBeat(double b) const { if (!snap) return std::max(0.0, b); const double s = stepBeats(); return std::max(0.0, std::floor(b / s + 1e-9) * s); }

  // ------------------------------------------------------------ operations (also used by keyboard / tests)
  void edit(const juce::String& label, const std::function<void()>& fn) {
    history.push(label, notes, controls); fn(); changed(label);
  }
  bool undo(bool back) {
    if (!history.step(back, notes, controls)) return false;
    selection.clear(); changed(back ? "Undo" : "Redo"); return true;
  }
  int createNote(double beat, int pitch) {
    if (scale.lock && scale.type != pulse::midi::scaleChromatic) pitch = pulse::midi::snapToScale(pitch, scale);
    const double b0 = floorBeat(beat), b1 = b0 + stepBeats() * std::max(.25, newLengthSteps);
    int index = -1;
    edit("Add note", [&] { index = pulse::midi::addNote(notes, {frameAt(b0), std::max<Frame>(1, frameAt(b1) - frameAt(b0)), pitch, newVelocity, 0}); });
    selection = {index};
    if (audition) { audition(pitch, newVelocity, true); audition(pitch, 0, false); }
    return index;
  }
  void deleteSelection() { if (selection.empty()) return; edit("Delete notes", [&] { pulse::midi::deleteNotes(notes, selection); }); selection.clear(); }
  void duplicateSelection() {
    if (selection.empty()) return;
    const Frame span = std::max<Frame>(pulse::midi::selectionSpan(notes, selection), frameAt(stepBeats()) - frameAt(0));
    // duplicate after the selection, rounded up to the grid
    Frame first = pulse::timelineLimit; for (int i : selection) first = std::min(first, notes[(std::size_t)i].start);
    const double b = beatOf(first), e = beatOf(first + span);
    const double offsetBeats = snap ? std::ceil((e - b) / stepBeats() - 1e-9) * stepBeats() : e - b;
    const Frame offset = frameAt(b + offsetBeats) - first;
    edit("Duplicate notes", [&] { selection = pulse::midi::duplicateNotes(notes, selection, offset); });
  }
  void transposeSelection(int semitones) { if (selection.empty()) return; edit("Transpose", [&] { selection = pulse::midi::moveNotes(notes, selection, 0, semitones); if (scale.lock) pulse::midi::snapSelectionToScale(notes, selection, scale); }); }
  void nudgeSelection(int steps) {
    if (selection.empty()) return;
    Frame first = pulse::timelineLimit; for (int i : selection) first = std::min(first, notes[(std::size_t)i].start);
    const Frame to = frameAt(std::max(0.0, beatOf(first) + steps * stepBeats()));
    edit("Move notes", [&] { selection = pulse::midi::moveNotes(notes, selection, to - first, 0); });
  }
  void selectAllNotes() { selection = pulse::midi::selectAll(notes); repaint(); }
  void quantizeSelection(const pulse::midi::Quantize& q) {
    auto sel = selection.empty() ? pulse::midi::selectAll(notes) : selection;
    if (sel.empty()) return;
    edit("Quantize", [&] {
      std::vector<pulse::MidiNote> chosen; for (int i : sel) chosen.push_back(notes[(std::size_t)i]);
      pulse::midi::deleteNotes(notes, sel);
      auto moved = pulse::midi::quantizeNotes(chosen, q, tempo);
      const auto first = notes.size(); notes.insert(notes.end(), moved.begin(), moved.end());
      pulse::midi::Selection s; for (auto i = first; i < notes.size(); ++i) s.push_back((int)i);
      selection = pulse::midi::resort(notes, s);
    });
  }

  // ------------------------------------------------------------ geometry
  juce::Rectangle<int> gridArea() const { return getLocalBounds().withTrimmedLeft(keyboardWidth).withTrimmedBottom(laneHeight + 4); }
  juce::Rectangle<int> laneArea() const { return getLocalBounds().withTrimmedLeft(keyboardWidth).removeFromBottom(laneHeight); }
  int rows() const { return std::max(1, gridArea().getHeight() / rowHeight); }
  float xOfBeat(double b) const { return (float)(gridArea().getX() + (b - scrollBeat) * pxPerBeat); }
  double beatAtX(float x) const { return scrollBeat + (x - gridArea().getX()) / pxPerBeat; }
  float yOfPitch(int p) const { return (float)(gridArea().getY() + (topPitch - p) * rowHeight); }
  int pitchAtY(float y) const { return std::clamp(topPitch - (int)std::floor((y - gridArea().getY()) / rowHeight), 0, 127); }
  juce::Rectangle<float> noteRect(const pulse::MidiNote& n) const {
    const float x0 = xOfBeat(beatOf(n.start)), x1 = xOfBeat(beatOf(n.start + n.length));
    return {x0, yOfPitch(n.pitch) + 1.f, std::max(3.f, x1 - x0), (float)rowHeight - 2.f};
  }
  void zoomTime(double factor, float anchorX) { const double b = beatAtX(anchorX); pxPerBeat = std::clamp(pxPerBeat * factor, 6.0, 640.0); scrollBeat = std::max(0.0, b - (anchorX - gridArea().getX()) / pxPerBeat); repaint(); }
  void zoomPitch(int delta) { rowHeight = std::clamp(rowHeight + delta, 6, 28); repaint(); }
  void scrollToNotes() {
    if (notes.empty()) return; int hi = 0, lo = 127; for (auto& n : notes) { hi = std::max(hi, n.pitch); lo = std::min(lo, n.pitch); }
    topPitch = std::clamp((hi + lo) / 2 + rows() / 2, rows() - 1, 127); scrollBeat = std::max(0.0, std::floor(beatOf(notes.front().start)) - 1); repaint();
  }

  // ------------------------------------------------------------ painting
  void paint(juce::Graphics& g) override {
    g.fillAll(PulseTheme::bgPrimary);
    const auto grid = gridArea();
    // rows: keyboard, black keys darker, scale highlighting
    for (int r = 0; r <= rows(); ++r) {
      const int pitch = topPitch - r; if (pitch < 0) break;
      const float y = yOfPitch(pitch);
      const int pc = pitch % 12; const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
      const bool inScale = scale.type != pulse::midi::scaleChromatic && pulse::midi::inScale(pitch, scale);
      g.setColour(black ? pulse::look::c(0xff151f29) : pulse::look::c(0xff1b2833));
      g.fillRect(juce::Rectangle<float>((float)grid.getX(), y, (float)grid.getWidth(), (float)rowHeight));
      if (scale.highlight && inScale) { g.setColour(PulseTheme::cyan.withAlpha(pc == scale.root ? .14f : .07f)); g.fillRect(juce::Rectangle<float>((float)grid.getX(), y, (float)grid.getWidth(), (float)rowHeight)); }
      g.setColour(black ? pulse::look::c(0xff0f171e) : pulse::look::c(0xffd7dee6));
      g.fillRect(juce::Rectangle<float>(0, y, (float)keyboardWidth - (black ? 16.f : 2.f), (float)rowHeight - 1));
      if (pc == 0 || rowHeight >= 14) { g.setColour(black ? PulseTheme::muted : pulse::look::c(0xff36424d)); g.setFont(9.f); g.drawText(juce::MidiMessage::getMidiNoteName(pitch, true, true, 3), 2, (int)y, keyboardWidth - 6, rowHeight, juce::Justification::centredRight); }
      if (pc == 0) { g.setColour(PulseTheme::border.brighter(.2f)); g.drawHorizontalLine((int)(y + rowHeight), (float)grid.getX(), (float)grid.getRight()); }
    }
    // vertical lines: grid steps, beats, bars (tempo map)
    const double firstBeat = scrollBeat, lastBeat = beatAtX((float)grid.getRight());
    const double st = stepBeats();
    if (st * pxPerBeat >= 5) for (double b = std::ceil(firstBeat / st) * st; b <= lastBeat; b += st) { g.setColour(PulseTheme::border.withAlpha(.35f)); g.drawVerticalLine((int)xOfBeat(b), (float)grid.getY(), (float)grid.getBottom()); }
    for (double b = std::ceil(firstBeat); b <= lastBeat; b += 1.0) {
      const bool bar = std::abs(pulse::midi::barStartBeat(tempo, b) - b) < 1e-6;
      g.setColour(bar ? PulseTheme::border.brighter(.5f) : PulseTheme::border.withAlpha(.8f));
      g.drawVerticalLine((int)xOfBeat(b), (float)grid.getY(), (float)getHeight());
      if (bar) { int barNo = 1, beatNo = 1; tempo.barBeatAt(pulse::midi::secondsAtBeat(tempo, b), barNo, beatNo); g.setColour(PulseTheme::muted); g.setFont(10.f); g.drawText(juce::String(barNo), (int)xOfBeat(b) + 3, grid.getY(), 40, 12, juce::Justification::left); }
    }
    // ghost notes of the other MIDI tracks
    g.setColour(juce::Colours::white.withAlpha(.16f));
    for (auto& n : ghosts) if (visible(n)) g.drawRoundedRectangle(noteRect(n), 2, 1);
    // notes: colour by velocity, selected outlined
    std::vector<bool> chosen(notes.size(), false); for (int i : selection) if (i >= 0 && i < (int)notes.size()) chosen[(std::size_t)i] = true;
    for (std::size_t i = 0; i < notes.size(); ++i) {
      const auto& n = notes[i]; if (!visible(n)) continue;
      const auto r = noteRect(n);
      const bool outOfScale = scale.type != pulse::midi::scaleChromatic && !pulse::midi::inScale(n.pitch, scale);
      g.setColour((outOfScale ? pulse::look::c(0xffe0a040) : PulseTheme::cyan).withMultipliedBrightness(.55f + .45f * n.velocity));
      g.fillRoundedRectangle(r, 2);
      if (chosen[i]) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r, 2, 1.5f); }
      if (n.channel > 0 && r.getWidth() > 18) { g.setColour(juce::Colours::black.withAlpha(.7f)); g.setFont(9.f); g.drawText(juce::String(n.channel), r.toNearestInt(), juce::Justification::centredLeft); }
    }
    if (band) { g.setColour(PulseTheme::cyan.withAlpha(.18f)); g.fillRect(*band); g.setColour(PulseTheme::cyan); g.drawRect(*band, 1); }
    // lower lane
    const auto lr = laneArea();
    g.setColour(PulseTheme::header); g.fillRect(lr);
    g.setColour(PulseTheme::muted); g.setFont(10.f);
    g.drawText(velocityLane ? juce::String("Velocity") : juce::String(pulse::midi::controlLaneName(lane)), 2, lr.getY(), keyboardWidth - 4, 14, juce::Justification::left);
    if (velocityLane) {
      for (std::size_t i = 0; i < notes.size(); ++i) {
        const auto& n = notes[i]; const float x = xOfBeat(beatOf(n.start)); if (x < lr.getX() || x > lr.getRight()) continue;
        const float h = n.velocity * (lr.getHeight() - 4);
        g.setColour(chosen[i] ? juce::Colours::white : PulseTheme::cyan); g.fillRect(x, (float)lr.getBottom() - h, 3.f, h);
      }
    } else {
      const int top = pulse::midi::laneMax(lane);
      juce::Path p; bool started = false; int value = pulse::midi::controlValueAt(controls, lane, frameAt(scrollBeat));
      auto yv = [&](int v) { return (float)lr.getBottom() - 2 - (float)v / (float)top * (lr.getHeight() - 4); };
      p.startNewSubPath((float)lr.getX(), yv(value)); started = true;
      for (auto& c : controls) {
        if (!pulse::midi::onLane(c, lane)) continue; const float x = xOfBeat(beatOf(c.frame)); if (x < lr.getX()) { value = c.value; continue; } if (x > lr.getRight()) break;
        p.lineTo(x, yv(value)); p.lineTo(x, yv(c.value)); value = c.value; g.setColour(PulseTheme::cyan); g.fillEllipse(x - 2, yv(c.value) - 2, 4, 4);
      }
      if (started) { p.lineTo((float)lr.getRight(), yv(value)); g.setColour(PulseTheme::cyan); g.strokePath(p, juce::PathStrokeType(1.5f)); }
    }
  }

  // ------------------------------------------------------------ mouse
  void mouseDown(const juce::MouseEvent& e) override {
    grabKeyboardFocus();
    const auto pos = e.position;
    if (pos.x < keyboardWidth) { auditionPitch = pitchAtY(pos.y); if (audition && pos.y < gridArea().getBottom()) audition(auditionPitch, newVelocity, true); return; }
    if (laneArea().contains(pos.toInt())) { laneDrag(e, true); return; }
    const double beat = beatAtX(pos.x); const int pitch = pitchAtY(pos.y);
    const int hit = hitNote(pos);
    drag = {}; drag.startBeat = beat; drag.startPitch = pitch; drag.origin = notes;
    if (hit >= 0) {
      if (e.mods.isPopupMenu()) { selection = {hit}; deleteSelection(); return; }
      const bool selected = std::find(selection.begin(), selection.end(), hit) != selection.end();
      if (e.mods.isShiftDown()) { if (selected) selection.erase(std::find(selection.begin(), selection.end(), hit)); else { selection.push_back(hit); std::sort(selection.begin(), selection.end()); } repaint(); return; }
      if (!selected) selection = {hit};
      const auto r = noteRect(notes[(std::size_t)hit]);
      drag.mode = pos.x > r.getRight() - 6 ? Drag::resizeEnd : pos.x < r.getX() + 4 && r.getWidth() > 12 ? Drag::resizeStart : Drag::move;
      drag.duplicate = e.mods.isAltDown() && drag.mode == Drag::move;
      drag.selection = selection; drag.anchorStart = beatOf(notes[(std::size_t)hit].start);
      if (audition) { audition(notes[(std::size_t)hit].pitch, notes[(std::size_t)hit].velocity, true); auditionPitch = notes[(std::size_t)hit].pitch; }
      history.push(drag.mode == Drag::move ? (drag.duplicate ? "Duplicate notes" : "Move notes") : "Resize notes", notes, controls);
      drag.pushed = true;
    } else {
      if (!e.mods.isShiftDown()) selection.clear();
      drag.mode = Drag::band; band = juce::Rectangle<int>(pos.toInt(), pos.toInt()); repaint();
    }
  }
  void mouseDrag(const juce::MouseEvent& e) override {
    if (auditionPitch >= 0 && e.position.x < keyboardWidth) { const int p = pitchAtY(e.position.y); if (p != auditionPitch && audition) { audition(auditionPitch, 0, false); audition(p, newVelocity, true); auditionPitch = p; } return; }
    if (laneDragging) { laneDrag(e, false); return; }
    const double beat = beatAtX(e.position.x); const int pitch = pitchAtY(e.position.y);
    if (drag.mode == Drag::band) {
      band = juce::Rectangle<int>(e.getMouseDownPosition(), e.getPosition());
      const double b0 = beatAtX((float)band->getX()), b1 = beatAtX((float)band->getRight());
      selection = pulse::midi::selectRange(notes, frameAt(b0), frameAt(b1), pitchAtY((float)band->getBottom()), pitchAtY((float)band->getY()));
      repaint(); return;
    }
    if (drag.mode == Drag::none) return;
    notes = drag.origin;
    auto sel = drag.selection;
    if (drag.duplicate) sel = pulse::midi::duplicateNotes(notes, sel, 0);
    if (drag.mode == Drag::move) {
      const double target = snap ? snapBeat(drag.anchorStart + (beat - drag.startBeat)) : drag.anchorStart + (beat - drag.startBeat);
      Frame first = pulse::timelineLimit; for (int i : sel) first = std::min(first, notes[(std::size_t)i].start);
      int dp = pitch - drag.startPitch;
      (void)first;
      sel = pulse::midi::moveNotes(notes, sel, frameAt(target) - frameAt(drag.anchorStart), dp);
      if (scale.lock && dp != 0) pulse::midi::snapSelectionToScale(notes, sel, scale);
      if (dp != drag.lastPitch && audition && !sel.empty()) { audition(auditionPitch, 0, false); auditionPitch = notes[(std::size_t)sel.front()].pitch; audition(auditionPitch, newVelocity, true); }
      drag.lastPitch = dp;
    } else if (drag.mode == Drag::resizeEnd) {
      const double delta = snap ? std::round((beat - drag.startBeat) / stepBeats()) * stepBeats() : beat - drag.startBeat;
      for (int i : sel) { auto& n = notes[(std::size_t)i]; const double b0 = beatOf(n.start), b1 = std::max(b0 + stepBeats() * (snap ? 1.0 : .05), beatOf(n.start + n.length) + delta); n.length = std::max<Frame>(pulse::midi::minNoteLength, frameAt(b1) - n.start); }
    } else if (drag.mode == Drag::resizeStart) {
      const double delta = snap ? std::round((beat - drag.startBeat) / stepBeats()) * stepBeats() : beat - drag.startBeat;
      Frame d = frameAt(std::max(0.0, drag.anchorStart + delta)) - frameAt(drag.anchorStart);
      sel = pulse::midi::resizeStarts(notes, sel, d);
    }
    selection = sel; drag.moved = true; repaint();
  }
  void mouseUp(const juce::MouseEvent& e) override {
    if (auditionPitch >= 0 && audition) audition(auditionPitch, 0, false);
    auditionPitch = -1;
    if (laneDragging) { laneDragging = false; changed("Edit lane"); return; }
    if (drag.mode == Drag::band) {
      band.reset();
      if (e.getDistanceFromDragStart() < 3 && !e.mods.isShiftDown() && !e.mods.isPopupMenu()) createNote(beatAtX(e.position.x), pitchAtY(e.position.y));
      repaint();
    } else if (drag.mode != Drag::none) {
      if (!drag.moved && drag.pushed) { notes = drag.origin; history.dropLast(); }   // a click without a drag changes nothing
      if (drag.moved) changed(drag.mode == Drag::move ? "Move notes" : "Resize notes");
    }
    drag = {};
  }
  void mouseDoubleClick(const juce::MouseEvent& e) override { if (const int hit = hitNote(e.position); hit >= 0) { selection = {hit}; deleteSelection(); } }
  void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
    if (e.mods.isCommandDown()) { zoomTime(w.deltaY > 0 ? 1.15 : 1 / 1.15, e.position.x); return; }
    if (e.mods.isAltDown()) { zoomPitch(w.deltaY > 0 ? 1 : -1); return; }
    if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY)) { scrollBeat = std::max(0.0, scrollBeat - (w.deltaX != 0 ? w.deltaX : w.deltaY) * 600.0 / pxPerBeat); repaint(); return; }
    topPitch = std::clamp(topPitch + (w.deltaY > 0 ? 2 : -2), rows() - 1, 127); repaint();
  }
  bool keyPressed(const juce::KeyPress& k) override {
    const auto m = k.getModifiers();
    const int letter = (int)juce::CharacterFunctions::toUpperCase((juce::juce_wchar)k.getKeyCode());   // 'd' and 'D' alike on every platform
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelection(); return true; }
    if (m.isCommandDown() && letter == 'D') { duplicateSelection(); return true; }
    if (m.isCommandDown() && letter == 'A') { selectAllNotes(); return true; }
    if (m.isCommandDown() && letter == 'Z') { undo(!m.isShiftDown()); return true; }
    if (m.isCommandDown() && letter == 'Y') { undo(false); return true; }
    if (k.getKeyCode() == juce::KeyPress::upKey) { transposeSelection(m.isShiftDown() ? 12 : 1); return true; }
    if (k.getKeyCode() == juce::KeyPress::downKey) { transposeSelection(m.isShiftDown() ? -12 : -1); return true; }
    if (k.getKeyCode() == juce::KeyPress::leftKey) { nudgeSelection(-1); return true; }
    if (k.getKeyCode() == juce::KeyPress::rightKey) { nudgeSelection(1); return true; }
    if (letter == 'Q' && !m.isCommandDown()) { pulse::midi::Quantize q; q.division = division; q.triplet = triplet; quantizeSelection(q); return true; }
    if (k == juce::KeyPress::escapeKey) { selection.clear(); repaint(); return true; }
    return false;
  }

 private:
  struct Drag {
    enum Mode { none, move, resizeEnd, resizeStart, band } mode = none;
    double startBeat = 0, anchorStart = 0; int startPitch = 0, lastPitch = 0;
    bool duplicate = false, moved = false, pushed = false;
    std::vector<pulse::MidiNote> origin; pulse::midi::Selection selection;
  } drag;
  std::optional<juce::Rectangle<int>> band;
  int auditionPitch = -1;
  bool laneDragging = false; int laneStartValue = 0; Frame laneStartFrame = 0;
  std::vector<pulse::MidiNote>& notes;
  std::vector<pulse::MidiControl>& controls;

  void changed(const juce::String& what) { repaint(); if (onChanged) onChanged(); if (onMessage) onMessage(what + (selection.empty() ? juce::String() : " (" + juce::String((int)selection.size()) + " selected)")); }
  bool visible(const pulse::MidiNote& n) const { return n.pitch <= topPitch && n.pitch > topPitch - rows() - 1 && xOfBeat(beatOf(n.start + n.length)) >= gridArea().getX() && xOfBeat(beatOf(n.start)) <= gridArea().getRight(); }
  int hitNote(juce::Point<float> p) const {
    for (int i = (int)notes.size() - 1; i >= 0; --i) if (noteRect(notes[(std::size_t)i]).expanded(1, 0).contains(p)) return i;
    return -1;
  }
  void laneDrag(const juce::MouseEvent& e, bool begin) {
    const auto lr = laneArea();
    const float v = std::clamp(1.f - (e.position.y - lr.getY() - 2) / (float)(lr.getHeight() - 4), 0.f, 1.f);
    if (velocityLane) {
      if (begin) { history.push("Velocity", notes, controls); laneDragging = true; }
      const double beat = beatAtX(e.position.x); int best = -1; double bestD = 1e9;
      for (int i = 0; i < (int)notes.size(); ++i) { const double d = std::abs(beatOf(notes[(std::size_t)i].start) - beat) * pxPerBeat; if (d < 6 && d < bestD) { bestD = d; best = i; } }
      if (best >= 0) {
        const bool inSel = std::find(selection.begin(), selection.end(), best) != selection.end();
        if (inSel && selection.size() > 1) pulse::midi::setVelocity(notes, selection, v); else notes[(std::size_t)best].velocity = std::clamp(v, 1.f / 127.f, 1.f);
      }
    } else {
      const int value = (int)std::lround(v * pulse::midi::laneMax(lane)); const Frame f = frameAt(snapBeat(beatAtX(e.position.x)));
      if (begin) { history.push("Controller", notes, controls); laneDragging = true; laneStartValue = value; laneStartFrame = f; }
      pulse::midi::drawControlRamp(controls, lane, laneStartFrame, f, laneStartValue, value);
    }
    repaint();
  }
};
