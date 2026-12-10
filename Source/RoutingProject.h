#pragma once
// Phase 4 advanced routing in the project file. Plain attributes on <PulseProject> (the project's child-element count is
// validated on load); the project version is unchanged, so older builds ignore them, and a project without them loads with
// the pre-Phase-4 routing (every bus to Main, no direct outputs, post-fader sends, no sidechain keys, no loopbacks, no
// presets, routing unlocked). Arming is never saved: bus direct outputs always load disarmed, and LIVE stays off.
#include "AudioEngine.h"

namespace pulse {
struct RoutingProject {
 static void save(const Engine& e,juce::XmlElement& root){
  for(int b=0;b<B;++b){const juce::String k(b);const auto& d=e.busDirect[(size_t)b];
   if(e.busOutput[(size_t)b].load()!=routing::toMain)root.setAttribute("rtBusOut"+k,e.busOutput[(size_t)b].load());
   if(d.first.load()>=0){root.setAttribute("rtDirect"+k,d.first.load());root.setAttribute("rtDirectMono"+k,d.mono.load());}
   int pre=0;for(int a=0;a<auxMixCount;++a)if(e.auxSendPre[(size_t)(b*auxMixCount+a)].load())pre|=1<<a;
   if(pre)root.setAttribute("rtAuxPre"+k,pre);if(e.fxSendPre[(size_t)b].load())root.setAttribute("rtFxPre"+k,true);}
  for(int c=0;c<e.channelCount();++c)if(e.ch[c].keySource.load()>=0)root.setAttribute("rtKey"+juce::String(c),e.ch[c].keySource.load());
  for(int r=0;r<e.rackCount();++r)for(int s=0;s<insertsPerRack;++s){const auto& slot=e.rackAt(r).slots[(size_t)s];
   if(slot.plugin&&slot.keyChannels>0&&slot.keySource.load()>=0)root.setAttribute("rtInsKey"+juce::String(r)+"_"+juce::String(s),slot.keySource.load());}
  if(!e.loopbacks.empty()){juce::StringArray l;for(auto& [in,out]:e.loopbacks)l.add(juce::String(in)+":"+juce::String(out));root.setAttribute("rtLoopbacks",l.joinIntoString(","));}
  if(e.routingLock.load())root.setAttribute("rtLock",true);
  for(int i=0;i<routing::presetCount;++i){const auto& p=e.routingPresets[(size_t)i];if(!p.used)continue;
   root.setAttribute("rtPresetName"+juce::String(i),p.name);root.setAttribute("rtPreset"+juce::String(i),juce::String(routing::encode(p.routes,auxMixCount,Engine::broadcastCopyCount)));}
 }
 // Called with audio stopped, after channels, plug-ins, output pairs and the Control Room are restored.
 // Values out of range are dropped, a bus loop is broken to Main, a direct output that collides with another
 // destination is cleared, and loopbacks that would close a feedback loop are discarded. Returns what was changed.
 static juce::StringArray load(Engine& e,const juce::XmlElement& root){
  juce::StringArray notes;e.routingLock=false;
  std::array<int,B> target{};for(int b=0;b<B;++b){const int t=root.getIntAttribute("rtBusOut"+juce::String(b),routing::toMain);target[(size_t)b]=t;}
  if(routing::breakCycles(target)>0)notes.add("A saved bus route formed a loop or was invalid and now feeds Main.");
  for(int b=0;b<B;++b){e.busOutput[(size_t)b]=target[(size_t)b];const juce::String k(b);
   int pre=juce::jlimit(0,(1<<auxMixCount)-1,root.getIntAttribute("rtAuxPre"+k,0));for(int a=0;a<auxMixCount;++a)e.auxSendPre[(size_t)(b*auxMixCount+a)]=((pre>>a)&1)!=0;
   e.fxSendPre[(size_t)b]=root.getBoolAttribute("rtFxPre"+k,false);
   auto& d=e.busDirect[(size_t)b];d.armed=false;d.first=-1;d.mono=root.getBoolAttribute("rtDirectMono"+k,false);}
  for(int b=0;b<B;++b){auto& d=e.busDirect[(size_t)b];const int f=root.getIntAttribute("rtDirect"+juce::String(b),-1);
   if(f<0||f+(d.mono.load()?0:1)>=maxOutputChannels)continue;bool clash=false;for(int k=0;k<(d.mono.load()?1:2);++k)clash|=e.outputChannelTaken(f+k,b);
   if(clash){notes.add(busName(b)+" direct output collided with another destination and was cleared.");continue;}d.first=f;}
  for(int c=0;c<e.channelCount();++c){const int k=root.getIntAttribute("rtKey"+juce::String(c),-1);e.ch[c].keySource=k>=-1&&k<maxOutputChannels?k:-1;}
  for(int r=0;r<e.rackCount();++r)for(int s=0;s<insertsPerRack;++s){const auto name="rtInsKey"+juce::String(r)+"_"+juce::String(s);if(!root.hasAttribute(name))continue;
   const int k=root.getIntAttribute(name,-1);if(k<0||k>=maxOutputChannels)continue;if(auto error=e.setInsertKey(r,s,k);error.isNotEmpty())notes.add("Sidechain key not restored: "+error);}
  e.loopbacks.clear();
  for(auto& item:juce::StringArray::fromTokens(root.getStringAttribute("rtLoopbacks"),",","")){const int in=item.upToFirstOccurrenceOf(":",false,false).getIntValue(),out=item.fromFirstOccurrenceOf(":",false,false).getIntValue();
   if(!item.containsChar(':')||in<0||out<0||in>=maxOutputChannels||out>=maxOutputChannels)continue;e.loopbacks.push_back({in,out});
   if(e.feedbackLoop().isNotEmpty()){e.loopbacks.pop_back();notes.add("Loopback input "+juce::String(in+1)+" was discarded: it would close a feedback loop.");}}
  for(int i=0;i<routing::presetCount;++i){auto& p=e.routingPresets[(size_t)i];p={};const auto encoded=root.getStringAttribute("rtPreset"+juce::String(i));if(encoded.isEmpty())continue;
   routing::Snapshot s;if(!routing::decode(encoded.toStdString(),auxMixCount,Engine::broadcastCopyCount,4096,s)){notes.add("Routing preset "+juce::String(i+1)+" was invalid and was skipped.");continue;}
   p.used=true;p.routes=std::move(s);p.name=root.getStringAttribute("rtPresetName"+juce::String(i),"Routing "+juce::String(i+1)).trim().substring(0,32);if(p.name.isEmpty())p.name="Routing "+juce::String(i+1);}
  e.disarmAux();e.enabled=false;
  e.routingLock=root.getBoolAttribute("rtLock",false);   // last, so the keys above could be restored
  return notes;
 }
};
}
