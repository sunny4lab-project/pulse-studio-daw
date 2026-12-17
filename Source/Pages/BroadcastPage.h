#pragma once
#include "OutputTargetPicker.h"
#include "../UI/SourceMenu.h"
#include "BroadcastProgramMaster.h"
#include "BroadcastFlow.h"
#include "AutomationLaneEditor.h"
#include "../UI/WorkspaceCards.h"
#include "../UI/EmptyState.h"
#include "../AudioEngine.h"
#include "../CueLauncher.h"
#include "../ChannelColourUI.h"
#include "../AutoMixControl.h"
#include "../UI/EnterpriseCard.h"
#include "../UI/MeterWidget.h"
#include "../UI/VerticalStereoMeter.h"
#include "../UI/RepaintGate.h"
#include "../UI/ChromeCache.h"
#include "../UI/StripParts.h"
#include "../UI/StripInserts.h"
#include "../UI/SectionsPanel.h"
#include <cmath>
#include <optional>
#include <vector>

// AUX 1 can carry an independently gained broadcast feed. The FOH master and
// other auxiliary mixes keep their existing routing and behavior.
class BroadcastPage : public juce::Component {
public:
 // Approved UI Sections for the Broadcast console (independent of the Main Mixer's). Display only.
 bool bSecIo=false,bSecInserts=false,bSecSends=false,bSecFaders=true,bSecMeters=true,bAnalysis=false;
 void setSections(bool io,bool ins,bool sends,bool faders,bool meters){if(io==bSecIo&&ins==bSecInserts&&sends==bSecSends&&faders==bSecFaders&&meters==bSecMeters)return;bSecIo=io;bSecInserts=ins;bSecSends=sends;bSecFaders=faders;bSecMeters=meters;applyApprovedSections();resized();repaint();}
 int busLimitForCapture=-1;   // capture only: comparable content (design shows two buses)
 bool bReturns=true;int approvedPitch=pulse::strip::pitchStandard;bool approvedStripsForTest()const{return stripStyle==3;}bool returnsShown()const{return bReturns;}void setReturnsShown(bool v){if(bReturns==v)return;bReturns=v;resized();repaint();}
 bool aiShown()const{return aiPanel!=nullptr&&aiTab.getToggleState();}bool hasAi()const{return aiPanel!=nullptr;}void setAiShown(bool v){if(aiPanel==nullptr||aiTab.getToggleState()==v)return;aiTab.setToggleState(v,juce::dontSendNotification);aiTab.onClick();}
 // Approved-image capture (UiAudit --capture-approved): fader positions through the real slider handlers, meters from
 // fixed preview levels (no audio). Not used at run time.
 void approvedSampleForCapture(const std::vector<float>& db,const std::vector<float>& level,const std::vector<int>& solo,const std::array<float,2>& busDb){
  refresh();const auto order=e.broadcastRows();for(size_t k=0;k<order.size()&&k<db.size();++k)if(juce::isPositiveAndBelow(order[k],rows.size())){auto* row=rows[order[k]];row->level.setValue(db[k],juce::sendNotificationSync);
   auto& c=e.broadcastChannel(row->index);c.broadcastPostL=level[k]*.45f;c.broadcastPostR=level[k]*.42f;c.broadcastSolo=std::find(solo.begin(),solo.end(),(int)k)!=solo.end();row->selected=false;row->refresh();}
  for(int i=0;i<busRows.size()&&i<2;++i){busRows[i]->gain.setValue(busDb[(size_t)i],juce::sendNotificationSync);e.broadcastBusL[i]=.27f;e.broadcastBusR[i]=.25f;busRows[i]->refresh();}
  programMaster.setOutputForTest(-4.2f);e.broadcastLeftPeak=.34f;e.broadcastRightPeak=.31f;programMaster.update();resized();repaint();}
 bool analysisShown()const{return bAnalysis;}
 void setAnalysisShown(bool v){if(bAnalysis==v)return;bAnalysis=v;resized();repaint();}
 std::vector<pulse::ui::SectionAction> sectionActions();
 void applyApprovedSections();
private:
 class EffectLevels final : public juce::Component {
  std::array<juce::Label,2> labels;
  std::array<juce::Slider,2> sliders;
  juce::ToggleButton enabled{"Enable broadcast returns"};
 public:
  EffectLevels(std::array<float,2> values,bool returns,bool active,bool canToggle,
               std::function<void(int,float)> onLevel,std::function<bool(bool)> onEnabled){
   const char* descriptions[][2]={{"Reverb send","Delay send"},{"Reverb return","Delay return"}};
   for(int i=0;i<2;++i){
    auto& slider=sliders[i];
    labels[i].setText(descriptions[returns?1:0][i],juce::dontSendNotification);
    slider.setRange(0.,100.,1.);
    slider.setTextValueSuffix("%");
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,54,22);
    slider.setTitle(labels[i].getText());
    slider.setValue(values[i]*100,juce::dontSendNotification);
    slider.onValueChange=[this,i,onLevel]{onLevel(i,(float)(sliders[i].getValue()/100.0));};
    addAndMakeVisible(labels[i]);addAndMakeVisible(slider);
   }
   if(returns){
    addAndMakeVisible(enabled);
    enabled.setToggleState(active,juce::dontSendNotification);
    enabled.setEnabled(canToggle);
    enabled.setTooltip("Stop audio before enabling or disabling broadcast returns");
    enabled.onClick=[this,onEnabled]{
     const bool wanted=enabled.getToggleState();
     if(!onEnabled(wanted))enabled.setToggleState(!wanted,juce::dontSendNotification);
    };
   }
   setSize(252,returns?128:105);
  }
  void resized()override{
   auto bounds=getLocalBounds().reduced(8);
   for(int i=0;i<2;++i){labels[i].setBounds(bounds.removeFromTop(20));sliders[i].setBounds(bounds.removeFromTop(24));}
   if(enabled.isVisible())enabled.setBounds(bounds.removeFromTop(24));
  }
 };
 void openSendLevels(int bus,juce::Rectangle<int> anchor){
  const bool returns=bus<0;
  auto& effects=e.broadcastSends;
  const std::array<float,2> values=returns
   ?std::array<float,2>{effects.reverbReturn.load(),effects.delayReturn.load()}
   :std::array<float,2>{effects.reverbSend[bus].load(),effects.delaySend[bus].load()};
  juce::Component::SafePointer<BroadcastPage> safe(this);
  auto controls=std::make_unique<EffectLevels>(values,returns,effects.enabled.load(),e.canEditInserts(),
   [safe,bus](int effect,float level){
    if(!safe)return;
    auto& fx=safe->e.broadcastSends;
    if(bus<0)(effect==0?fx.reverbReturn:fx.delayReturn)=level;
    else (effect==0?fx.reverbSend[bus]:fx.delaySend[bus])=level;
   },
   [safe](bool active){return safe&&safe->e.setBroadcastSendsEnabled(active);});
  juce::CallOutBox::launchAsynchronously(std::move(controls),anchor,nullptr);
 }
 void openTrackSendLevels(int index,juce::Rectangle<int> anchor){
  if(index>=e.broadcastChannelCount()||!e.isIndependentBroadcast(index))return;
  const auto& track=e.broadcastChannel(index);
  const std::array<float,2> values{track.broadcastReverbSend.load(),track.broadcastDelaySend.load()};
  juce::Component::SafePointer<BroadcastPage> safe(this);
  const std::weak_ptr<pulse::InsertRack> identity=track.inserts;
  auto controls=std::make_unique<EffectLevels>(values,false,false,false,
   [safe,index,identity](int effect,float level){
    if(!safe||index>=safe->e.broadcastChannelCount()||!safe->e.isIndependentBroadcast(index))return;
    auto& current=safe->e.broadcastChannel(index);
    if(current.inserts!=identity.lock())return;
    (effect==0?current.broadcastReverbSend:current.broadcastDelaySend)=level;
   },nullptr);
  juce::CallOutBox::launchAsynchronously(std::move(controls),anchor,nullptr);
 }
 static juce::String busTitle(int i){const char* names[]={"Drums","Instruments","Vocals","Pastor","FX Reverb","FX Delay","Music","Speech","Ambience","Other"};return names[juce::jlimit(0,B-1,i)];}
 static void drawStereo(juce::Graphics& g,juce::Rectangle<int> a,float l,float r){PulseMeter::drawStereo(g,a,l,r);}
 // Scoped console controls: state-specific indications, readable names and
 // a single aligned control row. Never changes the audio engine.
 struct ChannelButtonLook final : juce::LookAndFeel_V4 {
  void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down)override{
   auto r=button.getLocalBounds().toFloat().reduced(.5f);if(r.isEmpty())return;
   const bool on=button.getToggleState();const auto colour=button.findColour(juce::TextButton::textColourOnId);
   auto fill=pulse::look::c(0xff1b2025);
   if(on)fill=fill.interpolatedWith(colour,.19f);
   if(hover||down)fill=fill.brighter(down?.14f:.07f);
   g.setColour(fill);g.fillRoundedRectangle(r,3.f);
   g.setColour(on?colour.withAlpha(.72f):pulse::look::c(0xff414850));
   g.drawRoundedRectangle(r,3.f,.8f);
   if(button.hasKeyboardFocus(false)){g.setColour(PulseTheme::text);g.drawRoundedRectangle(r.reduced(1.5f),2.f,.8f);}
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool,bool)override{
   const bool on=button.getToggleState();g.setColour(on?button.findColour(juce::TextButton::textColourOnId):PulseTheme::text);
   g.setFont(PulseTheme::font(10.f,on));g.drawFittedText(button.getButtonText(),button.getLocalBounds().reduced(2,1),juce::Justification::centred,1);
  }
 };
 struct ChannelRow : juce::Component { int approvedHeight=pulse::strip::approvedCompactHeight;   // compact strip height for its sections
  ChannelButtonLook buttonLook;
  Engine& engine;juce::ComboBox& mode;int index;const BroadcastChannel* identity;
  juce::Label title,peak,inputLabel,toLabel,panLabel;juce::ComboBox input,rightInput,destination;juce::TextButton edit{"Select"},solo{"Solo"},effects{"Inserts"};bool selected=false;std::function<void(int)> onSelect,onRemove,onEffects;std::function<void(int,juce::Rectangle<int>)> onSends;juce::StringArray inputNames;juce::Slider level,pan;juce::TextButton mute{"Mute"},lock{"Lock"};
  std::function<void(const juce::String&)> onChange;
  std::function<void(int,int)> onCommand;   // Phase 12 channel management: (index, command id)
  int style=0;   // PH12 Broadcast strip: 0 = previous strip, 1 = refined proposal, 2 = unified Main strip geometry (default)
  // PH12 unified mixer: the compact Main strip geometry (name, source line, insert block, pan, fader + meter, M S L).
  pulse::strip::InsertList inserts;juce::Label routeLine;std::function<void(bool)> onInsertsToggle;
  pulse::strip::SourceKind sourceKind()const{const auto& c=engine.broadcastChannel(index);const int src=c.broadcastSource.load();
   if(src==-2)return pulse::strip::SourceKind::Internal;if(src<0)return pulse::strip::SourceKind::None;
   if(src>=pulse::LiveInstrument::inputIndex)return pulse::strip::SourceKind::Instrument;return pulse::strip::SourceKind::Physical;}
  bool isStereo()const{const auto& c=engine.broadcastChannel(index);const int src=c.broadcastSource.load();return src==-2?c.rightSource.load()>=0:src>=0&&c.broadcastRightSource.load()>=0;}
  juce::String inputName(int n)const{if(n>=pulse::LiveInstrument::inputIndex){const int k=(n-pulse::LiveInstrument::inputIndex)/2;return "Instrument "+juce::String(k+1);}return n>=0&&n<inputNames.size()?inputNames[n]:"In "+juce::String(n+1);}
  juce::String sourceText()const{const auto& c=engine.broadcastChannel(index);const int src=c.broadcastSource.load(),right=c.broadcastRightSource.load();
   if(src==-2)return "Main processed";if(src<0)return "No input";return right>=0?inputName(src)+" + "+inputName(right):inputName(src);}
  juce::String routeText()const{return sourceText()+juce::String::fromUTF8(" \xe2\x86\x92 ")+busTitle(engine.broadcastChannel(index).broadcastBus.load());}
  juce::Rectangle<int> sourceChip;
  // Source, mono / stereo and bus in one compact menu; each choice goes through the existing selector logic.
  // Phase 3: Mono / Stereo source list for the Broadcast channel (Main's shared signal stays first).
  // P3A-03: instruments are offered too. They are typed sources (SourceId.h) that never collide with hardware, and the
  // Broadcast path reads them from its own tap in the resolved input table, before any Main processing.
  std::vector<pulse::layout::Choice> bcChoices;
  void buildBroadcastChoices(){auto& c=engine.broadcastChannel(index);bcChoices=engine.inputSourceChoices(c.broadcastSource.load(),c.broadcastRightSource.load());}
  void addBroadcastSources(juce::PopupMenu& m,juce::PopupMenu* advL,juce::PopupMenu* advR,bool idle){auto& c=engine.broadcastChannel(index);buildBroadcastChoices();
   if(!engine.isIndependentBroadcast(index))m.addItem(pulse::src::sourceMenuAction,"Shared: Main processed",idle,c.broadcastSource.load()==-2);
   pulse::srcui::addChoices(m,bcChoices,pulse::src::sourceMenuBase,c.broadcastSource.load(),c.broadcastRightSource.load(),idle);
   if(advL&&advR){juce::PopupMenu adv;adv.addSubMenu("Left / mono input",*advL,idle);adv.addSubMenu("Right input",*advR,idle&&c.broadcastSource.load()>=0);m.addSubMenu("Advanced (custom pair)",adv,idle);}}
  bool applyBroadcastChoice(int id){if(id==pulse::src::sourceMenuAction){if(engine.canEditRouting()&&!engine.isIndependentBroadcast(index)){engine.broadcastChannel(index).broadcastSource=-2;if(onChange)onChange("CH "+juce::String(index+1)+" input: Shared");}return true;}
   if(id<pulse::src::sourceMenuBase||id>=pulse::src::sourceMenuAction)return false;const int k=id-pulse::src::sourceMenuBase;if(!engine.canEditRouting()||k>=(int)bcChoices.size())return true;auto& c=engine.broadcastChannel(index);const auto& ch=bcChoices[(size_t)k];
   if(ch.right<0){c.broadcastRightSource=-1;c.broadcastSource=ch.left;}else{c.broadcastRightSource=-1;c.broadcastSource=ch.left;c.broadcastRightSource=ch.right;}   /* never a stereo pair made of the old left and the new right */
   if(onChange)onChange("CH "+juce::String(index+1)+" input: "+ch.label);return true;}
  void showRouteMenu(){juce::PopupMenu m,src,right,bus;
   for(int k=0;k<input.getNumItems();++k){const int id=input.getItemId(k);src.addItem(1000+id,input.getItemText(k),input.isEnabled()&&input.isItemEnabled(id),input.getSelectedId()==id);}
   for(int k=0;k<rightInput.getNumItems();++k){const int id=rightInput.getItemId(k);right.addItem(6000+id,rightInput.getItemText(k),rightInput.isEnabled(),rightInput.getSelectedId()==id);}
   for(int k=0;k<destination.getNumItems();++k){const int id=destination.getItemId(k);bus.addItem(11000+id,destination.getItemText(k),destination.isEnabled(),destination.getSelectedId()==id);}
   m.addSectionHeader(routeText());addBroadcastSources(m,&src,&right,input.isEnabled());m.addSeparator();m.addSubMenu("Bus",bus,destination.isEnabled());
   if(!engine.canEditRouting())m.addItem(-1,"Stop recording or playback to change routing",false);
   juce::Component::SafePointer<ChannelRow> safe(this);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&routeLine),[safe](int id){if(!safe||id<=0||!safe->engine.canEditRouting())return;
    if(safe->applyBroadcastChoice(id)){safe->refresh();return;}
    if(id>=11000)safe->destination.setSelectedId(id-11000,juce::sendNotificationSync);else if(id>=6000)safe->rightInput.setSelectedId(id-6000,juce::sendNotificationSync);else if(id>=1000)safe->input.setSelectedId(id-1000,juce::sendNotificationSync);
    safe->refresh();});}
  // Counterparts may carry their own Broadcast colour; Main's colour is never written from here.
  juce::Colour rowColour()const{const auto own=engine.broadcastOwnColour(index);return own?juce::Colour(own):getChannelColour(engine.broadcastChannel(index));}
  bool renameAllowed()const{return !(engine.broadcastSyncedRow(index)&&engine.broadcastSync.names);}
  float anchor=0,envelope=0;bool manualHold=false;bool automationRead=false,automationWrite=false;bool hasLane=false;std::function<void(int)> onClearAutomation,onEditAutomation;
  std::optional<float> suggestion;
  std::optional<std::pair<float,float>> assistedUndo;
  // AI Mix indicator (same pill as on the FOH strips): offset and resulting broadcast level.
  std::function<void(int)> onAiMenu;int shownAiState=-1;float shownAiGain=-1.f;
  struct AiBadge final:juce::Component,public juce::TooltipClient{ChannelRow& r;explicit AiBadge(ChannelRow& o):r(o){setMouseCursor(juce::MouseCursor::PointingHandCursor);}
   void paint(juce::Graphics& g)override{const auto& c=r.engine.broadcastChannel(r.index);const int st=c.aiBroadcastState.load();
    const float ai=juce::Decibels::gainToDecibels(c.aiBroadcastGain.load(),-60.f),fader=juce::Decibels::gainToDecibels(c.broadcastGain.load(),-60.f);
    const juce::Colour tone=st==1?pulse::look::c(0xffc4f58a):st==2?pulse::look::c(0xff7fd3e6):st==6?pulse::look::c(0xff8a96a2):pulse::look::c(0xffefb379);
    auto b=getLocalBounds().toFloat();g.setColour(pulse::look::c(0xe0101317));g.fillRoundedRectangle(b,4.f);g.setColour(tone);g.drawRoundedRectangle(b.reduced(.5f),4.f,st==1?1.4f:1.f);
    static const char* names[]={"","AI","AI hold","Locked","Manual","Auto","AI off"};
    g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),9.5f,juce::Font::bold));
    g.drawText(st==1||st==2?"AI "+juce::String(ai>=0?"+":"")+juce::String(ai,1):juce::String(names[juce::jlimit(0,6,st)]),b.withHeight(13.f).toNearestInt(),juce::Justification::centred,false);
    g.setColour(pulse::look::c(0xffc9d1d9));g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),9.f,juce::Font::plain));
    g.drawText(fader<=-59.f?juce::String("off"):"="+juce::String(fader+ai,1),b.withTrimmedTop(12.f).toNearestInt(),juce::Justification::centred,false);}
   void mouseDown(const juce::MouseEvent&)override{if(r.onAiMenu)r.onAiMenu(r.index);}
   juce::String getTooltip()override{return "AI Mix: offset and resulting broadcast level. Click for AI on/off, lock and manual override.";}
  } aiBadge{*this};
  void updateAiBadge(){const auto& c=engine.broadcastChannel(index);const int st=c.aiBroadcastState.load();const float g=c.aiBroadcastGain.load();
   if(st==shownAiState&&std::abs(g-shownAiGain)<1e-4f)return;const bool relayout=(shownAiState<=0)!=(st==0);shownAiState=st;shownAiGain=g;
   if(relayout){aiBadge.setVisible(st!=0&&level.getHeight()>80);if(aiBadge.isVisible()){aiBadge.setBounds(level.getX(),level.getY()+2,std::min(level.getWidth(),58),26);aiBadge.toFront(false);}}
   aiBadge.repaint();repaint(0,title.getBottom(),getWidth(),4);}
  ChannelRow(Engine& e,juce::ComboBox& m,int i,std::function<void(const juce::String&)> callback):engine(e),mode(m),index(i),identity(&e.broadcastChannel(i)),onChange(std::move(callback)){
   for(auto* c:std::array<juce::Component*,13>{&title,&peak,&input,&rightInput,&level,&pan,&mute,&lock,&inputLabel,&toLabel,&panLabel,&destination,&solo})addAndMakeVisible(c);addChildComponent(aiBadge);
   addAndMakeVisible(edit);addChildComponent(effects);effects.setVisible(engine.isIndependentBroadcast(index));
   for(auto* button:{&mute,&solo,&lock,&edit,&effects})button->setLookAndFeel(&buttonLook);
   mute.setColour(juce::TextButton::textColourOnId,pulse::look::c(0xfff29b9b));
   solo.setColour(juce::TextButton::textColourOnId,pulse::look::c(0xffe6c27a));
   lock.setColour(juce::TextButton::textColourOnId,PulseTheme::accent);
   edit.setColour(juce::TextButton::textColourOnId,PulseTheme::accent);
   effects.setColour(juce::TextButton::textColourOnId,PulseTheme::accent);effects.setTooltip("Open this independent broadcast track insert rack");effects.onClick=[this]{if(onEffects)onEffects(index);};lock.setTooltip("Lock this channel against automatic broadcast gain riding (manual hold)");edit.onClick=[this]{if(onSelect)onSelect(index);};
   inputLabel.setText("SOURCE",juce::dontSendNotification);toLabel.setText("BUS",juce::dontSendNotification);panLabel.setText("PAN",juce::dontSendNotification);
   for(auto* l:{&inputLabel,&toLabel,&panLabel})PulseTheme::style(*l,9,false,PulseTheme::muted);
   for(int b=0;b<B;++b)destination.addItem(busTitle(b),b+1);
   destination.onChange=[this]{if(!engine.canEditInserts()||destination.getSelectedId()<1)return;engine.broadcastChannel(index).broadcastBus=destination.getSelectedId()-1;if(engine.isIndependentBroadcast(index))engine.broadcastChannel(index).bus=destination.getSelectedId()-1;if(onChange)onChange("CH "+juce::String(index+1)+" bus: "+destination.getText());};
   solo.setClickingTogglesState(true);solo.onClick=[this]{engine.broadcastChannel(index).broadcastSolo=solo.getToggleState();if(onChange)onChange("CH "+juce::String(index+1)+(solo.getToggleState()?" solo ON":" solo OFF"));};
   mute.setTooltip("Mute this channel in the broadcast feed only; FOH is unchanged.");
   solo.setTooltip("Solo this channel in broadcast only; FOH is unchanged.");
   edit.setTooltip("Select this broadcast channel for status details.");
   title.setText("CH "+juce::String(i+1),juce::dontSendNotification);title.setFont(PulseTheme::font(12,true));title.addMouseListener(this,false);
   title.setEditable(false,true,false);title.setTooltip("Click to select. Double-click (or right-click > Rename) to rename this Broadcast channel.");
   title.onTextChange=[this]{if(onCommand)onCommand(index,-1);};peak.setFont(juce::Font(10.f));
   title.setJustificationType(juce::Justification::centredLeft);input.setTooltip("Hardware input = independent dry tap (default). Shared: Main processed taps the Main channel after its tone and dynamics.");rightInput.setTooltip("Broadcast right input; Mono uses left input only.");input.onChange=[this]{if(!engine.canEditRouting())return;auto& c=engine.broadcastChannel(index);c.broadcastSource=input.getSelectedId()-3;if(engine.isIndependentBroadcast(index)&&c.broadcastSource.load() < -1)c.broadcastSource=-1;if(onChange)onChange("CH "+juce::String(index+1)+" input: "+input.getText());};rightInput.onChange=[this]{if(!engine.canEditRouting())return;engine.broadcastChannel(index).broadcastRightSource=rightInput.getSelectedId()-2;if(onChange)onChange("CH "+juce::String(index+1)+" right: "+rightInput.getText());};peak.setJustificationType(juce::Justification::centred);
   level.setSliderStyle(juce::Slider::LinearVertical);level.setRange(-60,3.52,.1);level.setTextValueSuffix(" dB");
   level.setTextBoxStyle(juce::Slider::TextBoxBelow,false,66,18);level.getProperties().set("pulseCompactFader",false);level.setSkewFactorFromMidPoint(-12);
   anchor=e.broadcastChannel(i).broadcastGain.load();level.setValue(juce::Decibels::gainToDecibels(anchor,-60.f),juce::dontSendNotification);
   level.onValueChange=[this]{auto& c=engine.broadcastChannel(index);float next=juce::Decibels::decibelsToGain((float)level.getValue(),-60.f);c.broadcastGain=next;anchor=next;assistedUndo.reset();
    if(mode.getSelectedId()==3||mode.getSelectedId()==4){c.broadcastLock=true;lock.setToggleState(true,juce::dontSendNotification);manualHold=true;}
    if(!level.isMouseButtonDown()&&onChange)onChange("CH "+juce::String(index+1)+" fader "+juce::String(level.getValue(),1)+" dB");};level.onDragEnd=[this]{if(onChange)onChange("CH "+juce::String(index+1)+" fader "+juce::String(level.getValue(),1)+" dB");};
   pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);pan.setRange(-1.,1.,.01);pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);pan.setDoubleClickReturnValue(true,0.);pan.setValue(e.broadcastChannel(i).broadcastPan.load(),juce::dontSendNotification);pan.setTooltip("Independent broadcast pan (centre = 0)");pan.onValueChange=[this]{engine.broadcastChannel(index).broadcastPan=(float)pan.getValue();};pan.onDragEnd=[this]{if(onChange)onChange("CH "+juce::String(index+1)+" pan "+juce::String(pan.getValue(),2));};
   for(auto* b:{&mute,&lock})b->setClickingTogglesState(true);
   mute.setToggleState(e.broadcastChannel(i).broadcastMute.load(),juce::dontSendNotification);
   lock.setToggleState(e.broadcastChannel(i).broadcastLock.load(),juce::dontSendNotification);
   mute.onClick=[this]{engine.broadcastChannel(index).broadcastMute=mute.getToggleState();if(onChange)onChange("CH "+juce::String(index+1)+(mute.getToggleState()?" muted":" unmuted"));};
   lock.onClick=[this]{engine.broadcastChannel(index).broadcastLock=lock.getToggleState();manualHold=lock.getToggleState();if(onChange)onChange("CH "+juce::String(index+1)+(manualHold?" manual lock ON":" manual lock OFF"));};
   addChildComponent(inserts);addChildComponent(routeLine);inserts.style=1;inserts.fixedRows=pulse::strip::insertRows;inserts.open=true;
   inserts.onOpenRack=[this](int){if(onEffects)onEffects(index);};inserts.onEditor=[this](int){if(onEffects)onEffects(index);};
   inserts.onBypass=[this](int k){if(!engine.isIndependentBroadcast(index))return;auto& slot=engine.rackAt(engine.broadcastTrackRackIndex(index-engine.channelCount())).slots[(size_t)k];if(slot.plugin)slot.bypass=!slot.bypass.load();inserts.refresh();};
   inserts.onToggleAll=[this](bool o){if(onInsertsToggle)onInsertsToggle(o);};
   routeLine.setFont(PulseTheme::font(9.5f));routeLine.setColour(juce::Label::textColourId,pulse::look::c(0xff9aa6b2));routeLine.setJustificationType(juce::Justification::centredLeft);routeLine.setMinimumHorizontalScale(.7f);
   routeLine.setMouseCursor(juce::MouseCursor::PointingHandCursor);routeLine.addMouseListener(this,false);
  }
  ~ChannelRow()override{routeLine.removeMouseListener(this);for(auto* button:{&mute,&solo,&lock,&edit,&effects})button->setLookAndFeel(nullptr);}
  void setAutomatic(float value){engine.broadcastChannel(index).broadcastGain=value;level.setValue(juce::Decibels::gainToDecibels(value,-60.f),juce::dontSendNotification);}
  void mouseDown(const juce::MouseEvent& ev)override{if(onSelect)onSelect(index);if(ev.eventComponent==&routeLine&&!ev.mods.isPopupMenu()){showRouteMenu();return;}if(!ev.mods.isPopupMenu())return;auto& c=engine.broadcastChannel(index);juce::PopupMenu m,l,r,colors;bool idle=engine.canEditInserts();m.addItem(1,"Mute broadcast",true,c.broadcastMute.load());m.addItem(2,"Lock automatic mixing",true,c.broadcastLock.load());m.addItem(3,"Reset pan");m.addItem(4,"Reset fader to -12 dB");m.addItem(7,"Clear broadcast automation",hasLane);m.addItem(8,"Edit automation lane...");
   m.addSeparator();m.addItem(20,"Rename...",renameAllowed());
   {juce::PopupMenu order;order.addItem(23,"Move left");order.addItem(24,"Move right");m.addSubMenu("Order",order,!(engine.broadcastSync.order&&engine.broadcastSyncedRow(index)));}
   if(engine.broadcastLinked(index)){m.addItem(21,"Unlink from Main (keep as Broadcast-only)");if(engine.broadcastSync.mode==pulse::bcinv::Mode::Selective)m.addItem(22,"Sync with Main",true,engine.ch[index].broadcastSynced.load());}
   m.addItem(25,"Remove from Broadcast");m.addSeparator();if(!engine.isIndependentBroadcast(index))l.addItem(1000,"Shared: Main processed",idle,c.broadcastSource.load()==-2);else {m.addItem(6,"Effect sends");juce::PopupMenu roles;const char* labels[]={"General","Lead vocal","Speech","Backing vocals","Drums","Bass","Instrument"};for(int role=0;role<7;++role)roles.addItem(13001+role,labels[role],true,c.mixRole.load()==role+1);m.addSubMenu("Automation role",roles);}l.addItem(1001,"No input",idle,c.broadcastSource.load()==-1);r.addItem(6000,"Mono",idle,c.broadcastRightSource.load()<0);auto inputs=engine.activeChannelNames(true);for(int i=0;i<inputs.size()&&i<4096;++i){l.addItem(1002+i,inputs[i],idle,c.broadcastSource.load()==i);r.addItem(6001+i,inputs[i],idle,c.broadcastRightSource.load()==i);}{juce::PopupMenu srcMenu;addBroadcastSources(srcMenu,&l,&r,idle);m.addSubMenu("Broadcast input",srcMenu,idle);}if(engine.isIndependentBroadcast(index))appendTrackColours(colors,c,12000);
   else{const auto own=engine.ch[index].broadcastColour.load();const bool follows=engine.broadcastSyncedRow(index)&&engine.broadcastSync.colours;
    colors.addItem(14000,"Same as Main channel",!follows,own==0||follows);colors.addSeparator();
    static const char* colourNames[]={"Gold","Coral","Purple","Blue","Green","Orange","Crimson","Teal","Silver","Yellow","Pink","Sky Blue"};for(int k=0;k<pulse::channelPaletteSize;++k)colors.addItem(14001+k,k<12?colourNames[k]:"Colour",!follows,!follows&&own==(std::uint32_t)pulse::channelPalette[k]);}
   m.addSubMenu("Broadcast colour",colors);juce::Component::SafePointer<ChannelRow> safe(this);m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&title),[safe](int id){if(!safe||!id||safe->index>=safe->engine.broadcastChannelCount()||safe->identity!=&safe->engine.broadcastChannel(safe->index))return;auto& c=safe->engine.broadcastChannel(safe->index);
    if(id>=20&&id<=25){if(safe->onCommand)safe->onCommand(safe->index,id);return;}
    if(safe->applyBroadcastChoice(id)){safe->refresh();return;}
    if(id>=14000&&id<=14000+pulse::channelPaletteSize&&safe->engine.broadcastLinked(safe->index)){safe->engine.ch[safe->index].broadcastColour=id==14000?0u:(std::uint32_t)pulse::channelPalette[id-14001];safe->refresh();return;}
    if(id==5){if(safe->onRemove)safe->onRemove(safe->index);return;}if(id==6){if(safe->onSends)safe->onSends(safe->index,safe->title.getScreenBounds());return;}if(id==7){if(safe->onClearAutomation)safe->onClearAutomation(safe->index);return;}if(id==8){if(safe->onEditAutomation)safe->onEditAutomation(safe->index);return;}if(id>=13001&&id<=13007&&safe->engine.isIndependentBroadcast(safe->index))c.mixRole=id-13000;else if(id==1)c.broadcastMute=!c.broadcastMute.load();else if(id==2){c.broadcastLock=!c.broadcastLock.load();safe->manualHold=false;}else if(id==3)c.broadcastPan=0.f;else if(id==4){safe->assistedUndo.reset();safe->anchor=juce::Decibels::decibelsToGain(-12.f);safe->setAutomatic(safe->anchor);}else if(id>=1000&&id<5098&&safe->engine.canEditRouting())c.broadcastSource=id-1002;else if(id>=6000&&id<10097&&safe->engine.canEditRouting()&&c.broadcastSource.load()>=0)c.broadcastRightSource=id-6001;else applyTrackColour(c,id,12000);safe->refresh();});}
  void paintUnified(juce::Graphics& g){
   // Same chrome as the Main channel strip: raised panel, recessed fader bed, colour bar, chips.
   const auto colour=rowColour();
   if(!PulseTheme::lowGraphics){pulse::chrome::panel(g,getLocalBounds().reduced(1),juce::Colour(selected?0xff353e39:0xff2b3036),juce::Colour(selected?0xff222b28:0xff1e2227),selected?pulse::look::c(0xffc4f58a):pulse::look::c(0xff0f1113),5.f);
    if(level.getHeight()>40)pulse::chrome::well(g,juce::Rectangle<int>(level.getX()-2,level.getY()+4,getWidth()-level.getX()-1,level.getHeight()-26),pulse::look::c(0xff14171b),4.f);}
   else{g.setColour(selected?pulse::look::c(0xff29332b):pulse::look::c(0xff262a30));g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1),5);g.setColour(selected?pulse::look::c(0xffc4f58a):pulse::look::c(0xff373e46));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),5,selected?1.5f:1.f);}
   auto header=getLocalBounds().reduced(3).withHeight(std::max(4,inserts.getY()-3)).toFloat();
   if(selected){g.setColour(pulse::look::c(0x26c4f58a));g.fillRoundedRectangle(header,4.f);g.setColour(pulse::look::c(0xffc4f58a));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f),5.f,1.6f);}
   g.setColour(colour);g.fillRoundedRectangle(header.withHeight(3.f),1.f);
   const auto k=sourceKind();pulse::strip::paintChip(g,sourceChip.toFloat().withSizeKeepingCentre(19.f,11.f),pulse::strip::sourceKindTag(k),pulse::strip::sourceKindColour(k));
   pulse::strip::paintChip(g,juce::Rectangle<float>((float)title.getRight()+1.f,(float)title.getBounds().getCentreY()-5.5f,15.f,11.f),pulse::strip::channelModeTag(isStereo()),isStereo()?pulse::look::c(0xffc4f58a):pulse::look::c(0xff8a96a2));
   auto& c=engine.broadcastChannel(index);drawStereo(g,meterArea(),c.broadcastPostL.load(),c.broadcastPostR.load());
   if(automationWrite||automationRead||hasLane){auto badge=juce::Rectangle<int>(level.getX(),pan.getY()+1,14,11);g.setColour(automationWrite?pulse::look::c(0xffd65b5b):automationRead?PulseTheme::cyan:pulse::look::c(0xff4a525c));
    g.fillRoundedRectangle(badge.toFloat(),2.f);g.setColour(pulse::look::c(0xff101214));g.setFont(PulseTheme::font(8.5f,true));g.drawText(automationWrite?"W":automationRead?"R":"A",badge,juce::Justification::centred);}
  }
   // Approved UI Broadcast strip (style 3): the approved Main strip geometry; M S L (Broadcast has no record arm, so the
   // existing Lock control takes the third square; not a faked R). Sections are the Broadcast console's own.
   bool aIo=false,aIns=false,aSends=false,aFaders=true,aMeters=true;juce::Rectangle<int> aBar,aPanLabels,aMeter;juce::Label aReadout;juce::TextButton aSendsButton{"Sends"};
   void setApprovedSections(bool io,bool ins,bool sends,bool faders,bool meters){aIo=io;aIns=ins;aSends=sends;aFaders=faders;aMeters=meters;if(style==3){resized();repaint();}}
   void updateApprovedReadout(){if(style!=3||aReadout.isBeingEdited())return;const auto t=pulse::strip::approvedDb(level.getValue(),level.getMinimum());if(aReadout.getText()!=t)aReadout.setText(t,juce::dontSendNotification);}
   void paintApproved(juce::Graphics& g){auto b=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(b,6.f);
    g.setColour(selected?PulseTheme::text.withAlpha(.85f):PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(b,6.f,selected?1.6f:1.f);g.setColour(rowColour());g.fillRoundedRectangle(aBar.toFloat(),2.f);
    if(!aPanLabels.isEmpty()){g.setColour(PulseTheme::muted);g.setFont(pulse::strip::panLabelFont());g.drawText("L",aPanLabels.withWidth(16),juce::Justification::centredLeft,false);g.drawText("R",aPanLabels.withTrimmedLeft(aPanLabels.getWidth()-16),juce::Justification::centredRight,false);}
    auto& c=engine.broadcastChannel(index);if(aMeters)PulseMeter::drawStereo(g,aMeter,c.broadcastPostL.load(),c.broadcastPostR.load(),20);
    if(automationWrite||automationRead||hasLane){auto badge=juce::Rectangle<int>(getWidth()-22,aBar.getBottom()+4,14,11);g.setColour(automationWrite?pulse::look::c(0xffd65b5b):automationRead?PulseTheme::accent:pulse::look::c(0xff4a525c));
     g.fillRoundedRectangle(badge.toFloat(),2.f);g.setColour(PulseTheme::bgPrimary);g.setFont(PulseTheme::font(8.5f,true));g.drawText(automationWrite?"W":automationRead?"R":"A",badge,juce::Justification::centred);}}
   void resizedApproved(){
    for(auto* c:std::array<juce::Component*,8>{&input,&rightInput,&destination,&inputLabel,&toLabel,&peak,&edit,&effects})c->setVisible(false);
    if(aReadout.getParentComponent()==nullptr){addChildComponent(aReadout);addChildComponent(aSendsButton);aReadout.setJustificationType(juce::Justification::centred);aReadout.setEditable(false,true,false);aReadout.setTooltip("Broadcast fader level. Double-click to type a value.");
     aReadout.onTextChange=[this]{const auto t=aReadout.getText();level.setValue(t.trim().startsWithIgnoreCase("-inf")?level.getMinimum():t.retainCharacters("+-0123456789.").getDoubleValue(),juce::sendNotificationSync);updateApprovedReadout();};
     aSendsButton.setTooltip("Broadcast reverb and delay sends for this channel");aSendsButton.onClick=[this]{if(onSends)onSends(index,aSendsButton.getScreenBounds());};}
    for(auto* b:{&mute,&solo,&lock}){b->getProperties().set("pulseApproved",true);b->setLookAndFeel(&juce::LookAndFeel::getDefaultLookAndFeel());}level.getProperties().set("pulseApproved",true);pan.getProperties().set("pulseApproved",true);
    level.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);mute.setButtonText("M");solo.setButtonText("S");lock.setButtonText("L");
    title.setFont(pulse::strip::nameFont());title.setJustificationType(juce::Justification::centred);title.setMinimumHorizontalScale(.7f);title.setColour(juce::Label::textColourId,PulseTheme::text);
    aReadout.setFont(pulse::strip::readoutFont());aReadout.setColour(juce::Label::textColourId,PulseTheme::text.withAlpha(.82f));aReadout.setVisible(aFaders);level.setVisible(aFaders);
    inserts.setVisible(aIns);routeLine.setVisible(aIo);panLabel.setVisible(false);aSendsButton.setVisible(aSends);
    const auto a=pulse::strip::approvedLayout(getLocalBounds(),aIo,aIns?inserts.preferredHeight():0,aSends,aFaders,aMeters);approvedHeight=pulse::strip::approvedStripHeight(aIo,aIns?inserts.preferredHeight():0,aSends);
    title.setBounds(a.name);aBar=a.bar;routeLine.setBounds(a.io);sourceChip={};inserts.setBounds(a.inserts);aSendsButton.setBounds(a.sends);pan.setBounds(a.pan);aPanLabels=a.panLabels;panLabel.setBounds({});
    pulse::strip::placeApprovedButtons(a.buttons,{&mute,&solo,&lock});aReadout.setBounds(a.readout);level.setBounds(a.fader);aMeter=a.meter;
    shownAiState=-1;updateAiBadge();refreshUnified();updateApprovedReadout();}
   void paint(juce::Graphics& g)override{
    if(style==3){paintApproved(g);return;}
    if(style==2){paintUnified(g);return;}
   auto b=getLocalBounds().toFloat().reduced(1);
   auto bed=juce::Rectangle<int>(7,level.getY()-2,getWidth()-14,level.getHeight()+4);
   if(!PulseTheme::lowGraphics){// 3D console: cached raised panel and recessed fader bed
    pulse::chrome::panel(g,getLocalBounds().reduced(1),juce::Colour(selected?0xff353e39:0xff2d3238),pulse::look::c(0xff1d2025),selected?PulseTheme::accent:pulse::look::c(0xff0f1113),6.f);
    pulse::chrome::well(g,bed,pulse::look::c(0xff14171b),4.f);
   }else{
    g.setColour(selected?pulse::look::c(0xff292f2c):pulse::look::c(0xff262a30));g.fillRoundedRectangle(b,6);g.setColour(selected?PulseTheme::accent:pulse::look::c(0xff373e46));g.drawRoundedRectangle(b,6,1);
    g.setColour(pulse::look::c(0xff181d22));g.fillRoundedRectangle(bed.toFloat(),4);
   }
   auto& c=engine.broadcastChannel(index);g.setColour(rowColour());g.fillRoundedRectangle(8.f,7.f,std::max(1.f,b.getWidth()-14.f),3.f,1.f);
   drawStereo(g,meterArea(),c.broadcastPostL.load(),c.broadcastPostR.load());
   {// Phase 12: sync state chip (SYNC / LINKED / BC ONLY / UNLINKED / NO SOURCE) on the source label line
    const auto st=engine.broadcastStatus(index);const juce::String tag=pulse::bcinv::statusTag(st);
    const juce::Colour tone=st==pulse::bcinv::Status::SourceMissing?pulse::look::c(0xffff6b6b):st==pulse::bcinv::Status::Synced?PulseTheme::cyan:st==pulse::bcinv::Status::Linked?pulse::look::c(0xff9fb3c8):pulse::look::c(0xffe0b86a);
    g.setFont(PulseTheme::font(9.f,true));const int tw=juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(),tag)+8;
    auto chip=juce::Rectangle<int>(inputLabel.getRight()-tw,inputLabel.getY()+1,tw,std::max(10,inputLabel.getHeight()-2));
    g.setColour(tone.withAlpha(.16f));g.fillRoundedRectangle(chip.toFloat(),3.f);g.setColour(tone);g.drawRoundedRectangle(chip.toFloat().reduced(.5f),3.f,1.f);g.drawText(tag,chip,juce::Justification::centred,false);}
   if(automationWrite||automationRead||hasLane){// automation badge: W recording, R playing back, A lane present
    auto badge=juce::Rectangle<int>(getWidth()-26,14,18,13);g.setColour(automationWrite?pulse::look::c(0xffd65b5b):automationRead?PulseTheme::cyan:pulse::look::c(0xff4a525c));
    g.fillRoundedRectangle(badge.toFloat(),2.f);g.setColour(pulse::look::c(0xff101214));g.setFont(PulseTheme::font(10,true));
    g.drawText(automationWrite?"W":automationRead?"R":"A",badge,juce::Justification::centred);}
  }
   juce::Rectangle<int> meterArea()const{if(style==3)return aMeter;return style==2?pulse::strip::meterFor(level.getBounds(),getWidth()):juce::Rectangle<int>{getWidth()-31,level.getY()+8,22,std::max(1,level.getHeight()-33)};}
  pulse::RepaintGate chromeGate,meterGate;
  void refresh(){auto& c=engine.broadcastChannel(index);title.setColour(juce::Label::textColourId,PulseTheme::text);destination.setSelectedId(c.broadcastBus.load()+1,juce::dontSendNotification);destination.setEnabled(engine.canEditInserts());solo.setToggleState(c.broadcastSolo.load(),juce::dontSendNotification);if(!level.isMouseButtonDown())level.setValue(juce::Decibels::gainToDecibels(c.broadcastGain.load(),-60.f),juce::dontSendNotification);
   if(!pan.isMouseButtonDown())pan.setValue(c.broadcastPan.load(),juce::dontSendNotification);const int source=c.broadcastSource.load(),right=c.broadcastRightSource.load();const auto names=engine.activeChannelNames(true);
   if(!input.isPopupActive()&&!rightInput.isPopupActive()){
    if(inputNames!=names||input.getNumItems()==0){inputNames=names;input.clear(juce::dontSendNotification);rightInput.clear(juce::dontSendNotification);input.addItem("Shared: Main processed",1);input.addItem("No input",2);rightInput.addItem("Mono",1);for(int i=0;i<names.size()&&i<pulse::src::hardwareLimit;++i){input.addItem("IN "+juce::String(i+1),i+3);rightInput.addItem("R: IN "+juce::String(i+1),i+2);}}
    if(source>=0&&input.indexOfItemId(source+3)<0)input.addItem(pulse::src::isInstrument(source)?inputName(source)+(pulse::src::instrumentSideOf(source)?" R":" L"):"IN "+juce::String(source+1)+" (off)",source+3);if(right>=0&&rightInput.indexOfItemId(right+2)<0)rightInput.addItem(pulse::src::isInstrument(right)?"R: "+inputName(right)+(pulse::src::instrumentSideOf(right)?" R":" L"):"IN "+juce::String(right+1)+" (off)",right+2);
    input.setItemEnabled(1,!engine.isIndependentBroadcast(index));if(input.getItemText(0)!=(c.source.load()<0?"Patch input":"Shared: Main processed"))input.changeItemText(1,c.source.load()<0?"Patch input":"Shared: Main processed");
    input.setSelectedId(source+3,juce::dontSendNotification);rightInput.setSelectedId(right+2,juce::dontSendNotification);
   }
   input.setEnabled(engine.canEditInserts());rightInput.setEnabled(engine.canEditInserts()&&source>=0);
   input.setTooltip(source>=0&&source<names.size()?names[source]+" | Independent dry broadcast input":source==-2?"SHARED PROCESSING: taps the Main channel after its tone and dynamics (mixer plugin inserts are not duplicated). Choose a hardware input for an independent dry tap.":"Choose a hardware input (dry, independent of mixer processing)");
   {// Lean UI: selection and colour repaint the row; otherwise only its meter, when a segment changes.
    pulse::DisplaySignature chrome;chrome.flag(selected).integer((long long)rowColour().getARGB()).integer((int)engine.broadcastStatus(index));
    if(chromeGate.repaintIfChanged(*this,chrome))meterGate.invalidate();
     else{const auto area=meterArea();const int pitch=style==3?20:8;pulse::DisplaySignature m;m.integer(area.getHeight()).integer(PulseMeter::litSegments(area,c.broadcastPostL.load(),pitch)).integer(PulseMeter::litSegments(area,c.broadcastPostR.load(),pitch));meterGate.repaintIfChanged(*this,m,area);}}
   mute.setToggleState(c.broadcastMute.load(),juce::dontSendNotification);lock.setToggleState(c.broadcastLock.load(),juce::dontSendNotification);
   edit.setToggleState(selected,juce::dontSendNotification);
   peak.setText(juce::String(juce::Decibels::gainToDecibels(c.broadcastPeak.load(),-100.f),0)+" dBFS",juce::dontSendNotification);
   peak.setTooltip(manualHold?"Post-fader peak; manual hold active":"Post-fader broadcast peak");
   lock.setTooltip(c.broadcastLock.load()?"Automatic gain locked; click to release":"Lock this channel against automatic gain riding");
    if(style==2||style==3)refreshUnified();updateApprovedReadout();
   }
  void refreshUnified(){
   const auto rt=routeText();const auto k=sourceKind();const bool st=isStereo();
   if(routeLine.getText()!=rt){routeLine.setText(rt,juce::dontSendNotification);routeLine.setTooltip(rt+" ("+juce::String(pulse::strip::sourceKindText(k))+", "+(st?"stereo":"mono")+"). Click to change source, mono / stereo and bus.");}
   const bool own=engine.isIndependentBroadcast(index);
   inserts.rack=own?&engine.rackAt(engine.broadcastTrackRackIndex(index-engine.channelCount())):nullptr;
   const auto status=engine.broadcastStatus(index);const juce::String tag=pulse::bcinv::statusTag(status);
   const juce::Colour tone=status==pulse::bcinv::Status::SourceMissing?pulse::look::c(0xffff6b6b):status==pulse::bcinv::Status::Synced?PulseTheme::cyan:status==pulse::bcinv::Status::Linked?pulse::look::c(0xff9fb3c8):pulse::look::c(0xffe0b86a);
   const juce::String unavailable=own?juce::String():juce::String("No FX");
   if(inserts.badge!=tag||inserts.badgeColour!=tone||inserts.unavailable!=unavailable){inserts.badge=tag;inserts.badgeColour=tone;inserts.unavailable=unavailable;
    inserts.badgeTip="Broadcast channel status: "+tag+(own?juce::String(" (Broadcast-only channel with its own insert rack)"):juce::String(" (counterpart of a Main channel; its inserts are not duplicated, add a Broadcast-only channel for its own rack)"));inserts.repaint();}
   inserts.refresh();
   const float p=engine.broadcastChannel(index).broadcastPan.load();const juce::String pt=std::abs(p)<.01f?juce::String("C"):juce::String(p<0?"L":"R")+juce::String((int)std::lround(std::abs(p)*100));
   if(panLabel.getText()!=pt)panLabel.setText(pt,juce::dontSendNotification);
   const juce::String tip=title.getText()+" | "+(st?"stereo":"mono")+" Broadcast channel, "+pulse::strip::sourceKindText(k)+" | "+rt+" | "+tag+"\nClick to select, double-click to rename, right-click for channel options.";
   if(title.getTooltip()!=tip)title.setTooltip(tip);
  }
  void classicVisibility(){for(auto* c:std::array<juce::Component*,7>{&input,&rightInput,&destination,&inputLabel,&toLabel,&peak,&panLabel})c->setVisible(true);
   effects.setVisible(engine.isIndependentBroadcast(index));inserts.setVisible(false);routeLine.setVisible(false);sourceChip={};panLabel.setText("PAN",juce::dontSendNotification);
   level.setTextBoxStyle(juce::Slider::TextBoxBelow,false,66,18);panLabel.setJustificationType(juce::Justification::centredLeft);}
  void resizedUnified(){
   for(auto* c:std::array<juce::Component*,8>{&input,&rightInput,&destination,&inputLabel,&toLabel,&peak,&edit,&effects})c->setVisible(false);
   inserts.setVisible(true);routeLine.setVisible(true);panLabel.setVisible(true);panLabel.setJustificationType(juce::Justification::centred);
   title.setFont(PulseTheme::font(11.5f,true));title.setJustificationType(juce::Justification::centred);title.setMinimumHorizontalScale(.75f);
   if(level.getTextBoxWidth()!=50){pulse::strip::styleFader(level);level.setTextBoxStyle(juce::Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);}
   auto r=getLocalBounds().reduced(4);r.removeFromTop(pulse::strip::topPad);
   title.setBounds(r.removeFromTop(pulse::strip::nameHeight).withTrimmedLeft(4).withTrimmedRight(17));r.removeFromTop(1);
   auto src=r.removeFromTop(pulse::strip::sourceHeight);sourceChip=src.removeFromLeft(21);routeLine.setBounds(src);r.removeFromTop(2);
   inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));r.removeFromTop(2);
   pan.setBounds(r.removeFromTop(pulse::strip::panHeight));panLabel.setBounds(r.removeFromTop(pulse::strip::panTextHeight));
   auto buttons=r.removeFromBottom(pulse::strip::buttonHeight);const int third=buttons.getWidth()/3;mute.setBounds(buttons.removeFromLeft(third).reduced(1));solo.setBounds(buttons.removeFromLeft(third).reduced(1));lock.setBounds(buttons.reduced(1));
   mute.setButtonText("M");solo.setButtonText("S");lock.setButtonText("L");
   r.removeFromRight(pulse::strip::meterColumn);level.setBounds(r);shownAiState=-1;updateAiBadge();refreshUnified();}
   void resized()override{
    if(style==3){resizedApproved();return;}
    for(auto* b:{&mute,&solo,&lock}){b->getProperties().remove("pulseApproved");b->setLookAndFeel(&buttonLook);}
    if(style==2){resizedUnified();return;}
   classicVisibility();mute.setButtonText("Mute");solo.setButtonText("Solo");lock.setButtonText("Lock");
   if(style==1){resizedRefined();return;}
   edit.setVisible(true);effects.setButtonText("Inserts");title.setFont(PulseTheme::font(12,true));inputLabel.setText("SOURCE",juce::dontSendNotification);
   auto r=getLocalBounds().reduced(8);r.removeFromTop(5);title.setBounds(r.removeFromTop(25));r.removeFromTop(3);
   inputLabel.setBounds(r.removeFromTop(14));input.setBounds(r.removeFromTop(25).reduced(0,1));rightInput.setBounds(r.removeFromTop(25).reduced(0,1));
   r.removeFromTop(3);toLabel.setBounds(r.removeFromTop(14));destination.setBounds(r.removeFromTop(25).reduced(0,1));
   auto tools=r.removeFromTop(25);if(effects.isVisible())effects.setBounds(tools.removeFromRight(tools.getWidth()/2).reduced(1));edit.setBounds(tools.reduced(1));
   panLabel.setBounds(r.removeFromTop(12));pan.setBounds(r.removeFromTop(35).withSizeKeepingCentre(35,35));
   auto buttons=r.removeFromBottom(25);const int cell=buttons.getWidth()/3;mute.setBounds(buttons.removeFromLeft(cell).reduced(1,0));solo.setBounds(buttons.removeFromLeft(cell).reduced(1,0));lock.setBounds(buttons.reduced(1,0));
   peak.setBounds(r.removeFromBottom(18));r.removeFromTop(4);r.removeFromBottom(4);r.removeFromRight(26);level.setBounds(r);
   shownAiState=-1;updateAiBadge();
  }
  // PH12 refined Broadcast strip (proposal, not the default): no Select button (the header selects), larger name,
  // L/R source selectors side by side, bus and FX on one row, tighter spacing. Fader and meter are unchanged.
  void resizedRefined(){
   edit.setVisible(false);title.setFont(PulseTheme::font(13.5f,true));inputLabel.setText("SRC",juce::dontSendNotification);
   const bool narrow=getWidth()<118;
   auto r=getLocalBounds().reduced(6);r.removeFromTop(6);title.setBounds(r.removeFromTop(24));r.removeFromTop(1);
   inputLabel.setBounds(r.removeFromTop(13));
   {auto src=r.removeFromTop(23);if(narrow){input.setBounds(src.reduced(0,1));auto right=r.removeFromTop(23);rightInput.setBounds(right.reduced(0,1));}
    else{input.setBounds(src.removeFromLeft(src.getWidth()*55/100).reduced(0,1));src.removeFromLeft(2);rightInput.setBounds(src.reduced(0,1));}}
   r.removeFromTop(2);
   {auto row=r.removeFromTop(23);toLabel.setBounds(row.removeFromLeft(26));if(effects.isVisible())effects.setBounds(row.removeFromRight(narrow?30:40).reduced(1,1));destination.setBounds(row.reduced(0,1));}
   effects.setButtonText(narrow?"FX":"Inserts");
   panLabel.setBounds(r.removeFromTop(11));pan.setBounds(r.removeFromTop(32).withSizeKeepingCentre(32,32));
   auto buttons=r.removeFromBottom(24);const int cell=buttons.getWidth()/3;mute.setBounds(buttons.removeFromLeft(cell).reduced(1,0));solo.setBounds(buttons.removeFromLeft(cell).reduced(1,0));lock.setBounds(buttons.reduced(1,0));
   peak.setBounds(r.removeFromBottom(16));r.removeFromTop(2);r.removeFromBottom(2);r.removeFromRight(26);level.setBounds(r);
   shownAiState=-1;updateAiBadge();
  }

 };
 struct SceneChannel {
  float gain=0.f,pan=0.f,reverb=-1.f,delay=-1.f;bool mute=false,lock=false;int solo=-1;
  int source=-1,rightSource=-1,broadcastSource=-2,broadcastRightSource=-1,broadcastBus=0;
  juce::String name;
 };
 struct SceneBus {float gain=1.f,reverb=0.f,delay=0.f;bool mute=false,solo=false;};
 struct Snapshot {
  std::vector<SceneChannel> channels;
  std::array<SceneBus,B> buses;
  float masterGain=0.f,reverbReturn=.25f,delayReturn=.25f;
  int mode=1,profile=1;
  bool saved=false,dedicatedOnly=false,hasMixSettings=false;
 };
 struct BusRow:juce::Component{int approvedHeight=pulse::strip::approvedCompactHeight;Engine& e;int i;char automationState=0;juce::Label title;juce::Slider gain;juce::TextButton mute{"M"},solo{"S"},effects{"FX"},sends{"Snd"};std::function<void(int)> onEffects;std::function<void(int,juce::Rectangle<int>)> onSends;
  int style=0;pulse::strip::InsertList inserts;std::function<void(bool)> onInsertsToggle;juce::Rectangle<int> sourceLine;   // PH12 unified strip (style 2)
  BusRow(Engine& engine,int b):e(engine),i(b){addChildComponent(inserts);inserts.style=1;inserts.fixedRows=pulse::strip::insertRows;inserts.open=true;inserts.rack=&e.rackAt(e.broadcastBusRackIndex(b));
   inserts.onOpenRack=[this](int){if(onEffects)onEffects(i);};inserts.onEditor=[this](int){if(onEffects)onEffects(i);};inserts.onToggleAll=[this](bool o){if(onInsertsToggle)onInsertsToggle(o);};
   inserts.onBypass=[this](int k){auto& slot=e.rackAt(e.broadcastBusRackIndex(i)).slots[(size_t)k];if(slot.plugin)slot.bypass=!slot.bypass.load();inserts.refresh();};for(auto* c:std::array<juce::Component*,6>{&title,&gain,&mute,&solo,&effects,&sends})addAndMakeVisible(c);title.setText(busTitle(i),juce::dontSendNotification);effects.setTooltip("Open this broadcast bus insert rack");sends.setTooltip("Adjust broadcast reverb and delay sends for this bus");sends.onClick=[this]{if(onSends)onSends(i,sends.getScreenBounds());};effects.onClick=[this]{if(onEffects)onEffects(i);};PulseTheme::style(title,10,true,pulse::look::c(0xff080c11));title.setJustificationType(juce::Justification::centred);gain.setSliderStyle(juce::Slider::LinearVertical);gain.setRange(-60,0,.1);gain.setTextValueSuffix(" dB");gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,64,18);gain.getProperties().set("pulseCompactFader",true);gain.setSkewFactorFromMidPoint(-12);gain.onValueChange=[this]{e.broadcastBusGain[i]=juce::Decibels::decibelsToGain((float)gain.getValue(),-60.f);};mute.setClickingTogglesState(true);solo.setClickingTogglesState(true);mute.onClick=[this]{e.broadcastBusMute[i]=mute.getToggleState();};solo.onClick=[this]{e.broadcastBusSolo[i]=solo.getToggleState();};}void refresh(){if(!gain.isMouseButtonDown())gain.setValue(juce::Decibels::gainToDecibels(e.broadcastBusGain[i].load(),-60.f),juce::dontSendNotification);mute.setToggleState(e.broadcastBusMute[i].load(),juce::dontSendNotification);solo.setToggleState(e.broadcastBusSolo[i].load(),juce::dontSendNotification);if(style==2||style==3)inserts.refresh();updateApprovedReadout();
   // Lean UI: only the meter repaints, and only when a segment changes.
   const auto area=meterArea();const int pitch=style==3?20:8;pulse::DisplaySignature m;m.integer(area.getHeight()).integer(PulseMeter::litSegments(area,e.broadcastBusL[i].load(),pitch)).integer(PulseMeter::litSegments(area,e.broadcastBusR[i].load(),pitch));meterGate.repaintIfChanged(*this,m,area);}
  // Approved UI Broadcast bus strip (style 3): approved geometry, M S; Sends opens the existing bus send controls.
  bool aIo=false,aIns=false,aSends=false,aFaders=true,aMeters=true;juce::Rectangle<int> aBar,aMeter;juce::Label aReadout,aRoute;
  void setApprovedSections(bool io,bool ins,bool snd,bool faders,bool meters){aIo=io;aIns=ins;aSends=snd;aFaders=faders;aMeters=meters;if(style==3){resized();repaint();}}
  void updateApprovedReadout(){if(style!=3||aReadout.isBeingEdited())return;const auto t=pulse::strip::approvedDb(gain.getValue(),gain.getMinimum());if(aReadout.getText()!=t)aReadout.setText(t,juce::dontSendNotification);}
  void resizedApproved(){effects.setVisible(false);sourceLine={};
   if(aReadout.getParentComponent()==nullptr){addChildComponent(aReadout);addChildComponent(aRoute);aReadout.setJustificationType(juce::Justification::centred);aReadout.setEditable(false,true,false);aReadout.setTooltip("Broadcast bus level. Double-click to type a value.");
    aReadout.onTextChange=[this]{const auto t=aReadout.getText();gain.setValue(t.trim().startsWithIgnoreCase("-inf")?gain.getMinimum():t.retainCharacters("+-0123456789.").getDoubleValue(),juce::sendNotificationSync);updateApprovedReadout();};
    aRoute.setJustificationType(juce::Justification::centred);aRoute.setText(juce::String::fromUTF8("\xe2\x86\x92 Program"),juce::dontSendNotification);}
   for(auto* b:{&mute,&solo}){b->getProperties().set("pulseApproved",true);b->setLookAndFeel(&juce::LookAndFeel::getDefaultLookAndFeel());}gain.getProperties().set("pulseApproved",true);gain.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   title.setFont(pulse::strip::nameFont());title.setColour(juce::Label::textColourId,PulseTheme::text);title.setJustificationType(juce::Justification::centred);
   aReadout.setFont(pulse::strip::readoutFont());aReadout.setColour(juce::Label::textColourId,PulseTheme::text.withAlpha(.82f));aRoute.setFont(PulseTheme::font(11.f));aRoute.setColour(juce::Label::textColourId,PulseTheme::muted);
   inserts.setVisible(aIns);aRoute.setVisible(aIo);gain.setVisible(aFaders);aReadout.setVisible(aFaders);sends.setButtonText("Sends");sends.setVisible(true);
   const auto a=pulse::strip::approvedLayout(getLocalBounds(),aIo,aIns?inserts.preferredHeight():0,false,aFaders,aMeters);approvedHeight=pulse::strip::approvedStripHeight(aIo,aIns?inserts.preferredHeight():0,false);
   title.setBounds(a.name);aBar=a.bar;aRoute.setBounds(a.io);inserts.setBounds(a.inserts);sends.setBounds(a.pan.withSizeKeepingCentre(std::min(a.pan.getWidth()+30,getWidth()-16),28));sends.getProperties().set("pulseApprovedPill",true);   // bus: no pan; the send controls take the pan row
   pulse::strip::placeApprovedButtons(a.buttons,{&mute,&solo});aReadout.setBounds(a.readout);gain.setBounds(a.fader);aMeter=a.meter;updateApprovedReadout();}
  void paintApproved(juce::Graphics& g){auto b=getLocalBounds().toFloat().reduced(.5f);g.setColour(PulseTheme::strip);g.fillRoundedRectangle(b,6.f);g.setColour(PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(b,6.f,1.f);
   g.setColour(PulseTheme::accent.withSaturation(.5f));g.fillRoundedRectangle(aBar.toFloat(),2.f);if(aMeters)PulseMeter::drawStereo(g,aMeter,e.broadcastBusL[i].load(),e.broadcastBusR[i].load(),20);}
  juce::Rectangle<int> meterArea()const{if(style==3)return aMeter;return style==2?pulse::strip::meterFor(gain.getBounds(),getWidth()):juce::Rectangle<int>{getWidth()-20,gain.getY()+5,15,std::max(1,gain.getHeight()-26)};}pulse::RepaintGate meterGate;
  void paintUnified(juce::Graphics& g){
   if(!PulseTheme::lowGraphics){pulse::chrome::panel(g,getLocalBounds().reduced(1),pulse::look::c(0xff2d3238),pulse::look::c(0xff1d2025),pulse::look::c(0xff0f1113),5.f);
    if(gain.getHeight()>40)pulse::chrome::well(g,juce::Rectangle<int>(gain.getX()-2,gain.getY()+4,getWidth()-gain.getX()-1,gain.getHeight()-26),pulse::look::c(0xff14171b),4.f);}
   else{g.setColour(pulse::look::c(0xff262a30));g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1),5);g.setColour(pulse::look::c(0xff373e46));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),5,1);}
   g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(getLocalBounds().reduced(3).toFloat().withHeight(3.f),1.f);
   auto line=sourceLine;pulse::strip::paintChip(g,line.removeFromLeft(19).toFloat().withSizeKeepingCentre(19.f,11.f),"BUS",pulse::strip::sourceKindColour(pulse::strip::SourceKind::Internal));
   g.setColour(pulse::look::c(0xff9aa6b2));g.setFont(PulseTheme::font(9.5f));g.drawFittedText(juce::String::fromUTF8("\xe2\x86\x92 Program"),line.withTrimmedLeft(3),juce::Justification::centredLeft,1,.7f);
   drawStereo(g,meterArea(),e.broadcastBusL[i].load(),e.broadcastBusR[i].load());
   if(automationState){auto badge=juce::Rectangle<int>(gain.getX(),sends.getBottom()+2,14,11);g.setColour(automationState=='W'?pulse::look::c(0xffd65b5b):automationState=='R'?PulseTheme::cyan:pulse::look::c(0xff4a525c));g.fillRoundedRectangle(badge.toFloat(),2);g.setColour(pulse::look::c(0xff080c11));g.setFont(8.5f);g.drawText(juce::String::charToString((juce::juce_wchar)automationState),badge,juce::Justification::centred);}}
  void paint(juce::Graphics& g)override{if(style==3){paintApproved(g);return;}if(style==2){paintUnified(g);return;}g.setColour(PulseTheme::panel);g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),5,1);g.setColour(PulseTheme::cyan);g.fillRoundedRectangle(title.getBounds().toFloat(),3);drawStereo(g,meterArea(),e.broadcastBusL[i].load(),e.broadcastBusR[i].load());if(automationState){auto badge=juce::Rectangle<int>(getWidth()-24,title.getBottom()+26,18,13);g.setColour(automationState=='W'?pulse::look::c(0xffd65b5b):automationState=='R'?PulseTheme::cyan:pulse::look::c(0xff4a525c));g.fillRoundedRectangle(badge.toFloat(),3);g.setColour(pulse::look::c(0xff080c11));g.setFont(9.f);g.drawText(juce::String::charToString((juce::juce_wchar)automationState),badge,juce::Justification::centred);}}void resized()override{
   if(style==3){resizedApproved();return;}
   inserts.setVisible(style==2);effects.setVisible(style!=2);sourceLine={};
   if(style==2){// PH12 unified strip: same rows and fader travel as the channel strips; the send levels sit in the pan row
    PulseTheme::style(title,11.5f,true,PulseTheme::text);title.setTooltip(title.getText()+" | stereo Broadcast bus, internal source | feeds the Program Master\nRight-click a channel for routing; FX opens the bus insert rack.");
    if(gain.getTextBoxWidth()!=50){pulse::strip::styleFader(gain);gain.setTextBoxStyle(juce::Slider::TextBoxBelow,false,50,pulse::strip::readoutHeight);}
    auto r=getLocalBounds().reduced(4);r.removeFromTop(pulse::strip::topPad);title.setBounds(r.removeFromTop(pulse::strip::nameHeight).reduced(2,0));r.removeFromTop(1);sourceLine=r.removeFromTop(pulse::strip::sourceHeight);r.removeFromTop(2);
    inserts.setBounds(r.removeFromTop(inserts.preferredHeight()));r.removeFromTop(2);sends.setButtonText("Sends");sends.setBounds(r.removeFromTop(pulse::strip::panHeight).reduced(4,6));r.removeFromTop(pulse::strip::panTextHeight);
    auto b=r.removeFromBottom(pulse::strip::buttonHeight);mute.setBounds(b.removeFromLeft(b.getWidth()/2).reduced(1));solo.setBounds(b.reduced(1));r.removeFromRight(pulse::strip::meterColumn);gain.setBounds(r);return;}
   PulseTheme::style(title,10,true,pulse::look::c(0xff080c11));sends.setButtonText("Snd");
   auto r=getLocalBounds().reduced(5);title.setBounds(r.removeFromTop(22));auto fx=r.removeFromTop(22);effects.setBounds(fx.removeFromLeft(fx.getWidth()/2).reduced(1));sends.setBounds(fx.reduced(1));auto b=r.removeFromBottom(24);mute.setBounds(b.removeFromLeft(b.getWidth()/2).reduced(1));solo.setBounds(b.reduced(1));r.removeFromRight(18);gain.setBounds(r);}};
 Engine& e;juce::Component* aiPanel=nullptr;juce::TextButton aiTab{"AI Mix"};EnterpriseCard route,loudness;juce::OwnedArray<BusRow> busRows;juce::TextButton inputsTab{"Inputs"},busesTab{"Buses"},addChannel{"+ Channel"},channelsMenu{"Channels"},patch{"Patch / I/O"},fxShortcut{"Broadcast FX"},browserToggle{"Browser"},consoleTab{"Console"},checksTab{"Metering & checks"},settingsTab{"Setup"};EmptyState emptyHint;juce::Label deviceLabel,deviceCaption,contextLabel,consoleHeading,selectedLabel,analysisLabel,flowLabel,masterTitle,outputLabel;bool busView=false,checks=false,setupVisible=false;int selectedIndex=0;juce::Rectangle<int> masterMeter,masterPanel,selectedPanel,analysisPanel,flowPanel,historyGraph;juce::Label meterHelp;std::array<float,120> loudnessHistory{};int historyWrite=0,historyCount=0,historyTick=0;MeterWidget output;juce::ComboBox outputPair;juce::StringArray outputNames;juce::Slider masterGain;juce::Label peakInfo;juce::TextButton masterMute{"Mute master"};float restoreGain=1.f;
 pulse::launch::CueLauncher* launcher=nullptr;juce::ComboBox mode,profile,slot;juce::TextButton save{"Save scene"},recall{"Recall scene"};
 juce::Label avDelayLabel;juce::Slider avDelay;
 juce::TextButton eqToggle{"EQ off"},eqFlat{"Flat"},returns{"FX returns"};std::array<juce::Label,pulse::BroadcastEq::bands> eqCaption;std::array<juce::Slider,pulse::BroadcastEq::bands> eqGain;
 juce::TextButton compToggle{"Comp off"};std::array<juce::Label,3> compCaption;std::array<juce::Slider,3> compControl;   /* broadcast bus compressor: low threshold, glue threshold, makeup */
 void pushCompressor(){e.setBroadcastDynamics(compToggle.getToggleState(),(float)compControl[0].getValue(),(float)compControl[1].getValue(),(float)compControl[2].getValue());}
 juce::Label note;juce::TextButton patchInputs{"Auto patch"},showLog{"Log"},exportLog{"Export log"};bool logVisible=false;juce::Component bank;juce::Viewport viewport;juce::OwnedArray<ChannelRow> rows;
 juce::TextEditor history;juce::StringArray changes;std::array<Snapshot,4> scenes;std::unique_ptr<juce::FileChooser> logChooser;int ticks=0,speechHold=0;
 juce::TextButton applySuggestion{"Apply suggestion"},undoSuggestion{"Undo"};
 juce::Label autoLimitsLabel;
 // Program Master strip and the lower dock (Outputs, Control Room, Processing, Signal flow, Diagnostics).
 BroadcastProgramMaster programMaster{e};BroadcastDock dock{e};
public:
 std::function<void()> onRecordProgram;   // set by the window: start or stop the processed-programme recording
 void setAiSummary(std::function<juce::String()> f){programMaster.aiSummary=std::move(f);}
 BroadcastProgramMaster& programMasterForTest(){return programMaster;}
 int fullyVisibleRowsForTest()const{const auto area=viewport.getViewArea();int n=0;for(auto* row:rows)if(row->isVisible()&&area.contains(row->getBounds()))++n;return n;}
 juce::Rectangle<int> rowFaderForTest(int i)const{return juce::isPositiveAndBelow(i,rows.size())?rows[i]->level.getBounds():juce::Rectangle<int>();}
 juce::Rectangle<int> rowMeterForTest(int i)const{return juce::isPositiveAndBelow(i,rows.size())?rows[i]->meterArea():juce::Rectangle<int>();}
 juce::Rectangle<int> busFaderForTest(int i)const{return juce::isPositiveAndBelow(i,busRows.size())?busRows[i]->gain.getBounds():juce::Rectangle<int>();}
 int programMasterWidthForTest()const{return programMaster.getWidth();}
 void expandProgramMasterForTest(bool x){setProposalStyles(stripStyle,stripWidthMode,masterStyle,x);}
 bool rowInsertsOpenForTest(int i)const{return juce::isPositiveAndBelow(i,rows.size())&&rows[i]->inserts.open;}
 void showBusesForTest(bool b){busView=b;resized();refresh();}
 int rowWidthForTest()const{for(auto* row:rows)if(row->isVisible())return row->getWidth();return 0;}
 int firstRowHeightForTest()const{for(auto* row:rows)if(row->isVisible())return row->getHeight();return 0;}
 BroadcastDock& dockForTest(){return dock;}
private:
 juce::ComboBox automationMode;juce::TextButton undoRides{"Undo rides"},clearAllAutomation{"Clear all automation"},editLanes{"Edit lanes..."};
 pulse::bcauto::RideJournal rideJournal;bool wasAuto=false;std::uint64_t automationShown=0;
 std::array<juce::Slider,2> autoLimits;
 bool mixingAdviceAvailable()const{
  return e.enabled.load()&&!e.deviceFault.load()&&!e.broadcastAlignmentFault.load()   // Phase 1: Broadcast processes without a feed switch or arming
      &&e.callbackDeadline.latestPermille.load()<900;
 }
 bool canUndoSelectedSuggestion()const{
  if(!juce::isPositiveAndBelow(selectedIndex,rows.size())||selectedIndex>=e.broadcastChannelCount())return false;
  const auto* row=rows[selectedIndex];
  const auto& track=e.broadcastChannel(selectedIndex);
  return row->identity==&track&&row->assistedUndo&&track.broadcastGain.load()==row->assistedUndo->second;
 }
 void undoSelectedSuggestion(){
  if(!canUndoSelectedSuggestion())return;
  auto* row=rows[selectedIndex];
  row->setAutomatic(row->assistedUndo->first);
  row->assistedUndo.reset();
  log("Undid a broadcast gain suggestion on "+nameAt(selectedIndex));
  refresh();
 }
 float suggestedGain(int index)const{
  if(!mixingAdviceAvailable()||mode.getSelectedId()!=2||!juce::isPositiveAndBelow(index,rows.size()))return 0.f;
  if(index>=e.broadcastChannelCount()||rows[index]->identity!=&e.broadcastChannel(index))return 0.f;
  const auto& track=e.broadcastChannel(index);
  if(track.broadcastMute.load()||track.broadcastLock.load()||track.broadcastInputPeak.load()<=.0032f)return 0.f;
  return rows[index]->suggestion.value_or(0.f);
 }
 void log(const juce::String& message){changes.add(juce::Time::getCurrentTime().formatted("%H:%M:%S")+"  "+message);while(changes.size()>100)changes.remove(0);
  if(logVisible&&isShowing())history.setText(changes.joinIntoString("\n"),false);}
 void persistAVDelay(){auto f=Engine::deviceSettingsFile().getSiblingFile("broadcast-delay.state");if(f.getParentDirectory().createDirectory().wasOk())f.replaceWithText(juce::String(e.broadcastDelayMs.load()));}
 static juce::File sceneFile(){return Engine::deviceSettingsFile().getSiblingFile("broadcast-scenes.xml");}
 SceneChannel captureSceneChannel(int i)const{
  const auto& c=e.broadcastChannel((size_t)i);SceneChannel v;
  v.gain=c.broadcastGain.load();v.pan=c.broadcastPan.load();v.mute=c.broadcastMute.load();v.lock=c.broadcastLock.load();v.solo=c.broadcastSolo.load()?1:0;
  v.source=c.source.load();v.rightSource=c.rightSource.load();v.broadcastSource=c.broadcastSource.load();
  v.broadcastRightSource=c.broadcastRightSource.load();v.broadcastBus=c.broadcastBus.load();
  if(e.isIndependentBroadcast(i)){
   v.reverb=c.broadcastReverbSend.load();
   v.delay=c.broadcastDelaySend.load();
  }
  v.name=nameAt(i);
  return v;
 }
 bool sceneMatchesCurrentLayout(const Snapshot& s)const{
  const int first=s.dedicatedOnly?e.channelCount():0;
  const int count=e.broadcastChannelCount()-first;
  if(!s.saved||s.channels.empty()||s.channels.size()!=(size_t)count)return false;
  for(int i=0;i<count;++i){const auto current=captureSceneChannel(first+i);const auto& saved=s.channels[(size_t)i];
   if(saved.name!=current.name||saved.source!=current.source||saved.rightSource!=current.rightSource||
      saved.broadcastSource!=current.broadcastSource||saved.broadcastRightSource!=current.broadcastRightSource||
      saved.broadcastBus!=current.broadcastBus)return false;
  }
  return true;
 }
 bool persistScenes()const{
  juce::XmlElement doc("PulseBroadcastScenes");doc.setAttribute("version",1);
  for(size_t i=0;i<scenes.size();++i){const auto& s=scenes[i];if(!s.saved)continue;
   auto* scene=doc.createNewChildElement("Scene");scene->setAttribute("slot",(int)i+1);
   scene->setAttribute("mode",s.mode);scene->setAttribute("profile",s.profile);
   scene->setAttribute("channels",(int)s.channels.size());
   scene->setAttribute("dedicatedOnly",s.dedicatedOnly);
   if(s.hasMixSettings){
    scene->setAttribute("masterGain",(double)s.masterGain);
    scene->setAttribute("reverbReturn",(double)s.reverbReturn);
    scene->setAttribute("delayReturn",(double)s.delayReturn);
    for(int b=0;b<B;++b){
     const auto suffix=juce::String(b);
     const auto& bus=s.buses[b];
     scene->setAttribute("busGain"+suffix,(double)bus.gain);
     scene->setAttribute("busReverb"+suffix,(double)bus.reverb);
     scene->setAttribute("busDelay"+suffix,(double)bus.delay);
     scene->setAttribute("busMute"+suffix,bus.mute);
     scene->setAttribute("busSolo"+suffix,bus.solo);
    }
   }
   for(const auto& c:s.channels){auto* node=scene->createNewChildElement("Channel");
    node->setAttribute("gain",(double)c.gain);node->setAttribute("pan",(double)c.pan);
    if(c.reverb>=0.f)node->setAttribute("reverbSend",(double)c.reverb);
    if(c.delay>=0.f)node->setAttribute("delaySend",(double)c.delay);
    node->setAttribute("mute",(int)c.mute);node->setAttribute("lock",(int)c.lock);node->setAttribute("solo",c.solo);
    pulse::src::writeAttribute(*node,"source",c.source,0);pulse::src::writeAttribute(*node,"rightSource",c.rightSource,0);   /* P3A-01 */
    pulse::src::writeAttribute(*node,"broadcastSource",c.broadcastSource,0);pulse::src::writeAttribute(*node,"broadcastRightSource",c.broadcastRightSource,0);
    node->setAttribute("broadcastBus",c.broadcastBus);node->setAttribute("name",c.name);
   }
  }
  const auto file=sceneFile();if(file.getParentDirectory().createDirectory().failed())return false;
  juce::TemporaryFile temp(file);
  return temp.getFile().replaceWithText(doc.toString())&&temp.overwriteTargetFileWithTemporary();
 }
 void loadPersistedScenes(){
  const auto file=sceneFile();if(!file.existsAsFile())return;
  if(file.getSize()>1024*1024){log("Saved broadcast scenes ignored: file too large");return;}
  const auto doc=juce::parseXML(file);
  if(!doc||!doc->hasTagName("PulseBroadcastScenes")||doc->getIntAttribute("version")!=1){log("Saved broadcast scenes ignored: invalid format");return;}
  std::array<Snapshot,4> restored{};int loaded=0;
  for(auto* node=doc->getFirstChildElement();node;node=node->getNextElement()){
   if(!node->hasTagName("Scene"))continue;
   const int id=node->getIntAttribute("slot",0),count=node->getIntAttribute("channels",-1);
   if(id<1||id>4||count<1||count>4096||node->getNumChildElements()!=count)continue;
   Snapshot s;s.mode=node->getIntAttribute("mode",0);s.profile=node->getIntAttribute("profile",0);
   if(s.mode<1||s.mode>4||s.profile<1||s.profile>4)continue;
   s.dedicatedOnly=node->getBoolAttribute("dedicatedOnly",false);
   s.hasMixSettings=node->hasAttribute("masterGain");
   if(s.hasMixSettings){
    auto readLevel=[node](const juce::String& attr,float fallback){
     const double value=node->getDoubleAttribute(attr,fallback);
     return std::isfinite(value)?(float)juce::jlimit(0.0,1.0,value):fallback;
    };
    s.masterGain=readLevel("masterGain",.25f);
    s.reverbReturn=readLevel("reverbReturn",.25f);
    s.delayReturn=readLevel("delayReturn",.25f);
    for(int b=0;b<B;++b){
     const auto suffix=juce::String(b);
     auto& bus=s.buses[b];
     bus.gain=readLevel("busGain"+suffix,1.f);
     bus.reverb=readLevel("busReverb"+suffix,0.f);
     bus.delay=readLevel("busDelay"+suffix,0.f);
     bus.mute=node->getBoolAttribute("busMute"+suffix,false);
     bus.solo=node->getBoolAttribute("busSolo"+suffix,false);
    }
   }
   bool valid=true;
   for(auto* channel=node->getFirstChildElement();channel;channel=channel->getNextElement()){
    if(!channel->hasTagName("Channel")){valid=false;break;}
    SceneChannel c;c.gain=(float)channel->getDoubleAttribute("gain",-1.0);
    c.pan=(float)channel->getDoubleAttribute("pan",-2.0);
    c.reverb=(float)channel->getDoubleAttribute("reverbSend",-1.0);
    c.delay=(float)channel->getDoubleAttribute("delaySend",-1.0);
    const auto validSend=[](float value){return value==-1.f||(std::isfinite(value)&&value>=0.f&&value<=1.f);};
    if(!validSend(c.reverb)||!validSend(c.delay)){valid=false;break;}
    const int muted=channel->getIntAttribute("mute",-1),locked=channel->getIntAttribute("lock",-1);
    if(!std::isfinite(c.gain)||c.gain<0.f||c.gain>1.5f||!std::isfinite(c.pan)||c.pan< -1.f||c.pan>1.f||
       (muted!=0&&muted!=1)||(locked!=0&&locked!=1)){valid=false;break;}
    c.mute=muted!=0;c.lock=locked!=0;c.solo=channel->getIntAttribute("solo",-1);if(c.solo< -1||c.solo>1){valid=false;break;}
    c.source=channel->getIntAttribute("source",-9999);c.rightSource=channel->getIntAttribute("rightSource",-9999);
    c.broadcastSource=channel->getIntAttribute("broadcastSource",-9999);
    c.broadcastRightSource=channel->getIntAttribute("broadcastRightSource",-9999);
    {const bool present=c.source>=-1&&c.rightSource>=-1&&c.broadcastSource>=-2&&c.broadcastRightSource>=-1;   /* P3A-01: typed ids win; legacy 256..271 = instrument */
     if(present){c.source=pulse::src::readAttribute(*channel,"source",0,-1);c.rightSource=pulse::src::readAttribute(*channel,"rightSource",0,-1);
      c.broadcastSource=pulse::src::readAttribute(*channel,"broadcastSource",0,-2,true);c.broadcastRightSource=pulse::src::readAttribute(*channel,"broadcastRightSource",0,-1);}}
    c.broadcastBus=channel->getIntAttribute("broadcastBus",-9999);
    if(c.source< -1||c.rightSource< -1||c.broadcastSource< -2||c.broadcastRightSource< -1||
       c.source>=pulse::src::resolvedInputs||c.rightSource>=pulse::src::resolvedInputs||c.broadcastSource>=pulse::src::resolvedInputs||c.broadcastRightSource>=pulse::src::resolvedInputs||
       c.broadcastBus<0||c.broadcastBus>=B){valid=false;break;}
    c.name=channel->getStringAttribute("name");s.channels.push_back(std::move(c));
   }
   if(!valid||s.channels.size()!=(size_t)count)continue;
   s.saved=true;if(!restored[(size_t)(id-1)].saved)++loaded;
   restored[(size_t)(id-1)]=std::move(s);
  }
  scenes=std::move(restored);
  if(loaded)log("Loaded "+juce::String(loaded)+" saved broadcast scene(s); recall is manual");
 }
 std::vector<int> shownOrder;
 // PH12 proposals for owner approval (request "Broadcast Mixer Professional Interface Correction"). 0 = approved
 // design, which stays the default until the owner picks: strip 1 = refined strip; width 0/1/2 = compact/standard/
 // expanded; master 1/2/3 = Program Master layouts A/B/C, expanded = full controls.
 int stripStyle=3,stripWidthMode=0,masterStyle=4;   // approved UI: strip 3 (design/approved-ui/broadcast-mixer.png); was 2 (PH12 unified)
 bool masterExpanded=false;bool insertsOpen=true;   // PH12 unified mixer: strip 2 = Main strip geometry (default)
   // owner approved Program Master A (2026-12-12)
public:
 std::function<void(bool)> onInsertsToggle;   // Main applies the insert block state to both mixers
 void setStripWidth(int m){stripWidthMode=juce::jlimit(0,2,m);resized();}
 int stripWidthForTest()const{return stripWidthMode;}
 void setInsertsOpen(bool o){insertsOpen=o;for(auto* row:rows){row->inserts.open=o;row->resized();row->repaint();}for(auto* row:busRows){row->inserts.open=o;row->resized();row->repaint();}resized();}
 void setProposalStyles(int strip,int width,int master,bool expanded){stripStyle=strip;stripWidthMode=juce::jlimit(0,2,width);masterStyle=master;masterExpanded=expanded;
  for(auto* row:rows){row->style=strip;row->resized();}for(auto* row:busRows){row->style=strip;row->resized();row->repaint();}programMaster.setLayoutStyle(master,expanded);resized();refresh();}
private:
 // Phase 12 channel management (row menu and Channels menu). Every action is live-safe: nothing here detaches the
 // callback, and nothing writes a Main Mixer parameter.
 void channelCommand(int i,int id){
  if(i<0||i>=e.broadcastChannelCount())return;const auto name=nameAt(i);
  if(id==-1){if(!juce::isPositiveAndBelow(i,rows.size()))return;auto& t=rows[i]->title;const auto wanted=t.getText().trim();
   if(wanted==name)return;
   if(!rows[i]->renameAllowed()){t.setText(name,juce::dontSendNotification);log("Name follows Main (name sync is on): unlink the channel or turn off name sync to rename it");return;}
   if(e.renameBroadcastChannel(i,wanted)){log("Renamed Broadcast channel to "+nameAt(i));syncAutomationLanes();}else t.setText(name,juce::dontSendNotification);
   refresh();return;}
  if(id==20){if(juce::isPositiveAndBelow(i,rows.size()))rows[i]->title.showEditor();return;}
  if(id==21){const int at=e.unlinkBroadcastChannel(i);log(at>=0?name+" unlinked from Main: now a Broadcast-only channel":"Unlink refused for "+name);if(at>=0)selectedIndex=at;}
  if(id==22&&e.broadcastLinked(i)){const bool on=!e.ch[i].broadcastSynced.load();e.setSelectiveSync(i,on);log(name+(on?" follows Main":" stopped following Main"));}
  if(id==23||id==24){const auto order=e.broadcastRows();const auto it=std::find(order.begin(),order.end(),i);if(it!=order.end()){const int from=(int)(it-order.begin()),to=from+(id==23?-1:1);
    if(!e.moveBroadcastRow(from,to))log("Order follows Main for synced channels: turn off order sync to move "+name);else e.broadcastSync.managed=true;}}
  if(id==25){if(e.removeBroadcastChannel(i))log("Removed "+name+" from Broadcast"+(e.broadcastLinked(i)?" (Main channel unchanged)":""));}
  ensureRows();resized();refresh();}
 void showChannelsMenu(){
  using pulse::bcinv::Mode;auto& S=e.broadcastSync;juce::PopupMenu m,modes,settings,import,selective;
  m.addItem(1,"Add Broadcast channel");
  import.addItem(2,"All Main channels not yet in Broadcast");import.addSeparator();
  for(int k=0;k<e.channelCount()&&k<512;++k)import.addItem(1000+k,(channelName?channelName(k):"CH "+juce::String(k+1)),!e.mainRepresented(k));
  m.addSubMenu("Import from Mixer",import,e.channelCount()>0);
  for(int k=0;k<4;++k)modes.addItem(10+k,pulse::bcinv::modeName((Mode)k),true,S.mode==(Mode)k);
  m.addSubMenu("Channel Sync",modes);
  if(S.mode==Mode::Selective){for(int k=0;k<e.channelCount()&&k<512;++k)selective.addItem(3000+k,(channelName?channelName(k):"CH "+juce::String(k+1)),true,e.broadcastVisible(k)&&e.ch[k].broadcastSynced.load());m.addSubMenu("Selective sync",selective);}
  settings.addSectionHeader("Synchronized for synced channels");
  settings.addItem(20,"Names",true,S.names);settings.addItem(21,"Colours",true,S.colours);settings.addItem(22,"Order",true,S.order);settings.addItem(23,"Initial input assignment",true,S.inputs);
  settings.addSeparator();settings.addItem(24,"Keep Broadcast channel when its Main channel is deleted",true,S.keepOnMainDelete);
  settings.addSeparator();settings.addItem(25,"Never synchronized: faders, pan, mute/solo, EQ/dynamics, inserts, sends, buses, automation, AI Auto Mix, master, output routing",false,false);
  m.addSubMenu("Sync Settings",settings);
  m.addItem(30,"Sync now",S.mode==Mode::AutoSync);
  m.addSeparator();
  const bool sel=e.broadcastVisible(selectedIndex);const auto selName=sel?nameAt(selectedIndex):juce::String();
  m.addItem(40,"Unlink "+(sel?selName:juce::String("channel")),sel&&e.broadcastLinked(selectedIndex));
  m.addItem(41,"Remove "+(sel?selName:juce::String("channel"))+" from Broadcast",sel);
  juce::Component::SafePointer<BroadcastPage> self(this);
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&channelsMenu),[self](int id){if(!self||!id)return;self->channelsMenuResult(id);});}
 void channelsMenuResult(int id){
  using pulse::bcinv::Mode;auto& S=e.broadcastSync;
  if(id==1){addChannel.onClick();return;}
  if(id==2){const int n=e.importAllFromMixer(S.mode==Mode::AutoSync||S.mode==Mode::Selective);log(n?"Imported "+juce::String(n)+" Main channel(s) into Broadcast":"Nothing to import: every Main channel is already in Broadcast");}
  else if(id>=1000&&id<3000){const int n=e.importFromMixer({id-1000},S.mode==Mode::AutoSync||S.mode==Mode::Selective);log(n?"Imported "+(channelName?channelName(id-1000):juce::String("channel")):"Already in Broadcast: nothing imported");}
  else if(id>=10&&id<14){const int n=e.setBroadcastSyncMode((Mode)(id-10));log(juce::String("Channel Sync: ")+pulse::bcinv::modeName(S.mode)+(n?" ("+juce::String(n)+" channel(s) created)":""));}
  else if(id>=3000&&id<4000){const int k=id-3000;const bool on=!(e.broadcastVisible(k)&&e.ch[k].broadcastSynced.load());e.setSelectiveSync(k,on);}
  else if(id>=20&&id<=24){bool* flags[]={&S.names,&S.colours,&S.order,&S.inputs,&S.keepOnMainDelete};*flags[id-20]=!*flags[id-20];S.managed=true;}
  else if(id==30){const int n=e.syncBroadcastNow();log(n?"Sync created "+juce::String(n)+" channel(s)":"Broadcast is in sync with Main");}
  else if(id==40)channelCommand(selectedIndex,21);
  else if(id==41)channelCommand(selectedIndex,25);
  ensureRows();resized();refresh();}
 juce::String nameAt(int index)const{if(e.isIndependentBroadcast(index))return e.broadcastChannel(index).broadcastName;
  const auto& own=e.broadcastChannel(index).broadcastName;if(own.isNotEmpty()&&!(e.broadcastSyncedRow(index)&&e.broadcastSync.names))return own;
  return channelName?channelName(index):"CH "+juce::String(index+1);}
 // Lanes follow channels by name when the console changes (tracks added/removed).
 void syncAutomationLanes(){
  std::vector<std::string> names;for(int i=0;i<e.broadcastChannelCount();++i)names.push_back(nameAt(i).toStdString());
  auto& A=e.broadcastAutomation;bool same=A.size()==(int)names.size();
  for(int i=0;same&&i<A.size();++i)if(A.has(i)&&A.lane(i)->name!=names[(size_t)i])same=false;
  if(!same)A.reconcile(names);}
 std::vector<float> currentGains()const{std::vector<float> g;for(int i=0;i<e.broadcastChannelCount();++i)g.push_back(e.broadcastChannel(i).broadcastGain.load());return g;}
 // Timeline automation, once per tick (message thread). Read/Touch play lanes back while
 // the transport runs; Write records every channel, Touch records a channel while its
 // fader is held. Automatic riding leaves channels under automation alone.
 void automationStep(){
  using pulse::bcauto::Mode;e.syncAutomationTempo();auto& A=e.broadcastAutomation;const auto m=pulse::bcauto::modeFromInt(e.broadcastAutomationMode);
  const bool playing=e.transport.isPlaying();const double t=e.transport.getCurrentPosition();
  for(int i=0;i<rows.size()&&i<A.size()&&i<e.broadcastChannelCount();++i){
   auto* row=rows[i];auto& c=e.broadcastChannel(i);row->updateAiBadge();row->automationRead=false;
   const bool touching=row->level.isMouseButtonDown()||row->pan.isMouseButtonDown();   /* fader or pan held */
   const bool record=playing&&(m==Mode::Write||(m==Mode::Touch&&touching));
   row->automationWrite=record;row->hasLane=A.has(i);
   if(record){A.write(i,t,juce::Decibels::gainToDecibels(c.broadcastGain.load(),-60.f),c.broadcastMute.load(),c.broadcastPan.load(),nameAt(i).toStdString());row->hasLane=true;continue;}
   if(A.writing(i))A.endPass(i);
   if(!playing||m==Mode::Off||m==Mode::Write||touching||!A.has(i))continue;
   float db,pan;bool mute;if(!A.valueAt(i,t,db,mute,pan))continue;
   row->automationRead=true;
   if(std::abs(juce::Decibels::gainToDecibels(c.broadcastGain.load(),-60.f)-db)>.01f){const float g=juce::Decibels::decibelsToGain(db,-60.f);row->setAutomatic(g);row->anchor=g;}
   if(c.broadcastMute.load()!=mute){c.broadcastMute=mute;row->mute.setToggleState(mute,juce::dontSendNotification);}
   if(A.panAutomated(i)&&std::abs(c.broadcastPan.load()-pan)>.001f){c.broadcastPan=pan;row->pan.setValue(pan,juce::dontSendNotification);}   /* lanes without pan leave pan alone */
  }
  mixAutomationStep(m,playing,t);
  pulse::DisplaySignature sig;for(auto* row:rows)sig.flag(row->automationRead).flag(row->automationWrite).flag(row->hasLane);
  if(sig.value()!=automationShown){automationShown=sig.value();for(auto* row:rows)row->repaint();}
 }
 // Broadcast buses and the broadcast master: the same modes, on e.broadcastMixAutomation
 // (lane b = bus b, lane B = master). Touch records while that fader is held.
 std::array<bool,B+1> mixRead{},mixWrite{};
 void mixAutomationStep(pulse::bcauto::Mode m,bool playing,double t){
  using pulse::bcauto::Mode;auto& A=e.broadcastMixAutomation;if(A.size()!=B+1)A.resize(B+1);
  for(int lane=0;lane<=B;++lane){
   const bool master=lane==B;juce::Slider* fader=master?&masterGain:(lane<busRows.size()?&busRows[lane]->gain:nullptr);
   const bool touching=fader&&fader->isMouseButtonDown();
   const bool record=playing&&(m==Mode::Write||(m==Mode::Touch&&touching));
   const float gain=master?e.broadcastMasterGain.load():e.broadcastBusGain[(size_t)lane].load();const bool muted=master?gain<=0.f:e.broadcastBusMute[(size_t)lane].load();
   mixWrite[(size_t)lane]=record;mixRead[(size_t)lane]=false;
   if(record){A.write(lane,t,juce::Decibels::gainToDecibels(gain,-60.f),muted,master?std::string("Master"):"Bus "+std::to_string(lane+1));continue;}
   if(A.writing(lane))A.endPass(lane);
   if(!playing||m==Mode::Off||m==Mode::Write||touching||!A.has(lane))continue;
   float db;bool mute;if(!A.valueAt(lane,t,db,mute))continue;mixRead[(size_t)lane]=true;
   const float g=juce::Decibels::decibelsToGain(db,-60.f);
   if(master){const float target=mute?0.f:g;if(std::abs(e.broadcastMasterGain.load()-target)>1e-5f){e.broadcastMasterGain=target;masterGain.setValue(juce::Decibels::gainToDecibels(target,-60.f),juce::dontSendNotification);}}
   else{if(std::abs(e.broadcastBusGain[(size_t)lane].load()-g)>1e-5f){e.broadcastBusGain[(size_t)lane]=g;if(lane<busRows.size())busRows[lane]->gain.setValue(db,juce::dontSendNotification);}
    if(e.broadcastBusMute[(size_t)lane].load()!=mute){e.broadcastBusMute[(size_t)lane]=mute;if(lane<busRows.size())busRows[lane]->mute.setToggleState(mute,juce::dontSendNotification);}}
  }
  juce::String badge;for(int lane=0;lane<B;++lane)if(mixWrite[(size_t)lane]||mixRead[(size_t)lane]){badge="buses";break;}
  const juce::String masterState=mixWrite[(size_t)B]?"  [W]":mixRead[(size_t)B]?"  [R]":A.has(B)?"  [A]":"";
  if(!masterTitle.getText().endsWith(masterState)||(masterState.isEmpty()&&masterTitle.getText().endsWithChar(']'))){auto base=masterTitle.getText().upToFirstOccurrenceOf("  [",false,false);masterTitle.setText(base+masterState,juce::dontSendNotification);}
  for(int lane=0;lane<busRows.size()&&lane<B;++lane){auto* r=busRows[lane];const char state=mixWrite[(size_t)lane]?'W':mixRead[(size_t)lane]?'R':A.has(lane)?'A':0;if(r->automationState!=state){r->automationState=state;r->repaint();}}
 }
 // Opens the broadcast automation lane editor (channels, buses, master).
 std::unique_ptr<juce::DialogWindow> laneWindow;
 void openLaneEditor(int targetId,bool panLane=false){
  auto* editor=new AutomationLaneEditor(e,[this](int i){return nameAt(i);});editor->setSize(860,420);
  if(targetId>0)editor->selectTarget(targetId);editor->selectParameter(panLane);
  juce::DialogWindow::LaunchOptions o;o.content.setOwned(editor);o.dialogTitle="Broadcast automation lanes";o.dialogBackgroundColour=PulseTheme::bgPrimary;o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=true;
  laneWindow.reset(o.create());laneWindow->setVisible(true);
 }
 // Puts unlocked faders back to where they were before recent automatic rides and
 // switches to Manual so the rides do not resume. Locked (manually held) channels keep their level.
 bool undoRidesTo(double secondsAgo,double now=-1.0){
  if(now<0)now=juce::Time::getMillisecondCounterHiRes()/1000.0;const auto* g=rideJournal.at(now,secondsAgo);if(!g)return false;
  int restored=0,kept=0;
  for(int i=0;i<rows.size()&&i<(int)g->size()&&i<e.broadcastChannelCount();++i){auto& c=e.broadcastChannel(i);
   if(c.broadcastLock.load()){++kept;continue;}
   if(std::abs(c.broadcastGain.load()-(*g)[(size_t)i])<1e-6f)continue;
   rows[i]->setAutomatic((*g)[(size_t)i]);rows[i]->anchor=(*g)[(size_t)i];rows[i]->assistedUndo.reset();++restored;}
  mode.setSelectedId(1,juce::sendNotificationSync);
  log("Undid automatic rides ("+juce::String(secondsAgo<0?juce::String("before automatic mixing"):juce::String((int)secondsAgo)+" s ago")+"): "+juce::String(restored)+" channel(s) restored"+(kept?", "+juce::String(kept)+" locked channel(s) kept":juce::String())+"; mode set to Manual");
  refresh();return true;}
 void showUndoRidesMenu(){
  const double now=juce::Time::getMillisecondCounterHiRes()/1000.0;juce::PopupMenu m;
  const std::array<std::pair<double,const char*>,4> options{{{10.0,"Back to 10 seconds ago"},{30.0,"Back to 30 seconds ago"},{120.0,"Back to 2 minutes ago"},{-1.0,"Back to before automatic mixing started"}}};
  for(int k=0;k<4;++k)m.addItem(k+1,options[(size_t)k].second,rideJournal.reaches(now,options[(size_t)k].first));
  juce::Component::SafePointer<BroadcastPage> self(this);
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&undoRides),[self,options](int id){if(self&&id>0)self->undoRidesTo(options[(size_t)id-1].first);});}
 void ensureRows(){
  bool unchanged=rows.size()==e.broadcastChannelCount();
  if(unchanged)for(int i=0;i<rows.size();++i)if(rows[i]->identity!=&e.broadcastChannel(i)){unchanged=false;break;}
  if(unchanged){if(e.broadcastAutomation.size()!=rows.size())syncAutomationLanes();return;}
  rows.clear(true);
  for(int i=0;i<e.broadcastChannelCount();++i){auto* row=rows.add(new ChannelRow(e,mode,i,[this](const juce::String& text){log(text);}));row->onAiMenu=[this](int k){if(onAiMenu)onAiMenu(k);};bank.addAndMakeVisible(row);row->style=stripStyle;row->inserts.open=insertsOpen;row->aIo=bSecIo;row->aIns=bSecInserts;row->aSends=bSecSends;row->aFaders=bSecFaders;row->aMeters=bSecMeters;row->onInsertsToggle=[this](bool o){if(onInsertsToggle)onInsertsToggle(o);else setInsertsOpen(o);};row->title.setText(nameAt(i),juce::dontSendNotification);row->onSelect=[this](int i){selectedIndex=i;refresh();};row->onEffects=[this](int i){if(e.isIndependentBroadcast(i)&&onTrackEffects)onTrackEffects(i-e.channelCount());};row->onSends=[this](int i,juce::Rectangle<int> anchor){openTrackSendLevels(i,anchor);};row->onRemove=[this](int i){channelCommand(i,25);};row->onCommand=[this](int i,int id){channelCommand(i,id);};row->onClearAutomation=[this](int i){e.broadcastAutomation.clear(i);log("Cleared broadcast automation on "+nameAt(i));};row->onEditAutomation=[this](int i){openLaneEditor(i+1);};}syncAutomationLanes();selectedIndex=juce::jlimit(0,std::max(0,rows.size()-1),selectedIndex);resized();}
 Snapshot captureSnapshot()const{
  Snapshot s;s.mode=mode.getSelectedId();s.profile=profile.getSelectedId();
  s.dedicatedOnly=e.independentBroadcast.size()>0;
  const int first=s.dedicatedOnly?e.channelCount():0;
  for(int i=first;i<e.broadcastChannelCount();++i){
   auto c=captureSceneChannel(i);
   if(!std::isfinite(c.gain)||!std::isfinite(c.pan))return {};
   s.channels.push_back(std::move(c));
  }
  if(s.channels.empty())return {};
  s.hasMixSettings=true;
  s.masterGain=e.broadcastMasterGain.load();
  s.reverbReturn=e.broadcastSends.reverbReturn.load();
  s.delayReturn=e.broadcastSends.delayReturn.load();
  for(int b=0;b<B;++b)
   s.buses[b]={e.broadcastBusGain[b].load(),e.broadcastSends.reverbSend[b].load(),
               e.broadcastSends.delaySend[b].load(),e.broadcastBusMute[b].load(),e.broadcastBusSolo[b].load()};
  s.saved=true;
  return s;
 }
 void saveScene(){
  auto s=captureSnapshot();
  if(!s.saved){log("Cannot save an empty or invalid broadcast scene");return;}
  scenes[(size_t)std::clamp(slot.getSelectedId()-1,0,3)]=std::move(s);
  log("Broadcast scene "+juce::String(slot.getSelectedId())+(persistScenes()?" saved to disk":" saved in memory only; disk write failed"));}
 bool applySnapshot(const Snapshot& s){++e.broadcastRecalls;
  if(!sceneMatchesCurrentLayout(s))return false;
  ensureRows();
  mode.setSelectedId(s.mode,juce::dontSendNotification);profile.setSelectedId(s.profile,juce::dontSendNotification);
  const int first=s.dedicatedOnly?e.channelCount():0;
  for(int i=first;i<e.broadcastChannelCount();++i){auto& c=e.broadcastChannel(i);const auto& saved=s.channels[(size_t)(i-first)];
   c.broadcastGain=saved.gain;c.broadcastPan=saved.pan;c.broadcastMute=saved.mute;c.broadcastLock=saved.lock;if(saved.solo>=0)c.broadcastSolo=saved.solo!=0;
   if(e.isIndependentBroadcast(i)){
    if(saved.reverb>=0.f)c.broadcastReverbSend=saved.reverb;
    if(saved.delay>=0.f)c.broadcastDelaySend=saved.delay;
   }
   rows[i]->assistedUndo.reset();
   rows[i]->anchor=saved.gain;rows[i]->manualHold=false;rows[i]->suggestion.reset();rows[i]->refresh();}
  if(s.hasMixSettings){
   e.broadcastMasterGain=s.masterGain;
   e.broadcastSends.reverbReturn=s.reverbReturn;
   e.broadcastSends.delayReturn=s.delayReturn;
   for(int b=0;b<B;++b){
    const auto& bus=s.buses[b];
    e.broadcastBusGain[b]=bus.gain;
    e.broadcastBusMute[b]=bus.mute;
    e.broadcastBusSolo[b]=bus.solo;
    e.broadcastSends.reverbSend[b]=bus.reverb;
    e.broadcastSends.delaySend[b]=bus.delay;
   }
  }
  resized();
  return true;
 }
 void recallSlot(int index){
  const auto& s=scenes[(size_t)std::clamp(index,0,3)];
  if(!applySnapshot(s)){log("Scene unavailable: names, input patches or bus routes changed");return;}
  log("Recalled scene "+juce::String(index+1)+" (routing and arming unchanged)");}
 // While the transport plays, recall lands on the next beat/bar/section boundary
 // chosen in Setlist or the Arrangement marker menu. Shift-click recalls now.
 void recallScene(){
  const int index=std::clamp(slot.getSelectedId()-1,0,3);
  if(launcher&&!juce::ModifierKeys::currentModifiers.isShiftDown()){
   juce::Component::SafePointer<BroadcastPage> self(this);
   if(launcher->launch({"Scene "+juce::String(index+1),-1.0,-1.0,[self,index]{if(self)self->recallSlot(index);}})){
    log("Scene "+juce::String(index+1)+" queued: "+launcher->pendingText());return;}
   return;}
  recallSlot(index);}
public:
 std::function<void()> onPatch,onBrowser,onEffects;std::function<void(int)> onAiMenu;
 std::function<void(int)> onBusEffects,onTrackEffects;std::function<juce::String(int)> channelName;
 void setLauncher(pulse::launch::CueLauncher* l){launcher=l;}
 void showSetupForCapture(bool on){setupVisible=on;settingsTab.setToggleState(on,juce::dontSendNotification);settingsTab.setButtonText(on?"Hide setup":"Setup");resized();refresh();}
 // Tests drive the compressor through the same controls an operator uses.
 void setCompressorForTest(bool on,float lowDb,float glueDb,float makeupDb){compControl[0].setValue(lowDb,juce::sendNotificationSync);compControl[1].setValue(glueDb,juce::sendNotificationSync);compControl[2].setValue(makeupDb,juce::sendNotificationSync);compToggle.setToggleState(on,juce::dontSendNotification);compToggle.onClick();}
 bool compressorShownForTest(float& lowDb)const{lowDb=(float)compControl[0].getValue();return compToggle.getToggleState();}
 void tickForTest(){tick();}
 bool legacyRiding()const{return mode.getSelectedId()==3||mode.getSelectedId()==4;}   /* Autonomous / Hybrid move the broadcast faders */
 // AI Mix Assistant panel (owned by the window), shown under the console when "AI Mix" is on.
 void setAiPanel(juce::Component* p){aiPanel=p;if(p){addChildComponent(p);addAndMakeVisible(aiTab);aiTab.setClickingTogglesState(true);aiTab.setTooltip("AI Mix Assistant for the broadcast mix");aiTab.onClick=[this]{resized();};}}
 void showAiPanelForTest(bool on){aiTab.setToggleState(on,juce::dontSendNotification);resized();}
 void captureSceneForTest(int i){scenes[(size_t)std::clamp(i,0,3)]=captureSnapshot();scenes[(size_t)std::clamp(i,0,3)].saved=true;}
 void recallSceneForTest(int i){recallSlot(i);}
 void setModeForTest(int id){mode.setSelectedId(id,juce::sendNotificationSync);}
 bool undoRidesForTest(double secondsAgo,double now){return undoRidesTo(secondsAgo,now);}
 void touchJournalForTest(double now,bool start){if(start)rideJournal.markStart(now,currentGains());else rideJournal.record(now,currentGains());}
 bool rowReadsAutomation(int i)const{return juce::isPositiveAndBelow(i,rows.size())&&rows[i]->automationRead;}
 bool exerciseAddTrack(){
  const int house=e.channelCount(),tracks=e.broadcastChannelCount();
  addChannel.onClick();
  if(e.channelCount()!=house||e.broadcastChannelCount()!=tracks+1
     ||e.broadcastChannel(tracks).broadcastMute.load())return false;   // new Broadcast channels start unmuted (Phase 1 corrective)
  if(rows.size()!=e.broadcastChannelCount())return false;
  if(stripStyle==2){// PH12 unified strip: Main strip width, a long fader, the source / bus line, its own insert block, M S L, no Select button
   auto* row=rows[tracks];row->refresh();
   if(row->getWidth()!=pulse::strip::pitchFor(stripWidthMode)-pulse::strip::gap||row->level.getHeight()<125||!row->routeLine.isVisible()||row->routeLine.getWidth()<40||row->routeLine.getText().isEmpty())return false;
   if(!row->inserts.isVisible()||row->inserts.rack==nullptr||row->inserts.unavailable.isNotEmpty()||row->edit.isVisible()||row->input.isVisible())return false;
   if(row->mute.getButtonText()!="M"||row->solo.getButtonText()!="S"||row->lock.getButtonText()!="L")return false;
   for(auto* control:std::array<juce::TextButton*,3>{&row->mute,&row->solo,&row->lock})if(control->getWidth()<20||control->getHeight()<19||!row->getLocalBounds().contains(control->getBounds()))return false;
   if(row->mute.getY()!=row->solo.getY()||row->solo.getY()!=row->lock.getY())return false;
  }else if(stripStyle==3){// approved strip (design/approved-ui/broadcast-mixer.png): fitted width, readout, M S L in one row
   auto* row=rows[tracks];row->refresh();
   if(row->getWidth()<pulse::strip::pitchFor(0)-pulse::strip::gap||!row->aReadout.isVisible()||row->aReadout.getText().isEmpty())return false;
   if(row->mute.getButtonText()!="M"||row->solo.getButtonText()!="S"||row->lock.getButtonText()!="L")return false;
   for(auto* control:std::array<juce::TextButton*,3>{&row->mute,&row->solo,&row->lock})if(control->getWidth()<20||control->getHeight()<19||!row->getLocalBounds().contains(control->getBounds()))return false;
   if(row->mute.getY()!=row->solo.getY()||row->solo.getY()!=row->lock.getY())return false;
  }else{
   auto* row=rows[tracks];
   if(row->mute.getButtonText()!="Mute"||row->solo.getButtonText()!="Solo"||row->lock.getButtonText()!="Lock"||row->edit.getButtonText()!="Select"||row->effects.getButtonText()!="Inserts")return false;
   const auto controls=std::array<juce::TextButton*,5>{&row->mute,&row->solo,&row->lock,&row->edit,&row->effects};
   for(auto* control:controls)if(control->getWidth()<33||control->getHeight()<22||!row->getLocalBounds().contains(control->getBounds()))return false;
   if(row->mute.getY()!=row->solo.getY()||row->solo.getY()!=row->lock.getY()||row->edit.getY()!=row->effects.getY())return false;
  }
  e.broadcastChannel(tracks).broadcastGain=.5f;
  e.broadcastChannel(tracks).broadcastDelaySend=.25f;
  e.broadcastSends.delaySend[3]=.5f;
  const auto snapshot=captureSnapshot();
  if(!snapshot.saved||!snapshot.dedicatedOnly||!e.addChannel())return false;
  e.ch[house].gain=.75f;
  e.broadcastChannel(tracks+1).broadcastGain=0.f;
  e.broadcastChannel(tracks+1).broadcastDelaySend=0.f;
  e.broadcastSends.delaySend[3]=0.f;
  if(!applySnapshot(snapshot)||e.broadcastChannel(tracks+1).broadcastGain.load()!=.5f
     ||e.broadcastChannel(tracks+1).broadcastDelaySend.load()!=.25f
     ||e.broadcastSends.delaySend[3].load()!=.5f||e.ch[house].gain.load()!=.75f
     )return false;
  selectedIndex=tracks+1;
  auto& track=e.broadcastChannel(selectedIndex);
  track.broadcastInputPeak=.2f;track.broadcastMute=false;
  e.broadcastAvailable=true;e.enabled=true;
  mode.setSelectedId(2,juce::dontSendNotification);
  e.broadcastAutoCutDb=e.broadcastAutoBoostDb=0.f;
  tick();
  if(suggestedGain(selectedIndex)!=0.f)return false;
  autoLimits[1].setValue(1.,juce::sendNotificationSync);
  tick();
  const float recommendation=suggestedGain(selectedIndex);
  const bool unchanged=track.broadcastGain.load()==.5f;
  applySuggestion.onClick();
  const bool applied=track.broadcastGain.load()==recommendation;
  undoSuggestion.onClick();
  const bool undone=track.broadcastGain.load()==.5f;
  e.enabled=false;
  return unchanged&&std::abs(recommendation-.5f*pulse::AutoMixControl::gainForDb(1.f))<.0001f&&applied&&undone
       &&e.ch[house].gain.load()==.75f;
 }
 explicit BroadcastPage(Engine& engine):e(engine){setOpaque(true);
  addAndMakeVisible(programMaster);addAndMakeVisible(dock);dock.toBack();   // the page's EQ / compressor controls sit on top of the Processing section
  programMaster.setLayoutStyle(masterStyle,masterExpanded);programMaster.onExpand=[this]{setProposalStyles(stripStyle,stripWidthMode,masterStyle,!masterExpanded);};programMaster.onRack=[this]{if(onEffects)onEffects();};
  programMaster.onProcessing=[this]{if(stripStyle==3&&!bAnalysis){bAnalysis=true;resized();}dock.show(BroadcastDock::processing);};
  programMaster.onOutputs=[this]{if(stripStyle==3&&!bAnalysis){bAnalysis=true;resized();}dock.show(BroadcastDock::outputs);};
  programMaster.onRecord=[this]{if(onRecordProgram)onRecordProgram();};
  dock.onRack=[this]{if(onEffects)onEffects();};dock.onLayoutChange=[this]{resized();repaint();};
  dock.processingReadout=[this]{return juce::String("Compressor: ")+(!e.broadcastDynamicsEnabled.load()?juce::String("off"):"low "+(compLowHoldDb<.05f?juce::String("0.0"):"-"+juce::String(compLowHoldDb,1))+" / glue "+(compGlueHoldDb<.05f?juce::String("0.0"):"-"+juce::String(compGlueHoldDb,1))+" dB");};
  auto channelName=[this](int i){return i>=0&&i<rows.size()?rows[i]->title.getText():"Channel "+juce::String(i+1);};
  auto busName=[](int b){return busTitle(b);};
  dock.monitorPanel().channelName=channelName;dock.monitorPanel().busName=busName;
  dock.flowInspector().channelName=channelName;dock.flowInspector().busName=busName;dock.flowInspector().selected=[this]{return selectedIndex;};
  addChildComponent(applySuggestion);addChildComponent(undoSuggestion);
  undoSuggestion.setTooltip("Undo the last applied suggestion on the selected broadcast track");
  undoSuggestion.onClick=[this]{undoSelectedSuggestion();};
  addChildComponent(undoRides);undoRides.setTooltip("Put faders back to where they were before recent automatic rides (locked channels keep their level) and switch to Manual");undoRides.onClick=[this]{showUndoRidesMenu();};
  addAndMakeVisible(automationMode);for(int k=0;k<pulse::bcauto::modeCount;++k)automationMode.addItem(juce::String("Auto: ")+pulse::bcauto::modeName(pulse::bcauto::modeFromInt(k)),k+1);
  automationMode.setTooltip("Broadcast timeline automation while the transport plays. Read plays lanes back; Touch records a channel while you hold its fader; Write records every channel. Covers channel gain, mute and pan, the broadcast buses and the broadcast master. Right-click a channel, or use Edit lanes, to edit points.");
  automationMode.onChange=[this]{const int v=automationMode.getSelectedId()-1;if(v<0||v==e.broadcastAutomationMode)return;e.broadcastAutomation.endAllPasses();e.broadcastMixAutomation.endAllPasses();e.broadcastAutomationMode=v;log(juce::String("Broadcast automation: ")+pulse::bcauto::modeName(pulse::bcauto::modeFromInt(v)));};
  addChildComponent(editLanes);editLanes.setTooltip("Edit broadcast automation points: channel gain and pan, buses, master");editLanes.onClick=[this]{openLaneEditor(selectedIndex+1);};
  addChildComponent(clearAllAutomation);clearAllAutomation.setTooltip("Remove every broadcast automation lane");clearAllAutomation.onClick=[this]{if(e.broadcastAutomation.pointCount()==0&&e.broadcastMixAutomation.pointCount()==0)return;e.broadcastAutomation.clearAll();e.broadcastMixAutomation.clearAll();log("Cleared all broadcast automation");};
  addChildComponent(autoLimitsLabel);
  autoLimitsLabel.setText("Auto mix limits",juce::dontSendNotification);
  for(int i=0;i<2;++i){
   auto& slider=autoLimits[(size_t)i];
   addChildComponent(slider);
   slider.setRange(0.,i==0?12.:6.,.5);
   slider.setSliderStyle(juce::Slider::LinearHorizontal);
   slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,49,22);
   slider.setTextValueSuffix(" dB");
   slider.setTitle(i==0?"Maximum automatic cut":"Maximum automatic boost");
   slider.setTooltip(slider.getTitle()+" relative to the manual fader level");
   slider.onValueChange=[this,i]{
    (i==0?e.broadcastAutoCutDb:e.broadcastAutoBoostDb)=(float)autoLimits[(size_t)i].getValue();
    for(auto* row:rows)row->suggestion.reset();
    refresh();
   };
  }
  applySuggestion.setTooltip("Apply the selected track's measured gain suggestion to Broadcast only");
  applySuggestion.onClick=[this]{
   const float target=suggestedGain(selectedIndex);
   if(target<=0.f)return;
   auto* row=rows[selectedIndex];
   row->assistedUndo=std::make_pair(e.broadcastChannel(selectedIndex).broadcastGain.load(),target);
   row->setAutomatic(target);
   rows[selectedIndex]->suggestion.reset();
   log("Applied a broadcast gain suggestion to "+nameAt(selectedIndex));
   refresh();
  };
  for(auto* c:std::array<juce::Component*,10>{&route,&loudness,&output,&mode,&profile,&slot,&save,&recall,&avDelayLabel,&avDelay})addAndMakeVisible(c);
  addAndMakeVisible(channelsMenu);for(auto* c:std::array<juce::Component*,14>{&inputsTab,&busesTab,&addChannel,&patch,&fxShortcut,&browserToggle,&consoleTab,&checksTab,&deviceLabel,&selectedLabel,&analysisLabel,&flowLabel,&masterTitle,&outputLabel})addAndMakeVisible(c);
  for(auto* c:std::array<juce::Component*,4>{&deviceCaption,&contextLabel,&consoleHeading,&settingsTab})addAndMakeVisible(c);
  for(auto* l:{&deviceLabel,&selectedLabel,&analysisLabel,&flowLabel,&masterTitle,&outputLabel})PulseTheme::style(*l,11,false);
  PulseTheme::style(contextLabel,9,true,PulseTheme::muted);PulseTheme::style(deviceCaption,10,false,PulseTheme::muted);PulseTheme::style(consoleHeading,11,true);
  contextLabel.setText("BROADCAST / INDEPENDENT MIX",juce::dontSendNotification);deviceCaption.setText("INPUT DEVICE",juce::dontSendNotification);
  for(auto* l:{&selectedLabel,&analysisLabel,&flowLabel})l->setJustificationType(juce::Justification::topLeft);
  masterTitle.setText("BROADCAST MASTER - STEREO",juce::dontSendNotification);outputLabel.setText("HARDWARE OUT L / R",juce::dontSendNotification);
  avDelayLabel.setText("A/V sync: delay broadcast audio",juce::dontSendNotification);PulseTheme::style(avDelayLabel,11,false,PulseTheme::muted);
  avDelay.setSliderStyle(juce::Slider::LinearHorizontal);avDelay.setRange(0,Engine::maxBroadcastDelayMs,1);
  avDelay.setTextValueSuffix(" ms");avDelay.setTextBoxStyle(juce::Slider::TextBoxRight,false,68,20);
  avDelay.setTooltip("Adds 0–500 ms to the Broadcast Master output only. Use when livestream audio arrives before video; Main and other outputs are unaffected. Set the Broadcast Master to No output before changing.");
  {auto f=Engine::deviceSettingsFile().getSiblingFile("broadcast-delay.state");if(f.existsAsFile()&&f.getSize()<32)e.setBroadcastDelayMs(f.loadFileAsString().getIntValue());}
  avDelay.setValue(e.broadcastDelayMs.load(),juce::dontSendNotification);
  avDelay.onValueChange=[this]{if(!e.setBroadcastDelayMs((int)std::lround(avDelay.getValue()))){avDelay.setValue(e.broadcastDelayMs.load(),juce::dontSendNotification);return;}if(!avDelay.isMouseButtonDown())persistAVDelay();};
  avDelay.onDragEnd=[this]{persistAVDelay();log("Broadcast audio delay "+juce::String(e.broadcastDelayMs.load())+" ms");};
  addAndMakeVisible(eqToggle);addAndMakeVisible(eqFlat);
  // Broadcast bus compressor: two bands split at 120 Hz, ahead of the limiter. Adjustable during LIVE (changes are smoothed).
  addAndMakeVisible(compToggle);compToggle.setClickingTogglesState(true);
  compToggle.setTooltip("Broadcast bus compressor, ahead of the limiter. Kick and bass (below 120 Hz) are compressed on their own, so they no longer pull the vocals down; the rest gets gentle 2:1 glue. Off by default; can be changed while on air.");
  compToggle.onClick=[this]{pushCompressor();log(compToggle.getToggleState()?"Broadcast compressor on":"Broadcast compressor off");refresh();};
  {const char* names[]={"Low","Glue","Makeup"};const char* tips[]={"Low band (below 120 Hz) threshold. Lower it until kick and bass hits show a few dB of reduction.","Glue threshold for everything above 120 Hz (2:1, slow). Aim for 1 to 3 dB of reduction.","Gain after the compressor, to bring the level back up. The limiter still holds -1 dBTP."};
   for(int i=0;i<3;++i){addAndMakeVisible(compCaption[(size_t)i]);addAndMakeVisible(compControl[(size_t)i]);compCaption[(size_t)i].setText(names[i],juce::dontSendNotification);PulseTheme::style(compCaption[(size_t)i],10,false,PulseTheme::muted);
    auto& slider=compControl[(size_t)i];slider.setSliderStyle(juce::Slider::LinearHorizontal);slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,55,20);slider.setTextValueSuffix(" dB");slider.setTooltip(tips[i]);
    if(i<2)slider.setRange(pulse::BroadcastBusDynamics::minThresholdDb,pulse::BroadcastBusDynamics::maxThresholdDb,.5);else slider.setRange(0,pulse::BroadcastBusDynamics::maxMakeupDb,.5);
    slider.onValueChange=[this]{pushCompressor();};slider.onDragEnd=[this,i]{log("Broadcast compressor "+compCaption[(size_t)i].getText()+" "+juce::String(compControl[(size_t)i].getValue(),1)+" dB");};}}
  addChildComponent(returns);returns.setTooltip("Adjust the broadcast-only reverb and delay returns");returns.onClick=[this]{openSendLevels(-1,returns.getScreenBounds());};eqToggle.setClickingTogglesState(true);
  fxShortcut.setTooltip("Open the isolated broadcast stereo-effects rack. Stop recording and playback before changing effects.");
  fxShortcut.onClick=[this]{if(onEffects)onEffects();};
  eqToggle.setTooltip("3-band broadcast-master EQ only. Bypassed and flat by default; does not affect FOH or other AUX outputs. Changes apply immediately; save the project to keep them.");
  eqToggle.onClick=[this]{if(!e.setBroadcastEqEnabled(eqToggle.getToggleState()))eqToggle.setToggleState(e.broadcastEqEnabled.load(),juce::dontSendNotification);else log(eqToggle.getToggleState()?"Broadcast EQ enabled":"Broadcast EQ bypassed");refresh();};
  eqFlat.setTooltip("Reset all broadcast EQ bands to 0 dB.");
  eqFlat.onClick=[this]{if(!e.canEditInserts())return;for(int i=0;i<pulse::BroadcastEq::bands;++i){e.setBroadcastEqGain(i,0.f);eqGain[(size_t)i].setValue(0,juce::dontSendNotification);}log("Broadcast EQ set flat");};
  const char* eqNames[]={"Low","Mid","High"};
  for(int i=0;i<pulse::BroadcastEq::bands;++i){
   addAndMakeVisible(eqCaption[(size_t)i]);addAndMakeVisible(eqGain[(size_t)i]);
   eqCaption[(size_t)i].setText(eqNames[i],juce::dontSendNotification);PulseTheme::style(eqCaption[(size_t)i],10,false,PulseTheme::muted);
   auto& slider=eqGain[(size_t)i];slider.setSliderStyle(juce::Slider::LinearHorizontal);
   slider.setRange(-12,12,.5);slider.setTextValueSuffix(" dB");slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,55,20);
   slider.setTooltip(juce::String(eqNames[i])+" peaking EQ at "+juce::String((int)pulse::BroadcastEq::frequency[(size_t)i])+" Hz; broadcast only.");
   slider.setValue(e.broadcastEqGain[(size_t)i].load(),juce::dontSendNotification);
   slider.onValueChange=[this,i]{auto& control=eqGain[(size_t)i];if(!e.setBroadcastEqGain(i,(float)control.getValue()))control.setValue(e.broadcastEqGain[(size_t)i].load(),juce::dontSendNotification);};
   slider.onDragEnd=[this,i]{log("Broadcast EQ "+eqCaption[(size_t)i].getText()+" "+juce::String(eqGain[(size_t)i].getValue(),1)+" dB");};
  }
  settingsTab.setClickingTogglesState(true);settingsTab.setTooltip("Show broadcast mode, scene recall, 3-band EQ, A/V sync and safe routing setup");settingsTab.onClick=[this]{setupVisible=settingsTab.getToggleState();settingsTab.setButtonText(setupVisible?"Hide setup":"Setup");resized();};
  inputsTab.onClick=[this]{busView=false;viewport.setViewPosition(0,0);resized();refresh();};busesTab.onClick=[this]{busView=true;viewport.setViewPosition(0,0);resized();refresh();};addChannel.onClick=[this]{const int at=e.addBroadcastChannel();if(at>=0){selectedIndex=at;log("Added Broadcast channel "+e.broadcastChannel(at).broadcastName);}else log("Channel not added: the Broadcast channel limit is reached");ensureRows();refresh();};addChannel.setTooltip("Add a Broadcast-only channel (unmuted at -12 dB, no source until you patch one). Works while audio runs; the Main mixer is unchanged.");channelsMenu.setTooltip("Broadcast channel management: Import from Mixer, Channel Sync mode, Sync Settings, Sync now, Unlink, Remove");channelsMenu.onClick=[this]{showChannelsMenu();};patch.onClick=[this]{if(onPatch)onPatch();};browserToggle.onClick=[this]{if(onBrowser)onBrowser();};consoleTab.onClick=[this]{checks=false;resized();refresh();};checksTab.onClick=[this]{checks=true;resized();refresh();};for(int b=0;b<B;++b){auto* row=busRows.add(new BusRow(e,b));bank.addAndMakeVisible(row);row->style=stripStyle;row->inserts.open=insertsOpen;row->aIo=bSecIo;row->aIns=bSecInserts;row->aSends=bSecSends;row->aFaders=bSecFaders;row->aMeters=bSecMeters;row->onInsertsToggle=[this](bool o){if(onInsertsToggle)onInsertsToggle(o);else setInsertsOpen(o);};row->onEffects=[this](int bus){if(onBusEffects)onBusEffects(bus);};row->onSends=[this](int bus,juce::Rectangle<int> anchor){openSendLevels(bus,anchor);};}addAndMakeVisible(meterHelp);PulseTheme::style(meterHelp,11,false,PulseTheme::muted);meterHelp.setJustificationType(juce::Justification::topLeft);addAndMakeVisible(outputPair);addAndMakeVisible(masterGain);addAndMakeVisible(peakInfo);addAndMakeVisible(masterMute);outputPair.setTooltip("Broadcast hardware stereo pair; refused while the routing lock is on or during recording/playback");outputPair.onChange=[this]{if(pulse::ioui::intercept(outputPair,e,Engine::broadcastLogical,e.broadcastPair.load()))return;const int pair=outputPair.getSelectedId()-2;const auto why=e.outputRouteRefusal(Engine::broadcastLogical,pair);if(!e.setBroadcastPair(pair))log(why.isNotEmpty()?why:juce::String("That output cannot be used."));refresh();};masterGain.setSliderStyle(juce::Slider::LinearHorizontal);masterGain.setRange(-60,0,.1);masterGain.setTextValueSuffix(" dB");masterGain.setTextBoxStyle(juce::Slider::TextBoxRight,false,60,20);masterGain.onValueChange=[this]{e.broadcastMasterGain=juce::Decibels::decibelsToGain((float)masterGain.getValue(),-60.f);};masterMute.onClick=[this]{e.broadcastMasterMute=!e.broadcastMasterMute.load();refresh();};peakInfo.setFont(juce::Font(10.f));peakInfo.setJustificationType(juce::Justification::topLeft);addAndMakeVisible(note);addAndMakeVisible(viewport);addAndMakeVisible(history);history.setVisible(false);addAndMakeVisible(patchInputs);addAndMakeVisible(showLog);addAndMakeVisible(exportLog);showLog.setClickingTogglesState(true);showLog.onClick=[this]{logVisible=showLog.getToggleState();history.setVisible(logVisible);if(logVisible)history.setText(changes.joinIntoString("\n"),false);resized();};patchInputs.onClick=[this]{
   if(!e.canEditInserts())return;
   const auto names=e.activeChannelNames(true);
   std::vector<bool> used((std::size_t)names.size());
   for(int i=0;i<e.broadcastChannelCount();++i){
    const auto& track=e.broadcastChannel(i);
    const int patch=track.broadcastSource.load();
    const int left=patch==-2?track.source.load():patch;
    const int right=patch==-2?track.rightSource.load():track.broadcastRightSource.load();
    if(juce::isPositiveAndBelow(left,names.size()))used[(std::size_t)left]=true;
    if(left>=0&&juce::isPositiveAndBelow(right,names.size()))used[(std::size_t)right]=true;
   }
   int patched=0;
   for(int i=0;i<e.broadcastChannelCount();++i){
    auto& track=e.broadcastChannel(i);
    if(e.isIndependentBroadcast(i)?track.broadcastSource.load()!=-1:
        track.broadcastSource.load()!=-2||track.source.load()>=0)continue;
    const auto free=std::find(used.begin(),used.end(),false);
    if(free==used.end())break;
    track.broadcastSource=(int)std::distance(used.begin(),free);
    *free=true;
    track.broadcastRightSource=-1;track.broadcastMute=true;++patched;
   }
   log("Auto patched "+juce::String(patched)+" unassigned tracks; muted for safety");
   refresh();
  };patchInputs.setTooltip("Map unpatched channels to matching enabled hardware input slots, muted for safety. Existing patches are retained.");viewport.setViewedComponent(&bank,false);viewport.setScrollBarsShown(true,true);viewport.setScrollBarThickness(8);
  exportLog.setTooltip("Export the last 100 broadcast operator events from this app session; no audio is included.");
  exportLog.onClick=[this]{
   auto suggested=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getNonexistentChildFile("Pulse Broadcast Log",".txt");
   logChooser=std::make_unique<juce::FileChooser>("Export broadcast operator log",suggested,"*.txt");
   juce::Component::SafePointer<BroadcastPage> safe(this);
   logChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting,
    [safe](const juce::FileChooser& chooser){
     if(!safe||chooser.getResult()==juce::File{})return;
     const auto output=chooser.getResult().withFileExtension("txt");
     const auto header="Pulse Studio broadcast operator log\nExported: "+juce::Time::getCurrentTime().toString(true,true)
      +"\nOnly the most recent 100 events in this session. This is not a full audit trail.\n\n";
     if(!output.replaceWithText(header+safe->changes.joinIntoString("\n")+"\n"))safe->log("Operator log export failed");
     else safe->log("Exported operator log (most recent 100 events)");
    });
  };
  addAndMakeVisible(emptyHint);emptyHint.set("No broadcast channels yet","Create a broadcast channel, then use Setup to patch its inputs.","+ Add broadcast channel");emptyHint.onAction=[this]{if(addChannel.onClick)addChannel.onClick();};
  mode.addItem("Manual",1);mode.addItem("Assisted",2);mode.addItem("Autonomous",3);mode.addItem("Hybrid",4);mode.setSelectedId(1,juce::dontSendNotification);
  mode.onChange=[this]{for(auto* row:rows)row->suggestion.reset();resized();refresh();};
  profile.addItem("Balanced",1);profile.addItem("Praise",2);profile.addItem("Worship",3);profile.addItem("Sermon",4);profile.setSelectedId(1,juce::dontSendNotification);
  profile.onChange=[this]{for(auto* row:rows)row->suggestion.reset();refresh();};
  for(int i=1;i<=4;++i)slot.addItem("Scene "+juce::String(i),i);slot.setSelectedId(1,juce::dontSendNotification);
  save.onClick=[this]{saveScene();};recall.onClick=[this]{recallScene();};
  save.setTooltip("Save the selected broadcast mix scene across restarts. Routing and input identity are stored for safe recall.");
  recall.setTooltip("Manually recall broadcast gains, pans, mutes and locks only when channel names and patches still match. While playing, the recall waits for the jump timing set in Setlist (next beat, bar or section); Shift-click recalls immediately.");
  note.setText("Broadcast processes its channels whenever the audio engine runs. Choose the Broadcast Master output on the Program Master.",juce::dontSendNotification);
  note.setFont(juce::Font(11.f));note.setJustificationType(juce::Justification::centredLeft);
  history.setMultiLine(true);history.setReadOnly(true);history.setScrollbarsShown(true);history.setFont(juce::Font(10.f));loadPersistedScenes();ensureRows();refresh();
 }
 void tick(){{const auto order=e.broadcastRows();if(order!=shownOrder){shownOrder=order;ensureRows();resized();}}
  channelsMenu.setButtonText(juce::String("Sync: ")+pulse::bcinv::modeName(e.broadcastSync.mode));
  if(const int missing=e.serviceBroadcastInventory())log(juce::String(missing)+" Broadcast channel(s) lost their source (silent until re-patched)");ensureRows();++ticks;if(++historyTick>=15){historyTick=0;float v=e.broadcastShortLufs.load();if(e.enabled.load()&&v>-99.f){loudnessHistory[historyWrite]=v;historyWrite=(historyWrite+1)%(int)loudnessHistory.size();historyCount=std::min(historyCount+1,(int)loudnessHistory.size());}}
  automationStep();
  {const bool autoNow=mode.getSelectedId()==3||mode.getSelectedId()==4;const double now=juce::Time::getMillisecondCounterHiRes()/1000.0;
   if(autoNow&&!wasAuto)rideJournal.markStart(now,currentGains());else if(!autoNow&&wasAuto)rideJournal.stop();
   wasAuto=autoNow;if(autoNow)rideJournal.record(now,currentGains());}
  if(!mixingAdviceAvailable()){speechHold=0;for(auto* row:rows)row->suggestion.reset();return;}
  bool speaking=false;for(int i=0;i<e.broadcastChannelCount();++i){const auto& c=e.broadcastChannel(i);if(c.mixRole.load()==3&&!c.broadcastMute.load()&&c.broadcastGain.load()>.001f&&c.broadcastInputPeak.load()>.015f)speaking=true;}
  speechHold=speaking?30:std::max(0,speechHold-1);
  bool autoMode=mode.getSelectedId()==3||mode.getSelectedId()==4;
  for(int i=0;i<rows.size();++i){auto* row=rows[i];auto& c=e.broadcastChannel(i);row->envelope=.85f*row->envelope+.15f*c.broadcastInputPeak.load();
   row->suggestion.reset();
   if((!autoMode&&mode.getSelectedId()!=2)||c.broadcastLock.load()||c.broadcastMute.load()||row->automationRead||row->automationWrite
      ||row->anchor<.001f||c.broadcastInputPeak.load()<=.0032f||row->envelope<=.0032f)continue;
   float current=c.broadcastGain.load(),target=pulse::AutoMixControl::propose(row->anchor,row->envelope,c.mixRole.load(),profile.getSelectedId(),speechHold>0,e.broadcastAutoCutDb,e.broadcastAutoBoostDb);
   if(!autoMode){
    if(current>0.f&&target>0.f&&std::abs(20.f*std::log10(target/current))>=.4f)row->suggestion=target;
    continue;
   }
   float next=pulse::AutoMixControl::ride(current,target,mode.getSelectedId()==4);
   if(std::abs(next-current)>.000001f){row->assistedUndo.reset();row->setAutomatic(next);if(ticks%15==0)log("Auto CH "+juce::String(i+1)+": "+juce::String(juce::Decibels::gainToDecibels(next,-60.f),1)+" dB ("+profile.getText()+")");}
  }
 }
 void refresh(){ensureRows();programMaster.update();dock.refresh();auto* device=e.devices.getCurrentAudioDevice();bool online=device&&device->isPlaying();int pair=e.broadcastPair.load();
  route.set("BROADCAST MASTER",pair>=0?(pulse::io::isCustom(pair)?e.targetName(pair):"Out "+juce::String(2*pair+1)+"-"+juce::String(2*pair+2)):"No output (internal)",pair<0?"Processing internally":e.broadcastAvailable.load()?(e.broadcastMasterMute.load()?"Muted":"On output"):"Output unavailable");patchInputs.setEnabled(e.canEditInserts()&&!e.activeChannelNames(true).isEmpty());
  bool active=online&&e.enabled.load()&&!e.deviceFault.load();   // Broadcast processes (with or without a physical output); Main's latency plan never stops it
  applySuggestion.setEnabled(suggestedGain(selectedIndex)>0.f);
  undoSuggestion.setEnabled(canUndoSelectedSuggestion());
  automationMode.setSelectedId(e.broadcastAutomationMode+1,juce::dontSendNotification);clearAllAutomation.setEnabled(e.broadcastAutomation.pointCount()>0||e.broadcastMixAutomation.pointCount()>0);
  if(!autoLimits[0].isMouseButtonDown())autoLimits[0].setValue(e.broadcastAutoCutDb,juce::dontSendNotification);
  if(!autoLimits[1].isMouseButtonDown())autoLimits[1].setValue(e.broadcastAutoBoostDb,juce::dontSendNotification);
  float integrated=e.broadcastIntegratedLufs.load(),shortTerm=e.broadcastShortLufs.load();loudness.set("BROADCAST SHORT-TERM",active&&shortTerm>-99?juce::String(shortTerm,1)+" LUFS":"--",active&&integrated>-99?"Integrated "+juce::String(integrated,1)+" LUFS":"Post-output / waiting for signal");
  auto db=[](float v){return juce::String(juce::Decibels::gainToDecibels(v,-100.f),1);};peakInfo.setText(active?"L "+db(e.broadcastLeftPeak.load())+" / R "+db(e.broadcastRightPeak.load())+" dBFS\nPeak estimate "+db(e.broadcastTruePeakEstimate.load())+" dBTP":"L / R offline\nPeak estimate unavailable",juce::dontSendNotification);
  auto names=e.activeChannelNames(false);if(const auto k=pulse::ioui::key(names,e);k!=outputNames||outputPair.getNumItems()==0){outputNames=k;pulse::ioui::fill(outputPair,e,names,"No output (internal)");}if(!outputPair.isPopupActive())pulse::ioui::select(outputPair,e,pair,names);outputPair.setEnabled(e.canEditRouting()&&device!=nullptr);if(!masterGain.isMouseButtonDown())masterGain.setValue(juce::Decibels::gainToDecibels(e.broadcastMasterGain.load(),-60.f),juce::dontSendNotification);masterMute.setButtonText(e.broadcastMasterMute.load()?"Unmute master":"Mute master");
  output.setPeak(e.broadcastOutputPeak.load(),"Sample peak");note.setText(!online?"OFFLINE - connect audio device":pair<0?"Broadcast processing internally (No output)":!e.broadcastAvailable.load()?"Output unavailable - choose a free output":e.broadcastMasterMute.load()?"Broadcast Master muted":"Broadcast Output Active",juce::dontSendNotification);meterHelp.setText("Actual broadcast loudness history. A/V sync delay (0–500 ms, audio only) is in Setup; playback-device audition profiles are not implemented.",juce::dontSendNotification);
  avDelay.setEnabled(e.canEditInserts());if(!avDelay.isMouseButtonDown())avDelay.setValue(e.broadcastDelayMs.load(),juce::dontSendNotification);
  {const bool on=e.broadcastDynamicsEnabled.load();compToggle.setToggleState(on,juce::dontSendNotification);compToggle.setButtonText(on?"Comp on":"Comp off");
   const float values[]={e.broadcastDynamicsLowThresholdDb.load(),e.broadcastDynamicsGlueThresholdDb.load(),e.broadcastDynamicsMakeupDb.load()};
   for(int i=0;i<3;++i)if(!compControl[(size_t)i].isMouseButtonDown()&&compControl[(size_t)i].getValue()!=values[i])compControl[(size_t)i].setValue(values[i],juce::dontSendNotification);}
  eqToggle.setEnabled(e.canEditInserts());eqToggle.setToggleState(e.broadcastEqEnabled.load(),juce::dontSendNotification);eqToggle.setButtonText(e.broadcastEqEnabled.load()?"EQ on":"EQ off");eqFlat.setEnabled(e.canEditInserts());
  for(int i=0;i<pulse::BroadcastEq::bands;++i){auto& slider=eqGain[(size_t)i];slider.setEnabled(e.canEditInserts());if(!slider.isMouseButtonDown())slider.setValue(e.broadcastEqGain[(size_t)i].load(),juce::dontSendNotification);}
  deviceLabel.setText(device?device->getName()+" | "+juce::String(device->getCurrentSampleRate()/1000,1)+" kHz":"Audio device offline - configure I/O",juce::dontSendNotification);
  consoleHeading.setText(busView?"Broadcast buses  |  "+juce::String(B)+" independent buses":"Broadcast console  |  "+juce::String(e.broadcastChannelCount())+" inputs  ·  "+juce::String(B)+" buses",juce::dontSendNotification);
  inputsTab.setToggleState(!busView,juce::dontSendNotification);busesTab.setToggleState(busView,juce::dontSendNotification);consoleTab.setToggleState(!checks,juce::dontSendNotification);checksTab.setToggleState(checks,juce::dontSendNotification);addChannel.setEnabled(e.canEditInserts());
  if(isShowing()){for(auto* row:rows)if(row->isVisible()&&row->getBounds().intersects(viewport.getViewArea())){row->title.setText(nameAt(row->index),juce::dontSendNotification);row->selected=row->index==selectedIndex;row->refresh();}for(auto* b:busRows)if(b->isVisible()&&b->getBounds().intersects(viewport.getViewArea()))b->refresh();}
  if(rows.isEmpty())selectedLabel.setText("No channel selected.\nAdd a channel to configure its own source, bus, pan and level.",juce::dontSendNotification);
  else{auto& c=e.broadcastChannel(juce::jlimit(0,e.broadcastChannelCount()-1,selectedIndex));int source=c.broadcastSource.load();auto sourceName=source==-2?juce::String("Follow mixer"):source==-1?juce::String("Unassigned"):juce::String("Input ")+juce::String(source+1);
   const float target=suggestedGain(selectedIndex);
   const auto advice=mode.getSelectedId()==2?target>0.f?"Suggested "+db(target)+" dB":"Waiting for a useful level suggestion":"Independent fader, pan, mute and bus.";
   selectedLabel.setText(nameAt(selectedIndex)+"\n"+sourceName+"  ·  "+busTitle(c.broadcastBus.load())+"  ·  "+juce::String(juce::Decibels::gainToDecibels(c.broadcastGain.load(),-60.f),1)+" dB\n"+advice,juce::dontSendNotification);}
  {/* Limiter gain reduction: the largest reduction since the last refresh, held for about 1.5 s so short limiting stays readable. */
   auto hold=[](float now,float& held,int& ticks){if(now>=held){held=now;ticks=22;}else if(ticks>0)--ticks;else held=std::max(now,held-1.f);};
   hold(e.broadcastDynamicsLowReductionDb.exchange(0.f),compLowHoldDb,compLowTicks);hold(e.broadcastDynamicsGlueReductionDb.exchange(0.f),compGlueHoldDb,compGlueTicks);
   const float now=0.f;   /* the Program Master strip reads the limiter reduction */if(now>=limiterHoldDb){limiterHoldDb=now;limiterHoldTicks=22;}else if(limiterHoldTicks>0)--limiterHoldTicks;else limiterHoldDb=std::max(now,limiterHoldDb-1.f);}
  analysisLabel.setText("Short-term: "+(active&&shortTerm>-99?juce::String(shortTerm,1):juce::String("--"))+" LUFS\nIntegrated: "+(active&&integrated>-99?juce::String(integrated,1):juce::String("--"))+" LUFS\nLimiter: "+(!active?juce::String("--"):limiterHoldDb<.05f?juce::String("not limiting"):"-"+juce::String(limiterHoldDb,1)+" dB"+(limiterHoldDb>=3.f?"  (mix is driving the limiter hard)":""))
   +"\nCompressor: "+(!e.broadcastDynamicsEnabled.load()?juce::String("off"):!active?juce::String("--"):"low -"+juce::String(compLowHoldDb,1)+" / glue -"+juce::String(compGlueHoldDb,1)+" dB"),juce::dontSendNotification);flowLabel.setText(juce::String::fromUTF8("Hardware / follow mixer \xe2\x86\x92 broadcast strips \xe2\x86\x92 10 buses \xe2\x86\x92 stereo output"),juce::dontSendNotification);
  // Lean UI: the page background only draws panels, the master meter and the loudness history.
  pulse::DisplaySignature s;s.flag(checks).integer(historyWrite).integer(historyCount).integer(masterMeter.getHeight())
   .integer(PulseMeter::litSegments(masterMeter,e.broadcastLeftPeak.load())).integer(PulseMeter::litSegments(masterMeter,e.broadcastRightPeak.load()));
  pageGate.repaintIfChanged(*this,s);
 }
 pulse::RepaintGate pageGate;float limiterHoldDb=0.f,compLowHoldDb=0.f,compGlueHoldDb=0.f;int limiterHoldTicks=0,compLowTicks=0,compGlueTicks=0;
 void paint(juce::Graphics& g)override{g.fillAll(PulseTheme::bgPrimary);
  if(!contextLabel.getBounds().isEmpty()){auto pill=contextLabel.getBounds().toFloat();g.setColour(PulseTheme::panel);g.fillRoundedRectangle(pill,3);g.setColour(PulseTheme::border);g.drawRoundedRectangle(pill,3,1);}
  for(auto [b,t]:std::array<std::pair<juce::Rectangle<int>,const char*>,3>{{{selectedPanel,"Selected channel"},{analysisPanel,"Broadcast analysis"},{flowPanel,"Signal flow"}}})pulseui::card(g,b,t);// same cards as every other page
  for(auto b:{masterPanel})if(!b.isEmpty()){g.setColour(PulseTheme::panel);g.fillRoundedRectangle(b.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(b.toFloat(),5,1);}if(!masterMeter.isEmpty())drawStereo(g,masterMeter,e.broadcastLeftPeak.load(),e.broadcastRightPeak.load());if(checks&&!historyGraph.isEmpty()){auto a=historyGraph.reduced(10);g.setColour(PulseTheme::panel);g.fillRoundedRectangle(historyGraph.toFloat(),5);g.setColour(PulseTheme::border);g.drawRoundedRectangle(historyGraph.toFloat(),5,1);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(13,true));g.drawText("Loudness history - short-term LUFS",a.removeFromTop(23),juce::Justification::centredLeft);auto graph=a.reduced(5);for(int db=-36;db<=0;db+=6){int y=graph.getBottom()-(db+36)*graph.getHeight()/36;g.setColour(PulseTheme::border);g.drawHorizontalLine(y,(float)graph.getX(),(float)graph.getRight());g.setColour(PulseTheme::muted);g.setFont(10.f);g.drawText(juce::String(db),graph.getX()+2,y-12,30,12,juce::Justification::centredLeft);}if(historyCount>0){juce::Path curve;for(int i=0;i<historyCount;++i){float v=loudnessHistory[(historyWrite-historyCount+i+(int)loudnessHistory.size())%(int)loudnessHistory.size()];float x=graph.getX()+graph.getWidth()*(float)i/std::max(1,(int)loudnessHistory.size()-1);float y=graph.getBottom()-graph.getHeight()*juce::jlimit(0.f,1.f,(v+36.f)/36.f);if(i==0)curve.startNewSubPath(x,y);else curve.lineTo(x,y);}g.setColour(PulseTheme::cyan);g.strokePath(curve,juce::PathStrokeType(1.5f));}else{g.setColour(PulseTheme::muted);g.drawText("Waiting for an active broadcast signal",graph,juce::Justification::centred);}}}
 // EQ and compressor rows, laid into the dock's Processing section (the same controls as before, no longer under Setup).
 void layoutProcessing(juce::Rectangle<int> area){
  const bool on=!area.isEmpty();
  for(auto* c:std::array<juce::Component*,2>{&eqToggle,&eqFlat})c->setVisible(on);compToggle.setVisible(on);
  for(int i=0;i<pulse::BroadcastEq::bands;++i){eqCaption[(size_t)i].setVisible(on);eqGain[(size_t)i].setVisible(on);}
  for(int i=0;i<3;++i){compCaption[(size_t)i].setVisible(on);compControl[(size_t)i].setVisible(on);}
  if(!on)return;
  auto r=area.reduced(2);
  auto eqRow=r.removeFromTop(32);eqToggle.setBounds(eqRow.removeFromLeft(std::min(79,eqRow.getWidth()/5)).reduced(1));eqFlat.setBounds(eqRow.removeFromRight(std::min(54,eqRow.getWidth()/7)).reduced(1));
  for(int i=0;i<pulse::BroadcastEq::bands;++i){auto band=eqRow.removeFromLeft(eqRow.getWidth()/(pulse::BroadcastEq::bands-i));eqCaption[(size_t)i].setBounds(band.removeFromLeft(std::min(33,band.getWidth()/3)).reduced(1));eqGain[(size_t)i].setBounds(band.reduced(1));}
  r.removeFromTop(6);
  auto compRow=r.removeFromTop(32);compToggle.setBounds(compRow.removeFromLeft(std::min(79,compRow.getWidth()/5)).reduced(1));compRow.removeFromRight(std::min(54,compRow.getWidth()/7));
  for(int i=0;i<3;++i){auto band=compRow.removeFromLeft(compRow.getWidth()/(3-i));compCaption[(size_t)i].setBounds(band.removeFromLeft(std::min(44,band.getWidth()/3)).reduced(1));compControl[(size_t)i].setBounds(band.reduced(1));}
 }
 void resized()override{
  const bool approved=stripStyle==3;
  {// Approved UI: the console toolbar row (Console, Metering & checks, FX, Setup, Patch / I/O, AI Mix, Browser) and the
   // bank header (Inputs, Buses, Channels, + Channel) move into the Sections menu; the actions are unchanged.
   for(auto* c:std::array<juce::Component*,12>{&contextLabel,&consoleTab,&checksTab,&browserToggle,&aiTab,&patch,&settingsTab,&fxShortcut,&addChannel,&channelsMenu,&busesTab,&inputsTab})c->setVisible(!approved);
   consoleHeading.setVisible(!approved);}
  auto r=getLocalBounds().reduced(approved?0:4);
  auto top=approved?juce::Rectangle<int>():r.removeFromTop(28);
  contextLabel.setBounds(top.removeFromLeft(std::min(185,top.getWidth()/3)).reduced(1));
  consoleTab.setBounds(top.removeFromLeft(std::min(70,top.getWidth())).reduced(1));
  checksTab.setBounds(top.removeFromLeft(std::min(123,top.getWidth())).reduced(1));
  browserToggle.setBounds(top.removeFromRight(std::min(69,top.getWidth())).reduced(1));
  if(aiPanel)aiTab.setBounds(top.removeFromRight(std::min(64,top.getWidth())).reduced(1));
  patch.setBounds(top.removeFromRight(std::min(87,top.getWidth())).reduced(1));
  settingsTab.setBounds(top.removeFromRight(std::min(83,top.getWidth())).reduced(1));
  fxShortcut.setBounds(top.removeFromRight(std::min(99,top.getWidth())).reduced(1));
  // PH12 unified mixer: the input-device line repeats the global status bar, so the unified layout gives its row to the bank.
  deviceCaption.setVisible(stripStyle<2);deviceLabel.setVisible(stripStyle<2);
  if(stripStyle<2){auto deviceRow=r.removeFromTop(28);deviceCaption.setBounds(deviceRow.removeFromLeft(std::min(90,deviceRow.getWidth()/4)).reduced(2));deviceLabel.setBounds(deviceRow.reduced(2));}

  for(auto* c:std::array<juce::Component*,8>{&mode,&profile,&slot,&save,&recall,&patchInputs,&avDelayLabel,&avDelay})c->setVisible(setupVisible);
  autoLimitsLabel.setVisible(setupVisible);clearAllAutomation.setVisible(setupVisible);editLanes.setVisible(setupVisible);
  for(auto& slider:autoLimits)slider.setVisible(setupVisible);
  returns.setVisible(setupVisible);
  if(setupVisible){
   auto tools=r.removeFromTop(27);mode.setBounds(tools.removeFromLeft(92).reduced(1));profile.setBounds(tools.removeFromLeft(92).reduced(1));
   auto scenesRow=r.removeFromTop(27);slot.setBounds(scenesRow.removeFromLeft(86).reduced(1));save.setBounds(scenesRow.removeFromLeft(92).reduced(1));recall.setBounds(scenesRow.removeFromLeft(94).reduced(1));patchInputs.setBounds(scenesRow.removeFromLeft(100).reduced(1));returns.setBounds(scenesRow.removeFromLeft(94).reduced(1));
   auto delayRow=r.removeFromTop(27);avDelayLabel.setBounds(delayRow.removeFromLeft(std::min(230,delayRow.getWidth()/2)).reduced(1));avDelay.setBounds(delayRow.removeFromLeft(std::min(320,delayRow.getWidth())).reduced(1));
   auto limits=r.removeFromTop(26);
   autoLimitsLabel.setBounds(limits.removeFromLeft(std::min(110,limits.getWidth()/3)).reduced(1));
   autoLimits[0].setBounds(limits.removeFromLeft(std::min(200,limits.getWidth()/2)).reduced(1));
   autoLimits[1].setBounds(limits.removeFromLeft(std::min(200,limits.getWidth())).reduced(1));
   clearAllAutomation.setBounds(limits.removeFromRight(std::min(150,limits.getWidth())).reduced(1));editLanes.setBounds(limits.removeFromRight(std::min(110,limits.getWidth())).reduced(1));
  }

  if(aiPanel){const bool on=aiTab.getToggleState();aiPanel->setVisible(on);if(on)aiPanel->setBounds(r.removeFromBottom(std::min(std::max(200,r.getHeight()*2/5),std::max(0,r.getHeight()-220))).reduced(1));}
  // Lower dock (always present, collapsible) and the Program Master strip at the right of the console.
  const bool compact=getWidth()<1150||getHeight()<760;
  if(getWidth()>0&&getHeight()>0)dock.adaptTo(compact);
  dock.setVisible(!approved||bAnalysis);   // approved UI: Outputs, Control Room, Processing, Signal flow and Diagnostics open from Sections > Analysis, or from the Program Master
  if(dock.isVisible()){dock.setBounds(r.removeFromBottom(std::min(dock.preferredHeight(compact),std::max(32,r.getHeight()-300))).reduced(1));r.removeFromBottom(2);}else dock.setBounds({});
  if(approved){r.removeFromTop(12);r.removeFromLeft(17);r.removeFromRight(12);r.removeFromBottom(12);
   /* approved compact console (design/approved-ui/broadcast-mixer.png): the bank keeps the compact strip height and sits at the bottom */
   if(!masterExpanded&&!checks){int want=pulse::strip::approvedCompactHeight;for(auto* row:rows)want=std::max(want,row->approvedHeight);for(auto* row:busRows)want=std::max(want,row->approvedHeight);r.removeFromBottom(std::min(22,std::max(0,r.getHeight()-want-12)));r.setLeft(r.getX()-4);r=r.removeFromBottom(std::min(r.getHeight(),want+12));}}   /* design: 48 px above the window bottom */
  layoutProcessing(dock.processingArea());
  {const auto logs=dock.logArea();for(auto* c:std::array<juce::Component*,2>{&showLog,&exportLog})c->setVisible(!logs.isEmpty());
   if(!logs.isEmpty()){auto a=logs;auto b=a.removeFromTop(26);showLog.setBounds(b.removeFromLeft(b.getWidth()/2).reduced(1));exportLog.setBounds(b.reduced(1));}}
  auto console=r;
  approvedPitch=pulse::strip::fitPitch(stripWidthMode,(int)e.broadcastRows().size()+(bReturns&&!busView?(busLimitForCapture>=0?std::min(busLimitForCapture,busRows.size()):busRows.size()):0),console.getWidth());
  if(approved&&!masterExpanded){const int w=approvedPitch-pulse::strip::gap+pulse::strip::masterExtra;programMaster.setBounds(console.removeFromRight(w).withHeight(std::max(230,console.getHeight()-12)));console.removeFromRight(pulse::strip::masterGap);}
  else programMaster.setBounds(console.removeFromRight(std::min(masterExpanded?(stripStyle>=2?300:compact?206:236):masterStyle==0?(compact?206:236):masterStyle==1?170:masterStyle==2?160:180,console.getWidth()/2)).reduced(1));masterPanel={};masterMeter={};
  for(auto* c:std::array<juce::Component*,9>{&masterTitle,&loudness,&peakInfo,&outputLabel,&outputPair,&masterGain,&masterMute,&note,&history})c->setVisible(false);
  if(logVisible&&!dock.logArea().isEmpty()){history.setVisible(true);history.setBounds(dock.logArea().withTrimmedTop(28));}
  route.setVisible(false);output.setVisible(false);

  auto bankHeader=approved?juce::Rectangle<int>():console.removeFromTop(27);addChannel.setBounds(bankHeader.removeFromRight(std::min(82,bankHeader.getWidth())).reduced(1));channelsMenu.setBounds(bankHeader.removeFromRight(std::min(118,bankHeader.getWidth())).reduced(1));busesTab.setBounds(bankHeader.removeFromRight(std::min(55,bankHeader.getWidth())).reduced(1));inputsTab.setBounds(bankHeader.removeFromRight(std::min(55,bankHeader.getWidth())).reduced(1));
  applySuggestion.setVisible(!approved&&mode.getSelectedId()==2&&bankHeader.getWidth()>=110);
  undoSuggestion.setVisible(applySuggestion.isVisible()&&bankHeader.getWidth()>=166);
  if(undoSuggestion.isVisible())undoSuggestion.setBounds(bankHeader.removeFromRight(56).reduced(1));
  if(applySuggestion.isVisible())applySuggestion.setBounds(bankHeader.removeFromRight(110).reduced(1));
  undoRides.setVisible(!approved&&(mode.getSelectedId()==3||mode.getSelectedId()==4)&&bankHeader.getWidth()>=200);
  if(undoRides.isVisible())undoRides.setBounds(bankHeader.removeFromRight(90).reduced(1));
  automationMode.setVisible(!approved&&bankHeader.getWidth()>=230);
  if(automationMode.isVisible())automationMode.setBounds(bankHeader.removeFromRight(108).reduced(1));
  consoleHeading.setBounds(bankHeader.reduced(3));
  viewport.setVisible(!checks);viewport.setBounds(console);meterHelp.setVisible(checks);historyGraph=checks?console.withTrimmedBottom(38):juce::Rectangle<int>();if(checks)meterHelp.setBounds(console.removeFromBottom(34).reduced(4));
  const bool unified=stripStyle>=2;const int w=unified?(approved?approvedPitch:pulse::strip::pitchFor(stripWidthMode)):busView?106:stripStyle==0?136:stripWidthMode==0?104:stripWidthMode==2?156:126,h=rows.isEmpty()&&!busView?std::max(1,console.getHeight()):std::max(unified?230:busView?280:420,console.getHeight()-12);const int g=unified?pulse::strip::gap:3;const auto order=e.broadcastRows();const int count=busView?busRows.size():(int)order.size();bank.setSize(std::max(console.getWidth()-12,count*w+4),h);
  for(auto* row:rows)row->setVisible(false);
  for(size_t k=0;k<order.size();++k)if(juce::isPositiveAndBelow(order[k],rows.size())){auto* row=rows[order[k]];row->setVisible(!busView);row->setBounds((int)k*w,0,w-g,h);}
  // Approved UI: channels and buses in one bank, as in the design; Sections > Buses only shows the buses alone.
  if(approved&&!busView&&bReturns){const int n=(int)order.size(),nb=busLimitForCapture>=0?std::min(busLimitForCapture,busRows.size()):busRows.size();bank.setSize(std::max(console.getWidth(),(n+nb)*w),h);for(int i=0;i<busRows.size();++i){busRows[i]->setVisible(i<nb);busRows[i]->setBounds((n+i)*w,0,w-g,h);}}
  else for(int i=0;i<busRows.size();++i){busRows[i]->setVisible(busView);busRows[i]->setBounds(i*w,0,w-g,h);}
  emptyHint.setVisible(!checks&&!busView&&order.empty());emptyHint.setBounds(viewport.getBounds().reduced(20));emptyHint.toFront(false);

  // The former Selected channel / Broadcast analysis / Signal flow cards live on in the dock and the Program Master.
  selectedPanel=analysisPanel=flowPanel={};for(auto* l:{&selectedLabel,&analysisLabel,&flowLabel})l->setVisible(false);repaint();
 }
};
// Approved UI Sections (checkpoint 3 fills the Broadcast strip mapping).
inline std::vector<pulse::ui::SectionAction> BroadcastPage::sectionActions(){
 using A=pulse::ui::SectionAction;std::vector<A> a;
 a.push_back(A{"Console",[this]{consoleTab.onClick();},[this]{return !checks;},"Broadcast console (channel and bus strips)"});
 a.push_back(A{"Metering & checks",[this]{checksTab.onClick();},[this]{return checks;},"Loudness history and broadcast checks"});
 a.push_back(A{"Buses only",[this]{if(busView)inputsTab.onClick();else busesTab.onClick();},[this]{return busView;},"Show only the Broadcast buses"});
 a.push_back(A{"Add Broadcast channel",[this]{addChannel.onClick();},{},"Add a Broadcast-only channel (its own input and insert rack)"});
 a.push_back(A{"Channels...",[this]{showChannelsMenu();},{},"Channel management: show, hide, order and remove"});
 a.push_back(A{"Patch / I/O...",[this]{if(onPatch)onPatch();},{},"Input and output patching"});
 a.push_back(A{"Broadcast FX...",[this]{if(onEffects)onEffects();},{},"Broadcast effect returns and racks"});
 a.push_back(A{"Setup (scenes, profiles, A/V delay)",[this]{settingsTab.setToggleState(!settingsTab.getToggleState(),juce::dontSendNotification);settingsTab.onClick();},[this]{return setupVisible;},"Broadcast mode, profiles, scenes, A/V delay and automation limits"});
 return a;}
inline void BroadcastPage::applyApprovedSections(){for(auto* row:rows)row->setApprovedSections(bSecIo,bSecInserts,bSecSends,bSecFaders,bSecMeters);for(auto* row:busRows)row->setApprovedSections(bSecIo,bSecInserts,bSecSends,bSecFaders,bSecMeters);programMaster.setApprovedSections(bSecFaders,bSecMeters);}
