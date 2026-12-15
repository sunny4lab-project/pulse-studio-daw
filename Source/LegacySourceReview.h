#pragma once
#include "SourceId.h"
#include <vector>

namespace pulse::src {
// The parsed project owns every node until the whole review is accepted or cancelled.
// Keep decisions local to each route, even when two channels used the same old number.
struct LegacyChoice {
 juce::XmlElement* node;
 juce::String attribute, where;
 int ordinal;
 bool choose(int result)const{
  if(result!=1&&result!=2)return false;
  const auto id=result==1?unpack(legacyToPacked(ordinal)):hardware(ordinal);
  node->setAttribute(attribute+"Id",encode(id));
  return true;
 }
};
inline std::vector<LegacyChoice> legacyChoices(juce::XmlElement& root){
 using juce::String;
 std::vector<LegacyChoice> out;
 auto inspect=[&](juce::XmlElement& node,const String& attr,int offset,const String& where){
  if(node.hasAttribute(attr+"Id"))return;
  const int v=node.getIntAttribute(attr,-1);
  if(v>=legacyInstrumentBase+offset&&v<legacyInstrumentEnd+offset)
   out.push_back({&node,attr,where,v-offset});
 };
 auto channels=[&](juce::XmlElement& parent,const String& group){
  int n=0;
  for(auto* c:parent.getChildIterator())if(c->hasTagName("Channel")){
   const auto label=group+" "+String(++n)+" "+c->getStringAttribute("name").substring(0,64);
   inspect(*c,"input",2,label+" Main left / mono");
   inspect(*c,"rightInput",2,label+" Main right");
   inspect(*c,"broadcastSource",0,label+" Broadcast left / mono");
   inspect(*c,"broadcastRightSource",0,label+" Broadcast right");
  }
 };
 channels(root,"Channel");
 if(auto* bc=root.getChildByName("BroadcastTracks")){
  int n=0;
  for(auto* t:bc->getChildIterator())if(t->hasTagName("Track")){
   const auto label="Broadcast track "+String(++n);
   inspect(*t,"input",0,label+" left / mono");
   inspect(*t,"rightInput",0,label+" right");
  }
 }
 if(auto* scenes=root.getChildByName("Scenes")){
  int n=0;
  for(auto* scene:scenes->getChildIterator())channels(*scene,"Scene "+String(++n)+" channel");
 }
 for(int i=0;i<root.getNumAttributes();++i){
  auto key=root.getAttributeName(i);
  if(!key.endsWith("Id")&&(key.startsWith("rtKey")||key.startsWith("rtInsKey")))
   inspect(root,key,0,"Sidechain "+key);
 }
 return out;
}
}
