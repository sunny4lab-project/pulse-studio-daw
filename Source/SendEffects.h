#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "MixerTopology.h"
namespace pulse {
class SendEffects {
 juce::AudioBuffer<float> verbInput,delayInput,ring;
 juce::Reverb verb;
 int cursor=0;bool renderActive=false;
 double rate=48000;
 bool smooth=false;
 std::array<std::array<std::array<juce::SmoothedValue<float>,2>,2>,busCount> levels;
 std::array<std::array<float,2>,busCount> targets{};
 std::array<juce::SmoothedValue<float>,2> returns;
public:
 std::array<std::atomic<float>,busCount> reverbSend{},delaySend{};
 std::atomic<float> reverbReturn{.25f},delayReturn{.25f},delayMs{280.f},feedback{.25f},room{.45f};
 std::atomic<bool> enabled{false};
 explicit SendEffects(bool smoothLevels=false):smooth(smoothLevels){for(auto& s:reverbSend)s=0;for(auto& s:delaySend)s=0;}
 void prepare(double sr,int block){
  rate=sr;verbInput.setSize(2,block);delayInput.setSize(2,block);ring.setSize(2,(int)std::ceil(sr*1.1)+1);verb.setSampleRate(sr);reset();
  if(smooth)for(auto& bus:levels)for(auto& send:bus)for(auto& level:send){
   level.reset(sr,.01);
   level.setCurrentAndTargetValue(0.f);
  }
  for(auto& level:returns)level.reset(sr,.01);
  returns[0].setCurrentAndTargetValue(reverbReturn.load());
  returns[1].setCurrentAndTargetValue(delayReturn.load());
 }
 void reset(){verb.reset();ring.clear();cursor=0;}
 void begin(int n,bool wanted=true){
  const bool next=wanted&&enabled.load()&&n>0&&n<=verbInput.getNumSamples()&&ring.getNumSamples()>1;
  if(next!=renderActive)reset();
  renderActive=next;
  if(renderActive){
   verbInput.clear(0,n);delayInput.clear(0,n);
   if(smooth)for(int bus=0;bus<busCount;++bus)targets[bus]={reverbSend[bus].load(),delaySend[bus].load()};
  }
 }
 void send(int bus,int channel,const float* data,float gain,int n){if(!renderActive)return;
  if(smooth){
   juce::AudioBuffer<float>* destinations[]={&verbInput,&delayInput};
   for(int send=0;send<2;++send){
    auto& level=levels[bus][send][channel];
    level.setTargetValue(targets[bus][send]*gain);
    if(level.isSmoothing()){
     auto* output=destinations[send]->getWritePointer(channel);
     for(int frame=0;frame<n;++frame)output[frame]+=data[frame]*level.getNextValue();
    }else if(level.getCurrentValue()>0.f)destinations[send]->addFrom(channel,0,data,n,level.getCurrentValue());
   }
   return;
  }
  float v=reverbSend[bus].load()*gain,d=delaySend[bus].load()*gain;
  if(v>0)verbInput.addFrom(channel,0,data,n,v);
  if(d>0)delayInput.addFrom(channel,0,data,n,d);
 }
 struct TrackSendBuffer {
  float* reverbLeft=nullptr;
  float* reverbRight=nullptr;
  float* delayLeft=nullptr;
  float* delayRight=nullptr;
 };
 TrackSendBuffer trackSendBuffer() {
  if(!renderActive)return {};
  return {verbInput.getWritePointer(0),verbInput.getWritePointer(1),
          delayInput.getWritePointer(0),delayInput.getWritePointer(1)};
 }
 void addTrackSends(const juce::AudioBuffer<float>& playback,int first,int n){
  if(!renderActive||playback.getNumChannels()<first+4)return;
  for(int channel=0;channel<2;++channel){
   verbInput.addFrom(channel,0,playback,first+channel,0,n);
   delayInput.addFrom(channel,0,playback,first+2+channel,0,n);
  }
 }
 void render(float* l,float* r,int n){
  if(!renderActive)return;
  juce::Reverb::Parameters p;p.roomSize=room.load();p.damping=.55f;p.wetLevel=1;p.dryLevel=0;p.width=1;p.freezeMode=0;verb.setParameters(p);
  verb.processStereo(verbInput.getWritePointer(0),verbInput.getWritePointer(1),n);
  int size=ring.getNumSamples(),distance=juce::jlimit(1,size-1,(int)(delayMs.load()*.001*rate));
  float f=juce::jlimit(0.f,.65f,feedback.load()),vg=reverbReturn.load(),dg=delayReturn.load();
  if(smooth){returns[0].setTargetValue(vg);returns[1].setTargetValue(dg);}
  float* out[]={l,r};for(int i=0;i<n;++i){if(smooth){vg=returns[0].getNextValue();dg=returns[1].getNextValue();}int read=(cursor+size-distance)%size;for(int c=0;c<2;++c){float wet=ring.getSample(c,read);float input=delayInput.getSample(c,i);ring.setSample(c,cursor,juce::jlimit(-4.f,4.f,input+wet*f));out[c][i]+=verbInput.getSample(c,i)*vg+wet*dg;}cursor=(cursor+1)%size;}
 }
};
}
