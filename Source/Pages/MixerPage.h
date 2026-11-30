#pragma once
#include "../UI/EnterpriseTheme.h"
// Owns the mixer workspace surface; existing controls are reparented, not duplicated.
class MixerPage : public juce::Component {
public:
 void attach(juce::Component& c){addAndMakeVisible(c);}
 void paint(juce::Graphics& g) override {
  auto r=getLocalBounds().toFloat().reduced(0.5f);if(r.isEmpty())return;
  if(PulseTheme::lowGraphics)g.setColour(PulseTheme::panel);
  else g.setGradientFill(juce::ColourGradient(juce::Colour(0xff192535),r.getCentreX(),r.getY(),
                                           PulseTheme::panel.darker(0.3f),r.getCentreX(),r.getBottom(),false));
  g.fillRoundedRectangle(r,5.f);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(r,5.f,1.f);
  if(!PulseTheme::lowGraphics&&r.getWidth()>12.f){
   g.setColour(juce::Colours::white.withAlpha(0.09f));
   g.drawHorizontalLine((int)(r.getY()+2),r.getX()+6,r.getRight()-6);
  }
 }
};
