#pragma once
// Phase 1 corrective (P1-ARCH-01): Main Master, Broadcast Master, AUX and Broadcast copy outputs in the project file.
// Plain attributes on <PulseProject>; the child-element count and the project version are unchanged.
//
// New layout (marked by "bcMasterPair"): masterPair, bcMasterPair, bcMasterGain, bcMasterMute, auxPair0..2, bcCopyPair0..1.
//
// Legacy layout (no "bcMasterPair"): AUX 1 carried the Broadcast output ("Broadcast 1 (AUX 1)"), with its level as the
// programme output gain, and every output needed arming. Migration, reported to the operator, never silent:
//  - The Broadcast Master takes AUX 1's pair and level. Nothing is assigned that the project did not already name.
//  - AUX 1 keeps its sends and level as an ordinary AUX mix with no output (its pair now carries Broadcast).
//  - An AUX 2/3 that is still on its old default pair and has no send at all could never carry audio: it is unassigned,
//    which frees the outputs. An AUX with sends, or one the operator moved to another pair, keeps its pair.
//  - Pairs that would collide are dropped, as before. Arming was never saved, so nothing else changes.
#include "AudioEngine.h"

namespace pulse {
struct OutputProject {
 static void save(const Engine& e,juce::XmlElement& root){
  root.setAttribute("masterPair",e.masterPair.load());
  root.setAttribute("bcMasterPair",e.broadcastPair.load());
  root.setAttribute("bcMasterGain",(double)e.broadcastMasterGain.load());
  root.setAttribute("bcMasterMute",e.broadcastMasterMute.load());
  for(int a=0;a<auxMixCount;++a)root.setAttribute("auxPair"+juce::String(a),e.auxPair[(size_t)a].load());
  for(int c=0;c<Engine::broadcastCopyCount;++c){root.setAttribute("bcCopyPair"+juce::String(c),e.broadcastCopyPair[(size_t)c].load());root.setAttribute("bcCopyGain"+juce::String(c),(double)e.broadcastCopyGain[(size_t)c].load());}
 }
 static bool isLegacy(const juce::XmlElement& root){return !root.hasAttribute("bcMasterPair");}
 // Called with audio stopped, after output targets (custom slots) are restored. Returns the operator notes.
 static juce::StringArray load(Engine& e,const juce::XmlElement& root){
  juce::StringArray notes;
  auto pairAttr=[&](const juce::String& name,int fallback){return juce::jlimit(-1,maxOutputChannels/2-1,root.getIntAttribute(name,fallback));};
  auto gainAttr=[&](const juce::String& name,double fallback){const double v=root.getDoubleAttribute(name,fallback);return std::isfinite(v)?(float)juce::jlimit(0.0,1.0,v):(float)fallback;};
  auto label=[&](int p){return e.targetName(p);};
  e.masterPair=pairAttr("masterPair",0);
  const bool legacy=isLegacy(root);
  std::array<int,auxMixCount> aux{};int broadcast=-1;float broadcastGain=1.f;bool broadcastMute=false;
  if(legacy){
   for(int a=0;a<auxMixCount;++a)aux[(size_t)a]=pairAttr("auxPair"+juce::String(a),a+1);   // pre-Phase-1 defaults were Out 3/4, 5/6, 7/8
   broadcast=aux[0];broadcastGain=gainAttr("auxGain0",0.25);aux[0]=-1;
   auto hasSends=[&](int a){for(int b=0;b<B;++b)if(root.getDoubleAttribute("auxSend"+juce::String(b)+"_"+juce::String(a),0.0)>0.0)return true;return false;};
   if(broadcast>=0)notes.add("Project from an earlier version: the Broadcast output (AUX 1) on "+label(broadcast)+" is now the Broadcast Master output. It plays as soon as the device runs; there is no arming.");
   else notes.add("Project from an earlier version: Broadcast had no output, so the Broadcast Master is set to No output (it still processes internally).");
   if(hasSends(0))notes.add("AUX 1 sends were kept, but AUX 1 now has no output because its pair carries the Broadcast Master. Assign AUX 1 an output in Outputs if it fed a monitor.");
   for(int a=1;a<auxMixCount;++a)if(aux[(size_t)a]==a+1&&!hasSends(a)){notes.add("AUX "+juce::String(a+1)+" had no sends and was on its old default output ("+label(a+1)+"); that output was released. AUX mixes are optional now.");aux[(size_t)a]=-1;}
  }else{
   broadcast=pairAttr("bcMasterPair",-1);broadcastGain=gainAttr("bcMasterGain",1.0);broadcastMute=root.getBoolAttribute("bcMasterMute",false);
   for(int a=0;a<auxMixCount;++a)aux[(size_t)a]=pairAttr("auxPair"+juce::String(a),-1);
  }
  if(broadcast>=0&&e.pairsOverlap(broadcast,e.masterPair.load())){notes.add("The Broadcast Master output collided with Main and was set to No output.");broadcast=-1;}
  e.broadcastPair=broadcast;e.broadcastMasterGain=broadcastGain;e.broadcastMasterMute=broadcastMute;
  for(int a=0;a<auxMixCount;++a){int p=aux[(size_t)a];
   if(p>=0){bool clash=e.pairsOverlap(p,e.masterPair.load())||e.pairsOverlap(p,e.broadcastPair.load());for(int j=0;j<a;++j)clash|=e.pairsOverlap(p,e.auxPair[(size_t)j].load());
    if(clash){notes.add("AUX "+juce::String(a+1)+" collided with another output and was disabled.");p=-1;}}
   e.auxPair[(size_t)a]=p;}
  for(int c=0;c<Engine::broadcastCopyCount;++c){int p=pairAttr("bcCopyPair"+juce::String(c),-1);
   if(p>=0){bool clash=e.pairsOverlap(p,e.masterPair.load())||e.pairsOverlap(p,e.broadcastPair.load());for(auto& a:e.auxPair)clash|=e.pairsOverlap(p,a.load());for(int j=0;j<c;++j)clash|=e.pairsOverlap(p,e.broadcastCopyPair[(size_t)j].load());
    if(clash){notes.add("Broadcast copy "+juce::String(c+1)+" collided with another output and was disabled.");p=-1;}}
   e.broadcastCopyPair[(size_t)c]=p;e.broadcastCopyGain[(size_t)c]=gainAttr("bcCopyGain"+juce::String(c),1.0);}
  return notes;
 }
};
}
