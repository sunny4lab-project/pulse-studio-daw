#pragma once
#include "EnterpriseTheme.h"
#include "ChromeCache.h"
namespace pulseui {
// Approved UI (design/approved-ui/README.md): workspaces without their own approved image keep their layout and share
// the approved shell and palette. With approvedCards() on, cards are flat rounded panels with the approved title.
inline bool& approvedCards(){static bool on=false;return on;}   // message thread only
inline void card(juce::Graphics& g,juce::Rectangle<int> b,const juce::String& title){
 if(b.isEmpty())return;
 if(approvedCards()){g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat().reduced(.5f),8.f);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat().reduced(.5f),8.f,1.f);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(juce::jlimit(12.f,17.f,(float)b.getHeight()*.5f)));g.drawFittedText(title,b.reduced(12,0).removeFromTop(31),juce::Justification::centredLeft,1,.85f);return;}
 if(!PulseTheme::lowGraphics){// 3D console: cached raised card with a bevelled title band
  pulse::chrome::card(g,b,PulseTheme::panel,pulse::look::c(0xff0f1113));
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(12,true));
  g.drawFittedText(title,b.reduced(8,0).removeFromTop(29),juce::Justification::centredLeft,1);return;}
 g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);
 if(!PulseTheme::lowGraphics&&b.getHeight()>35){
  auto header=b.toFloat().reduced(1.f);header.setHeight(28.f);
  g.setGradientFill(juce::ColourGradient(pulse::look::c(0xff243345),header.getCentreX(),header.getY(),
                                       pulse::look::c(0xff111c28),header.getCentreX(),header.getBottom(),false));
  g.fillRoundedRectangle(header,4.f);
  g.setColour(juce::Colours::white.withAlpha(0.11f));
  g.drawHorizontalLine((int)(header.getY()+1),header.getX()+6,header.getRight()-6);
 }
 g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat().reduced(.5f),5,1);
 g.drawHorizontalLine(b.getY()+29,(float)b.getX(),(float)b.getRight());
 g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(12,true));
 g.drawFittedText(title,b.reduced(8,0).removeFromTop(29),juce::Justification::centredLeft,1);
}
inline void kv(juce::Graphics& g,juce::Rectangle<int> b,const juce::String& key,const juce::String& value){g.setColour(PulseTheme::border.withAlpha(.6f));g.drawHorizontalLine(b.getBottom()-1,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::text);g.drawFittedText(key,b.removeFromLeft(b.getWidth()*42/100),juce::Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.drawFittedText(value,b,juce::Justification::centredRight,1);}
inline void meter(juce::Graphics& g,juce::Rectangle<int> b,float pk){auto q=b.toFloat();g.setColour(PulseTheme::bgPrimary);g.fillRect(q);g.setColour(PulseTheme::border);g.drawRect(q);q=q.reduced(1);q.setWidth(q.getWidth()*juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(pk,-60.f)+60.f)/60.f));g.setColour(PulseTheme::cyan);g.fillRect(q);}
}
