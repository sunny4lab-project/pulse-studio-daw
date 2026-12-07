#pragma once
#include "EnterpriseTheme.h"
class StatusBar : public juce::Component {
 juce::Label *system=nullptr,*routing=nullptr;juce::Label brand,driver;
public:
 // Clicking the engine/device text opens Settings > Audio devices.
 std::function<void()> onOpenAudio;
 void mouseUp(const juce::MouseEvent& e)override{if(onOpenAudio&&e.mouseWasClicked()&&(e.eventComponent==&driver||e.eventComponent==system||e.eventComponent==&brand))onOpenAudio();}
 static int preferredHeight(int width){return width>=1100?PulseTheme::statusHeight:36;}
 void setDriver(const juce::String& text){driver.setText(text,juce::dontSendNotification);}
 void bind(juce::Label& s,juce::Label& r){brand.setText("PULSE AUDIO ENGINE",juce::dontSendNotification);PulseTheme::style(brand,10,true,PulseTheme::cyan);PulseTheme::style(driver,10,false,PulseTheme::muted);addAndMakeVisible(brand);addAndMakeVisible(driver);system=&s;routing=&r;addAndMakeVisible(system);addAndMakeVisible(routing);PulseTheme::style(s,11,false,PulseTheme::muted);PulseTheme::style(r,11,false,PulseTheme::cyan);s.setMinimumHorizontalScale(.75f);r.setMinimumHorizontalScale(.8f);
  for(juce::Label* l:{&brand,&driver,system}){l->addMouseListener(this,false);l->setMouseCursor(juce::MouseCursor::PointingHandCursor);l->setTooltip("Open audio device settings");}}
 void paint(juce::Graphics& g) override {g.fillAll(PulseTheme::statusSurface);g.setColour(PulseTheme::border);g.drawHorizontalLine(0,0,(float)getWidth());}
 void resized() override {if(!system)return;auto r=getLocalBounds().reduced(8,2);if(getWidth()>=1100){brand.setBounds(r.removeFromLeft(126));driver.setBounds(r.removeFromRight(std::min(150,r.getWidth()/5)));system->setBounds(r.removeFromLeft(r.getWidth()*68/100));routing->setBounds(r);}else{auto top=r.removeFromTop(16);brand.setBounds(top.removeFromLeft(126));driver.setBounds(top.removeFromRight(std::min(110,top.getWidth()/3)));routing->setBounds(top);system->setBounds(r);}}
};
