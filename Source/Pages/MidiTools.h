#pragma once
// Phase 8 (MIDI-P8-01) MIDI tool panels used by the piano roll window (MusicPanel). Both edit the panel's working
// copy of the track; "Apply to track" commits it to the Arrangement (undoable).
//  StepSequencerPanel  per-instrument drum lanes, step entry, accent / velocity / probability, pattern length and
//                      division, duplicate / variation / clear, and pattern clips on the Arrangement.
//  MidiEffectsPanel    the track's MIDI effect chain (add, order, bypass, remove, parameters) and MIDI routing
//                      (output channel, extra instrument layers, MPE).
#include "../MidiEffects.h"
#include "../MidiProduction.h"
#include "../TimelineSource.h"
#include "../UI/EnterpriseTheme.h"

class StepSequencerPanel final : public juce::Component {
 public:
  using Frame = pulse::Frame;
  StepSequencerPanel(pulse::TimelineTrack& t, pulse::launch::TempoMap map, std::function<double()> playhead) : track(t), tempo(map), cursor(std::move(playhead)) {
    for (auto* c : std::array<juce::Component*, 13>{&patternBox, &newPattern, &duplicate, &vary, &clear, &stepsBox, &divisionBox, &place, &repeats, &clipsLabel, &removeClips, &status, &grid}) addAndMakeVisible(c);
    for (int n : {8, 12, 16, 24, 32, 48, 64}) stepsBox.addItem(juce::String(n) + " steps", n);
    divisionBox.addItem("1/8", 2); divisionBox.addItem("1/8T", 3); divisionBox.addItem("1/16", 4); divisionBox.addItem("1/16T", 6); divisionBox.addItem("1/32", 8);
    repeats.setRange(1, 64, 1); repeats.setValue(4); repeats.setTextValueSuffix(" x"); repeats.setSliderStyle(juce::Slider::IncDecButtons); repeats.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 46, 22);
    newPattern.onClick = [this] { if ((int)track.midi.patterns.size() >= pulse::midi::maxPatterns) return; track.midi.patterns.push_back(pulse::midi::makeDrumPattern("Pattern " + juce::String((int)track.midi.patterns.size() + 1))); current = (int)track.midi.patterns.size() - 1; refresh("New pattern"); };
    duplicate.onClick = [this] { if (!has() || (int)track.midi.patterns.size() >= pulse::midi::maxPatterns) return; auto p = pattern(); p.name << " copy"; track.midi.patterns.push_back(p); current = (int)track.midi.patterns.size() - 1; refresh("Pattern duplicated"); };
    vary.onClick = [this] { if (!has() || (int)track.midi.patterns.size() >= pulse::midi::maxPatterns) return; track.midi.patterns.push_back(pulse::midi::variation(pattern(), ++seed, .5f)); current = (int)track.midi.patterns.size() - 1; refresh("Variation added"); };
    clear.onClick = [this] { if (!has()) return; for (auto& l : pattern().lanes) for (auto& s : l.steps) s = {}; refresh("Pattern cleared"); };
    patternBox.onChange = [this] { current = patternBox.getSelectedId() - 1; refresh({}); };
    stepsBox.onChange = [this] { if (has()) { pulse::midi::resizePattern(pattern(), stepsBox.getSelectedId()); refresh({}); } };
    divisionBox.onChange = [this] { if (has()) { pattern().division = divisionBox.getSelectedId(); refresh({}); } };
    place.onClick = [this] { placeAtPlayhead(); };
    removeClips.onClick = [this] { auto& v = track.midi.patternClips; v.erase(std::remove_if(v.begin(), v.end(), [&](const pulse::midi::PatternClip& c) { return c.pattern == current; }), v.end()); refresh("Clips of this pattern removed"); };
    place.setTooltip("Place this pattern on the Arrangement at the playhead (snapped to the bar), repeated");
    grid.owner = this;
    if (track.midi.patterns.empty()) track.midi.patterns.push_back(pulse::midi::makeDrumPattern());
    refresh({});
  }
  // Places the current pattern at the bar containing `beat`.
  void placeAt(double beat, int count) {
    if (!has() || (int)track.midi.patternClips.size() >= pulse::midi::maxPatternClips) return;
    pulse::midi::PatternClip c; c.pattern = current; c.start = pulse::midi::frameAtBeat(tempo, pulse::midi::barStartBeat(tempo, beat)); c.repeats = std::clamp(count, 1, 1024); c.seed = ++seed;
    track.midi.patternClips.push_back(c);
    refresh("Placed at bar " + juce::String(barOf(c.start)) + ", " + juce::String(c.repeats) + " times");
  }
  void placeAtPlayhead() { placeAt(pulse::midi::beatAt(tempo, cursor ? cursor() : 0.0), (int)repeats.getValue()); }
  void toggle(int lane, int step, bool accent, bool probability) {
    if (!has()) return; auto& p = pattern(); if (lane < 0 || lane >= (int)p.lanes.size() || step < 0 || step >= p.steps) return;
    auto& s = p.lanes[(std::size_t)lane].steps[(std::size_t)step];
    if (probability) { if (!s.on) return; s.probability = (std::uint8_t)(s.probability > 25 ? s.probability - 25 : 100); }
    else if (accent) { s.on = true; s.accent = !s.accent; }
    else { s.on = !s.on; if (!s.on) s.accent = false; }
    grid.repaint(); notify();
  }
  void velocityStep(int lane, int step, int delta) { if (!has()) return; auto& s = pattern().lanes[(std::size_t)lane].steps[(std::size_t)step]; if (!s.on) return; s.velocity = (std::uint8_t)std::clamp((int)s.velocity + delta, 1, 127); grid.repaint(); notify(); }
  void toggleMute(int lane) { if (!has() || lane < 0 || lane >= (int)pattern().lanes.size()) return; pattern().lanes[(std::size_t)lane].mute = !pattern().lanes[(std::size_t)lane].mute; grid.repaint(); notify(); }
  std::function<void(const juce::String&)> onMessage;
  std::function<void()> onChanged;
  std::function<void(int pitch, float velocity, bool on)> audition;
  int currentPattern() const { return current; }
  void resized() override {
    auto r = getLocalBounds().reduced(4);
    auto row = r.removeFromTop(28);
    patternBox.setBounds(row.removeFromLeft(180).reduced(1)); newPattern.setBounds(row.removeFromLeft(60).reduced(1)); duplicate.setBounds(row.removeFromLeft(80).reduced(1)); vary.setBounds(row.removeFromLeft(80).reduced(1)); clear.setBounds(row.removeFromLeft(60).reduced(1));
    stepsBox.setBounds(row.removeFromLeft(100).reduced(1)); divisionBox.setBounds(row.removeFromLeft(70).reduced(1));
    row = r.removeFromTop(28);
    place.setBounds(row.removeFromLeft(170).reduced(1)); repeats.setBounds(row.removeFromLeft(100).reduced(1)); removeClips.setBounds(row.removeFromLeft(150).reduced(1)); clipsLabel.setBounds(row.reduced(4, 0));
    status.setBounds(r.removeFromBottom(22)); grid.setBounds(r.reduced(0, 4));
  }

 private:
  struct Grid final : juce::Component {
    StepSequencerPanel* owner = nullptr;
    static constexpr int nameWidth = 96;
    int laneAt(int y) const { const auto& p = owner->pattern(); return p.lanes.empty() ? -1 : std::clamp(y * (int)p.lanes.size() / std::max(1, getHeight()), 0, (int)p.lanes.size() - 1); }
    int stepAt(int x) const { const auto& p = owner->pattern(); return x < nameWidth ? -1 : std::clamp((x - nameWidth) * p.steps / std::max(1, getWidth() - nameWidth), 0, p.steps - 1); }
    void paint(juce::Graphics& g) override {
      g.fillAll(PulseTheme::bgPrimary);
      if (!owner->has()) return;
      const auto& p = owner->pattern(); const int lanes = (int)p.lanes.size(); if (lanes == 0) return;
      const float h = getHeight() / (float)lanes, w = (getWidth() - nameWidth) / (float)p.steps;
      for (int l = 0; l < lanes; ++l) {
        const auto& lane = p.lanes[(std::size_t)l]; const float y = l * h;
        g.setColour(lane.mute ? PulseTheme::muted.withAlpha(.5f) : PulseTheme::text); g.setFont(11.f);
        g.drawText(lane.name + (lane.mute ? " (M)" : ""), 4, (int)y, nameWidth - 6, (int)h, juce::Justification::centredLeft);
        for (int s = 0; s < p.steps; ++s) {
          const auto& st = lane.steps[(std::size_t)s];
          auto cell = juce::Rectangle<float>(nameWidth + s * w, y, w, h).reduced(1.5f);
          const bool beat = s % std::max(1, p.division) == 0;
          g.setColour(beat ? pulse::look::c(0xff26333f) : pulse::look::c(0xff1c2731)); g.fillRoundedRectangle(cell, 2);
          if (st.on) {
            auto c = (st.accent ? pulse::look::c(0xffff9f43) : PulseTheme::cyan).withMultipliedBrightness(.45f + .55f * st.velocity / 127.f);
            g.setColour(c.withAlpha(st.probability < 100 ? .45f + .55f * st.probability / 100.f : 1.f)); g.fillRoundedRectangle(cell.reduced(1), 2);
            if (st.probability < 100 && cell.getWidth() > 18) { g.setColour(juce::Colours::black); g.setFont(9.f); g.drawText(juce::String((int)st.probability) + "%", cell.toNearestInt(), juce::Justification::centred); }
          }
        }
      }
    }
    void mouseDown(const juce::MouseEvent& e) override {
      const int l = laneAt(e.y), s = stepAt(e.x); if (l < 0) return;
      if (s < 0) { owner->toggleMute(l); return; }
      owner->toggle(l, s, e.mods.isShiftDown(), e.mods.isPopupMenu() || e.mods.isCommandDown());
      if (owner->audition && owner->pattern().lanes[(std::size_t)l].steps[(std::size_t)s].on) { const int pitch = owner->pattern().lanes[(std::size_t)l].pitch; owner->audition(pitch, .8f, true); owner->audition(pitch, 0, false); }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { const int l = laneAt(e.y), s = stepAt(e.x); if (l >= 0 && s >= 0) owner->velocityStep(l, s, w.deltaY > 0 ? 8 : -8); }
  };
  bool has() const { return current >= 0 && current < (int)track.midi.patterns.size(); }
  pulse::midi::Pattern& pattern() { return track.midi.patterns[(std::size_t)current]; }
  const pulse::midi::Pattern& pattern() const { return track.midi.patterns[(std::size_t)current]; }
  int barOf(Frame f) const { int bar = 1, beat = 1; tempo.barBeatAt(pulse::midi::secondsOf(f), bar, beat); return bar; }
  void notify() { if (onChanged) onChanged(); }
  void refresh(const juce::String& message) {
    current = std::clamp(current, 0, std::max(0, (int)track.midi.patterns.size() - 1));
    patternBox.clear(juce::dontSendNotification);
    for (int i = 0; i < (int)track.midi.patterns.size(); ++i) patternBox.addItem(track.midi.patterns[(std::size_t)i].name, i + 1);
    patternBox.setSelectedId(current + 1, juce::dontSendNotification);
    if (has()) { stepsBox.setSelectedId(pattern().steps, juce::dontSendNotification); divisionBox.setSelectedId(pattern().division, juce::dontSendNotification); }
    int clips = 0; for (auto& c : track.midi.patternClips) clips += c.pattern == current;
    clipsLabel.setText(juce::String(clips) + " clip" + (clips == 1 ? "" : "s") + " of this pattern, " + juce::String((int)track.midi.patternClips.size()) + " on the track", juce::dontSendNotification);
    status.setText(message.isNotEmpty() ? message : juce::String("Click a step to toggle; Shift-click = accent; right-click = probability; wheel = velocity; click a name to mute."), juce::dontSendNotification);
    if (onMessage && message.isNotEmpty()) onMessage(message);
    grid.repaint(); notify();
  }
  pulse::TimelineTrack& track;
  pulse::launch::TempoMap tempo;
  std::function<double()> cursor;
  int current = 0; std::uint32_t seed = 1;
  juce::ComboBox patternBox, stepsBox, divisionBox;
  juce::TextButton newPattern{"New"}, duplicate{"Duplicate"}, vary{"Variation"}, clear{"Clear"}, place{"Place at playhead"}, removeClips{"Remove its clips"};
  juce::Slider repeats;
  juce::Label clipsLabel, status;
  Grid grid;
};

class MidiEffectsPanel final : public juce::Component {
 public:
  explicit MidiEffectsPanel(pulse::TimelineTrack& t) : track(t) {
    addAndMakeVisible(addBox); addBox.setTextWhenNothingSelected("Add MIDI effect...");
    for (int i = 0; i < pulse::midi::fxTypeCount; ++i) addBox.addItem(pulse::midi::fx::effectName(i), i + 1);
    addBox.onChange = [this] { const int type = addBox.getSelectedId() - 1; addBox.setSelectedId(0, juce::dontSendNotification); if (type >= 0) addEffect(type); };
    addAndMakeVisible(channelBox); channelBox.addItem("Out: track channel", 1); for (int c = 1; c <= 16; ++c) channelBox.addItem("Out: Ch " + juce::String(c), c + 1);
    channelBox.onChange = [this] { track.midi.routing.channel = channelBox.getSelectedId() - 1; notify(); };
    addAndMakeVisible(mpe); mpe.onClick = [this] { track.midi.routing.mpe = mpe.getToggleState(); notify(); };
    mpe.setTooltip("MPE: each note gets its own MIDI channel (2-16) so per-note pitch bend and pressure reach MPE instruments");
    for (int k = 0; k < pulse::instrumentSlots; ++k) { auto& b = layers[(std::size_t)k]; b.setButtonText(juce::String(k + 1)); b.setClickingTogglesState(true); b.setTooltip("Also play instrument " + juce::String(k + 1) + " (layer)"); addAndMakeVisible(b); b.onClick = [this, k] { const auto bit = (std::uint8_t)(1u << k); track.midi.routing.layers = (std::uint8_t)(layers[(std::size_t)k].getToggleState() ? track.midi.routing.layers | bit : track.midi.routing.layers & ~bit); notify(); }; }
    addAndMakeVisible(layerLabel); layerLabel.setText("Layers:", juce::dontSendNotification);
    rebuild();
  }
  void addEffect(int type) { if ((int)track.midi.effects.size() >= pulse::midi::maxEffects) return; track.midi.effects.push_back(pulse::midi::fx::makeEffect(type)); rebuild(); notify(); }
  void move(int i, int d) { auto& v = track.midi.effects; const int j = i + d; if (i < 0 || j < 0 || i >= (int)v.size() || j >= (int)v.size()) return; std::swap(v[(std::size_t)i], v[(std::size_t)j]); rebuild(); notify(); }
  void remove(int i) { auto& v = track.midi.effects; if (i < 0 || i >= (int)v.size()) return; v.erase(v.begin() + i); rebuild(); notify(); }
  void setBypass(int i, bool b) { auto& v = track.midi.effects; if (i < 0 || i >= (int)v.size()) return; v[(std::size_t)i].bypass = b; notify(); }
  std::function<void()> onChanged;
  void later(std::function<void()> f) { juce::Component::SafePointer<MidiEffectsPanel> safe(this); juce::MessageManager::callAsync([safe, f] { if (safe) f(); }); }
  void resized() override {
    auto r = getLocalBounds().reduced(4);
    auto top = r.removeFromTop(28); addBox.setBounds(top.removeFromLeft(200).reduced(1)); channelBox.setBounds(top.removeFromLeft(150).reduced(1)); mpe.setBounds(top.removeFromLeft(70)); layerLabel.setBounds(top.removeFromLeft(52));
    for (auto& b : layers) b.setBounds(top.removeFromLeft(26).reduced(1));
    for (auto& row : rows) row->setBounds(r.removeFromTop(64).reduced(0, 2));
  }

 private:
  struct Row final : juce::Component {
    MidiEffectsPanel& owner; int index;
    juce::Label name; juce::ToggleButton bypass{"Bypass"}; juce::TextButton up{"Up"}, down{"Down"}, del{"X"};
    std::vector<std::unique_ptr<juce::Slider>> sliders; std::vector<std::unique_ptr<juce::Label>> labels;
    Row(MidiEffectsPanel& o, int i) : owner(o), index(i) {
      auto& f = owner.track.midi.effects[(std::size_t)i];
      for (auto* c : std::array<juce::Component*, 5>{&name, &bypass, &up, &down, &del}) addAndMakeVisible(c);
      name.setText(juce::String(i + 1) + ". " + pulse::midi::fx::effectName(f.type), juce::dontSendNotification); PulseTheme::style(name, 12, true);
      bypass.setToggleState(f.bypass, juce::dontSendNotification); bypass.onClick = [this] { owner.setBypass(index, bypass.getToggleState()); };
      // the row is rebuilt by these, so they run after the click handler returns
      up.onClick = [this] { owner.later([o = &owner, i = index] { o->move(i, -1); }); }; down.onClick = [this] { owner.later([o = &owner, i = index] { o->move(i, 1); }); }; del.onClick = [this] { owner.later([o = &owner, i = index] { o->remove(i); }); };
      struct P { int k; const char* label; double lo, hi, step; };
      std::vector<P> ps;
      switch (f.type) {
        case pulse::midi::fxArpeggiator: ps = {{0, "Mode (up/down/updown/rand/played)", 0, 4, 1}, {1, "Steps/beat", .25, 16, .25}, {2, "Octaves", 1, 4, 1}, {3, "Gate", .05, 1, .05}, {4, "Latch", 0, 1, 1}}; break;
        case pulse::midi::fxChord: ps = {{0, "Chord", 0, pulse::midi::chordQualityCount - 1, 1}, {1, "Inversion", 0, 3, 1}, {2, "In scale", 0, 1, 1}, {3, "Added velocity", 0, 1, .05}}; break;
        case pulse::midi::fxRepeat: ps = {{0, "Repeats/beat", .25, 16, .25}, {1, "Gate", .05, 1, .05}, {2, "Decay", 0, 1, .05}, {3, "Max (0 = held)", 0, 64, 1}}; break;
        case pulse::midi::fxTranspose: ps = {{0, "Semitones", -48, 48, 1}, {1, "Octaves", -4, 4, 1}, {2, "Constrain to scale", 0, 1, 1}}; break;
        case pulse::midi::fxVelocity: ps = {{0, "Scale", 0, 2, .05}, {1, "Offset", -127, 127, 1}, {2, "Min", 1, 127, 1}, {3, "Max", 1, 127, 1}, {4, "Fixed (0 off)", 0, 127, 1}, {5, "Random", 0, 64, 1}}; break;
        case pulse::midi::fxChannelFilter: ps = {{0, "Channel mask", 0, 65535, 1}, {1, "Output channel (0 keep)", 0, 16, 1}}; break;
        default: break;
      }
      for (auto& p : ps) {
        auto s = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight); s->setRange(p.lo, p.hi, p.step); s->setValue(f.p[(std::size_t)p.k], juce::dontSendNotification); s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
        const int k = p.k; auto* raw = s.get(); s->onValueChange = [this, k, raw] { auto& e = owner.track.midi.effects[(std::size_t)index]; e.p[(std::size_t)k] = (float)raw->getValue(); if (e.type == pulse::midi::fxVelocity && e.p[2] > e.p[3]) e.p[3] = e.p[2]; owner.notify(); };
        auto l = std::make_unique<juce::Label>(); l->setText(p.label, juce::dontSendNotification); PulseTheme::style(*l, 10, false, PulseTheme::muted);
        addAndMakeVisible(*s); addAndMakeVisible(*l); sliders.push_back(std::move(s)); labels.push_back(std::move(l));
      }
    }
    void paint(juce::Graphics& g) override { g.setColour(PulseTheme::panel); g.fillRoundedRectangle(getLocalBounds().toFloat(), 4); }
    void resized() override {
      auto r = getLocalBounds().reduced(4); auto head = r.removeFromLeft(220); auto top = head.removeFromTop(24); name.setBounds(top);
      bypass.setBounds(head.removeFromLeft(70)); up.setBounds(head.removeFromLeft(44).reduced(1)); down.setBounds(head.removeFromLeft(50).reduced(1)); del.setBounds(head.removeFromLeft(30).reduced(1));
      const int n = (int)sliders.size(); if (n == 0) return; const int cols = 3; const int w = r.getWidth() / cols;
      for (int i = 0; i < n; ++i) { auto cell = juce::Rectangle<int>(r.getX() + (i % cols) * w, r.getY() + (i / cols) * 28, w, 28).reduced(2, 0); labels[(std::size_t)i]->setBounds(cell.removeFromTop(11)); sliders[(std::size_t)i]->setBounds(cell); }
    }
  };
  void rebuild() {
    rows.clear();
    for (int i = 0; i < (int)track.midi.effects.size(); ++i) { rows.push_back(std::make_unique<Row>(*this, i)); addAndMakeVisible(*rows.back()); }
    channelBox.setSelectedId(track.midi.routing.channel + 1, juce::dontSendNotification); mpe.setToggleState(track.midi.routing.mpe, juce::dontSendNotification);
    for (int k = 0; k < pulse::instrumentSlots; ++k) layers[(std::size_t)k].setToggleState((track.midi.routing.layers >> k) & 1u, juce::dontSendNotification);
    resized(); repaint();
  }
  void notify() { if (onChanged) onChanged(); }
  pulse::TimelineTrack& track;
  juce::ComboBox addBox, channelBox; juce::ToggleButton mpe{"MPE"}; juce::Label layerLabel;
  std::array<juce::TextButton, pulse::instrumentSlots> layers;
  std::vector<std::unique_ptr<Row>> rows;
};
