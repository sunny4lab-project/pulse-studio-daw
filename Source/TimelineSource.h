#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <memory>
#include "TimelineMusic.h"
#include "MixerTopology.h"
#include "InsertRack.h"
#include "PluginSandbox.h"
namespace pulse {
using Frame=juce::int64;
inline constexpr double timelineRate=48000.0;
inline constexpr Frame timelineLimit=48LL*60*60*48000;
struct AudioClip {
 juce::File file;Frame start=0,offset=0,length=0,fadeIn=0,fadeOut=0;float gain=1.f;double playbackRate=1.0;
};
// Automation of one plugin parameter in a track's insert rack. Values are the plugin's normalised
// 0..1 range. `name` records the parameter's name when it was written, so a project can check it
// still matches after a plugin update. Applied once per render block, before that slot processes.
struct PluginAutomation {
 int slot=0,parameter=0;juce::String name;std::vector<AutomationPoint> points;
};
inline constexpr int maxPluginLanes=64;
struct TimelineTrack {
 juce::String name;float gain=1.f,pan=0.f;bool mute=false,solo=false;
 std::vector<AudioClip> clips;std::vector<MidiNote> notes;std::vector<AutomationPoint> gainAutomation,panAutomation;int instrument=0,bus=-1;
 std::array<float,2> sends{};
 float automationGainTrim=1.f,automationPanOffset=0.f;
 std::shared_ptr<InsertRack> inserts;
 std::vector<PluginAutomation> pluginAutomation;
};
struct TimelineTrackMix {
 float gain=1.f,pan=0.f;
 bool mute=false,solo=false;
 std::array<float,2> sends{};
 float automationGainTrim=1.f,automationPanOffset=0.f;
 void applyTo(TimelineTrack& track)const noexcept{
  track.gain=gain;track.pan=pan;track.mute=mute;track.solo=solo;
  track.sends=sends;
  track.automationGainTrim=automationGainTrim;track.automationPanOffset=automationPanOffset;
 }
};
struct TimelineSession {
 std::vector<TimelineTrack> tracks;
 Frame length()const{Frame end=0;for(auto& t:tracks){for(auto& c:t.clips)end=std::max(end,c.start+c.length);for(auto& n:t.notes)end=std::max(end,n.start+n.length);}return end;}
 bool split(int track,int clip,Frame at){
  if(track<0||track>=(int)tracks.size())return false;auto& v=tracks[track].clips;
  if(clip<0||clip>=(int)v.size())return false;auto c=v[clip];Frame cut=at-c.start;if(cut<=0||cut>=c.length)return false;
  auto right=c;right.start=at;right.offset+=(Frame)std::llround(cut*c.playbackRate);right.length-=cut;right.fadeIn=0;right.fadeOut=std::min(right.fadeOut,right.length);
  c.length=cut;c.fadeOut=0;c.fadeIn=std::min(c.fadeIn,c.length);v[clip]=c;v.insert(v.begin()+clip+1,right);return true;
 }
 static Frame duration(const juce::AudioFormatReader& r){return (Frame)std::min((double)timelineLimit,std::floor((double)r.lengthInSamples*timelineRate/r.sampleRate));}
};
inline bool validClip(const AudioClip& c,Frame available){
 return c.start>=0&&c.start<=timelineLimit&&c.offset>=0&&c.offset<=available&&c.length>0&&std::isfinite(c.playbackRate)&&c.playbackRate>=.5&&c.playbackRate<=2&&std::ceil(c.length*c.playbackRate)<=available-c.offset&&c.length<=timelineLimit-c.start&&c.fadeIn>=0&&c.fadeOut>=0&&c.fadeIn<=c.length&&c.fadeOut<=c.length&&std::isfinite(c.gain)&&c.gain>=0&&c.gain<=4;
}
// Immutable session snapshot, rendered by the transport read-ahead thread.
// The fixed 48 kHz project clock supports mixed file rates via linear interpolation.
class TimelineSource final : public juce::PositionableAudioSource {
 struct Item {const AudioClip* clip;std::unique_ptr<juce::AudioFormatReader> reader;};
 static constexpr int renderFrames=512;
 static constexpr int mixRampFrames=480;
 struct TrackMixState {
  std::atomic<float> gain{1.f},pan{0.f};
  std::atomic<bool> mute{false},solo{false};
  std::array<std::atomic<float>,2> sends{{0.f,0.f}};
  std::atomic<float> automationGainTrim{1.f},automationPanOffset{0.f};
  // Smoothers and the sampled controls belong exclusively to the render thread.
  TimelineTrackMix sampled;
  juce::SmoothedValue<float> fader, balance, gate;
  std::array<juce::SmoothedValue<float>,2> sendLevels;
  std::array<juce::SmoothedValue<float>,insertsPerRack> insertWet;
  StereoAlignDelay alignment;
  int plannedLatency=0, appliedDelay=-1;
  std::vector<float> laneLast; // last value sent per plugin automation lane (render thread)
 };
 static_assert(std::atomic<float>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
 TimelineSession model;std::vector<Item> items;
 std::vector<TrackMixState> mixes;
 std::vector<std::size_t> trackItemEnds;
 std::vector<std::array<float,2>> blockPeaks;
 std::vector<std::array<std::atomic<float>,2>> trackPeaks;
 juce::AudioBuffer<float> trackScratch{2,renderFrames};
 juce::AudioBuffer<float> trackDry{2,renderFrames};
 juce::AudioBuffer<float> slotDry{2,renderFrames};
 juce::AudioBuffer<float> scratch{2,8194};std::atomic<Frame> position{0};Frame total=0;bool routed=false,loop=false;unsigned routeMask=0;
 std::atomic<bool> readError{false};
 bool trackSends=false;
 bool trackEffects=false,trackEffectsPrepared=false,compensateTrackEffects=false;
 std::atomic<int> preparedLatency{0};
 std::atomic<int>* reportedLatency=nullptr;
 juce::MidiBuffer trackMidi;
 public:
 // Crash-safe (separate-process) track effects: late blocks so far plus stopped helpers.
 // Export compares this before and after so a missing effect never goes unnoticed.
 std::uint64_t sandboxProblems()const{
  std::uint64_t n=0;for(const auto& t:model.tracks)if(t.inserts)for(const auto& slot:t.inserts->slots)
   if(auto* sb=dynamic_cast<const sandbox::SandboxedPlugin*>(slot.plugin.get()))n+=sb->lateBlocks()+(sb->stopped()?1000000u:0u);
  return n;}
 private:
 explicit TimelineSource(TimelineSession s):model(std::move(s)),mixes(model.tracks.size()),blockPeaks(model.tracks.size()),trackPeaks(model.tracks.size()){
  for(std::size_t i=0;i<model.tracks.size();++i)mixes[i].laneLast.assign(model.tracks[i].pluginAutomation.size(),-1.f);
  for(auto& pair:trackPeaks)for(auto& peak:pair)peak.store(0,std::memory_order_relaxed);
 }
public:
 static std::unique_ptr<TimelineSource> create(juce::AudioFormatManager& formats,TimelineSession s,juce::String& error){
  auto src=std::unique_ptr<TimelineSource>(new TimelineSource(std::move(s)));
  for(auto& t:src->model.tracks){
   if(!t.inserts)t.inserts=std::make_shared<InsertRack>();
   if(!std::isfinite(t.gain)||t.gain<0||t.gain>4||!std::isfinite(t.pan)||std::abs(t.pan)>1){error="Invalid track gain/pan.";return {};}
   if(t.bus<-1||t.bus>=10){error="Invalid arrangement bus.";return {};}
   if(t.bus>=0&&(!t.clips.empty()||!t.notes.empty()))src->routeMask|=1u<<t.bus;
   if(t.instrument<0||t.instrument>liveInstrumentVoice||!validAutomation(t.gainAutomation,timelineLimit,0,4)||!validAutomation(t.panAutomation,timelineLimit,-1,1)){error="Invalid instrument or automation.";return {};}
   if((int)t.pluginAutomation.size()>maxPluginLanes){error="Too many plugin automation lanes.";return {};}
   for(std::size_t a=0;a<t.pluginAutomation.size();++a){const auto& lane=t.pluginAutomation[a];
    if(lane.slot<0||lane.slot>=insertsPerRack||lane.parameter<0||lane.parameter>=4096||lane.points.empty()||!validAutomation(lane.points,timelineLimit,0,1)){error="Invalid plugin automation.";return {};}
    for(std::size_t b=0;b<a;++b)if(t.pluginAutomation[b].slot==lane.slot&&t.pluginAutomation[b].parameter==lane.parameter){error="Duplicate plugin automation lane.";return {};}}
   for(auto& n:t.notes)if(n.start<0||n.start>=timelineLimit||n.length<=0||n.length>timelineLimit-n.start||n.pitch<0||n.pitch>127||!std::isfinite(n.velocity)||n.velocity<0||n.velocity>1){error="Invalid MIDI note.";return {};}
   for(auto& c:t.clips){
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(c.file));
    if(!r||r->numChannels<1||r->numChannels>2||!std::isfinite(r->sampleRate)||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<=0||!validClip(c,TimelineSession::duration(*r))){error="Missing or invalid clip: "+c.file.getFileName();return {};}
    src->items.push_back({&c,std::move(r)});
   }
   src->trackItemEnds.push_back(src->items.size());
  }
  const bool initialSolo=std::any_of(src->model.tracks.begin(),src->model.tracks.end(),[](const auto& t){return t.solo;});
  for(std::size_t i=0;i<src->mixes.size();++i){
   const auto& t=src->model.tracks[i];
   const TimelineTrackMix mix{t.gain,t.pan,t.mute,t.solo,t.sends,t.automationGainTrim,t.automationPanOffset};
   if(!src->setTrackMix(i,mix)){error="Invalid track mix parameters.";return {};}
   auto& state=src->mixes[i];
   for(auto* value:{&state.fader,&state.balance,&state.gate})value->reset(mixRampFrames);
   state.fader.setCurrentAndTargetValue(trackFader(t,mix));
   state.balance.setCurrentAndTargetValue(trackBalance(t,mix));
   state.gate.setCurrentAndTargetValue(trackGate(mix,initialSolo));
   for(int channel=0;channel<2;++channel){
    auto& send=state.sendLevels[channel];
    send.reset(mixRampFrames);
    send.setCurrentAndTargetValue(mix.sends[channel]);
   }
  }
  src->total=src->model.length();error.clear();return src;
 }
 void enableBusOutputs(){routed=true;}
 void enableTrackSends(){trackSends=true;}
 void enableTrackEffects(bool compensated=false,std::atomic<int>* report=nullptr){
  trackEffects=true;
  compensateTrackEffects=compensated;
  reportedLatency=report;
  trackMidi.ensureSize(2048);
 }
 void enableLoop(){loop=total>0;}
 unsigned busMask()const{return routeMask;}
 int trackSendBase()const noexcept{return routed&&routeMask?2*(busCount+1):2;}
 int playbackChannelCount()const noexcept{return trackSendBase()+(trackSends?4:0);}
 int outputStart(const TimelineTrack& t)const{return routed&&t.bus>=0?2*(t.bus+1):0;}
 const TimelineSession& session()const{return model;}
 TimelineTrackMix trackMix(std::size_t i)const noexcept{
  if(i>=mixes.size())return {};
  const auto& mix=mixes[i];
  return {mix.gain.load(std::memory_order_relaxed),mix.pan.load(std::memory_order_relaxed),
          mix.mute.load(std::memory_order_relaxed),mix.solo.load(std::memory_order_relaxed),
          {mix.sends[0].load(std::memory_order_relaxed),mix.sends[1].load(std::memory_order_relaxed)},
          mix.automationGainTrim.load(std::memory_order_relaxed),mix.automationPanOffset.load(std::memory_order_relaxed)};
 }
 bool setTrackMix(std::size_t i,TimelineTrackMix value)noexcept{
  if(i>=mixes.size()||!std::isfinite(value.gain)||!std::isfinite(value.pan)
      ||value.gain<0.f||value.gain>4.f||std::abs(value.pan)>1.f)return false;
  for(auto send:value.sends)if(!std::isfinite(send)||send<0.f||send>1.f)return false;
  if(!std::isfinite(value.automationGainTrim)||value.automationGainTrim<0.f||value.automationGainTrim>4.f
      ||!std::isfinite(value.automationPanOffset)||std::abs(value.automationPanOffset)>1.f)return false;
  auto& mix=mixes[i];
  mix.gain.store(value.gain,std::memory_order_relaxed);
  mix.pan.store(value.pan,std::memory_order_relaxed);
  mix.mute.store(value.mute,std::memory_order_relaxed);
  mix.solo.store(value.solo,std::memory_order_relaxed);
  for(int send=0;send<2;++send)mix.sends[send].store(value.sends[send],std::memory_order_relaxed);
  mix.automationGainTrim.store(value.automationGainTrim,std::memory_order_relaxed);
  mix.automationPanOffset.store(value.automationPanOffset,std::memory_order_relaxed);
  return true;
 }
 TimelineSession sessionWithMix()const{
  auto snapshot=model;
  for(std::size_t i=0;i<mixes.size();++i)trackMix(i).applyTo(snapshot.tracks[i]);
  return snapshot;
 }
 std::array<float,2> trackPeak(std::size_t track)const noexcept{
  if(track>=trackPeaks.size())return {};
  return {trackPeaks[track][0].load(std::memory_order_relaxed),trackPeaks[track][1].load(std::memory_order_relaxed)};
 }
 bool failed()const{return readError.load();}
 void prepareToPlay(int,double)override{
  if(!trackEffects||trackEffectsPrepared)return;
  int longest=0;
  for(std::size_t i=0;i<model.tracks.size();++i){
   auto& track=model.tracks[i];
   try{track.inserts->prepare(timelineRate,renderFrames);}
   catch(...){track.inserts->renderFailed.store(true,std::memory_order_relaxed);}
   int latency=track.inserts->renderFailed.load()?0:track.inserts->latency(compensateTrackEffects);
   if(latency<0){track.inserts->renderFailed.store(true,std::memory_order_relaxed);latency=0;}
   mixes[i].plannedLatency=latency;
   for(int slot=0;slot<insertsPerRack;++slot){
    auto& wet=mixes[i].insertWet[slot];
    wet.reset(mixRampFrames);
    wet.setCurrentAndTargetValue(track.inserts->slots[slot].bypass.load()?0.f:1.f);
   }
   longest=std::max(longest,latency);
  }
  for(auto& mix:mixes){
   if(longest>0)mix.alignment.prepare(longest);
   mix.appliedDelay=-1;
  }
  preparedLatency.store(longest);
  if(reportedLatency)reportedLatency->store(longest);
  trackEffectsPrepared=true;
 }
 void releaseResources()override{
  if(!trackEffectsPrepared)return;
  for(auto& track:model.tracks){
   try{track.inserts->release();}
   catch(...){track.inserts->renderFailed.store(true,std::memory_order_relaxed);}
  }
  preparedLatency=0;
  if(reportedLatency)*reportedLatency=0;
  trackEffectsPrepared=false;
 }
 void setNextReadPosition(Frame p)override{position=std::max<Frame>(0,p);}
 Frame getNextReadPosition()const override{return position.load();}
 Frame getTotalLength()const override{return total>0?total+preparedLatency.load():0;}
 bool isLooping()const override{return loop;}
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& info)override{
  if(!info.buffer||info.numSamples<=0)return;Frame pos=position.load();if(loop&&total>0){int remaining=info.numSamples,offset=info.startSample;Frame at=pos;while(remaining>0){Frame local=at%total;int n=(int)std::min<Frame>(remaining,total-local);renderBlock({info.buffer,offset,n},local);remaining-=n;offset+=n;at+=n;}}else renderBlock(info,pos);position=pos+info.numSamples;
 }
private:
 // Sends automated parameter values for one slot at the start of a block (only when they change).
 static void applyPluginAutomation(const TimelineTrack& track,TrackMixState& mix,int slotIndex,juce::AudioPluginInstance& plugin,Frame start){
  const auto& params=plugin.getParameters();
  for(std::size_t i=0;i<track.pluginAutomation.size()&&i<mix.laneLast.size();++i){
   const auto& lane=track.pluginAutomation[i];if(lane.slot!=slotIndex||!juce::isPositiveAndBelow(lane.parameter,params.size()))continue;
   auto* p=params[lane.parameter];const float v=juce::jlimit(0.f,1.f,automationAt(lane.points,start,p->getValue()));
   if(std::abs(v-mix.laneLast[i])>1e-5f){p->setValue(v);mix.laneLast[i]=v;}
  }
 }
 static constexpr int automationStep=64;
 static bool laneMovesWithin(const TimelineTrack& track,int slotIndex,Frame start,int frames){
  for(const auto& lane:track.pluginAutomation){if(lane.slot!=slotIndex||lane.points.empty())continue;
   if(std::abs(automationAt(lane.points,start,0.f)-automationAt(lane.points,start+frames,0.f))>1e-5f)return true;}
  return false;
 }
 bool processTrackRack(InsertRack& rack,TrackMixState& mix,int frames,const TimelineTrack& track,Frame start){
  if(rack.renderFailed.load(std::memory_order_relaxed))return false;
  if(rack.latency(compensateTrackEffects)!=mix.plannedLatency){
   rack.renderFailed.store(true,std::memory_order_relaxed);
   return false;
  }
  bool savedDry=false;
  try{
   for(int i=0;i<insertsPerRack;++i){
    auto& slot=rack.slots[i];
    if(!slot.plugin||(!compensateTrackEffects&&slot.plugin->getLatencySamples()!=0))continue;
    auto& wet=mix.insertWet[i];
    wet.setTargetValue(slot.bypass.load(std::memory_order_relaxed)?0.f:1.f);
    if(!wet.isSmoothing()&&wet.getCurrentValue()==0.f)continue;
    if(!savedDry){
     for(int channel=0;channel<2;++channel)trackDry.copyFrom(channel,0,trackScratch,channel,0,frames);
     savedDry=true;
    }
    if(wet.isSmoothing())
     for(int channel=0;channel<2;++channel)slotDry.copyFrom(channel,0,trackScratch,channel,0,frames);
    float* channels[]={trackScratch.getWritePointer(0),trackScratch.getWritePointer(1)};
    // Automation that moves inside this block is applied every 64 frames (sub-blocks),
    // so parameter ramps are smooth rather than stepping once per render block.
    const int step=!track.pluginAutomation.empty()&&laneMovesWithin(track,i,start,frames)?automationStep:frames;
    for(int done=0;done<frames;done+=step){
     const int count=std::min(step,frames-done);
     float* part[]={channels[0]+done,channels[1]+done};juce::AudioBuffer<float> block(part,2,count);
     trackMidi.clear();
     if(!track.pluginAutomation.empty())applyPluginAutomation(track,mix,i,*slot.plugin,start+done);
     slot.plugin->processBlock(block,trackMidi);
    }
    if(invalidPluginOutput(channels,frames)){// broken plugin: dry signal for this block, then bypass the slot
     for(int channel=0;channel<2;++channel)trackScratch.copyFrom(channel,0,wet.isSmoothing()?slotDry:trackDry,channel,0,frames);
     slot.bypass=true;slot.fault=faultInvalidOutput;continue;
    }
    const bool blend=wet.isSmoothing();
    for(int iFrame=0;iFrame<frames;++iFrame){
     const float level=blend?wet.getNextValue():1.f;
     for(int channel=0;channel<2;++channel){
      auto& sample=channels[channel][iFrame];
      if(!std::isfinite(sample))sample=0.f;
      if(blend)sample=level*sample+(1.f-level)*slotDry.getSample(channel,iFrame);
     }
    }
   }
  }catch(...){
   rack.renderFailed.store(true,std::memory_order_relaxed);
   if(savedDry)for(int channel=0;channel<2;++channel)
    trackScratch.copyFrom(channel,0,trackDry,channel,0,frames);
   return false;
  }
  return true;
 }

 static float trackFader(const TimelineTrack& track,const TimelineTrackMix& mix)noexcept{
  return track.gainAutomation.empty()?mix.gain:mix.automationGainTrim;
 }
 static float trackBalance(const TimelineTrack& track,const TimelineTrackMix& mix)noexcept{
  return track.panAutomation.empty()?mix.pan:mix.automationPanOffset;
 }
 static float trackGate(const TimelineTrackMix& mix,bool anySolo)noexcept{
  return mix.mute||(anySolo&&!mix.solo)?0.f:1.f;
 }
 void mixTrack(const TimelineTrack& track,TrackMixState& mix,Frame start,int frames){
  if(track.gainAutomation.empty()&&track.panAutomation.empty()
     &&!mix.fader.isSmoothing()&&!mix.balance.isSmoothing()&&!mix.gate.isSmoothing()){
   const auto gain=mix.fader.getCurrentValue()*mix.gate.getCurrentValue();
   const auto pan=mix.balance.getCurrentValue();
   for(int channel=0;channel<2;++channel)
    trackScratch.applyGain(channel,0,frames,gain*std::min(1.f,1.f+(channel?pan:-pan)));
   return;
  }
  auto* left=trackScratch.getWritePointer(0);
  auto* right=trackScratch.getWritePointer(1);
  for(int i=0;i<frames;++i){
   const float gain=mix.gate.getNextValue()*mix.fader.getNextValue()*automationAt(track.gainAutomation,start+i,1.f);
   const float pan=std::clamp(mix.balance.getNextValue()+automationAt(track.panAutomation,start+i,0.f),-1.f,1.f);
   left[i]*=gain*std::min(1.f,1.f-pan);
   right[i]*=gain*std::min(1.f,1.f+pan);
  }
 }

 void renderClip(const Item& item,Frame start,int frames){
  const auto& clip=*item.clip;
  auto& reader=*item.reader;
  const Frame begin=std::max(start,clip.start);
  const Frame end=std::min(start+frames,clip.start+clip.length);
  if(end<=begin||clip.gain==0)return;
  const int count=(int)(end-begin);
  const double ratio=reader.sampleRate/timelineRate*clip.playbackRate;
  const double first=(clip.offset+(begin-clip.start)*clip.playbackRate)*reader.sampleRate/timelineRate;
  const Frame base=(Frame)std::floor(first);
  const int need=(int)std::floor(first-base+(count-1)*ratio)+2;
  const int available=(int)std::min<Frame>(need,std::max<Frame>(0,reader.lengthInSamples-base));
  scratch.clear();
  if(available<=0||!reader.read(&scratch,0,available,base,true,true)){readError=true;return;}
  for(int i=0;i<count;++i){
   const double x=first-base+i*ratio;
   const int index=(int)x;
   const float fraction=(float)(x-index);
   const Frame local=begin+i-clip.start;
   float envelope=1.f;
   if(clip.fadeIn>0)envelope=std::min(envelope,(float)local/(float)clip.fadeIn);
   if(clip.fadeOut>0)envelope=std::min(envelope,(float)(clip.length-1-local)/(float)clip.fadeOut);
   const float gain=clip.gain*envelope;
   for(int channel=0;channel<2;++channel){
    const auto* data=scratch.getReadPointer(reader.numChannels==1?0:channel);
    const float value=(data[index]+fraction*(data[index+1]-data[index]))*gain;
    if(std::isfinite(value))
     trackScratch.addSample(channel,(int)(begin-start)+i,value);
   }
  }
 }

 void renderBlock(const juce::AudioSourceChannelInfo& info,Frame pos){
  // Crash-safe track effects wait with the read-ahead policy here (export sets Offline itself).
  sandbox::WaitPolicyScope sandboxPolicy(sandbox::waitPolicy()==sandbox::WaitPolicy::Offline?sandbox::WaitPolicy::Offline:sandbox::WaitPolicy::ReadAhead);
  info.clearActiveBufferRegion();
  std::fill(blockPeaks.begin(),blockPeaks.end(),std::array<float,2>{});
  for(int offset=0;offset<info.numSamples;offset+=renderFrames){
   const int frames=std::min(renderFrames,info.numSamples-offset);
   const Frame start=pos+offset;
   const int timelineDelay=preparedLatency.load(std::memory_order_relaxed);
   bool anySolo=false;
   for(std::size_t i=0;i<mixes.size();++i){
    mixes[i].sampled=trackMix(i);
    anySolo|=mixes[i].sampled.solo;
   }
   for(std::size_t i=0;i<model.tracks.size();++i){
    const auto& track=model.tracks[i];
    auto& mix=mixes[i];
    mix.fader.setTargetValue(trackFader(track,mix.sampled));
    mix.balance.setTargetValue(trackBalance(track,mix.sampled));
    mix.gate.setTargetValue(trackGate(mix.sampled,anySolo));
    if(trackSends)for(int send=0;send<2;++send)
     mix.sendLevels[send].setTargetValue(mix.sampled.sends[send]);
    if((!mix.gate.isSmoothing()&&mix.gate.getCurrentValue()==0.f)
       ||(!mix.fader.isSmoothing()&&mix.fader.getCurrentValue()==0.f)){
     mix.gate.skip(frames);mix.fader.skip(frames);mix.balance.skip(frames);
     if(trackSends)for(auto& level:mix.sendLevels)level.skip(frames);
     if(mix.appliedDelay>0)mix.alignment.configure(0);
     mix.appliedDelay=-1;
     continue;
    }
    const auto first=i==0?0:trackItemEnds[i-1];
    if(first==trackItemEnds[i]&&(track.notes.empty()||track.instrument==liveInstrumentVoice))continue;
    const int output=outputStart(track);
    if(output>=info.buffer->getNumChannels())continue;
    trackScratch.clear();
    for(auto item=first;item<trackItemEnds[i];++item)renderClip(items[item],start,frames);
    if(track.instrument!=liveInstrumentVoice)for(const auto& note:track.notes){
     const auto begin=std::max(start,note.start);
     const auto end=std::min(start+frames,note.start+note.length);
     for(Frame frame=begin;frame<end;++frame){
      const float value=instrumentSample(track.instrument,note.pitch,frame-note.start,note.length,note.velocity,timelineRate);
      for(int channel=0;channel<2;++channel)
       trackScratch.addSample(channel,(int)(frame-start),value);
     }
    }
    auto& inserts=*track.inserts;
    const int processedLatency=trackEffectsPrepared&&processTrackRack(inserts,mix,frames,track,start)?mix.plannedLatency:0;
    const int trackDelay=timelineDelay-processedLatency;
    if(mix.appliedDelay!=trackDelay){
     if(timelineDelay>0)mix.alignment.configure(trackDelay);
     mix.appliedDelay=trackDelay;
    }
    if(trackDelay>0)mix.alignment.process(trackScratch.getWritePointer(0),trackScratch.getWritePointer(1),frames);
    mixTrack(track,mix,start-timelineDelay,frames);
    for(int channel=0;channel<2;++channel){
     if(output+channel>=info.buffer->getNumChannels())continue;
     info.buffer->addFrom(output+channel,info.startSample+offset,trackScratch,channel,0,frames);
     blockPeaks[i][channel]=std::max(blockPeaks[i][channel],trackScratch.getMagnitude(channel,0,frames));
    }
    if(trackSends&&trackSendBase()+4<=info.buffer->getNumChannels()){
     for(int send=0;send<2;++send){
      auto& level=mix.sendLevels[send];
      const int outputSend=trackSendBase()+send*2;
      if(level.isSmoothing()){
       auto* left=info.buffer->getWritePointer(outputSend,info.startSample+offset);
       auto* right=info.buffer->getWritePointer(outputSend+1,info.startSample+offset);
       const auto* trackLeft=trackScratch.getReadPointer(0);
       const auto* trackRight=trackScratch.getReadPointer(1);
       for(int frame=0;frame<frames;++frame){
        const float gain=level.getNextValue();
        left[frame]+=trackLeft[frame]*gain;
        right[frame]+=trackRight[frame]*gain;
       }
      }else if(const auto gain=level.getCurrentValue();gain>0.f){
       for(int channel=0;channel<2;++channel)
        info.buffer->addFrom(outputSend+channel,info.startSample+offset,trackScratch,channel,0,frames,gain);
      }
     }
    }
   }
  }
  for(std::size_t i=0;i<trackPeaks.size();++i)
   for(int channel=0;channel<2;++channel)
    trackPeaks[i][channel].store(blockPeaks[i][channel],std::memory_order_relaxed);
 }
};
}
