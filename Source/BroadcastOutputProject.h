#pragma once
// Project attributes for the Broadcast Program Master, Output Manager and Control Room.
// Plain attributes on <PulseProject>; the project version is unchanged, older builds ignore them, and a
// project without them loads with the defaults (unity input, -1 dBTP ceiling, live mode, monitoring off).
// Phase 1: there is no arming; destination outputs are restored by OutputProject.
#include "AudioEngine.h"

namespace pulse {
struct BroadcastOutputProject {
 static void save(const Engine& e,juce::XmlElement& root){
  root.setAttribute("bcInputGain",(double)e.broadcastInputGainDb.load());
  root.setAttribute("bcCeiling",(double)e.broadcastCeilingDb.load());
  root.setAttribute("bcQualityMode",e.broadcastQualityMode.load());   // Phase 6: Broadcast Compensated mode
  root.setAttribute("bcAvAuto",e.broadcastAvAuto.load());root.setAttribute("bcVideoDelayMs",e.broadcastVideoDelayMs.load());
  root.setAttribute("bcLoudnessTarget",(double)e.broadcastLoudnessTargetLufs.load());
  for(int d=0;d<Engine::destinationCount;++d){const auto& x=e.destinations[(size_t)d];const juce::String k(d);
   root.setAttribute("bcDestName"+k,x.name);root.setAttribute("bcDestTrim"+k,(double)x.trim.load());
   root.setAttribute("bcDestMute"+k,x.mute.load());root.setAttribute("bcDestMono"+k,x.mono.load());}
  root.setAttribute("bcMonitorPair",e.monitorPair.load());root.setAttribute("bcMonitorSource",e.monitorSource.load());
  root.setAttribute("bcMonitorDestination",e.monitorDestinationIndex.load());root.setAttribute("bcMonitorLevel",(double)e.monitorLevel.load());
  root.setAttribute("bcMonitorMono",e.monitorMono.load());root.setAttribute("bcMonitorDim",e.monitorDim.load());
  root.setAttribute("bcReturnLeft",e.returnLeft.load());root.setAttribute("bcReturnRight",e.returnRight.load());
  // Phase 3 Control Room. Attributes only (the project's child-element count is validated on load).
  for(int s=1;s<cr::speakerCount;++s)root.setAttribute("bcSpeakerPair"+juce::String(s),e.controlRoomPair(s));
  root.setAttribute("bcHeadphonePair",e.headphonePair.load());root.setAttribute("bcActiveSpeaker",e.activeSpeaker.load());
  root.setAttribute("bcHeadphoneLevel",(double)e.headphoneLevel.load());root.setAttribute("bcCueToSpeakers",e.cueToSpeakers.load());
  root.setAttribute("bcDimDb",(double)e.monitorDimDb.load());root.setAttribute("bcReferenceDb",(double)e.monitorReferenceDb.load());root.setAttribute("bcReferenceSpl",e.monitorReferenceSpl.load());
  for(int i=0;i<cr::presetCount;++i){const auto& x=e.monitorPresets[(size_t)i];if(!x.used)continue;const juce::String k(i);
   root.setAttribute("bcPresetName"+k,x.name);
   root.setAttribute("bcPreset"+k,juce::StringArray{juce::String(x.source),juce::String(x.destination),juce::String(x.speaker),juce::String(x.speakerLevel,6),juce::String(x.headphoneLevel,6),
    juce::String(x.dimDb,2),juce::String((int)x.dim),juce::String((int)x.mono),juce::String((int)x.cueToSpeakers)}.joinIntoString(","));}
 }
 // Called with audio stopped, after channels and output pairs are restored.
 static void load(Engine& e,const juce::XmlElement& root){
  auto number=[&](const char* attr,double fallback,double lo,double hi){const double v=root.getDoubleAttribute(attr,fallback);return std::isfinite(v)?juce::jlimit(lo,hi,v):fallback;};
  e.broadcastInputGainDb=(float)number("bcInputGain",0,Engine::minBroadcastInputDb,Engine::maxBroadcastInputDb);
  e.broadcastCeilingDb=(float)number("bcCeiling",-1,Engine::minBroadcastCeilingDb,Engine::maxBroadcastCeilingDb);
  if(!e.setBroadcastCompensated(root.getBoolAttribute("bcQualityMode",false)))e.broadcastQualityMode=root.getBoolAttribute("bcQualityMode",false);   // re-prepares alignment (audio stopped)
  e.broadcastAvAuto=root.getBoolAttribute("bcAvAuto",false);e.broadcastVideoDelayMs=juce::jlimit(0,Engine::maxVideoDelayMs,root.getIntAttribute("bcVideoDelayMs",0));
  e.broadcastLoudnessTargetLufs=(float)number("bcLoudnessTarget",-16,-36,-6);
  for(int d=0;d<Engine::destinationCount;++d){auto& x=e.destinations[(size_t)d];const juce::String k(d);
   auto name=root.getStringAttribute("bcDestName"+k,Engine::defaultDestinationName(d)).trim().substring(0,40);if(name=="Broadcast "+juce::String(d+1))name=Engine::defaultDestinationName(d);x.name=name.isEmpty()?Engine::defaultDestinationName(d):name;   /* Phase 1: old default names follow the new roles */
   x.trim=(float)number(("bcDestTrim"+k).toRawUTF8(),1,0,1);x.mute=root.getBoolAttribute("bcDestMute"+k,false);x.mono=root.getBoolAttribute("bcDestMono"+k,false);x.clip=false;}
  // Monitor pair: kept only when it does not collide with any transmitted or FOH pair.
  int pair=juce::jlimit(-1,maxOutputChannels/2-1,root.getIntAttribute("bcMonitorPair",-1));
  if(pair>=0){if(e.pairsOverlap(pair,e.masterPair.load())||e.pairsOverlap(pair,e.broadcastPair.load()))pair=-1;for(auto& a:e.auxPair)if(e.pairsOverlap(pair,a.load()))pair=-1;for(auto& c:e.broadcastCopyPair)if(e.pairsOverlap(pair,c.load()))pair=-1;}
  e.monitorPair=pair;
  e.monitorSource=juce::jlimit(0,(int)Engine::monitorSourceCount-1,root.getIntAttribute("bcMonitorSource",Engine::monitorProgram));
  e.monitorDestinationIndex=juce::jlimit(0,Engine::destinationCount-1,root.getIntAttribute("bcMonitorDestination",0));
  e.monitorLevel=(float)number("bcMonitorLevel",.5,0,1);e.monitorMono=root.getBoolAttribute("bcMonitorMono",false);e.monitorDim=root.getBoolAttribute("bcMonitorDim",false);
  e.monitorMute=false;e.cueTarget=-1;
  // Phase 3 Control Room. Pairs that collide with a transmitted / FOH pair or an earlier Control Room pair are dropped.
  auto freePair=[&](int p,int slot){p=juce::jlimit(-1,maxOutputChannels/2-1,p);if(p>=0&&(e.transmittedUses(p)))return -1;for(int o=0;o<slot;++o)if(p>=0&&e.pairsOverlap(e.controlRoomPair(o),p))return -1;return p;};
  for(int s=1;s<cr::speakerCount;++s)e.extraSpeakerPair[(size_t)s-1]=freePair(root.getIntAttribute("bcSpeakerPair"+juce::String(s),-1),s);
  e.headphonePair=freePair(root.getIntAttribute("bcHeadphonePair",-1),cr::headphones);
  e.activeSpeaker=juce::jlimit(-1,cr::speakerCount-1,root.getIntAttribute("bcActiveSpeaker",0));
  e.cueToSpeakers=root.getBoolAttribute("bcCueToSpeakers",true);e.headphoneMute=false;
  e.monitorDimDb=cr::clampDimDb((float)number("bcDimDb",-20,-40,-6));e.monitorReferenceDb=cr::clampReferenceDb((float)number("bcReferenceDb",-10,-40,0));
  e.monitorReferenceSpl=juce::jlimit(60,100,root.getIntAttribute("bcReferenceSpl",79));
  e.headphoneLevel=(float)number("bcHeadphoneLevel",.5,0,1);
  // Safe startup: nothing opens louder than the calibrated reference level.
  {const float ref=juce::Decibels::decibelsToGain(e.monitorReferenceDb.load());e.monitorLevel=std::min(e.monitorLevel.load(),ref);e.headphoneLevel=std::min(e.headphoneLevel.load(),ref);}
  for(int i=0;i<cr::presetCount;++i){auto& x=e.monitorPresets[(size_t)i];x=cr::MonitorPreset{};const juce::String k(i);
   juce::StringArray v;v.addTokens(root.getStringAttribute("bcPreset"+k),",","");if(v.size()!=9)continue;
   auto f=[&](int j,float lo,float hi,float fb){const float y=v[j].getFloatValue();return std::isfinite(y)?juce::jlimit(lo,hi,y):fb;};
   x.used=true;x.name=root.getStringAttribute("bcPresetName"+k,"Preset "+juce::String(i+1)).trim().substring(0,32);if(x.name.isEmpty())x.name="Preset "+juce::String(i+1);
   x.source=juce::jlimit(0,(int)Engine::monitorSourceCount-1,v[0].getIntValue());x.destination=juce::jlimit(0,Engine::destinationCount-1,v[1].getIntValue());x.speaker=juce::jlimit(-1,cr::speakerCount-1,v[2].getIntValue());
   x.speakerLevel=f(3,0,1,.5f);x.headphoneLevel=f(4,0,1,.5f);x.dimDb=cr::clampDimDb(f(5,-40,-6,-20));x.dim=v[6].getIntValue()!=0;x.mono=v[7].getIntValue()!=0;x.cueToSpeakers=v[8].getIntValue()!=0;}
  // Return inputs are refused when they feed the broadcast mix (would loop the programme into itself).
  const int left=root.getIntAttribute("bcReturnLeft",-1),right=root.getIntAttribute("bcReturnRight",-1);
  if(e.setReturnInputs(juce::jlimit(-1,255,left),juce::jlimit(-1,255,right)).isNotEmpty())e.setReturnInputs(-1,-1);
 }
};
}
