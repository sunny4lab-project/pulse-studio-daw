#pragma once
// Phase 3 Settings > Input Configuration and Output Configuration.
// One list per direction: every consecutive pair with its Stereo switch, and every channel with its Mono switch and
// name. Only what is switched on here appears in the ordinary Mono / Stereo selectors (channel strips, input patch,
// output selectors). The driver's own channel activation stays in Channels... (ChannelSelectionPanel, unchanged), and
// names are the existing per-device aliases. Output Configuration also holds the Main and Broadcast Master outputs,
// applied through the same engine calls as the master strips (conflict checks and refusals unchanged).
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/StripParts.h"
#include "../UI/WorkspaceCards.h"
#include "OutputTargetPicker.h"
#include "ChannelSelectionPanel.h"

class HardwareChannelsPage : public juce::Component, private juce::ListBoxModel {
  Engine &e;
  const bool input;
  pulse::layout::Device dev;
  std::vector<pulse::layout::Row> rowsShown;
  int shownSerial = -1;
  juce::String shownKey;
  juce::ListBox list{"Hardware channels", this};
  juce::Label heading, device, summary, hint, columns, mainLabel, broadcastLabel, mainNote;
  juce::TextButton allOn{"Offer all"}, stereoOnly{"Stereo pairs only"}, monoOnly{"Mono only"}, driverChannels{juce::String::fromUTF8("Driver channels\xe2\x80\xa6")};
  juce::ComboBox mainOut, broadcastOut;
  juce::StringArray outNames;
  juce::Rectangle<int> mastersCard;

  // One row component per visible row (ListBox recycles them).
  struct RowView final : juce::Component {
    HardwareChannelsPage &page;
    pulse::layout::Row row;
    juce::ToggleButton offered;
    juce::Label name, driver;
    juce::TextEditor alias;
    explicit RowView(HardwareChannelsPage &p) : page(p) {
      offered.setTitle("Offer in channel selectors");
      offered.onClick = [this] { page.setOffered(row, offered.getToggleState()); };
      PulseTheme::style(name, 12, false);
      PulseTheme::style(driver, 10.5f, false, PulseTheme::muted);
      alias.setTextToShowWhenEmpty("Name (optional)", PulseTheme::muted);
      alias.setColour(juce::TextEditor::backgroundColourId, pulse::look::c(0xff15181c));
      alias.setColour(juce::TextEditor::outlineColourId, PulseTheme::border.withAlpha(.6f));
      alias.setInputRestrictions(pulse::io::Aliases::maxAliasLength);
      alias.onReturnKey = [this] { commit(); alias.giveAwayKeyboardFocus(); };
      alias.onFocusLost = [this] { commit(); };
      for (auto *c : std::array<juce::Component *, 4>{&offered, &name, &driver, &alias})
        addAndMakeVisible(c);
    }
    void commit() { page.setAlias(row, alias.getText()); }
    void update(const pulse::layout::Row &r) {
      row = r;
      offered.setToggleState(r.offered, juce::dontSendNotification);
      offered.setEnabled(r.driverEnabled);
      offered.setTooltip(!r.driverEnabled ? "This channel is off in the driver. Enable it with Driver channels... first."
                         : r.pair ? "Offer this pair as a Stereo source in ordinary selectors."
                                  : "Offer this channel as a Mono source in ordinary selectors.");
      name.setText(page.rowTitle(r), juce::dontSendNotification);
      name.setColour(juce::Label::textColourId, r.driverEnabled ? (r.pair ? PulseTheme::cyan : PulseTheme::text) : PulseTheme::muted);
      driver.setText(page.rowDetail(r), juce::dontSendNotification);
      if (!alias.hasKeyboardFocus(true))
        alias.setText(page.rowAlias(r), juce::dontSendNotification);
      alias.setEnabled(true);
    }
    void paint(juce::Graphics &g) override {
      g.setColour(row.pair ? pulse::look::c(0xff1d2226) : pulse::look::c(0xff181b1f));
      g.fillRect(getLocalBounds());
      g.setColour(PulseTheme::border.withAlpha(.35f));
      g.drawHorizontalLine(getHeight() - 1, 0.f, (float)getWidth());
      pulse::strip::paintChip(g, juce::Rectangle<float>(34.f, (float)getHeight() / 2.f - 6.f, 30.f, 12.f), row.pair ? "ST" : "MONO",
                              row.pair ? pulse::look::c(0xffc4f58a) : pulse::look::c(0xff8a96a2));
    }
    void resized() override {
      auto r = getLocalBounds().reduced(6, 2);
      offered.setBounds(r.removeFromLeft(24));
      r.removeFromLeft(42);
      name.setBounds(r.removeFromLeft(juce::jmin(150, r.getWidth() / 4)));
      alias.setBounds(r.removeFromRight(juce::jmin(220, r.getWidth() / 2)).reduced(0, 2));
      driver.setBounds(r.reduced(4, 0));
    }
  };

  int getNumRows() override { return (int)rowsShown.size(); }
  void paintListBoxItem(int, juce::Graphics &, int, int, bool) override {}
  juce::Component *refreshComponentForRow(int row, bool, juce::Component *existing) override {
    auto *view = dynamic_cast<RowView *>(existing);
    if (!juce::isPositiveAndBelow(row, (int)rowsShown.size())) {
      delete existing;
      return nullptr;
    }
    if (!view) {
      delete existing;
      view = new RowView(*this);
    }
    view->update(rowsShown[(size_t)row]);
    return view;
  }

  juce::String rowTitle(const pulse::layout::Row &r) const {
    return r.pair ? juce::String(input ? "Input " : "Output ") + juce::String(2 * r.index + 1) + "/" + juce::String(2 * r.index + 2)
                  : pulse::layout::channelNumberName(input, r.index);
  }
  juce::String rowDetail(const pulse::layout::Row &r) const {
    if (r.pair) {
      auto n = [&](int c) { return c < dev.driverNames.size() ? dev.driverNames[c] : juce::String(); };
      return (r.driverEnabled ? juce::String("Stereo pair") : juce::String("Not enabled in the driver")) + "  " + n(2 * r.index) + " / " + n(2 * r.index + 1);
    }
    const auto n = r.index < dev.driverNames.size() ? dev.driverNames[r.index] : juce::String();
    return (r.driverEnabled ? n : n + "  (off in driver)");
  }
  juce::String rowAlias(const pulse::layout::Row &r) const {
    if (r.pair)
      return r.index < dev.pairAliases.size() ? dev.pairAliases[r.index] : juce::String();
    return r.index < dev.aliases.size() ? dev.aliases[r.index] : juce::String();
  }
  void setOffered(const pulse::layout::Row &r, bool on) {
    auto l = e.channelLayout(input);
    (r.pair ? l.pairOff : l.monoOff).setBit(r.index, !on);
    if (!e.setChannelLayout(input, l))
      hint.setText("Connect a device first: the layout is kept per device.", juce::dontSendNotification);
    refresh(true);
  }
  void setAlias(const pulse::layout::Row &r, const juce::String &text) {
    if (text == rowAlias(r))
      return;
    const bool ok = r.pair ? e.setPairAlias(input, r.index, text) : e.setChannelAlias(input, r.index, text);
    if (!ok)
      hint.setText("The name could not be saved (no device, or the settings folder is not writable).", juce::dontSendNotification);
    refresh(true);
  }
  void applyAll(bool mono, bool stereo) {
    auto l = e.channelLayout(input);
    l.monoOff.clear();
    l.pairOff.clear();
    if (!mono && dev.span > 0)
      l.monoOff.setRange(0, dev.span, true);
    if (!stereo && dev.span > 1)
      l.pairOff.setRange(0, (dev.span + 1) / 2, true);
    e.setChannelLayout(input, l);
    refresh(true);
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
        mainNote.setText(why.isNotEmpty() ? why : juce::String("That output cannot be used."), juce::dontSendNotification);
        refreshMasters(true);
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
    mainNote.setText(ok ? juce::String() : why.isNotEmpty() ? why : juce::String("That output cannot be used."), juce::dontSendNotification);
    refreshMasters(true);
  }
  void refreshMasters(bool force) {
    if (input)
      return;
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

  juce::Component *driverAnchor = nullptr;

public:
  // Approved UI: Sections > Driver channels... opens the same panel under the given anchor.
  void openDriverChannels(juce::Component *anchor) {
    driverAnchor = anchor;
    driverChannels.onClick();
    driverAnchor = nullptr;
  }
  std::function<void()> beforeDriverChange;
  std::function<void(const juce::String &)> afterDriverChange;
  HardwareChannelsPage(Engine &engine, bool inputs) : e(engine), input(inputs) {
    setOpaque(true);
    for (auto *c : std::array<juce::Component *, 10>{&list, &heading, &device, &summary, &hint, &columns, &allOn, &stereoOnly, &monoOnly, &driverChannels})
      addAndMakeVisible(c);
    heading.setText(input ? "Hardware inputs" : "Hardware outputs", juce::dontSendNotification);
    PulseTheme::style(heading, 13, true);
    PulseTheme::style(device, 12, true, PulseTheme::cyan);
    PulseTheme::style(summary, 11, false, PulseTheme::muted);
    PulseTheme::style(hint, 11, false, PulseTheme::muted);
    PulseTheme::style(columns, 10, false, PulseTheme::muted);
    columns.setText("OFFER   TYPE     CHANNEL                    DRIVER NAME                                        NAME SHOWN IN SELECTORS", juce::dontSendNotification);
    hint.setText(input ? "Switched-on Mono channels and Stereo pairs are the inputs offered on channel strips and in the input patch. Existing routes are never changed here."
                       : "Switched-on Stereo pairs and Mono outputs are offered in output selectors. Existing assignments are never changed here; unknown outputs are never assigned automatically.",
                 juce::dontSendNotification);
    hint.setJustificationType(juce::Justification::topLeft);
    list.setRowHeight(30);
    list.setColour(juce::ListBox::backgroundColourId, PulseTheme::bgPrimary);
    allOn.setTooltip("Offer every enabled channel as Mono and every complete pair as Stereo (default).");
    stereoOnly.setTooltip("Offer only Stereo pairs (typical for a stereo interface or a console's stereo returns).");
    monoOnly.setTooltip("Offer only Mono channels (typical for microphone inputs).");
    allOn.onClick = [this] { applyAll(true, true); };
    stereoOnly.onClick = [this] { applyAll(false, true); };
    monoOnly.onClick = [this] { applyAll(true, false); };
    driverChannels.setTooltip("Enable or disable channels in the driver itself (reopens the device; stop playback first).");
    driverChannels.onClick = [this] {
      auto *d = e.devices.getCurrentAudioDevice();
      if (!d || !e.canEditInserts()) {
        hint.setText(!d ? "Connect a device in Audio Devices first." : "Stop playback and recording to change driver channels.", juce::dontSendNotification);
        return;
      }
      auto panel = std::make_unique<ChannelSelectionPanel>(e);
      juce::Component::SafePointer<HardwareChannelsPage> safe(this);
      panel->beforeApply = [safe] { if (safe && safe->beforeDriverChange) safe->beforeDriverChange(); };
      panel->afterApply = [safe](const juce::String &error) {
        if (!safe)
          return;
        if (safe->afterDriverChange)
          safe->afterDriverChange(error);
        safe->refresh(true);
      };
      juce::Component *anchor = driverAnchor != nullptr && driverAnchor->isShowing() ? driverAnchor : &driverChannels;
      if (anchor->isShowing())
        juce::CallOutBox::launchAsynchronously(std::move(panel), anchor->getScreenBounds(), nullptr);
    };
    if (!input) {
      for (auto *c : std::array<juce::Component *, 5>{&mainOut, &broadcastOut, &mainLabel, &broadcastLabel, &mainNote})
        addAndMakeVisible(c);
      mainLabel.setText("Main Master", juce::dontSendNotification);
      broadcastLabel.setText("Broadcast Master", juce::dontSendNotification);
      for (auto *l : {&mainLabel, &broadcastLabel})
        PulseTheme::style(*l, 12, true);
      PulseTheme::style(mainNote, 11, false, pulse::look::c(0xfff59e0b));
      mainOut.setTitle("Main Master output");
      broadcastOut.setTitle("Broadcast Master output");
      mainOut.setTooltip("Main Master output pair, mono output or No output. Main is processed either way.");
      broadcastOut.setTooltip("Broadcast Master output, independent of Main. No output keeps Broadcast processing internally.");
      mainOut.onChange = [this] { applyMaster(false); };
      broadcastOut.onChange = [this] { applyMaster(true); };
    }
    refresh(true);
  }
  ~HardwareChannelsPage() override { list.setModel(nullptr); }
  void refresh(bool force = false) {
    auto *d = e.devices.getCurrentAudioDevice();
    const auto key = d ? e.devices.getCurrentAudioDeviceType() + "|" + e.deviceEndpointName(input) + "|" + (input ? d->getActiveInputChannels() : d->getActiveOutputChannels()).toString(16)
                       : juce::String();
    if (force || key != shownKey || shownSerial != e.layoutSerial.load()) {
      shownKey = key;
      shownSerial = e.layoutSerial.load();
      dev = e.layoutDevice(input);
      rowsShown = pulse::layout::rows(dev);
      list.updateContent();
      list.repaint();
      const auto endpoint = d ? e.deviceEndpointName(input) : juce::String();
      device.setText(!d ? juce::String("No audio device connected")
                     : endpoint.isEmpty() ? juce::String(input ? "No input device (output-only operation)" : "No output device (internal processing only)")
                                          : endpoint + "  [" + pulse::io::kindName(dev.kind).toUpperCase() + "]  " + e.devices.getCurrentAudioDeviceType(),
                     juce::dontSendNotification);
      summary.setText(juce::String(dev.enabled.countNumberOfSetBits()) + " of " + juce::String(dev.span) + " channels enabled in the driver. Offered: " +
                          juce::String(pulse::layout::offeredMonoCount(dev)) + " mono, " + juce::String(pulse::layout::offeredPairCount(dev)) + " stereo.",
                      juce::dontSendNotification);
    }
    driverChannels.setEnabled(d != nullptr);
    refreshMasters(force);
  }
  // Test hooks
  int rowCountForTest() const { return (int)rowsShown.size(); }
  void setOfferedForTest(bool pair, int index, bool on) { setOffered({pair, index, true, !on}, on); }
  void setAliasForTest(bool pair, int index, const juce::String &a) { setAlias({pair, index, true, true}, a); }
  void applyAllForTest(bool mono, bool stereo) { applyAll(mono, stereo); }
  juce::ComboBox &mainOutputForTest() { return mainOut; }
  juce::ComboBox &broadcastOutputForTest() { return broadcastOut; }
  juce::String summaryForTest() const { return summary.getText(); }
  juce::String noteForTest() const { return mainNote.getText(); }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    if (!mastersCard.isEmpty())
      pulseui::card(g, mastersCard, "Master outputs");
  }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(26);
    driverChannels.setBounds(top.removeFromRight(juce::jmin(140, top.getWidth() / 3)).reduced(2));
    heading.setBounds(top);
    device.setBounds(r.removeFromTop(22));
    summary.setBounds(r.removeFromTop(20));
    if (!input) {
      mastersCard = r.removeFromTop(104);
      auto m = mastersCard.reduced(10).withTrimmedTop(30);
      for (auto [label, box] : {std::pair{&mainLabel, &mainOut}, std::pair{&broadcastLabel, &broadcastOut}}) {
        auto row = m.removeFromTop(28);
        label->setBounds(row.removeFromLeft(140));
        box->setBounds(row.removeFromLeft(juce::jmin(360, row.getWidth())).reduced(0, 2));
        if (box == &mainOut)
          mainNote.setBounds(row.reduced(8, 0));
      }
      r.removeFromTop(6);
    } else
      mastersCard = {};
    hint.setBounds(r.removeFromTop(34));
    auto buttons = r.removeFromTop(28);
    for (auto *b : {&allOn, &stereoOnly, &monoOnly})
      b->setBounds(buttons.removeFromLeft(juce::jmin(140, buttons.getWidth() / 3)).reduced(2));
    r.removeFromTop(4);
    columns.setBounds(r.removeFromTop(18));
    list.setBounds(r);
  }
};
