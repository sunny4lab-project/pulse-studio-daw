#pragma once
// Broadcast automation lane editor: channel gain and pan, broadcast buses and the
// broadcast master. Double-click to add a point, drag to move it (it stays between its
// neighbours), right-click for delete / mute, Delete removes the selected point.
// Edits take effect at once in Read and Touch; a lane being recorded cannot be edited.
// "Follow tempo (bars)" makes a lane tempo-relative: its points stay on their bars when tempo or meter changes.
#include <juce_gui_basics/juce_gui_basics.h>
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"

class AutomationLaneEditor : public juce::Component, private juce::Timer {
 public:
  static constexpr int busTarget = 1000, masterTarget = 2000;
  AutomationLaneEditor(Engine& engine, std::function<juce::String(int)> names) : e(engine), channelName(std::move(names)) {
    for (auto* c : std::array<juce::Component*, 5>{&target, &parameter, &clear, &hint, &followTempo}) addAndMakeVisible(c);
    followTempo.setTooltip("Keep this lane's points on their bars when the tempo or meter changes (points are stored in bars)");
    followTempo.onClick = [this] { setFollowTempo(followTempo.getToggleState()); };
    PulseTheme::style(hint, 11, false, PulseTheme::muted);
    hint.setText("Double-click to add a point. Drag to move. Right-click a point to delete it or toggle mute.", juce::dontSendNotification);
    target.onChange = [this] { selected = -1; fillParameters(); refreshFollow(); repaint(); };
    parameter.onChange = [this] { selected = -1; repaint(); };
    clear.onClick = [this] { if (auto* L = lanes()) { if (L->writing(lane())) return; L->clearRange(lane(), 0.0, pulse::bcauto::maxSeconds); selected = -1; repaint(); } };
    fillTargets();
    setWantsKeyboardFocus(true);
    startTimerHz(15);
  }
  void selectTarget(int id) { target.setSelectedId(id, juce::sendNotificationSync); }
  void selectParameter(bool panLane) { parameter.setSelectedId(panLane ? 2 : 1, juce::sendNotificationSync); }

  // Test and UI helpers, also used by the context menu.
  bool addPointAt(double t, float value) {
    auto* L = lanes(); if (!L) return false;
    float db = 0.f, pan = 0.f; bool mute = false;
    if (!L->valueAt(lane(), t, db, mute, pan)) { db = currentDb(); pan = currentPan(); mute = false; }
    if (panLane()) pan = value; else db = value;
    nameLane();
    const bool ok = L->setPoint(lane(), {t, db, mute, pan});
    if (ok && panLane()) L->setPanAutomated(lane(), true);
    if (ok) selected = L->pointNear(lane(), t, 1e-6);
    repaint();
    return ok;
  }
  bool moveSelected(double t, float value) {
    auto* L = lanes(); if (!L || selected < 0) return false;
    auto* l = L->lane(lane()); if (!l || selected >= (int)l->points.size()) return false;
    const auto q = l->points[(std::size_t)selected];
    const bool ok = L->movePoint(lane(), selected, t, panLane() ? q.db : value, panLane() ? value : q.pan);
    if (ok && panLane()) L->setPanAutomated(lane(), true);
    repaint();
    return ok;
  }
  // Tempo-relative lane (bars) or time-based (seconds); points keep their current time when switched.
  bool setFollowTempo(bool on) {
    auto* L = lanes(); if (!L) return false;
    e.syncAutomationTempo();
    const bool ok = L->setTempoRelative(lane(), on);
    if (ok) nameLane();
    refreshFollow(); repaint();
    return ok;
  }
  bool deleteSelected() {
    auto* L = lanes(); if (!L || selected < 0) return false;
    const bool ok = L->removePoint(lane(), selected);
    selected = -1; repaint();
    return ok;
  }

  void paint(juce::Graphics& g) override {
    g.fillAll(PulseTheme::bgPrimary);
    auto r = graph();
    g.setColour(pulse::look::c(0xff15181c)); g.fillRect(r);
    g.setColour(PulseTheme::border); g.drawRect(r);
    g.setFont(10.f);
    const double span = timeSpan();
    for (int k = 0; k <= 10; ++k) {
      const double t = span * k / 10.0; const int x = xAt(t);
      g.setColour(pulse::look::c(0xff262b31)); g.drawVerticalLine(x, (float)r.getY(), (float)r.getBottom());
      juce::String label = juce::String(t, 1) + " s";
      if (followTempo.getToggleState()) { int bar = 1, beat = 1; e.tempo().barBeatAt(t, bar, beat); label = "bar " + juce::String(bar) + "." + juce::String(beat); }
      g.setColour(PulseTheme::muted); g.drawText(label, x + 2, r.getBottom() + 2, 60, 12, juce::Justification::centredLeft);
    }
    for (float v : panLane() ? std::vector<float>{-1.f, 0.f, 1.f} : std::vector<float>{0.f, -12.f, -24.f, -48.f}) {
      const int y = yAt(v);
      g.setColour(pulse::look::c(0xff262b31)); g.drawHorizontalLine(y, (float)r.getX(), (float)r.getRight());
      g.setColour(PulseTheme::muted);
      g.drawText(panLane() ? (v < 0 ? "L" : v > 0 ? "R" : "C") : juce::String((int)v) + " dB", r.getX() + 3, y - 12, 50, 12, juce::Justification::centredLeft);
    }
    e.syncAutomationTempo();
    auto* L = lanes(); auto* l = L ? L->lane(lane()) : nullptr;
    if (l && !l->points.empty()) {
      juce::Path path; bool first = true;
      for (auto& q : l->points) { const float x = (float)xAt(L->secondsOf(*l, q.t)), y = (float)yAt(value(q)); if (first) { path.startNewSubPath((float)r.getX(), y); first = false; } path.lineTo(x, y); }
      path.lineTo((float)r.getRight(), (float)yAt(value(l->points.back())));
      g.setColour(PulseTheme::cyan); g.strokePath(path, juce::PathStrokeType(1.6f));
      for (int i = 0; i < (int)l->points.size(); ++i) {
        const auto& q = l->points[(std::size_t)i];
        auto dot = juce::Rectangle<float>(7, 7).withCentre({(float)xAt(L->secondsOf(*l, q.t)), (float)yAt(value(q))});
        g.setColour(q.mute ? pulse::look::c(0xffd65b5b) : i == selected ? PulseTheme::accent : PulseTheme::text);
        g.fillEllipse(dot);
      }
    } else {
      g.setColour(PulseTheme::muted); g.drawText("Empty lane", r, juce::Justification::centred);
    }
    if (L && L->writing(lane())) { g.setColour(pulse::look::c(0xffd65b5b)); g.drawText("Recording - editing is paused", r.reduced(6), juce::Justification::topRight); }
    const double now = e.transport.getCurrentPosition();
    if (now <= span) { g.setColour(PulseTheme::playhead); g.drawVerticalLine(xAt(now), (float)r.getY(), (float)r.getBottom()); }
  }
  void resized() override {
    auto r = getLocalBounds().reduced(10);
    auto top = r.removeFromTop(28);
    target.setBounds(top.removeFromLeft(260).reduced(2));
    parameter.setBounds(top.removeFromLeft(120).reduced(2));
    clear.setBounds(top.removeFromRight(110).reduced(2));
    followTempo.setBounds(top.removeFromRight(170).reduced(2));
    hint.setBounds(r.removeFromBottom(20));
  }
  void mouseDown(const juce::MouseEvent& ev) override {
    grabKeyboardFocus();
    auto* L = lanes(); if (!L || !graph().contains(ev.getPosition()) || L->writing(lane())) return;
    selected = hit(ev.getPosition());
    if (ev.mods.isPopupMenu() && selected >= 0) {
      juce::PopupMenu m; m.addItem(1, "Delete point"); m.addItem(2, "Toggle mute at this point");
      juce::Component::SafePointer<AutomationLaneEditor> self(this); const int which = selected, ch = lane(); const auto* lanesAt = L;
      m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, which, ch, lanesAt](int id) {
        if (!self || self->lanes() != lanesAt || self->lane() != ch) return;
        auto* L2 = self->lanes(); auto* l = L2->lane(ch); if (!l || which >= (int)l->points.size()) return;
        if (id == 1) { self->selected = which; self->deleteSelected(); }
        else if (id == 2) { auto q = l->points[(std::size_t)which]; q.t = L2->secondsOf(*l, q.t); q.mute = !q.mute; L2->setPoint(ch, q); self->repaint(); }
      });
      return;
    }
    repaint();
  }
  void mouseDrag(const juce::MouseEvent& ev) override { if (selected >= 0 && !ev.mods.isPopupMenu()) moveSelected(timeAt(ev.x), valueAt(ev.y)); }
  void mouseDoubleClick(const juce::MouseEvent& ev) override {
    auto* L = lanes(); if (!L || !graph().contains(ev.getPosition()) || L->writing(lane()) || hit(ev.getPosition()) >= 0) return;
    addPointAt(timeAt(ev.x), valueAt(ev.y));
  }
  bool keyPressed(const juce::KeyPress& k) override {
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) return deleteSelected();
    return false;
  }

  int currentTarget() const { return target.getSelectedId(); }
  bool panLane() const { return parameter.getSelectedId() == 2; }
  pulse::bcauto::Lanes* lanes() {
    const int id = target.getSelectedId();
    if (id >= 1 && id <= e.broadcastAutomation.size()) return &e.broadcastAutomation;
    if ((id >= busTarget && id < busTarget + B) || id == masterTarget) return &e.broadcastMixAutomation;
    return nullptr;
  }
  int lane() const {
    const int id = target.getSelectedId();
    if (id >= 1 && id < busTarget) return id - 1;
    if (id >= busTarget && id < busTarget + B) return id - busTarget;
    if (id == masterTarget) return B;
    return -1;
  }
  int selectedPoint() const { return selected; }

 private:
  Engine& e;
  std::function<juce::String(int)> channelName;
  juce::ComboBox target, parameter;
  juce::TextButton clear{"Clear lane"};
  juce::ToggleButton followTempo{"Follow tempo (bars)"};
  juce::Label hint;
  int selected = -1;
  unsigned shownRevision = 0;
  void timerCallback() override {
    const unsigned rev = e.broadcastAutomation.revision() * 31u + e.broadcastMixAutomation.revision();
    if (rev != shownRevision || e.transport.isPlaying()) { shownRevision = rev; repaint(); }
    if (target.getNumItems() != e.broadcastChannelCount() + B + 1) fillTargets();
    refreshFollow();
  }
  void fillTargets() {
    const int keep = target.getSelectedId();
    target.clear(juce::dontSendNotification);
    for (int i = 0; i < e.broadcastChannelCount() && i < e.broadcastAutomation.size(); ++i) target.addItem((channelName ? channelName(i) : "CH " + juce::String(i + 1)), i + 1);
    for (int b = 0; b < B; ++b) target.addItem("Broadcast bus " + juce::String(b + 1), busTarget + b);
    target.addItem("Broadcast master", masterTarget);
    target.setSelectedId(keep > 0 && target.indexOfItemId(keep) >= 0 ? keep : (target.getNumItems() ? target.getItemId(0) : 0), juce::dontSendNotification);
    fillParameters();
  }
  void fillParameters() {
    const int keep = parameter.getSelectedId();
    parameter.clear(juce::dontSendNotification);
    parameter.addItem("Gain", 1);
    if (target.getSelectedId() >= 1 && target.getSelectedId() < busTarget) parameter.addItem("Pan", 2);
    parameter.setSelectedId(keep == 2 && parameter.getNumItems() == 2 ? 2 : 1, juce::dontSendNotification);
  }
  void nameLane() {
    auto* L = lanes(); if (!L) return; auto* l = L->lane(lane()); if (!l || !l->name.empty()) return;
    const int id = target.getSelectedId();
    L->setName(lane(), (id < busTarget ? (channelName ? channelName(lane()) : juce::String()) : id == masterTarget ? juce::String("Master") : "Bus " + juce::String(lane() + 1)).toStdString());
  }
  float currentDb() const {
    const int id = target.getSelectedId();
    const float g = id >= 1 && id < busTarget && lane() < e.broadcastChannelCount() ? e.broadcastChannel(lane()).broadcastGain.load()
                  : id == masterTarget ? e.broadcastMasterGain.load() : id >= busTarget ? e.broadcastBusGain[(size_t)juce::jlimit(0, B - 1, lane())].load() : 1.f;
    return juce::Decibels::gainToDecibels(g, -60.f);
  }
  float currentPan() const { const int id = target.getSelectedId(); return id >= 1 && id < busTarget && lane() < e.broadcastChannelCount() ? e.broadcastChannel(lane()).broadcastPan.load() : 0.f; }
  void refreshFollow() {
    auto* L = lanes();
    followTempo.setToggleState(L && L->tempoRelative(lane()), juce::dontSendNotification);
    followTempo.setEnabled(L && !L->writing(lane()));
  }
  float value(const pulse::bcauto::Point& q) const { return panLane() ? q.pan : q.db; }
  juce::Rectangle<int> graph() const { return getLocalBounds().reduced(10).withTrimmedTop(36).withTrimmedBottom(36); }
  double timeSpan() const {
    double span = std::max(30.0, e.transport.getLengthInSeconds());
    auto* self = const_cast<AutomationLaneEditor*>(this);
    if (auto* L = self->lanes()) if (auto* l = L->lane(lane())) if (!l->points.empty()) span = std::max(span, L->secondsOf(*l, l->points.back().t) + 5.0);
    return span;
  }
  int xAt(double t) const { auto r = graph(); return r.getX() + (int)std::lround(r.getWidth() * t / timeSpan()); }
  double timeAt(int x) const { auto r = graph(); return juce::jlimit(0.0, pulse::bcauto::maxSeconds, (double)(x - r.getX()) / std::max(1, r.getWidth()) * timeSpan()); }
  float lo() const { return panLane() ? -1.f : pulse::bcauto::minDb; }
  float hi() const { return panLane() ? 1.f : pulse::bcauto::maxDb; }
  int yAt(float v) const { auto r = graph(); return r.getBottom() - (int)std::lround(r.getHeight() * (juce::jlimit(lo(), hi(), v) - lo()) / (hi() - lo())); }
  float valueAt(int y) const { auto r = graph(); return juce::jlimit(lo(), hi(), lo() + (hi() - lo()) * (float)(r.getBottom() - y) / (float)std::max(1, r.getHeight())); }
  int hit(juce::Point<int> p) {
    auto* L = lanes(); auto* l = L ? L->lane(lane()) : nullptr; if (!l) return -1;
    for (int i = (int)l->points.size() - 1; i >= 0; --i) {
      const auto& q = l->points[(std::size_t)i];
      if (std::abs(xAt(L->secondsOf(*l, q.t)) - p.x) <= 6 && std::abs(yAt(value(q)) - p.y) <= 6) return i;
    }
    return -1;
  }
};
