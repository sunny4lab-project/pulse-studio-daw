#pragma once
#include "PluginSandbox.h"
#include "PluginSafety.h"
#include "AudioEngine.h"

namespace pulse {
// Version 9 adds broadcast master FX. Version 12 adds broadcast bus and track FX.
// A failed restore leaves the running rack untouched.
class PluginProject {
 static constexpr int maxStateBytes=16*1024*1024;
 static constexpr int maxTotalBytes=32*1024*1024;
 
 struct Pending {std::unique_ptr<juce::AudioPluginInstance> plugin;bool bypass=false;int keyChannels=0;};
 static size_t index(int rack,int slot){return (size_t)rack*insertsPerRack+slot;}
 struct Detached {
  Engine& engine;bool attached;
  explicit Detached(Engine& e):engine(e),attached(e.started){if(attached)engine.devices.removeAudioCallback(&engine);}
  ~Detached(){if(attached)engine.devices.addAudioCallback(&engine);}
 };
public:
 // Prepare an independent rack before publishing a duplicate. Only the source rack is gated
 // briefly during state capture. Device ports always need fresh approval.
 static juce::String cloneChannel(Engine& e,int channel,std::unique_ptr<InsertRack>& copy){
  if(!e.canEditInserts()||channel<0||channel>=e.channelCount())return "Channel is unavailable.";
  auto& src=e.rackAt(channel);
  auto result=std::make_unique<InsertRack>();result->visibleSlots=src.visibleSlots;
  const auto prep=e.pluginPreparation();
  int latency=0;
  try{
   for(int i=0;i<insertsPerRack;++i){
    auto& from=src.slots[i];if(!from.plugin)continue;
    auto& to=result->slots[i];auto desc=from.plugin->getPluginDescription();
    juce::MemoryBlock state;
    bool captured=false;
    if(!e.editInsertGraph(channel,[&]{
     try{from.plugin->getStateInformation(state);captured=true;}catch(...){}
    })||!captured)return "Could not read effect state.";
    if(state.getSize()>maxStateBytes)return "Effect state exceeds project size limit.";
    juce::String error;
    if(desc.pluginFormatName==hwinsert::ExternalInsert::formatName()){
     int send=0,ret=0,delay=0;
     if(!hwinsert::ExternalInsert::parse(desc.fileOrIdentifier,send,ret,delay))return "Invalid external insert.";
     to.plugin=std::make_unique<hwinsert::ExternalInsert>(e.deviceIo,send,ret,delay);
    }else if(dynamic_cast<sandbox::SandboxedPlugin*>(from.plugin.get()))
     to.plugin=sandbox::SandboxedPlugin::create(desc,prep.sampleRate,prep.blockSize,error);
    else{pluginsafety::LoadGuard guard(desc);to.plugin=e.pluginFormats.createPluginInstance(desc,prep.sampleRate,prep.blockSize,error);}
    if(!to.plugin)return "Cannot duplicate "+desc.name+": "+error;
    to.keyChannels=configureInsertLayout(*to.plugin,from.keyChannels>0);
    if(to.keyChannels!=from.keyChannels)return "Incompatible effect layout for "+desc.name;
    to.keySource=from.keySource.load();to.bypass=from.bypass.load();
    to.plugin->prepareToPlay(prep.sampleRate,prep.blockSize);
    to.plugin->setStateInformation(state.getData(),(int)state.getSize());
    const int n=to.plugin->getLatencySamples();to.plugin->releaseResources();
    if(n<0||n>maxRackLatency-latency)return "Effect exceeds rack latency budget.";
    latency+=n;
   }
  }catch(...){return "Could not copy effect state.";}
  copy=std::move(result);return {};
 }
 static bool hasPlugins(const Engine& e){
  for(int r=0;r<=e.lastBroadcastRackIndex();++r)for(const auto& slot:e.rackAt(r).slots)if(slot.plugin)return true;
  return false;
 }
 static juce::String save(Engine& e,juce::XmlElement& root){
  if(!e.canEditInserts())return "Stop live audio, playback and recording before saving a project.";
  juce::XmlElement plugins("Plugins");size_t total=0;
  {
   Detached detached(e);
   auto saveOne=[&](int rack,int slot,juce::AudioPluginInstance* p,bool bypass)->bool{
    if(!p)return true;
    juce::MemoryBlock state;p->getStateInformation(state);
    if(state.getSize()>maxStateBytes||total+state.getSize()>maxTotalBytes)return false;
    total+=state.getSize();auto* item=plugins.createNewChildElement("Effect");
    item->setAttribute("rack",rack);item->setAttribute("slot",slot);item->setAttribute("bypass",bypass);if(dynamic_cast<sandbox::SandboxedPlugin*>(p)!=nullptr)item->setAttribute("sandbox",true);
    item->setAttribute("state",state.toBase64Encoding());
    auto desc=p->getPluginDescription().createXml();item->addChildElement(desc.release());return true;
   };
   const int last=root.getIntAttribute("version")>=12?e.lastBroadcastRackIndex():e.broadcastRackIndex();
   for(int r=0;r<=last;++r){plugins.setAttribute("slots"+juce::String(r),e.rackAt(r).visibleSlots);for(int s=0;s<insertsPerRack;++s){auto& x=e.rackAt(r).slots[s];if(!saveOne(r,s,x.plugin.get(),x.bypass.load()))return "Plugin state exceeds project size limit.";}}
  }
  root.addChildElement(new juce::XmlElement(plugins));return {};
 }
 static juce::String restore(Engine& e,const juce::XmlElement& root,int targetCount=-1,
                             std::function<void()> beforeSwap={},int targetBroadcastTracks=-1){
  if(!e.canEditInserts())return "Stop live audio, playback and recording before opening a project.";
  auto* list=root.getChildByName("Plugins");
  if(!list&&root.getIntAttribute("version")>=2)return "Missing plugin rack section.";
  if(targetCount<0)targetCount=e.channelCount();
  if(targetBroadcastTracks<0)targetBroadcastTracks=e.independentBroadcast.size();
  const int version=root.getIntAttribute("version");
  const int masterRack=targetCount+B,broadcastRack=masterRack+1,lastRack=broadcastRack+B+targetBroadcastTracks;
  const int supportedRack=version>=12?lastRack:broadcastRack;
  const int oldMaster=targetCount+(version<3?legacyBusCount:B);
  const size_t slotCount=index(lastRack,insertsPerRack-1)+1;
  if(list&&(size_t)list->getNumChildElements()>slotCount)return "Too many plugin slots for this mixer.";
  const auto prep=e.pluginPreparation();
  std::vector<Pending> pending(slotCount);std::vector<bool> seen(slotCount,false);std::vector<int> rackLatency((size_t)lastRack+1,0),visible((size_t)lastRack+1,initialInsertSlots);size_t total=0;
  if(list&&version>=4)for(int r=0;r<=supportedRack;++r)visible[r]=juce::jlimit(initialInsertSlots,insertsPerRack,list->getIntAttribute("slots"+juce::String(r),initialInsertSlots));
  if(list)for(auto* x:list->getChildIterator()){
   int rack=x->getIntAttribute("rack",-1),slot=x->getIntAttribute("slot",-1);
   if(rack==oldMaster)rack=masterRack;
   else if(rack>=masterRack&&!(version>=9&&rack>=broadcastRack&&rack<=supportedRack))return "Project has effects on unsupported bus or broadcast racks.";
   if(!x->hasTagName("Effect")||rack<0||rack>supportedRack||slot<0||slot>=insertsPerRack||(rack==masterRack&&version<4&&slot!=0)||x->getNumChildElements()!=1)return "Invalid plugin slot in project.";
   auto i=index(rack,slot);if(seen[i])return "Duplicate plugin slot.";seen[i]=true;
   juce::PluginDescription desc;if(!desc.loadFromXml(*x->getChildElement(0))||desc.isInstrument)return "Invalid or unsupported effect description.";
   juce::MemoryBlock state;auto encoded=x->getStringAttribute("state");
   if(encoded.length()>24*1024*1024||!state.fromBase64Encoding(encoded)||state.getSize()>maxStateBytes||total+state.getSize()>maxTotalBytes)return "Invalid or oversized plugin state.";
   total+=state.getSize();if(pluginsafety::isQuarantined(desc)){pluginsafety::notices().add(pluginsafety::quarantineMessage(desc));continue;}
   juce::String error;std::unique_ptr<juce::AudioPluginInstance> p;
   if(desc.pluginFormatName==hwinsert::ExternalInsert::formatName()){int hs=0,hr=0,hl=0;   // Phase 6 hardware insert: restored unconfirmed (sends nothing)
    if(!hwinsert::ExternalInsert::parse(desc.fileOrIdentifier,hs,hr,hl)||rack>supportedRack)return "Invalid hardware insert in project.";p=std::make_unique<hwinsert::ExternalInsert>(e.deviceIo,hs,hr,hl);}
   else if(x->getBoolAttribute("sandbox",false))p=sandbox::SandboxedPlugin::create(desc,prep.sampleRate,prep.blockSize,error);
   else{pluginsafety::LoadGuard guard(desc);p=e.pluginFormats.createPluginInstance(desc,prep.sampleRate,prep.blockSize,error);}
   if(!p)return "Cannot restore "+desc.name+": "+error;
   const int keyChannels=configureInsertLayout(*p,false);
   if(keyChannels<0||p->getTotalNumOutputChannels()!=2||(keyChannels>0&&(rack>=masterRack||x->getBoolAttribute("sandbox",false))))return desc.name+" is not a stereo effect.";
   p->prepareToPlay(prep.sampleRate,prep.blockSize);p->setStateInformation(state.getData(),(int)state.getSize());
   int latency=p->getLatencySamples();p->releaseResources();
   if(rack!=masterRack){if(latency<0||latency>maxRackLatency-rackLatency[rack])return desc.name+" exceeds the per-rack latency budget.";rackLatency[rack]+=latency;}visible[rack]=std::max(visible[rack],slot+1);
   pending[i].plugin=std::move(p);pending[i].keyChannels=keyChannels;pending[i].bypass=x->getBoolAttribute("bypass",false)||pluginsafety::bypassOnNextLoad().load();
  }
  pulse::StableList<Channel> newChannels;pulse::StableList<InsertRack> newRacks;newChannels.reserve(std::max(targetCount,pulse::mixerChannelCapacity));newRacks.reserve(std::max(targetCount,pulse::mixerChannelCapacity));for(int i=0;i<targetCount;++i){newChannels.append().source=-1;newRacks.append();}
  if(!e.canEditInserts())return "Audio state changed; project was not restored.";
  {
   Detached detached(e);
   if(beforeSwap)beforeSwap();e.ch.swap(newChannels);e.channelInserts.swap(newRacks);
   for(int r=0;r<=e.lastBroadcastRackIndex();++r){auto& rack=e.rackAt(r);rack.renderFailed=false;rack.visibleSlots=visible[r];for(int s=0;s<insertsPerRack;++s){auto& src=pending[index(r,s)];auto& dst=rack.slots[s];dst.plugin=std::move(src.plugin);dst.bypass=src.bypass;dst.keyChannels=src.keyChannels;dst.keySource=-1;}}
  }
  return {};
 }
};
}
