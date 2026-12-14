#pragma once
// Phase 2 (ultra-low-latency FOH and IEM) regression groups. Every result is SIMULATED: virtual and synthetic drivers
// run in-process, so they prove the engine's sample timing, isolation and real-time behaviour, not a physical round trip
// (docs/PHASE2_HARDWARE_PROCEDURE.md covers the physical checks).
//
//  testPhase2MainLatency      Main (FOH) impulse arrives on the same sample at 16, 32, 64, 128, 256 and 512-sample
//                             buffers; a monitor mix too; Broadcast arrives exactly its reported processing latency later.
//  testPhase2MonitorLatency   monitor mix: 0 samples; unchanged by Main PDC (1024-sample channel effect, Main delayed),
//                             by Broadcast Quality mode with 2048 + 480 samples of Broadcast effects; pre-fader mixes ignore
//                             FOH fader / mute; post-fader mixes follow them; channel tap vs input tap.
//  testPhase2Isolation        monitor mixes added, edited and removed while both mixers run: Main and Broadcast outputs
//                             bit-identical to an engine without monitor mixes; Broadcast and FOH edits: monitor output
//                             bit-identical.
//  testPhase2PdcIsolation     plug-in latency inventory and advice: which effects delay FOH, Broadcast or nothing;
//                             Broadcast compensation never changes Main or monitor timing; bypass of latency effects.
//  testPhase2SmallBuffers     the same programme rendered at 16 ... 512 samples gives the same Main and monitor output;
//                             the benchmark accepts 16 samples (the old 32-sample floor is gone).
//  testPhase2CallbackDeadline miss classification (CPU-bound / preempted / mixed), audio-thread allocation counting,
//                             immediate fail-closed gate and next-block recovery.
//  testPhase2AllocationSafety 0 audio-thread allocations with monitor mixes while sends, levels, taps and mixes change.
//  testPhase2Workload         64 and 128 channels, Main + Broadcast + 4 monitor mixes at 32 samples: finite output,
//                             bounded memory, the engine's own deadline statistics populated.
//  testPhase2ChannelEdits     Main channels added and deleted while monitor mixes play: sends stay with their channel.
//  testPhase2DeviceRecovery   device stop / error / restart: monitor mixes go silent, then ramp back in, never NaN.
//  testPhase2LatencyReport    latency breakdown keeps every figure apart; loopback round-trip measurement through a
//                             simulated 300-sample cable; output conflicts with monitor mixes refused everywhere;
//                             project save / load of monitor mixes; driver-supported buffer notes.
//  testPhase2MonitorPanel     Routing > Monitor mixes: add a mix, choose its output (refusal shown for a busy one), set a
//                             channel send from the panel; the engine follows and the mix plays.
#include "Phase1AuditTests.h"
#include "PerformanceBench.h"
#include "MonitorMixProject.h"
#include "AllocationProbe.h"
#include "Pages/MonitorMixPage.h"
#include <thread>

namespace pulse {
namespace p2test {
using routetest::Bench;
// An engine driven by a synthetic device at any buffer size (the routing bench is fixed at 256 samples).
struct SynthRig {
 std::unique_ptr<Engine> engine=std::make_unique<Engine>();Engine& e=*engine;int block,ins,outs;
 std::unique_ptr<bench::SyntheticDevice> device;juce::AudioBuffer<float> in,out;std::vector<const float*> ip;std::vector<float*> op;long long position=0;
 SynthRig(int channels,int blockSize,int inputs=8,int outputs=16):block(blockSize),ins(inputs),outs(outputs),in(inputs,blockSize),out(outputs,blockSize){
  std::vector<int> sources;for(int c=0;c<channels;++c)sources.push_back(c%inputs);e.addChannels(sources);
  for(auto& c:e.ch){c.gain=1.f;c.mute=false;c.bus=0;c.pan=0.f;}
  e.master=1.f;device=std::make_unique<bench::SyntheticDevice>(48000.0,block,ins,outs);e.audioDeviceAboutToStart(device.get());e.enabled=true;
  for(int k=0;k<ins;++k)ip.push_back(in.getReadPointer(k));for(int k=0;k<outs;++k)op.push_back(out.getWritePointer(k));}
 ~SynthRig(){e.audioDeviceStopped();}
 // fill(input, absoluteSample) -> value
 template<class F> void run(F&& fill){for(int k=0;k<ins;++k)for(int i=0;i<block;++i)in.setSample(k,i,fill(k,position+i));out.clear();
  e.audioDeviceIOCallbackWithContext(ip.data(),ins,op.data(),outs,block,{});position+=block;}
};
inline float programme(int input,long long t){const double f=97.0*(input+1);return .2f*(float)std::sin(6.283185307179586*f*(double)t/48000.0)+.03f*(float)std::sin(6.283185307179586*3.1*f*(double)t/48000.0);}
// Absolute sample at which an impulse on `input` (at absolute sample `at`) peaks on `output`, -1 if never.
inline int synthArrival(SynthRig& r,int input,int output,long long at,int span=4096){
 float best=0.f;long long where=-1;const long long end=r.position+span;
 while(r.position<end){const long long start=r.position;r.run([&](int k,long long t){return k==input&&t==at?.5f:0.f;});
  for(int i=0;i<r.block;++i){const float v=std::abs(r.out.getSample(output,i));if(v>best){best=v;where=start+i;}}}
 return best>1e-3f?(int)(where-at):-1;}
inline bool sameChannels(const juce::AudioBuffer<float>& a,const juce::AudioBuffer<float>& b,std::initializer_list<int> chans){for(int c:chans)if(!routetest::same(a,b,c))return false;return true;}
inline float blockPeak(const juce::AudioBuffer<float>& b,int c){float p=0.f;for(int i=0;i<b.getNumSamples();++i)p=std::max(p,std::abs(b.getSample(c,i)));return p;}
constexpr int monitorPair=4,monitorL=8,monitorR=9;   // routing bench: Out 9/10 is free (Main 1/2, AUX 2/3 on 5/6 and 7/8)
}

inline bool testPhase2MainLatency(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 for(int blockSize:{16,32,64,128,256,512}){
  SynthRig r(2,blockSize);Engine& e=r.e;
  for(auto& c:e.ch){c.broadcastSource=c.source.load();c.broadcastGain=1.f;c.broadcastMute=false;}e.broadcastPair=1;e.broadcastMasterGain=1.f;e.broadcastLimiter.prepare();
  const int m=e.addMonitorMix("IEM");if(m<0)return fail(__LINE__);e.iem[(size_t)m].pair=4;e.setMonitorSend(0,m,1.f);
  for(int k=0;k<8;++k)r.run([](int,long long){return 0.f;});
  const long long at=r.position+3*blockSize+5;
  const int mainLat=synthArrival(r,0,0,at,2048+4*blockSize);
  const long long at2=r.position+2*blockSize+7;const int monLat=synthArrival(r,0,8,at2,2048+4*blockSize);
  const long long at3=r.position+2*blockSize+3;const int bcLat=synthArrival(r,0,2,at3,4096+4*blockSize);
  const int reported=e.broadcastProcessingLatencyRt();
  testLogLine("phase2 latency (simulated) at "+juce::String(blockSize)+" samples: Main "+juce::String(mainLat)+", monitor "+juce::String(monLat)+", Broadcast "+juce::String(bcLat)+" (reported "+juce::String(reported)+")");
  if(mainLat!=0||monLat!=0)return fail(__LINE__);
  if(bcLat<reported-2||bcLat>reported+2)return fail(__LINE__);   // the limiter may move the peak by a sample or two
  const auto b=e.latencyBreakdown();if(b.mainInternal!=0||b.monitorInternal!=0||b.broadcastInternal!=reported)return fail(__LINE__);
 }
 return true;
}

inline bool testPhase2MonitorLatency(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto tB=std::make_unique<Bench>(2),uB=std::make_unique<Bench>(2);if(!tB->ready||!uB->ready)return fail(__LINE__);
 for(auto* b:{tB.get(),uB.get()}){Engine& e=b->e;e.enabled=true;const int m=e.addMonitorMix("Drummer");if(m!=0)return fail(__LINE__);
  if(auto why=e.setMonitorMixPair(m,monitorPair);why.isNotEmpty()){testLogLine("monitor route: "+why);return fail(__LINE__);}
  if(!e.setMonitorSend(0,m,1.f)||!e.setMonitorPan(0,m,-1.f)||!e.setMonitorSend(1,m,.5f))return fail(__LINE__);b->amp[0]=.3f;b->amp[1]=.2f;}
 Engine& e=tB->e;Engine& u=uB->e;
 // 0 samples, left only (pan hard left on a mono channel). Impulses only while measuring.
 for(auto* b:{tB.get(),uB.get()}){b->amp.fill(0.f);}
 if(pdctest::arrival(*tB,0,monitorL)!=pdctest::impulseAt||pdctest::arrival(*tB,0,0)!=pdctest::impulseAt)return fail(__LINE__);
 pdctest::arrival(*uB,0,monitorL);pdctest::arrival(*uB,0,0);   /* keep both benches in lockstep (same input phase) */
 for(auto* b:{tB.get(),uB.get()}){b->amp[0]=.3f;b->amp[1]=.2f;}
 // Pre-fader: FOH fader, mute and DCA do not change the monitor; Main does change.
 for(int k=0;k<4;++k){tB->run();uB->run();}
 u.ch[0].gain=0.f;u.ch[0].mute=true;u.ch[1].gain=.1f;
 for(int k=0;k<12;++k){tB->run();uB->run();if(!sameChannels(tB->out,uB->out,{monitorL,monitorR}))return fail(__LINE__);}
 if(routetest::same(tB->out,uB->out,0))return fail(__LINE__);
 // Post-fader: follows FOH mute (silent after the one-block ramp).
 if(!u.setMonitorMixTap(0,iem::tapChannel,true))return fail(__LINE__);u.ch[1].mute=true;uB->run(3);
 if(blockPeak(uB->out,monitorL)>1e-6f||blockPeak(uB->out,monitorR)>1e-6f)return fail(__LINE__);
 u.ch[0].mute=false;u.ch[0].gain=1.f;u.ch[1].mute=false;u.ch[1].gain=1.f;if(!u.setMonitorMixTap(0,iem::tapChannel,false))return fail(__LINE__);
 // Channel tap carries channel EQ; input tap does not.
 for(auto* x:{&e,&u})x->ch[0].eqGain[1]=12.f;
 if(!u.setMonitorMixTap(0,iem::tapInput,false))return fail(__LINE__);
 for(int k=0;k<4;++k){tB->run();uB->run();}
 if(sameChannels(tB->out,uB->out,{monitorL}))return fail(__LINE__);
 if(!u.setMonitorMixTap(0,iem::tapChannel,false))return fail(__LINE__);
 for(auto* x:{&e,&u})x->ch[0].eqGain[1]=0.f;
 // Main PDC: a 1024-sample effect on channel 1 in Compensated mode delays Main, never the monitor mix.
 tB->amp.fill(0.f);   /* impulses only from here: the peak search must not find a sine */
 pdctest::put(e.channelInserts[0],0,std::make_unique<routetest::DelayEffect>(1024));
 e.enabled=false;if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;tB->run(4);
 const int mainPdc=pdctest::arrival(*tB,0,0,64),monPdc=pdctest::arrival(*tB,0,monitorL,64);
 if(mainPdc!=pdctest::impulseAt+1024||monPdc!=pdctest::impulseAt){testLogLine("main "+juce::String(mainPdc)+" monitor "+juce::String(monPdc)+" align "+juce::String(e.alignmentSamples.load())+" fault "+juce::String((int)e.alignmentFault.load()));return fail(__LINE__);}
 // Broadcast Quality mode with 2048 + 480 samples of Broadcast effects: monitor mix unchanged.
 e.broadcastPair=-1;pdctest::put(e.broadcastBusInserts[0],0,std::make_unique<routetest::DelayEffect>(2048));pdctest::put(e.broadcastInserts,0,std::make_unique<routetest::DelayEffect>(480));
 if(!e.setBroadcastCompensated(true))return fail(__LINE__);pdctest::broadcastOn(e,0);
 const int monBc=pdctest::arrival(*tB,0,monitorL,64);
 testLogLine("phase2 monitor (simulated): monitor "+juce::String(monPdc-pdctest::impulseAt)+" samples with Main delayed "+juce::String(mainPdc-pdctest::impulseAt)+"; "+juce::String(monBc-pdctest::impulseAt)+" samples with 2528 samples of Broadcast effects");
 if(monBc!=pdctest::impulseAt)return fail(__LINE__);
 return true;
}

inline bool testPhase2Isolation(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 // 1. Monitor edits: Main (1/2), Broadcast Master (3/4), Broadcast copy (11/12) and AUX 2 (5/6) bit-identical.
 {auto tB=p1audit::newProjectBench(4),uB=p1audit::newProjectBench(4);if(!tB->ready||!uB->ready)return fail(__LINE__);Engine& u=uB->e;
  for(auto* b:{tB.get(),uB.get()})b->run(8);
  for(int k=0;k<96;++k){
   switch(k%12){
    case 0:{const int m=u.addMonitorMix("Mix "+juce::String(k));if(m>=0)u.iem[(size_t)m].pair=monitorPair+(m%2)*2;break;}   /* Out 9/10 and 13/14 */
    case 1:for(int c=0;c<u.channelCount();++c)for(int m=0;m<iem::maxMixes;++m)u.setMonitorSend(c,m,.2f*(float)((c+k)%5));break;
    case 2:for(int c=0;c<u.channelCount();++c)u.setMonitorPan(c,0,(float)((c+k)%3)-1.f);break;
    case 3:u.setMonitorMixLevel(0,.5f+.1f*(float)(k%3),false);break;
    case 4:u.setMonitorMixTap(0,k%2?iem::tapInput:iem::tapChannel,(k/12)%2==1);break;
    case 5:u.setMonitorMixLevel(0,1.f,true);break;
    case 6:u.setMonitorMixLevel(0,1.f,false);break;
    case 7:{for(int m=iem::maxMixes-1;m>=0;--m)if(u.iem[(size_t)m].exists.load()&&m>0){u.removeMonitorMix(m);break;}break;}
    default:break;}
   tB->run();uB->run();
   if(!p1audit::sameOut(*tB,*uB,{0,1,2,3,4,5,10,11}))return fail(__LINE__);}
  if(u.monitorMixCount()<1||p2test::blockPeak(uB->out,monitorL)<=0.f)return fail(__LINE__);}
 // 2. Broadcast and FOH edits: a pre-fader channel-tap monitor mix stays bit-identical.
 {auto tB=p1audit::newProjectBench(4),uB=p1audit::newProjectBench(4);if(!tB->ready||!uB->ready)return fail(__LINE__);
  for(auto* b:{tB.get(),uB.get()}){Engine& e=b->e;const int m=e.addMonitorMix("Keys");e.iem[(size_t)m].pair=monitorPair;for(int c=0;c<e.channelCount();++c)e.setMonitorSend(c,m,.4f);b->run(4);}
  Engine& u=uB->e;pdctest::put(u.channelInserts[1],0,std::make_unique<TestDelayEffect>(0,.5f));
  for(int k=0;k<80;++k){
   switch(k%10){
    case 0:u.ch[k%4].gain=.1f*(float)(k%7);break;
    case 1:u.ch[k%4].mute=!u.ch[k%4].mute.load();break;
    case 2:u.ch[k%4].broadcastGain=.05f*(float)(k%9);break;
    case 3:u.broadcastMasterGain=.3f+.05f*(float)(k%5);break;
    case 4:u.ch[k%4].pan=(float)(k%3)-1.f;break;
    case 5:u.master=.2f*(float)(k%5);break;
    case 6:u.ch[k%4].broadcastMute=!u.ch[k%4].broadcastMute.load();break;
    case 7:u.busGain[(size_t)(k%4)]=.3f;break;
    case 8:u.ch[k%4].solo=!u.ch[k%4].solo.load();break;
    default:u.masterMute=!u.masterMute.load();break;}
   tB->run();uB->run();
   if(!routetest::same(tB->out,uB->out,monitorL)||!routetest::same(tB->out,uB->out,monitorR))return fail(__LINE__);}
  if(p2test::blockPeak(uB->out,monitorL)<=0.f)return fail(__LINE__);}
 return true;
}

inline bool testPhase2PdcIsolation(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;e.enabled=true;
 pdctest::put(e.channelInserts[0],0,std::make_unique<routetest::DelayEffect>(512));
 pdctest::put(e.masterInserts,0,std::make_unique<routetest::DelayEffect>(96));
 pdctest::put(e.broadcastInserts,0,std::make_unique<routetest::DelayEffect>(480));
 pdctest::put(e.channelInserts[1],0,std::make_unique<TestDelayEffect>(0,1.f));
 // Low latency (default): both delayed Main effects are skipped; Broadcast is
 // in its own (Low latency) mode, so its effect is skipped too.
 {const auto v=e.pluginLatencyInventory();int fohLines=0,skipped=0,zero=0;
  for(const auto& l:v.lines){if(l.foh)++fohLines;if(l.skipped)++skipped;if(l.samples==0)++zero;}
  if(v.compensated||v.monitorPath!=0||fohLines!=0||skipped!=3||zero!=1||v.mainMaster!=0||v.mainPath!=0)return fail(__LINE__);
  const int threshold=Engine::highLatencyThreshold(48000.0);if(threshold!=48||v.highOnFoh!=0)return fail(__LINE__);}
 if(!e.insertLatencyAdvice(0,0).contains("Low latency mode")||!e.insertLatencyAdvice(e.rackCount(),0).contains("Low latency mode"))return fail(__LINE__);
 if(e.insertLatencyAdvice(e.broadcastRackIndex(),0).isNotEmpty()||e.insertLatencyAdvice(1,0).isNotEmpty())return fail(__LINE__);
 if(!e.skipsMasterDelay()||pdctest::arrival(*b,0,0,64)!=pdctest::impulseAt||e.masterInserts.slots[0].bypass.load())return fail(__LINE__);
 // Compensated Main: the channel effect now delays FOH; the advice says so.
 e.enabled=false;if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;b->run(4);
 {const auto v=e.pluginLatencyInventory();int foh=0;for(const auto& l:v.lines)if(l.foh)foh+=l.samples;if(foh!=512+96||!v.compensated||e.skipsMasterDelay())return fail(__LINE__);}
 if(!e.insertLatencyAdvice(0,0).contains("Compensated mode"))return fail(__LINE__);
 // Parallel paths use the longest delay. A serial master may exceed the alignment ring budget.
 pdctest::put(e.channelInserts[1],1,std::make_unique<routetest::DelayEffect>(128));
 pdctest::put(e.masterInserts,1,std::make_unique<routetest::DelayEffect>(4800));
 if(e.latencyBreakdown().mainPlugins!=512+96+4800)return fail(__LINE__);
 e.masterInserts.slots[1].bypass=true;e.channelInserts[1].slots[1].bypass=true;
 if(e.latencyBreakdown().mainPlugins!=512+96)return fail(__LINE__);
 // Broadcast compensation (Quality mode) changes Broadcast timing only.
 const int main0=pdctest::arrival(*b,0,0,64);
 if(!e.setBroadcastCompensated(true))return fail(__LINE__);pdctest::broadcastOn(e,0);
 const int main1=pdctest::arrival(*b,0,0,64);
 {const auto v=e.pluginLatencyInventory();bool bcLine=false;for(const auto& l:v.lines)if(l.broadcast&&l.samples==480&&!l.foh)bcLine=true;if(!bcLine||v.broadcastPath<480)return fail(__LINE__);}
 if(main0!=pdctest::impulseAt+512+96||main1!=main0)return fail(__LINE__);
 // Safe option: bypass every Main latency effect; FOH returns to 0 added samples.
 if(e.bypassMainLatencyPlugins()!=2)return fail(__LINE__);b->run(4);
 if(pdctest::arrival(*b,0,0,64)!=pdctest::impulseAt||e.latencyBreakdown().mainInternal!=0)return fail(__LINE__);
 return true;
}

inline bool testPhase2SmallBuffers(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 constexpr long long total=8192;
 std::vector<std::vector<float>> reference;
 for(int blockSize:{512,256,128,64,32,16}){
  SynthRig r(4,blockSize);Engine& e=r.e;
  for(int c=0;c<4;++c){auto& ch=e.ch[c];ch.hp=80.f;ch.ratio=3.f;ch.threshold=-20.f;ch.eqGain[1]=4.f;ch.pan=(float)c/3.f-.5f;ch.bus=c%2;}
  const int m=e.addMonitorMix("IEM");e.iem[(size_t)m].pair=4;for(int c=0;c<4;++c)e.setMonitorSend(c,m,.5f);
  std::vector<std::vector<float>> got(3);
  while(r.position<total){r.run([](int k,long long t){return programme(k,t);});
   for(int i=0;i<blockSize;++i){got[0].push_back(r.out.getSample(0,i));got[1].push_back(r.out.getSample(1,i));got[2].push_back(r.out.getSample(8,i));}}
  if(reference.empty()){reference=got;continue;}
  float worst=0.f;size_t worstAt=0,worstK=0;for(size_t k=0;k<3;++k)for(size_t i=1024;i<(size_t)total;++i){   /* after the first 1024 samples: send and output gains ramp in over one block, so the ramp length follows the buffer size */const float d=std::abs(got[k][i]-reference[k][i]);if(d>worst){worst=d;worstAt=i;worstK=k;}}
  if(worst>0.f)testLogLine("  largest difference at sample "+juce::String((juce::int64)worstAt)+" of output "+juce::String((int)worstK));
  testLogLine("phase2 small buffers (simulated): "+juce::String(blockSize)+" vs 512 samples, largest difference "+juce::String(worst,8));
  if(!(worst<1.0e-4f))return fail(__LINE__);
  for(auto& v:got)for(float x:v)if(!std::isfinite(x))return fail(__LINE__);}
 bench::Config c;c.channels=8;c.block=16;c.seconds=1;c.broadcastMix=true;c.monitors=2;const auto res=bench::run(c);
 if(res.config.block!=16||res.callbacks<=0||!res.outputFinite||!res.failures.isEmpty())return fail(__LINE__);
 return true;
}

inline bool testPhase2CallbackDeadline(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 {CallbackDeadline d;const double fs=48000.0;
  d.classify(.0002,.0002,0,32,fs);            // within the 667 us deadline: not a miss
  d.classify(.0010,.00095,0,32,fs);           // CPU-bound miss
  d.classify(.0030,.0001,0,32,fs);            // preempted
  d.classify(.0010,.00065,3,32,fs);           // mixed, allocated
  d.classify(.0010,-1.0,0,32,fs);             // no thread clock
  if(d.missCpuBound!=1||d.missPreempted!=1||d.missMixed!=1||d.missCpuUnknown!=1||d.missWithAllocation!=1||d.blocksWithAllocation!=1)return fail(__LINE__);
  d.reset();if(d.missCpuBound!=0||d.blocksWithAllocation!=0)return fail(__LINE__);}
 // The thread clock exists on this platform and advances with work.
 platform::calibrateThreadCpuClock();
 {const auto a=platform::threadCpuNanoseconds();volatile double x=0;for(int i=0;i<2000000;++i)x=x+std::sqrt((double)i);const auto b=platform::threadCpuNanoseconds();
  if(a<0||b<=a)return fail(__LINE__);}
 // A heap allocation inside a callback scope is counted.
 {CallbackDeadline d;{CallbackDeadline::Scope s(d,256,48000.0);void* volatile p=::operator new(64);static_cast<volatile char*>(p)[0]=1;::operator delete(p);}   /* explicit call: clang may elide a new/delete expression pair */if(d.blocksWithAllocation!=1)return fail(__LINE__);
  {CallbackDeadline::Scope s(d,256,48000.0);}if(d.blocksWithAllocation!=1||d.callbacks!=2)return fail(__LINE__);}
 // The editor retains ownership until it releases the gate. Count each rejected block too.
 auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;e.enabled=true;b->amp[0]=.3f;b->run(4);
 for(int n:{16,32,64}){
  const auto count=e.callbackDeadline.callbacks.load(),silent=e.gatedBlocks.load();
  e.callbackGate=true;b->out.setSample(0,0,1.f);
  e.audioDeviceIOCallbackWithContext(b->ip.data(),routetest::ins,b->op.data(),routetest::outs,n,{});
  if(!e.callbackGate.load()||b->out.getSample(0,0)!=0.f||e.gatedBlocks!=silent+1||e.callbackDeadline.callbacks!=count+1||e.gateWaits!=0)return fail(__LINE__);
  e.callbackGate=false;b->run();if(b->silent(0))return fail(__LINE__);
 }
 const auto silent1=e.gatedBlocks.load();
 {e.callbackGate=true;b->run();const bool silentNow=b->silent(0)&&b->silent(1);e.callbackGate=false;if(!silentNow||e.gatedBlocks.load()!=silent1+1)return fail(__LINE__);}
 b->run();if(p2test::blockPeak(b->out,0)<=1e-3f||e.callbackGate.load())return fail(__LINE__);
 return true;
}

inline bool testPhase2AllocationSafety(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto b=p1audit::newProjectBench(6);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
 for(int m=0;m<3;++m){const int k=e.addMonitorMix();e.iem[(size_t)k].pair=monitorPair+m;if(m==2)e.iem[(size_t)k].pair=7;for(int c=0;c<e.channelCount();++c)e.setMonitorSend(c,k,.3f);}
 b->run(8);
 long long allocations=0;
 for(int k=0;k<64;++k){
  // Message-thread edits between blocks (they never allocate on the audio thread).
  e.setMonitorSend(k%6,k%3,.1f*(float)(k%7));e.setMonitorPan(k%6,k%3,(float)(k%3)-1.f);e.setMonitorMixLevel(k%3,.7f,k%9==0);e.setMonitorMixTap(k%3,k%2?iem::tapInput:iem::tapChannel,k%4==0);
  if(k==20)e.removeMonitorMix(1);if(k==30){const int m=e.addMonitorMix();e.iem[(size_t)m].pair=monitorPair+1;}
  juce::AudioIODeviceCallbackContext ctx{};b->in.clear();for(int c=0;c<routetest::ins;++c)for(int i=0;i<routetest::block;++i)b->in.setSample(c,i,.1f*(float)std::sin(.01*(k*routetest::block+i)*(c+1)));
  b->out.clear();{allocprobe::Scope probe;e.audioDeviceIOCallbackWithContext(b->ip.data(),routetest::ins,b->op.data(),routetest::outs,routetest::block,ctx);allocations+=probe.count();}}
 if(allocations!=0){testLogLine("phase2 allocations on the audio thread: "+juce::String(allocations));return fail(__LINE__);}
 if(e.callbackDeadline.blocksWithAllocation.load()!=0)return fail(__LINE__);
 return true;
}

inline bool testPhase2Workload(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 for(int channels:{64,128}){bench::Config c;c.channels=channels;c.block=32;c.seconds=channels==64?2:1;c.broadcastMix=true;c.monitors=4;c.ai=channels==64;
  const auto r=bench::run(c);
  testLogLine("phase2 workload (simulated, unpaced VM): "+juce::String(channels)+" ch @32, Main + Broadcast + 4 monitor mixes"+(c.ai?" + AI":"")+": mean "+juce::String(r.mean,1)+"% p99 "+juce::String(r.p99,1)+"% p99.9 "+juce::String(r.p999,1)+"% max "+juce::String(r.max,1)+"%, misses "+juce::String(r.overBudget)+" (cpu "+juce::String(r.missCpuBound)+", preempted "+juce::String(r.missPreempted)+"), allocating blocks "+juce::String(r.blocksWithAllocation));
  if(r.callbacks<=0||!r.outputFinite||!r.failures.isEmpty())return fail(__LINE__);
  if(r.rssWarmKb>0&&r.rssEndKb-r.rssWarmKb>8192)return fail(__LINE__);
  if(r.blocksWithAllocation!=0)return fail(__LINE__);}
 return true;
}

inline bool testPhase2ChannelEdits(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto b=std::make_unique<Bench>(3);if(!b->ready)return fail(__LINE__);Engine& e=b->e;e.enabled=true;
 b->amp.fill(0.f);b->amp[1]=.3f;   /* only input 2 (channel 2) carries signal */
 const int m=e.addMonitorMix("Bass");e.iem[(size_t)m].pair=monitorPair;e.setMonitorSend(1,m,1.f);e.setMonitorSend(0,m,1.f);e.setMonitorSend(2,m,0.f);
 b->run(6);const float before=blockPeak(b->out,monitorL);if(before<1e-3f)return fail(__LINE__);
 // Delete channel 1: channel 2 moves to index 0 and keeps its send.
 if(!e.removeChannel(0))return fail(__LINE__);
 if(e.ch[0].iemSend[(size_t)m].load()!=1.f||e.ch[1].iemSend[(size_t)m].load()!=0.f)return fail(__LINE__);
 b->run(4);if(std::abs(blockPeak(b->out,monitorL)-before)>1e-3f)return fail(__LINE__);
 // A new channel starts with no send (nothing appears in a performer's ears unasked).
 if(!e.addChannels({1}))return fail(__LINE__);
 if(e.ch[e.channelCount()-1].iemSend[(size_t)m].load()!=0.f)return fail(__LINE__);
 b->run(4);if(std::abs(blockPeak(b->out,monitorL)-before)>1e-3f)return fail(__LINE__);
 // Internal-only mixes meter independently, including opposite pans, with no output writes.
 if(e.setMonitorMixPair(m,-1).isNotEmpty())return fail(__LINE__);
 for(int i=0;i<iem::maxMixes;++i){
  if(i&&e.addMonitorMix()!=i)return fail(__LINE__);
  e.setMonitorSend(0,i,1.f);e.setMonitorPan(0,i,i%2?1.f:-1.f);e.setMonitorMixLevel(i,.1f*(i+1),false);
 }
 b->run(4);float prev=0;
 for(int i=0;i<iem::maxMixes;++i){auto& x=e.iem[i];
  const float l=x.peakL.load(),r=x.peakR.load();
  if(x.available.load()||x.pair.load()!=-1||(i%2?l:r)!=0.f||l+r<=prev)return fail(__LINE__);
  prev=l+r;}
 if(!b->silent(monitorL)||!b->silent(monitorR))return fail(__LINE__);
 for(int i=1;i<iem::maxMixes;++i)e.removeMonitorMix(i);
 const int custom=e.outputTargetPair({8,10});
 if(custom<0||e.setMonitorMixPair(m,custom).isNotEmpty()||!e.customSlotReferenced(pulse::io::customIndex(custom)))return fail(__LINE__);
 b->run(2);if(b->silent(monitorL))return fail(__LINE__);
 e.removeMonitorMix(m);if(e.addMonitorMix()!=m||e.setMonitorMixPair(m,monitorPair).isNotEmpty())return fail(__LINE__);
 b->run();if(!b->silent(monitorL)||!b->silent(monitorR))return fail(__LINE__);
 e.setMonitorSend(0,m,1.f);b->run(2);
 // Removing the mix silences its output and clears its sends.
 e.removeMonitorMix(m);b->run(2);if(!b->silent(monitorL)||e.ch[0].iemSend[(size_t)m].load()!=0.f)return fail(__LINE__);
 return true;
}

inline bool testPhase2DeviceRecovery(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 SynthRig r(2,64);Engine& e=r.e;const int m=e.addMonitorMix();e.iem[(size_t)m].pair=4;e.setMonitorSend(0,m,1.f);
 auto tone=[](int k,long long t){return k==0?.4f*(float)std::sin(.05*(double)t):0.f;};
 for(int k=0;k<8;++k)r.run(tone);if(!e.iem[(size_t)m].available.load()||blockPeak(r.out,8)<.1f)return fail(__LINE__);
 // Driver error: silent, nothing non-finite.
 e.audioDeviceError("simulated driver error");r.run(tone);if(blockPeak(r.out,8)!=0.f||e.iem[(size_t)m].available.load())return fail(__LINE__);
 // Stop / restart (a driver reset): ramps back in from silence, then full level.
 e.audioDeviceStopped();if(e.iem[(size_t)m].available.load())return fail(__LINE__);
 e.deviceFault=false;e.audioDeviceAboutToStart(r.device.get());e.enabled=true;r.run(tone);
 const float first=std::abs(r.out.getSample(8,0));if(first>.02f)return fail(__LINE__);
 for(int k=0;k<4;++k)r.run(tone);if(blockPeak(r.out,8)<.1f)return fail(__LINE__);
 for(int i=0;i<r.block;++i)if(!std::isfinite(r.out.getSample(8,i)))return fail(__LINE__);
 return true;
}

inline bool testPhase2LatencyReport(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;e.enabled=true;b->run(2);
 {const auto r=e.latencyBreakdown();
  if(r.buffer!=routetest::block||r.mainInternal!=0||r.monitorInternal!=0||r.measured)return fail(__LINE__);
  if(!routetest::contains(r.notes,"not the round-trip latency")||!routetest::contains(r.notes,"Hardware direct monitoring"))return fail(__LINE__);
  if(r.driverReports&&r.driverRoundTripFoh()!=r.hardwareIn+r.hardwareOut)return fail(__LINE__);
  if(!r.driverReports&&!routetest::contains(r.notes,"reports no input / output latency"))return fail(__LINE__);}
 auto* device=dynamic_cast<devtest::VirtualDevice*>(e.devices.getCurrentAudioDevice());if(!device)return fail(__LINE__);
 device->driverIn=111;device->driverOut=222;
 if(!e.latencyBreakdown().driverReports||e.latencyBreakdown().driverRoundTripFoh()!=333)return fail(__LINE__);
 device->driverIn=0;if(e.latencyBreakdown().driverReports)return fail(__LINE__);device->driverOut=0;
 if(e.startRoundTripMeasurement(0,6).isEmpty()||e.startRoundTripMeasurement(12,6).isNotEmpty())return fail(__LINE__);
 const int guard=e.addMonitorMix();if(e.setMonitorMixPair(guard,6).isNotEmpty())return fail(__LINE__);
 b->run();if(!b->silent(12)||!b->silent(13)||e.roundTrip.status()!=hwinsert::LoopMeasure::aborted)return fail(__LINE__);
 e.removeMonitorMix(guard);
 // Loopback measurement through a simulated 300-sample cable from Out 13/14 to In 7/8.
 if(auto error=e.startRoundTripMeasurement(12,6);error.isNotEmpty()){testLogLine("round trip start: "+error);return fail(__LINE__);}
 {std::vector<float> cable(300+routetest::block*2,0.f);size_t w=0;juce::AudioIODeviceCallbackContext ctx{};juce::String message;bool finished=false;
  for(int k=0;k<400&&!finished;++k){b->in.clear();
   for(int i=0;i<routetest::block;++i){b->in.setSample(6,i,cable[(w+i)%cable.size()]);}
   b->out.clear();e.audioDeviceIOCallbackWithContext(b->ip.data(),routetest::ins,b->op.data(),routetest::outs,routetest::block,ctx);
   for(int i=0;i<routetest::block;++i)cable[(w+i+300)%cable.size()]=b->out.getSample(12,i);w+=routetest::block;
   finished=e.pollRoundTripMeasurement(message);}
  testLogLine("phase2 round trip (simulated 300-sample loopback): "+message);
  if(!finished||!e.measuredRoundTrip.valid||e.measuredRoundTrip.samples!=300)return fail(__LINE__);
  const auto r=e.latencyBreakdown();if(!r.measured||r.measuredSamples!=300)return fail(__LINE__);}
 e.compensated=true;if(e.latencyBreakdown().measured)return fail(__LINE__);e.compensated=false;
 ++e.deviceEpoch;if(e.latencyBreakdown().measured)return fail(__LINE__);
 // Physical measurement can exceed the external-insert ring budget.
 if(!e.startRoundTripMeasurement(12,6).isEmpty())return fail(__LINE__);
 {std::vector<float> cable(5120,0.f);int pos=0;b->amp[0]=.3f;
  while(e.roundTrip.busy()&&pos<60000){
   b->in.clear();for(int i=0;i<routetest::block;++i){
    b->in.setSample(0,i,.25f);b->in.setSample(6,i,cable[(pos+i)%5120]);}
   e.audioDeviceIOCallbackWithContext(b->ip.data(),routetest::ins,b->op.data(),routetest::outs,routetest::block,{});
   for(int c=0;c<routetest::outs;++c)if(c!=12&&c!=13&&!b->silent(c))return fail(__LINE__);
   for(int i=0;i<routetest::block;++i)cable[(pos+i)%5120]=b->out.getSample(12,i);
   pos+=routetest::block;}
  juce::String message;if(e.roundTrip.result().ok||!e.pollRoundTripMeasurement(message)||!e.latencyBreakdown().measured||e.measuredRoundTrip.samples!=5120)return fail(__LINE__);}
 // Output conflicts: a monitor mix's output is refused to every other destination, and vice versa.
 {const int m=e.addMonitorMix("Vox");if(m<0||e.setMonitorMixPair(m,monitorPair).isNotEmpty())return fail(__LINE__);
  if(e.setOutputPair(2,monitorPair)||e.setBroadcastPair(monitorPair)||e.setBroadcastCopyPair(0,monitorPair)||e.setControlRoomPair(cr::speakerA,monitorPair))return fail(__LINE__);
  if(!e.outputPairUser(monitorPair).contains("Vox")||!e.outputRouteRefusal(0,monitorPair).contains("monitor mix"))return fail(__LINE__);
  if(!e.setMonitorMixPair(m,0).contains("Main"))return fail(__LINE__);   /* Out 1/2 carries Main */
  if(!e.setMonitorMixPair(m,2).contains("AUX 2"))return fail(__LINE__);
  const int other=e.addMonitorMix("Gtr");if(!e.setMonitorMixPair(other,monitorPair).contains("Vox"))return fail(__LINE__);
  if(e.setMonitorMixPair(other,99).isEmpty()||e.setMonitorMixPair(other,-1).isNotEmpty())return fail(__LINE__);
  for(int k=e.monitorMixCount();k<iem::maxMixes;++k)if(e.addMonitorMix()<0)return fail(__LINE__);
  if(e.addMonitorMix()!=-1||e.monitorMixCount()!=iem::maxMixes)return fail(__LINE__);
  for(int k=0;k<iem::maxMixes;++k)e.removeMonitorMix(k);if(e.monitorMixCount()!=0)return fail(__LINE__);}
 // Project: save and load monitor mixes (attributes only; a project without them has no mix).
 {const int m=e.addMonitorMix("Drums");e.setMonitorMixPair(m,monitorPair);e.setMonitorSend(1,m,.7f);e.setMonitorPan(1,m,.25f);e.setMonitorMixLevel(m,.8f,true);e.setMonitorMixTap(m,iem::tapInput,true);
  juce::XmlElement root("PulseProject");for(int c=0;c<e.channelCount();++c)root.createNewChildElement("Channel");MonitorMixProject::save(e,root);
  const int children=root.getNumChildElements();
  e.removeMonitorMix(m);e.ch[1].iemSend[(size_t)m]=0.f;
  const auto notes=MonitorMixProject::load(e,root,e.channelCount());
  const auto& x=e.iem[(size_t)m];
  if(!notes.isEmpty()||children!=e.channelCount()||!x.exists.load()||x.name!="Drums"||x.pair.load()!=monitorPair||std::abs(x.gain.load()-.8f)>1e-6f||!x.mute.load()||x.tap.load()!=iem::tapInput||!x.postFader.load())return fail(__LINE__);
  if(std::abs(e.ch[1].iemSend[(size_t)m].load()-.7f)>1e-6f||std::abs(e.ch[1].iemPan[(size_t)m].load()-.25f)>1e-6f||e.ch[0].iemSend[(size_t)m].load()!=0.f)return fail(__LINE__);
  juce::XmlElement legacy("PulseProject");MonitorMixProject::load(e,legacy,0);if(e.monitorMixCount()!=0)return fail(__LINE__);
  // A saved output that another destination took meanwhile is dropped with a note, never shared.
  e.auxPair[2]=monitorPair;const auto clash=MonitorMixProject::load(e,root,e.channelCount());e.auxPair[2]=3;
  if(clash.size()!=1||e.iem[(size_t)m].pair.load()!=-1)return fail(__LINE__);}
 return true;
}

inline bool testPhase2MonitorPanel(){
 using namespace p2test;auto fail=[](int line){return testFailure(__FILE__,line);};
 auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;e.enabled=true;b->amp[0]=.3f;
 juce::OwnedArray<Strip> strips;for(int c=0;c<e.channelCount();++c)strips.add(new Strip(e.ch[c],c));
 MonitorMixPage page(e,strips);page.setQuietForTest(true);page.setSize(900,600);page.refresh();
 if(e.monitorMixCount()!=0||page.mixBoxForTest().getNumItems()!=0)return fail(__LINE__);   /* nothing by default */
 page.addButtonForTest().onClick();
 if(e.monitorMixCount()!=1||page.mixBoxForTest().getSelectedId()!=1)return fail(__LINE__);
 page.refresh();auto& route=page.routeBoxForTest();
 route.setSelectedId(pulse::ioui::idFor(0),juce::sendNotificationSync);   /* Out 1/2 carries Main: refused, stays on No output */
 if(e.iem[0].pair.load()!=-1||!page.lastMessageForTest().contains("Main"))return fail(__LINE__);
 route.setSelectedId(pulse::ioui::idFor(monitorPair),juce::sendNotificationSync);if(e.iem[0].pair.load()!=monitorPair)return fail(__LINE__);
 auto* send=page.sendSliderForTest(0);if(!send)return fail(__LINE__);send->setValue(0.0,juce::sendNotificationSync);
 if(std::abs(e.ch[0].iemSend[0].load()-1.f)>1e-4f)return fail(__LINE__);
 b->run(4);if(blockPeak(b->out,monitorL)<1e-3f)return fail(__LINE__);
 send->setValue(-60.0,juce::sendNotificationSync);if(e.ch[0].iemSend[0].load()!=0.f)return fail(__LINE__);
 return true;
}
}
