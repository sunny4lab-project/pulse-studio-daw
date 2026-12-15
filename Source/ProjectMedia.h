#pragma once
#include "PluginSafety.h"
#include "AudioEngine.h"
#include "EditProject.h"
#include "MidiProject.h"
#include "TempoProject.h"
#include "AudioEditing.h"
#include <optional>
namespace pulse {
// Project files reference original media paths, never duplicate large WAV files.
// Open and validate every reader before changing the current session.
class ProjectMedia {
 juce::Array<juce::File> files;
 std::unique_ptr<StemSource> source;std::unique_ptr<TimelineSource> timeline;
 std::array<float,stemCount> trims{};
 std::array<bool,stemCount> mutes{};
 double cursor=0;
 static constexpr std::size_t trackStateLimit=12*1024*1024;
 static juce::String saveTrackRack(const InsertRack& rack,juce::XmlElement& track,std::size_t& total){
  auto* xml=track.createNewChildElement("TrackInserts");
  xml->setAttribute("visible",rack.visibleSlots);
  for(int i=0;i<insertsPerRack;++i){
   const auto& slot=rack.slots[i];
   if(!slot.plugin)continue;
   juce::MemoryBlock state;
   try{slot.plugin->getStateInformation(state);}catch(...){return "Unable to save a timeline effect's state.";}
   if(state.getSize()>trackStateLimit-total)return "Timeline effect state exceeds the project budget.";
   total+=state.getSize();
   auto* node=xml->createNewChildElement("Effect");
   node->setAttribute("slot",i);
   node->setAttribute("bypass",slot.bypass.load());
   if(dynamic_cast<const sandbox::SandboxedPlugin*>(slot.plugin.get())!=nullptr)node->setAttribute("sandbox",true);
   node->setAttribute("state",state.toBase64Encoding());
   node->addChildElement(slot.plugin->getPluginDescription().createXml().release());
  }
  return {};
 }
 // A plugin update can reorder parameters: keep a lane only if its recorded name still matches,
 // re-matching by name when the index moved. Lanes on empty slots are kept (the plugin may be missing).
 static void reconcileLanes(TimelineTrack& t){
  if(!t.inserts)return;
  for(auto it=t.pluginAutomation.begin();it!=t.pluginAutomation.end();){
   if(it->slot==instrumentAutomationSlot){++it;continue;}   /* instrument parameter lanes: checked against the instrument when it loads */
   const auto& fx=t.inserts->slots[(size_t)juce::jlimit(0,insertsPerRack-1,it->slot)];
   if(!fx.plugin||it->name.isEmpty()){++it;continue;}
   const auto& ps=fx.plugin->getParameters();
   if(juce::isPositiveAndBelow(it->parameter,ps.size())&&ps[it->parameter]->getName(64)==it->name){++it;continue;}
   int found=-1;for(int i=0;i<ps.size();++i)if(ps[i]->getName(64)==it->name){found=i;break;}
   if(found>=0){it->parameter=found;++it;continue;}
   pluginsafety::notices().add("Automation for \""+it->name+"\" on "+t.name+" was removed: "+fx.plugin->getName()+" no longer has that parameter.");
   it=t.pluginAutomation.erase(it);
  }
 }
 static juce::String loadTrackRack(Engine& e,const juce::XmlElement& xml,TimelineTrack& track,std::size_t& total){
  if(track.inserts||xml.getNumChildElements()>insertsPerRack)return "Invalid timeline insert rack.";
  auto rack=std::make_shared<InsertRack>();
  int rackLatency=0;
  rack->visibleSlots=juce::jlimit(initialInsertSlots,insertsPerRack,xml.getIntAttribute("visible",initialInsertSlots));
  for(auto* node:xml.getChildIterator()){
   const int slot=node->getIntAttribute("slot",-1);
   if(!node->hasTagName("Effect")||slot<0||slot>=insertsPerRack||rack->slots[slot].plugin||node->getNumChildElements()!=1)
    return "Invalid or duplicate timeline effect slot.";
   juce::PluginDescription description;
   if(!description.loadFromXml(*node->getChildElement(0))||description.isInstrument)return "Unsupported timeline effect.";
   auto encoded=node->getStringAttribute("state");
   juce::MemoryBlock state;
   if(encoded.length()>static_cast<int>(trackStateLimit*2)||!state.fromBase64Encoding(encoded)||state.getSize()>trackStateLimit-total)
    return "Invalid or oversized timeline effect state.";
   total+=state.getSize();
   if(pluginsafety::isQuarantined(description)){pluginsafety::notices().add(pluginsafety::quarantineMessage(description));continue;}
   try{
    juce::String error;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    if(node->getBoolAttribute("sandbox",false))plugin=sandbox::SandboxedPlugin::create(description,timelineRate,512,error);   // crash-safe: separate process
    else{pluginsafety::LoadGuard guard(description);plugin=e.pluginFormats.createPluginInstance(description,timelineRate,512,error);}
    if(!plugin)return "Cannot restore "+description.name+": "+error;
    if(plugin->getTotalNumInputChannels()!=2||plugin->getTotalNumOutputChannels()!=2)
     return description.name+" is not a stereo effect.";
    plugin->prepareToPlay(timelineRate,512);
    plugin->setStateInformation(state.getData(),(int)state.getSize());
    const int latency=plugin->getLatencySamples();
    plugin->releaseResources();
    if(latency<0||latency>maxRackLatency-rackLatency)return description.name+" exceeds the timeline rack latency budget.";
    rackLatency+=latency;
    rack->slots[slot].plugin=std::move(plugin);
    rack->slots[slot].bypass=node->getBoolAttribute("bypass",false)||pluginsafety::bypassOnNextLoad().load();
    rack->visibleSlots=std::max(rack->visibleSlots,slot+1);
   }catch(...){return "Unable to restore timeline effect "+description.name+".";}
  }
  track.inserts=std::move(rack);
  return {};
 }
public:
 static void reconcileForTest(TimelineTrack& t){reconcileLanes(t);}
 static juce::String save(Engine& e,juce::XmlElement& root){
  root.setAttribute("mediaCount",e.stemFiles.size());
  root.setAttribute("mediaCursor",e.transport.getCurrentPosition());
  if(e.timeline){
   const auto snapshot=e.timeline->sessionWithMix();
   bool hasEffects=false;
   for(const auto& track:snapshot.tracks)for(const auto& slot:track.inserts->slots)hasEffects|=slot.plugin!=nullptr;
   std::optional<Engine::SuspendTimeline> paused;
   if(hasEffects){
    if(!e.canEditInserts()||e.clipLoop)return "Stop audio before saving timeline effect state.";
    paused.emplace(e);
   }
   std::size_t trackStateBytes=0;
   if(editproject::sessionUsesEdits(snapshot))root.setAttribute("version",std::max(root.getIntAttribute("version"),editproject::formatVersion));   // Phase 7 edits: format 17
   if(midiproject::sessionNeedsFormat(snapshot))root.setAttribute("version",std::max(root.getIntAttribute("version"),midiproject::formatVersion));   // Phase 8 MIDI: format 18
   auto* list=root.createNewChildElement("Timeline");for(const auto& t:snapshot.tracks){auto* x=list->createNewChildElement("Track");x->setAttribute("name",t.name);x->setAttribute("gain",(double)t.gain);x->setAttribute("pan",(double)t.pan);x->setAttribute("mute",t.mute);x->setAttribute("solo",t.solo);x->setAttribute("reverbSend",(double)t.sends[0]);x->setAttribute("delaySend",(double)t.sends[1]);x->setAttribute("automationGainTrim",(double)t.automationGainTrim);x->setAttribute("automationPanOffset",(double)t.automationPanOffset);x->setAttribute("instrument",t.instrument);x->setAttribute("bus",t.bus);if(t.channelUid)x->setAttribute("channelUid",(int)t.channelUid);if(t.colour)x->setAttribute("colour",juce::String::toHexString((int)t.colour));   /* Phase 4A: Main channel identity; older builds ignore it */editproject::saveTrack(t,*x);
   if(root.getIntAttribute("version")>=10){
    const auto error=saveTrackRack(*t.inserts,*x,trackStateBytes);
    if(error.isNotEmpty())return error;
   }
  if(!t.controls.empty()){std::string data;data.reserve(t.controls.size()*16);for(const auto& c:t.controls){data+=std::to_string(c.frame)+":"+std::to_string(c.type)+":"+std::to_string(c.number)+":"+std::to_string(c.value);if(c.channel!=0)data+=":"+std::to_string(c.channel);data+=" ";}x->createNewChildElement("Controls")->setAttribute("data",juce::String(data).trimEnd());}
  for(auto& n:t.notes){auto* y=x->createNewChildElement("Note");y->setAttribute("start",juce::String(n.start));y->setAttribute("length",juce::String(n.length));y->setAttribute("pitch",n.pitch);y->setAttribute("velocity",(double)n.velocity);if(n.channel!=0)y->setAttribute("channel",n.channel);}
  midiproject::save(t.midi,*x);
  auto savePoints=[&](const char* tag,const std::vector<AutomationPoint>& points){for(auto& p:points){auto* y=x->createNewChildElement(tag);y->setAttribute("frame",juce::String(p.frame));y->setAttribute("value",(double)p.value);}};savePoints("GainPoint",t.gainAutomation);for(const auto& lane:t.pluginAutomation){auto* y=x->createNewChildElement("PluginLane");y->setAttribute("slot",lane.slot);y->setAttribute("parameter",lane.parameter);y->setAttribute("name",lane.name);for(const auto& q:lane.points){auto* z=y->createNewChildElement("Point");z->setAttribute("frame",juce::String(q.frame));z->setAttribute("value",(double)q.value);}}savePoints("PanPoint",t.panAutomation);
  for(auto& c:t.clips){auto* y=x->createNewChildElement("Clip");y->setAttribute("path",c.file.getFullPathName());y->setAttribute("start",juce::String(c.start));y->setAttribute("offset",juce::String(c.offset));y->setAttribute("length",juce::String(c.length));y->setAttribute("fadeIn",juce::String(c.fadeIn));y->setAttribute("fadeOut",juce::String(c.fadeOut));y->setAttribute("gain",(double)c.gain);y->setAttribute("playRate",c.playbackRate);editproject::saveClip(c,*y);}}return {};}
  for(int i=0;i<e.stemFiles.size();++i){
   root.setAttribute("mediaPath"+juce::String(i),e.stemFiles[i].getFullPathName());
   root.setAttribute("mediaTrim"+juce::String(i),(double)e.stemTrims[i].load());
   root.setAttribute("mediaMute"+juce::String(i),e.stemMutes[i].load());
  }
  return {};
 }
 juce::String stage(Engine& e,const juce::XmlElement& root){
  int n=root.getIntAttribute("mediaCount",0);
  if(n<0||n>stemCount)return "Invalid stem count.";
  files.clear();source.reset();timeline.reset();trims.fill(1.f);mutes.fill(false);
  cursor=root.getDoubleAttribute("mediaCursor",0);if(!std::isfinite(cursor)||cursor<0)cursor=0;
  if(auto* list=root.getChildByName("Timeline")){
   if(n||root.getIntAttribute("version")<6)return "Invalid mixed timeline and legacy media section.";
   std::size_t trackStateBytes=0;
   TimelineSession model;for(auto* x:list->getChildIterator()){if(!x->hasTagName("Track"))return "Invalid timeline track.";TimelineTrack t;t.name=x->getStringAttribute("name");t.gain=(float)x->getDoubleAttribute("gain",1);t.pan=(float)x->getDoubleAttribute("pan",0);t.mute=x->getBoolAttribute("mute",false);t.solo=x->getBoolAttribute("solo",false);t.sends={(float)x->getDoubleAttribute("reverbSend",0),(float)x->getDoubleAttribute("delaySend",0)};t.automationGainTrim=(float)x->getDoubleAttribute("automationGainTrim",1);t.automationPanOffset=(float)x->getDoubleAttribute("automationPanOffset",0);t.instrument=x->getIntAttribute("instrument",0);t.bus=x->getIntAttribute("bus",-1);t.channelUid=(std::uint32_t)std::max(0,x->getIntAttribute("channelUid",0));t.colour=(std::uint32_t)x->getStringAttribute("colour").getHexValue32();editproject::loadTrack(*x,t);
    for(auto* y:x->getChildIterator()){
    {juce::String takeError;if(editproject::loadTrackChild(*y,t,root.getIntAttribute("version"),takeError)){if(takeError.isNotEmpty())return takeError;continue;}}
    if(y->hasTagName("TrackInserts")){
     if(root.getIntAttribute("version")<10)return "Timeline effects require project format 10.";
     const auto error=loadTrackRack(e,*y,t,trackStateBytes);
     if(error.isNotEmpty())return error;
     continue;
    }
    if(y->hasTagName("PluginLane")){
     if(root.getIntAttribute("version")<14)return "Plugin automation requires project format 14.";
     if(y->getIntAttribute("slot",-1)==instrumentAutomationSlot&&root.getIntAttribute("version")<16)return "Instrument automation requires project format 16.";
     if(y->getNumChildElements()>100000)return "Invalid plugin automation.";
     PluginAutomation lane;lane.slot=y->getIntAttribute("slot",-1);lane.parameter=y->getIntAttribute("parameter",-1);lane.name=y->getStringAttribute("name");
     for(auto* z:y->getChildIterator()){if(!z->hasTagName("Point"))return "Invalid plugin automation point.";lane.points.push_back({z->getStringAttribute("frame").getLargeIntValue(),(float)z->getDoubleAttribute("value",-1)});}
     t.pluginAutomation.push_back(std::move(lane));continue;
    }
    if(y->hasTagName("Controls")){if(!t.controls.empty())return "Invalid MIDI controller data.";for(auto& token:juce::StringArray::fromTokens(y->getStringAttribute("data")," ","")){MidiControl c;if(!midiproject::parseControl(token,root.getIntAttribute("version"),c))return "Invalid MIDI controller data.";t.controls.push_back(c);if(t.controls.size()>200000)return "Invalid MIDI controller data.";}continue;}
    if(y->hasTagName("Note")){MidiNote n;n.start=y->getStringAttribute("start").getLargeIntValue();n.length=y->getStringAttribute("length").getLargeIntValue();n.pitch=y->getIntAttribute("pitch",-1);n.velocity=(float)y->getDoubleAttribute("velocity",-1);
     if(y->hasAttribute("channel")){if(root.getIntAttribute("version")<midiproject::formatVersion)return "MIDI channels on notes require project format 18.";n.channel=y->getIntAttribute("channel",-1);}t.notes.push_back(n);continue;}
    if(y->hasTagName("Midi")){if(t.midi.used())return "Invalid MIDI data.";if(auto midiError=midiproject::load(*y,root.getIntAttribute("version"),t.midi);midiError.isNotEmpty())return midiError;continue;}
    if(y->hasTagName("GainPoint")||y->hasTagName("PanPoint")){AutomationPoint p;p.frame=y->getStringAttribute("frame").getLargeIntValue();p.value=(float)y->getDoubleAttribute("value",0);(y->hasTagName("GainPoint")?t.gainAutomation:t.panAutomation).push_back(p);continue;}
    auto path=y->getStringAttribute("path");if(!y->hasTagName("Clip")||!juce::File::isAbsolutePath(path))return "Invalid timeline clip path.";AudioClip c;c.file=juce::File(path);c.start=y->getStringAttribute("start").getLargeIntValue();c.offset=y->getStringAttribute("offset").getLargeIntValue();c.length=y->getStringAttribute("length").getLargeIntValue();c.fadeIn=y->getStringAttribute("fadeIn").getLargeIntValue();c.fadeOut=y->getStringAttribute("fadeOut").getLargeIntValue();c.gain=(float)y->getDoubleAttribute("gain",1);c.playbackRate=y->getDoubleAttribute("playRate",1);if(auto editError=editproject::loadClip(*y,c,root.getIntAttribute("version"));editError.isNotEmpty())return editError;t.clips.push_back(std::move(c));}reconcileLanes(t);if(auto compError=editproject::validateTrack(t);compError.isNotEmpty())return compError;model.tracks.push_back(std::move(t));}
   // Phase 8: MIDI of this arrangement is rendered with the project's tempo map (Engine::setTimeline does the same).
   {launch::TempoMap map;if(stageTempoMap(root,root.getIntAttribute("version"),map).isEmpty()){map.bpm=juce::jlimit(40,240,root.getIntAttribute("tempo",120));map.beatsPerBar=juce::jlimit(2,7,root.getIntAttribute("beats",4));model.tempo=map;}}
   // Processed clips: re-create renders missing from the cache (never in the audio callback; originals are only read).
   if(auto renderError=edit::restoreRenders(e.formats,model);renderError.isNotEmpty())return renderError;
   juce::String error;timeline=TimelineSource::create(e.formats,std::move(model),error);return timeline?juce::String():error;
  }
  if(!n)return {};
  source=std::make_unique<StemSource>(e.stemTrims,e.stemMutes);
  for(int i=0;i<n;++i){
   auto path=root.getStringAttribute("mediaPath"+juce::String(i));
   if(!juce::File::isAbsolutePath(path))return "Invalid stem file path.";
   juce::File file(path);
   if(!file.existsAsFile()||!source->add(std::unique_ptr<juce::AudioFormatReader>(e.formats.createReaderFor(file))))return "Missing or incompatible stem: "+file.getFileName();
   files.add(file);double g=root.getDoubleAttribute("mediaTrim"+juce::String(i),1);
   trims[i]=std::isfinite(g)?(float)juce::jlimit(0.0,1.0,g):1.f;
   mutes[i]=root.getBoolAttribute("mediaMute"+juce::String(i),false);
  }
  return {};
 }
 void apply(Engine& e){
  if(timeline){e.applyTimeline(std::move(timeline),cursor);return;}
  e.transport.stop();e.setTransportSource(nullptr);e.clipLoop.reset();e.timeline.reset();e.arrangementMask=0;
  for(int i=0;i<stemCount;++i){e.stemTrims[i]=trims[i];e.stemMutes[i]=mutes[i];}
  e.reader=std::move(source);e.stemFiles=files;
  if(e.reader){e.setTransportSource(e.reader.get(),e.reader->getRate());e.transport.setPosition(juce::jlimit(0.0,e.transport.getLengthInSeconds(),cursor));}
 }
};
}
