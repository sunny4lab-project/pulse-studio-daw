#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <functional>
#include <utility>
#include "EnterpriseTheme.h"

class ArrangementDevicePanel final : public juce::Component {
public:
 ArrangementDevicePanel() {
  title.setText("AUDIO DEVICE", juce::dontSendNotification);
  PulseTheme::style(title, 11, true, PulseTheme::text);
  PulseTheme::style(name, 12, true, PulseTheme::text);
  PulseTheme::style(format, 11, false, PulseTheme::muted);
  for (auto* component : std::array<juce::Component*, 4>{&title, &name, &format, &open})
   addAndMakeVisible(component);
  open.setTooltip("Open the Audio Devices workspace");
  refresh(nullptr);
 }

 void setOpenAction(std::function<void()> action) { open.onClick = std::move(action); }

 void refresh(juce::AudioIODevice* device) {
  const bool active = device != nullptr && device->isPlaying();
  name.setText(active ? device->getName() : juce::String("Audio offline"), juce::dontSendNotification);
  format.setText(active ? juce::String(device->getCurrentSampleRate() / 1000.0, 1)
                            + " kHz / " + juce::String(device->getCurrentBufferSizeSamples()) + " samples"
                        : juce::String("Connect an audio interface"), juce::dontSendNotification);
 }

 void paint(juce::Graphics& g) override {
  g.fillAll(PulseTheme::panel);
  g.setColour(PulseTheme::border);
  g.drawRect(getLocalBounds());
 }

 void resized() override {
  auto bounds = getLocalBounds().reduced(8, 5);
  title.setBounds(bounds.removeFromTop(19));
  name.setBounds(bounds.removeFromTop(21));
  format.setBounds(bounds.removeFromTop(19));
  open.setBounds(bounds.removeFromBottom(25));
 }

private:
 juce::Label title, name, format;
 juce::TextButton open{"Open Audio Devices"};
};
