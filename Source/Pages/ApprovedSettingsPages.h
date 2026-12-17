#pragma once
// Approved UI checkpoint 7 (design/approved-ui/input-output.png and routing.png).
//
// DeviceBar     the shared device row: current device, sample rate and buffer (a change asks first, then reopens the
//               same endpoints and channels through Engine::openDevice, which refuses while audio is in use), the
//               Input / Output button and the connection state.
// ApprovedIoPage  Inputs and Outputs side by side. Each lists the device's physical channels (Mono) or pairs (Stereo
//               pairs) with an editable friendly name and an Enabled switch. Enabled is the channel's "offered in
//               selectors" flag (pulse::layout) and the name is the per-device alias: the physical identity (number and
//               driver name) never changes, nothing is routed and the device is not reopened. Every edit is staged
//               until Apply; Cancel discards it. Driver channel activation stays in Driver channels... (Sections).
// ApprovedRoutingPage  one row per channel: source, Mono / Stereo, bus and where the bus reaches an output, with the
//               Main and Broadcast Master outputs beside it. Every change goes through the channel strip's own guarded
//               calls (routing lock, LIVE / recording, feedback) or the engine's master output calls (conflict checks).
#include "../AudioEngine.h"
#include "../MixerStrip.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/SourceMenu.h"
#include "OutputTargetPicker.h"
#include <map>

namespace pulse::approvedui {
inline juce::Font font(float h, bool bold = false) { return PulseTheme::font(h, bold); }
inline void field(juce::TextEditor &t, float h = 17.f) {
  t.getProperties().set("pulseApprovedField", true);
  t.setFont(font(h));
  t.setIndents(14, 0);
  t.setJustification(juce::Justification::centredLeft);
  t.setColour(juce::TextEditor::textColourId, PulseTheme::text);
}
inline void search(juce::TextEditor &t, const juce::String &hint) {
  t.getProperties().set("pulseApprovedSearch", true);
  t.setFont(font(16.5f));
  t.setIndents(40, 0);
  t.setJustification(juce::Justification::centredLeft);
  t.setTextToShowWhenEmpty(hint, PulseTheme::muted);
  t.setTitle(hint);
}
inline void combo(juce::ComboBox &c) { c.getProperties().set("pulseApprovedCombo", true); }

// Outline, primary (accent) or segment button in the approved style.
struct Pill final : juce::Button {
  enum Kind { outline, primary, segment };
  Kind kind;
  float textSize;
  Pill(const juce::String &t, Kind k = outline, float size = 16.5f) : juce::Button(t), kind(k), textSize(size) { setWantsKeyboardFocus(true); }
  void paintButton(juce::Graphics &g, bool hover, bool down) override {
    auto r = getLocalBounds().toFloat().reduced(.5f);
    const bool on = getToggleState();
    juce::Colour fill = kind == primary ? PulseTheme::accent : kind == segment ? (on ? PulseTheme::accent.withAlpha(.55f) : juce::Colours::transparentBlack) : PulseTheme::strip;
    if (!isEnabled())
      fill = kind == primary ? PulseTheme::accent.withAlpha(.35f) : fill.withAlpha(.6f);
    else if (hover)
      fill = fill.brighter(down ? .12f : .06f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, kind == segment ? 5.f : 6.f);
    if (kind == outline) {
      g.setColour(on ? PulseTheme::text.withAlpha(.55f) : PulseTheme::border.brighter(.2f));
      g.drawRoundedRectangle(r, 6.f, 1.f);
    }
    if (hasKeyboardFocus(false)) {
      g.setColour(PulseTheme::accent.brighter(.3f));
      g.drawRoundedRectangle(r.reduced(1.f), 5.f, 1.4f);
    }
    g.setColour(kind == primary ? juce::Colours::white.withAlpha(isEnabled() ? 1.f : .6f) : PulseTheme::text.withAlpha(isEnabled() ? 1.f : .45f));
    g.setFont(font(textSize));
    g.drawFittedText(getButtonText(), getLocalBounds().reduced(8, 0), juce::Justification::centred, 1);
  }
};
// Rounded checkbox.
struct Check final : juce::Button {
  Check() : juce::Button("Enabled") { setClickingTogglesState(true); setWantsKeyboardFocus(true); }
  void paintButton(juce::Graphics &g, bool hover, bool) override {
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre(22.f, 22.f);
    const bool on = getToggleState();
    g.setColour(on ? PulseTheme::accent : juce::Colours::transparentBlack);
    g.fillRoundedRectangle(r, 4.f);
    g.setColour(on ? PulseTheme::accent : PulseTheme::text.withAlpha(isEnabled() ? (hover ? .9f : .7f) : .3f));
    g.drawRoundedRectangle(r.reduced(.75f), 4.f, 1.5f);
    if (on) {
      juce::Path p;
      p.startNewSubPath(r.getX() + 5.f, r.getCentreY());
      p.lineTo(r.getX() + 9.5f, r.getBottom() - 6.f);
      p.lineTo(r.getRight() - 5.f, r.getY() + 6.f);
      g.setColour(juce::Colours::white.withAlpha(isEnabled() ? 1.f : .5f));
      g.strokePath(p, juce::PathStrokeType(2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (hasKeyboardFocus(false)) {
      g.setColour(PulseTheme::accent.brighter(.3f));
      g.drawRoundedRectangle(r.expanded(3.f), 5.f, 1.2f);
    }
  }
};
// A combo-looking cell that opens a menu (or, read only, shows a value).
struct Cell final : juce::Button {
  bool readOnly = false;
  Cell() : juce::Button({}) { setWantsKeyboardFocus(true); }
  void paintButton(juce::Graphics &g, bool hover, bool) override {
    auto r = getLocalBounds().toFloat().reduced(.5f);
    g.setColour(readOnly ? juce::Colours::transparentBlack : PulseTheme::bgPrimary.brighter(hover && isEnabled() ? .06f : .03f));
    g.fillRoundedRectangle(r, 6.f);
    g.setColour(readOnly ? PulseTheme::border.withAlpha(.6f) : hasKeyboardFocus(false) ? PulseTheme::accent : PulseTheme::border.brighter(.2f));
    g.drawRoundedRectangle(r, 6.f, 1.f);
    auto t = getLocalBounds().reduced(14, 0);
    if (!readOnly) {
      auto ch = t.removeFromRight(14).toFloat().getCentre();
      juce::Path v;
      v.startNewSubPath(ch.x - 5.f, ch.y - 2.5f);
      v.lineTo(ch.x, ch.y + 2.5f);
      v.lineTo(ch.x + 5.f, ch.y - 2.5f);
      g.setColour(PulseTheme::icon.withAlpha(isEnabled() ? 1.f : .4f));
      g.strokePath(v, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(PulseTheme::text.withAlpha(isEnabled() ? (readOnly ? .8f : 1.f) : .45f));
    g.setFont(font(17.f));
    g.drawFittedText(getButtonText(), t, juce::Justification::centredLeft, 1, .8f);
  }
};
inline juce::String rateText(double r) {
  if (r <= 0)
    return "-";
  const double k = r / 1000.0;
  return (std::abs(k - std::round(k)) < .001 ? juce::String((int)std::round(k)) : juce::String(k, 1)) + " kHz";
}
} // namespace pulse::approvedui

class DeviceBar final : public juce::Component {
  Engine &e;
  juce::ComboBox device, rate, buffer;
  juce::Array<double> rates;
  juce::Array<int> buffers;
  juce::String shown;
  bool updating = false;
  static constexpr int configureId = 9000;
  void message(const juce::String &m) { juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Audio device", m); }
  // Reopens the current device with the same endpoints and channels at a new rate or buffer. Asks first: the change
  // restarts the audio device. Engine::openDevice refuses while playback, recording or an assigned Broadcast output
  // could be interrupted, and never arms an output or changes a route.
  void reopen(double newRate, int newBuffer) {
    auto *d = e.devices.getCurrentAudioDevice();
    if (!d) {
      refresh(true);
      return;
    }
    const auto what = newRate > 0 ? "sample rate to " + pulse::approvedui::rateText(newRate) : "buffer to " + juce::String(newBuffer) + " samples";
    juce::Component::SafePointer<DeviceBar> self(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle("Change " + juce::String(newRate > 0 ? "sample rate" : "buffer size"))
                                     .withMessage("Change the " + what + "? The audio device restarts; assigned outputs stay as they are.")
                                     .withButton("Change").withButton("Cancel"),
                                 [self, newRate, newBuffer](int r) {
                                   if (!self)
                                     return;
                                   if (r == 1)
                                     self->apply(newRate, newBuffer);
                                   self->refresh(true);
                                 });
  }

public:
  std::function<void()> onConfigure, onInputOutput, beforeRestart, afterRestart;
  pulse::approvedui::Pill io{"Input / Output"};
  juce::String apply(double newRate, int newBuffer) {
    auto *d = e.devices.getCurrentAudioDevice();
    if (!d)
      return "Connect an audio device first.";
    if (!e.canEditInserts()) {
      message("Stop live audio, playback and recording first.");
      return "busy";
    }
    const auto setup = e.devices.getAudioDeviceSetup();
    pulse::devcfg::Request q;
    q.type = e.devices.getCurrentAudioDeviceType();
    q.inputDevice = setup.inputDeviceName;
    q.outputDevice = setup.outputDeviceName;
    q.sampleRate = newRate > 0 ? newRate : d->getCurrentSampleRate();
    q.bufferSize = newBuffer > 0 ? newBuffer : d->getCurrentBufferSizeSamples();
    q.inputs = d->getActiveInputChannels();
    q.outputs = d->getActiveOutputChannels();
    if (beforeRestart)
      beforeRestart();
    const auto error = e.openDevice(q);
    if (afterRestart)
      afterRestart();
    if (error.isNotEmpty())
      message(error);
    refresh(true);
    return error;
  }
  explicit DeviceBar(Engine &engine) : e(engine) {
    for (auto *c : {&device, &rate, &buffer}) {
      pulse::approvedui::combo(*c);
      addAndMakeVisible(*c);
    }
    device.setTitle("Audio device");
    rate.setTitle("Sample rate");
    buffer.setTitle("Buffer size");
    device.setTooltip("The connected audio device. Configure device... chooses another backend, device or channels.");
    rate.setTooltip("Sample rate of the connected device (asks before restarting the device)");
    buffer.setTooltip("Buffer size of the connected device (asks before restarting the device)");
    addAndMakeVisible(io);
    io.setTooltip("Inputs and outputs: friendly names and which channels are offered");
    io.onClick = [this] { if (onInputOutput) onInputOutput(); };
    device.onChange = [this] {
      if (updating)
        return;
      if (device.getSelectedId() == configureId) {
        refresh(true);
        if (onConfigure)
          onConfigure();
      }
    };
    rate.onChange = [this] {
      if (updating)
        return;
      const int i = rate.getSelectedId() - 1;
      auto *d = e.devices.getCurrentAudioDevice();
      if (d && juce::isPositiveAndBelow(i, rates.size()) && std::abs(rates[i] - d->getCurrentSampleRate()) > .5)
        reopen(rates[i], 0);
    };
    buffer.onChange = [this] {
      if (updating)
        return;
      const int i = buffer.getSelectedId() - 1;
      auto *d = e.devices.getCurrentAudioDevice();
      if (d && juce::isPositiveAndBelow(i, buffers.size()) && buffers[i] != d->getCurrentBufferSizeSamples())
        reopen(0, buffers[i]);
    };
    refresh(true);
  }
  bool online() const {
    auto *d = e.devices.getCurrentAudioDevice();
    return d && d->isPlaying() && !e.deviceFault.load();
  }
  juce::String deviceName() const {
    auto *d = e.devices.getCurrentAudioDevice();
    return d ? d->getName() : juce::String("No device");
  }
  juce::String statusText() const { return deviceName() + juce::String::fromUTF8("  \xe2\x80\x93  ") + (online() ? "Online" : e.devices.getCurrentAudioDevice() ? "Not running" : "Offline"); }
  void refresh(bool force = false) {
    auto *d = e.devices.getCurrentAudioDevice();
    const auto key = d ? d->getName() + "|" + juce::String(d->getCurrentSampleRate()) + "|" + juce::String(d->getCurrentBufferSizeSamples()) + "|" + juce::String(e.deviceEpoch.load()) + "|" + juce::String((int)online()) : juce::String("-");
    if (!force && key == shown)
      return;
    if (device.isPopupActive() || rate.isPopupActive() || buffer.isPopupActive())
      return;
    shown = key;
    const juce::ScopedValueSetter<bool> guard(updating, true);
    device.clear(juce::dontSendNotification);
    rate.clear(juce::dontSendNotification);
    buffer.clear(juce::dontSendNotification);
    rates.clear();
    buffers.clear();
    device.addItem(d ? d->getName() : juce::String("No device connected"), 1);
    device.addSeparator();
    device.addItem(juce::String::fromUTF8("Configure device\xe2\x80\xa6"), configureId);
    device.setSelectedId(1, juce::dontSendNotification);
    if (d) {
      rates = d->getAvailableSampleRates();
      buffers = d->getAvailableBufferSizes();
      for (int i = 0; i < rates.size(); ++i)
        rate.addItem(pulse::approvedui::rateText(rates[i]), i + 1);
      for (int i = 0; i < buffers.size(); ++i)
        buffer.addItem(juce::String(buffers[i]) + " samples", i + 1);
      for (int i = 0; i < rates.size(); ++i)
        if (std::abs(rates[i] - d->getCurrentSampleRate()) < .5)
          rate.setSelectedId(i + 1, juce::dontSendNotification);
      for (int i = 0; i < buffers.size(); ++i)
        if (buffers[i] == d->getCurrentBufferSizeSamples())
          buffer.setSelectedId(i + 1, juce::dontSendNotification);
      if (rate.getSelectedId() == 0)
        rate.setText(pulse::approvedui::rateText(d->getCurrentSampleRate()), juce::dontSendNotification);
      if (buffer.getSelectedId() == 0)
        buffer.setText(juce::String(d->getCurrentBufferSizeSamples()) + " samples", juce::dontSendNotification);
    } else {
      rate.setText(juce::String::fromUTF8("\xe2\x80\x93 kHz"), juce::dontSendNotification);
      buffer.setText(juce::String::fromUTF8("\xe2\x80\x93 samples"), juce::dontSendNotification);
    }
    rate.setEnabled(d != nullptr);
    buffer.setEnabled(d != nullptr);
    repaint();
  }
  juce::ComboBox &deviceForTest() { return device; }
  juce::ComboBox &rateForTest() { return rate; }
  juce::ComboBox &bufferForTest() { return buffer; }
  void paint(juce::Graphics &g) override {
    const int x = io.getX() - 18;
    g.setColour(PulseTheme::border);
    g.drawVerticalLine(x, (float)io.getY() + 4.f, (float)io.getBottom() - 4.f);
    auto s = getLocalBounds().withLeft(io.getRight() + 12);
    g.setFont(pulse::approvedui::font(17.f));
    const auto t = statusText();
    const int w = std::min(s.getWidth() - 20, (int)juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), t) + 4);
    auto text = s.removeFromRight(w);
    g.setColour(PulseTheme::text);
    g.drawFittedText(t, text, juce::Justification::centredRight, 1, .8f);
    g.setColour(online() ? juce::Colour(0xff3ccf7a) : e.deviceFault.load() ? juce::Colour(0xfff0b33b) : PulseTheme::muted);
    g.fillEllipse((float)text.getX() - 18.f, (float)getHeight() * .5f - 6.f, 12.f, 12.f);
  }
  void resized() override {
    auto r = getLocalBounds();
    const int w = r.getWidth();
    device.setBounds(r.removeFromLeft(juce::jlimit(160, 240, w * 18 / 100)));
    r.removeFromLeft(14);
    rate.setBounds(r.removeFromLeft(juce::jlimit(110, 148, w * 11 / 100)));
    r.removeFromLeft(14);
    buffer.setBounds(r.removeFromLeft(juce::jlimit(140, 182, w * 14 / 100)));
    r.removeFromLeft(76);
    io.setBounds(r.removeFromLeft(144).reduced(0, 0));
  }
};

// One side (inputs or outputs) of the Input / Output page, with staged edits.
class IoPanel final : public juce::Component, private juce::ListBoxModel {
  Engine &e;
  const bool input;
  pulse::layout::Device dev;
  pulse::layout::Layout staged;
  std::map<std::pair<bool, int>, juce::String> names; // staged friendly names (pair?, index)
  juce::String deviceKey;
  bool pairs = false;
  std::vector<pulse::layout::Row> shown;
  juce::ListBox list;
  juce::TextEditor find;
  pulse::approvedui::Pill monoView{"Mono", pulse::approvedui::Pill::segment, 16.f}, pairView{"Stereo pairs", pulse::approvedui::Pill::segment, 16.f}, all{"All"}, none{"None"};
  juce::Rectangle<int> headerRow, titleArea;

  struct RowView final : juce::Component {
    IoPanel &p;
    pulse::layout::Row row;
    juce::TextEditor name;
    pulse::approvedui::Check on;
    explicit RowView(IoPanel &panel) : p(panel) {
      pulse::approvedui::field(name);
      name.setInputRestrictions(pulse::io::Aliases::maxAliasLength);
      name.setTitle("Friendly name");
      name.onTextChange = [this] { p.stageName(row, name.getText()); };
      name.onReturnKey = [this] { name.giveAwayKeyboardFocus(); };
      on.onClick = [this] { p.stageOffered(row, on.getToggleState()); };
      addAndMakeVisible(name);
      addAndMakeVisible(on);
    }
    void update(const pulse::layout::Row &r) {
      row = r;
      if (!name.hasKeyboardFocus(true))
        name.setText(p.nameFor(r), juce::dontSendNotification);
      name.setTextToShowWhenEmpty(p.driverName(r), PulseTheme::muted);
      name.setTooltip(p.identity(r));
      on.setToggleState(p.offered(r), juce::dontSendNotification);
      on.setEnabled(r.driverEnabled);
      on.setTitle((input() ? "Enable input " : "Enable output ") + p.number(r));
      on.setTooltip(r.driverEnabled ? (r.pair ? "Offer this pair as a Stereo source in selectors" : "Offer this channel as a Mono source in selectors")
                                    : "Off in the driver: enable it with Driver channels... (Sections)");
      repaint();
    }
    bool input() const { return p.input; }
    void paint(juce::Graphics &g) override {
      g.setColour(PulseTheme::border.withAlpha(.5f));
      g.drawHorizontalLine(getHeight() - 1, 0.f, (float)getWidth());
      g.setColour(PulseTheme::text.withAlpha(row.driverEnabled ? 1.f : .45f));
      g.setFont(pulse::approvedui::font(17.f));
      g.drawText(p.number(row), juce::Rectangle<int>(10, 0, 60, getHeight()), juce::Justification::centredLeft, false);
    }
    void resized() override {
      auto r = getLocalBounds();
      const int w = r.getWidth();
      on.setBounds(r.removeFromRight(std::max(70, w * 22 / 100)).withSizeKeepingCentre(32, 32).translated(-std::max(0, w * 22 / 100 - 70) / 4, 0));
      r.removeFromLeft(std::max(70, w * 13 / 100));
      name.setBounds(r.removeFromLeft(std::min(r.getWidth() - 10, w * 60 / 100)).reduced(0, 5));
    }
  };
  int getNumRows() override { return (int)shown.size(); }
  void paintListBoxItem(int, juce::Graphics &, int, int, bool) override {}
  juce::Component *refreshComponentForRow(int row, bool, juce::Component *existing) override {
    auto *v = dynamic_cast<RowView *>(existing);
    if (!juce::isPositiveAndBelow(row, (int)shown.size())) {
      delete existing;
      return nullptr;
    }
    if (!v) {
      delete existing;
      v = new RowView(*this);
    }
    v->update(shown[(size_t)row]);
    return v;
  }
  juce::String engineName(const pulse::layout::Row &r) const {
    if (r.pair)
      return r.index < dev.pairAliases.size() ? dev.pairAliases[r.index] : juce::String();
    return r.index < dev.aliases.size() ? dev.aliases[r.index] : juce::String();
  }
  void rebuild() {
    shown.clear();
    const auto term = find.getText().trim();
    for (auto &r : pulse::layout::rows(dev)) {
      if (r.pair != pairs)
        continue;
      if (term.isNotEmpty() && !(number(r) + " " + nameFor(r) + " " + driverName(r)).containsIgnoreCase(term))
        continue;
      shown.push_back(r);
    }
    list.updateContent();
    list.repaint();
    updateButtons();
    repaint();
  }
  void updateButtons() {
    monoView.setToggleState(!pairs, juce::dontSendNotification);
    pairView.setToggleState(pairs, juce::dontSendNotification);
    bool any = false;
    for (auto &r : shown)
      any |= r.driverEnabled;
    all.setEnabled(any);
    none.setEnabled(any);
    if (onChanged)
      onChanged();
  }
  void setVisibleRows(bool on) {
    for (auto &r : shown)
      if (r.driverEnabled)
        (r.pair ? staged.pairOff : staged.monoOff).setBit(r.index, !on);
    list.updateContent();
    list.repaint();
    updateButtons();
    repaint();
  }

public:
  std::function<void()> onChanged;
  IoPanel(Engine &engine, bool inputs) : e(engine), input(inputs), list(inputs ? "Inputs" : "Outputs", this) {
    pulse::approvedui::search(find, input ? juce::String::fromUTF8("Search inputs\xe2\x80\xa6") : juce::String::fromUTF8("Search outputs\xe2\x80\xa6"));
    find.onTextChange = [this] { rebuild(); };
    monoView.onClick = [this] { pairs = false; rebuild(); };
    pairView.onClick = [this] { pairs = true; rebuild(); };
    all.setTooltip("Enable every listed channel the driver has enabled (staged until Apply)");
    none.setTooltip("Disable every listed channel (staged until Apply)");
    all.onClick = [this] { setVisibleRows(true); };
    none.onClick = [this] { setVisibleRows(false); };
    list.setRowHeight(43);
    list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    for (auto *c : std::array<juce::Component *, 6>{&list, &find, &monoView, &pairView, &all, &none})
      addAndMakeVisible(c);
    reload();
  }
  ~IoPanel() override { list.setModel(nullptr); }
  // Staged state
  juce::String number(const pulse::layout::Row &r) const { return r.pair ? juce::String(2 * r.index + 1) + "/" + juce::String(2 * r.index + 2) : juce::String(r.index + 1); }
  juce::String driverName(const pulse::layout::Row &r) const {
    auto n = [&](int c) { return c < dev.driverNames.size() ? dev.driverNames[c] : juce::String(); };
    if (r.pair)
      return n(2 * r.index) + " / " + n(2 * r.index + 1);
    return n(r.index).isNotEmpty() ? n(r.index) : pulse::layout::channelNumberName(input, r.index);
  }
  juce::String identity(const pulse::layout::Row &r) const {
    return juce::String(input ? "Input " : "Output ") + number(r) + " | driver: " + driverName(r) + (r.driverEnabled ? juce::String() : juce::String(" (off in the driver)"));
  }
  juce::String nameFor(const pulse::layout::Row &r) const {
    auto it = names.find({r.pair, r.index});
    return it != names.end() ? it->second : engineName(r);
  }
  bool offered(const pulse::layout::Row &r) const { return r.pair ? staged.pair(r.index) : staged.mono(r.index); }
  void stageName(const pulse::layout::Row &r, const juce::String &t) {
    if (t == engineName(r))
      names.erase({r.pair, r.index});
    else
      names[{r.pair, r.index}] = t;
    updateButtons();
  }
  void stageOffered(const pulse::layout::Row &r, bool on) {
    (r.pair ? staged.pairOff : staged.monoOff).setBit(r.index, !on);
    updateButtons();
    repaint();
  }
  bool dirty() const { return staged != dev.layout || !names.empty(); }
  int available() const {
    int n = 0;
    for (auto &r : pulse::layout::rows(dev))
      n += (r.pair == pairs && r.driverEnabled) ? 1 : 0;
    return n;
  }
  int enabledCount() const {
    int n = 0;
    for (auto &r : pulse::layout::rows(dev))
      n += (r.pair == pairs && r.driverEnabled && offered(r)) ? 1 : 0;
    return n;
  }
  // Applies the staged layout and names. Returns an error, or empty.
  juce::String apply() {
    if (!e.devices.getCurrentAudioDevice() || e.deviceEndpointName(input).isEmpty())
      return "Connect an audio device with " + juce::String(input ? "inputs" : "outputs") + " first: names and channels are kept per device.";
    juce::String error;
    if (staged != dev.layout && !e.setChannelLayout(input, staged))
      error = "The channel selection could not be saved.";
    for (auto &[k, v] : names) {
      const bool ok = k.first ? e.setPairAlias(input, k.second, v) : e.setChannelAlias(input, k.second, v);
      if (!ok)
        error = "A name could not be saved (the settings folder is not writable).";
    }
    names.clear();
    reload();
    return error;
  }
  void reload() {
    dev = e.layoutDevice(input);
    staged = dev.layout;
    names.clear();
    auto *d = e.devices.getCurrentAudioDevice();
    deviceKey = d ? e.devices.getCurrentAudioDeviceType() + "|" + e.deviceEndpointName(input) : juce::String();
    rebuild();
  }
  // Follows device and layout changes made elsewhere. Staged edits survive unless the device itself changed.
  int shownSerial = -1;
  juce::String refresh() {
    auto *d = e.devices.getCurrentAudioDevice();
    const auto key = d ? e.devices.getCurrentAudioDeviceType() + "|" + e.deviceEndpointName(input) : juce::String();
    if (key != deviceKey) {
      const bool lost = dirty();
      reload();
      shownSerial = e.layoutSerial.load();
      return lost ? "The device changed: staged changes were discarded." : juce::String();
    }
    if (shownSerial != e.layoutSerial.load()) {
      shownSerial = e.layoutSerial.load();
      if (!dirty())
        reload();
      else {
        dev = e.layoutDevice(input);
        rebuild();
      }
    }
    return {};
  }
  // Test hooks
  void setPairsViewForTest(bool p) { (p ? pairView : monoView).onClick(); }
  int rowsForTest() const { return (int)shown.size(); }
  pulse::layout::Row rowForTest(int i) const { return shown[(size_t)i]; }
  void setSearchForTest(const juce::String &s) {
    find.setText(s, false);
    rebuild();
  }
  void allForTest(bool on) { (on ? all : none).onClick(); }
  pulse::layout::Layout stagedForTest() const { return staged; }
  void setDeviceForTest(const pulse::layout::Device &d) { dev = d; staged = d.layout; names.clear(); rebuild(); }
  void paint(juce::Graphics &g) override {
    auto card = getLocalBounds().toFloat().reduced(.5f);
    g.setColour(PulseTheme::panel);
    g.fillRoundedRectangle(card, 8.f);
    g.setColour(PulseTheme::border);
    g.drawRoundedRectangle(card, 8.f, 1.f);
    g.setColour(PulseTheme::text);
    g.setFont(pulse::approvedui::font(21.f, true));
    g.drawText(input ? "Inputs" : "Outputs", titleArea, juce::Justification::centredLeft, false);
    const auto counts = juce::String(available()) + juce::String::fromUTF8(" available  \xc2\xb7  ") + juce::String(enabledCount()) + " enabled";
    g.setFont(pulse::approvedui::font(16.5f));
    g.setColour(PulseTheme::text.withAlpha(.9f));
    g.drawText(counts, titleArea.withLeft(pairView.getRight() + 8), juce::Justification::centredRight, false);
    {
      auto seg = monoView.getBounds().getUnion(pairView.getBounds()).toFloat().expanded(2.f);
      g.setColour(PulseTheme::strip);
      g.fillRoundedRectangle(seg, 6.f);
      g.setColour(PulseTheme::border.brighter(.2f));
      g.drawRoundedRectangle(seg, 6.f, 1.f);
    }
    g.setColour(PulseTheme::strip);
    g.fillRoundedRectangle(headerRow.toFloat(), 6.f);
    g.setColour(PulseTheme::text);
    g.setFont(pulse::approvedui::font(17.f));
    const int w = headerRow.getWidth();
    g.drawText("#", headerRow.withTrimmedLeft(16).withWidth(40), juce::Justification::centredLeft, false);
    g.drawText("Friendly Name", headerRow.withTrimmedLeft(std::max(70, w * 13 / 100)).withWidth(200), juce::Justification::centredLeft, false);
    g.drawText("Enabled", headerRow.withLeft(headerRow.getRight() - std::max(70, w * 22 / 100) - 10).withWidth(std::max(70, w * 22 / 100)), juce::Justification::centred, false);
    if (shown.empty()) {
      g.setColour(PulseTheme::muted);
      g.setFont(pulse::approvedui::font(16.f));
      g.drawFittedText(dev.span == 0 ? juce::String(e.devices.getCurrentAudioDevice() ? (input ? "This device has no inputs." : "This device has no outputs.") : "No audio device connected. Choose one in Audio Devices.")
                                     : juce::String("Nothing matches the search."),
                       list.getBounds().reduced(16).removeFromTop(60), juce::Justification::centredLeft, 2);
    }
  }
  void resized() override {
    auto r = getLocalBounds().reduced(17, 0);
    r.removeFromTop(16);
    titleArea = r.removeFromTop(36);
    {
      auto t = titleArea;
      t.removeFromLeft(128);
      monoView.setBounds(t.removeFromLeft(80).reduced(2, 3));
      pairView.setBounds(t.removeFromLeft(116).reduced(2, 3));
    }
    r.removeFromTop(20);
    auto row = r.removeFromTop(36);
    none.setBounds(row.removeFromRight(76));
    row.removeFromRight(14);
    all.setBounds(row.removeFromRight(68));
    row.removeFromRight(34);
    find.setBounds(row);
    r.removeFromTop(20);
    headerRow = r.removeFromTop(42);
    list.setBounds(r.withTrimmedBottom(12));
  }
};

class ApprovedIoPage final : public juce::Component {
  Engine &e;
  juce::String note;

public:
  DeviceBar bar;
  IoPanel inputs, outputs;
  pulse::approvedui::Pill cancel{"Cancel"}, apply{"Apply", pulse::approvedui::Pill::primary};
  explicit ApprovedIoPage(Engine &engine) : e(engine), bar(engine), inputs(engine, true), outputs(engine, false) {
    setOpaque(true);
    bar.io.setToggleState(true, juce::dontSendNotification);
    for (auto *c : std::array<juce::Component *, 5>{&bar, &inputs, &outputs, &cancel, &apply})
      addAndMakeVisible(c);
    apply.setTooltip("Apply the staged names and enabled channels. Routes are not changed and the device is not reopened.");
    cancel.setTooltip("Discard the staged changes");
    apply.onClick = [this] {
      auto a = inputs.dirty() ? inputs.apply() : juce::String();
      auto b = outputs.dirty() ? outputs.apply() : juce::String();
      note = a.isNotEmpty() ? a : b;
      update();
    };
    cancel.onClick = [this] {
      inputs.reload();
      outputs.reload();
      note.clear();
      update();
    };
    inputs.onChanged = outputs.onChanged = [this] { update(); };
    update();
  }
  bool dirty() const { return inputs.dirty() || outputs.dirty(); }
  void update() {
    apply.setEnabled(dirty());
    cancel.setEnabled(dirty());
    repaint(getLocalBounds().removeFromBottom(90));
  }
  void refresh() {
    bar.refresh();
    auto a = inputs.refresh(), b = outputs.refresh();
    if (a.isNotEmpty() || b.isNotEmpty())
      note = a.isNotEmpty() ? a : b;
    update();
  }
  juce::String footerText() const {
    if (note.isNotEmpty())
      return note;
    return dirty() ? juce::String("Changes are staged: Apply saves them, Cancel discards them. Routes are not changed and the device is not reopened.")
                   : juce::String("Names and enabled channels apply to channel and output selectors. Physical channel numbers never change.");
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    auto card = getLocalBounds().toFloat().reduced(.5f);
    g.setColour(PulseTheme::panel.darker(.08f));
    g.fillRoundedRectangle(card, 8.f);
    g.setColour(PulseTheme::border);
    g.drawRoundedRectangle(card, 8.f, 1.f);
    auto foot = getLocalBounds().reduced(24, 0).removeFromBottom(78);
    g.drawHorizontalLine(foot.getY(), (float)foot.getX(), (float)foot.getRight());
    g.setColour(note.isNotEmpty() ? juce::Colour(0xfff0b33b) : PulseTheme::text.withAlpha(.9f));
    g.setFont(pulse::approvedui::font(16.f));
    g.drawFittedText(footerText(), foot.withRight(cancel.getX() - 16), juce::Justification::centredLeft, 2, .85f);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(22, 0);
    r.removeFromTop(30);
    bar.setBounds(r.removeFromTop(48));
    r.removeFromTop(28);
    auto foot = r.removeFromBottom(78);
    apply.setBounds(foot.removeFromRight(100).withSizeKeepingCentre(100, 42));
    foot.removeFromRight(22);
    cancel.setBounds(foot.removeFromRight(106).withSizeKeepingCentre(106, 42));
    r.removeFromBottom(16);
    r = r.withTrimmedLeft(-10).withTrimmedRight(-10);
    const int gap = 18;
    auto left = r.removeFromLeft((r.getWidth() - gap) / 2);
    r.removeFromLeft(gap);
    inputs.setBounds(left);
    outputs.setBounds(r);
  }
};

// ---------------------------------------------------------------------------------------------------------------
class ApprovedRoutingPage final : public juce::Component, private juce::ListBoxModel {
  Engine &e;
  juce::OwnedArray<Strip> &strips;
  juce::ComboBox mainOut, broadcastOut;
  juce::StringArray outNames;
  juce::String note;
  juce::ListBox list{"Channel routing", this};
  juce::Rectangle<int> header, side;
  static juce::String busOutputText(Engine &e, Strip &s, int b) {
    if (b < 0 || b >= B)
      return "-";
    const int t = e.busOutput[(size_t)b].load();
    const int direct = e.busDirect[(size_t)b].first.load();
    const bool mono = e.busDirect[(size_t)b].mono.load();
    juce::String d = direct >= 0 ? (mono ? "Out " + juce::String(direct + 1) : "Out " + juce::String(direct + 1) + juce::String::fromUTF8("\xe2\x80\x93") + juce::String(direct + 2)) : juce::String();
    juce::String path = t == pulse::routing::toMain ? juce::String("Main") : t == pulse::routing::toNone ? juce::String() : s.busDisplayName(t);
    if (path.isEmpty())
      return d.isNotEmpty() ? d : juce::String("No output");
    return d.isNotEmpty() ? path + " + " + d : path;
  }
  struct RowView final : juce::Component {
    ApprovedRoutingPage &p;
    int index = -1;
    pulse::approvedui::Cell source, format, bus, output;
    explicit RowView(ApprovedRoutingPage &page) : p(page) {
      output.readOnly = true;
      source.setTitle("Source");
      format.setTitle("Format");
      bus.setTitle("Bus");
      output.setTitle("Output (via the bus)");
      output.setTooltip("Channels reach outputs through their bus. Change bus outputs and direct outputs in Sections > Buses & flow.");
      source.onClick = [this] { p.sourceMenu(index, source); };
      format.onClick = [this] { p.formatMenu(index, format); };
      bus.onClick = [this] { p.busMenu(index, bus); };
      for (auto *c : {&source, &format, &bus, &output})
        addAndMakeVisible(c);
    }
    void update(int i) {
      index = i;
      auto *s = p.strip(i);
      if (!s)
        return;
      source.setButtonText(s->sourceChoices ? s->source.getText() : s->input.getText());
      format.setButtonText(s->isStereo() ? "Stereo" : "Mono");
      const int b = s->c.bus.load();
      bus.setButtonText(s->busDisplayName(b));
      output.setButtonText(busOutputText(p.e, *s, b));
      source.setTooltip("Input of " + s->name.getText());
      repaint();
    }
    void paint(juce::Graphics &g) override {
      auto *s = p.strip(index);
      if (!s)
        return;
      g.setColour(PulseTheme::border.withAlpha(.5f));
      g.drawHorizontalLine(getHeight() - 1, 0.f, (float)getWidth());
      g.setColour(getChannelColour(s->c));
      g.fillRoundedRectangle(10.f, getHeight() * .5f - 15.f, 4.f, 30.f, 2.f);
      g.setColour(PulseTheme::text);
      g.setFont(pulse::approvedui::font(18.f));
      g.drawFittedText(s->name.getText(), juce::Rectangle<int>(34, 0, source.getX() - 40, getHeight()), juce::Justification::centredLeft, 1, .85f);
    }
    void resized() override {
      const auto c = p.columns(getWidth());
      auto cell = [&](juce::Component &x, int from, int width) { x.setBounds(juce::Rectangle<int>(from, 0, width, getHeight()).reduced(0, 9)); };
      const bool tight = getWidth() < 800;
      cell(source, c[0], c[1] - c[0] - (tight ? 8 : 30));
      cell(format, c[1], c[2] - c[1] - (tight ? 8 : 42));
      cell(bus, c[2], c[3] - c[2] - (tight ? 8 : 34));
      cell(output, c[3], getWidth() - c[3]);
    }
  };
  int getNumRows() override { return e.channelCount(); }
  void paintListBoxItem(int, juce::Graphics &, int, int, bool) override {}
  juce::Component *refreshComponentForRow(int row, bool, juce::Component *existing) override {
    auto *v = dynamic_cast<RowView *>(existing);
    if (!juce::isPositiveAndBelow(row, e.channelCount())) {
      delete existing;
      return nullptr;
    }
    if (!v) {
      delete existing;
      v = new RowView(*this);
    }
    v->update(row);
    return v;
  }
  void applyMaster(bool broadcast) {
    auto &box = broadcast ? broadcastOut : mainOut;
    const int logical = broadcast ? Engine::broadcastLogical : 0;
    const int current = broadcast ? e.broadcastPair.load() : e.masterPair.load();
    int pair = -1;
    if (pulse::ioui::isMonoItem(box.getSelectedId())) {
      juce::String why;
      pair = e.outputTargetPair(pulse::io::Target{box.getSelectedId() - pulse::ioui::monoBase, -1}, &why);
      if (pair < 0) {
        note = why.isNotEmpty() ? why : juce::String("That output cannot be used.");
        refreshMasters(true);
        repaint();
        return;
      }
    } else {
      if (pulse::ioui::intercept(box, e, logical, current))
        return;
      const int id = box.getSelectedId();
      if (id <= 0)
        return;
      pair = id - 2;
    }
    const auto why = e.outputRouteRefusal(logical, pair);
    const bool ok = broadcast ? e.setBroadcastPair(pair) : e.setOutputPair(0, pair);
    note = ok ? juce::String() : why.isNotEmpty() ? why : juce::String("That output cannot be used.");
    refreshMasters(true);
    repaint();
  }
  void refreshMasters(bool force) {
    const auto names = e.activeChannelNames(false);
    const auto key = pulse::ioui::key(names, e);
    if (force || key != outNames || mainOut.getNumItems() == 0) {
      outNames = key;
      pulse::ioui::fill(mainOut, e, names, "No output (internal only)");
      pulse::ioui::fill(broadcastOut, e, names, "No output (internal only)");
    }
    if (!mainOut.isPopupActive())
      pulse::ioui::select(mainOut, e, e.masterPair.load(), names);
    if (!broadcastOut.isPopupActive())
      pulse::ioui::select(broadcastOut, e, e.broadcastPair.load(), names);
  }

public:
  DeviceBar bar;
  ApprovedRoutingPage(Engine &engine, juce::OwnedArray<Strip> &s) : e(engine), strips(s), bar(engine) {
    setOpaque(true);
    list.setRowHeight(63);
    list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    for (auto *c : std::array<juce::Component *, 4>{&bar, &list, &mainOut, &broadcastOut})
      addAndMakeVisible(c);
    for (auto *c : {&mainOut, &broadcastOut})
      pulse::approvedui::combo(*c);
    mainOut.setTitle("Main Master output");
    broadcastOut.setTitle("Broadcast Master output");
    mainOut.setTooltip("Main Master output pair, mono output or No output. Main is processed either way.");
    broadcastOut.setTooltip("Broadcast Master output, independent of Main. No output keeps Broadcast processing internally.");
    mainOut.onChange = [this] { applyMaster(false); };
    broadcastOut.onChange = [this] { applyMaster(true); };
    refresh(true);
  }
  ~ApprovedRoutingPage() override { list.setModel(nullptr); }
  Strip *strip(int i) const { return juce::isPositiveAndBelow(i, std::min(strips.size(), e.channelCount())) ? strips[i] : nullptr; }
  // Column starts (Source, Format, Bus, Output). Below 800 px the columns are proportional so nothing leaves the row.
  std::array<int, 4> columns(int w) const {
    if (w < 800)
      return {w * 23 / 100, w * 50 / 100, w * 66 / 100, w * 83 / 100};
    return {std::max(150, w * 18 / 100), std::max(330, w * 39 / 100), std::max(480, w * 58 / 100), std::max(640, w * 82 / 100)};
  }
  bool narrow = false; // Main / Broadcast outputs below the table instead of beside it
  void sourceMenu(int i, juce::Component &target) {
    auto *s = strip(i);
    if (!s)
      return;
    if (!s->sourceChoices) {
      s->showRouteMenu(&target);
      return;
    }
    auto choices = s->sourceChoices(s->c.source.load(), s->c.rightSource.load());
    juce::PopupMenu m;
    pulse::srcui::addChoices(m, choices, 1, s->c.source.load(), s->c.rightSource.load(), true);
    juce::Component::SafePointer<ApprovedRoutingPage> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), [self, i, choices](int id) {
      if (!self || id <= 0 || id > (int)choices.size())
        return;
      if (auto *st = self->strip(i))
        st->assignSource(choices[(size_t)id - 1].left, choices[(size_t)id - 1].right);
      self->refresh(true);
    });
  }
  // Mono keeps the left input; Stereo uses the offered pair that starts at it (or the next one).
  juce::String setFormat(int i, bool stereo) {
    auto *s = strip(i);
    if (!s || s->isStereo() == stereo)
      return {};
    if (!stereo)
      return s->assignSource(s->c.source.load(), -1) ? juce::String() : juce::String("refused");
    if (!s->sourceChoices)
      return "Stereo needs a pair source.";
    const int l = s->c.source.load();
    for (auto &c : s->sourceChoices(l, -1))
      if (c.stereo() && c.left == l)
        return s->assignSource(c.left, c.right) ? juce::String() : juce::String("refused");
    return "No stereo pair starts at this input. Enable the pair in Input / Output, or choose a stereo source.";
  }
  void formatMenu(int i, juce::Component &target) {
    auto *s = strip(i);
    if (!s)
      return;
    juce::PopupMenu m;
    m.addItem(1, "Mono", true, !s->isStereo());
    m.addItem(2, "Stereo", true, s->isStereo());
    juce::Component::SafePointer<ApprovedRoutingPage> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), [self, i](int id) {
      if (!self || id <= 0)
        return;
      const auto why = self->setFormat(i, id == 2);
      if (why.isNotEmpty() && why != "refused")
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "Format", why);
      self->refresh(true);
    });
  }
  void busMenu(int i, juce::Component &target) {
    auto *s = strip(i);
    if (!s)
      return;
    juce::PopupMenu m;
    for (int b = 0; b < B; ++b)
      m.addItem(b + 1, s->busDisplayName(b), true, s->c.bus.load() == b);
    juce::Component::SafePointer<ApprovedRoutingPage> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), [self, i](int id) {
      if (!self || id <= 0)
        return;
      if (auto *st = self->strip(i))
        st->chooseBus(id - 1);
      self->refresh(true);
    });
  }
  int shownChannels = -1;
  juce::uint32 lastTick = 0;
  void refresh(bool force = false) {
    bar.refresh(force);
    refreshMasters(force);
    const auto now = juce::Time::getMillisecondCounter();
    if (force || shownChannels != e.channelCount() || now - lastTick > 500) {
      lastTick = now;
      shownChannels = e.channelCount();
      list.updateContent();
      for (int r = 0; r < e.channelCount(); ++r)
        if (auto *v = dynamic_cast<RowView *>(list.getComponentForRowNumber(r)))
          v->update(r);
    }
  }
  // Test hooks
  juce::ComboBox &mainOutputForTest() { return mainOut; }
  juce::ComboBox &broadcastOutputForTest() { return broadcastOut; }
  juce::String noteForTest() const { return note; }
  juce::String rowTextForTest(int row, int column) {
    list.updateContent();
    auto *v = dynamic_cast<RowView *>(list.getComponentForRowNumber(row));
    if (!v)
      return {};
    v->update(row);
    return std::array<pulse::approvedui::Cell *, 4>{&v->source, &v->format, &v->bus, &v->output}[(size_t)juce::jlimit(0, 3, column)]->getButtonText();
  }
  void chooseBusForTest(int row, int b) {
    if (auto *s = strip(row))
      s->chooseBus(b);
    refresh(true);
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    auto card = getLocalBounds().toFloat().reduced(.5f);
    g.setColour(PulseTheme::panel.darker(.08f));
    g.fillRoundedRectangle(card, 8.f);
    g.setColour(PulseTheme::border);
    g.drawRoundedRectangle(card, 8.f, 1.f);
    g.setColour(PulseTheme::strip);
    g.fillRoundedRectangle(header.toFloat(), 6.f);
    const auto c = columns(header.getWidth());
    g.setColour(PulseTheme::text);
    g.setFont(pulse::approvedui::font(18.f));
    const char *n[] = {"Source", "Format", "Bus", "Output"};
    for (int k = 0; k < 4; ++k)
      g.drawFittedText(n[k], juce::Rectangle<int>(header.getX() + c[(size_t)k], header.getY(), (k < 3 ? c[(size_t)k + 1] : header.getWidth()) - c[(size_t)k] - 4, header.getHeight()), juce::Justification::centredLeft, 1, .8f);
    g.setColour(PulseTheme::border);
    if (narrow)
      g.drawHorizontalLine(side.getY() - 10, (float)side.getX(), (float)side.getRight());
    else {
      g.drawVerticalLine(side.getX() - 14, (float)header.getY(), (float)getHeight() - 26.f);
      g.drawHorizontalLine(header.getY(), (float)side.getX() + 14.f, (float)side.getRight());
    }
    g.setColour(PulseTheme::text);
    g.setFont(pulse::approvedui::font(19.f, false));
    g.drawText("Main", mainOut.getBounds().translated(0, -46).withHeight(36), juce::Justification::centredLeft, false);
    g.drawText("Broadcast", broadcastOut.getBounds().translated(0, -46).withHeight(36), juce::Justification::centredLeft, false);
    if (note.isNotEmpty()) {
      g.setColour(juce::Colour(0xfff0b33b));
      g.setFont(pulse::approvedui::font(15.5f));
      g.drawFittedText(note, narrow ? side.withTop(broadcastOut.getBottom() + 4).withHeight(22) : side.withTop(broadcastOut.getBottom() + 18).withHeight(90), juce::Justification::topLeft, narrow ? 1 : 4);
    }
  }
  void resized() override {
    auto r = getLocalBounds().reduced(22, 0);
    r.removeFromTop(30);
    bar.setBounds(r.removeFromTop(48));
    r.removeFromTop(34);
    narrow = r.getWidth() < 900;
    if (narrow) {
      r.removeFromBottom(14);
      side = r.removeFromBottom(122);
      r.removeFromBottom(20);
      auto s = side.withTrimmedTop(40).removeFromTop(44);
      mainOut.setBounds(s.removeFromLeft((s.getWidth() - 20) / 2));
      s.removeFromLeft(20);
      broadcastOut.setBounds(s);
    }
    else
      side = r.removeFromRight(juce::jlimit(240, 334, r.getWidth() * 22 / 100));
    if (!narrow)
      r.removeFromRight(28);
    header = r.removeFromTop(52);
    list.setBounds(header.getX(), header.getBottom(), header.getWidth(), r.getHeight() - (narrow ? 0 : 20));
    if (!narrow) {
      auto s = side.withTrimmedLeft(14);
      s.removeFromTop(58);
      mainOut.setBounds(s.removeFromTop(44));
      s.removeFromTop(70);
      broadcastOut.setBounds(s.removeFromTop(44));
    }
  }
};
