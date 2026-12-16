#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace pulse {
// The disk thread renders only into free space. Publishing the write cursor
// releases completed samples, and the reader releases space after copying.
// A seek is a request, never a wait for an in-flight file read.
class LinkedReadAhead final : public juce::PositionableAudioSource, private juce::TimeSliceClient {
 using Frame=juce::int64;
 juce::PositionableAudioSource& input;
 juce::TimeSliceThread& disk;
 juce::AudioBuffer<float> ring;
 const int channels;
 std::atomic<Frame> read{0},written{0},seek{-1};
 std::atomic_flag consuming=ATOMIC_FLAG_INIT;
 bool prepared=false;
 int useTimeSlice() override {
  if(seek.load()>=0){
   if(consuming.test_and_set(std::memory_order_acquire))return 1;
   const auto target=seek.exchange(-1);
   if(target>=0&&target!=read.load()){
    read.store(target);written.store(target);
   }
   consuming.clear(std::memory_order_release);
  }
  const auto w=written.load(std::memory_order_relaxed);
  const auto capacity=ring.getNumSamples();
  const int room=capacity-(int)(w-read.load(std::memory_order_acquire));
  if(room<2048)return 1;
  const int offset=(int)(w%capacity);
  const int count=std::min(2048,capacity-offset);
  if(input.getNextReadPosition()!=w)input.setNextReadPosition(w);
  input.getNextAudioBlock({&ring,offset,count});
  written.store(w+count,std::memory_order_release);
  return 0;
 }
public:
 std::atomic<unsigned> misses{0};
 LinkedReadAhead(juce::PositionableAudioSource& source,juce::TimeSliceThread& thread,int width)
  :input(source),disk(thread),channels(width){}
 ~LinkedReadAhead() override {releaseResources();}
 void prepareToPlay(int block,double rate) override {
  releaseResources();
  ring.setSize(channels,std::max(16384,4*block));
  input.prepareToPlay(block,rate);
  written.store(read.load());prepared=true;
  disk.addTimeSliceClient(this);
 }
 void releaseResources() override {
  if(!prepared)return;
  disk.removeTimeSliceClient(this);prepared=false;
  input.releaseResources();
 }
 void setNextReadPosition(Frame p) override {seek.store(std::max<Frame>(0,p));}
 Frame getNextReadPosition()const override {const auto p=seek.load();return p>=0?p:read.load();}
 Frame getTotalLength()const override {return input.getTotalLength();}
 bool isLooping()const override {return false;}
 bool ready(int count)const noexcept {
  return seek.load()<0&&written.load(std::memory_order_acquire)-read.load()>=count;
 }
 void getNextAudioBlock(const juce::AudioSourceChannelInfo& info) override {
  auto miss=[&]{info.clearActiveBufferRegion();misses.fetch_add(1,std::memory_order_relaxed);};
  if(consuming.test_and_set(std::memory_order_acquire)){miss();return;}
  if(!ready(info.numSamples))miss();
  else{
   const auto pos=read.load(std::memory_order_relaxed);
   const int at=(int)(pos%ring.getNumSamples());
   const int first=std::min(info.numSamples,ring.getNumSamples()-at);
   for(int i=0;i<std::min(channels,info.buffer->getNumChannels());++i){
    info.buffer->copyFrom(i,info.startSample,ring.getReadPointer(i,at),first);
    if(first<info.numSamples)info.buffer->copyFrom(i,info.startSample+first,ring.getReadPointer(i),info.numSamples-first);
   }
   read.store(pos+info.numSamples,std::memory_order_release);
  }
  consuming.clear(std::memory_order_release);
 }
};
}
