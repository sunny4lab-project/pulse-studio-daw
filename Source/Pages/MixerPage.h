#pragma once
#include "../UI/EnterpriseTheme.h"
#include "../UI/ChromeCache.h"
// Owns the mixer workspace surface; existing controls are reparented, not duplicated.
class MixerPage : public juce::Component {
public:
 void attach(juce::Component& c){addAndMakeVisible(c);}
 // Empty state: area (in this component) where input strips would be, or empty when there are strips.
 void setEmptyHint(juce::Rectangle<int> area){if(area!=emptyHint){emptyHint=area;repaint();}}
 bool approved=false;   // approved UI: strips sit directly on the window background (design/approved-ui/main-mixer.png)
 void paint(juce::Graphics& g) override {
  if(approved){paintEmptyHint(g);return;}
  auto r=getLocalBounds().toFloat().reduced(0.5f);if(r.isEmpty())return;
  // 3D console: the mixer is a recessed bay the raised strips sit in (cached nine-slice).
  if(!PulseTheme::lowGraphics){pulse::chrome::well(g,getLocalBounds(),pulse::look::c(0xff15181c),6.f);paintEmptyHint(g);return;}
  if(PulseTheme::lowGraphics)g.setColour(PulseTheme::panel);
  else g.setGradientFill(juce::ColourGradient(pulse::look::c(0xff24272c),r.getCentreX(),r.getY(),
                                           pulse::look::c(0xff1b2025),r.getCentreX(),r.getBottom(),false));
  g.fillRoundedRectangle(r,5.f);
  g.setColour(PulseTheme::border);g.drawRoundedRectangle(r,5.f,1.f);
  if(!PulseTheme::lowGraphics&&r.getWidth()>12.f){
   g.setColour(juce::Colours::white.withAlpha(0.09f));
   g.drawHorizontalLine((int)(r.getY()+2),r.getX()+6,r.getRight()-6);
  }
  paintEmptyHint(g);
 }
private:
 juce::Rectangle<int> emptyHint;
 void paintEmptyHint(juce::Graphics& g){
  if(emptyHint.getWidth()<160||emptyHint.getHeight()<60)return;
  auto m=emptyHint.withSizeKeepingCentre(std::min(emptyHint.getWidth()-20,460),64);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(14.f,true));
  g.drawFittedText("No input channels yet",m.removeFromTop(24),juce::Justification::centred,1);
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(12.f));
  g.drawFittedText("Connect an interface in Settings > Audio devices (or click the engine status below), then choose Create mixer inputs.",m,juce::Justification::centredTop,3);
 }
};
