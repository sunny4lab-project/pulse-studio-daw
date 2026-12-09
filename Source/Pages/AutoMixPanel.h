#pragma once
// AI Mix Assistant panel: compact control of one mixer's AI Mix engine (FOH, Broadcast or their
// buses). Learn, Start, Hold, Stop, Restore and Undo; mode, profile, strength, target loudness
// and the adjustment limits; per channel: AI on/off, lock, priority, content and confidence,
// previous and recommended level, the applied AI offset and who owns the fader. Uses the same
// cards, fonts and colours as the rest of the console.
#include <juce_gui_basics/juce_gui_basics.h>
#include "../AutoMixHost.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/WorkspaceCards.h"

class AutoMixPanel final : public juce::Component, private juce::Timer {
  using Target = pulse::aimix::Target; using Mode = pulse::aimix::Mode;
 public:
  AutoMixPanel(pulse::aimix::Host& h, std::vector<Target> allowedTargets) : host(h), targets(std::move(allowedTargets)) {
    for (auto t : targets) target.addItem(pulse::aimix::targetName(t), (int)t + 1);
    target.setSelectedId((int)targets.front() + 1, juce::dontSendNotification);
    target.onChange = [this] { syncControls(); repaint(); };
    target.setVisible(targets.size() > 1);
    addChildComponent(target);
    mode.addItem("Suggest only", 1); mode.addItem("Learn and balance", 2); mode.addItem("Live auto mix", 3); mode.setSelectedId(1, juce::dontSendNotification);
    mode.setTooltip("What Start does: Suggest only never moves anything; Learn and balance learns your current mix for 10 s, then keeps it; Live auto mix balances by the profile");
    int id = 1; for (auto& p : pulse::aimix::profiles()) profile.addItem(p.name, id++);
    profile.onChange = [this] { engine().settings.profile = profile.getSelectedId() - 1; };
    strength.addItem("Gentle", 1); strength.addItem("Balanced", 2); strength.addItem("Strong", 3);
    strength.onChange = [this] { engine().settings.strength = (pulse::aimix::Strength)(strength.getSelectedId() - 1); };
    loudness.setRange(-30, -10, .5); loudness.setSliderStyle(juce::Slider::LinearHorizontal); loudness.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 20); loudness.setTextValueSuffix(" LUFS");
    loudness.onValueChange = [this] { engine().settings.targetLufs = (float)loudness.getValue(); };
    holdLoudness.onClick = [this] { engine().settings.maintainLoudness = holdLoudness.getToggleState(); };
    holdLoudness.setTooltip("Keep the output near the target loudness with one slow, common offset");
    allowFoh.setTooltip("FOH automatic control is off by default. Allow it only for this session's FOH mix.");
    allowFoh.onClick = [this] { host.setFohAllowed(allowFoh.getToggleState()); syncControls(); };
    learn.onClick = [this] { host.learn(current()); };
    start.onClick = [this] { host.takeRestoredNote(); const auto m = mode.getSelectedId() == 3 ? Mode::Live : mode.getSelectedId() == 2 ? Mode::LearnBalance : Mode::Suggest; message = host.start(current(), m); repaint(); };
    holdButton.onClick = [this] { host.hold(current()); };
    stop.onClick = [this] { host.stop(current()); };
    restore.onClick = [this] { host.restore(current()); };
    undoButton.onClick = [this] { host.undo(current()); };
    applyButton.onClick = [this] { host.applySuggestions(current()); };
    settingsButton.onClick = [this] { showSettings(); };
    learn.setTooltip("Learn the current mix as the reference the AI keeps");
    start.setTooltip("Start the selected mode"); holdButton.setTooltip("Freeze all AI offsets"); stop.setTooltip("Stop automatic adjustments (offsets stay)");
    restore.setTooltip("Glide back to the mix before Start"); undoButton.setTooltip("Undo the last Apply or Start"); applyButton.setTooltip("Apply the recommended levels (Suggest only), at most 3 dB each");
    for (auto* c : std::initializer_list<juce::Component*>{&mode, &profile, &strength, &loudness, &holdLoudness, &allowFoh, &learn, &start, &holdButton, &stop, &restore, &undoButton, &applyButton, &settingsButton}) addAndMakeVisible(c);
    for (auto* b : {&learn, &start, &holdButton, &stop, &restore, &undoButton, &applyButton, &settingsButton}) b->setColour(juce::TextButton::buttonColourId, PulseTheme::header);
    start.setColour(juce::TextButton::buttonColourId, PulseTheme::accent); start.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff15181c));
    syncControls();
    startTimerHz(8);
  }
  Target current() const { return (Target)(target.getSelectedId() - 1); }
  pulse::aimix::Engine& engine() { return host.engine(current()); }
  void selectTarget(Target t) { target.setSelectedId((int)t + 1, juce::sendNotificationSync); }
  juce::String lastMessage() const { return message; }
  // Row actions (also used by tests).
  void toggleLock(int i) { if (inRange(i)) engine().config[(size_t)i].locked = !engine().config[(size_t)i].locked; repaint(); }
  void toggleExcluded(int i) { if (inRange(i)) engine().config[(size_t)i].excluded = !engine().config[(size_t)i].excluded; repaint(); }
  void toggleManual(int i) { if (inRange(i)) host.setChannelManual(current(), i, engine().states()[(size_t)i].owner != pulse::aimix::Owner::Manual); repaint(); }
  void cyclePriority(int i) { if (inRange(i)) { auto& p = engine().config[(size_t)i].priority; p = p % 5 + 1; } repaint(); }
  void classify(int i, pulse::aimix::Content c) { if (inRange(i)) engine().config[(size_t)i].classification = c; repaint(); }

  void paint(juce::Graphics& g) override {
    g.fillAll(PulseTheme::bgPrimary);
    pulseui::card(g, getLocalBounds(), "AI Mix Assistant");
    auto& eng = engine(); const auto& st = eng.states(); const auto& in = host.inputs(current());
    auto r = listArea();
    g.setFont(PulseTheme::font(10.f, true)); g.setColour(PulseTheme::muted);
    auto head = r.removeFromTop(18);
    const int cols[] = {28, 28, 0, 92, 96, 58, 70, 26};
    const char* titles[] = {"AI", "Lock", "Channel", "Content", "Prev > Rec", "AI dB", "Owner*", "P"};
    { auto h = head; for (int c = 0; c < 8; ++c) { auto cell = c == 2 ? h.removeFromLeft(std::max(60, h.getWidth() - 398)) : h.removeFromLeft(cols[c]); g.drawText(titles[c], cell.reduced(2, 0), juce::Justification::centredLeft); } }
    g.setFont(PulseTheme::font(11.f));
    const int rows = std::min((int)st.size(), r.getHeight() / rowHeight);
    for (int i = 0; i < rows; ++i) {
      const int k = i + scroll; if (k >= (int)st.size()) break;
      auto row = r.removeFromTop(rowHeight); const auto& s = st[(size_t)k]; const auto& cfg = eng.config[(size_t)k];
      if (k % 2) { g.setColour(PulseTheme::panel.brighter(.04f)); g.fillRect(row); }
      auto cell = [&](int w) { return w ? row.removeFromLeft(w) : row.removeFromLeft(std::max(60, row.getWidth() - 398)); };
      auto box = [&](juce::Rectangle<int> b, bool on, juce::Colour c) { auto q = b.withSizeKeepingCentre(12, 12).toFloat(); g.setColour(PulseTheme::border); g.drawRoundedRectangle(q, 2.f, 1.f); if (on) { g.setColour(c); g.fillRoundedRectangle(q.reduced(2.5f), 1.5f); } };
      box(cell(28), !cfg.excluded, PulseTheme::accent);
      box(cell(28), cfg.locked, juce::Colour(0xffefb379));
      g.setColour(PulseTheme::text); g.drawText(k < (int)in.size() ? juce::String(in[(size_t)k].name) : juce::String(k + 1), cell(0).reduced(2, 0), juce::Justification::centredLeft, true);
      const auto conf = juce::String(pulse::aimix::contentName(s.content)) + " " + juce::String(juce::roundToInt(s.confidence * 100)) + "%";
      g.setColour(s.needsClassification ? juce::Colour(0xffefb379) : PulseTheme::muted); g.drawText(s.needsClassification ? "Classify?" : conf, cell(92).reduced(2, 0), juce::Justification::centredLeft, true);
      const float fader = k < (int)in.size() ? in[(size_t)k].faderDb : 0.f;
      auto level = [](float v) { return v <= -60.f ? juce::String("off") : juce::String(v, 1); };
      g.setColour(PulseTheme::text); g.drawText(level(fader + s.offsetDb) + " > " + level(fader + s.recommendedDb), cell(96).reduced(2, 0), juce::Justification::centredLeft, true);
      g.setColour(std::abs(s.offsetDb) > .05f ? PulseTheme::cyan : PulseTheme::muted); g.drawText(juce::String(s.offsetDb, 1), cell(58).reduced(2, 0), juce::Justification::centredLeft);
      g.setColour(s.owner == pulse::aimix::Owner::AI ? PulseTheme::accent : PulseTheme::muted); g.drawText(pulse::aimix::ownerName(s.owner), cell(70).reduced(2, 0), juce::Justification::centredLeft);
      g.setColour(PulseTheme::text); g.drawText(juce::String(cfg.priority), cell(26), juce::Justification::centred);
    }
    auto foot = footArea();
    g.setColour(PulseTheme::muted); g.setFont(PulseTheme::font(10.5f));
    juce::String text = juce::String(eng.status) + juce::String::formatted(" | target %.1f LUFS | common %+.1f dB", eng.settings.targetLufs, eng.commonOffsetDb());
    const auto note = message.isNotEmpty() ? message : host.restoredNoteText();
    if (note.isNotEmpty()) { g.setColour(juce::Colour(0xffefb379)); text = note; }
    g.drawFittedText(text, foot, juce::Justification::centredLeft, 1, .85f);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(10).withTrimmedTop(26);
    auto row = r.removeFromTop(26);
    if (target.isVisible()) target.setBounds(row.removeFromLeft(150).reduced(1));
    mode.setBounds(row.removeFromLeft(150).reduced(1)); profile.setBounds(row.removeFromLeft(140).reduced(1)); strength.setBounds(row.removeFromLeft(96).reduced(1));
    settingsButton.setBounds(row.removeFromRight(74).reduced(1)); allowFoh.setBounds(row.reduced(2, 0));
    r.removeFromTop(4); row = r.removeFromTop(26);
    for (auto* b : {&learn, &start, &holdButton, &stop, &restore, &undoButton, &applyButton}) b->setBounds(row.removeFromLeft(std::min(68, row.getWidth())).reduced(1));
    holdLoudness.setBounds(row.removeFromLeft(std::min(110, row.getWidth())).reduced(2, 0)); loudness.setBounds(row.reduced(1));
  }
  void mouseDown(const juce::MouseEvent& ev) override {
    auto r = listArea().withTrimmedTop(18); if (!r.contains(ev.getPosition())) return;
    const int k = (ev.y - r.getY()) / rowHeight + scroll; if (!inRange(k)) return;
    const int x = ev.x - r.getX(), nameWidth = std::max(60, r.getWidth() - 398);
    if (x < 28) toggleExcluded(k);
    else if (x < 56) toggleLock(k);
    else if (x >= 56 + nameWidth && x < 56 + nameWidth + 92) {
      juce::PopupMenu m; m.addSectionHeader("Classify this channel");
      for (auto c : {pulse::aimix::Content::Speech, pulse::aimix::Content::Singing, pulse::aimix::Content::Instrument}) m.addItem((int)c, pulse::aimix::contentName(c));
      m.addItem(100, "Automatic");
      juce::Component::SafePointer<AutoMixPanel> self(this); const auto t = current();
      m.showMenuAsync({}, [self, k, t](int id) { if (!self || id <= 0 || self->current() != t) return; self->classify(k, id == 100 ? pulse::aimix::Content::Unknown : (pulse::aimix::Content)id); });
    } else if (x >= r.getWidth() - 26) cyclePriority(k);
    else if (x >= r.getWidth() - 96) toggleManual(k);
  }
  void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
    scroll = juce::jlimit(0, std::max(0, engine().size() - listArea().getHeight() / rowHeight + 1), scroll + (w.deltaY < 0 ? 1 : -1)); repaint();
  }

 private:
  pulse::aimix::Host& host; std::vector<Target> targets;
  juce::ComboBox target, mode, profile, strength; juce::Slider loudness; juce::ToggleButton holdLoudness{"Hold loudness"}, allowFoh{"Allow AI on FOH"};
  juce::TextButton learn{"Learn"}, start{"Start"}, holdButton{"Hold"}, stop{"Stop"}, restore{"Restore"}, undoButton{"Undo"}, applyButton{"Apply"}, settingsButton{"Limits..."};
  juce::String message; int scroll = 0; static constexpr int rowHeight = 20;
  bool inRange(int i) { return i >= 0 && i < engine().size(); }
  juce::Rectangle<int> listArea() const { return getLocalBounds().reduced(10).withTrimmedTop(26 + 26 + 4 + 26 + 6).withTrimmedBottom(20); }
  juce::Rectangle<int> footArea() const { return getLocalBounds().reduced(10).removeFromBottom(18); }
  void syncControls() {
    auto& s = engine().settings;
    profile.setSelectedId(s.profile + 1, juce::dontSendNotification); strength.setSelectedId((int)s.strength + 1, juce::dontSendNotification);
    loudness.setValue(s.targetLufs, juce::dontSendNotification); holdLoudness.setToggleState(s.maintainLoudness, juce::dontSendNotification);
    const bool foh = pulse::aimix::Host::isFoh(current());
    allowFoh.setVisible(foh); allowFoh.setToggleState(host.fohAllowed(), juce::dontSendNotification);
    const bool usable = !foh || host.fohAllowed();
    for (auto* b : {&learn, &holdButton, &stop, &restore}) b->setEnabled(true);
    start.setEnabled(usable || mode.getSelectedId() == 1); applyButton.setEnabled(usable && engine().settings.mode == Mode::Suggest);
    undoButton.setEnabled(engine().canUndo());
  }
  void timerCallback() override { syncControls(); if (isShowing()) repaint(); }
  void showSettings() {
    auto content = std::make_unique<juce::Component>(); content->setSize(320, 190);
    auto& s = engine().settings;
    struct Row { const char* label; float* value; double lo, hi, step, def; };
    static constexpr int n = 5;
    Row rows[n] = {{"Speed (dB/s, 0 = strength)", &s.speedDbPerSecond, 0, 6, .1, 0}, {"Sensitivity (dB, 0 = strength)", &s.sensitivityDb, 0, 6, .1, 0},
                   {"Max balance movement (dB, 0 = strength)", &s.maxMoveDb, 0, 12, .5, 0}, {"Instrument ducking limit (dB)", &s.duckLimitDb, 0, 6, .5, 4},
                   {"Manual hold after a fader move (s, 0 = until released)", &s.manualHoldSeconds, 0, 120, 1, 8}};
    for (int i = 0; i < n; ++i) {
      auto* l = new juce::Label({}, rows[i].label); l->setBounds(8, 6 + i * 36, 304, 14); l->setFont(PulseTheme::font(10.5f)); content->addAndMakeVisible(l);
      auto* sl = new juce::Slider(); sl->setRange(rows[i].lo, rows[i].hi, rows[i].step); sl->setValue(*rows[i].value, juce::dontSendNotification); sl->setTextBoxStyle(juce::Slider::TextBoxRight, false, 50, 18);
      auto* target = rows[i].value; sl->onValueChange = [sl, target] { *target = (float)sl->getValue(); };
      sl->setBounds(8, 20 + i * 36, 304, 18); content->addAndMakeVisible(sl);
    }
    auto* raw = content.release();
    struct Deleter final : juce::Component { std::unique_ptr<juce::Component> body; explicit Deleter(juce::Component* b) : body(b) { addAndMakeVisible(*body); setSize(b->getWidth(), b->getHeight()); }
      ~Deleter() override { for (auto* c : body->getChildren()) delete c; } };
    juce::CallOutBox::launchAsynchronously(std::make_unique<Deleter>(raw), settingsButton.getScreenBounds(), nullptr);
  }
};
