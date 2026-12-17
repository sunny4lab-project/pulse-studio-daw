#pragma once
#include <juce_dsp/juce_dsp.h>
#include "../SpectrumCapture.h"
#include "EnterpriseTheme.h"

class MasterSpectrum final : public juce::Component, private juce::Timer {
public:
 explicit MasterSpectrum(pulse::SpectrumCapture& source) : capture(source) {
  setTitle("Master output spectrum");
  for (std::size_t i = 0; i < window.size(); ++i)
   window[i] = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * i / window.size());
  startTimerHz(12);
 }

 bool isOnline() const { return deviceRate > 0; }
 // UI capture only: show a fixed spectrum shape without audio.
 void setLevelsForCapture(const std::function<float(float)>& shape) {
  for (std::size_t b = 0; b < levels.size(); ++b)
   levels[b] = shown[b] = juce::jlimit(0.f, 1.f, shape(b / float(levels.size() - 1)));
  hasFrame = true;
  repaint();
 }
 void setDeviceRate(double rate) {
  if (deviceRate == rate)
   return;
  deviceRate = rate;
  hasFrame = false;
  shown.fill(0);
  repaint();
 }

 void paint(juce::Graphics& g) override {
  auto area = getLocalBounds();
  g.fillAll(PulseTheme::panel);
  g.setColour(PulseTheme::border);
  g.drawRect(area);
  area.reduce(6, 5);
  g.setFont(PulseTheme::font(11, true));
  g.setColour(PulseTheme::text);
  g.drawFittedText("OUTPUT SPECTRUM", area.removeFromTop(18), juce::Justification::centredLeft, 1);
  g.setFont(PulseTheme::font(9));
  g.setColour(PulseTheme::muted);
  g.drawFittedText(deviceRate > 0 ? juce::String::fromUTF8("Post-master \xc2\xb7 dBFS") : juce::String("Audio offline"),
                   area.removeFromBottom(16), juce::Justification::centredLeft, 1);
  if (!hasFrame || area.isEmpty())
   return;
  // Approved frame styling: narrow rounded bars (about 55% of each slot), lime, quieter bands dimmer.
  const float slot = area.getWidth() / static_cast<float>(levels.size());
  const float bar = juce::jlimit(1.f, 4.f, slot * 0.55f);
  for (std::size_t band = 0; band < levels.size(); ++band) {
   const float level = shown[band];
   const float height = area.getHeight() * level;
   if (height < 0.5f)
    continue;
   const float x = area.getX() + band * slot + (slot - bar) * 0.5f;
   g.setColour(pulse::look::c(0xffc4f58a).withAlpha(0.45f + 0.55f * level));
   g.fillRoundedRectangle(x, area.getBottom() - height, bar, height, std::min(1.2f, bar * 0.5f));
  }
 }

private:
 static constexpr auto size = pulse::SpectrumCapture::frameSize;
 pulse::SpectrumCapture& capture;
 juce::dsp::FFT fft{pulse::SpectrumCapture::fftOrder};
 pulse::SpectrumCapture::Frame frame;
 std::array<float, size * 2> bins{};
 std::array<float, size> window{};
 std::array<float, 48> levels{}, shown{};   // shown = levels with a short release so bars do not flicker
 double deviceRate = 0;
 bool hasFrame = false;

 void timerCallback() override {
  if (!isShowing() || deviceRate <= 0)
   return;
  if (capture.read(frame) && frame.rate == deviceRate) {
   levels.fill(0);
   const double top = std::min(20000.0, frame.rate * 0.5);
   for (const auto& channel : frame.channels) {
    bins.fill(0);
    for (std::size_t i = 0; i < size; ++i)
     bins[i] = channel[i] * window[i];
    fft.performFrequencyOnlyForwardTransform(bins.data(), true);
    for (std::size_t bin = 1; bin < size / 2; ++bin) {
     const double hz = bin * frame.rate / size;
     if (hz < 20 || hz > top || top <= 20)
      continue;
     const auto band = std::min(levels.size() - 1, static_cast<std::size_t>(
      std::log(hz / 20.0) / std::log(top / 20.0) * levels.size()));
     const auto db = juce::Decibels::gainToDecibels(bins[bin] * (4.f / size), -80.f);
     levels[band] = std::max(levels[band], juce::jlimit(0.f, 1.f, (db + 80.f) / 80.f));
    }
   }
   for (std::size_t b = 0; b < levels.size(); ++b)
    shown[b] = std::max(levels[b], shown[b] * 0.82f);
   hasFrame = true;
   repaint();
  }
  capture.request();
 }

 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterSpectrum)
};
