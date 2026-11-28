#pragma once
#include "../AudioEngine.h"
#include "EnterpriseTheme.h"
// A native bus or master strip; references existing project faders, no duplicate DSP.
class ConsoleOutputStrip : public juce::Component {
 Engine& e;int bus;juce::Slider& gain;juce::Label name,panText;juce::Slider pan;juce::TextButton mute{"M"},solo{"S"},fx{"FX"};
 bool isMaster()const{return bus<0;}
public:
 std::function<void()> onFX,onRename;
 ConsoleOutputStrip(Engine& engine,int b,juce::Slider& slider):e(engine),bus(b),gain(slider){
  for(auto* c:std::array<juce::Component*,7>{&name,&panText,&pan,&mute,&solo,&fx,&gain})addAndMakeVisible(c);
  name.setJustificationType(juce::Justification::centred);PulseTheme::style(name,10,true,juce::Colour(0xff080c11));name.addMouseListener(this,false);panText.setJustificationType(juce::Justification::centred);PulseTheme::style(panText,10,false,PulseTheme::muted);
  gain.setSliderStyle(juce::Slider::LinearVertical);gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,54,18);gain.setSkewFactorFromMidPoint(-12);gain.getProperties().set("pulseCompactFader",true);
  pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1,1,.01);pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);pan.setDoubleClickReturnValue(true,0);pan.setEnabled(!isMaster());pan.onValueChange=[this]{if(!isMaster())e.busPan[bus]=(float)pan.getValue();};
  mute.setClickingTogglesState(true);solo.setClickingTogglesState(true);solo.setEnabled(!isMaster());solo.setTooltip(isMaster()?"Master solo is not applicable":"Solo this bus in main and auxiliary bus mixes");mute.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffa83240));mute.onClick=[this]{if(isMaster())e.masterMute=mute.getToggleState();else e.busMute[bus]=mute.getToggleState();};solo.onClick=[this]{if(!isMaster())e.busSolo[bus]=solo.getToggleState();};fx.onClick=[this]{if(onFX)onFX();};
 }
 ~ConsoleOutputStrip()override{name.removeMouseListener(this);removeChildComponent(&gain);}
 void update(const juce::String& text){if(name.getText()!=text)name.setText(text,juce::dontSendNotification);float p=isMaster()?0.f:e.busPan[bus].load();if(!pan.isMouseButtonDown())pan.setValue(p,juce::dontSendNotification);panText.setText(std::abs(p)<.01f?"C":juce::String(p<0?"L":"R")+juce::String((int)std::round(std::abs(p)*100)),juce::dontSendNotification);mute.setToggleState(isMaster()?e.masterMute.load():e.busMute[bus].load(),juce::dontSendNotification);solo.setToggleState(!isMaster()&&e.busSolo[bus].load(),juce::dontSendNotification);if(isShowing())repaint();}
 void mouseDown(const juce::MouseEvent& ev)override{if(!ev.mods.isPopupMenu())return;juce::PopupMenu m;m.addItem(1,"Plugin inserts");m.addItem(2,"Rename bus",!isMaster());m.addItem(3,"Reset fader");juce::Component::SafePointer<ConsoleOutputStrip> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&name),[self](int id){if(!self)return;if(id==1&&self->onFX)self->onFX();if(id==2&&self->onRename)self->onRename();if(id==3)self->gain.setValue(0,juce::sendNotificationSync);});}
 void paint(juce::Graphics& g)override{auto b=getLocalBounds().toFloat().reduced(1);g.setColour(juce::Colour(0xff111923));g.fillRoundedRectangle(b,5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b,5,1);const juce::uint32 colours[]={0xfff59e0b,0xff14e8c6,0xffa855f7,0xff94a3b8,0xff3b82f6,0xff06b6d4,0xff0ea5e9,0xff10b981,0xffc084fc,0xff38bdf8};g.setColour(isMaster()?PulseTheme::cyan:juce::Colour(colours[bus%10]));g.fillRoundedRectangle(name.getBounds().toFloat(),3);
  for(int k=0;k<2;++k){auto r=juce::Rectangle<int>(getWidth()-19+k*8,gain.getY()+8,7,std::max(1,gain.getHeight()-32));float pk=isMaster()?(k?e.masterRight.load():e.masterLeft.load()):(k?e.busRight[bus].load():e.busLeft[bus].load());float v=juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(pk,-60.f)+60.f)/60.f);g.setColour(PulseTheme::bgPrimary);g.fillRect(r);for(int j=0;j<14;++j){auto cell=r.removeFromBottom(r.getHeight()/(14-j)).reduced(0,1);g.setColour(j<v*14?(j>=13?juce::Colour(0xffe25a61):j>=11?juce::Colour(0xfff59e0b):PulseTheme::cyan):juce::Colour(0xff1e2d3f));g.fillRect(cell);}}
 }
 void resized()override{auto r=getLocalBounds().reduced(4);r.removeFromTop(1);name.setBounds(r.removeFromTop(22));r.removeFromTop(4);pan.setBounds(r.removeFromTop(24));panText.setBounds(r.removeFromTop(13));fx.setBounds(r.removeFromBottom(25).withSizeKeepingCentre(std::min(32,r.getWidth()),23));auto buttons=r.removeFromBottom(21);mute.setBounds(buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));solo.setBounds(buttons.reduced(1));r.removeFromRight(18);gain.setBounds(r);}
};
