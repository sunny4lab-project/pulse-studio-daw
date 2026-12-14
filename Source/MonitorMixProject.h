#pragma once
// Phase 2 (P2-IEM-01): musician monitor mixes in the project file. Plain attributes only, so the project version and the
// child-element count are unchanged and earlier builds open the file (they ignore the mixes):
//   <PulseProject iemCount="2" iem0Name=".." iem0Pair="4" iem0Gain="1" iem0Mute="0" iem0Tap="0" iem0Post="0" ...>
//   <Channel ... iemSend0="0.5" iemPan0="-0.3"/>   (only non-zero values are written)
// Loading clears every mix first: a project without these attributes has no monitor mix.
#include "AudioEngine.h"

namespace pulse {
struct MonitorMixProject {
 static void save(const Engine& e,juce::XmlElement& root){
  int count=0;
  for(int m=0;m<iem::maxMixes;++m){const auto& x=e.iem[(size_t)m];if(!x.exists.load())continue;++count;const juce::String k="iem"+juce::String(m);
   root.setAttribute(k+"Name",x.name);root.setAttribute(k+"Pair",x.pair.load());root.setAttribute(k+"Gain",(double)x.gain.load());
   root.setAttribute(k+"Mute",x.mute.load());root.setAttribute(k+"Tap",x.tap.load());root.setAttribute(k+"Post",x.postFader.load());}
  root.setAttribute("iemCount",count);
  int c=0;
  for(auto* child:root.getChildWithTagNameIterator("Channel")){if(c>=e.channelCount())break;const auto& s=e.ch[c];
   for(int m=0;m<iem::maxMixes;++m){if(!e.iem[(size_t)m].exists.load())continue;const float send=s.iemSend[(size_t)m].load(),pan=s.iemPan[(size_t)m].load();
    if(send>0.f)child->setAttribute("iemSend"+juce::String(m),(double)send);if(pan!=0.f)child->setAttribute("iemPan"+juce::String(m),(double)pan);}
   ++c;}
 }
 // After the channels and output targets are restored. Returns operator notes (outputs that could not be kept).
 static juce::StringArray load(Engine& e,const juce::XmlElement& root,int channelCount){
  juce::StringArray notes;
  for(int m=0;m<iem::maxMixes;++m)if(e.iem[(size_t)m].exists.load())e.removeMonitorMix(m);
  if(root.getIntAttribute("iemCount",0)<=0)return notes;
  auto finite=[](double v,double lo,double hi,double fallback){return std::isfinite(v)?juce::jlimit(lo,hi,v):fallback;};
  for(int m=0;m<iem::maxMixes;++m){const juce::String k="iem"+juce::String(m);if(!root.hasAttribute(k+"Pair"))continue;
   auto& x=e.iem[(size_t)m];for(auto& c:e.ch){c.iemSend[(size_t)m]=0.f;c.iemPan[(size_t)m]=0.f;}
   x.name=root.getStringAttribute(k+"Name").substring(0,40);x.gain=(float)finite(root.getDoubleAttribute(k+"Gain",1.0),0.0,2.0,1.0);x.mute=root.getBoolAttribute(k+"Mute",false);
   x.tap=root.getIntAttribute(k+"Tap",0)==iem::tapInput?(int)iem::tapInput:(int)iem::tapChannel;x.postFader=root.getBoolAttribute(k+"Post",false);x.pair=-1;
   e.resetMix[m]=true;x.exists.store(true,std::memory_order_release);
   const int pair=juce::jlimit(-1,maxOutputChannels/2-1,root.getIntAttribute(k+"Pair",-1));
   if(pair>=0){const auto user=e.outputPairUser(pair,-1,-1,m);
    if(user.isEmpty())x.pair=pair;else notes.add("Monitor mix \""+e.monitorMixName(m)+"\": "+e.targetName(pair)+" already carries "+user+"; the mix was set to No output.");}}
  int c=0;
  for(auto* child:root.getChildWithTagNameIterator("Channel")){if(c>=channelCount||c>=e.channelCount())break;auto& s=e.ch[c];
   for(int m=0;m<iem::maxMixes;++m){if(!e.iem[(size_t)m].exists.load())continue;
    s.iemSend[(size_t)m]=(float)finite(child->getDoubleAttribute("iemSend"+juce::String(m),0.0),0.0,2.0,0.0);
    s.iemPan[(size_t)m]=(float)finite(child->getDoubleAttribute("iemPan"+juce::String(m),0.0),-1.0,1.0,0.0);}
   ++c;}
  return notes;
 }
};
}
