#pragma once
// Phase 1 output-isolation checks between the Main Stereo Master (FOH) and the Broadcast Program Master.
// Every comparison runs two engines in lockstep on the same input: a reference and one whose settings are changed.
// Outputs that must not depend on those settings are compared bit for bit.
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "BroadcastOutputProject.h"
#include <memory>

namespace pulse {
namespace isolation {
constexpr int samples=256,outs=32,ins=6;constexpr double fs=48000.0,pi=3.14159265358979323846;
// Channel 0 plays inputs 1/2 to FOH; its broadcast feed either follows FOH (sourced=false) or takes inputs 5/6.
inline bool setup(Engine& x,bool sourced){
 if(!x.addChannel())return false;x.playback.setSize(2,samples);for(auto& b:x.buses)b.setSize(2,samples);
 auto& c=x.ch[0];c.source=0;c.rightSource=1;c.gain=1;c.mute=false;c.bus=3;c.broadcastGain=1.f;
 if(sourced){c.broadcastSource=4;c.broadcastRightSource=5;}
 x.enabled=true;x.master=.5f;x.broadcastDirectEnabled=true;x.auxArmed[0]=true;x.auxGain[0]=1.f;x.broadcastLimiter.prepare();
 x.broadcastCopyPair[0]=5;x.broadcastCopyPair[1]=6;x.broadcastCopyArmed[0]=true;x.broadcastCopyArmed[1]=true;return true;
}
struct Rig {
 std::vector<std::vector<float>> in=std::vector<std::vector<float>>(ins,std::vector<float>(samples));const float* inPtr[ins];
 juce::AudioBuffer<float> out{outs,samples};float* outPtr[outs];juce::AudioIODeviceCallbackContext ctx{};
 Rig(){for(int k=0;k<ins;++k)inPtr[k]=in[(size_t)k].data();for(int k=0;k<outs;++k)outPtr[k]=out.getWritePointer(k);}
 void run(Engine& x){out.clear();x.audioDeviceIOCallbackWithContext(inPtr,ins,outPtr,outs,samples,ctx);}
};
// Programme material: different signals on the FOH pair (1/2) and the broadcast patch (5/6).
inline void fill(Rig& a,Rig& b,int block,float level=1.f){
 for(int i=0;i<samples;++i){const double t=(block*samples+i)/fs;
  const float v[ins]={level*.2f*(float)std::sin(2*pi*110*t),level*.1f*(float)std::sin(2*pi*330*t),0.f,0.f,level*.15f*(float)std::sin(2*pi*220*t),level*.12f*(float)std::sin(2*pi*550*t)};
  for(int k=0;k<ins;++k){a.in[(size_t)k][(size_t)i]=v[k];b.in[(size_t)k][(size_t)i]=v[k];}}
}
inline bool samePairs(const Rig& a,const Rig& b,std::initializer_list<int> pairs){
 for(int p:pairs)for(int ch:{2*p,2*p+1})for(int i=0;i<samples;++i)if(a.out.getSample(ch,i)!=b.out.getSample(ch,i))return false;return true;
}
inline float peak(const Rig& r,int ch){float p=0.f;for(int i=0;i<samples;++i)p=std::max(p,std::abs(r.out.getSample(ch,i)));return p;}
}

// Engines are heap-allocated: each is ~150 KB, and MSVC does not reuse stack slots across
// the sections below, so fourteen of them on the stack overflowed the 1 MB Windows main-thread stack.
inline bool testMasterOutputIsolation(){
 using namespace isolation;
 auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
 const int mainPair=0,b1Pair=1,b2Pair=5,b3Pair=6;
 // 1. Main Master adjustments (fader, mute, limiter on/ceiling/release) leave independently sourced Broadcast audio bit-identical.
 for(const bool sourced:{true,false}){
  auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine&t=*tHeap,&u=*uHeap;if(!setup(t,sourced)||!setup(u,sourced))return fail(__LINE__);Rig rt,ru;float b1Peak=0.f,mainDiff=0.f;
  for(int k=0;k<96;++k){
   u.master=(k%7)/6.f*1.4f;u.masterMute=(k/7)%3==2;u.limiterEnabled=(k/5)%2==1;u.limiterCeiling=-(float)(k%4)*2.f-.1f;u.limiterRelease=k%2?20.f:500.f;
   fill(rt,ru,k);rt.run(t);ru.run(u);
   if(!samePairs(rt,ru,{b1Pair,b2Pair,b3Pair}))return fail(__LINE__);
   b1Peak=std::max(b1Peak,peak(rt,2*b1Pair));mainDiff=std::max(mainDiff,std::abs(peak(rt,0)-peak(ru,0)));}
  if(b1Peak<.01f||mainDiff<.01f)return fail(__LINE__);   // both outputs carried audio, and the Main changes were audible on Main
  pulse::testLogLine(juce::String("isolation: Main Master fader/mute/limiter changes, broadcast ")+(sourced?"own patch":"following FOH")+": Broadcast 1-3 bit-identical over 96 blocks");}
 // 2. Broadcast Master adjustments leave the Main output bit-identical (FOH-sourced and own-patch feeds).
 for(const bool sourced:{true,false}){
  auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine&t=*tHeap,&u=*uHeap;if(!setup(t,sourced)||!setup(u,sourced))return fail(__LINE__);Rig rt,ru;float bcDiff=0.f;
  for(int k=0;k<128;++k){
   u.auxGain[0]=(k%5)/4.f;u.broadcastInputGainDb=(float)((k%9)*3-12);u.broadcastCeilingDb=-(float)(k%3)*3.f-1.f;u.broadcastQualityMode=(k/8)%2==1;
   u.broadcastDynamicsEnabled=(k/4)%2==1;u.broadcastEqEnabled=(k/16)%2==1;for(auto& g:u.broadcastEqGain)g=(float)((k%7)-3)*2.f;
   u.broadcastDelayMs=(k/32)*40;u.destinations[0].trim=(k%3)/2.f;u.destinations[1].mute=k%2;u.destinations[2].mono=(k/2)%2;u.broadcastCopyGain[0]=(k%4)/3.f;
   u.resetBroadcastMeters=k%11==0;u.broadcastDirectEnabled=(k/64)==0||k%3!=0;
   fill(rt,ru,k);rt.run(t);ru.run(u);
   if(!samePairs(rt,ru,{mainPair}))return fail(__LINE__);
   bcDiff=std::max(bcDiff,std::abs(peak(rt,2*b1Pair)-peak(ru,2*b1Pair)));}
  if(bcDiff<.01f||peak(rt,0)<.01f)return fail(__LINE__);
  pulse::testLogLine(juce::String("isolation: Broadcast Master gain/input/ceiling/quality/dynamics/EQ/A-V delay/destination changes, broadcast ")+(sourced?"own patch":"following FOH")+": Main output bit-identical over 128 blocks");}
 // 3. Latency: an impulse reaches the Main output at the same sample with Broadcast processing off, live and in quality mode with A/V delay.
 {int mainOnset[3]{-1,-1,-1};int bcOnset=-1;int reported=0;
  for(int cfg=0;cfg<3;++cfg){
   auto xHeap=std::make_unique<Engine>();Engine&x=*xHeap;if(!setup(x,false))return fail(__LINE__);Rig r;
   x.broadcastDirectEnabled=cfg>0;x.auxArmed[0]=cfg>0;x.broadcastQualityMode=cfg==2;x.broadcastDynamicsEnabled=cfg==2;x.broadcastDelayMs=cfg==2?120:0;
   for(int k=0;k<40&&(mainOnset[cfg]<0||(cfg==1&&bcOnset<0));++k){for(auto& v:r.in)std::fill(v.begin(),v.end(),0.f);if(k==8){r.in[0][17]=.25f;r.in[1][17]=.25f;}
    r.run(x);for(int i=0;i<samples;++i){if(mainOnset[cfg]<0&&std::abs(r.out.getSample(0,i))>1e-6f)mainOnset[cfg]=k*samples+i;}
    if(cfg==1)for(int i=0;i<samples&&bcOnset<0;++i)if(std::abs(r.out.getSample(2*b1Pair,i))>1e-6f)bcOnset=k*samples+i;}
   if(cfg==1)reported=x.broadcastLatency().total();}
  if(mainOnset[0]<0||mainOnset[0]!=mainOnset[1]||mainOnset[0]!=mainOnset[2])return fail(__LINE__);
  if(bcOnset<0||bcOnset-mainOnset[1]!=reported)return fail(__LINE__);
  pulse::testLogLine("isolation: Main impulse onset sample "+juce::String(mainOnset[0])+" with Broadcast off / live / quality+120 ms A/V delay; Broadcast 1 onset +"+juce::String(bcOnset-mainOnset[1])
   +" samples (reported latency "+juce::String(reported)+" = "+juce::String(1000.0*reported/fs,2)+" ms)");}
 // 4. AI Auto Mix independence: the FOH AI offset never reaches Broadcast; the broadcast AI offset never reaches Main.
 for(const bool sourced:{true,false}){
  auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine&t=*tHeap,&u=*uHeap;if(!setup(t,sourced)||!setup(u,sourced))return fail(__LINE__);Rig rt,ru;
  for(int k=0;k<48;++k){u.ch[0].aiGain=(k%4)/3.f;fill(rt,ru,k);rt.run(t);ru.run(u);if(!samePairs(rt,ru,{b1Pair,b2Pair,b3Pair}))return fail(__LINE__);}
  auto vHeap=std::make_unique<Engine>(),wHeap=std::make_unique<Engine>();Engine&v=*vHeap,&w=*wHeap;if(!setup(v,sourced)||!setup(w,sourced))return fail(__LINE__);Rig rv,rw;
  for(int k=0;k<48;++k){w.ch[0].aiBroadcastGain=(k%4)/3.f;fill(rv,rw,k);rv.run(v);rw.run(w);if(!samePairs(rv,rw,{mainPair}))return fail(__LINE__);}
  pulse::testLogLine(juce::String("isolation: AI Mix FOH offset -> Broadcast unchanged; broadcast AI offset -> Main unchanged (")+(sourced?"own patch":"following FOH")+")");}
 // 5. Hardware output conflicts: a Broadcast or AUX pair set onto the Main pair is never written, and Main is untouched.
 {auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine&t=*tHeap,&u=*uHeap;if(!setup(t,true)||!setup(u,true))return fail(__LINE__);Rig rt,ru;
  u.broadcastCopyPair[0]=mainPair;
  for(int k=0;k<24;++k){fill(rt,ru,k);rt.run(t);ru.run(u);if(!samePairs(rt,ru,{mainPair}))return fail(__LINE__);}
  if(u.broadcastCopyAvailable[0].load())return fail(__LINE__);
  u.broadcastCopyPair[0]=b2Pair;u.auxPair[0]=mainPair;
  for(int k=24;k<48;++k){fill(rt,ru,k);rt.run(t);ru.run(u);if(!samePairs(rt,ru,{mainPair}))return fail(__LINE__);}
  if(u.auxAvailable[0].load())return fail(__LINE__);u.auxPair[0]=b1Pair;
  u.broadcastCopyPair[1]=b2Pair;   // two copies on one pair: only the first is written
  for(int k=48;k<60;++k){fill(rt,ru,k);rt.run(t);ru.run(u);}
  if(!u.broadcastCopyAvailable[0].load()||u.broadcastCopyAvailable[1].load())return fail(__LINE__);
  // Project load: a saved monitor pair that collides with Main is dropped; setters refuse with no device.
  juce::XmlElement root("PulseProject");pulse::BroadcastOutputProject::save(t,root);root.setAttribute("bcMonitorPair",mainPair);
  auto lHeap=std::make_unique<Engine>();Engine&l=*lHeap;pulse::BroadcastOutputProject::load(l,root);if(l.monitorPair.load()==mainPair)return fail(__LINE__);
  if(l.setBroadcastCopyPair(0,mainPair)||l.setMonitorPair(mainPair))return fail(__LINE__);
  pulse::testLogLine("isolation: Broadcast copy and AUX pairs on the Main pair rejected at render, duplicate copy pair rejected, colliding monitor pair dropped on load");}
 // 6. Destination trims cannot defeat final peak protection: trims and copy gains above unity are clamped; peaks stay under the ceiling.
 {auto xHeap=std::make_unique<Engine>();Engine&x=*xHeap;if(!setup(x,true))return fail(__LINE__);Rig r,dummy;
  x.broadcastInputGainDb=12.f;x.broadcastCeilingDb=-1.f;x.destinations[0].trim=8.f;x.broadcastCopyGain[0]=8.f;x.broadcastCopyGain[1]=std::numeric_limits<float>::infinity();
  float p=0.f;for(int k=0;k<120;++k){fill(r,dummy,k,4.f);r.run(x);if(k>=40)for(int pr:{b1Pair,b2Pair,b3Pair})for(int ch:{2*pr,2*pr+1}){if(!std::isfinite(peak(r,ch)))return fail(__LINE__);p=std::max(p,peak(r,ch));}}
  if(p>juce::Decibels::decibelsToGain(-1.f)||p<.3f)return fail(__LINE__);
  pulse::testLogLine("isolation: destination trims x8 / inf with +12 dB input: worst sample peak "+juce::String(juce::Decibels::gainToDecibels(p),2)+" dBFS at a -1 dBTP ceiling");}
 return true;
}
}
