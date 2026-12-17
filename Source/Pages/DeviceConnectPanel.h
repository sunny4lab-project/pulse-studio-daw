#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/ChromeCache.h"
#include "ChannelSelectionPanel.h"
// Preflight screen: selecting a driver or endpoint never opens it.
// Inputs and outputs are independent: either device may be <none> (separate-endpoint
// backends) and either channel count may be 0. "Channels..." enables individual physical
// channels on the running device. Backend limitations are stated in the report area.
// Opening is explicit so the user can choose a compatible rate and buffer first.
//
// Layout ("hardware front panel", operator-approved option C): a recessed status display
// shows the backend, device, rate, buffer, channels and connection state at a glance;
// compact two-column selectors sit below it, with Refresh and Connect bottom-right.
class DeviceConnectPanel final : public juce::Component {
  Engine &e;
  juce::ComboBox backend, input, output, sampleRate, bufferSize, inputCount, outputCount;
  juce::Label header, note, sharedNote; // sharedNote replaces the input selector on single-driver backends (no disabled control)
  std::array<juce::Label, 7> labels;
  juce::TextEditor report;
  juce::TextButton refresh{"Refresh"}, connect{"Connect"}, advanced{"Advanced settings"}, back{"Back to connection"}, channels{"Channels..."};
  juce::StringArray backendNames, inputNames, outputNames;
  std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
  bool shared = false, embedded = false;
  // Saved channel selection for the selected endpoints (device-specific preference), used by
  // Connect until the operator edits the counts.
  std::optional<pulse::devcfg::Request> preference;
  bool applyingPreference = false;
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
    // Single-driver backends (ASIO style): one Device selector for both directions. The input row explains instead of
    // showing a disabled box; input and output channels stay independent below.
    const auto sharedText = backend.getText() + " uses one driver for inputs and outputs: the input device follows the selected driver. Set input channels to 0 for output-only.";
    input.setTooltip(shared ? sharedText : juce::String("Input device, or <none> for output-only operation"));
    sharedNote.setText(juce::String("Same driver as Device. Input and output channels are set independently."), juce::dontSendNotification);
    sharedNote.setTooltip(sharedText);
    labels[1].setText(shared ? "Inputs" : "Input", juce::dontSendNotification);
    labels[2].setText(shared ? "Device" : "Output", juce::dontSendNotification);
    output.setTitle(shared ? "Device (inputs and outputs)" : "Output device");
    applySharedPresentation();
    output.setTooltip(shared ? juce::String("Driver (inputs and outputs)") : juce::String("Output device, or <none> for input-only operation"));
    connect.setEnabled(!outputNames.isEmpty() || !inputNames.isEmpty());
    loadPreference();
    updateStatus();
  }
  void applySharedPresentation() {
    const bool setupVisible = selector == nullptr;
    input.setVisible(setupVisible && !shared);
    sharedNote.setVisible(setupVisible && shared);
  }
  juce::String selectedInput() const { return shared ? selectedName(output, outputNames) : selectedName(input, inputNames); }
  juce::String selectedOutput() const { return selectedName(output, outputNames); }
  // Channel-count lists come from the interface: 0 to its channel total on each side. The total is
  // read from the running driver, or remembered from the last time this device was connected.
  // Before the first connection it is unknown (selection never opens a driver); the fields stay editable.
  int knownInputs = -1, knownOutputs = -1;
  void fillCounts(int totalIn, int totalOut) {
    knownInputs = totalIn;
    knownOutputs = totalOut;
    for (auto [box, total] : {std::pair{&inputCount, totalIn}, std::pair{&outputCount, totalOut}}) {
      const auto keep = box->getText();
      box->clear(juce::dontSendNotification);
      const auto items = pulse::devcfg::countChoices(total);
      for (int i = 0; i < items.size(); ++i)
        box->addItem(items[i], i + 1);
      box->setText(keep.isNotEmpty() ? keep : juce::String("2"), juce::dontSendNotification);
      box->setTooltip(total >= 0 ? (box == &inputCount ? "Input channels to enable (this interface has " : "Output channels to enable (this interface has ") + juce::String(total) + ")"
                                 : juce::String("Channel count. Connect once to list this interface's actual channels."));
    }
  }
  void updateCountChoices() {
    int ti = -1, to = -1;
    auto *d = e.devices.getCurrentAudioDevice();
    const auto now = e.devices.getAudioDeviceSetup();
    const auto in = selectedInput(), out = selectedOutput();
    const bool running = d && d->isPlaying() && backend.getText() == e.devices.getCurrentAudioDeviceType();
    if (running && in.isNotEmpty() && in == now.inputDeviceName)
      ti = d->getInputChannelNames().size();
    if (running && out.isNotEmpty() && out == now.outputDeviceName)
      to = d->getOutputChannelNames().size();
    if (preference) {
      if (ti < 0)
        ti = preference->totalInputs;
      if (to < 0)
        to = preference->totalOutputs;
    }
    if (in.isEmpty())
      ti = 0;
    if (out.isEmpty())
      to = 0;
    if (ti != knownInputs || to != knownOutputs)
      fillCounts(ti, to);
    if (in.isEmpty())
      inputCount.setText("0", juce::dontSendNotification);
    else if (!inputCount.isEnabled()) // a device was just chosen again
      inputCount.setText(juce::String(ti < 0 ? 2 : juce::jmin(2, ti)), juce::dontSendNotification);
    if (out.isEmpty())
      outputCount.setText("0", juce::dontSendNotification);
    else if (!outputCount.isEnabled())
      outputCount.setText(juce::String(to < 0 ? 2 : juce::jmin(2, to)), juce::dontSendNotification);
    inputCount.setEnabled(in.isNotEmpty());
    outputCount.setEnabled(out.isNotEmpty());
  }
  // Restores the last working rate, buffer and channels of the selected endpoints.
  void loadPreference() {
    loadSavedSelection();
    updateCountChoices();
  }
  void loadSavedSelection() {
    preference.reset();
    const auto in = selectedInput(), out = selectedOutput();
    if (in.isEmpty() && out.isEmpty())
      return;
    preference = e.devicePreferences.find(backend.getText(), shared ? out : in, out);
    if (!preference)
      return;
    applyingPreference = true;
    sampleRate.setText(preference->sampleRate > 0 ? juce::String(preference->sampleRate, 0) : juce::String("Driver default"), juce::dontSendNotification);
    bufferSize.setText(preference->bufferSize > 0 ? juce::String(preference->bufferSize) : juce::String("Driver default"), juce::dontSendNotification);
    inputCount.setText(juce::String(preference->inputs.countNumberOfSetBits()), juce::dontSendNotification);
    outputCount.setText(juce::String(preference->outputs.countNumberOfSetBits()), juce::dontSendNotification);
    applyingPreference = false;
  }
  bool selectionDiffersFromDevice() {
    const auto now = e.devices.getAudioDeviceSetup();
    const auto in = selectedInput(), out = selectedOutput();
    return backend.getText() != e.devices.getCurrentAudioDeviceType() || (out.isNotEmpty() && out != now.outputDeviceName) || (in.isNotEmpty() && in != now.inputDeviceName);
  }
  juce::String limitationText() {
    juce::String text = pulse::devcfg::backendNote(selectedType());
    if (preference)
      text << "\nSaved for this device: inputs " << pulse::devcfg::channelList(preference->inputs) << ", outputs " << pulse::devcfg::channelList(preference->outputs)
           << ". Connect restores them; change the counts to start from channel 1 instead.";
    return text;
  }
  // The request Connect will make: the saved channel selection when it still applies, else the first N channels.
  pulse::devcfg::Request request() {
    pulse::devcfg::Request r;
    r.type = backend.getText();
    r.outputDevice = selectedOutput();
    r.inputDevice = selectedInput();
    r.sampleRate = sampleRate.getText().getDoubleValue();
    r.bufferSize = bufferSize.getText().getIntValue();
    int ni = r.inputDevice.isEmpty() ? 0 : juce::jmax(0, inputCount.getText().getIntValue());
    int no = r.outputDevice.isEmpty() ? 0 : juce::jmax(0, outputCount.getText().getIntValue());
    if (knownInputs >= 0)
      ni = juce::jmin(ni, knownInputs); // never ask for channels the interface does not have
    if (knownOutputs >= 0)
      no = juce::jmin(no, knownOutputs);
    if (preference && preference->inputs.countNumberOfSetBits() == ni && preference->outputs.countNumberOfSetBits() == no) {
      r.inputs = preference->inputs;
      r.outputs = preference->outputs;
    } else {
      r.inputs = pulse::devcfg::firstChannels(ni);
      r.outputs = pulse::devcfg::firstChannels(no);
    }
    return r;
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
      report.setText(error + "\n\nThe driver or the operating system refused this configuration. Try the interface's default rate and buffer, "
                             "or a different channel selection. Close other audio applications, check the manufacturer's driver and hardware clock, "
                             "then retry. No alternate device will be opened automatically.\n" + limitationText(),
                     false);
      updateStatus();
      return;
    }
    auto *d = e.devices.getCurrentAudioDevice();
    if (d && d->isPlaying())
      report.setText("Connected: " + pulse::devcfg::operationMode(d->getActiveInputChannels().countNumberOfSetBits(), d->getActiveOutputChannels().countNumberOfSetBits()) +
                         ", inputs " + pulse::devcfg::channelList(d->getActiveInputChannels()) + ", outputs " + pulse::devcfg::channelList(d->getActiveOutputChannels()) +
                         ". Main and Broadcast process as soon as the device runs; only outputs you assigned (or a saved project assigned) are written." + (e.deviceNotice.isNotEmpty() ? "\n" + e.deviceNotice : juce::String()) +
                         "\nUse Channels... to enable or disable individual hardware channels." + (selectionDiffersFromDevice() ? "\n\nSelected (not yet connected): " + limitationText() : juce::String()),
                     false);
    else
      report.setText("Choose the audio backend and the input and/or output device, then Connect. No audio device is opened by selection alone.\n" + limitationText(), false);
    advanced.setEnabled(d && d->isPlaying());
    updateChannelsButton();
    updateCountChoices();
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
    for (auto *c : std::array<juce::Component *, 5>{&report, &refresh, &connect, &advanced, &channels})
      c->setVisible(!enabled);
    if (embedded)
      advanced.setVisible(false);
    back.setVisible(enabled);
    applySharedPresentation();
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
    PulseTheme::style(sharedNote, 11, false, PulseTheme::muted);
    sharedNote.setMinimumHorizontalScale(.7f);
    addChildComponent(sharedNote);
    const char *names[] = {"Backend", "Input", "Output", "Rate", "Buffer", "Input channels", "Output channels"};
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
    choices(sampleRate, {"Driver default", "44100", "48000", "88200", "96000", "176400", "192000"}, 1);
    choices(bufferSize, {"Driver default", "16", "32", "64", "128", "256", "512", "1024", "2048"}, 1);   // Phase 2: small buffers offered; the driver decides what it supports
    fillCounts(-1, -1);
    inputCount.setText("2", juce::dontSendNotification);
    outputCount.setText("2", juce::dontSendNotification);
    outputCount.setEditableText(true);
    sampleRate.setEditableText(true);
    bufferSize.setEditableText(true);
    inputCount.setEditableText(true);
    for (auto *box : {&sampleRate, &bufferSize})
      box->onChange = [this] { updateStatus(); };
    for (auto *box : {&inputCount, &outputCount})
      box->onChange = [this] {
        if (!applyingPreference && preference) {
          preference.reset(); // the operator chose counts: start from channel 1
          showResult({});
        }
        updateStatus();
      };
    input.onChange = [this] {
      loadPreference();
      showResult({});
    };
    report.setMultiLine(true);
    report.setReadOnly(true);
    report.setScrollbarsShown(true);
    report.setFont(PulseTheme::font(11.f));
    report.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    report.setColour(juce::TextEditor::textColourId, PulseTheme::muted);
    addAndMakeVisible(report);
    connect.setColour(juce::TextButton::buttonColourId, pulse::look::c(0xff2f4227));
    connect.setColour(juce::TextButton::textColourOffId, PulseTheme::accent);
    for (auto *b : {&refresh, &connect, &advanced, &back, &channels})
      addAndMakeVisible(*b);
    channels.onClick = [this] { openChannels(); };
    refresh.setTooltip("Rescan audio backends and devices");
    back.setVisible(false);
    refresh.onClick = [this] { inventory(); };
    backend.onChange = [this] {
      endpoints();
      showResult({});
    };
    output.onChange = [this] {
      if (shared) {
        int idx = inputNames.indexOf(selectedName(output, outputNames));
        input.setSelectedId(idx >= 0 ? idx + 2 : 1, juce::dontSendNotification);
      }
      loadPreference();
      showResult({});
    };
    connect.onClick = [this] {
      if (!e.canEditInserts()) {
        showResult("Stop live audio, playback and recording first.");
        return;
      }
      if (beforeConnect)
        beforeConnect();
      auto error = e.openDevice(request());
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
      {  // Phase 2: while a device runs, offer exactly the buffer sizes its driver reports
        const auto sizes = d->getAvailableBufferSizes();
        if (!sizes.isEmpty()) {
          juce::StringArray names{"Driver default"};
          for (auto v : sizes) names.add(juce::String(v));
          juce::StringArray current;
          for (int i = 0; i < bufferSize.getNumItems(); ++i) current.add(bufferSize.getItemText(i));
          if (current != names) { bufferSize.clear(juce::dontSendNotification); choices(bufferSize, names, 1); }
        }
      }
      bufferSize.setText(juce::String(d->getCurrentBufferSizeSamples()), juce::dontSendNotification);
      inputCount.setText(juce::String(d->getActiveInputChannels().countNumberOfSetBits()), juce::dontSendNotification);
      outputCount.setText(juce::String(d->getActiveOutputChannels().countNumberOfSetBits()), juce::dontSendNotification);
      preference.reset();
      if (auto p = e.devicePreferences.find(backend.getText(), shared ? current.outputDeviceName : current.inputDeviceName, current.outputDeviceName))
        if (p->inputs == d->getActiveInputChannels() && p->outputs == d->getActiveOutputChannels())
          preference = p;
    }
    advanced.setEnabled(d && d->isPlaying());
    showResult(e.deviceError);
    setSize(610, 330);
  }
  // Channels... needs the running device: channel names come from the driver, and selection
  // alone never opens a driver.
  void updateChannelsButton() {
    auto *d = e.devices.getCurrentAudioDevice();
    const bool online = d && d->isPlaying(), idle = e.canEditInserts();
    channels.setEnabled(online && idle);
    channels.setTooltip(!online ? "Connect the device first: channel names are read from the running driver (selecting a device never opens it)."
                        : !idle ? "Disarm the Broadcast output and stop playback or recording to change channels."
                                : "Enable or disable individual input and output channels");
  }
  void openChannels() {
    updateChannelsButton();
    if (!channels.isEnabled())
      return;
    auto panel = std::make_unique<ChannelSelectionPanel>(e);
    juce::Component::SafePointer<DeviceConnectPanel> safe(this);
    panel->beforeApply = [safe] {
      if (safe && safe->beforeConnect)
        safe->beforeConnect();
    };
    panel->afterApply = [safe](const juce::String &error) {
      if (!safe)
        return;
      safe->showResult(error);
      if (safe->afterConnect)
        safe->afterConnect();
    };
    juce::CallOutBox::launchAsynchronously(std::move(panel), channels.getScreenBounds(), nullptr);
  }
  // Test hooks: drive the selectors as the operator would.
  bool selectForTest(const juce::String &type, const juce::String &in, const juce::String &out) {
    int b = backendNames.indexOf(type);
    if (b < 0)
      return false;
    backend.setSelectedId(b + 2, juce::sendNotificationSync);
    int o = outputNames.indexOf(out), i = inputNames.indexOf(in);
    output.setSelectedId(o >= 0 ? o + 2 : 1, juce::sendNotificationSync);
    if (!shared)
      input.setSelectedId(i >= 0 ? i + 2 : 1, juce::sendNotificationSync);
    return true;
  }
  void setCountsForTest(int ins, int outs) {
    inputCount.setText(juce::String(ins), juce::sendNotificationSync);
    outputCount.setText(juce::String(outs), juce::sendNotificationSync);
  }
  void clickConnectForTest() { connect.onClick(); }
  void rescanForTest() { inventory(); }
  bool inputSelectorEnabled() const { return input.isVisible() && input.isEnabled(); }
  bool sharedDeviceNoteShown() const { return sharedNote.isVisible(); }
  juce::String deviceLabelForTest() const { return labels[2].getText(); }
  bool channelsAvailable() const { return channels.isEnabled(); }
  juce::String channelsTooltip() { return channels.getTooltip(); }
  juce::String reportText() const { return report.getText(); }
  juce::String inputTooltip() { return input.getTooltip(); }
  bool hasSavedSelection() const { return preference.has_value(); }
  juce::StringArray countItemsForTest(bool inputs) const {
    juce::StringArray items;
    auto &box = inputs ? inputCount : outputCount;
    for (int i = 0; i < box.getNumItems(); ++i)
      items.add(box.getItemText(i));
    return items;
  }
  juce::String countLabelForTest(bool inputs) const { return labels[inputs ? 5 : 6].getText(); }
  bool countEnabledForTest(bool inputs) const { return (inputs ? inputCount : outputCount).isEnabled(); }
  juce::String countTextForTest(bool inputs) const { return (inputs ? inputCount : outputCount).getText(); }
  pulse::devcfg::Request pendingRequest() { return request(); }
  // Recomputes the status display from the open device (if any) or the current selection.
  // Repaints only the display, and only when its text changes. Safe to call periodically.
  void updateStatus() {
    auto *d = e.devices.getCurrentAudioDevice();
    const bool online = d != nullptr && d->isPlaying();
    static const juce::String dot = juce::String::fromUTF8("  \xc2\xb7  ");
    juce::String device, format, state;
    if (online) {
      device = e.devices.getCurrentAudioDeviceType() + dot + d->getName() + kindSuffix(e.devices.getCurrentAudioDeviceType(), e.devices.getAudioDeviceSetup().outputDeviceName.isNotEmpty() ? e.devices.getAudioDeviceSetup().outputDeviceName : e.devices.getAudioDeviceSetup().inputDeviceName);
      format = juce::String(d->getCurrentSampleRate() / 1000.0, 1) + " kHz   " + juce::String(d->getCurrentBufferSizeSamples()) + " samples   " +
               juce::String(d->getActiveInputChannels().countNumberOfSetBits()) + " in / " +
               juce::String(d->getActiveOutputChannels().countNumberOfSetBits()) + " out";
      state = "ONLINE";
    } else {
      const auto out = selectedName(output, outputNames);
      device = (backend.getText().isNotEmpty() ? backend.getText() : juce::String("No backend")) + dot +
               (out.isNotEmpty() ? out + kindSuffix(backend.getText(), out) : juce::String("no device selected"));
      const auto rate = sampleRate.getText().getDoubleValue(), buffer = (double)bufferSize.getText().getIntValue();
      format = (rate > 0 ? juce::String(rate / 1000.0, 1) + " kHz" : juce::String("default rate")) + "   " +
               (buffer > 0 ? juce::String((int)buffer) + " samples" : juce::String("default buffer")) + "   " +
               (selectedInput().isEmpty() ? juce::String("0") : inputCount.getText()) + " in / " + (selectedOutput().isEmpty() ? juce::String("0") : outputCount.getText()) + " out";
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
  // "  [NETWORK]" / "  [VIRTUAL]" for non-physical devices (generic transport words or the operator's choice in Channels...).
  juce::String kindSuffix(const juce::String &type, const juce::String &dev) {
    const auto k = e.channelAliases.kindOf(type, dev);
    return k == pulse::io::Kind::physical || dev.isEmpty() ? juce::String() : "  [" + pulse::io::kindName(k).toUpperCase() + "]";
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
      g.setColour(pulse::look::c(0xff0b0f0c));
      g.fillRoundedRectangle(display.toFloat(), 5.f);
      g.setColour(PulseTheme::border);
      g.drawRoundedRectangle(display.toFloat().reduced(.5f), 5.f, 1.f);
    } else
      pulse::chrome::well(g, display, pulse::look::c(0xff0d120e), 5.f);
    auto r = display.reduced(12, 8);
    auto top = r.removeFromTop(r.getHeight() / 2);
    g.setFont(displayFont(13.f));
    const auto stateColour = statusOnline ? PulseTheme::accent : statusState == "ERROR" ? pulse::look::c(0xffff7a7a) : pulse::look::c(0xffe0a04f);
    const int stateWidth = 80;
    g.setColour(stateColour);
    g.drawText(statusState, top.removeFromRight(stateWidth), juce::Justification::centredRight, false);
    g.setColour(pulse::look::c(0xffb6e08a));
    g.drawFittedText(statusDevice, top, juce::Justification::centredLeft, 1, 0.8f);
    g.setFont(displayFont(12.f));
    g.setColour(pulse::look::c(0xff6f8f57));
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
    auto grid = r.removeFromTop(rowH * 4 + gap * 3);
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
    sharedNote.setBounds(left.getX() + std::min(64, left.getWidth() / 3), left.getY(), left.getWidth() - std::min(64, left.getWidth() / 3), rowH);
    place(left, labels[1], input, nullptr, 64);
    place(left, labels[2], output, nullptr, 64);
    place(right, labels[3], sampleRate, nullptr, 96);
    place(right, labels[4], bufferSize, nullptr, 96);
    place(right, labels[5], inputCount, nullptr, 96);
    place(right, labels[6], outputCount, nullptr, 96);
    r.removeFromTop(8);
    auto actions = r.removeFromTop(28);
    connect.setBounds(actions.removeFromRight(std::min(96, actions.getWidth() / 2)));
    actions.removeFromRight(6);
    refresh.setBounds(actions.removeFromRight(std::min(90, actions.getWidth())));
    actions.removeFromRight(6);
    channels.setBounds(actions.removeFromRight(std::min(96, actions.getWidth())));
    if (!embedded) {
      actions.removeFromRight(6);
      advanced.setBounds(actions.removeFromLeft(std::min(150, actions.getWidth())));
    }
    r.removeFromTop(6);
    report.setBounds(r);
  }
};
