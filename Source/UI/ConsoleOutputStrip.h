#pragma once
#include "../AudioEngine.h"
#include "EnterpriseTheme.h"
#include "VerticalStereoMeter.h"
#include "InsertButton.h"
#include "StripInserts.h"
#include "RepaintGate.h"
#include "ChromeCache.h"
#include "StripParts.h"
// A native bus or master strip; references existing project faders, no duplicate DSP.
class ConsoleOutputStrip : public juce::Component {
 Engine& e;int bus;juce::Slider& gain;juce::Label name,panText,peakReadout;juce::Slider pan;juce::TextButton mute{"M"},solo{"S"},fx{"FX"},fx2{"+ Insert"},fx3{"+ Insert"};
 bool isMaster()const{return bus<0;}pulse::RepaintGate meterGate;PulseMeter::Hold hold;
public:
 std::function<void()> onFX,onRename;
 // PH12 channel-strip alternatives (0 = approved strip): compact insert list instead of the insert buttons.
 int style=0;pulse::strip::InsertList inserts;std::function<void(int)> onInsertBypass,onInsertEditor;
 void setStyle(int st){style=juce::jlimit(0,3,st);inserts.style=style;inserts.open=style==1;inserts.rack=isMaster()?&e.masterInserts:&e.busInserts[(size_t)bus];inserts.setVisible(style>0);inserts.refresh();resized();repaint();}
 // Test hooks: run the same handlers a click or drag would.
 void setMuteForTest(bool v){mute.setToggleState(v,juce::dontSendNotification);mute.onClick();}
 void setSoloForTest(bool v){solo.setToggleState(v,juce::dontSendNotification);solo.onClick();}
 void setPanForTest(float v){pan.setValue(v,juce::sendNotificationSync);}
 void clickInsertForTest(){fx.onClick();}
 ConsoleOutputStrip(Engine& engine,int b,juce::Slider& slider):e(engine),bus(b),gain(slider){
  addChildComponent(inserts);inserts.onOpenRack=[this](int){if(onFX)onFX();};inserts.onBypass=[this](int k){if(onInsertBypass)onInsertBypass(k);else if(onFX)onFX();inserts.refresh();};inserts.onEditor=[this](int k){if(onInsertEditor)onInsertEditor(k);else if(onFX)onFX();};inserts.onLayout=[this]{resized();repaint();};
  for(auto* c:std::array<juce::Component*,10>{&name,&panText,&pan,&mute,&solo,&fx,&gain,&peakReadout,&fx2,&fx3})addAndMakeVisible(c);
  name.setJustificationType(juce::Justification::centred);PulseTheme::style(name,11,true,juce::Colour(0xffd9e0e7));PulseTheme::style(peakReadout,12,true,juce::Colour(0xffc4f58a));peakReadout.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),12.f,juce::Font::bold));peakReadout.setTooltip("Master output peak");peakReadout.setJustificationType(juce::Justification::centred);name.addMouseListener(this,false);panText.setJustificationType(juce::Justification::centred);PulseTheme::style(panText,10,false,PulseTheme::muted);
  gain.setSliderStyle(juce::Slider::LinearVertical);pulse::strip::styleFader(gain);gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);gain.setSkewFactorFromMidPoint(-12);gain.getProperties().set("pulseCompactFader",true);
  pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1,1,.01);pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);pan.setDoubleClickReturnValue(true,0);pan.setEnabled(!isMaster());pan.onValueChange=[this]{if(!isMaster())e.busPan[bus]=(float)pan.getValue();};
  mute.setClickingTogglesState(true);solo.setClickingTogglesState(true);solo.setEnabled(!isMaster());solo.setTooltip(isMaster()?"Master solo is not applicable":"Solo this bus in main and auxiliary bus mixes");mute.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffa83240));mute.onClick=[this]{if(isMaster())e.masterMute=mute.getToggleState();else e.busMute[bus]=mute.getToggleState();};solo.onClick=[this]{if(!isMaster())e.busSolo[bus]=solo.getToggleState();};for(auto* button:{&fx,&fx2,&fx3})button->onClick=[this]{if(onFX)onFX();};
 }
 ~ConsoleOutputStrip()override{name.removeMouseListener(this);removeChildComponent(&gain);}
 void update(const juce::String& text){if(style>0){const int h=inserts.preferredHeight();if(inserts.refresh()&&h!=inserts.preferredHeight())resized();}if(isMaster()){pulseRefreshInsertButton(fx,e.masterInserts,0);pulseRefreshInsertButton(fx2,e.masterInserts,1);pulseRefreshInsertButton(fx3,e.masterInserts,2);{const float db=juce::Decibels::gainToDecibels(std::max(e.masterLeft.load(),e.masterRight.load()),-100.f);const auto t=db<=-99.f?juce::String("-inf dBFS"):juce::String(db,1)+" dBFS";if(peakReadout.getText()!=t)peakReadout.setText(t,juce::dontSendNotification);}}else pulseRefreshInsertButton(fx,e.busInserts[(size_t)bus],0);if(name.getText()!=text)name.setText(text,juce::dontSendNotification);float p=isMaster()?0.f:e.busPan[bus].load();if(!pan.isMouseButtonDown())pan.setValue(p,juce::dontSendNotification);panText.setText(std::abs(p)<.01f?"C":juce::String(p<0?"L":"R")+juce::String((int)std::round(std::abs(p)*100)),juce::dontSendNotification);mute.setToggleState(isMaster()?e.masterMute.load():e.busMute[bus].load(),juce::dontSendNotification);solo.setToggleState(!isMaster()&&e.busSolo[bus].load(),juce::dontSendNotification);
  // Lean UI: only the meter area repaints, and only when a meter segment changes.
  const float ml=isMaster()?e.masterLeft.load():e.busLeft[bus].load(),mr=isMaster()?e.masterRight.load():e.busRight[bus].load();hold.update(ml,mr);
  if(isShowing()){const auto area=meterArea();pulse::DisplaySignature s;PulseMeter::sign(s,area,ml,mr,hold);meterGate.repaintIfChanged(*this,s,area);}}
 juce::Rectangle<int> meterArea()const{return {getWidth()-19,gain.getY()+8,15,std::max(1,gain.getHeight()-32)};}
 void mouseDown(const juce::MouseEvent& ev)override{if(!ev.mods.isPopupMenu()){if(ev.eventComponent==this&&hold.clip&&meterArea().expanded(2).contains(ev.getPosition())){hold.clip=false;repaint(meterArea());}return;}juce::PopupMenu m;m.addItem(1,"Plugin inserts");m.addItem(2,"Rename bus",!isMaster());m.addItem(3,"Reset fader");juce::Component::SafePointer<ConsoleOutputStrip> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&name),[self](int id){if(!self)return;if(id==1&&self->onFX)self->onFX();if(id==2&&self->onRename)self->onRename();if(id==3)self->gain.setValue(0,juce::sendNotificationSync);});}
 void paint(juce::Graphics& g)override{auto b=getLocalBounds().toFloat().reduced(1);
  if(!PulseTheme::lowGraphics){// 3D console: cached raised panel and recessed fader/meter bed
   pulse::chrome::panel(g,getLocalBounds().reduced(1),isMaster()?juce::Colour(0xff34432f):juce::Colour(0xff2d3238),isMaster()?juce::Colour(0xff1f281d):juce::Colour(0xff1d2025),juce::Colour(0xff0f1113),5.f);
   if(gain.getHeight()>40)pulse::chrome::well(g,juce::Rectangle<int>(gain.getX()-2,gain.getY()+2,getWidth()-gain.getX()-1,gain.getHeight()-20),juce::Colour(0xff14171b),4.f);
  }else{g.setColour(isMaster()?juce::Colour(0xff28322a):juce::Colour(0xff262a30));g.fillRoundedRectangle(b,5);g.setColour(juce::Colour(0xff373e46));g.drawRoundedRectangle(b,5,1);}const juce::uint32 colours[]={0xfff59e0b,0xff14e8c6,0xffa855f7,0xff94a3b8,0xff3b82f6,0xff06b6d4,0xff0ea5e9,0xff10b981,0xffc084fc,0xff38bdf8};g.setColour(isMaster()?juce::Colour(0xffc4f58a):juce::Colour(colours[bus%10]));g.fillRoundedRectangle(name.getBounds().toFloat().withHeight(3),1);
  if(isMaster()&&peakReadout.isVisible()){auto rb=peakReadout.getBounds().reduced(3,3).toFloat();g.setColour(juce::Colour(0xff0b0e11));g.fillRoundedRectangle(rb,3.f);g.setColour(juce::Colour(0xff2b3138));g.drawRoundedRectangle(rb,3.f,1.f);}
  PulseMeter::drawStereoHold(g,meterArea(),isMaster()?e.masterLeft.load():e.busLeft[bus].load(),isMaster()?e.masterRight.load():e.busRight[bus].load(),hold);
 }
 void resized()override{auto r=getLocalBounds().reduced(4);r.removeFromTop(1);name.setBounds(r.removeFromTop(22));r.removeFromTop(4);const bool masterView=isMaster();
  if(style>0){for(auto* b:{&fx,&fx2,&fx3}){b->setVisible(false);b->setBounds(0,0,0,0);}pan.setVisible(!masterView);panText.setVisible(!masterView);solo.setVisible(!masterView);peakReadout.setVisible(masterView);
   if(masterView)peakReadout.setBounds(r.removeFromTop(27));inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));r.removeFromTop(2);
   if(!masterView){pan.setBounds(r.removeFromTop(24));panText.setBounds(r.removeFromTop(13));}
   auto buttons=r.removeFromBottom(21);mute.setBounds(masterView?buttons.reduced(1):buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));if(!masterView)solo.setBounds(buttons.reduced(1));r.removeFromRight(18);gain.setBounds(r);return;}
  fx.setVisible(true);pan.setVisible(!masterView);panText.setVisible(!masterView);solo.setVisible(!masterView);peakReadout.setVisible(masterView);fx2.setVisible(masterView&&getHeight()>=235);fx3.setVisible(masterView&&getHeight()>=285);if(masterView){peakReadout.setBounds(r.removeFromTop(27));fx.setBounds(r.removeFromTop(20).reduced(1));if(fx2.isVisible())fx2.setBounds(r.removeFromTop(20).reduced(1));if(fx3.isVisible())fx3.setBounds(r.removeFromTop(20).reduced(1));}else{fx.setBounds(r.removeFromTop(20).reduced(1));pan.setBounds(r.removeFromTop(24));panText.setBounds(r.removeFromTop(13));}auto buttons=r.removeFromBottom(21);mute.setBounds(masterView?buttons.reduced(1):buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));if(!masterView)solo.setBounds(buttons.reduced(1));r.removeFromRight(18);gain.setBounds(r);}
};
