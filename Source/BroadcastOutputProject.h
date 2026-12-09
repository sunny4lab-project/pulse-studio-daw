#pragma once
// Project attributes for the Broadcast Program Master, Output Manager and Control Room.
// Plain attributes on <PulseProject>; the project version is unchanged, older builds ignore them, and a
// project without them loads with the defaults (unity input, -1 dBTP ceiling, live mode, monitoring off).
// Arming is never saved: destinations always load disarmed.
#include "AudioEngine.h"

namespace pulse {
struct BroadcastOutputProject {
 static void save(const Engine& e,juce::XmlElement& root){
  root.setAttribute("bcInputGain",(double)e.broadcastInputGainDb.load());
  root.setAttribute("bcCeiling",(double)e.broadcastCeilingDb.load());
  root.setAttribute("bcQualityMode",e.broadcastQualityMode.load());
  root.setAttribute("bcLoudnessTarget",(double)e.broadcastLoudnessTargetLufs.load());
  for(int d=0;d<Engine::destinationCount;++d){const auto& x=e.destinations[(size_t)d];const juce::String k(d);
   root.setAttribute("bcDestName"+k,x.name);root.setAttribute("bcDestTrim"+k,(double)x.trim.load());
   root.setAttribute("bcDestMute"+k,x.mute.load());root.setAttribute("bcDestMono"+k,x.mono.load());}
  root.setAttribute("bcMonitorPair",e.monitorPair.load());root.setAttribute("bcMonitorSource",e.monitorSource.load());
  root.setAttribute("bcMonitorDestination",e.monitorDestinationIndex.load());root.setAttribute("bcMonitorLevel",(double)e.monitorLevel.load());
  root.setAttribute("bcMonitorMono",e.monitorMono.load());root.setAttribute("bcMonitorDim",e.monitorDim.load());
  root.setAttribute("bcReturnLeft",e.returnLeft.load());root.setAttribute("bcReturnRight",e.returnRight.load());
 }
 // Called with audio stopped, after channels and output pairs are restored.
 static void load(Engine& e,const juce::XmlElement& root){
  auto number=[&](const char* attr,double fallback,double lo,double hi){const double v=root.getDoubleAttribute(attr,fallback);return std::isfinite(v)?juce::jlimit(lo,hi,v):fallback;};
  e.broadcastInputGainDb=(float)number("bcInputGain",0,Engine::minBroadcastInputDb,Engine::maxBroadcastInputDb);
  e.broadcastCeilingDb=(float)number("bcCeiling",-1,Engine::minBroadcastCeilingDb,Engine::maxBroadcastCeilingDb);
  e.broadcastQualityMode=root.getBoolAttribute("bcQualityMode",false);
  e.broadcastLoudnessTargetLufs=(float)number("bcLoudnessTarget",-16,-36,-6);
  for(int d=0;d<Engine::destinationCount;++d){auto& x=e.destinations[(size_t)d];const juce::String k(d);
   auto name=root.getStringAttribute("bcDestName"+k,"Broadcast "+juce::String(d+1)).trim().substring(0,40);x.name=name.isEmpty()?"Broadcast "+juce::String(d+1):name;
   x.trim=(float)number(("bcDestTrim"+k).toRawUTF8(),1,0,1);x.mute=root.getBoolAttribute("bcDestMute"+k,false);x.mono=root.getBoolAttribute("bcDestMono"+k,false);x.clip=false;}
  // Monitor pair: kept only when it does not collide with any transmitted or FOH pair.
  int pair=juce::jlimit(-1,maxOutputChannels/2-1,root.getIntAttribute("bcMonitorPair",-1));
  if(pair>=0){if(pair==e.masterPair.load())pair=-1;for(auto& a:e.auxPair)if(pair==a.load())pair=-1;for(auto& c:e.broadcastCopyPair)if(pair==c.load())pair=-1;}
  e.monitorPair=pair;
  e.monitorSource=juce::jlimit(0,(int)Engine::monitorReturn,root.getIntAttribute("bcMonitorSource",Engine::monitorProgram));
  e.monitorDestinationIndex=juce::jlimit(0,Engine::destinationCount-1,root.getIntAttribute("bcMonitorDestination",0));
  e.monitorLevel=(float)number("bcMonitorLevel",.5,0,1);e.monitorMono=root.getBoolAttribute("bcMonitorMono",false);e.monitorDim=root.getBoolAttribute("bcMonitorDim",false);
  e.monitorMute=false;e.cueTarget=-1;
  // Return inputs are refused when they feed the broadcast mix (would loop the programme into itself).
  const int left=root.getIntAttribute("bcReturnLeft",-1),right=root.getIntAttribute("bcReturnRight",-1);
  if(e.setReturnInputs(juce::jlimit(-1,255,left),juce::jlimit(-1,255,right)).isNotEmpty())e.setReturnInputs(-1,-1);
 }
};
}
