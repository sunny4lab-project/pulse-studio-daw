#pragma once
#include "TimelineArrangementPage.h"
#include "../UI/VerticalStereoMeter.h"
#include "../UI/ChromeCache.h"
#include "../UI/StripParts.h"
#include "../UI/RepaintGate.h"
#include <utility>

class ArrangementMixer final : public juce::Component {
 class Strip final : public juce::Component {
 public:
  juce::TextButton name, mute{"M"}, solo{"S"}, send{"Snd"}, effects, secondInsert, arm{"R"};   // arm: approved layout, linked tracks (the channel's record arm)
  bool approved=false;juce::Rectangle<int> colourBar,panLabels,readoutArea;std::function<void()> onMenu;juce::String readoutText;
  void setApproved(bool a){if(approved==a)return;approved=a;for(auto* b:{&mute,&solo,&arm}){if(a)b->getProperties().set("pulseApproved",true);else b->getProperties().remove("pulseApproved");}
   for(auto* s:{&gain,&pan}){if(a)s->getProperties().set("pulseApproved",true);else s->getProperties().remove("pulseApproved");}
   gain.setTextBoxStyle(a?juce::Slider::NoTextBox:juce::Slider::TextBoxBelow,true,50,pulse::strip::readoutHeight);name.setAlpha(a?0.f:1.f);   /* approved: the name is drawn as plain centred text; the button still selects */
   effects.setVisible(!a);send.setVisible(!a);if(a)secondInsert.setVisible(false);if(!a)arm.setVisible(false);resized();repaint();}
  juce::Rectangle<int> faderBed,meterBounds;
  juce::Slider gain, pan;
  std::array<float,2> peak{};
  juce::Colour trackColour=PulseTheme::muted;
  const pulse::TimelineSource* gainDragSource=nullptr;
  const pulse::TimelineSource* panDragSource=nullptr;
  bool selected=false;
  PulseMeter::Hold hold;pulse::RepaintGate meterGate;

  Strip(){
   for(auto* child:std::array<juce::Component*,8>{&name,&mute,&solo,&send,&effects,&secondInsert,&gain,&pan})
    addAndMakeVisible(child);
   addChildComponent(arm);arm.setTooltip("Record arm (the Mixer channel's record arm)");
   gain.setSliderStyle(juce::Slider::LinearVertical);
   gain.setRange(-60,juce::Decibels::gainToDecibels(4.0),.01);
   gain.setSkewFactorFromMidPoint(-12);
   pulse::strip::styleFader(gain);
   gain.setTextBoxStyle(juce::Slider::TextBoxBelow,true,50,pulse::strip::readoutHeight);
   gain.setTooltip("Track gain");
   pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
   pan.setRange(-1,1,.01);
   pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   pan.setDoubleClickReturnValue(true,0);
   pan.setTooltip("Track pan");
   mute.setTooltip("Mute arrangement track");
   solo.setTooltip("Solo arrangement track");
   send.setTooltip("Open this track's reverb and delay sends");
  }
  void resized()override{
   if(approved){const auto a=pulse::strip::approvedLayout(getLocalBounds(),false,0,false,true,true,0,true);name.setBounds(a.name);colourBar=a.bar;pan.setBounds(a.pan);panLabels=a.panLabels;gain.setBounds(a.fader);meterBounds=a.meter;readoutArea=a.readout;faderBed={};
    pulse::strip::placeApprovedButtons(a.buttons,{&mute,&solo,arm.isVisible()?&arm:nullptr});return;}
   auto area=getLocalBounds().reduced(4);
   const bool full=getWidth()>=120&&getHeight()>=270;
   auto title=area.removeFromTop(full?39:23);
   name.setBounds(title.withTrimmedTop(full?10:0));
   effects.setBounds(area.removeFromTop(full?20:22).reduced(full?5:0,1));
   secondInsert.setVisible(full);
   if(full)secondInsert.setBounds(area.removeFromTop(20).reduced(5,1));
   auto switches=area.removeFromBottom(23);
   send.setButtonText(getWidth()<94?juce::String::fromUTF8("\xe2\x86\x97"):juce::String("Snd"));
   send.setBounds(switches.removeFromRight(switches.getWidth()/3).reduced(1));
   mute.setBounds(switches.removeFromLeft(switches.getWidth()/2).reduced(1));
   solo.setBounds(switches.reduced(1));
   if(full){
    auto dial=area.removeFromTop(std::min(58,std::max(34,area.getHeight()-150)));
    pan.setBounds(dial.withSizeKeepingCentre(44,std::min(44,dial.getHeight())));
    const int bedHeight=std::min(320,std::max(0,area.getHeight()-20));
    faderBed=area.withSizeKeepingCentre(std::min(92,area.getWidth()),bedHeight+16);
    gain.setBounds(faderBed.withTrimmedRight(18).withTrimmedLeft(4));
    meterBounds={faderBed.getRight()-15,faderBed.getY()+7,9,std::max(0,bedHeight-15)};
    faderBed=faderBed.withTrimmedBottom(16);
   }else{
    pan.setBounds(area.removeFromTop(std::min(27,area.getHeight()/3)));
    area.removeFromRight(16);
    gain.setBounds(area);
    faderBed={};
    meterBounds={getWidth()-18,gain.getY()+2,13,std::max(0,gain.getHeight()-18)};
   }
  }
  void paint(juce::Graphics& g)override{
   const auto bounds=getLocalBounds().toFloat().reduced(.5f);
   if(approved){g.setColour(PulseTheme::strip);g.fillRoundedRectangle(bounds,6.f);g.setColour(selected?PulseTheme::text.withAlpha(.85f):PulseTheme::border.withAlpha(.85f));g.drawRoundedRectangle(bounds,6.f,selected?1.6f:1.f);
    g.setColour(trackColour);g.fillRoundedRectangle(colourBar.toFloat(),2.f);
    g.setColour(PulseTheme::text);g.setFont(pulse::strip::nameFont());g.drawFittedText(name.getButtonText(),name.getBounds(),juce::Justification::centred,1);
    if(!panLabels.isEmpty()){g.setColour(PulseTheme::muted);g.setFont(pulse::strip::panLabelFont());g.drawText("L",panLabels.withWidth(16),juce::Justification::centredLeft,false);g.drawText("R",panLabels.withTrimmedLeft(panLabels.getWidth()-16),juce::Justification::centredRight,false);}
    g.setColour(PulseTheme::text.withAlpha(.82f));g.setFont(pulse::strip::readoutFont());g.drawText(pulse::strip::approvedDb(gain.getValue(),gain.getMinimum()),readoutArea,juce::Justification::centred,false);
    PulseMeter::drawStereoHold(g,meterBounds,peak[0],peak[1],hold,20);return;}
   const bool depth=!PulseTheme::lowGraphics;
   if(depth)pulse::chrome::panel(g,getLocalBounds(),selected?pulse::look::c(0xff343c40):pulse::look::c(0xff2d3238),pulse::look::c(0xff1d2025),selected?PulseTheme::cyan:pulse::look::c(0xff0f1113),5.f);
   else{
    g.setColour(selected?PulseTheme::active:pulse::look::c(0xff2b3036));g.fillRoundedRectangle(bounds,5.f);
    g.setColour(selected?PulseTheme::cyan:PulseTheme::border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),4.f,1.f);
   }
   g.setColour(trackColour);
   const bool full=!faderBed.isEmpty();
   auto accent=getLocalBounds().reduced(full?9:5,1).withTrimmedTop(full?7:0);
   g.fillRect(accent.removeFromTop(full?3:2));
   if(full&&depth)pulse::chrome::well(g,faderBed,pulse::look::c(0xff14171b),5.f);
   else if(full){
    g.setColour(pulse::look::c(0xff171b20));
    g.fillRoundedRectangle(faderBed.toFloat(),5.f);
    g.setColour(pulse::look::c(0xff3d454e));
    g.drawRoundedRectangle(faderBed.toFloat().reduced(.5f),5.f,1.f);
   }
   if(selected){g.setColour(pulse::look::c(0x30c4f58a));g.fillRoundedRectangle(bounds.withHeight((float)name.getBottom()+2.f).reduced(2.f),4.f);
    g.setColour(pulse::look::c(0xffc4f58a));g.drawRoundedRectangle(bounds.reduced(.5f),5.f,1.6f);}
   PulseMeter::drawStereoHold(g,meterBounds,peak[0],peak[1],hold);
  }
  void mouseDown(const juce::MouseEvent& ev)override{if(approved&&ev.mods.isPopupMenu()&&onMenu){onMenu();return;}if(hold.clip&&meterBounds.expanded(2).contains(ev.getPosition())){hold.clip=false;repaint(meterBounds);}}
 };

 class SendControls final : public juce::Component {
  std::array<juce::Label,2> labels;
  std::array<juce::Slider,2> sliders;
 public:
  SendControls(std::array<float,2> values,bool returnsEnabled,std::function<void(int,float)> change){
   const char* names[]={"Reverb send","Delay send"};
   for(int i=0;i<2;++i){
    auto& slider=sliders[i];
    labels[i].setText(names[i],juce::dontSendNotification);
    slider.setRange(0.,100.,1.);
    slider.setTextValueSuffix("%");
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,54,22);
    slider.setTitle(names[i]);
    slider.setValue(values[i]*100,juce::dontSendNotification);
    slider.onValueChange=[this,i,change]{change(i,(float)(sliders[i].getValue()/100.0));};
    addAndMakeVisible(labels[i]);
    addAndMakeVisible(slider);
   }
   setTitle(returnsEnabled?"Track effect sends":"Track effect sends · returns off");
   setSize(245,returnsEnabled?105:132);
   enabled=returnsEnabled;
  }
  void resized()override{
   auto bounds=getLocalBounds().reduced(8);
   for(int i=0;i<2;++i){
    labels[i].setBounds(bounds.removeFromTop(20));
    sliders[i].setBounds(bounds.removeFromTop(25));
   }
  }
  void paint(juce::Graphics& g)override{
   if(enabled)return;
   g.setColour(PulseTheme::muted);
   g.setFont(PulseTheme::font(11));
   g.drawFittedText("Enable sends in Mastering to hear the returns.",
    getLocalBounds().reduced(8).removeFromBottom(25),juce::Justification::centredLeft,1);
  }
 private:
  bool enabled=true;
 };

 Engine& engine;
 TimelineArrangementPage& arrangement;
 juce::OwnedArray<Strip> strips;
 juce::Component deck;
 juce::Viewport viewport;
 juce::Label empty;
 const pulse::TimelineSource* source=nullptr;
 int selection=-1;
 int pitch=91;

 void edit(int track,const std::function<void(pulse::TimelineTrackMix&)>& update){
  if(arrangement.updateTrackMix(source,track,update))
   source=engine.timeline.get();
  refresh();
 }

 void addStrip(int track){
  auto* strip=strips.add(new Strip);
  deck.addAndMakeVisible(strip);
  strip->name.onClick=[this,track]{arrangement.selectFromMixer(track);refresh();};
  auto bindSlider=[this,track](juce::Slider& slider,const pulse::TimelineSource*& dragSource,bool isGain){
   auto* control=&slider;
   auto commit=[this,track,control,isGain](const pulse::TimelineSource* expected){
    if(!source||source!=expected||source!=engine.timeline.get())return;
    const auto value=(float)control->getValue();
    const auto current=arrangement.displayMix(track);   // Phase 4A: the Main channel's mix for a linked track
    const auto& model=source->session().tracks[(std::size_t)track];
    const bool linked=arrangement.trackLinked(track);
    if(isGain){
     const bool automated=!linked&&!model.gainAutomation.empty();
     const auto gain=automated?current.automationGainTrim:current.gain;
     if(std::abs(juce::Decibels::gainToDecibels(gain,-60.f)-value)<.009f)return;
     edit(track,[value,automated](auto& t){
      (automated?t.automationGainTrim:t.gain)=juce::Decibels::decibelsToGain(value,-60.f);
     });
    }else{
     const bool automated=!linked&&!model.panAutomation.empty();
     if(std::abs((automated?current.automationPanOffset:current.pan)-value)<.009f)return;
     edit(track,[value,automated](auto& t){(automated?t.automationPanOffset:t.pan)=value;});
    }
   };
   slider.onDragStart=[this,&dragSource]{dragSource=source;};
   slider.onDragEnd=[&dragSource,commit]{
    const auto* expected=std::exchange(dragSource,nullptr);
    commit(expected);
   };
   slider.onValueChange=[this,&dragSource,commit]{commit(dragSource?dragSource:source);};
  };
  bindSlider(strip->gain,strip->gainDragSource,true);
  bindSlider(strip->pan,strip->panDragSource,false);
  strip->mute.onClick=[this,track]{edit(track,[](auto& t){t.mute=!t.mute;});};
  strip->solo.onClick=[this,track]{edit(track,[](auto& t){t.solo=!t.solo;});};
  strip->send.onClick=[this,track,strip]{
   if(!source||source!=engine.timeline.get()||arrangement.trackLinked(track))return;   // a linked track uses its Mixer channel's sends
   const auto* expected=source;
   juce::Component::SafePointer<ArrangementMixer> self(this);
   auto controls=std::make_unique<SendControls>(source->trackMix((std::size_t)track).sends,
    engine.sends.enabled.load(),[self,expected,track](int send,float level){
     if(self&&self->engine.timeline.get()==expected)
      self->edit(track,[send,level](auto& mix){mix.sends[send]=level;});
    });
   juce::CallOutBox::launchAsynchronously(std::move(controls),strip->send.getScreenBounds(),nullptr);
  };
  strip->effects.onClick=[this,track]{
   if(source&&source==engine.timeline.get()&&onEffects){
    arrangement.selectFromMixer(track);
    const int channel=arrangement.channelOf(track);
    onEffects(channel>=0?channel:engine.timelineRackIndex(track));   // Phase 4A: a linked track's effects are its channel's inserts
   }
  };
  strip->secondInsert.onClick=strip->effects.onClick;
  strip->arm.onClick=[this,track,strip]{arrangement.setTrackArm(track,!strip->arm.getToggleState());refresh();};
  // Approved layout: inserts and sends are on the strip's right-click menu (and the Inspector), as the design shows none.
  strip->onMenu=[this,track,strip]{juce::PopupMenu m;m.addItem(1,"Track FX / inserts...");m.addItem(2,"Sends...",strip->send.isEnabled());juce::Component::SafePointer<ArrangementMixer> self(this);
   m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(strip),[self,strip](int id){if(self==nullptr)return;if(id==1&&strip->effects.onClick)strip->effects.onClick();if(id==2&&strip->send.onClick)strip->send.onClick();});juce::ignoreUnused(track);};
 }

public:
 std::function<void(int)> onEffects;
 bool approved=false;   // approved UI (design/approved-ui/arrangement.png): wide strips, 196 px pitch
 void setApproved(bool a){if(approved==a)return;approved=a;for(auto* s:strips)s->setApproved(a);resized();}
 explicit ArrangementMixer(Engine& e,TimelineArrangementPage& page):engine(e),arrangement(page){
  viewport.setViewedComponent(&deck,false);
  viewport.setScrollBarsShown(false,true);
  addAndMakeVisible(viewport);
  addAndMakeVisible(empty);
  empty.setText("Open a committed timeline to mix its tracks.",juce::dontSendNotification);
  PulseTheme::style(empty,12,false,PulseTheme::muted);
 }

 std::vector<std::array<float,2>> captureLevels;   // illustrative dock levels for the approved captures; never set in normal use
 void refresh(){
  auto* current=engine.timeline.get();
  const auto count=current?static_cast<int>(current->session().tracks.size()):0;
  if(current!=source||count!=strips.size()){
   source=current;
   // Reuse strip instances so an edit can safely refresh inside its own handler.
   while(strips.size()<count)addStrip(strips.size());
   while(strips.size()>count)strips.removeLast();
   resized();
  }
  empty.setVisible(count==0);
  const bool editable=source!=nullptr;
  const int nextSelection=arrangement.mixerSelection();
  if(nextSelection!=selection&&nextSelection>=0){
   const int x=nextSelection*pitch;
   const auto visible=viewport.getViewArea();
   if(x<visible.getX()||x+pitch>visible.getRight())
    viewport.setViewPosition(x,0);
  }
  selection=nextSelection;
  for(int i=0;i<count;++i){
   auto& strip=*strips[i];
   const auto& track=source->session().tracks[(std::size_t)i];
   const auto mix=arrangement.displayMix(i);const int channel=arrangement.channelOf(i);
   strip.name.setButtonText(track.name);
   strip.trackColour=arrangement.mixerTrackColour((std::size_t)i);
   auto describeInsert=[&](juce::TextButton& button,int index,const juce::String& emptyLabel){
    const auto& insert=(channel>=0?engine.channelInserts[channel]:*track.inserts).slots[(std::size_t)index];
    const bool bypassed=insert.plugin&&insert.bypass.load();
    const auto name=insert.plugin?insert.plugin->getName():emptyLabel;
    button.setButtonText(name);
    button.setToggleState(insert.plugin&&!bypassed,juce::dontSendNotification);
    const int state=insert.plugin?(bypassed?2:1):0;// shared insert-slot look (ConsoleLook)
    if(index>0||insert.plugin){if((int)button.getProperties().getWithDefault("insertState",-1)!=state){button.getProperties().set("insertState",state);button.repaint();}}
    else if(button.getProperties().contains("insertState")){button.getProperties().remove("insertState");button.repaint();}
    button.setTooltip("Open this track's insert rack · slot "+juce::String(index+1)
        +(insert.plugin?": "+name+(bypassed?" (bypassed)":""):" (empty)"));
   };
   describeInsert(strip.effects,0,"Track FX");
   describeInsert(strip.secondInsert,1,"+ Insert");
   const bool gainAutomated=channel<0&&!track.gainAutomation.empty();
   const bool panAutomated=channel<0&&!track.panAutomation.empty();
   strip.send.setEnabled(editable&&channel<0);strip.send.setTooltip(channel>=0?"Sends are on this track's Mixer channel":"Open this track's reverb and delay sends");
   strip.gain.setEnabled(editable);
   strip.pan.setEnabled(editable);
   strip.mute.setEnabled(editable);
   strip.solo.setEnabled(editable);
   strip.gain.setTooltip(channel>=0?"Mixer channel fader (shared with the Mixer)":gainAutomated?"Gain trim over the track's automation envelope":"Track gain");
   strip.pan.setTooltip(panAutomated?"Pan offset over the track's automation envelope":"Track pan");
   if(!strip.gain.isMouseButtonDown())
    strip.gain.setValue(juce::Decibels::gainToDecibels(gainAutomated?mix.automationGainTrim:mix.gain,-60.f),juce::dontSendNotification);
   if(!strip.pan.isMouseButtonDown())strip.pan.setValue(panAutomated?mix.automationPanOffset:mix.pan,juce::dontSendNotification);
   strip.mute.setToggleState(mix.mute,juce::dontSendNotification);
   strip.solo.setToggleState(mix.solo,juce::dontSendNotification);
   strip.setApproved(approved);if(approved){const bool v=channel>=0;if(strip.arm.isVisible()!=v){strip.arm.setVisible(v);strip.resized();}strip.arm.setEnabled(v&&engine.canEditInserts());strip.arm.setToggleState(v&&engine.ch[channel].recordArm.load(),juce::dontSendNotification);
    {const auto t=pulse::strip::approvedDb(strip.gain.getValue(),strip.gain.getMinimum());if(t!=strip.readoutText){strip.readoutText=t;strip.repaint(strip.readoutArea);}}}
   auto peak=engine.transport.isPlaying()&&!engine.clipLoop?source->trackPeak((std::size_t)i):std::array<float,2>{};
   if(i<(int)captureLevels.size())peak=captureLevels[(size_t)i];   // screenshot sample only (UiAudit); empty otherwise
   const bool selected=i==selection;
   const bool selectionChanged=strip.selected!=selected;
   strip.selected=selected;
   strip.peak=peak;strip.hold.update(peak[0],peak[1]);
   if(selectionChanged){strip.repaint();strip.meterGate.invalidate();}
   else{pulse::DisplaySignature sig;PulseMeter::sign(sig,strip.meterBounds,peak[0],peak[1],strip.hold);strip.meterGate.repaintIfChanged(strip,sig,strip.meterBounds);}
  }
 }

 void resized()override{
  viewport.setBounds(getLocalBounds());
  empty.setBounds(getLocalBounds().reduced(8).removeFromTop(32));
  const int height=std::max(0,getHeight()-viewport.getScrollBarThickness());
  pitch=approved?196:juce::jlimit(78,140,getWidth()/std::max(1,strips.size()));
  deck.setSize(std::max(getWidth(),strips.size()*pitch),height);
  for(int i=0;i<strips.size();++i)strips[i]->setBounds(i*pitch+(approved?0:1),approved?0:1,pitch-(approved?16:4),std::max(0,height-(approved?4:2)));
 }

 bool exerciseTrackControls(){
  if(strips.size()<2||!source||!engine.canEditInserts())return false;
  auto& strip=*strips[1];
  strip.name.onClick();
  if(arrangement.mixerSelection()!=1)return false;
  strip.gain.setValue(-6,juce::sendNotificationSync);
  strip.pan.setValue(.25,juce::sendNotificationSync);
  strip.mute.onClick();
  strip.solo.onClick();
  engine.enabled=true;
  strip.mute.onClick();
  engine.enabled=false;
  refresh();
  const auto otherTrack=engine.timeline->trackMix(0);
  const auto track=engine.timeline->trackMix(1);
  return std::abs(track.gain-juce::Decibels::decibelsToGain(-6.f))<.001f
      &&track.pan==.25f&&!track.mute&&track.solo
      &&otherTrack.gain==1.f&&!otherTrack.mute&&!otherTrack.solo
      &&!strip.mute.getToggleState()&&strip.solo.getToggleState();
 }
 bool exerciseSelectedEffects(){
  const int track=arrangement.mixerSelection();
  if(!juce::isPositiveAndBelow(track,strips.size()))return false;
  auto& strip=*strips[track];
  (strip.secondInsert.isVisible()?strip.secondInsert:strip.effects).onClick();
  return true;
 }
};
