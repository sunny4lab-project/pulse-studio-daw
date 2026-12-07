#pragma once
#include "EnterpriseTheme.h"
#include "WorkspaceManager.h"
#include <functional>

// Tab strip shown in the Settings page header: General | Audio devices | External audio.
// Each tab selects an existing workspace, so the pages, their callbacks and their
// shortcuts are unchanged; only where they are reached from moved off the rail.
class SettingsTabs : public juce::Component {
 static constexpr std::array<Workspace, 3> targets{Workspace::Settings, Workspace::AudioDevices, Workspace::SoundGrid};
 std::array<juce::TextButton, 3> tabs{juce::TextButton{"General"}, juce::TextButton{"Audio devices"}, juce::TextButton{"External audio"}};
public:
 std::function<void(int workspace)> onSelect;
 SettingsTabs() {
  for (size_t i = 0; i < tabs.size(); ++i) {
   auto& tab = tabs[i];
   tab.setClickingTogglesState(false);
   tab.setColour(juce::TextButton::buttonOnColourId, PulseTheme::active);
   tab.setColour(juce::TextButton::textColourOnId, PulseTheme::cyan);
   tab.setTooltip(juce::String("Settings: ") + tab.getButtonText());
   tab.onClick = [this, i] { if (onSelect) onSelect(static_cast<int>(targets[i])); };
   addAndMakeVisible(tab);
  }
 }
 void setActive(int workspace) {
  for (size_t i = 0; i < tabs.size(); ++i) tabs[i].setToggleState(static_cast<int>(targets[i]) == workspace, juce::dontSendNotification);
 }
 int activeIndex() const {
  for (size_t i = 0; i < tabs.size(); ++i) if (tabs[i].getToggleState()) return (int)i;
  return -1;
 }
 juce::TextButton& tab(int i) { return tabs[(size_t)juce::jlimit(0, 2, i)]; }
 static constexpr int preferredWidth = 372;
 void resized() override {
  auto r = getLocalBounds();
  const int w = r.getWidth() / (int)tabs.size();
  for (auto& t : tabs) t.setBounds(r.removeFromLeft(w).reduced(2, 1));
 }
};
