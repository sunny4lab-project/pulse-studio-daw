#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include "TimelineMusic.h"
namespace pulse {
using Frame=juce::int64;
inline constexpr double timelineRate=48000.0;
inline constexpr Frame timelineLimit=48LL*60*60*48000;
struct AudioClip {
 juce::File file;Frame start=0,offset=0,length=0,fadeIn=0,fadeOut=0;float gain=1.f;double playbackRate=1.0;
};
struct TimelineTrack {
 juce::String name;float gain=1.f,pan=0.f;bool mute=false,solo=false;
 std::vector<AudioClip> clips;std::vector<MidiNote> notes;std::vector<AutomationPoint> gainAutomation,panAutomation;int instrument=0,bus=-1;
};
struct TimelineTrackMix {
 float gain=1.f,pan=0.f;
 bool mute=false,solo=false;
 void applyTo(TimelineTrack& track)const noexcept{
  track.gain=gain;track.pan=pan;track.mute=mute;track.solo=solo;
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
  // Smoothers and the sampled controls belong exclusively to the render thread.
  TimelineTrackMix sampled;
  std::array<juce::SmoothedValue<float>,2> levels;
 };
 static_assert(std::atomic<float>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
 TimelineSession model;std::vector<Item> items;
 std::vector<TrackMixState> mixes;
 std::vector<std::size_t> trackItemEnds;
 std::vector<std::array<float,2>> blockPeaks;
 std::vector<std::array<std::atomic<float>,2>> trackPeaks;
 juce::AudioBuffer<float> trackScratch{2,renderFrames};
 juce::AudioBuffer<float> scratch{2,8194};std::atomic<Frame> position{0};Frame total=0;bool routed=false,loop=false;unsigned routeMask=0;
 std::atomic<bool> readError{false};
 explicit TimelineSource(TimelineSession s):model(std::move(s)),mixes(model.tracks.size()),blockPeaks(model.tracks.size()),trackPeaks(model.tracks.size()){
  for(auto& pair:trackPeaks)for(auto& peak:pair)peak.store(0,std::memory_order_relaxed);
 }
public:
 static std::unique_ptr<TimelineSource> create(juce::AudioFormatManager& formats,TimelineSession s,juce::String& error){
  auto src=std::unique_ptr<TimelineSource>(new TimelineSource(std::move(s)));
  for(auto& t:src->model.tracks){
   if(!std::isfinite(t.gain)||t.gain<0||t.gain>4||!std::isfinite(t.pan)||std::abs(t.pan)>1){error="Invalid track gain/pan.";return {};}
   if(t.bus<-1||t.bus>=10){error="Invalid arrangement bus.";return {};}
   if(t.bus>=0&&(!t.clips.empty()||!t.notes.empty()))src->routeMask|=1u<<t.bus;
   if(t.instrument<0||t.instrument>3||!validAutomation(t.gainAutomation,timelineLimit,0,4)||!validAutomation(t.panAutomation,timelineLimit,-1,1)){error="Invalid instrument or automation.";return {};}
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
   const TimelineTrackMix mix{t.gain,t.pan,t.mute,t.solo};
   src->setTrackMix(i,mix);
   for(int channel=0;channel<2;++channel){
    auto& level=src->mixes[i].levels[channel];
    level.reset(mixRampFrames);
    level.setCurrentAndTargetValue(mixLevel(t,mix,initialSolo,channel));
   }
  }
  src->total=src->model.length();error.clear();return src;
 }
 void enableBusOutputs(){routed=true;}
 void enableLoop(){loop=total>0;}
 unsigned busMask()const{return routeMask;}
 int outputStart(const TimelineTrack& t)const{return routed&&t.bus>=0?2*(t.bus+1):0;}
 const TimelineSession& session()const{return model;}
 TimelineTrackMix trackMix(std::size_t i)const noexcept{
  if(i>=mixes.size())return {};
  const auto& mix=mixes[i];
  return {mix.gain.load(std::memory_order_relaxed),mix.pan.load(std::memory_order_relaxed),
          mix.mute.load(std::memory_order_relaxed),mix.solo.load(std::memory_order_relaxed)};
 }
 bool setTrackMix(std::size_t i,TimelineTrackMix value)noexcept{
  if(i>=mixes.size()||!std::isfinite(value.gain)||!std::isfinite(value.pan)
      ||value.gain<0.f||value.gain>4.f||std::abs(value.pan)>1.f)return false;
  auto& mix=mixes[i];
  mix.gain.store(value.gain,std::memory_order_relaxed);
  mix.pan.store(value.pan,std::memory_order_relaxed);
  mix.mute.store(value.mute,std::memory_order_relaxed);
  mix.solo.store(value.solo,std::memory_order_relaxed);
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
 void prepareToPlay(int,double)override{}
 void releaseResources()override{}
 void setNextReadPosition(Frame p)override{position=std::max<Frame>(0,p);}
 Frame getNextReadPosition()const override{return position.load();}
 Frame getTotalLength()const override{return total;}
 bool isLooping()const override{return loop;}
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& info)override{
  if(!info.buffer||info.numSamples<=0)return;Frame pos=position.load();if(loop&&total>0){int remaining=info.numSamples,offset=info.startSample;Frame at=pos;while(remaining>0){Frame local=at%total;int n=(int)std::min<Frame>(remaining,total-local);renderBlock({info.buffer,offset,n},local);remaining-=n;offset+=n;at+=n;}}else renderBlock(info,pos);position=pos+info.numSamples;
 }
private:
 static float mixLevel(const TimelineTrack& track,TimelineTrackMix mix,bool anySolo,int channel)noexcept{
  if(mix.mute||(anySolo&&!mix.solo))return 0.f;
  const float gain=track.gainAutomation.empty()?mix.gain:1.f;
  const float pan=track.panAutomation.empty()?mix.pan:0.f;
  return gain*std::min(1.f,1.f+(channel?pan:-pan));
 }

 void renderClip(const TimelineTrack& track,const Item& item,Frame start,int frames){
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
   const float gain=automationAt(track.gainAutomation,begin+i,1.f)*clip.gain*envelope;
   const float pan=automationAt(track.panAutomation,begin+i,0.f);
   for(int channel=0;channel<2;++channel){
    const auto* data=scratch.getReadPointer(reader.numChannels==1?0:channel);
    const float value=(data[index]+fraction*(data[index+1]-data[index]))*gain;
    if(std::isfinite(value))
     trackScratch.addSample(channel,(int)(begin-start)+i,value*std::min(1.f,1.f+(channel?pan:-pan)));
   }
  }
 }

 void renderBlock(const juce::AudioSourceChannelInfo& info,Frame pos){
  info.clearActiveBufferRegion();
  std::fill(blockPeaks.begin(),blockPeaks.end(),std::array<float,2>{});
  for(int offset=0;offset<info.numSamples;offset+=renderFrames){
   const int frames=std::min(renderFrames,info.numSamples-offset);
   const Frame start=pos+offset;
   bool anySolo=false;
   for(std::size_t i=0;i<mixes.size();++i){
    mixes[i].sampled=trackMix(i);
    anySolo|=mixes[i].sampled.solo;
   }
   for(std::size_t i=0;i<model.tracks.size();++i){
    const auto& track=model.tracks[i];
    auto& mix=mixes[i];
    for(int channel=0;channel<2;++channel)
     mix.levels[channel].setTargetValue(mixLevel(track,mix.sampled,anySolo,channel));
    if((!mix.levels[0].isSmoothing()&&mix.levels[0].getCurrentValue()==0.f)
       &&(!mix.levels[1].isSmoothing()&&mix.levels[1].getCurrentValue()==0.f))continue;
    const auto first=i==0?0:trackItemEnds[i-1];
    if(first==trackItemEnds[i]&&track.notes.empty())continue;
    const int output=outputStart(track);
    if(output>=info.buffer->getNumChannels())continue;
    trackScratch.clear();
    for(auto item=first;item<trackItemEnds[i];++item)renderClip(track,items[item],start,frames);
    for(const auto& note:track.notes){
     const auto begin=std::max(start,note.start);
     const auto end=std::min(start+frames,note.start+note.length);
     for(Frame frame=begin;frame<end;++frame){
      const float value=instrumentSample(track.instrument,note.pitch,frame-note.start,note.length,note.velocity,timelineRate)
                        *automationAt(track.gainAutomation,frame,1.f);
      const float pan=automationAt(track.panAutomation,frame,0.f);
      for(int channel=0;channel<2;++channel)
       trackScratch.addSample(channel,(int)(frame-start),value*std::min(1.f,1.f+(channel?pan:-pan)));
     }
    }
    for(int channel=0;channel<2;++channel){
     mix.levels[channel].applyGain(trackScratch.getWritePointer(channel),frames);
     if(output+channel>=info.buffer->getNumChannels())continue;
     info.buffer->addFrom(output+channel,info.startSample+offset,trackScratch,channel,0,frames);
     blockPeaks[i][channel]=std::max(blockPeaks[i][channel],trackScratch.getMagnitude(channel,0,frames));
    }
   }
  }
  for(std::size_t i=0;i<trackPeaks.size();++i)
   for(int channel=0;channel<2;++channel)
    trackPeaks[i][channel].store(blockPeaks[i][channel],std::memory_order_relaxed);
 }
};
}
