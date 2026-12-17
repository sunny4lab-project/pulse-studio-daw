#pragma once
// Approved Live Performance mixer bank (design/approved-ui/live-performance.png, lower half).
// Bus strips (the buses channels are assigned to): pan, fader, meter, M and S. DCA strips: fader, meter of their
// member channels, M. Master: fader, meter, M. Bus and master faders drive the mixer's own bus / master sliders, and
// pan, mute and solo run the mixer bus strips' own handlers, so Live and the Mixer stay one set of controls. DCAs set
// Engine::dcaGain / dcaMute exactly as the Stage DCA controls do. Buses have no record arm and DCAs and the master have
// no pan in this engine, so those controls are not drawn (design/approved-ui/README.md: do not fake unsupported controls).
#include "../AudioEngine.h"
#include "ConsoleOutputStrip.h"
#include "StripParts.h"
#include "VerticalStereoMeter.h"
#include "ApprovedIcons.h"

class LiveBank final : public juce::Component, private juce::Timer {
public:
  enum class Kind { bus, dca, master };
  static const char *dcaLabel(int d) { return pulse::live::dcaLabel(d); }

private:
  Engine &e;
  std::array<juce::Slider, B> &busSliders;
  juce::Slider &masterSlider;
  juce::OwnedArray<ConsoleOutputStrip> &outs;
  struct LStrip final : juce::Component {
    LiveBank &o;
    Kind kind;
    int index;
    juce::Slider fader, pan;
    juce::TextButton m{"M"}, s{"S"};
    juce::Label readout;
    PulseMeter::Hold hold;
    pulse::strip::Approved lay;
    bool syncing = false;
    LStrip(LiveBank &owner, Kind k, int i) : o(owner), kind(k), index(i) {
      fader.setSliderStyle(juce::Slider::LinearVertical);
      pulse::strip::styleFader(fader);
      fader.getProperties().set("pulseApproved", true);
      fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
      fader.setTitle(name() + " fader");
      if (kind == Kind::dca)
        fader.setRange(-60.0, 0.0, .1);
      else {
        auto &src = kind == Kind::master ? o.masterSlider : o.busSliders[(size_t)index];
        fader.setRange(src.getRange(), src.getInterval());
        fader.setSkewFactor(src.getSkewFactor());
        fader.setDoubleClickReturnValue(true, 0.0);
      }
      fader.onValueChange = [this] {
        if (syncing)
          return;
        apply();
        updateReadout();
      };
      pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
      pan.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
      pan.setRange(-1.0, 1.0, .01);
      pan.setDoubleClickReturnValue(true, 0.0);
      pan.getProperties().set("pulseApproved", true);
      pan.setTitle(name() + " pan");
      pan.onValueChange = [this] {
        if (!syncing && kind == Kind::bus && juce::isPositiveAndBelow(index, o.outs.size()))
          o.outs[index]->setPanForTest((float)pan.getValue());
      };
      for (auto *b : {&m, &s}) {
        b->getProperties().set("pulseApproved", true);
        b->setClickingTogglesState(true);
      }
      m.setTitle(name() + " mute");
      s.setTitle(name() + " solo");
      m.onClick = [this] { applyMute(m.getToggleState()); };
      s.onClick = [this] {
        if (kind == Kind::bus && juce::isPositiveAndBelow(index, o.outs.size()))
          o.outs[index]->setSoloForTest(s.getToggleState());
      };
      readout.setJustificationType(juce::Justification::centred);
      readout.setFont(PulseTheme::font(15.5f));
      readout.setColour(juce::Label::textColourId, PulseTheme::text.withAlpha(.85f));
      readout.setEditable(false, true, false);
      readout.setTooltip("Fader level. Double-click to type a value.");
      readout.onTextChange = [this] {
        const auto t = readout.getText();
        fader.setValue(t.trim().startsWithIgnoreCase("-inf") ? fader.getMinimum() : t.retainCharacters("+-0123456789.").getDoubleValue(), juce::sendNotificationSync);
        updateReadout();
      };
      addAndMakeVisible(fader);
      addAndMakeVisible(readout);
      addAndMakeVisible(m);
      if (kind == Kind::bus) {
        addAndMakeVisible(pan);
        addAndMakeVisible(s);
      }
      sync();
    }
    juce::String name() const {
      if (kind == Kind::master)
        return "Master";
      if (kind == Kind::dca)
        return dcaLabel(index);
      return o.busLabel ? o.busLabel(index) : busName(index);
    }
    juce::Colour colour() const {
      if (kind == Kind::master)
        return PulseTheme::muted;
      if (kind == Kind::bus && juce::isPositiveAndBelow(index, o.outs.size()))
        return o.outs[index]->busColour();
      const juce::uint32 c[] = {0xff8d6ee0, 0xffe0609a, 0xfff08a5d, 0xfff2d544, 0xff4fd0d8, 0xff6aa7ff, 0xffb48af0, 0xff94a3b8};
      return juce::Colour(c[index % 8]);
    }
    void apply() {
      if (kind == Kind::dca)
        o.e.dcaGain[(size_t)index] = juce::Decibels::decibelsToGain((float)fader.getValue(), -60.f);
      else
        (kind == Kind::master ? o.masterSlider : o.busSliders[(size_t)index]).setValue(fader.getValue(), juce::sendNotificationSync);
    }
    void applyMute(bool on) {
      if (kind == Kind::dca)
        o.e.dcaMute[(size_t)index] = on;
      else {
        const int k = kind == Kind::master ? B : index;
        if (juce::isPositiveAndBelow(k, o.outs.size()))
          o.outs[k]->setMuteForTest(on);
      }
    }
    void updateReadout() {
      if (readout.isBeingEdited())
        return;
      const auto t = pulse::strip::approvedDb(fader.getValue(), fader.getMinimum());
      if (readout.getText() != t)
        readout.setText(t, juce::dontSendNotification);
    }
    void sync() {
      const juce::ScopedValueSetter<bool> guard(syncing, true);
      if (!fader.isMouseButtonDown()) {
        const double v = kind == Kind::dca ? juce::Decibels::gainToDecibels(o.e.dcaGain[(size_t)index].load(), -60.f)
                                           : (kind == Kind::master ? o.masterSlider : o.busSliders[(size_t)index]).getValue();
        if (std::abs(v - fader.getValue()) > 1e-4)
          fader.setValue(v, juce::dontSendNotification);
      }
      if (kind == Kind::bus && !pan.isMouseButtonDown())
        pan.setValue(o.e.busPan[(size_t)index].load(), juce::dontSendNotification);
      const bool muted = kind == Kind::dca ? o.e.dcaMute[(size_t)index].load() : kind == Kind::master ? o.e.masterMute.load() : o.e.busMute[(size_t)index].load();
      m.setToggleState(muted, juce::dontSendNotification);
      if (kind == Kind::bus)
        s.setToggleState(o.e.busSolo[(size_t)index].load(), juce::dontSendNotification);
      updateReadout();
    }
    std::pair<float, float> level() const {
      if (kind == Kind::master)
        return {o.e.masterLeft.load(), o.e.masterRight.load()};
      if (kind == Kind::bus)
        return {o.e.busLeft[(size_t)index].load(), o.e.busRight[(size_t)index].load()};
      float l = 0.f, r = 0.f; // DCA: the loudest member channel (display only, message thread)
      for (int c = 0; c < o.e.channelCount(); ++c)
        if (o.e.ch[c].dca.load() == index) {
          l = std::max(l, o.e.ch[c].postL.load());
          r = std::max(r, o.e.ch[c].postR.load());
        }
      return {l, r};
    }
    void paint(juce::Graphics &g) override {
      auto r = getLocalBounds().toFloat().reduced(.5f);
      g.setColour(PulseTheme::strip);
      g.fillRoundedRectangle(r, 6.f);
      g.setColour(PulseTheme::border.withAlpha(.85f));
      g.drawRoundedRectangle(r, 6.f, 1.f);
      g.setColour(PulseTheme::text);
      g.setFont(PulseTheme::font(17.5f));
      g.drawFittedText(name(), lay.name, juce::Justification::centred, 1, .8f);
      g.setColour(colour());
      g.fillRoundedRectangle(lay.bar.toFloat(), 2.f);
      if (kind == Kind::bus && !lay.panLabels.isEmpty()) {
        g.setColour(PulseTheme::muted);
        g.setFont(PulseTheme::font(12.5f));
        g.drawText("L", lay.panLabels.withWidth(16), juce::Justification::centredLeft, false);
        g.drawText("R", lay.panLabels.withTrimmedLeft(lay.panLabels.getWidth() - 16), juce::Justification::centredRight, false);
      }
      const auto lv = level();
      PulseMeter::drawStereoHold(g, lay.meter, lv.first, lv.second, hold, 20);
    }
    void resized() override {
      lay = pulse::strip::approvedLayout(getLocalBounds(), false, 0, false, true, true, 0, kind == Kind::bus);
      if (kind == Kind::bus)
        pan.setBounds(lay.pan);
      fader.setBounds(lay.fader);
      readout.setBounds(lay.readout);
      if (kind == Kind::bus)
        pulse::strip::placeApprovedButtons(lay.buttons, {&m, &s});
      else
        pulse::strip::placeApprovedButtons(lay.buttons, {&m});
    }
  };
  juce::OwnedArray<LStrip> buses, dcas;
  std::unique_ptr<LStrip> master;
  juce::Rectangle<int> dcaArea;
  std::vector<int> shownBuses;
  int busKey = -1;
  void timerCallback() override {
    if (isShowing())
      syncNow();
  }

public:
  void syncNow() {
    rebuildBuses(false);
    for (auto *s : buses)
      s->sync(), s->repaint(s->lay.meter);
    for (auto *s : dcas)
      if (s->isVisible())
        s->sync(), s->repaint(s->lay.meter);
    master->sync();
    master->repaint(master->lay.meter);
  }

private:
  // Buses that at least one channel is assigned to (the bank reflows when that changes).
  void rebuildBuses(bool force) {
    std::vector<int> used;
    int key = 0;
    for (int b = 0; b < B; ++b) {
      bool any = false;
      for (int c = 0; c < e.channelCount() && !any; ++c)
        any = e.ch[c].bus.load() == b;
      if (any) {
        used.push_back(b);
        key |= 1 << b;
      }
    }
    if (!force && key == busKey)
      return;
    busKey = key;
    shownBuses = used;
    for (int i = 0; i < buses.size(); ++i)
      buses[i]->setVisible(std::find(used.begin(), used.end(), buses[i]->index) != used.end());
    resized();
  }

public:
  std::function<juce::String(int)> busLabel;
  std::array<bool, Engine::dcaCount> dcaShown{{true, true, true, true, false, false, false, false}};
  LiveBank(Engine &engine, std::array<juce::Slider, B> &sliders, juce::Slider &masterFader, juce::OwnedArray<ConsoleOutputStrip> &busStrips)
      : e(engine), busSliders(sliders), masterSlider(masterFader), outs(busStrips) {
    for (int b = 0; b < B; ++b)
      addChildComponent(buses.add(new LStrip(*this, Kind::bus, b)));
    for (int d = 0; d < Engine::dcaCount; ++d)
      addChildComponent(dcas.add(new LStrip(*this, Kind::dca, d)));
    master = std::make_unique<LStrip>(*this, Kind::master, -1);
    addAndMakeVisible(*master);
    rebuildBuses(true);
    startTimerHz(30);
  }
  ~LiveBank() override { stopTimer(); }
  void setDcaShown(int d, bool on) {
    if (!juce::isPositiveAndBelow(d, Engine::dcaCount))
      return;
    dcaShown[(size_t)d] = on;
    resized();
  }
  void refreshNames() {
    for (auto *s : buses)
      s->repaint();
  }
  // Test hooks
  int visibleBusCountForTest() const { return (int)shownBuses.size(); }
  int visibleDcaCountForTest() const {
    int n = 0;
    for (auto *s : dcas)
      n += s->isVisible() ? 1 : 0;
    return n;
  }
  juce::Slider *busFaderForTest(int b) {
    for (auto *s : buses)
      if (s->index == b)
        return &s->fader;
    return nullptr;
  }
  juce::Slider &dcaFaderForTest(int d) { return dcas[d]->fader; }
  juce::Button &dcaMuteForTest(int d) { return dcas[d]->m; }
  juce::Button *busSoloForTest(int b) {
    for (auto *s : buses)
      if (s->index == b)
        return &s->s;
    return nullptr;
  }
  juce::Slider &masterFaderForTest() { return master->fader; }
  void rebuildForTest() { rebuildBuses(true); }
  void paint(juce::Graphics &g) override {
    if (!dcaArea.isEmpty()) {
      g.setColour(PulseTheme::border);
      g.drawVerticalLine(dcaArea.getX() - 9, (float)dcaArea.getY(), (float)dcaArea.getBottom());
      g.setColour(PulseTheme::muted);
      g.setFont(PulseTheme::font(16.f));
      g.drawText("DCA", dcaArea.getX() + 2, dcaArea.getY() - 2, 80, 24, juce::Justification::centredLeft, false);
    }
    if (master) {
      g.setColour(PulseTheme::border);
      g.drawVerticalLine(master->getX() - 9, (float)getY() * 0.f, (float)getHeight());
    }
  }
  void resized() override {
    auto r = getLocalBounds();
    int nd = 0;
    for (int d = 0; d < Engine::dcaCount; ++d)
      nd += dcaShown[(size_t)d] ? 1 : 0;
    const int nb = (int)shownBuses.size();
    const int masterW = juce::jlimit(110, 146, r.getWidth() / 11);
    master->setBounds(r.removeFromRight(masterW));
    r.removeFromRight(18);
    const int gap = r.getWidth() < 900 ? 4 : 6;
    // Bus strips are wider than DCA strips (design: about 160 and 100 px); both shrink together to fill the bank.
    const int avail = r.getWidth() - (nd > 0 ? 18 : 0);
    const double unit = (nb * 1.6 + nd * 1.0) > 0 ? (double)(avail - gap * std::max(0, nb + nd - 1)) / (nb * 1.6 + nd * 1.0) : 0.0;
    const int bw = juce::jlimit(52, 170, (int)(unit * 1.6)), dw = juce::jlimit(44, 104, (int)unit);
    for (auto *s : buses)
      if (s->isVisible()) {
        s->setBounds(r.removeFromLeft(bw));
        r.removeFromLeft(gap);
      }
    if (nd > 0) {
      r.removeFromLeft(18 - gap);
      dcaArea = r.withWidth(nd * dw + (nd - 1) * gap);
      auto d = dcaArea.withTrimmedTop(26);
      for (int k = 0; k < dcas.size(); ++k) {
        auto *s = dcas[k];
        s->setVisible(dcaShown[(size_t)k]);
        if (s->isVisible()) {
          s->setBounds(d.removeFromLeft(dw));
          d.removeFromLeft(gap);
        }
      }
    } else {
      dcaArea = {};
      for (auto *s : dcas)
        s->setVisible(false);
    }
    repaint();
  }
};
