#pragma once
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"

// Per-channel enable/disable for the running device (DEV-02). Each physical input and
// output can be switched independently; either side may be empty. Apply reopens the same
// device with the new selection (no output is assigned automatically, routes keep their physical channels).
// Keyboard: arrow keys move, Return or Space toggles the focused channel.
class ChannelSelectionPanel final : public juce::Component {
  struct Side final : juce::ListBoxModel {
    juce::StringArray names;
    juce::BigInteger mask;
    std::function<void()> changed;
    std::function<void(int)> rename; // right-click: operator name (alias) for the channel
    int getNumRows() override { return names.size(); }
    void paintListBoxItem(int row, juce::Graphics &g, int w, int h, bool selected) override {
      if (!juce::isPositiveAndBelow(row, names.size()))
        return;
      g.fillAll(selected ? PulseTheme::active : row % 2 ? PulseTheme::panel : PulseTheme::bgPrimary);
      auto box = juce::Rectangle<float>(8.f, (float)h / 2.f - 6.f, 12.f, 12.f);
      g.setColour(mask[row] ? PulseTheme::cyan : PulseTheme::muted);
      g.drawRoundedRectangle(box, 2.f, 1.2f);
      if (mask[row])
        g.fillRoundedRectangle(box.reduced(3.f), 1.f);
      g.setColour(mask[row] ? PulseTheme::text : PulseTheme::muted);
      g.setFont(PulseTheme::font(12));
      g.drawFittedText(names[row] + (mask[row] ? "" : "  (off)"), 28, 0, w - 34, h, juce::Justification::centredLeft, 1);
    }
    void toggle(int row) {
      if (!juce::isPositiveAndBelow(row, names.size()))
        return;
      mask.setBit(row, !mask[row]);
      if (changed)
        changed();
    }
    void listBoxItemClicked(int row, const juce::MouseEvent &m) override {
      if (m.mods.isPopupMenu()) {
        if (rename && juce::isPositiveAndBelow(row, names.size()))
          rename(row);
        return;
      }
      toggle(row);
    }
    void returnKeyPressed(int row) override { toggle(row); }
    void setAll(bool on) {
      mask.clear();
      if (on && names.size() > 0)
        mask.setRange(0, names.size(), true);
      if (changed)
        changed();
    }
  };
  Engine &e;
  Side ins, outs;
  juce::ListBox inList{"Input channels", &ins}, outList{"Output channels", &outs};
  juce::Label inTitle, outTitle, summary, note;
  juce::TextButton inAll{"All"}, inNone{"None"}, outAll{"All"}, outNone{"None"}, apply{"Apply channels"}, revert{"Revert"};
  juce::BigInteger loadedIn, loadedOut;
  // Device type (physical / virtual / network) per open endpoint: a display hint, Auto = from generic transport words.
  juce::ComboBox inKind, outKind;
  juce::String inType, inDevice, outDevice;
  void fillKind(juce::ComboBox &box, const juce::String &dev) {
    box.clear(juce::dontSendNotification);
    const auto autoKind = pulse::io::classify(inType, dev);
    box.addItem("Auto (" + pulse::io::kindName(autoKind) + ")", 1);
    for (int k = 0; k <= 2; ++k)
      box.addItem(pulse::io::kindName((pulse::io::Kind)k), k + 2);
    box.setSelectedId(e.channelAliases.kindOverride(inType, dev) + 2, juce::dontSendNotification);
    box.setEnabled(dev.isNotEmpty());
    box.setTooltip(dev.isEmpty() ? juce::String("No device open on this side.") : pulse::io::kindExplanation(e.channelAliases.kindOf(inType, dev)) + " Change it if the automatic choice is wrong; routing is not affected.");
  }
  // Names with aliases: "3 | Lead vox  (Mic 3)".
  void loadNames() {
    auto *d = e.devices.getCurrentAudioDevice();
    ins.names.clear();
    outs.names.clear();
    if (!d)
      return;
    const auto inNames = d->getInputChannelNames(), outNames = d->getOutputChannelNames();
    const auto inAlias = e.channelDisplayNames(true), outAlias = e.channelDisplayNames(false);
    auto entry = [](int i, const juce::String &driver, const juce::String &shown) {
      return juce::String(i + 1) + " | " + (shown != driver ? shown + "  (" + driver + ")" : driver);
    };
    if (hasInputDevice)
      for (int i = 0; i < inNames.size() && i < pulse::devcfg::maxChannels; ++i)
        ins.names.add(entry(i, inNames[i], i < inAlias.size() ? inAlias[i] : inNames[i]));
    if (hasOutputDevice)
      for (int i = 0; i < outNames.size() && i < pulse::devcfg::maxChannels; ++i)
        outs.names.add(entry(i, outNames[i], i < outAlias.size() ? outAlias[i] : outNames[i]));
  }
  void renameChannel(bool input, int row) {
    auto *w = new juce::AlertWindow("Channel name", (input ? "Input " : "Output ") + juce::String(row + 1) + ": name shown in every channel list (empty restores the driver name).",
                                    juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", e.channelAlias(input, row));
    w->addButton("Set name", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ChannelSelectionPanel> safe(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, input, row](int result) {
                         if (safe && result == 1)
                           safe->setAlias(input, row, w->getTextEditorContents("name"));
                       }),
                       true);
  }
  bool hasInputDevice = false, hasOutputDevice = false;

  void update() {
    inList.updateContent();
    outList.updateContent();
    inList.repaint();
    outList.repaint();
    const int ni = ins.mask.countNumberOfSetBits(), no = outs.mask.countNumberOfSetBits();
    const bool changed = ins.mask != loadedIn || outs.mask != loadedOut;
    const bool idle = e.canChangeLatencyMode();
    inTitle.setText("Inputs " + juce::String(ni) + "/" + juce::String(ins.names.size()), juce::dontSendNotification);
    outTitle.setText("Outputs " + juce::String(no) + "/" + juce::String(outs.names.size()), juce::dontSendNotification);
    juce::String text = pulse::devcfg::operationMode(ni, no) + "  |  inputs " + pulse::devcfg::channelList(ins.mask) + "  |  outputs " + pulse::devcfg::channelList(outs.mask);
    summary.setText(text, juce::dontSendNotification);
    juce::StringArray notes;
    if (!idle)
      notes.add("Set the Broadcast Master to No output and stop playback or recording to change channels (Apply restarts the audio engine).");
    if (ni == 0 && no == 0)
      notes.add("Enable at least one channel: a driver cannot run with no channels. To stop the device use Disconnect.");
    if (!hasInputDevice)
      notes.add("No input device is open. To use inputs, choose an input device in Audio interface and Connect.");
    if (!hasOutputDevice)
      notes.add("No output device is open. To use outputs, choose an output device in Audio interface and Connect.");
    if (auto stereo = pulse::devcfg::stereoNote(outs.mask); stereo.isNotEmpty())
      notes.add(stereo);
    if (notes.isEmpty())
      notes.add("Routes stay on their physical channels; a route on a channel you switch off stays assigned and silent. No output is assigned automatically by Apply.");
    note.setText(notes.joinIntoString("\n"), juce::dontSendNotification);
    apply.setEnabled(idle && changed && (ni > 0 || no > 0));
    revert.setEnabled(changed);
    for (auto *b : {&inAll, &inNone})
      b->setEnabled(idle && ins.names.size() > 0);
    for (auto *b : {&outAll, &outNone})
      b->setEnabled(idle && outs.names.size() > 0);
  }

public:
  std::function<void()> beforeApply;
  std::function<void(const juce::String &)> afterApply;
  explicit ChannelSelectionPanel(Engine &engine) : e(engine) {
    for (auto *c : std::array<juce::Component *, 12>{&inList, &outList, &inTitle, &outTitle, &summary, &note, &inAll, &inNone, &outAll, &outNone, &apply, &revert})
      addAndMakeVisible(c);
    PulseTheme::style(inTitle, 12, true);
    PulseTheme::style(outTitle, 12, true);
    PulseTheme::style(summary, 11, false, PulseTheme::cyan);
    PulseTheme::style(note, 11, false, PulseTheme::muted);
    note.setJustificationType(juce::Justification::topLeft);
    for (auto *l : {&inList, &outList}) {
      l->setRowHeight(22);
      l->setColour(juce::ListBox::backgroundColourId, PulseTheme::bgPrimary);
      l->setOutlineThickness(1);
      l->setColour(juce::ListBox::outlineColourId, PulseTheme::border);
      l->setWantsKeyboardFocus(true);
    }
    inList.setTitle("Input channels: Return toggles, right-click names");
    outList.setTitle("Output channels: Return toggles, right-click names");
    inList.setTooltip("Click to enable or disable. Right-click to name the channel.");
    outList.setTooltip("Click to enable or disable. Right-click to name the channel.");
    ins.rename = [this](int row) { renameChannel(true, row); };
    outs.rename = [this](int row) { renameChannel(false, row); };
    for (auto [box, input] : {std::pair{&inKind, true}, std::pair{&outKind, false}}) {
      addAndMakeVisible(*box);
      box->setTitle(input ? "Input device type" : "Output device type");
      box->onChange = [this, box = box, input = input] {
        e.channelAliases.setKindOverride(inType, input ? inDevice : outDevice, box->getSelectedId() - 2);
        reload();
      };
    }
    ins.changed = outs.changed = [this] { update(); };
    inAll.onClick = [this] { ins.setAll(true); };
    inNone.onClick = [this] { ins.setAll(false); };
    outAll.onClick = [this] { outs.setAll(true); };
    outNone.onClick = [this] { outs.setAll(false); };
    revert.onClick = [this] { reload(); };
    apply.setColour(juce::TextButton::buttonColourId, pulse::look::c(0xff2f4227));
    apply.onClick = [this] {
      auto error = applySelection();
      if (afterApply)
        afterApply(error);
    };
    reload();
    setSize(640, 420);
  }
  ~ChannelSelectionPanel() override {
    inList.setModel(nullptr);
    outList.setModel(nullptr);
  }
  // Reads the channel names and the current selection from the running device.
  void reload() {
    auto *d = e.devices.getCurrentAudioDevice();
    const auto setup = e.devices.getAudioDeviceSetup();
    ins.names.clear();
    outs.names.clear();
    loadedIn.clear();
    loadedOut.clear();
    hasInputDevice = d && setup.inputDeviceName.isNotEmpty();
    hasOutputDevice = d && setup.outputDeviceName.isNotEmpty();
    inType = e.devices.getCurrentAudioDeviceType();
    inDevice = hasInputDevice ? setup.inputDeviceName : juce::String();
    outDevice = hasOutputDevice ? setup.outputDeviceName : juce::String();
    fillKind(inKind, inDevice);
    fillKind(outKind, outDevice);
    if (d) {
      loadNames();
      loadedIn = d->getActiveInputChannels();
      loadedOut = d->getActiveOutputChannels();
    }
    ins.mask = loadedIn;
    outs.mask = loadedOut;
    update();
  }
  void setSelection(const juce::BigInteger &in, const juce::BigInteger &out) {
    ins.mask = in;
    outs.mask = out;
    update();
  }
  // Alias edits never reopen the device and keep pending channel changes.
  bool setAlias(bool input, int row, const juce::String &alias) {
    if (!e.setChannelAlias(input, row, alias))
      return false;
    loadNames();
    update();
    return true;
  }
  juce::String rowTextForTest(bool input, int row) const { return (input ? ins : outs).names[row]; }
  void setKindForTest(bool input, int kind) { (input ? inKind : outKind).setSelectedId(kind + 2, juce::sendNotificationSync); }
  void toggleInput(int row) { ins.toggle(row); }
  void toggleOutput(int row) { outs.toggle(row); }
  juce::BigInteger inputSelection() const { return ins.mask; }
  juce::BigInteger outputSelection() const { return outs.mask; }
  bool canApply() const { return apply.isEnabled(); }
  juce::String noteText() const { return note.getText(); }
  juce::String summaryText() const { return summary.getText(); }
  juce::String applySelection() {
    if (!e.canChangeLatencyMode())
      return "Set the Broadcast Master to No output and stop playback or recording first.";
    if (beforeApply)
      beforeApply();
    auto error = e.applyChannelSelection(ins.mask, outs.mask);
    reload();
    if (error.isEmpty() && e.deviceNotice.isNotEmpty())
      note.setText(e.deviceNotice, juce::dontSendNotification);
    else if (error.isNotEmpty())
      note.setText(error, juce::dontSendNotification);
    return error;
  }
  void paint(juce::Graphics &g) override { g.fillAll(PulseTheme::bgPrimary); }
  void resized() override {
    auto r = getLocalBounds().reduced(10);
    auto bottom = r.removeFromBottom(28);
    apply.setBounds(bottom.removeFromRight(130));
    bottom.removeFromRight(6);
    revert.setBounds(bottom.removeFromRight(80));
    r.removeFromBottom(6);
    note.setBounds(r.removeFromBottom(64));
    summary.setBounds(r.removeFromBottom(20));
    auto left = r.removeFromLeft((r.getWidth() - 10) / 2);
    r.removeFromLeft(10);
    auto place = [](juce::Rectangle<int> a, juce::Label &title, juce::TextButton &all, juce::TextButton &none, juce::ListBox &list, juce::ComboBox &kind) {
      auto head = a.removeFromTop(24);
      none.setBounds(head.removeFromRight(52).reduced(1));
      all.setBounds(head.removeFromRight(44).reduced(1));
      kind.setBounds(head.removeFromRight(std::min(118, head.getWidth() / 2)).reduced(1));
      title.setBounds(head);
      a.removeFromTop(4);
      list.setBounds(a);
    };
    place(left, inTitle, inAll, inNone, inList, inKind);
    place(r, outTitle, outAll, outNone, outList, outKind);
  }
};
