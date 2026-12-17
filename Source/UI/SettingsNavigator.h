#pragma once
// Phase 3 centralized Settings: the category list and search of the Settings window. Each category shows a page that
// already exists (Audio Devices, Routing, Monitor mixes, External audio, General preferences) or a small page that
// delegates to existing engine and application functions, so there is still one source of truth for every setting.
#include "EnterpriseTheme.h"
#include <array>
#include <functional>
#include <vector>

namespace pulse::settings {
enum class Category { General = 0, AudioDevices, InputConfig, OutputConfig, Midi, Routing, MonitorMixes, Plugins, Recording, Performance, Appearance, Shortcuts, Advanced };
constexpr int categoryCount = 13;
struct Info {
  const char *name, *description, *keywords;
};
inline const std::array<Info, categoryCount> &infos() {
  static const std::array<Info, categoryCount> list{{
      {"General", "Project safety, autosave, default mix mode and updates", "autosave recovery backup project update version about mix mode"},
      {"Audio Devices", "Backend, input and output device, sample rate, buffer and driver channels", "driver asio wasapi core audio alsa jack backend interface sample rate buffer size device reconnect"},
      {"Input Configuration", "Which inputs are offered as Mono channels and Stereo pairs, and their names", "input channel mono stereo pair alias name enable hardware"},
      {"Output Configuration", "Main and Broadcast Master outputs, Mono and Stereo outputs and their names", "output main master broadcast master no output mono stereo pair alias speaker"},
      {"MIDI Devices", "MIDI inputs and controllers available to instruments", "midi keyboard controller input device clock"},
      {"Routing and Patching", "Input patch, output patch, buses, signal flow and the routing matrix", "routing patch matrix bus buses signal flow direct out send compensated latency loopback feedback"},
      {"Monitor Mixes", "Optional musician monitor (IEM) mixes and their outputs", "monitor iem in-ear foldback musician mix"},
      {"Plugins", "Plug-in scanning, insert safety and the plug-in manager", "plugin plug-in vst vst3 au scan sandbox insert"},
      {"Recording", "Record folder, file format and input arming", "record recording folder wav file arm take"},
      {"Performance and Latency", "Processing mode, latency report, round trip and callback health", "latency performance cpu buffer round trip compensation low latency dropouts deadline"},
      {"Appearance", "Graphics style, navigation, channel density and panels", "appearance theme graphics flat 3d navigation rail density narrow inspector browser"},
      {"Keyboard Shortcuts", "Keys for transport, navigation and editing", "keyboard shortcut key hotkey"},
      {"Advanced", "External audio processors and diagnostics", "external soundgrid insert hardware diagnostics advanced"},
  }};
  return list;
}
inline juce::String name(int c) { return juce::isPositiveAndBelow(c, categoryCount) ? juce::String(infos()[(size_t)c].name) : juce::String(); }
inline juce::String description(int c) { return juce::isPositiveAndBelow(c, categoryCount) ? juce::String(infos()[(size_t)c].description) : juce::String(); }
// Categories whose name, description or keywords contain every word of the query (case-insensitive).
inline std::vector<int> search(const juce::String &query) {
  std::vector<int> r;
  juce::StringArray words;
  words.addTokens(query.toLowerCase(), " ", "");
  words.removeEmptyStrings();
  for (int c = 0; c < categoryCount; ++c) {
    const auto &i = infos()[(size_t)c];
    const auto text = (juce::String(i.name) + " " + i.description + " " + i.keywords).toLowerCase();
    bool all = true;
    for (auto &w : words)
      all &= text.contains(w);
    if (all)
      r.push_back(c);
  }
  return r;
}
} // namespace pulse::settings

class SettingsNavigator : public juce::Component {
  juce::Label title;
  juce::TextEditor search;
  juce::TextButton close{juce::String::fromUTF8("\xc3\x97")};
  juce::TextButton detach{"Window"}; // P3A-08: open Settings in its own resizable, modeless window (or dock it back)
  bool detached = false;
  std::array<juce::TextButton, pulse::settings::categoryCount> rows;
  std::vector<int> visible;
  int active = 0;
  void filter() {
    visible = pulse::settings::search(search.getText());
    for (auto &b : rows)
      b.setVisible(false);
    for (int c : visible)
      rows[(size_t)c].setVisible(true);
    resized();
    repaint();
  }

public:
  std::function<void(int)> onSelect;
  std::function<void()> onClose, onDetach;
  SettingsNavigator() {
    title.setText("Settings", juce::dontSendNotification);
    PulseTheme::style(title, 15, true);
    addAndMakeVisible(title);
    search.setTextToShowWhenEmpty("Search settings", PulseTheme::muted);
    search.setTitle("Search settings");
    search.setTooltip("Type to find a setting, e.g. buffer, mono, alias, IEM, MIDI. Enter opens the first match.");
    search.setColour(juce::TextEditor::backgroundColourId, pulse::look::c(0xff15181c));
    search.setColour(juce::TextEditor::outlineColourId, PulseTheme::border);
    search.onTextChange = [this] { filter(); };
    search.onReturnKey = [this] {
      if (!visible.empty() && onSelect)
        onSelect(visible.front());
    };
    search.onEscapeKey = [this] {
      if (search.isEmpty()) {
        if (onClose)
          onClose();
      } else
        search.clear(), filter();
    };
    addAndMakeVisible(search);
    close.setTooltip("Close Settings (Esc) and return to the workspace. Audio keeps running.");
    close.onClick = [this] {
      if (onClose)
        onClose();
    };
    addAndMakeVisible(close);
    detach.onClick = [this] {
      if (onDetach)
        onDetach();
    };
    setDetached(false);
    addAndMakeVisible(detach);
    for (int c = 0; c < pulse::settings::categoryCount; ++c) {
      auto &b = rows[(size_t)c];
      b.setButtonText(pulse::settings::name(c));
      b.setTooltip(pulse::settings::description(c));
      b.setClickingTogglesState(false);
      b.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
      b.setColour(juce::TextButton::buttonOnColourId, PulseTheme::active);
      b.setColour(juce::TextButton::textColourOnId, PulseTheme::cyan);
      b.setColour(juce::TextButton::textColourOffId, PulseTheme::text);
      b.setConnectedEdges(juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
      b.onClick = [this, c] {
        if (onSelect)
          onSelect(c);
      };
      addAndMakeVisible(b);
    }
    filter();
  }
  void setActive(int c) {
    active = c;
    for (int k = 0; k < pulse::settings::categoryCount; ++k)
      rows[(size_t)k].setToggleState(k == c, juce::dontSendNotification);
  }
  int activeCategory() const { return active; }
  void setDetached(bool d) {
    detached = d;
    detach.setButtonText(d ? "Dock" : "Window");
    detach.setTooltip(d ? "Put Settings back inside the main window." : "Open Settings in its own resizable window. The main window stays usable and audio keeps running.");
    close.setTooltip(d ? "Close the Settings window. Audio keeps running." : "Close Settings (Esc) and return to the workspace. Audio keeps running.");
  }
  bool isDetached() const { return detached; }
  juce::Button &detachForTest() { return detach; }
  // Test hooks
  void setSearchForTest(const juce::String &s) {
    search.setText(s, false);
    filter();
  }
  int visibleCountForTest() const { return (int)visible.size(); }
  bool rowVisibleForTest(int c) const { return rows[(size_t)c].isVisible() && !rows[(size_t)c].getBounds().isEmpty(); }
  juce::TextButton &rowForTest(int c) { return rows[(size_t)c]; }
  juce::Button &closeForTest() { return close; }
  void searchReturnForTest() { search.onReturnKey(); }
  static constexpr int preferredWidth = 206, narrowWidth = 168;
  void paint(juce::Graphics &g) override {
    g.setColour(pulse::look::c(0xff181b1f));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.f);
    g.setColour(PulseTheme::border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f), 5.f, 1.f);
    if (visible.empty()) {
      g.setColour(PulseTheme::muted);
      g.setFont(PulseTheme::font(11));
      g.drawFittedText("No setting matches \"" + search.getText() + "\".", getLocalBounds().reduced(12).withTrimmedTop(80).removeFromTop(40), juce::Justification::topLeft, 2);
    }
  }
  void resized() override {
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(28);
    close.setBounds(top.removeFromRight(28).reduced(1));
    detach.setBounds(top.removeFromRight(64).reduced(1));
    title.setBounds(top);
    r.removeFromTop(4);
    search.setBounds(r.removeFromTop(26));
    r.removeFromTop(8);
    const int h = juce::jlimit(22, 30, r.getHeight() / pulse::settings::categoryCount);
    for (int c : visible)
      rows[(size_t)c].setBounds(r.removeFromTop(h).reduced(0, 1));
  }
};
