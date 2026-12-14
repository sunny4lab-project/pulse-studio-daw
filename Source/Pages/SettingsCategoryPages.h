#pragma once
// Phase 3 Settings categories that had no page of their own. Each one shows and changes existing state only:
// MIDI inputs through the device manager, processing mode through Engine::setCompensated (same guard as the Routing
// page), latency figures from AudioDevicePage's report, and keys from Main's key handler. No setting is stored twice.
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"
#include "../UI/WorkspaceCards.h"
#include "AudioDevicePage.h"

namespace pulse::settingsui {
// A titled card with wrapped text lines (read-only information).
inline void textCard(juce::Graphics &g, juce::Rectangle<int> r, const juce::String &title, const juce::StringArray &lines) {
  pulseui::card(g, r, title);
  auto a = r.reduced(12).withTrimmedTop(32);
  g.setFont(PulseTheme::font(11.5f));
  for (auto &l : lines) {
    if (a.getHeight() < 16)
      break;
    const bool head = l.startsWith("#");
    g.setColour(head ? PulseTheme::cyan : PulseTheme::text);
    g.drawFittedText(head ? l.substring(1) : l, a.removeFromTop(19), juce::Justification::centredLeft, 1);
  }
}
} // namespace pulse::settingsui

// ---- MIDI Devices ----
class MidiDevicesPage : public juce::Component, private juce::ListBoxModel {
  Engine &e;
  juce::Array<juce::MidiDeviceInfo> inputs;
  juce::ListBox list{"MIDI inputs", this};
  juce::Label heading, note;
  juce::TextButton rescan{"Refresh"};
  int getNumRows() override { return inputs.size(); }
  void paintListBoxItem(int row, juce::Graphics &g, int w, int h, bool selected) override {
    if (!juce::isPositiveAndBelow(row, inputs.size()))
      return;
    const bool on = e.devices.isMidiInputDeviceEnabled(inputs[row].identifier);
    g.fillAll(selected ? PulseTheme::active : row % 2 ? PulseTheme::panel : PulseTheme::bgPrimary);
    auto box = juce::Rectangle<float>(10.f, (float)h / 2.f - 6.f, 12.f, 12.f);
    g.setColour(on ? PulseTheme::cyan : PulseTheme::muted);
    g.drawRoundedRectangle(box, 2.f, 1.2f);
    if (on)
      g.fillRoundedRectangle(box.reduced(3.f), 1.f);
    g.setColour(on ? PulseTheme::text : PulseTheme::muted);
    g.setFont(PulseTheme::font(12));
    g.drawFittedText(inputs[row].name + (on ? "  - enabled" : "  - off"), 32, 0, w - 40, h, juce::Justification::centredLeft, 1);
  }
  void toggle(int row) {
    if (!juce::isPositiveAndBelow(row, inputs.size()))
      return;
    const auto id = inputs[row].identifier;
    e.devices.setMidiInputDeviceEnabled(id, !e.devices.isMidiInputDeviceEnabled(id));
    list.repaint();
  }
  void listBoxItemClicked(int row, const juce::MouseEvent &) override { toggle(row); }
  void returnKeyPressed(int row) override { toggle(row); }

public:
  explicit MidiDevicesPage(Engine &engine) : e(engine) {
    setOpaque(true);
    for (auto *c : std::array<juce::Component *, 4>{&list, &heading, &note, &rescan})
      addAndMakeVisible(c);
    heading.setText("MIDI INPUTS", juce::dontSendNotification);
    PulseTheme::style(heading, 13, true);
    PulseTheme::style(note, 11, false, PulseTheme::muted);
    note.setJustificationType(juce::Justification::topLeft);
    note.setText("Enabled inputs play the instrument rack (Instruments). Loading an instrument also enables every connected input, as before. "
                 "MIDI never changes audio routing.",
                 juce::dontSendNotification);
    list.setRowHeight(28);
    list.setColour(juce::ListBox::backgroundColourId, PulseTheme::bgPrimary);
    rescan.onClick = [this] { refresh(); };
    refresh();
  }
  ~MidiDevicesPage() override { list.setModel(nullptr); }
  void refresh() {
    const auto now = juce::MidiInput::getAvailableDevices();
    if (now != inputs) {
      inputs = now;
      list.updateContent();
    }
    list.repaint();
    if (inputs.isEmpty())
      note.setText("No MIDI input is connected. Connect a keyboard or controller and press Refresh.", juce::dontSendNotification);
  }
  int inputCountForTest() const { return inputs.size(); }
  void paint(juce::Graphics &g) override { g.fillAll(PulseTheme::bgPrimary); }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(26);
    rescan.setBounds(top.removeFromRight(100).reduced(2));
    heading.setBounds(top);
    note.setBounds(r.removeFromTop(38));
    list.setBounds(r);
  }
};

// ---- Plugins ----
class PluginSettingsPage : public juce::Component {
  Engine &e;
  juce::TextButton manager{"Open Plugin Manager"};
  juce::StringArray lines;
  juce::Rectangle<int> card;

public:
  std::function<void()> onOpenManager;
  explicit PluginSettingsPage(Engine &engine) : e(engine) {
    setOpaque(true);
    addAndMakeVisible(manager);
    manager.setTooltip("Scan, organise and load plug-ins; crash-safe insert racks.");
    manager.onClick = [this] { if (onOpenManager) onOpenManager(); };
    refresh();
  }
  void refresh() {
    juce::StringArray l;
    l.add("#Plug-in formats");
    juce::StringArray formats;
    for (auto *f : e.pluginFormats.getFormats())
      formats.add(f->getName());
    l.add(formats.joinIntoString(", "));
    l.add("#Safety");
    l.add("Scanning runs in a separate process; a crashing or hanging plug-in is skipped and reported.");
    l.add("Inserts that report latency are listed in Performance and Latency; Main stays at 0 added samples in Low latency mode.");
    l.add("Plug-in changes while audio runs are applied at a block boundary (structural editing protection).");
    if (l != lines) {
      lines = l;
      repaint();
    }
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    pulse::settingsui::textCard(g, card, "Plugins", lines);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    manager.setBounds(r.removeFromTop(30).removeFromLeft(200).reduced(2));
    r.removeFromTop(6);
    card = r.removeFromTop(juce::jmin(r.getHeight(), 230));
  }
};

// ---- Recording ----
class RecordingSettingsPage : public juce::Component {
  Engine &e;
  juce::StringArray lines;
  juce::Rectangle<int> card;

public:
  explicit RecordingSettingsPage(Engine &engine) : e(engine) { setOpaque(true); refresh(); }
  void refresh() {
    int armed = 0, assigned = 0;
    for (int i = 0; i < e.channelCount(); ++i) {
      armed += e.ch[i].recordArm.load() ? 1 : 0;
      assigned += e.ch[i].source.load() >= 0 ? 1 : 0;
    }
    juce::StringArray l;
    l.add("#Inputs");
    l.add(juce::String(assigned) + " of " + juce::String(e.channelCount()) + " Main channels have an input; " + juce::String(armed) + " armed for recording.");
    l.add("Recording follows each channel's input as chosen in Mono / Stereo routing; no separate record patch.");
    l.add("#Files");
    l.add("Stereo programme and multichannel input takes are written as WAV; the file is chosen when the take starts.");
    l.add("Recording is protected: routing and structural edits that would interrupt a take are refused while it runs.");
    l.add("#Scope");
    l.add("Take management, punch and Arrangement recording belong to the next development phase (after Phase 3 review).");
    if (l != lines) {
      lines = l;
      repaint();
    }
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    pulse::settingsui::textCard(g, card, "Recording", lines);
  }
  void resized() override { card = getLocalBounds().reduced(8).removeFromTop(juce::jmin(getHeight() - 16, 230)); }
};

// ---- Performance and Latency ----
class PerformancePage : public juce::Component {
  Engine &e;
  juce::ComboBox mode;
  juce::Label modeLabel, modeNote;
  juce::TextButton devices{"Buffer size and sample rate..."};
  juce::StringArray latency, health;
  juce::Rectangle<int> latencyCard, healthCard;

public:
  std::function<void()> onOpenDevices;
  explicit PerformancePage(Engine &engine) : e(engine) {
    setOpaque(true);
    for (auto *c : std::array<juce::Component *, 4>{&mode, &modeLabel, &modeNote, &devices})
      addAndMakeVisible(c);
    modeLabel.setText("Processing mode", juce::dontSendNotification);
    PulseTheme::style(modeLabel, 12, true);
    PulseTheme::style(modeNote, 11, false, PulseTheme::muted);
    modeNote.setJustificationType(juce::Justification::topLeft);
    mode.addItem("Low latency (Main and monitor mixes add 0 samples)", 1);
    mode.addItem("Compensated (align plug-in delay on Main)", 2);
    mode.setTitle("Processing mode");
    mode.onChange = [this] {
      if (!e.canEditInserts()) {
        refresh();
        return;
      }
      e.setCompensated(mode.getSelectedId() == 2);
      refresh();
    };
    devices.onClick = [this] { if (onOpenDevices) onOpenDevices(); };
    refresh();
  }
  void refresh() {
    mode.setEnabled(e.canEditInserts());
    if (!mode.isPopupActive())
      mode.setSelectedId(e.compensated.load() ? 2 : 1, juce::dontSendNotification);
    modeNote.setText(e.canEditInserts() ? "Same setting as Routing > Matrix. Broadcast latency never affects Main, FOH or IEM monitoring."
                                        : "Stop playback and recording to change the processing mode.",
                     juce::dontSendNotification);
    auto l = AudioDevicePage::latencyReportLines(e);
    juce::StringArray h;
    auto *d = e.devices.getCurrentAudioDevice();
    const auto &cd = e.callbackDeadline;
    h.add("Audio CPU: " + (d ? juce::String(e.devices.getCpuUsage() * 100.0, 1) + " %" : juce::String("offline")));
    h.add("Callbacks: " + juce::String((juce::int64)cd.callbacks.load()) + ", deadline misses: " + juce::String((int)cd.missedDeadlines.load()));
    h.add("Peak callback: " + juce::String(cd.peakPermille.load() / 10.0, 1) + " % of the buffer deadline");
    h.add("Driver xruns: " + (d && d->getXRunCount() >= 0 ? juce::String(d->getXRunCount()) : juce::String("not reported")));
    h.add("A deadline miss is a warning; Phase 2 low-buffer limits (PH2-01) remain open.");
    if (l != latency || h != health) {
      latency = l;
      health = h;
      repaint();
    }
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    pulse::settingsui::textCard(g, latencyCard, "Latency", latency);
    pulse::settingsui::textCard(g, healthCard, "Callback health", health);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    auto row = r.removeFromTop(30);
    modeLabel.setBounds(row.removeFromLeft(130));
    mode.setBounds(row.removeFromLeft(juce::jmin(380, row.getWidth() * 2 / 3)).reduced(0, 2));
    devices.setBounds(row.removeFromRight(juce::jmin(220, row.getWidth())).reduced(2));
    modeNote.setBounds(r.removeFromTop(24));
    r.removeFromTop(4);
    const int lh = juce::jmin(r.getHeight() * 3 / 5, 44 + 19 * juce::jmax(6, latency.size()));
    latencyCard = r.removeFromTop(lh);
    r.removeFromTop(6);
    healthCard = r.removeFromTop(juce::jmin(r.getHeight(), 150));
  }
};

// ---- Keyboard Shortcuts ----
class ShortcutsPage : public juce::Component {
  juce::StringArray lines;
  juce::Rectangle<int> card;

public:
  ShortcutsPage() {
    setOpaque(true);
    const juce::String cmd =
#if JUCE_MAC
        "Cmd";
#else
        "Ctrl";
#endif
    lines = {"#Application",
             cmd + "+,  Open or close Settings",
             "Esc  Close Settings (search field: clear the search first)",
             cmd + "+B  Show or hide the navigation rail",
             cmd + "+Shift+M  Cycle the monitor panel size",
             "#Mixer (channel selected)",
             cmd + "+T  Add a channel",
             cmd + "+R  Rename the selected channel",
             cmd + "+C / " + cmd + "+V  Copy / paste channel settings",
             cmd + "+D  Duplicate the channel",
             "Delete  Remove the channel (asks first)",
             "#Arrangement",
             "M  Add a marker at the playhead;  [ / ]  previous / next marker",
             "Timeline editing keys: see the Arrangement editor tooltips"};
  }
  void paint(juce::Graphics &g) override {
    g.fillAll(PulseTheme::bgPrimary);
    pulse::settingsui::textCard(g, card, "Keyboard shortcuts", lines);
  }
  void resized() override { card = getLocalBounds().reduced(8).removeFromTop(juce::jmin(getHeight() - 16, 44 + 19 * lines.size())); }
};
