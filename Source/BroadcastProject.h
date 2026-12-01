#pragma once
#include "AudioEngine.h"

namespace pulse {
class BroadcastProject {
 pulse::StableList<BroadcastChannel> staged;
 bool returnsOn=false;
 float autoCutDb=6.f,autoBoostDb=3.f;
 float reverbLevel=.25f,delayLevel=.25f;
 std::array<float,B> reverb{},delay{};
public:
 int trackCount()const noexcept{return staged.size();}
 static void save(const Engine& engine,juce::XmlElement& root){
  const auto& effects=engine.broadcastSends;
  root.setAttribute("broadcastAutoCutDb",(double)engine.broadcastAutoCutDb);
  root.setAttribute("broadcastAutoBoostDb",(double)engine.broadcastAutoBoostDb);
  root.setAttribute("broadcastReturns",effects.enabled.load());
  root.setAttribute("broadcastReverbReturn",(double)effects.reverbReturn.load());
  root.setAttribute("broadcastDelayReturn",(double)effects.delayReturn.load());
  for(int bus=0;bus<B;++bus){
   root.setAttribute("broadcastReverb"+juce::String(bus),(double)effects.reverbSend[bus].load());
   root.setAttribute("broadcastDelay"+juce::String(bus),(double)effects.delaySend[bus].load());
  }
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
   xml->setAttribute("reverbSend",(double)track.broadcastReverbSend.load());
   xml->setAttribute("delaySend",(double)track.broadcastDelaySend.load());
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
    const double reverbSend=xml->getDoubleAttribute("reverbSend",0),delaySend=xml->getDoubleAttribute("delaySend",0);
    if(!std::isfinite(reverbSend)||reverbSend<0||reverbSend>1
       ||!std::isfinite(delaySend)||delaySend<0||delaySend>1
       ||!xml->hasTagName("Track")||xml->getNumChildElements()!=0
       ||input<-1||input>=4096||right<-1||right>=4096||bus<0||bus>=B||role<1||role>7
       ||!std::isfinite(gain)||gain<0||gain>1.5||!std::isfinite(pan)||std::abs(pan)>1)
     return "Invalid independent broadcast track.";
    auto& track=next.append();
    track.inserts=std::make_shared<InsertRack>();
    track.broadcastName=xml->getStringAttribute("name","BC "+juce::String(next.size())).substring(0,100);
    track.broadcastSource=input;track.broadcastRightSource=right;track.broadcastBus=bus;
    track.bus=bus;
    track.broadcastGain=(float)gain;track.broadcastPan=(float)pan;
    track.broadcastReverbSend=(float)reverbSend;
    track.broadcastDelaySend=(float)delaySend;
    track.broadcastMute=xml->getBoolAttribute("mute",true);
    track.broadcastSolo=xml->getBoolAttribute("solo",false);
    track.broadcastLock=xml->getBoolAttribute("lock",false);
    track.mixRole=role;
    const auto colour=(std::uint32_t)xml->getIntAttribute("colour",(int)0xffb6c8d9u);
    if(validChannelColour(colour))track.customColour=colour;
    track.automaticColour=xml->getBoolAttribute("automaticColour",true);
   }
  }
  auto gain=[&](const juce::String& attr,float fallback){
   const double value=root.getDoubleAttribute(attr,fallback);
   return std::isfinite(value)?(float)juce::jlimit(0.0,1.0,value):fallback;
  };
  const auto limit=[&](const juce::String& attr,float fallback,float max){
   const double value=root.getDoubleAttribute(attr,fallback);
   return std::isfinite(value)?(float)juce::jlimit(0.0,(double)max,value):fallback;
  };
  autoCutDb=limit("broadcastAutoCutDb",6.f,12.f);
  autoBoostDb=limit("broadcastAutoBoostDb",3.f,6.f);
  returnsOn=root.getBoolAttribute("broadcastReturns",false);
  reverbLevel=gain("broadcastReverbReturn",.25f);
  delayLevel=gain("broadcastDelayReturn",.25f);
  for(int bus=0;bus<B;++bus){
   reverb[bus]=gain("broadcastReverb"+juce::String(bus),0.f);
   delay[bus]=gain("broadcastDelay"+juce::String(bus),0.f);
  }
  staged.swap(next);
  return {};
 }
 // Project restore calls this while the audio callback is detached.
 void apply(Engine& engine)noexcept{
  engine.independentBroadcast.swap(staged);
  engine.broadcastAutoCutDb=autoCutDb;
  engine.broadcastAutoBoostDb=autoBoostDb;
  auto& effects=engine.broadcastSends;
  effects.enabled=returnsOn;
  effects.reverbReturn=reverbLevel;
  effects.delayReturn=delayLevel;
  for(int bus=0;bus<B;++bus){effects.reverbSend[bus]=reverb[bus];effects.delaySend[bus]=delay[bus];}
 }
};
}
