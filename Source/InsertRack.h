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
 // Phase 4 sidechain: key channels the effect takes on its aux input bus (0 = plain stereo effect), set with the audio
 // detached; keySource is the input (physical or virtual) that feeds it, -1 = silent key.
 int keyChannels=0;
 std::atomic<int> keySource{-1};
};
// Insert layouts. enableKey=false: plain stereo 2-in/2-out with every extra bus off; if the effect insists on an aux
// input, the aux bus is kept as a key. enableKey=true: main stereo plus one stereo (or mono) key bus.
// Returns the key channel count, or -1 when the effect cannot run as a stereo insert in that layout.
inline int configureInsertLayout(juce::AudioPluginInstance& p,bool enableKey){
 const auto stereo=juce::AudioChannelSet::stereo(),off=juce::AudioChannelSet::disabled();
 auto plain=[&]{auto layout=p.getBusesLayout();if(layout.inputBuses.isEmpty()||layout.outputBuses.isEmpty())return false;
  layout.inputBuses.getReference(0)=stereo;layout.outputBuses.getReference(0)=stereo;
  for(int i=1;i<layout.inputBuses.size();++i)layout.inputBuses.getReference(i)=off;for(int i=1;i<layout.outputBuses.size();++i)layout.outputBuses.getReference(i)=off;
  return p.setBusesLayout(layout)&&p.getTotalNumInputChannels()==2&&p.getTotalNumOutputChannels()==2;};
 auto keyed=[&]{if(p.getBusCount(true)<2||p.getBusCount(false)<1)return -1;
  for(const auto& key:{stereo,juce::AudioChannelSet::mono()}){auto layout=p.getBusesLayout();
   layout.inputBuses.getReference(0)=stereo;layout.outputBuses.getReference(0)=stereo;layout.inputBuses.getReference(1)=key;
   for(int i=2;i<layout.inputBuses.size();++i)layout.inputBuses.getReference(i)=off;for(int i=1;i<layout.outputBuses.size();++i)layout.outputBuses.getReference(i)=off;
   if(p.setBusesLayout(layout)&&p.getMainBusNumInputChannels()==2&&p.getTotalNumOutputChannels()==2&&p.getTotalNumInputChannels()==2+key.size())return key.size();}
  return -1;};
 if(!enableKey){
  if(p.getBusCount(true)<=1&&p.getBusCount(false)<=1)return p.getTotalNumInputChannels()==2&&p.getTotalNumOutputChannels()==2?0:-1;
  if(p.getTotalNumInputChannels()==2&&p.getTotalNumOutputChannels()==2&&p.getMainBusNumInputChannels()==2)return 0;   // extra buses already off
  if(plain())return 0;
  return keyed();}
 const int k=keyed();if(k<0)plain();return k;
}
inline bool supportsSidechain(const juce::AudioPluginInstance& p){return p.getBusCount(true)>=2;}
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
 // Phase 12 live insert edits: while `editing` is set the callback leaves this rack alone (audio passes dry) and reads
 // the latency the rack had when the edit began, so other channels' compensation does not move.
 std::atomic<bool> editing{false};std::atomic<int> editLatency{0};
 int latency(bool compensated) const noexcept {
  if(!compensated)return 0;
  if(editing.load(std::memory_order_acquire))return editLatency.load(std::memory_order_relaxed);
  int sum=0;
  for(const auto& s:slots)if(s.plugin&&!s.bypass.load()){
   int l=s.plugin->getLatencySamples();if(l<0||l>maxRackLatency-sum)return -1;sum+=l;
  }return sum;
 }
 bool active(bool compensated=false) const noexcept {
  if(editing.load(std::memory_order_acquire))return false;
  for(const auto& s:slots)if(s.plugin&&!s.bypass.load()&&(compensated||s.plugin->getLatencySamples()==0))return true;
  return false;
 }
 void prepare(double rate,int size){
  for(auto& s:slots)if(s.plugin)s.plugin->prepareToPlay(rate,size);
  prepareBuffers(rate,size);
 }
 // Buffers and counters only; the effects keep their state (live insert edits, racks created while audio runs).
 void prepareBuffers(double rate,int size){  // Message thread, audio stopped: size the dry-copy buffer so the callback never allocates.
  dry.setSize(2,std::max(size,1)*2,false,false,true);sidechain.setSize(4,std::max(size,1)*2,false,false,true);sampleRate=rate>0?rate:48000.0;
  ticksPerSecond=(double)juce::Time::getHighResolutionTicksPerSecond();
  for(auto& s:slots){s.overBlocks=0;s.load=0.f;}
  prepareKeyAlignment();
 }
 // Phase 6 sidechain alignment: a keyed slot's key is delayed by the latency that its main input already carries (the
 // rack's input offset plus the effects before it), so key and programme reach the effect together. Rings exist only
 // for keyed slots (message thread, audio detached). A ring that is missing or too short flags keyUnaligned.
 std::array<StereoAlignDelay,insertsPerRack> keyAlign;std::array<int,insertsPerRack> keyLast{};std::atomic<bool> keyUnaligned{false};
 void prepareKeyAlignment(){for(int i=0;i<insertsPerRack;++i){keyAlign[(size_t)i].prepare(slots[(size_t)i].plugin&&slots[(size_t)i].keyChannels>0?maxAlignmentLatency:0);keyLast[(size_t)i]=-1;}keyUnaligned=false;}
 juce::AudioBuffer<float> dry,sidechain;double sampleRate=48000.0,ticksPerSecond=1e6;
 void prepareAlignment(bool enabled){alignment.prepare(enabled?maxAlignmentLatency:0);lastDelay=-1;}
 void release(){for(auto& s:slots)if(s.plugin)s.plugin->releaseResources();}
 void align(float* left,float* right,int n,int delay){
  if(lastDelay!=delay){alignment.configure(delay);lastDelay=delay;}
  if(delay>0)alignment.process(left,right,n);
 }
 void clearAlignment(){if(lastDelay!=0){alignment.configure(0);lastDelay=0;}}
 // keyIn / keyInputs: the callback's inputs, for sidechain keys (nullptr: keys are silent).
 // keyOffset: latency the rack's input already carries (bus racks under compensation), applied to sidechain keys.
 void process(float* left,float* right,int n,juce::MidiBuffer& midi,bool compensated=false,const float* const* keyIn=nullptr,int keyInputs=0,int keyOffset=0){
  if(!active(compensated))return;
  float* pointers[]={left,right};juce::AudioBuffer<float> block(pointers,2,n);
  int upstream=0;
  for(int index=0;index<insertsPerRack;++index){auto& s=slots[(size_t)index];
   if(!s.plugin||s.bypass.load()||(!compensated&&s.plugin->getLatencySamples()!=0))continue;
   const int kc=std::clamp(s.keyChannels,0,2);
   if(kc>0&&(sidechain.getNumChannels()<2+kc||n>sidechain.getNumSamples()))continue;   // not prepared for a keyed block: leave the audio dry
   const bool canRestore=n<=dry.getNumSamples();
   if(canRestore)for(int c=0;c<2;++c)juce::FloatVectorOperations::copy(dry.getWritePointer(c),pointers[c],n);
   const auto start=juce::Time::getHighResolutionTicks();
   midi.clear();
   if(kc>0){
    // Main stereo on channels 0/1, the key on 2(/3); a missing key input is silence. No allocation.
    const int k=s.keySource.load(std::memory_order_relaxed);const float* key=keyIn&&k>=0&&k<keyInputs?keyIn[k]:nullptr;
    auto* const* wide=sidechain.getArrayOfWritePointers();
    for(int c=0;c<2;++c)juce::FloatVectorOperations::copy(wide[c],pointers[c],n);
    for(int c=0;c<kc;++c){if(key)for(int i=0;i<n;++i)wide[2+c][i]=std::isfinite(key[i])?key[i]:0.f;else juce::FloatVectorOperations::clear(wide[2+c],n);}
    {const int want=compensated?std::max(0,keyOffset+upstream):0;auto& ka=keyAlign[(size_t)index];int& last=keyLast[(size_t)index];
     if(last!=want){if(ka.configure(want))last=want;else{ka.configure(0);last=0;if(want>0)keyUnaligned.store(true,std::memory_order_relaxed);}}
     if(last>0)ka.process(wide[2],wide[3],n);}   // channel 3 is scratch for a mono key
    juce::AudioBuffer<float> keyed(wide,2+kc,n);s.plugin->processBlock(keyed,midi);
    for(int c=0;c<2;++c)juce::FloatVectorOperations::copy(pointers[c],wide[c],n);
   }else s.plugin->processBlock(block,midi);
   if(compensated)upstream+=std::max(0,s.plugin->getLatencySamples());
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
