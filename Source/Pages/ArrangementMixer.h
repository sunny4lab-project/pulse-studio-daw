#pragma once
#include "TimelineArrangementPage.h"
#include "../UI/VerticalStereoMeter.h"
#include <utility>

class ArrangementMixer final : public juce::Component {
 class Strip final : public juce::Component {
 public:
  juce::TextButton name, mute{"M"}, solo{"S"}, effects;
  juce::Slider gain, pan;
  std::array<float,2> peak{};
  juce::Colour trackColour=PulseTheme::muted;
  const pulse::TimelineSource* gainDragSource=nullptr;
  const pulse::TimelineSource* panDragSource=nullptr;
  bool selected=false;

  Strip(){
   for(auto* child:std::array<juce::Component*,6>{&name,&mute,&solo,&effects,&gain,&pan})
    addAndMakeVisible(child);
   gain.setSliderStyle(juce::Slider::LinearVertical);
   gain.setRange(-60,juce::Decibels::gainToDecibels(4.0),.01);
   gain.setSkewFactorFromMidPoint(-12);
   gain.setTextBoxStyle(juce::Slider::TextBoxBelow,true,53,16);
   gain.setTextValueSuffix(" dB");
   gain.setTooltip("Track gain. Commit on release while audio is stopped.");
   pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
   pan.setRange(-1,1,.01);
   pan.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   pan.setDoubleClickReturnValue(true,0);
   pan.setTooltip("Track pan. Commit on release while audio is stopped.");
   mute.setTooltip("Mute arrangement track");
   solo.setTooltip("Solo arrangement track");
  }
  void resized()override{
   auto area=getLocalBounds().reduced(4);
   name.setBounds(area.removeFromTop(23));
   effects.setBounds(area.removeFromTop(22));
   auto switches=area.removeFromBottom(23);
   mute.setBounds(switches.removeFromLeft(switches.getWidth()/2).reduced(1));
   solo.setBounds(switches.reduced(1));
   pan.setBounds(area.removeFromTop(std::min(27,area.getHeight()/3)));
   area.removeFromRight(16);
   gain.setBounds(area);
  }
  void paint(juce::Graphics& g)override{
   g.setColour(selected?PulseTheme::active:PulseTheme::panel);
   g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),4.f);
   g.setColour(selected?PulseTheme::cyan:PulseTheme::border);
   g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),4.f,1.f);
   g.setColour(trackColour);
   g.fillRect(getLocalBounds().reduced(5,1).removeFromTop(2));
   PulseMeter::drawStereo(g,{getWidth()-18,gain.getY()+2,13,std::max(0,gain.getHeight()-18)},peak[0],peak[1]);
  }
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

 void edit(int track,const std::function<void(pulse::TimelineTrack&)>& update){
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
    const auto& current=source->session().tracks[(std::size_t)track];
    if(isGain){
     if(std::abs(juce::Decibels::gainToDecibels(current.gain,-60.f)-value)<.009f)return;
     edit(track,[value](auto& t){t.gain=juce::Decibels::decibelsToGain(value,-60.f);});
    }else if(std::abs(current.pan-value)>=.009f){
     edit(track,[value](auto& t){t.pan=value;});
    }
   };
   slider.onDragStart=[this,&dragSource]{dragSource=source;};
   slider.onDragEnd=[&dragSource,commit]{
    const auto* expected=std::exchange(dragSource,nullptr);
    commit(expected);
   };
   slider.onValueChange=[this,&dragSource,commit]{if(!dragSource)commit(source);};
  };
  bindSlider(strip->gain,strip->gainDragSource,true);
  bindSlider(strip->pan,strip->panDragSource,false);
  strip->mute.onClick=[this,track]{edit(track,[](auto& t){t.mute=!t.mute;});};
  strip->solo.onClick=[this,track]{edit(track,[](auto& t){t.solo=!t.solo;});};
  strip->effects.onClick=[this,track]{
   if(source&&source==engine.timeline.get()&&onEffects){
    arrangement.selectFromMixer(track);
    onEffects(source->session().tracks[(std::size_t)track].bus);
   }
  };
 }

public:
 std::function<void(int)> onEffects;
 explicit ArrangementMixer(Engine& e,TimelineArrangementPage& page):engine(e),arrangement(page){
  viewport.setViewedComponent(&deck,false);
  viewport.setScrollBarsShown(false,true);
  addAndMakeVisible(viewport);
  addAndMakeVisible(empty);
  empty.setText("Open a committed timeline to mix its tracks.",juce::dontSendNotification);
  PulseTheme::style(empty,12,false,PulseTheme::muted);
 }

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
  const bool editable=source&&engine.canEditInserts();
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
   strip.name.setButtonText(track.name);
   strip.trackColour=arrangement.mixerTrackColour((std::size_t)i);
   strip.effects.setButtonText(track.bus<0?"Master FX":"Bus "+juce::String(track.bus+1)+" FX");
   const int rackIndex=track.bus<0?engine.rackCount():engine.channelCount()+track.bus;
   const auto& firstInsert=engine.rackAt(rackIndex).slots[0];
   juce::String description="Open the insert rack for this track's output route";
   if(firstInsert.plugin)
    description+="\nSlot 1: "+firstInsert.plugin->getName()+(firstInsert.bypass.load()?" (bypassed)":"");
   strip.effects.setTooltip(description);
   const bool gainEditable=editable&&track.gainAutomation.empty();
   const bool panEditable=editable&&track.panAutomation.empty();
   strip.gain.setEnabled(gainEditable);
   strip.pan.setEnabled(panEditable);
   strip.mute.setEnabled(editable);
   strip.solo.setEnabled(editable);
   strip.gain.setTooltip(track.gainAutomation.empty()?"Track gain · stop audio to edit":"Gain follows track automation");
   strip.pan.setTooltip(track.panAutomation.empty()?"Track pan · stop audio to edit":"Pan follows track automation");
   if(!strip.gain.isMouseButtonDown())
    strip.gain.setValue(juce::Decibels::gainToDecibels(track.gain,-60.f),juce::dontSendNotification);
   if(!strip.pan.isMouseButtonDown())strip.pan.setValue(track.pan,juce::dontSendNotification);
   strip.mute.setToggleState(track.mute,juce::dontSendNotification);
   strip.solo.setToggleState(track.solo,juce::dontSendNotification);
   strip.peak=engine.transport.isPlaying()&&!engine.clipLoop?source->trackPeak((std::size_t)i):std::array<float,2>{};
   strip.selected=i==selection;
   strip.repaint();
  }
 }

 void resized()override{
  viewport.setBounds(getLocalBounds());
  empty.setBounds(getLocalBounds().reduced(8).removeFromTop(32));
  const int height=std::max(0,getHeight()-viewport.getScrollBarThickness());
  pitch=juce::jlimit(78,146,getWidth()/std::max(1,strips.size()));
  deck.setSize(std::max(getWidth(),strips.size()*pitch),height);
  for(int i=0;i<strips.size();++i)strips[i]->setBounds(i*pitch+1,1,pitch-3,std::max(0,height-2));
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
  const auto& otherTrack=engine.timeline->session().tracks[0];
  const auto& track=engine.timeline->session().tracks[1];
  return std::abs(track.gain-juce::Decibels::decibelsToGain(-6.f))<.001f
      &&track.pan==.25f&&track.mute&&track.solo
      &&otherTrack.gain==1.f&&!otherTrack.mute&&!otherTrack.solo
      &&strip.mute.getToggleState()&&strip.solo.getToggleState();
 }
};
