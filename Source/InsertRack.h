#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cmath>
#include "DelayAlignment.h"
namespace pulse {
constexpr int insertsPerRack=16,initialInsertSlots=2;
constexpr int maxRackLatency=4096,maxAlignmentLatency=8192;
// Live safety: a slot whose plugin returns invalid audio or overruns the CPU budget is bypassed
// by the audio thread and flagged; the operator re-enables it after fixing the cause.
enum SlotFault : int { faultNone=0, faultInvalidOutput=1, faultOverload=2 };
inline std::atomic<bool>& pluginOverloadGuard(){static std::atomic<bool> on{true};return on;} // app-wide switch
struct InsertSlot {
 std::unique_ptr<juce::AudioPluginInstance> plugin;
 std::atomic<bool> bypass{false};
 std::atomic<int> fault{faultNone};
 std::atomic<float> load{0.f};   // smoothed share of the audio block time this plugin uses (0..1+)
 int overBlocks=0;               // audio thread only
};
// Limits (shared with the timeline racks and the tests).
struct PluginGuardLimits {
 static constexpr float maxPeak=15.85f;        // +24 dBFS: treated as a runaway plugin
 static constexpr float overloadShare=.70f;    // one plugin using >70% of a block...
 static constexpr int overloadBlocks=32;       // ...for 32 consecutive blocks (~0.35 s at 512/48k)
};
// Checks a processed stereo block in place: zeroes non-finite samples and reports whether the
// output is unusable (more than 1% invalid samples, or a peak above +24 dBFS).
inline bool invalidPluginOutput(float* const* channels,int n){
 int bad=0;float peak=0.f;
 for(int c=0;c<2;++c){auto* p=channels[c];for(int i=0;i<n;++i){const float v=p[i];if(!std::isfinite(v)){p[i]=0.f;++bad;}else peak=std::max(peak,std::abs(v));}}
 return bad>std::max(1,n*2/100)||peak>PluginGuardLimits::maxPeak;
}
struct InsertRack {
 std::array<InsertSlot,insertsPerRack> slots;
 int visibleSlots=initialInsertSlots; // message-thread UI only
 std::atomic<bool> renderFailed{false};
 StereoAlignDelay alignment;
 int lastDelay=-1;
 int latency(bool compensated) const noexcept {
  if(!compensated)return 0;
  int sum=0;
  for(const auto& s:slots)if(s.plugin&&!s.bypass.load()){
   int l=s.plugin->getLatencySamples();if(l<0||l>maxRackLatency-sum)return -1;sum+=l;
  }return sum;
 }
 bool active(bool compensated=false) const noexcept {
  for(const auto& s:slots)if(s.plugin&&!s.bypass.load()&&(compensated||s.plugin->getLatencySamples()==0))return true;
  return false;
 }
 void prepare(double rate,int size){
  for(auto& s:slots)if(s.plugin)s.plugin->prepareToPlay(rate,size);
  // Message thread, audio stopped: size the dry-copy buffer so the callback never allocates.
  dry.setSize(2,std::max(size,1)*2,false,false,true);sampleRate=rate>0?rate:48000.0;
  ticksPerSecond=(double)juce::Time::getHighResolutionTicksPerSecond();
  for(auto& s:slots){s.overBlocks=0;s.load=0.f;}
 }
 juce::AudioBuffer<float> dry;double sampleRate=48000.0,ticksPerSecond=1e6;
 void prepareAlignment(bool enabled){alignment.prepare(enabled?maxAlignmentLatency:0);lastDelay=-1;}
 void release(){for(auto& s:slots)if(s.plugin)s.plugin->releaseResources();}
 void align(float* left,float* right,int n,int delay){
  if(lastDelay!=delay){alignment.configure(delay);lastDelay=delay;}
  if(delay>0)alignment.process(left,right,n);
 }
 void clearAlignment(){if(lastDelay!=0){alignment.configure(0);lastDelay=0;}}
 void process(float* left,float* right,int n,juce::MidiBuffer& midi,bool compensated=false){
  if(!active(compensated))return;
  float* pointers[]={left,right};juce::AudioBuffer<float> block(pointers,2,n);
  for(auto& s:slots){
   if(!s.plugin||s.bypass.load()||(!compensated&&s.plugin->getLatencySamples()!=0))continue;
   const bool canRestore=n<=dry.getNumSamples();
   if(canRestore)for(int c=0;c<2;++c)juce::FloatVectorOperations::copy(dry.getWritePointer(c),pointers[c],n);
   const auto start=juce::Time::getHighResolutionTicks();
   midi.clear();s.plugin->processBlock(block,midi);
   const double used=(double)(juce::Time::getHighResolutionTicks()-start)/ticksPerSecond;
   if(invalidPluginOutput(pointers,n)){
    // Runaway or broken output: restore this block's input and take the plugin out of the path.
    for(int c=0;c<2;++c){if(canRestore)juce::FloatVectorOperations::copy(pointers[c],dry.getReadPointer(c),n);else juce::FloatVectorOperations::clear(pointers[c],n);}
    s.bypass=true;s.fault=faultInvalidOutput;continue;
   }
   const float share=(float)(used*sampleRate/std::max(1,n));
   s.load=s.load.load(std::memory_order_relaxed)*.9f+share*.1f;
   s.overBlocks=share>PluginGuardLimits::overloadShare?s.overBlocks+1:std::max(0,s.overBlocks-1);
   if(s.overBlocks>=PluginGuardLimits::overloadBlocks&&pluginOverloadGuard().load(std::memory_order_relaxed)){s.bypass=true;s.fault=faultOverload;s.overBlocks=0;}
  }
 }
};
}
