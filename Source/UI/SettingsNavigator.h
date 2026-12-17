#pragma once
// Phase 3 centralized Settings: the category list and search of the Settings window. Each category shows a page that
// already exists (Audio Devices, Routing, Monitor mixes, External audio, General preferences) or a small page that
// delegates to existing engine and application functions, so there is still one source of truth for every setting.
#include "EnterpriseTheme.h"
#include <array>
#include <functional>
#include <vector>
#include <algorithm>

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
    if (approved) { // approved order (design/approved-ui/routing.png): the design's seven, then the others
      std::vector<int> v;
      for (int c : approvedOrder())
        if (std::find(visible.begin(), visible.end(), c) != visible.end() || (c == (int)pulse::settings::Category::InputConfig && std::find(visible.begin(), visible.end(), (int)pulse::settings::Category::OutputConfig) != visible.end()))
          v.push_back(c);
      visible = v;
    }
    for (auto &b : rows)
      b.setVisible(false);
    for (auto &b : navRows)
      b.setVisible(false);
    for (int c : visible)
      (approved ? static_cast<juce::Component &>(navRows[(size_t)c]) : rows[(size_t)c]).setVisible(true);
    resized();
    repaint();
  }
  // Approved navigator row: large label, selection with an accent bar.
  struct NavRow final : juce::Button {
    NavRow() : juce::Button({}) { setWantsKeyboardFocus(true); }
    void paintButton(juce::Graphics &g, bool hover, bool) override {
      auto r = getLocalBounds().toFloat().reduced(1.f, 2.f);
      if (getToggleState() || hover) {
        g.setColour(getToggleState() ? PulseTheme::selection.brighter(.06f) : PulseTheme::strip.withAlpha(.6f));
        g.fillRoundedRectangle(r, 6.f);
      }
      if (getToggleState()) {
        g.setColour(PulseTheme::accent);
        g.fillRoundedRectangle(r.getX(), r.getY(), 4.f, r.getHeight(), 2.f);
      }
      if (hasKeyboardFocus(false)) {
        g.setColour(PulseTheme::accent.brighter(.3f));
        g.drawRoundedRectangle(r, 6.f, 1.2f);
      }
      g.setColour(PulseTheme::text);
      g.setFont(PulseTheme::font(18.f));
      g.drawFittedText(getButtonText(), getLocalBounds().reduced(17, 0), juce::Justification::centredLeft, 1, .8f);
    }
  };
  std::array<NavRow, pulse::settings::categoryCount> navRows;
  bool approved = false;
  static const std::vector<int> &approvedOrder() {
    using C = pulse::settings::Category;
    static const std::vector<int> o{(int)C::AudioDevices, (int)C::InputConfig, (int)C::Routing, (int)C::Midi, (int)C::Recording, (int)C::Appearance, (int)C::Plugins,
                                    (int)C::General, (int)C::MonitorMixes, (int)C::Performance, (int)C::Shortcuts, (int)C::Advanced};
    return o;
  }
  static juce::String approvedName(int c) {
    using C = pulse::settings::Category;
    switch ((C)c) {
    case C::InputConfig: return "Input / Output";
    case C::Midi: return "MIDI";
    case C::Routing: return "Routing";
    case C::Performance: return "Performance";
    case C::Shortcuts: return "Shortcuts";
    default: return pulse::settings::name(c);
    }
  }
  int separatorY = -1;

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
      auto &n = navRows[(size_t)c];
      n.setButtonText(approvedName(c));
      n.setTitle(approvedName(c));
      n.setTooltip(c == (int)pulse::settings::Category::InputConfig ? juce::String("Inputs and outputs: friendly names, Mono / Stereo pairs and enabled channels; Main and Broadcast outputs are in Routing") : pulse::settings::description(c));
      n.onClick = [this, c] {
        if (onSelect)
          onSelect(c);
      };
      addChildComponent(n);
    }
    filter();
  }
  void setApproved(bool a) {
    if (approved == a)
      return;
    approved = a;
    title.setVisible(!a);
    if (a) {
      search.getProperties().set("pulseApprovedSearch", true);
      search.setIndents(40, 0);
      search.setFont(PulseTheme::font(16.f));
      search.setJustification(juce::Justification::centredLeft);
      search.setTextToShowWhenEmpty(juce::String::fromUTF8("Search settings\xe2\x80\xa6"), PulseTheme::muted);
    } else {
      search.getProperties().remove("pulseApprovedSearch");
      search.setIndents(4, 4);
      search.setJustification(juce::Justification::topLeft);
      search.setTextToShowWhenEmpty("Search settings", PulseTheme::muted);
    }
    filter();
    setActive(active);
  }
  bool isApproved() const { return approved; }
  juce::Button &navRowForTest(int c) { return navRows[(size_t)c]; }
  void setActive(int c) {
    active = c;
    const int shownActive = approved && c == (int)pulse::settings::Category::OutputConfig ? (int)pulse::settings::Category::InputConfig : c;
    for (int k = 0; k < pulse::settings::categoryCount; ++k) {
      rows[(size_t)k].setToggleState(k == c, juce::dontSendNotification);
      navRows[(size_t)k].setToggleState(k == shownActive, juce::dontSendNotification);
    }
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
  bool rowVisibleForTest(int c) const {
    if (approved && c == (int)pulse::settings::Category::OutputConfig)
      c = (int)pulse::settings::Category::InputConfig; // approved: one Input / Output entry
    const juce::Component &x = approved ? static_cast<const juce::Component &>(navRows[(size_t)c]) : rows[(size_t)c];
    return x.isVisible() && !x.getBounds().isEmpty();
  }
  juce::TextButton &rowForTest(int c) { return rows[(size_t)c]; }
  juce::Button &closeForTest() { return close; }
  void searchReturnForTest() { search.onReturnKey(); }
  static constexpr int preferredWidth = 206, narrowWidth = 168;
  static constexpr int approvedWidth = 234;
  void paint(juce::Graphics &g) override {
    if (approved) {
      g.setColour(PulseTheme::panel.darker(.08f));
      g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.f);
      g.setColour(PulseTheme::border);
      g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f), 8.f, 1.f);
      if (separatorY > 0) {
        g.drawHorizontalLine(separatorY, 18.f, (float)getWidth() - 18.f);
      }
      if (visible.empty()) {
        g.setColour(PulseTheme::muted);
        g.setFont(PulseTheme::font(15.5f));
        g.drawFittedText("No setting matches \"" + search.getText() + "\".", getLocalBounds().reduced(18).withTrimmedTop(20).removeFromTop(60), juce::Justification::topLeft, 3);
      }
      return;
    }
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
    if (approved) {
      auto r = getLocalBounds().reduced(9, 0);
      r.removeFromTop(24);
      auto bottom = r.removeFromBottom(96);
      bottom.removeFromTop(10);
      search.setBounds(bottom.removeFromTop(38).reduced(4, 0));
      bottom.removeFromTop(8);
      auto b = bottom.removeFromTop(30).reduced(4, 0);
      close.setBounds(b.removeFromRight(30));
      b.removeFromRight(6);
      detach.setBounds(b.removeFromRight(76));
      const int h = juce::jlimit(36, 56, (r.getHeight() - 18) / std::max(1, (int)visible.size()));
      separatorY = -1;
      for (size_t k = 0; k < visible.size(); ++k) {
        if (k == 7) {
          separatorY = r.getY() + 8;
          r.removeFromTop(17);
        }
        navRows[(size_t)visible[k]].setBounds(r.removeFromTop(h));
      }
      return;
    }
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
