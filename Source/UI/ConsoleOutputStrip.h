#pragma once
#include "../AudioEngine.h"
#include "EnterpriseTheme.h"
#include "VerticalStereoMeter.h"
#include "InsertButton.h"
#include "StripInserts.h"
#include "RepaintGate.h"
#include "ChromeCache.h"
#include "StripParts.h"
#include "DesignBridge/FigmaParts.h"
// A native bus or master strip; references existing project faders, no duplicate DSP.
class ConsoleOutputStrip : public juce::Component {
 Engine& e;int bus;juce::Slider& gain;juce::Label name,panText,peakReadout;juce::Slider pan;juce::TextButton mute{"M"},solo{"S"},fx{"FX"},fx2{"+ Insert"},fx3{"+ Insert"};
 bool isMaster()const{return bus<0;}pulse::RepaintGate meterGate;PulseMeter::Hold hold;
public:
 std::function<void()> onFX,onRename;
 // PH12 channel-strip alternatives (0 = approved strip): compact insert list instead of the insert buttons.
 int style=0;pulse::strip::InsertList inserts;std::function<void(int)> onInsertBypass,onInsertEditor;
 void setStyle(int st){style=juce::jlimit(0,4,st);inserts.style=style==4?1:style;inserts.open=style==1||style==4;inserts.rack=isMaster()?&e.masterInserts:&e.busInserts[(size_t)bus];inserts.setVisible(style>0&&(style!=4||secInserts));applyApprovedLook();inserts.refresh();resized();repaint();}
 // Approved UI bus strip (style 4): the same geometry as the approved channel strip; sections are display only.
 bool secIo=false,secInserts=false,secSends=false,secFaders=true,secMeters=true;juce::Rectangle<int> colourBar,panLabels,approvedMeter;juce::Label readout,route;
 void setSections(bool io,bool ins,bool sends,bool faders,bool meters){if(io==secIo&&ins==secInserts&&sends==secSends&&faders==secFaders&&meters==secMeters)return;secIo=io;secInserts=ins;secSends=sends;secFaders=faders;secMeters=meters;if(style==4){applyApprovedLook();resized();repaint();}}
 juce::Colour busColour()const{const juce::uint32 colours[]={0xfff59e0b,0xff14e8c6,0xffa855f7,0xff94a3b8,0xff3b82f6,0xff06b6d4,0xff0ea5e9,0xff10b981,0xffc084fc,0xff38bdf8};return isMaster()?pulse::look::c(0xff9c9c9e):juce::Colour(colours[bus%10]);}
 void updateReadout(){if(style!=4||readout.isBeingEdited())return;const double v=gain.getValue();const juce::String t=pulse::strip::approvedDb(v,gain.getMinimum());if(readout.getText()!=t)readout.setText(t,juce::dontSendNotification);}
 void applyApprovedLook(){const bool a=style==4;
  if(!figma()){figmaGeom={};for(auto* x:std::array<juce::Component*,4>{&gain,&pan,&mute,&solo})x->getProperties().remove("pulseFigma");}
  for(auto* b:{&mute,&solo}){if(a)b->getProperties().set("pulseApproved",true);else b->getProperties().remove("pulseApproved");}
  if(a){pan.getProperties().set("pulseApproved",true);}else pan.getProperties().remove("pulseApproved");
  if(a&&readout.getParentComponent()==nullptr){addChildComponent(readout);addChildComponent(route);readout.setJustificationType(juce::Justification::centred);readout.setEditable(false,true,false);readout.setTooltip("Fader level. Double-click to type a value.");
   readout.onTextChange=[this]{const auto t=readout.getText();gain.setValue(t.trim().startsWithIgnoreCase("-inf")?gain.getMinimum():t.retainCharacters("+-0123456789.").getDoubleValue(),juce::sendNotificationSync);updateReadout();};
   route.setJustificationType(juce::Justification::centred);route.setFont(PulseTheme::font(11.f));}
  readout.setVisible(a&&secFaders);route.setVisible(a&&secIo);readout.setFont(figma()?pulse::bridge::font(pulse::figma::text::readout):pulse::strip::readoutFont());readout.setColour(juce::Label::textColourId,figma()?pulse::bridge::resolve(pulse::figma::text::readout.c):PulseTheme::text.withAlpha(.82f));route.setColour(juce::Label::textColourId,PulseTheme::muted);
  pulse::bridge::markText(readout,figma());pulse::bridge::markText(name,figma());
  name.setFont(figma()?pulse::bridge::font(pulse::figma::text::stripName):a?pulse::strip::nameFont():PulseTheme::font(11,true));name.setColour(juce::Label::textColourId,a?PulseTheme::text:pulse::look::c(0xffd9e0e7));
  if(a){gain.getProperties().set("pulseApproved",true);}else gain.getProperties().remove("pulseApproved");
  gain.setTextBoxStyle(a?juce::Slider::NoTextBox:juce::Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);updateReadout();}
 // Test hooks: run the same handlers a click or drag would.
 void setMuteForTest(bool v){mute.setToggleState(v,juce::dontSendNotification);mute.onClick();}
 void setSoloForTest(bool v){solo.setToggleState(v,juce::dontSendNotification);solo.onClick();}
 void setPanForTest(float v){pan.setValue(v,juce::sendNotificationSync);}
 void clickInsertForTest(){fx.onClick();}
 ConsoleOutputStrip(Engine& engine,int b,juce::Slider& slider):e(engine),bus(b),gain(slider){
  addChildComponent(inserts);inserts.onOpenRack=[this](int){if(onFX)onFX();};inserts.onBypass=[this](int k){if(onInsertBypass)onInsertBypass(k);else if(onFX)onFX();inserts.refresh();};inserts.onEditor=[this](int k){if(onInsertEditor)onInsertEditor(k);else if(onFX)onFX();};inserts.onLayout=[this]{resized();repaint();};
  for(auto* c:std::array<juce::Component*,10>{&name,&panText,&pan,&mute,&solo,&fx,&gain,&peakReadout,&fx2,&fx3})addAndMakeVisible(c);
  name.setJustificationType(juce::Justification::centred);PulseTheme::style(name,11,true,pulse::look::c(0xffd9e0e7));PulseTheme::style(peakReadout,12,true,pulse::look::c(0xffc4f58a));peakReadout.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),12.f,juce::Font::bold));peakReadout.setTooltip("Master output peak");peakReadout.setJustificationType(juce::Justification::centred);name.addMouseListener(this,false);panText.setJustificationType(juce::Justification::centred);PulseTheme::style(panText,10,false,PulseTheme::muted);
  gain.setSliderStyle(juce::Slider::LinearVertical);pulse::strip::styleFader(gain);gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);gain.setSkewFactorFromMidPoint(-12);gain.getProperties().set("pulseCompactFader",true);
  pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1,1,.01);pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);pan.setDoubleClickReturnValue(true,0);pan.setEnabled(!isMaster());pan.onValueChange=[this]{if(!isMaster())e.busPan[bus]=(float)pan.getValue();};
  mute.setClickingTogglesState(true);solo.setClickingTogglesState(true);solo.setEnabled(!isMaster());solo.setTooltip(isMaster()?"Master solo is not applicable":"Solo this bus in main and auxiliary bus mixes");mute.setColour(juce::TextButton::buttonOnColourId,pulse::look::c(0xffa83240));mute.onClick=[this]{if(isMaster())e.masterMute=mute.getToggleState();else e.busMute[bus]=mute.getToggleState();};solo.onClick=[this]{if(!isMaster())e.busSolo[bus]=solo.getToggleState();};for(auto* button:{&fx,&fx2,&fx3})button->onClick=[this]{if(onFX)onFX();};
 }
 ~ConsoleOutputStrip()override{name.removeMouseListener(this);removeChildComponent(&gain);}
 void update(const juce::String& text){updateReadout();if(style==4&&secIo){const auto d=destinationText();if(route.getText()!=d)route.setText(d,juce::dontSendNotification);}if(style>0){const int h=inserts.preferredHeight();if(inserts.refresh()&&h!=inserts.preferredHeight())resized();}if(isMaster()){pulseRefreshInsertButton(fx,e.masterInserts,0);pulseRefreshInsertButton(fx2,e.masterInserts,1);pulseRefreshInsertButton(fx3,e.masterInserts,2);{const float db=juce::Decibels::gainToDecibels(std::max(e.masterLeft.load(),e.masterRight.load()),-100.f);const auto t=db<=-99.f?juce::String("-inf dBFS"):juce::String(db,1)+" dBFS";if(peakReadout.getText()!=t)peakReadout.setText(t,juce::dontSendNotification);}}else pulseRefreshInsertButton(fx,e.busInserts[(size_t)bus],0);if(name.getText()!=text)name.setText(text,juce::dontSendNotification);float p=isMaster()?0.f:e.busPan[bus].load();if(!pan.isMouseButtonDown())pan.setValue(p,juce::dontSendNotification);panText.setText(std::abs(p)<.01f?"C":juce::String(p<0?"L":"R")+juce::String((int)std::round(std::abs(p)*100)),juce::dontSendNotification);mute.setToggleState(isMaster()?e.masterMute.load():e.busMute[bus].load(),juce::dontSendNotification);solo.setToggleState(!isMaster()&&e.busSolo[bus].load(),juce::dontSendNotification);
  // Lean UI: only the meter area repaints, and only when a meter segment changes.
  const float ml=isMaster()?e.masterLeft.load():e.busLeft[bus].load(),mr=isMaster()?e.masterRight.load():e.busRight[bus].load();hold.update(ml,mr);
  if(isShowing()){const auto area=meterArea();pulse::DisplaySignature s;if(figmaGeom.ok)pulse::bridge::signMeters(s,figmaGeom,ml,mr,hold.clip);else PulseMeter::sign(s,area,ml,mr,hold,style==4?20:8);meterGate.repaintIfChanged(*this,s,area);}}
 // Phase 4A.1: Design C (style 3, the approved default) uses the PH12 unified bus geometry as strip A does, so bus
 // faders and meters line up with the channel strips in the same bank.
 bool unified()const{return style==1||style==3;}
 juce::Rectangle<int> meterArea()const{if(style==4)return approvedMeter;return unified()?pulse::strip::meterFor(gain.getBounds(),getWidth()):juce::Rectangle<int>{getWidth()-19,gain.getY()+8,15,std::max(1,gain.getHeight()-32)};}
 juce::Rectangle<int> faderBoundsForTest()const{return gain.getBounds();}
 juce::Rectangle<int> sourceLine;   // unified strip: "INT" chip and the bus destination
 juce::String destinationText()const{if(isMaster())return "Main output";const int t=e.busOutput[(size_t)bus].load();return t==pulse::routing::toMain?juce::String::fromUTF8("\xe2\x86\x92 Main"):t>=0&&t<B?juce::String::fromUTF8("\xe2\x86\x92 ")+busName(t):juce::String("Direct out only");}
 void mouseDown(const juce::MouseEvent& ev)override{if(!ev.mods.isPopupMenu()){if(ev.eventComponent==this&&hold.clip&&meterArea().expanded(2).contains(ev.getPosition())){hold.clip=false;repaint(meterArea());}return;}juce::PopupMenu m;m.addItem(1,"Plugin inserts");m.addItem(2,"Rename bus",!isMaster());m.addItem(3,"Reset fader");juce::Component::SafePointer<ConsoleOutputStrip> self(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&name),[self](int id){if(!self)return;if(id==1&&self->onFX)self->onFX();if(id==2&&self->onRename)self->onRename();if(id==3)self->gain.setValue(0,juce::sendNotificationSync);});}
 // Pulse Design Bridge (Source/UI/DesignBridge): bus strips in the mixer bank use the Figma channel strip 4:117 so they
 // line up with the channel strips; the controls are the same components.
 bool figma()const{return style==4&&pulse::bridge::on();}
 pulse::bridge::StripGeometry figmaGeom;
 void paint(juce::Graphics& g)override{auto b=getLocalBounds().toFloat().reduced(1);
  if(figmaGeom.ok&&figma()){pulse::bridge::paintStrip(g,figmaGeom,getLocalBounds(),busColour(),false,isMaster());if(pan.isVisible())pulse::bridge::paintPanLabels(g,figmaGeom);
   if(secMeters)pulse::bridge::paintMeters(g,figmaGeom,isMaster()?e.masterLeft.load():e.busLeft[bus].load(),isMaster()?e.masterRight.load():e.busRight[bus].load(),hold.clip);return;}
  if(style==4){auto s=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(s,6.f);g.setColour(PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(s,6.f,1.f);
   g.setColour(busColour());g.fillRoundedRectangle(colourBar.toFloat(),2.f);
   if(!panLabels.isEmpty()&&pan.isVisible()){g.setColour(PulseTheme::muted);g.setFont(pulse::strip::panLabelFont());g.drawText("L",panLabels.withWidth(16),juce::Justification::centredLeft,false);g.drawText("R",panLabels.withTrimmedLeft(panLabels.getWidth()-16),juce::Justification::centredRight,false);}
   if(secMeters)PulseMeter::drawStereoHold(g,meterArea(),isMaster()?e.masterLeft.load():e.busLeft[bus].load(),isMaster()?e.masterRight.load():e.busRight[bus].load(),hold,20);return;}
  if(!PulseTheme::lowGraphics){// 3D console: cached raised panel and recessed fader/meter bed
   pulse::chrome::panel(g,getLocalBounds().reduced(1),isMaster()?pulse::look::c(0xff34432f):pulse::look::c(0xff2d3238),isMaster()?pulse::look::c(0xff1f281d):pulse::look::c(0xff1d2025),pulse::look::c(0xff0f1113),5.f);
   if(gain.getHeight()>40)pulse::chrome::well(g,juce::Rectangle<int>(gain.getX()-2,gain.getY()+2,getWidth()-gain.getX()-1,gain.getHeight()-20),pulse::look::c(0xff14171b),4.f);
  }else{g.setColour(isMaster()?pulse::look::c(0xff28322a):pulse::look::c(0xff262a30));g.fillRoundedRectangle(b,5);g.setColour(pulse::look::c(0xff373e46));g.drawRoundedRectangle(b,5,1);}const juce::uint32 colours[]={0xfff59e0b,0xff14e8c6,0xffa855f7,0xff94a3b8,0xff3b82f6,0xff06b6d4,0xff0ea5e9,0xff10b981,0xffc084fc,0xff38bdf8};g.setColour(isMaster()?pulse::look::c(0xffc4f58a):juce::Colour(colours[bus%10]));if(style==3&&!isMaster()){const auto header=getLocalBounds().reduced(3).toFloat();g.fillRoundedRectangle(juce::Rectangle<float>(header.getX(),header.getY()+2.f,3.f,(float)name.getBottom()-header.getY()-2.f),1.5f);}else g.fillRoundedRectangle(style==1&&!isMaster()?getLocalBounds().reduced(3).toFloat().withHeight(3.f):name.getBounds().toFloat().withHeight(3),1);
  if(isMaster()&&peakReadout.isVisible()){auto rb=peakReadout.getBounds().reduced(3,3).toFloat();g.setColour(pulse::look::c(0xff0b0e11));g.fillRoundedRectangle(rb,3.f);g.setColour(pulse::look::c(0xff2b3138));g.drawRoundedRectangle(rb,3.f,1.f);}
  if(unified()&&!sourceLine.isEmpty()){auto line=sourceLine;pulse::strip::paintChip(g,line.removeFromLeft(19).toFloat().withSizeKeepingCentre(19.f,11.f),"BUS",pulse::strip::sourceKindColour(pulse::strip::SourceKind::Internal));
   g.setColour(pulse::look::c(0xff9aa6b2));g.setFont(PulseTheme::font(9.5f));g.drawFittedText(destinationText(),line.withTrimmedLeft(3),juce::Justification::centredLeft,1,.7f);}
  PulseMeter::drawStereoHold(g,meterArea(),isMaster()?e.masterLeft.load():e.busLeft[bus].load(),isMaster()?e.masterRight.load():e.busRight[bus].load(),hold);
 }
 int approvedPreferredHeight()const{if(figma())return pulse::bridge::stripHeight(secIo,secInserts?inserts.preferredHeight():0,false,0);return pulse::strip::approvedStripHeight(secIo,secInserts?inserts.preferredHeight():0,false);}
 void layoutApproved(){const bool masterView=isMaster();sourceLine={};
  for(auto* b:{&fx,&fx2,&fx3}){b->setVisible(false);b->setBounds(0,0,0,0);}peakReadout.setVisible(false);panText.setVisible(false);pan.setVisible(!masterView);solo.setVisible(!masterView);gain.setVisible(secFaders);inserts.setVisible(secInserts);
  figmaGeom=figma()?pulse::bridge::stripLayout(getLocalBounds(),secIo,secInserts?inserts.preferredHeight():0,false,secFaders,secMeters,0,masterView):pulse::bridge::StripGeometry{};
  for(auto* x:std::array<juce::Component*,4>{&gain,&pan,&mute,&solo})if(figmaGeom.ok)x->getProperties().set("pulseFigma",true);else x->getProperties().remove("pulseFigma");
  if(figmaGeom.ok)pulse::bridge::applyFaderLaw(gain);
  const auto a=figmaGeom.ok?figmaGeom.a:pulse::strip::approvedLayout(getLocalBounds(),secIo,secInserts?inserts.preferredHeight():0,false,secFaders,secMeters,0,!masterView);   // no master pan control exists: not drawn (README: do not fake)
  name.setBounds(a.name);colourBar=a.bar;route.setBounds(a.io);inserts.setBounds(a.inserts);pan.setBounds(a.pan);panLabels=a.panLabels;readout.setBounds(a.readout);gain.setBounds(a.fader);approvedMeter=a.meter;
  if(figmaGeom.ok){pulse::bridge::placeExact(mute,figmaGeom.muteF);pulse::bridge::placeExact(solo,masterView?juce::Rectangle<float>():figmaGeom.soloF);}
  else if(masterView)pulse::strip::placeApprovedButtons(a.buttons,{&mute});else pulse::strip::placeApprovedButtons(a.buttons,{&mute,&solo});
  name.setTooltip(name.getText()+(masterView?" | main output":" | stereo bus | "+destinationText())+"\nRight-click for options.");}
 void resized()override{if(style==4){layoutApproved();return;}auto r=getLocalBounds().reduced(4);const bool masterView=isMaster();sourceLine={};
  if(unified()&&!masterView){// PH12 unified strip: the same rows and fader travel as the channel strips
   for(auto* b:{&fx,&fx2,&fx3}){b->setVisible(false);b->setBounds(0,0,0,0);}pan.setVisible(true);panText.setVisible(true);solo.setVisible(true);peakReadout.setVisible(false);
   r.removeFromTop(style==1?pulse::strip::topPad:1);{auto nameRow=r.removeFromTop(pulse::strip::nameHeight);name.setBounds(style==3?nameRow.withTrimmedLeft(7).withTrimmedRight(2):nameRow.reduced(2,0));}   /* as MixerStrip: C has the colour edge, not the top bar */r.removeFromTop(1);sourceLine=r.removeFromTop(pulse::strip::sourceHeight);r.removeFromTop(2);
   inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));r.removeFromTop(2);pan.setBounds(r.removeFromTop(pulse::strip::panHeight));panText.setBounds(r.removeFromTop(pulse::strip::panTextHeight));
   auto buttons=r.removeFromBottom(pulse::strip::buttonHeight);mute.setBounds(buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));solo.setBounds(buttons.reduced(1));r.removeFromRight(pulse::strip::meterColumn);gain.setBounds(r);
   name.setTooltip(name.getText()+" | stereo bus, internal source | "+destinationText()+"\nRight-click for bus options.");return;}
  r.removeFromTop(1);name.setBounds(r.removeFromTop(22));r.removeFromTop(4);
  if(style>0){for(auto* b:{&fx,&fx2,&fx3}){b->setVisible(false);b->setBounds(0,0,0,0);}pan.setVisible(!masterView);panText.setVisible(!masterView);solo.setVisible(!masterView);peakReadout.setVisible(masterView);
   if(masterView)peakReadout.setBounds(r.removeFromTop(27));inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));r.removeFromTop(2);
   if(!masterView){pan.setBounds(r.removeFromTop(24));panText.setBounds(r.removeFromTop(13));}
   auto buttons=r.removeFromBottom(21);mute.setBounds(masterView?buttons.reduced(1):buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));if(!masterView)solo.setBounds(buttons.reduced(1));r.removeFromRight(18);gain.setBounds(r);return;}
  fx.setVisible(true);pan.setVisible(!masterView);panText.setVisible(!masterView);solo.setVisible(!masterView);peakReadout.setVisible(masterView);fx2.setVisible(masterView&&getHeight()>=235);fx3.setVisible(masterView&&getHeight()>=285);if(masterView){peakReadout.setBounds(r.removeFromTop(27));fx.setBounds(r.removeFromTop(20).reduced(1));if(fx2.isVisible())fx2.setBounds(r.removeFromTop(20).reduced(1));if(fx3.isVisible())fx3.setBounds(r.removeFromTop(20).reduced(1));}else{fx.setBounds(r.removeFromTop(20).reduced(1));pan.setBounds(r.removeFromTop(24));panText.setBounds(r.removeFromTop(13));}auto buttons=r.removeFromBottom(21);mute.setBounds(masterView?buttons.reduced(1):buttons.removeFromLeft(buttons.getWidth()/2).reduced(1));if(!masterView)solo.setBounds(buttons.reduced(1));r.removeFromRight(18);gain.setBounds(r);}
};
