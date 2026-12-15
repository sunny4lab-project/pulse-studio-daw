#pragma once
#include "SourceId.h"
#include "AudioEngine.h"

namespace pulse {
class BroadcastProject {
 pulse::StableList<BroadcastChannel> staged;
 bool returnsOn=false;
 float autoCutDb=6.f,autoBoostDb=3.f;
 float reverbLevel=.25f,delayLevel=.25f;
 std::array<float,B> reverb{},delay{};
 // Phase 12 inventory (BroadcastInventory.h). Root attributes only, so older readers ignore them and the project's
 // child-element count is unchanged. Absent in legacy projects: sync stays unmanaged Auto Sync (pre-Phase-12 behaviour).
 struct MainEntry{std::uint32_t uid=0;bool present=true,synced=true,excluded=false;std::uint32_t colour=0;juce::String name;};
 bool hasInventory=false;pulse::bcinv::Settings sync;std::vector<MainEntry> mains;std::vector<std::uint32_t> order;std::uint32_t nextUid=1;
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
  saveInventory(engine,root);
  if(engine.independentBroadcast.size()==0)return;
  auto* list=root.createNewChildElement("BroadcastTracks");
  for(const auto& track:engine.independentBroadcast){
   auto* xml=list->createNewChildElement("Track");
   xml->setAttribute("name",track.broadcastName);
   src::writeAttribute(*xml,"input",track.broadcastSource.load(),0);   // P3A-01: typed id + legacy integer
   src::writeAttribute(*xml,"rightInput",track.broadcastRightSource.load(),0);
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
   if(track.uid)xml->setAttribute("uid",(int)track.uid);
   if(track.originUid)xml->setAttribute("origin",(int)track.originUid);
   if(track.broadcastOrphan.load())xml->setAttribute("orphan",true);
  }
 }
 static void saveInventory(const Engine& engine,juce::XmlElement& root){
  const auto& st=engine.broadcastSync;if(!st.managed)return;
  root.setAttribute("bcSyncMode",(int)st.mode);root.setAttribute("bcSyncNames",st.names);root.setAttribute("bcSyncColours",st.colours);
  root.setAttribute("bcSyncOrder",st.order);root.setAttribute("bcSyncInputs",st.inputs);root.setAttribute("bcKeepOnMainDelete",st.keepOnMainDelete);
  root.setAttribute("bcNewGain",(double)st.newGain);root.setAttribute("bcNextUid",(int)engine.nextBroadcastUid);
  juce::StringArray mains;
  for(const auto& c:engine.ch)mains.add(juce::String((int)c.uid)+":"+(c.broadcastPresent.load()?"1":"0")+":"+(c.broadcastSynced.load()?"1":"0")+":"+(c.broadcastExcluded.load()?"1":"0")
   +":"+juce::String::toHexString((juce::int64)c.broadcastColour.load())+":"+juce::URL::addEscapeChars(c.broadcastName,true));
  root.setAttribute("bcMain",mains.joinIntoString(";"));
  juce::StringArray ids;for(auto id:engine.broadcastOrder)ids.add(juce::String((int)id));root.setAttribute("bcOrder",ids.joinIntoString(" "));
 }
 juce::String stageInventory(const juce::XmlElement& root){
  hasInventory=root.hasAttribute("bcSyncMode");mains.clear();order.clear();sync={};nextUid=1;
  if(!hasInventory)return {};
  const int mode=root.getIntAttribute("bcSyncMode",1);if(mode<0||mode>3)return "Invalid broadcast channel sync mode.";
  sync.mode=pulse::bcinv::modeFromInt(mode);sync.managed=true;
  sync.names=root.getBoolAttribute("bcSyncNames",true);sync.colours=root.getBoolAttribute("bcSyncColours",true);sync.order=root.getBoolAttribute("bcSyncOrder",true);
  sync.inputs=root.getBoolAttribute("bcSyncInputs",true);sync.keepOnMainDelete=root.getBoolAttribute("bcKeepOnMainDelete",false);
  const double g=root.getDoubleAttribute("bcNewGain",.25);sync.newGain=std::isfinite(g)?(float)juce::jlimit(0.0,1.0,g):.25f;
  nextUid=(std::uint32_t)std::max(1,root.getIntAttribute("bcNextUid",1));
  for(const auto& item:juce::StringArray::fromTokens(root.getStringAttribute("bcMain"),";","")){
   if(item.isEmpty())continue;const auto f=juce::StringArray::fromTokens(item,":","");if(f.size()!=6)return "Invalid broadcast channel inventory.";
   MainEntry m;m.uid=(std::uint32_t)f[0].getIntValue();m.present=f[1]=="1";m.synced=f[2]=="1";m.excluded=f[3]=="1";m.colour=(std::uint32_t)f[4].getHexValue64();m.name=juce::URL::removeEscapeChars(f[5]).substring(0,100);
   mains.push_back(m);nextUid=std::max(nextUid,m.uid+1);}
  for(const auto& t:juce::StringArray::fromTokens(root.getStringAttribute("bcOrder")," ",""))if(t.getIntValue()>0)order.push_back((std::uint32_t)t.getIntValue());
  for(const auto& t:staged)nextUid=std::max(nextUid,t.uid+1);
  return {};
 }
 // After the Main channels are restored (they are created afresh by the project loader).
 void applyInventory(Engine& engine){
  engine.broadcastSync=hasInventory?sync:pulse::bcinv::Settings{};engine.broadcastOrder=order;
  engine.nextBroadcastUid=std::max<std::uint32_t>(nextUid,1);
  for(int i=0;i<engine.channelCount()&&i<(int)mains.size();++i){auto& c=engine.ch[i];const auto& m=mains[(size_t)i];
   c.uid=m.uid;c.broadcastSynced=m.synced;c.broadcastExcluded=m.excluded;c.broadcastColour=m.colour;c.broadcastName=m.name;c.broadcastPresent=m.present;}
  for(auto& t:engine.independentBroadcast)if(t.uid>=engine.nextBroadcastUid)engine.nextBroadcastUid=t.uid+1;
  for(auto& c:engine.ch)if(c.uid>=engine.nextBroadcastUid)engine.nextBroadcastUid=c.uid+1;
  engine.ensureUids();engine.broadcastRows();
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
    track.broadcastSource=src::readAttribute(*xml,"input",0,-1);track.broadcastRightSource=src::readAttribute(*xml,"rightInput",0,-1);track.broadcastBus=bus;   // P3A-01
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
    track.uid=(std::uint32_t)std::max(0,xml->getIntAttribute("uid",0));track.originUid=(std::uint32_t)std::max(0,xml->getIntAttribute("origin",0));
    track.broadcastOrphan=xml->getBoolAttribute("orphan",false);track.broadcastSynced=false;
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
  return stageInventory(root);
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
