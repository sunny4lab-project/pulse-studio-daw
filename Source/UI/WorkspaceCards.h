#pragma once
#include "EnterpriseTheme.h"
namespace pulseui {
inline void card(juce::Graphics& g,juce::Rectangle<int> b,const juce::String& title){if(b.isEmpty())return;g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat().reduced(.5f),5,1);g.drawHorizontalLine(b.getY()+29,(float)b.getX(),(float)b.getRight());g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(12,true));g.drawFittedText(title,b.reduced(8,0).removeFromTop(29),juce::Justification::centredLeft,1);}
inline void kv(juce::Graphics& g,juce::Rectangle<int> b,const juce::String& key,const juce::String& value){g.setColour(PulseTheme::border.withAlpha(.6f));g.drawHorizontalLine(b.getBottom()-1,(float)b.getX(),(float)b.getRight());g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::text);g.drawFittedText(key,b.removeFromLeft(b.getWidth()*42/100),juce::Justification::centredLeft,1);g.setColour(PulseTheme::muted);g.drawFittedText(value,b,juce::Justification::centredRight,1);}
inline void meter(juce::Graphics& g,juce::Rectangle<int> b,float pk){auto q=b.toFloat();g.setColour(PulseTheme::bgPrimary);g.fillRect(q);g.setColour(PulseTheme::border);g.drawRect(q);q=q.reduced(1);q.setWidth(q.getWidth()*juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(pk,-60.f)+60.f)/60.f));g.setColour(PulseTheme::cyan);g.fillRect(q);}
}
