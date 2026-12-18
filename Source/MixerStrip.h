#pragma once
#include "AudioEngine.h"
#include "AutoMixControl.h"
#include "ChannelColourUI.h"
#include "UI/VerticalStereoMeter.h"
#include "UI/InsertButton.h"
#include "UI/RepaintGate.h"
#include "UI/ChromeCache.h"
#include "UI/StripParts.h"
#include "UI/DesignBridge/FigmaParts.h"
#include "UI/StripInserts.h"
#include "UI/SourceMenu.h"
struct ColourNameLabel : juce::Label {
 std::function<void()> openColours,onSelect;
 void mouseDown(const juce::MouseEvent& ev) override {
  if(ev.mods.isPopupMenu()){if(openColours)openColours();return;}
  if(onSelect)onSelect();juce::Label::mouseDown(ev);
 }
};
class Strip : public Component {
public:
 bool detailed=false,selected=false; std::function<void(Strip&)> onContext,onSelect,onAiMenu;int shownAiState=-1;float shownAiGain=-1.f; Channel& c; ColourNameLabel name;Label panText; ComboBox group, input, rightInput, role; Slider gain,pan,hp,ratio; TextButton lock{"Lock"}, apply{"Apply"}; Label advice; float anchor=0.25f, envelope=0; int currentMode=1,currentProfile=1;bool speechPresent=false,manualOverride=false; TextButton mute{"M"},solo{"S"},arm{"R"},fx{"+ Insert"},fx2{"+ Insert"};Label route;PulseMeter::Hold hold;int index=0;
 // Main supplies the record-arm guard (engine idle, inserts editable) and the project bus names.
 // Phase 4: Main supplies the routing guard (routing lock, LIVE / recording, feedback loops). A refused change is reverted.
 std::function<String()> routeGuard;
 std::function<void(const String&)> onRouteRefused; // tests capture refusals here instead of a dialog
 bool routeAllowed(){if(!routeGuard)return true;const auto error=routeGuard();if(error.isEmpty())return true;if(onRouteRefused)onRouteRefused(error);else AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Routing",error);return false;}
 std::function<bool()> canArm;std::function<String(int)> busLabel,instrumentName;
 // Phase 3: simplified Mono / Stereo source list (Engine::inputSourceChoices) and the shortcut to routing settings.
 std::function<std::vector<pulse::layout::Choice>(int,int)> sourceChoices;std::function<void()> onRoutingSettings;
 ComboBox source;std::vector<pulse::layout::Choice> shownChoices;
 // Sets left and right together (one guard check). Refused or invalid: the route is unchanged and false is returned.
 bool assignSource(int l,int r){if(l<0)r=-1;const int ol=c.source.load(),orr=c.rightSource.load();if(ol==l&&orr==r)return true;
  if(r<0){c.rightSource=-1;c.source=l;}else{c.source=l;c.rightSource=r;}
  if(!routeAllowed()){c.source=ol;c.rightSource=orr;refreshSource();return false;}
  input.setSelectedId(l+2,dontSendNotification);rightInput.setSelectedId(r+2,dontSendNotification);refreshSource();updateRoute();repaint();return true;}
 void refreshSource(){if(!sourceChoices){source.setVisible(false);return;}shownChoices=sourceChoices(c.source.load(),c.rightSource.load());pulse::srcui::fillBox(source,shownChoices,c.source.load(),c.rightSource.load());
  const int k=pulse::srcui::findChoice(shownChoices,c.source.load(),c.rightSource.load());source.setTooltip(k>=0?shownChoices[(size_t)k].label+(shownChoices[(size_t)k].detail.isNotEmpty()?"\n"+shownChoices[(size_t)k].detail:String()):String("Input source"));}
 // PH12 channel-strip alternatives (style 0 = approved strip, unchanged; 1 Console, 2 Studio plate, 3 Rail).
 int style=0,headerBottom=0;pulse::strip::InsertList inserts;std::function<void(Strip&,int)> onInsertBypass,onInsertEditor,onInsertOpen;
 bool isInstrument()const{const int l=c.source.load();return l>=pulse::LiveInstrument::inputIndex&&l<pulse::LiveInstrument::inputIndex+pulse::LiveInstrument::virtualInputs;}
 String typeText()const{return isInstrument()?"INST":"AUDIO";}
 pulse::strip::SourceKind sourceKind()const{const int l=c.source.load();return isInstrument()?pulse::strip::SourceKind::Instrument:l>=0?pulse::strip::SourceKind::Physical:pulse::strip::SourceKind::None;}
 bool isStereo()const{return c.rightSource.load()>=0;}
 String fullTooltip()const{return name.getText()+" | "+String(isStereo()?"stereo":"mono")+" "+String(isInstrument()?"instrument":"audio")+" channel, "+pulse::strip::sourceKindText(sourceKind())+" | "+routeText()+"\nClick the name to select, double-click to rename, right-click for channel options.";}
 Colour typeColour()const{return isInstrument()?pulse::look::c(0xffb59cf0):pulse::look::c(0xff8fb3cf);}   // restrained: audio steel blue, instrument lavender
 void paintTypeChip(Graphics& g,juce::Rectangle<float> r){g.setColour(pulse::look::c(0xff15181c));g.fillRoundedRectangle(r,2.f);g.setColour(typeColour().withAlpha(.85f));g.drawRoundedRectangle(r.reduced(.5f),2.f,.8f);g.setFont(Font(FontOptions(8.f,Font::bold)));g.drawText(isInstrument()?"I":"A",r,Justification::centred,false);}
 void setStyle(int st){style=juce::jlimit(0,4,st);inserts.style=style==4?1:style;inserts.open=style==2;inserts.setVisible(style>0&&style!=4);fx.setVisible(style==0);if(style>0)fx2.setVisible(false);
  name.setJustificationType(style==4?Justification::centred:style>=2?Justification::centredLeft:Justification::centred);inserts.open=style==1||style==4;applyApprovedLook();inserts.refresh();updateRoute();resized();repaint();}
 // Approved UI strip (style 4, design/approved-ui/main-mixer.png). Sections only change what is shown (display state).
 bool secIo=false,secInserts=false,secSends=false,secFaders=true,secMeters=true;
 void setSections(bool io,bool ins,bool sends,bool faders,bool meters){if(io==secIo&&ins==secInserts&&sends==secSends&&faders==secFaders&&meters==secMeters)return;secIo=io;secInserts=ins;secSends=sends;secFaders=faders;secMeters=meters;if(style==4){applyApprovedLook();resized();repaint();}}
 juce::Rectangle<int> colourBar,panLabels;juce::Label readout;
 void updateReadout(){if(style!=4||readout.isBeingEdited())return;const double v=gain.getValue();const String t=pulse::strip::approvedDb(v,gain.getMinimum());if(readout.getText()!=t)readout.setText(t,dontSendNotification);}
 void applyApprovedLook(){const bool a=style==4;
  for(auto* b:{&mute,&solo,&arm}){if(a)b->getProperties().set("pulseApproved",true);else b->getProperties().remove("pulseApproved");}
  if(a){gain.getProperties().set("pulseApproved",true);pan.getProperties().set("pulseApproved",true);}else{gain.getProperties().remove("pulseApproved");pan.getProperties().remove("pulseApproved");}
  for(auto* x:std::array<Component*,5>{&gain,&pan,&mute,&solo,&arm}){if(figma())x->getProperties().set("pulseFigma",true);else x->getProperties().remove("pulseFigma");}   // Pulse Design Bridge chrome (ConsoleLook)
  if(a){auto* s=&gain;gain.textFromValueFunction=[s](double v){if(v<=s->getMinimum()+.005)return String("-inf dB");return (v>=.05?"+":"")+String(v,1)+" dB";};}else pulse::strip::styleFader(gain);
  gain.setTextBoxStyle(a?Slider::NoTextBox:Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);gain.updateText();
  if(a&&readout.getParentComponent()==nullptr){addChildComponent(readout);readout.setJustificationType(Justification::centred);readout.setEditable(false,true,false);readout.setTooltip("Fader level. Double-click to type a value.");
   readout.onTextChange=[this]{const auto t=readout.getText();gain.setValue(t.trim().startsWithIgnoreCase("-inf")?gain.getMinimum():t.retainCharacters("+-0123456789.").getDoubleValue(),sendNotificationSync);updateReadout();};}
  readout.setVisible(a&&secFaders);readout.setFont(figma()?pulse::bridge::font(pulse::figma::text::readout):pulse::strip::readoutFont());readout.setColour(Label::textColourId,figma()?pulse::bridge::resolve(pulse::figma::text::readout.c):PulseTheme::text.withAlpha(.82f));updateReadout();
  pulse::bridge::markText(readout,figma());pulse::bridge::markText(name,figma());
  name.setFont(figma()?pulse::bridge::font(pulse::figma::text::stripName):a?pulse::strip::nameFont():Font(10.f,Font::bold));name.setColour(Label::textColourId,a?PulseTheme::text:pulse::look::c(0xffd9e0e7));
  panText.setVisible(!a);inserts.setVisible(style>0&&(!a||secInserts));route.setVisible(!a||secIo);group.setVisible(detailed||(a&&secSends));gain.setVisible(!a||secFaders);}const pulse::InsertRack* displayRack=nullptr;std::function<void(Strip&)> onFX;
 Strip(Channel& s,int i):c(s){addChildComponent(aiBadge);addChildComponent(inserts);inserts.rack=nullptr;
  name.setMinimumHorizontalScale(.75f);inserts.onOpenRack=[this](int k){if(onInsertOpen)onInsertOpen(*this,k);else if(onFX)onFX(*this);};inserts.onBypass=[this](int k){if(onInsertBypass)onInsertBypass(*this,k);inserts.refresh();};inserts.onEditor=[this](int k){if(onInsertEditor)onInsertEditor(*this,k);};inserts.onLayout=[this]{resized();repaint();};name.openColours=[this]{if(onContext)onContext(*this);else openChannelColourMenu(name,c);};name.onSelect=[this]{if(onSelect)onSelect(*this);};name.setText("IN "+String(i+1),dontSendNotification); name.setEditable(false,true,false); for(int b=0;b<B;++b)group.addItem(busName(b),b+1);group.setSelectedId(4);group.onChange=[this]{const int old=c.bus.load();c.bus=group.getSelectedId()-1;if(!routeAllowed()){c.bus=old;group.setSelectedId(old+1,dontSendNotification);}};addAndMakeVisible(group);input.addItem("None",1);input.setSelectedId(1,dontSendNotification);input.onChange=[this]{const int old=c.source.load();c.source=input.getSelectedId()-2;if(!routeAllowed()){c.source=old;input.setSelectedId(old+2,dontSendNotification);}};addAndMakeVisible(input);rightInput.addItem("Mono",1);rightInput.setSelectedId(1);rightInput.onChange=[this]{const int old=c.rightSource.load();c.rightSource=rightInput.getSelectedId()-2;if(!routeAllowed()){c.rightSource=old;rightInput.setSelectedId(old+2,dontSendNotification);}};addAndMakeVisible(rightInput);addChildComponent(source);source.setTitle("Input source");source.onChange=[this]{const int k=source.getSelectedId()-1;if(k>=0&&k<(int)shownChoices.size())assignSource(shownChoices[(size_t)k].left,shownChoices[(size_t)k].right);};for(auto label:{"General","Lead vocal","Speech","Backing vocal","Drums","Bass","Keys / guitar"})role.addItem(label,role.getNumItems()+1);role.setSelectedId(1);role.onChange=[this]{c.mixRole=role.getSelectedId();repaint();};addAndMakeVisible(role); name.setFont(Font(10.f,Font::bold));name.setColour(Label::textColourId,pulse::look::c(0xffd9e0e7));name.setTooltip("Right-click for track actions and routing; double-click to rename");name.setJustificationType(Justification::centred);name.setMinimumHorizontalScale(.6f);panText.setFont(Font(10.f));panText.setJustificationType(Justification::centred);panText.setColour(Label::textColourId,pulse::look::c(0xff94a3b8));addAndMakeVisible(panText); addAndMakeVisible(name);for(auto* button:{&fx,&fx2}){addAndMakeVisible(button);button->setTooltip("Open this channel insert rack");button->onClick=[this]{if(onFX)onFX(*this);};} for(auto* b:{&mute,&solo}){addAndMakeVisible(b);b->setClickingTogglesState(true);} mute.setColour(TextButton::buttonOnColourId,pulse::look::c(0xffa83240)); solo.setColour(TextButton::buttonOnColourId,pulse::look::c(0xff967322)); mute.setToggleState(c.mute.load(),dontSendNotification); mute.onClick=[this]{c.mute=mute.getToggleState();}; solo.onClick=[this]{c.solo=solo.getToggleState();}; gain.setSliderStyle(Slider::LinearVertical); gain.setRange(-60,3.52,0.01);gain.setSkewFactorFromMidPoint(-12);gain.setValue(Decibels::gainToDecibels(c.gain.load()));gain.setNumDecimalPlacesToDisplay(1);gain.setTextValueSuffix(" dB");gain.setTextBoxStyle(Slider::TextBoxBelow,false,54,18);gain.setDoubleClickReturnValue(true,0.0);gain.getProperties().set("pulseCompactFader",true);gain.onValueChange=[this]{c.gain=Decibels::decibelsToGain((float)gain.getValue(),-60.f);anchor=c.gain.load();if(currentMode==3||currentMode==4){manualOverride=true;lock.setToggleState(true,dontSendNotification);}}; lock.setClickingTogglesState(true);lock.onClick=[this]{if(!lock.getToggleState())manualOverride=false;}; lock.setColour(TextButton::buttonOnColourId,pulse::look::c(0xff967322)); addAndMakeVisible(lock); addAndMakeVisible(apply); addAndMakeVisible(advice); advice.setFont(Font(11.f)); advice.setJustificationType(Justification::centred); apply.onClick=[this]{if(apply.isEnabled() && anchor>=0.001f) setAuto(suggest());}; pan.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1,1,0.01);pan.setValue(0);pan.setTextBoxStyle(Slider::NoTextBox,false,0,0);pan.onValueChange=[this]{c.pan=(float)pan.getValue();};addAndMakeVisible(gain);addAndMakeVisible(pan);
  index=i;pulse::strip::styleFader(gain);gain.setTextBoxStyle(Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);
  arm.setClickingTogglesState(true);arm.setColour(TextButton::buttonOnColourId,pulse::look::c(0xffc2323f));arm.setTooltip("Arm this channel for recording");
  arm.onClick=[this]{if(canArm&&!canArm()){arm.setToggleState(c.recordArm.load(),dontSendNotification);return;}c.recordArm=arm.getToggleState();repaint();};addAndMakeVisible(arm);
  mute.setTooltip("Mute");solo.setTooltip("Solo");
  route.setFont(PulseTheme::font(9.5f));route.setColour(Label::textColourId,pulse::look::c(0xff9aa6b2));route.setJustificationType(Justification::centred);route.setMinimumHorizontalScale(.7f);
  route.setTooltip("Input and destination bus. Click to change.");route.setMouseCursor(MouseCursor::PointingHandCursor);route.addMouseListener(this,false);addAndMakeVisible(route);updateRoute(); for(auto* k:{&hp,&ratio}){k->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k->setTextBoxStyle(Slider::TextBoxBelow,false,65,16);addAndMakeVisible(k);} hp.setRange(0,250,1);hp.setTextValueSuffix(" Hz");hp.onValueChange=[this]{c.hp=(float)hp.getValue();};ratio.setRange(1,8,0.1);ratio.setValue(1);ratio.setTextValueSuffix(":1");ratio.onValueChange=[this]{c.ratio=(float)ratio.getValue();};}
 float suggest() const {return pulse::AutoMixControl::propose(anchor,envelope,role.getSelectedId(),currentProfile,speechPresent);}
 String routeText()const{
  const int l=c.source.load(),r=c.rightSource.load(),b=c.bus.load();
  const bool compact=getWidth()>0&&getWidth()<70;// narrow strips: short form, e.g. "In 3 → Drums"
  auto nameOf=[this,compact](int n){if(n<0)return String(compact?"":"No input");String label="In "+String(n+1);   /* Phase 3: "In 3 Lead vocal", never "3 | ..." */
   if(!compact&&n<displayedInputs.size()){const auto d=displayedInputs[n].fromFirstOccurrenceOf("|",false,false).trim();if(d.isNotEmpty()&&!d.startsWith("Mic "+String(n+1))&&!d.startsWith("Input "+String(n+1)))label<<" "<<d;}return label;};
  // PH12-05: an instrument rack slot is named, not shown as its internal input number (was "In 259").
  constexpr int live=pulse::LiveInstrument::inputIndex,liveEnd=live+pulse::LiveInstrument::virtualInputs;
  if(l>=live&&l<liveEnd){const int k=(l-live)/2;const String n=instrumentName?instrumentName(k):String();
   const String base=n.isNotEmpty()?n:k==0?String("Live instrument"):"Instrument "+String(k+1);
   const bool pair=r==l+1&&(l-live)%2==0;
   return ((compact?String("Inst ")+String(k+1):base)+(pair?String():String((l-live)%2?" R":" L"))+String::fromUTF8(" \xe2\x86\x92 ")+(busLabel?busLabel(b):busName(b))).trim();}
  String in=nameOf(l);if(r>=0&&l>=0)in=(r==l+1&&l%2==0)?"In "+String(l+1)+"/"+String(r+1):in+" + "+nameOf(r);   /* Phase 3: a stereo pair reads "In 1/2" */
  return (in+String::fromUTF8(" \xe2\x86\x92 ")+(busLabel?busLabel(b):busName(b))).trim();
 }
 void updateRoute(){const auto t=routeText();if(route.getText()!=t)route.setText(t,dontSendNotification);}
 // Same choices as the Detail view's Input / Right input / Bus boxes.
 // Phase 3: Mono / Stereo / Instruments first; the separate left / right selectors are under Advanced.
 String busDisplayName(int b)const{return busLabel?busLabel(b):busName(b);}
 void chooseBus(int b){group.setSelectedId(b+1,sendNotificationSync);refreshSource();updateRoute();}
 void showRouteMenu(Component* target=nullptr){
  PopupMenu in,right,bus,advanced;
  for(int k=0;k<input.getNumItems();++k)in.addItem(1000+input.getItemId(k),input.getItemText(k),true,input.getSelectedId()==input.getItemId(k));
  for(int k=0;k<rightInput.getNumItems();++k)right.addItem(6000+rightInput.getItemId(k),rightInput.getItemText(k),true,rightInput.getSelectedId()==rightInput.getItemId(k));
  for(int b=0;b<B;++b)bus.addItem(11000+b+1,busLabel?busLabel(b):busName(b),true,c.bus.load()==b);
  PopupMenu m;m.addSectionHeader(name.getText());
  if(sourceChoices){shownChoices=sourceChoices(c.source.load(),c.rightSource.load());pulse::srcui::addChoices(m,shownChoices,20000,c.source.load(),c.rightSource.load(),true);
   advanced.addSubMenu("Left / mono input",in);advanced.addSubMenu("Right input",right);m.addSubMenu("Advanced (custom pair)",advanced);}
  else{m.addSubMenu("Input",in);m.addSubMenu("Right input",right);}
  m.addSeparator();m.addSubMenu("Bus",bus);
  if(onRoutingSettings){m.addSeparator();m.addItem(12000,String::fromUTF8("Routing settings\xe2\x80\xa6"));}
  Component::SafePointer<Strip> self(this);
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(target!=nullptr?target:&route),[self](int id){if(!self||id<=0)return;
   if(id>=20000){const int k=id-20000;if(k<(int)self->shownChoices.size())self->assignSource(self->shownChoices[(size_t)k].left,self->shownChoices[(size_t)k].right);}
   else if(id==12000){if(self->onRoutingSettings)self->onRoutingSettings();return;}
   else if(id>=11000)self->group.setSelectedId(id-11000,sendNotificationSync);else if(id>=6000)self->rightInput.setSelectedId(id-6000,sendNotificationSync);else self->input.setSelectedId(id-1000,sendNotificationSync);
   self->refreshSource();self->updateRoute();});
 }
 void setAuto(float v){c.gain=v; gain.setValue(Decibels::gainToDecibels(v,-60.f),dontSendNotification);}
 void updateAuto(int mode,bool active,int profile,bool speechActive){
  currentMode=mode;currentProfile=profile;speechPresent=speechActive;
  float p=c.pan.load();panText.setText(std::abs(p)<0.01f?String("C"):(p<0?String("L "):String("R "))+String((int)std::round(std::abs(p)*100)),dontSendNotification);
  envelope=.85f*envelope+.15f*c.peak.load();
  if(c.aiState.load()!=shownAiState||std::abs(c.aiGain.load()-shownAiGain)>1e-4f){const bool layout=(shownAiState==0)!=(c.aiState.load()==0)||shownAiState<0;shownAiState=c.aiState.load();shownAiGain=c.aiGain.load();if(layout)layoutAiBadge();aiBadge.repaint();repaint(0,name.getBottom(),getWidth(),4);}
  bool eligible=active&&!c.mute.load()&&!lock.getToggleState()&&anchor>=.001f&&envelope>.0032f&&c.peak.load()>.0032f;
  apply.setEnabled((mode==2||mode==4)&&eligible);
  if(!eligible||mode==1){advice.setText(manualOverride?"Manual hold":lock.getToggleState()?"Locked":c.mute.load()?"Muted":!active?"Paused":mode==1?"Manual":anchor<.001f?"Fader off":"No signal",dontSendNotification);return;}
  float target=suggest(),current=std::max(.001f,c.gain.load());
  float delta=20.f*std::log10(target/current);
  advice.setText((mode==3?String("Auto "):String())+String(delta,1)+" dB",dontSendNotification);
  if((mode==3||mode==4)&&!gain.isMouseButtonDown()){
   auto next=pulse::AutoMixControl::ride(current,target,mode==4);
   if(std::abs(next-current)>.000001f)setAuto(next);
  }
 }
 StringArray displayedInputs;
 bool inputsInitialised=false;
 void refreshInputs(const StringArray& names,bool force=false){
  if(!force&&inputsInitialised&&names==displayedInputs)return;
  inputsInitialised=true;displayedInputs=names;int count=std::min(names.size(),pulse::src::hardwareLimit),   /* P3A-01: item ids never reach the instrument range */l=c.source.load(),r=c.rightSource.load();
  input.clear(dontSendNotification);rightInput.clear(dontSendNotification);
  input.addItem("None",1);rightInput.addItem("Mono",1);
  for(int j=0;j<count;++j){input.addItem(names[j],j+2);rightInput.addItem("R: "+names[j],j+2);}
  constexpr int live=pulse::LiveInstrument::inputIndex,liveEnd=live+pulse::LiveInstrument::virtualInputs;
  for(int k=0;k<pulse::instrumentSlots;++k){const int at=pulse::LiveInstrument::inputFor(k);const String n=k==0?String("Live instrument"):"Instrument "+String(k+1);   /* instrument rack slots */
   input.addItem(n+" L",at+2);input.addItem(n+" R",at+3);rightInput.addItem("R: "+n+" R",at+3);}
  if(l>=count&&(l<live||l>=liveEnd))input.addItem("Input slot "+String(l+1)+" (inactive)",l+2);
  if(r>=count&&(r<live||r>=liveEnd))rightInput.addItem("Input slot "+String(r+1)+" (inactive)",r+2);
  input.setSelectedId(l+2,dontSendNotification);rightInput.setSelectedId(r+2,dontSendNotification);
  refreshSource();
 }
 // Lean UI: called by the periodic refresh instead of repaint(). Selection, arm and colour
 // changes repaint the strip; otherwise only the meter repaints, and only when a segment changes.
 juce::Rectangle<int> approvedMeter;
 juce::Rectangle<int> meterArea()const{return style==4?approvedMeter:pulse::strip::meterFor(gain.getBounds(),getWidth());}
 void refreshDisplay(){
  updateReadout();
  if(arm.getToggleState()!=c.recordArm.load())arm.setToggleState(c.recordArm.load(),dontSendNotification);
  updateRoute();
  pulse::DisplaySignature chrome;chrome.flag(selected).flag(c.recordArm.load()).integer((long long)getChannelColour(c).getARGB()).text(name.getText());
  const float l=c.postL.load(),r=c.postR.load();hold.update(l,r);
  if(chromeGate.repaintIfChanged(*this,chrome)){meterGate.invalidate();return;}
  const auto area=meterArea();pulse::DisplaySignature meter;if(figmaGeom.ok&&figma())pulse::bridge::signMeters(meter,figmaGeom,l,r,hold.clip);else PulseMeter::sign(meter,area,l,r,hold,style==4?20:8);
  meterGate.repaintIfChanged(*this,meter,area);
 }
 pulse::RepaintGate chromeGate,meterGate;
 void refreshInserts(){if(displayRack){pulseRefreshInsertButton(fx,*displayRack,0);pulseRefreshInsertButton(fx2,*displayRack,1);}
  if(inserts.rack!=displayRack)inserts.rack=displayRack;if(style>0){const int h=inserts.preferredHeight();if(inserts.refresh()&&h!=inserts.preferredHeight()){resized();repaint();}}}
 void setDetailed(bool v){detailed=v;for(auto* x:std::array<Component*,6>{&input,&rightInput,&role,&group,&hp,&ratio})x->setVisible(v);if(sourceChoices){source.setVisible(v);input.setVisible(false);rightInput.setVisible(false);}lock.setVisible(v);apply.setVisible(v);advice.setVisible(v);resized();repaint();}
 // AI Mix indicator: a small pill at the top of the fader well, shown only when the AI is involved
 // with this channel (adjusting, holding an offset, or a channel the operator took over). Click it
 // for AI on/off, lock and manual override.
 static juce::String aiStateText(int s){switch(s){case 1:return "AI";case 2:return "AI hold";case 3:return "Locked";case 4:return "Manual";case 5:return "Auto";case 6:return "AI off";default:return {};}}
 struct AiBadge final:Component,public TooltipClient{Strip& s;explicit AiBadge(Strip& o):s(o){setRepaintsOnMouseActivity(false);setMouseCursor(MouseCursor::PointingHandCursor);}
  void paint(Graphics& g)override{
   const int st=s.c.aiState.load();const float ai=Decibels::gainToDecibels(s.c.aiGain.load(),-60.f),fader=(float)s.gain.getValue();
   const Colour tone=st==1?pulse::look::c(0xffc4f58a):st==2?pulse::look::c(0xff7fd3e6):st==6?pulse::look::c(0xff8a96a2):pulse::look::c(0xffefb379);
   auto r=getLocalBounds().toFloat();g.setColour(pulse::look::c(0xe0101317));g.fillRoundedRectangle(r,4.f);g.setColour(tone);g.drawRoundedRectangle(r.reduced(.5f),4.f,st==1?1.4f:1.f);
   g.setFont(Font(Font::getDefaultMonospacedFontName(),9.5f,Font::bold));
   g.drawText(st==1||st==2?"AI "+String(ai>=0?"+":"")+String(ai,1):aiStateText(st),r.withHeight(13.f).toNearestInt(),Justification::centred,false);
   g.setColour(pulse::look::c(0xffc9d1d9));g.setFont(Font(Font::getDefaultMonospacedFontName(),9.f,Font::plain));
   g.drawText(fader<=-59.f?String("off"):"="+String(fader+ai,1),r.withTrimmedTop(12.f).toNearestInt(),Justification::centred,false);}
  void mouseDown(const MouseEvent&)override{if(s.onAiMenu)s.onAiMenu(s);}
  String getTooltip()override{return "AI Mix: offset and resulting level (fader + AI). Click for AI on/off, lock and manual override.";}
 } aiBadge{*this};
 void layoutAiBadge(){const bool on=c.aiState.load()!=0&&gain.getHeight()>80;aiBadge.setVisible(on);if(on){aiBadge.setBounds(gain.getX(),gain.getY()+2,std::min(gain.getWidth(),58),26);aiBadge.toFront(false);}}
 void paintOverChildren(Graphics& g) override {
  if(c.aiState.load()==1){g.setColour(pulse::look::c(0xccc4f58a));g.fillRect(3,name.getBottom()+1,getWidth()-6,2);}   // obvious at a glance: this channel is being adjusted
 }
 void mouseDown(const MouseEvent& ev) override {
  if(ev.eventComponent==&route){if(!ev.mods.isPopupMenu())showRouteMenu();else if(onContext)onContext(*this);return;}
  if(ev.eventComponent==this&&meterArea().expanded(2).contains(ev.getPosition())&&hold.clip){hold.clip=false;repaint(meterArea());return;}// click the meter to clear the clip light
  if(ev.mods.isPopupMenu()){if(onContext)onContext(*this);}else if(onSelect)onSelect(*this);}
 ~Strip()override{route.removeMouseListener(this);}
 void paint(Graphics& g) override {
  if(style==4&&figma()&&figmaGeom.ok){paintFigma(g);return;}   // Pulse Design Bridge: Figma strip chrome, no legacy panel under it
  auto bounds=getLocalBounds().toFloat().reduced(1);
  auto top=selected?pulse::look::c(0xff353e39):pulse::look::c(0xff2b3036);
  auto bottom=selected?pulse::look::c(0xff222b28):pulse::look::c(0xff1e2227);
  if(!PulseTheme::lowGraphics){
   // 3D console: cached raised panel, plus a recessed bed behind the fader and meters.
   pulse::chrome::panel(g,getLocalBounds().reduced(1),top,bottom,selected?pulse::look::c(0xffc4f58a):pulse::look::c(0xff0f1113),5.f);
   if(gain.getHeight()>40)pulse::chrome::well(g,juce::Rectangle<int>(gain.getX()-2,gain.getY()+4,getWidth()-gain.getX()-1,gain.getHeight()-26),pulse::look::c(0xff14171b),4.f);
  }else{
   g.setColour(selected?pulse::look::c(0xff29332b):pulse::look::c(0xff262a30));g.fillRoundedRectangle(bounds,5);
   g.setColour(selected?pulse::look::c(0xffc4f58a):pulse::look::c(0xff373e46));g.drawRoundedRectangle(bounds,5,selected?1.5f:1.f);
  }
  if(style==4){paintApproved(g);return;}
  if(style>0){paintStyledHeader(g);if(c.recordArm.load()){g.setColour(pulse::look::c(0xfff35d67));g.fillEllipse((float)getWidth()-12.f,(float)name.getBounds().getCentreY()-3.f,6.f,6.f);}PulseMeter::drawStereoHold(g,meterArea(),c.postL.load(),c.postR.load(),hold);return;}
  auto header=getLocalBounds().reduced(3).withHeight(name.getBottom()-1).toFloat();
  if(selected){g.setColour(pulse::look::c(0x30c4f58a));g.fillRoundedRectangle(header,4.f);g.setColour(pulse::look::c(0xffc4f58a));g.drawRoundedRectangle(bounds.reduced(.5f),5.f,1.6f);}
  g.setColour(getChannelColour(c));g.fillRoundedRectangle(header.withHeight(3.f),1.f);
  // Channel number stays visible after renaming.
  g.setColour(selected?pulse::look::c(0xffc4f58a):pulse::look::c(0xff8a96a2));g.setFont(Font(Font::getDefaultMonospacedFontName(),9.f,Font::bold));
  if(name.getText()!="IN "+String(index+1)&&!name.getText().startsWith(String(index+1)+" "))g.drawText(String(index+1),Rectangle<int>(5,name.getY(),16,name.getHeight()),Justification::centredLeft,false);
  if(c.recordArm.load()){g.setColour(pulse::look::c(0xfff35d67));g.fillEllipse((float)getWidth()-12.f,(float)name.getBounds().getCentreY()-3.f,6.f,6.f);}
  PulseMeter::drawStereoHold(g,meterArea(),c.postL.load(),c.postR.load(),hold);
 }
 // Pulse Design Bridge (Source/UI/DesignBridge): the approved Figma strip 4:117. Controls are the same components.
 static bool figmaEnabled(){return pulse::bridge::on();}
 bool figma()const{return style==4&&figmaEnabled();}
 pulse::bridge::StripGeometry figmaGeom;
 void paintFigma(Graphics& g){
  pulse::bridge::paintStrip(g,figmaGeom,getLocalBounds(),getChannelColour(c),selected,false);
  pulse::bridge::paintPanLabels(g,figmaGeom);
  if(secMeters)pulse::bridge::paintMeters(g,figmaGeom,c.postL.load(),c.postR.load(),hold.clip);
 }
 void paintApproved(Graphics& g){
  auto b=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(b,6.f);
  g.setColour(selected?PulseTheme::text.withAlpha(.85f):PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(b,6.f,selected?1.6f:1.f);
  g.setColour(getChannelColour(c));g.fillRoundedRectangle(colourBar.toFloat(),2.f);
  if(!panLabels.isEmpty()){g.setColour(PulseTheme::muted);g.setFont(pulse::strip::panLabelFont());g.drawText("L",panLabels.withWidth(16),Justification::centredLeft,false);g.drawText("R",panLabels.withTrimmedLeft(panLabels.getWidth()-16),Justification::centredRight,false);}
  if(secMeters)PulseMeter::drawStereoHold(g,meterArea(),c.postL.load(),c.postR.load(),hold,20);
 }
 void paintStyledHeader(Graphics& g){
  const auto colour=getChannelColour(c);auto header=getLocalBounds().reduced(3).withHeight(std::max(4,headerBottom-3)).toFloat();
  if(selected){g.setColour(pulse::look::c(0x26c4f58a));g.fillRoundedRectangle(header,4.f);g.setColour(pulse::look::c(0xffc4f58a));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f),5.f,1.6f);}
  if(style==1&&route.getWidth()>0){const auto k=sourceKind();pulse::strip::paintChip(g,juce::Rectangle<float>((float)route.getX()-21.f,(float)route.getBounds().getCentreY()-5.5f,19.f,11.f),pulse::strip::sourceKindTag(k),pulse::strip::sourceKindColour(k));
   pulse::strip::paintChip(g,juce::Rectangle<float>((float)name.getRight()+1.f,(float)name.getBounds().getCentreY()-5.5f,15.f,11.f),pulse::strip::channelModeTag(isStereo()),isStereo()?pulse::look::c(0xffc4f58a):pulse::look::c(0xff8a96a2));}
  else if(style!=2&&route.getWidth()>0)paintTypeChip(g,juce::Rectangle<float>((float)route.getX()-13.f,(float)route.getBounds().getCentreY()-5.5f,11.f,11.f));
  if(style==1){g.setColour(colour);g.fillRoundedRectangle(header.withHeight(3.f),1.f);}
  else if(style==2){auto plate=name.getBounds().toFloat().expanded(0,1).withTrimmedLeft(-14.f);g.setColour(colour.withAlpha(.28f));g.fillRoundedRectangle(plate,3.f);g.setColour(colour.withAlpha(.7f));g.drawRoundedRectangle(plate,3.f,.8f);
   paintTypeChip(g,juce::Rectangle<float>(plate.getX()+3.f,plate.getCentreY()-5.5f,11.f,11.f));}
  else{g.setColour(colour);g.fillRoundedRectangle(juce::Rectangle<float>(header.getX(),header.getY()+2.f,3.f,(float)name.getBottom()-header.getY()-2.f),1.5f);}
 }
 // Approved strip geometry (117 px at the 1672 x 941 design): name, colour bar, [sections], pan, fader + meter, readout, M S R.
 // Approved compact height for the current sections (the bank is this tall and bottom-aligned).
 int approvedPreferredHeight()const{const int srcRows=sourceChoices?22:44,detailH=detailed?srcRows+22+44+19+15:0;if(figma())return pulse::bridge::stripHeight(secIo,secInserts?inserts.preferredHeight():0,secSends||detailed,detailH);return pulse::strip::approvedStripHeight(secIo,secInserts?inserts.preferredHeight():0,secSends||detailed,detailH);}
 void layoutApproved(){
  updateRoute();name.setTooltip(fullTooltip());route.setTooltip(routeText()+". Click to change input, mono / stereo and bus.");
  const int srcRows=sourceChoices?22:44,detailH=detailed?srcRows+22+44+19+15:0;
  figmaGeom=figma()?pulse::bridge::stripLayout(getLocalBounds(),secIo,secInserts?inserts.preferredHeight():0,secSends||detailed,secFaders,secMeters,detailH,false):pulse::bridge::StripGeometry{};
  for(auto* x:std::array<Component*,5>{&gain,&pan,&mute,&solo,&arm})if(figmaGeom.ok)x->getProperties().set("pulseFigma",true);else x->getProperties().remove("pulseFigma");
  if(figmaGeom.ok)pulse::bridge::applyFaderLaw(gain);
  const auto a=figmaGeom.ok?figmaGeom.a:pulse::strip::approvedLayout(getLocalBounds(),secIo,secInserts?inserts.preferredHeight():0,secSends||detailed,secFaders,secMeters,detailH);
  name.setBounds(a.name);colourBar=a.bar;headerBottom=a.bar.getBottom()+8;route.setBounds(a.io);inserts.setBounds(a.inserts);group.setBounds(a.sends);
  if(!a.sends.isEmpty())group.setTooltip("Destination bus (Main channels send to buses and FX returns)");
  if(detailed){auto d=a.detail;if(sourceChoices){source.setBounds(d.removeFromTop(22));input.setBounds(0,0,0,0);rightInput.setBounds(0,0,0,0);}else{input.setBounds(d.removeFromTop(22));rightInput.setBounds(d.removeFromTop(22));}
   role.setBounds(d.removeFromTop(22));auto knobs=d.removeFromTop(44);hp.setBounds(knobs.removeFromLeft(knobs.getWidth()/2));ratio.setBounds(knobs);auto tools=d.removeFromTop(19);lock.setBounds(tools.removeFromLeft(tools.getWidth()/2).reduced(1));apply.setBounds(tools.reduced(1));advice.setBounds(d.removeFromTop(15));}
  fx.setBounds(0,0,0,0);fx2.setBounds(0,0,0,0);pan.setBounds(a.pan);panLabels=a.panLabels;panText.setBounds({});
  if(figmaGeom.ok){pulse::bridge::placeExact(mute,figmaGeom.muteF);pulse::bridge::placeExact(solo,figmaGeom.soloF);pulse::bridge::placeExact(arm,figmaGeom.armF);}else{for(auto* x:{&mute,&solo,&arm})x->getProperties().remove("pulseFigmaRect");pulse::strip::placeApprovedButtons(a.buttons,{&mute,&solo,&arm});}readout.setBounds(a.readout);gain.setBounds(a.fader);approvedMeter=a.meter;
  layoutAiBadge();}
 void resized() override {
  if(style==4){layoutApproved();return;}
  if(style>0){updateRoute();name.setTooltip(fullTooltip());route.setTooltip(routeText()+" ("+pulse::strip::sourceKindText(sourceKind())+"). Click to change input, mono / stereo and bus.");
   const bool narrow=getWidth()<70;auto r=getLocalBounds().reduced(4);r.removeFromTop(style==1?4:1);
   auto nameRow=r.removeFromTop(style==2?20:pulse::strip::nameHeight);name.setBounds(style==2?nameRow.withTrimmedLeft(14).withTrimmedRight(2):style==3?nameRow.withTrimmedLeft(7).withTrimmedRight(narrow?2:8):nameRow.withTrimmedLeft(2).withTrimmedRight(17));
   r.removeFromTop(1);route.setBounds(style==2?r.removeFromTop(13):r.removeFromTop(pulse::strip::sourceHeight).withTrimmedLeft(style==1?21:15));r.removeFromTop(2);inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));headerBottom=inserts.getY();r.removeFromTop(2);
   if(detailed){if(sourceChoices){source.setBounds(r.removeFromTop(22));input.setBounds(0,0,0,0);rightInput.setBounds(0,0,0,0);}else{input.setBounds(r.removeFromTop(22));rightInput.setBounds(r.removeFromTop(22));}role.setBounds(r.removeFromTop(22));group.setBounds(r.removeFromTop(22));}
   fx.setBounds(0,0,0,0);fx2.setBounds(0,0,0,0);
   pan.setBounds(r.removeFromTop(detailed?30:32));panText.setBounds(r.removeFromTop(13));
   if(detailed){auto knobs=r.removeFromTop(48);hp.setBounds(knobs.removeFromLeft(knobs.getWidth()/2));ratio.setBounds(knobs);}
   auto buttons=r.removeFromBottom(21);const int third=buttons.getWidth()/3;mute.setBounds(buttons.removeFromLeft(third).reduced(1));solo.setBounds(buttons.removeFromLeft(third).reduced(1));arm.setBounds(buttons.reduced(1));
   if(detailed){auto tools=r.removeFromBottom(19);lock.setBounds(tools.removeFromLeft(tools.getWidth()/2).reduced(1));apply.setBounds(tools.reduced(1));advice.setBounds(r.removeFromBottom(15));}
   r.removeFromRight(18);gain.setBounds(r);layoutAiBadge();return;}
  updateRoute();
  auto r=getLocalBounds().reduced(4);r.removeFromTop(1);name.setBounds(r.removeFromTop(22).withTrimmedLeft(getWidth()<70?9:12).withTrimmedRight(getWidth()<70?4:8));route.setBounds(r.removeFromTop(14));r.removeFromTop(3);
  if(detailed){if(sourceChoices){source.setBounds(r.removeFromTop(22));input.setBounds(0,0,0,0);rightInput.setBounds(0,0,0,0);}else{input.setBounds(r.removeFromTop(22));rightInput.setBounds(r.removeFromTop(22));}role.setBounds(r.removeFromTop(22));group.setBounds(r.removeFromTop(22));}
  fx.setBounds(r.removeFromTop(20).reduced(2,1));fx2.setVisible(!detailed&&getHeight()>=250);if(fx2.isVisible())fx2.setBounds(r.removeFromTop(20).reduced(2,1));else fx2.setBounds(0,0,0,0);
  pan.setBounds(r.removeFromTop(detailed?30:32));panText.setBounds(r.removeFromTop(13));
  if(detailed){auto knobs=r.removeFromTop(48);hp.setBounds(knobs.removeFromLeft(knobs.getWidth()/2));ratio.setBounds(knobs);}
  auto buttons=r.removeFromBottom(21);const int third=buttons.getWidth()/3;mute.setBounds(buttons.removeFromLeft(third).reduced(1));solo.setBounds(buttons.removeFromLeft(third).reduced(1));arm.setBounds(buttons.reduced(1));
  if(detailed){auto tools=r.removeFromBottom(19);lock.setBounds(tools.removeFromLeft(tools.getWidth()/2).reduced(1));apply.setBounds(tools.reduced(1));advice.setBounds(r.removeFromBottom(15));}
  r.removeFromRight(18);gain.setBounds(r);layoutAiBadge();
 }
};
