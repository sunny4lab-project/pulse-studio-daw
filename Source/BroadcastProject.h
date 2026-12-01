#pragma once
#include "AudioEngine.h"

namespace pulse {
class BroadcastProject {
 pulse::StableList<BroadcastChannel> staged;
public:
 int trackCount()const noexcept{return staged.size();}
 static void save(const Engine& engine,juce::XmlElement& root){
  if(engine.independentBroadcast.size()==0)return;
  auto* list=root.createNewChildElement("BroadcastTracks");
  for(const auto& track:engine.independentBroadcast){
   auto* xml=list->createNewChildElement("Track");
   xml->setAttribute("name",track.broadcastName);
   xml->setAttribute("input",track.broadcastSource.load());
   xml->setAttribute("rightInput",track.broadcastRightSource.load());
   xml->setAttribute("bus",track.broadcastBus.load());
   xml->setAttribute("gain",(double)track.broadcastGain.load());
   xml->setAttribute("pan",(double)track.broadcastPan.load());
   xml->setAttribute("mute",track.broadcastMute.load());
   xml->setAttribute("solo",track.broadcastSolo.load());
   xml->setAttribute("lock",track.broadcastLock.load());
   xml->setAttribute("role",track.mixRole.load());
   xml->setAttribute("colour",(int)track.customColour.load());
   xml->setAttribute("automaticColour",track.automaticColour.load());
  }
 }
 juce::String stage(const juce::XmlElement& root){
  pulse::StableList<BroadcastChannel> next;
  const auto* list=root.getChildByName("BroadcastTracks");
  if(list){
   if(root.getIntAttribute("version")<11||list->getNumChildElements()>Engine::maxIndependentBroadcastTracks)
    return "Invalid independent broadcast section.";
   for(auto* xml:list->getChildIterator()){
    const int input=xml->getIntAttribute("input",-1),right=xml->getIntAttribute("rightInput",-1);
    const int bus=xml->getIntAttribute("bus",B-1),role=xml->getIntAttribute("role",1);
    const double gain=xml->getDoubleAttribute("gain",0),pan=xml->getDoubleAttribute("pan",0);
    if(!xml->hasTagName("Track")||xml->getNumChildElements()!=0
       ||input<-1||input>=4096||right<-1||right>=4096||bus<0||bus>=B||role<1||role>7
       ||!std::isfinite(gain)||gain<0||gain>1.5||!std::isfinite(pan)||std::abs(pan)>1)
     return "Invalid independent broadcast track.";
    auto& track=next.append();
    track.inserts=std::make_shared<InsertRack>();
    track.broadcastName=xml->getStringAttribute("name","BC "+juce::String(next.size())).substring(0,100);
    track.broadcastSource=input;track.broadcastRightSource=right;track.broadcastBus=bus;
    track.bus=bus;
    track.broadcastGain=(float)gain;track.broadcastPan=(float)pan;
    track.broadcastMute=xml->getBoolAttribute("mute",true);
    track.broadcastSolo=xml->getBoolAttribute("solo",false);
    track.broadcastLock=xml->getBoolAttribute("lock",false);
    track.mixRole=role;
    const auto colour=(std::uint32_t)xml->getIntAttribute("colour",(int)0xffb6c8d9u);
    if(validChannelColour(colour))track.customColour=colour;
    track.automaticColour=xml->getBoolAttribute("automaticColour",true);
   }
  }
  staged.swap(next);
  return {};
 }
 // Project restore calls this while the audio callback is detached.
 void apply(Engine& engine)noexcept{engine.independentBroadcast.swap(staged);}
};
}
