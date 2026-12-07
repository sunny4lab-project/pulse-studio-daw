#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/ChromeCache.h"
// Preflight screen: selecting a driver or endpoint never opens it.
// Opening is explicit so the user can choose a compatible rate and buffer first.
//
// Layout ("hardware front panel", operator-approved option C): a recessed status display
// shows the backend, device, rate, buffer, channels and connection state at a glance;
// compact two-column selectors sit below it, with Refresh and Connect bottom-right.
class DeviceConnectPanel final : public juce::Component {
  Engine &e;
  juce::ComboBox backend, input, output, sampleRate, bufferSize, inputCount, outputCount;
  juce::Label header, note;
  std::array<juce::Label, 7> labels;
  juce::TextEditor report;
  juce::TextButton refresh{"Refresh"}, connect{"Connect"}, advanced{"Advanced settings"}, back{"Back to connection"};
  juce::StringArray backendNames, inputNames, outputNames;
  std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
  bool shared = false, embedded = false;
  // Status display
  juce::Rectangle<int> display;
  juce::String statusDevice, statusFormat, statusState;
  bool statusOnline = false;
  juce::AudioIODeviceType *selectedType() {
    for (auto *t : e.devices.getAvailableDeviceTypes())
      if (t->getTypeName() == backend.getText())
        return t;
    return nullptr;
  }
  static void fill(juce::ComboBox &box, const juce::StringArray &names, const juce::String &selected, bool allowNone) {
    box.clear(juce::dontSendNotification);
    if (allowNone)
      box.addItem("<none>", 1);
    for (int i = 0; i < names.size(); ++i)
      box.addItem(names[i], i + 2);
    int index = names.indexOf(selected);
    box.setSelectedId(index >= 0 ? index + 2 : allowNone ? 1 : 0, juce::dontSendNotification);
  }
  static juce::String selectedName(const juce::ComboBox &box, const juce::StringArray &names) {
    int i = box.getSelectedId() - 2;
    return juce::isPositiveAndBelow(i, names.size()) ? names[i] : juce::String();
  }
  void endpoints(const juce::String &in = {}, const juce::String &out = {}) {
    inputNames.clear();
    outputNames.clear();
    shared = false;
    if (auto *t = selectedType()) {
      inputNames = t->getDeviceNames(true);
      outputNames = t->getDeviceNames(false);
      shared = !t->hasSeparateInputsAndOutputs();
    }
    fill(output, outputNames, out, true);
    fill(input, inputNames, in, true);
    if (shared) {
      auto name = selectedName(output, outputNames);
      int idx = inputNames.indexOf(name);
      input.setSelectedId(idx >= 0 ? idx + 2 : 1, juce::dontSendNotification);
    }
    input.setEnabled(!shared);
    connect.setEnabled(!outputNames.isEmpty());
    updateStatus();
  }
  void inventory() {
    if (!e.canEditInserts()) {
      report.setText("Stop live audio, playback and recording before scanning.", false);
      return;
    }
    auto oldType = backend.getText(), oldIn = selectedName(input, inputNames), oldOut = selectedName(output, outputNames);
    e.discoverAudioDevices(true);
    backendNames = e.registeredAudioBackends();
    fill(backend, backendNames, oldType, false);
    if (!backend.getSelectedId() && !backendNames.isEmpty())
      backend.setSelectedId(2, juce::dontSendNotification);
    endpoints(oldIn, oldOut);
  }
  void showResult(const juce::String &error) {
    if (error.isNotEmpty()) {
      report.setText(error + "\n\nTry the interface's default rate/buffer, 2 inputs and 2 outputs. Close other audio applications, check the "
                             "manufacturer's driver and hardware clock, then retry. No alternate device will be opened automatically.",
                     false);
      updateStatus();
      return;
    }
    auto *d = e.devices.getCurrentAudioDevice();
    if (d && d->isPlaying())
      report.setText("Connected. Verify routing, then enable LIVE manually.", false);
    else
      report.setText("Choose the audio backend and output device, then Connect. No audio device is opened by selection alone.", false);
    advanced.setEnabled(d && d->isPlaying());
    updateStatus();
  }
  void setAdvanced(bool enabled) {
    if (enabled) {
      if (!e.canEditInserts() || !e.devices.getCurrentAudioDevice())
        return;
      selector = std::make_unique<juce::AudioDeviceSelectorComponent>(e.devices, 0, 4096, 2, pulse::maxOutputChannels, false, false, true, false);
      addAndMakeVisible(*selector);
    } else
      selector.reset();
    for (auto *box : {&backend, &input, &output, &sampleRate, &bufferSize, &inputCount, &outputCount})
      box->setVisible(!enabled);
    for (auto &l : labels)
      l.setVisible(!enabled);
    labels[6].setVisible(false); // input and output counts share the "In / out" label
    for (auto *c : std::array<juce::Component *, 4>{&report, &refresh, &connect, &advanced})
      c->setVisible(!enabled);
    if (embedded)
      advanced.setVisible(false);
    back.setVisible(enabled);
    resized();
    repaint();
    if (!enabled)
      showResult(e.deviceError);
  }
  static void choices(juce::ComboBox &box, const juce::StringArray &names, int selected) {
    for (int i = 0; i < names.size(); ++i)
      box.addItem(names[i], i + 1);
    box.setSelectedId(selected, juce::dontSendNotification);
  }
  static juce::Font displayFont(float size) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
  }

public:
  std::function<void()> beforeConnect, afterConnect;
  explicit DeviceConnectPanel(Engine &engine, bool inlineView = false) : e(engine), embedded(inlineView) {
    // The title lives in the card's header band ("Audio interface"), not in a large label.
    header.setText("Audio interface", juce::dontSendNotification);
    PulseTheme::style(header, 12, true);
    addChildComponent(header);
    note.setText("Select the interface and startup parameters before opening the driver.", juce::dontSendNotification);
    addChildComponent(note);
    const char *names[] = {"Backend", "Input", "Output", "Rate", "Buffer", "In / out", ""};
    juce::ComboBox *boxes[] = {&backend, &input, &output, &sampleRate, &bufferSize, &inputCount, &outputCount};
    const char *titles[] = {"Audio backend", "Input device", "Output / shared device", "Sample rate (Hz)", "Buffer (samples)", "Input channels", "Output channels"};
    for (int i = 0; i < 7; ++i) {
      labels[(size_t)i].setText(names[i], juce::dontSendNotification);
      PulseTheme::style(labels[(size_t)i], 11, false, PulseTheme::muted);
      addAndMakeVisible(labels[(size_t)i]);
      boxes[i]->setTitle(titles[i]);
      boxes[i]->setTooltip(titles[i]);
      addAndMakeVisible(*boxes[i]);
    }
    labels[6].setVisible(false);
    choices(sampleRate, {"Driver default", "44100", "48000", "88200", "96000", "176400", "192000"}, 1);
    choices(bufferSize, {"Driver default", "64", "128", "256", "512", "1024", "2048"}, 1);
    choices(inputCount, {"0", "1", "2", "4", "8", "16", "24", "32", "48", "64", "128", "256"}, 3);
    choices(outputCount, {"2", "4", "6", "8", "16", "24", "32", "48", "64", "128", "256"}, 1);
    outputCount.setEditableText(true);
    sampleRate.setEditableText(true);
    bufferSize.setEditableText(true);
    inputCount.setEditableText(true);
    for (auto *box : {&input, &sampleRate, &bufferSize, &inputCount, &outputCount})
      box->onChange = [this] { updateStatus(); };
    report.setMultiLine(true);
    report.setReadOnly(true);
    report.setScrollbarsShown(true);
    report.setFont(PulseTheme::font(11.f));
    report.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::textColourId, PulseTheme::muted);
    addAndMakeVisible(report);
    connect.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2f4227));
    connect.setColour(juce::TextButton::textColourOffId, PulseTheme::accent);
    for (auto *b : {&refresh, &connect, &advanced, &back})
      addAndMakeVisible(*b);
    refresh.setTooltip("Rescan audio backends and devices");
    back.setVisible(false);
    refresh.onClick = [this] { inventory(); };
    backend.onChange = [this] { endpoints(); };
    output.onChange = [this] {
      if (shared) {
        int idx = inputNames.indexOf(selectedName(output, outputNames));
        input.setSelectedId(idx >= 0 ? idx + 2 : 1, juce::dontSendNotification);
      }
      updateStatus();
    };
    connect.onClick = [this] {
      if (!e.canEditInserts()) {
        showResult("Stop live audio, playback and recording first.");
        return;
      }
      if (beforeConnect)
        beforeConnect();
      auto in = selectedName(input, inputNames), out = selectedName(output, outputNames);
      auto error = e.openSelectedDevice(backend.getText(), in, out, sampleRate.getText().getDoubleValue(), bufferSize.getText().getIntValue(),
                                        in.isEmpty() ? 0 : inputCount.getText().getIntValue(), outputCount.getText().getIntValue());
      advanced.setEnabled(error.isEmpty());
      showResult(error);
      if (afterConnect)
        afterConnect();
    };
    advanced.onClick = [this] { setAdvanced(true); };
    if (embedded)
      advanced.setVisible(false);
    back.onClick = [this] { setAdvanced(false); };
    inventory();
    auto *d = e.devices.getCurrentAudioDevice();
    if (d && d->isPlaying()) {
      auto current = e.devices.getAudioDeviceSetup();
      int idx = backendNames.indexOf(e.devices.getCurrentAudioDeviceType());
      if (idx >= 0)
        backend.setSelectedId(idx + 2, juce::dontSendNotification);
      endpoints(current.inputDeviceName, current.outputDeviceName);
      sampleRate.setText(juce::String(d->getCurrentSampleRate(), 0), juce::dontSendNotification);
      bufferSize.setText(juce::String(d->getCurrentBufferSizeSamples()), juce::dontSendNotification);
      inputCount.setText(juce::String(d->getActiveInputChannels().countNumberOfSetBits()), juce::dontSendNotification);
      outputCount.setText(juce::String(d->getActiveOutputChannels().countNumberOfSetBits()), juce::dontSendNotification);
    }
    advanced.setEnabled(d && d->isPlaying());
    showResult(e.deviceError);
    setSize(610, 330);
  }
  // Recomputes the status display from the open device (if any) or the current selection.
  // Repaints only the display, and only when its text changes. Safe to call periodically.
  void updateStatus() {
    auto *d = e.devices.getCurrentAudioDevice();
    const bool online = d != nullptr && d->isPlaying();
    static const juce::String dot = juce::String::fromUTF8("  \xc2\xb7  ");
    juce::String device, format, state;
    if (online) {
      device = e.devices.getCurrentAudioDeviceType() + dot + d->getName();
      format = juce::String(d->getCurrentSampleRate() / 1000.0, 1) + " kHz   " + juce::String(d->getCurrentBufferSizeSamples()) + " samples   " +
               juce::String(d->getActiveInputChannels().countNumberOfSetBits()) + " in / " +
               juce::String(d->getActiveOutputChannels().countNumberOfSetBits()) + " out";
      state = "ONLINE";
    } else {
      const auto out = selectedName(output, outputNames);
      device = (backend.getText().isNotEmpty() ? backend.getText() : juce::String("No backend")) + dot +
               (out.isNotEmpty() ? out : juce::String("no device selected"));
      const auto rate = sampleRate.getText().getDoubleValue(), buffer = (double)bufferSize.getText().getIntValue();
      format = (rate > 0 ? juce::String(rate / 1000.0, 1) + " kHz" : juce::String("default rate")) + "   " +
               (buffer > 0 ? juce::String((int)buffer) + " samples" : juce::String("default buffer")) + "   " +
               (selectedName(input, inputNames).isEmpty() ? juce::String("0") : inputCount.getText()) + " in / " + outputCount.getText() + " out";
      state = e.deviceError.isNotEmpty() ? "ERROR" : "OFFLINE";
    }
    if (device == statusDevice && format == statusFormat && state == statusState && online == statusOnline)
      return;
    statusDevice = device;
    statusFormat = format;
    statusState = state;
    statusOnline = online;
    repaint(display);
  }
  juce::String statusText() const { return statusDevice + " | " + statusFormat + " | " + statusState; }
  void paint(juce::Graphics &g) override {
    if (!embedded) {
      g.fillAll(PulseTheme::bgPrimary);
      pulseui::card(g, getLocalBounds().reduced(4), "Audio interface");
    }
    if (display.isEmpty())
      return;
    if (PulseTheme::lowGraphics) {
      g.setColour(juce::Colour(0xff0b0f0c));
      g.fillRoundedRectangle(display.toFloat(), 5.f);
      g.setColour(PulseTheme::border);
      g.drawRoundedRectangle(display.toFloat().reduced(.5f), 5.f, 1.f);
    } else
      pulse::chrome::well(g, display, juce::Colour(0xff0d120e), 5.f);
    auto r = display.reduced(12, 8);
    auto top = r.removeFromTop(r.getHeight() / 2);
    g.setFont(displayFont(13.f));
    const auto stateColour = statusOnline ? PulseTheme::accent : statusState == "ERROR" ? juce::Colour(0xffff7a7a) : juce::Colour(0xffe0a04f);
    const int stateWidth = 80;
    g.setColour(stateColour);
    g.drawText(statusState, top.removeFromRight(stateWidth), juce::Justification::centredRight, false);
    g.setColour(juce::Colour(0xffb6e08a));
    g.drawFittedText(statusDevice, top, juce::Justification::centredLeft, 1, 0.8f);
    g.setFont(displayFont(12.f));
    g.setColour(juce::Colour(0xff6f8f57));
    g.drawFittedText(statusFormat, r, juce::Justification::centredLeft, 1, 0.8f);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(embedded ? 2 : 14);
    if (!embedded)
      r.removeFromTop(32); // card header band
    if (selector) {
      display = {};
      back.setBounds(r.removeFromBottom(32).removeFromLeft(180));
      selector->setBounds(r);
      return;
    }
    display = r.removeFromTop(52);
    r.removeFromTop(10);
    const int rowH = 24, gap = 6;
    auto grid = r.removeFromTop(rowH * 3 + gap * 2);
    auto left = grid.removeFromLeft((grid.getWidth() - 12) / 2);
    grid.removeFromLeft(12);
    auto right = grid;
    auto place = [&](juce::Rectangle<int> &column, juce::Label &label, juce::Component &a, juce::Component *b, int labelWidth) {
      auto row = column.removeFromTop(rowH);
      column.removeFromTop(gap);
      label.setBounds(row.removeFromLeft(std::min(labelWidth, row.getWidth() / 3)));
      if (b) {
        const int half = (row.getWidth() - 6) / 2;
        a.setBounds(row.removeFromLeft(half));
        row.removeFromLeft(6);
        b->setBounds(row);
      } else
        a.setBounds(row);
    };
    place(left, labels[0], backend, nullptr, 64);
    place(left, labels[1], input, nullptr, 64);
    place(left, labels[2], output, nullptr, 64);
    place(right, labels[3], sampleRate, nullptr, 58);
    place(right, labels[4], bufferSize, nullptr, 58);
    place(right, labels[5], inputCount, &outputCount, 58);
    r.removeFromTop(8);
    auto actions = r.removeFromTop(28);
    connect.setBounds(actions.removeFromRight(std::min(96, actions.getWidth() / 2)));
    actions.removeFromRight(6);
    refresh.setBounds(actions.removeFromRight(std::min(90, actions.getWidth())));
    if (!embedded) {
      actions.removeFromRight(6);
      advanced.setBounds(actions.removeFromLeft(std::min(150, actions.getWidth())));
    }
    r.removeFromTop(6);
    report.setBounds(r);
  }
};
