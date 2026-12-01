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
 struct Item {const TimelineTrack* track;const AudioClip* clip;std::unique_ptr<juce::AudioFormatReader> reader;};
 TimelineSession model;std::vector<Item> items;
 std::vector<std::array<float,2>> blockPeaks;
 std::vector<std::array<std::atomic<float>,2>> trackPeaks;
 juce::AudioBuffer<float> scratch{2,8194};std::atomic<Frame> position{0};Frame total=0;bool anySolo=false;bool routed=false,loop=false;unsigned routeMask=0;
 std::atomic<bool> readError{false};
 explicit TimelineSource(TimelineSession s):model(std::move(s)),blockPeaks(model.tracks.size()),trackPeaks(model.tracks.size()){
  for(auto& pair:trackPeaks)for(auto& peak:pair)peak.store(0,std::memory_order_relaxed);
 }
 void mixSample(const juce::AudioSourceChannelInfo& info,const TimelineTrack& track,int channel,int frame,float sample){
  const int output=outputStart(track)+channel;
  if(output>=info.buffer->getNumChannels()||!std::isfinite(sample))return;
  info.buffer->addSample(output,frame,sample);
  auto& peak=blockPeaks[static_cast<std::size_t>(&track-model.tracks.data())][channel];
  peak=std::max(peak,std::abs(sample));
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
   src->anySolo|=t.solo;
   for(auto& c:t.clips){
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(c.file));
    if(!r||r->numChannels<1||r->numChannels>2||!std::isfinite(r->sampleRate)||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<=0||!validClip(c,TimelineSession::duration(*r))){error="Missing or invalid clip: "+c.file.getFileName();return {};}
    src->items.push_back({&t,&c,std::move(r)});
   }
  }
  src->total=src->model.length();error.clear();return src;
 }
 void enableBusOutputs(){routed=true;}
 void enableLoop(){loop=total>0;}
 unsigned busMask()const{return routeMask;}
 int outputStart(const TimelineTrack& t)const{return routed&&t.bus>=0?2*(t.bus+1):0;}
 const TimelineSession& session()const{return model;}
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
 void renderBlock(const juce::AudioSourceChannelInfo& info,Frame pos){info.clearActiveBufferRegion();
  std::fill(blockPeaks.begin(),blockPeaks.end(),std::array<float,2>{});
  for(auto& item:items){
   auto& t=*item.track;auto& c=*item.clip;auto& r=*item.reader;
   if(t.mute||(anySolo&&!t.solo)||(t.gain==0&&t.gainAutomation.empty())||c.gain==0)continue;
   Frame begin=std::max(pos,c.start),end=std::min(pos+info.numSamples,c.start+c.length);
   if(end<=begin)continue;
   double ratio=r.sampleRate/timelineRate*c.playbackRate;float g=c.gain;
   for(Frame p=begin;p<end;){
    int n=(int)std::min<Frame>(512,end-p);
    double first=((double)c.offset+(double)(p-c.start)*c.playbackRate)*r.sampleRate/timelineRate;Frame base=(Frame)std::floor(first);
    int need=(int)std::floor(first-base+(n-1)*ratio)+2;
    scratch.clear();int available=(int)std::min<Frame>(need,std::max<Frame>(0,r.lengthInSamples-base));
    if(available<=0||!r.read(&scratch,0,available,base,true,true)){readError=true;p+=n;continue;}
    for(int i=0;i<n;++i){
     double x=first-base+i*ratio;int j=(int)x;float f=(float)(x-j);Frame local=p+i-c.start;
     float env=1.f;if(c.fadeIn>0)env=std::min(env,(float)local/(float)c.fadeIn);
     if(c.fadeOut>0)env=std::min(env,(float)(c.length-1-local)/(float)c.fadeOut);
     float gain=automationAt(t.gainAutomation,p+i,t.gain),pan=automationAt(t.panAutomation,p+i,t.pan);float panL=std::min(1.f,1.f-pan),panR=std::min(1.f,1.f+pan);
     for(int k=0;k<std::min(2,info.buffer->getNumChannels());++k){auto* data=scratch.getReadPointer(r.numChannels==1?0:k);float v=data[j]+f*(data[j+1]-data[j]);mixSample(info,t,k,info.startSample+(int)(p-pos)+i,v*g*gain*env*(k?panR:panL));}
    }p+=n;
   }
  }
  for(auto& t:model.tracks){if(t.mute||(anySolo&&!t.solo))continue;for(auto& note:t.notes){Frame begin=std::max(pos,note.start),end=std::min(pos+info.numSamples,note.start+note.length);for(Frame p=begin;p<end;++p){float value=instrumentSample(t.instrument,note.pitch,p-note.start,note.length,note.velocity,timelineRate)*automationAt(t.gainAutomation,p,t.gain);float pan=automationAt(t.panAutomation,p,t.pan);for(int k=0;k<std::min(2,info.buffer->getNumChannels());++k)mixSample(info,t,k,info.startSample+(int)(p-pos),value*std::min(1.f,1.f+(k?pan:-pan)));}}}
  for(std::size_t i=0;i<trackPeaks.size();++i)
   for(int channel=0;channel<2;++channel)
    trackPeaks[i][channel].store(blockPeaks[i][channel],std::memory_order_relaxed);
 }
};
}
