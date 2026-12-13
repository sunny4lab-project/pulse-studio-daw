#pragma once
// Phase 6 professional broadcast plug-in delay compensation regression tests (docs/BROADCAST_PDC.md). Every timing check
// is impulse based: a single 0.5 sample is injected on an input and its arrival is located on an output, block by
// block, through the real Engine callback on the virtual 8-in / 16-out driver. Plug-ins are synthetic (pure delays,
// keyed, runaway) or crash-safe test effects in the sandbox helper. Engines are heap-allocated (Windows 1 MB stack).
//  testBroadcastPdc          - Broadcast Low latency vs Compensated: serial chains, parallel tracks, FOH-following
//                              channels, bus racks, master rack, zero-latency / bypassed / reordered effects, latency
//                              changes while running, report in samples and ms, fault fallback; Main unchanged
//  testPdcIsolation          - Main PDC changes never alter Broadcast output; Broadcast mode and effects never alter
//                              Main or Control Room output; nothing arms by itself
//  testPdcSendsSidechain     - Main subgroup AUX sends (pre / post fader) aligned, sidechain keys aligned on channel
//                              and bus racks
//  testPdcCrashSafe          - crash-safe (sandboxed) effect keeps its latency after the helper dies; runaway effect
//                              bypassed by the guard and the mix re-aligned
//  testHardwareInsert        - round-trip measurement on a synthetic loopback, refusals, hardware insert compensated
//                              like a plug-in, no sending while LIVE is off, port conflicts, project identifier
//  testBroadcastAvSync       - automatic A/V delay, sample-exact residual, hold while LIVE, re-sync, audio later than video
#include "TestDiagnostics.h"
#include "AdvancedRoutingTests.h"
#include "PluginSandbox.h"
#include "HardwareInsert.h"

namespace pulse {
namespace pdctest {
using routetest::Bench;using routetest::DelayEffect;using routetest::KeyedEffect;using routetest::contains;using routetest::block;using routetest::fs;
constexpr int impulseAt=40;
// A delay whose reported latency the test can change while audio runs (as a plug-in does when its mode changes).
class VariableDelay final : public routetest::TestEffect {
 std::array<std::vector<float>,2> ring;int cursor=0;
public:
 explicit VariableDelay(int samples):TestEffect(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())){setLatencySamples(samples);for(auto& r:ring)r.assign(4097,0.f);}
 const juce::String getName()const override{return "Test variable delay";}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{const int size=(int)ring[0].size(),d=getLatencySamples();
  for(int i=0;i<b.getNumSamples();++i){const int read=(cursor+size-d)%size;for(int c=0;c<2;++c){const float x=b.getSample(c,i);ring[(size_t)c][(size_t)cursor]=x;b.setSample(c,i,ring[(size_t)c][(size_t)read]);}cursor=(cursor+1)%size;}}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Routing Test";d.fileOrIdentifier="pulse-test-variable";d.uniqueId=83;d.numInputChannels=2;d.numOutputChannels=2;}
};
// A 64-sample delay that starts returning NaN after `healthy` blocks (a runaway effect).
class RunawayDelay final : public routetest::TestEffect {
 DelayEffect inner{64};int blocks=0,healthy;
public:
 explicit RunawayDelay(int healthyBlocks):TestEffect(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),healthy(healthyBlocks){setLatencySamples(64);}
 const juce::String getName()const override{return "Test runaway delay";}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m)override{inner.processBlock(b,m);if(++blocks>healthy)for(int c=0;c<2;++c)for(int i=0;i<b.getNumSamples();++i)b.setSample(c,i,std::numeric_limits<float>::quiet_NaN());}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Routing Test";d.fileOrIdentifier="pulse-test-runaway";d.uniqueId=84;d.numInputChannels=2;d.numOutputChannels=2;}
};
// Arrival (absolute sample index since the impulse block started) of an impulse injected on `input`, located on output
// `output` as its largest absolute sample over `blocks` blocks. -1 when nothing arrives. Flushes afterwards.
inline int arrival(Bench& b,int input,int output,int blocks=48){
 b.run(blocks);   // drain earlier impulses out of every delay line
 b.impulseInput=input;b.impulseAt=impulseAt;float best=0;int at=-1;
 for(int k=0;k<blocks;++k){b.run();for(int i=0;i<block;++i){const float v=std::abs(b.out.getSample(output,i));if(v>best){best=v;at=k*block+i;}}}
 return best>1e-3f?at:-1;}
inline void put(pulse::InsertRack& rack,int slot,std::unique_ptr<juce::AudioPluginInstance> p){rack.slots[(size_t)slot].plugin=std::move(p);rack.slots[(size_t)slot].bypass=false;rack.prepare(fs,block);}
// Broadcast on AUX 1 (outputs 3/4) with FOH channels following into Broadcast bus `bus`.
inline void broadcastOn(Engine& e,int bus=0){for(auto& c:e.ch){c.broadcastGain=1.f;c.broadcastBus=bus;c.broadcastMute=false;}e.broadcastPair=1;e.broadcastMasterGain=1.f;e.broadcastLimiter.prepare();}   // Broadcast Master on outputs 3/4
inline int addTrack(Engine& e,int input,int bus){if(!e.addIndependentBroadcast())return -1;const int i=e.broadcastChannelCount()-1;auto& t=e.broadcastChannel(i);
 t.broadcastSource=input;t.broadcastRightSource=-1;t.broadcastBus=bus;t.broadcastMute=false;t.broadcastGain=1.f;return i;}
inline pulse::InsertRack& trackRack(Engine& e,int index){return *e.broadcastChannel(index).inserts;}
}

inline bool testBroadcastPdc(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
 broadcastOn(e,0);
 const int a=addTrack(e,2,0),t=addTrack(e,3,1);if(a<0||t<0)return fail(__LINE__);
 put(trackRack(e,a),0,std::make_unique<DelayEffect>(100));                                      // parallel path: 100
 put(trackRack(e,t),0,std::make_unique<DelayEffect>(30));put(trackRack(e,t),1,std::make_unique<DelayEffect>(20));   // serial chain: 50
 put(e.broadcastBusInserts[1],0,std::make_unique<DelayEffect>(64));                               // bus 1: 64
 put(e.broadcastBusInserts[0],0,std::make_unique<VariableDelay>(0));                             // zero-latency effect (runs in both modes)
 const int bcOut=2,mainOut=0;
 // ---- Low latency (default): latency effects bypassed and listed; every path arrives together ----
 e.enabled=true;
 const int base=arrival(b,0,bcOut),mainBase=arrival(b,0,mainOut);
 {const int x2=arrival(b,2,bcOut),x3=arrival(b,3,bcOut);testLogLine("low latency arrivals: foh "+String(base)+" main "+String(mainBase)+" trackA "+String(x2)+" trackB "+String(x3));
  if(base<0||mainBase<0||x2!=base||x3!=base)return fail(__LINE__);}
 {const auto r=e.broadcastLatencyReport();if(r.compensated||r.channelAlign!=0||r.busAlign!=0||!contains(r.notes,"bypassed in Broadcast Low latency mode"))return fail(__LINE__);
  int bypassedNotes=0;for(auto& n:r.notes)bypassedNotes+=n.contains("bypassed in Broadcast Low latency");if(bypassedNotes!=4)return fail(__LINE__);}
 // ---- Compensated: refused while LIVE; then every path is delayed to the longest (100 + 64) ----
 if(e.setBroadcastCompensated(true))return fail(__LINE__);
 e.enabled=false;if(!e.setBroadcastCompensated(true))return fail(__LINE__);e.enabled=true;
 const int c0=arrival(b,0,bcOut),c2=arrival(b,2,bcOut),c3=arrival(b,3,bcOut),c1=arrival(b,1,bcOut);
 if(c0!=base+164||c2!=c0||c3!=c0||c1!=c0)return fail(__LINE__);
 if(arrival(b,0,mainOut)!=mainBase)return fail(__LINE__);                                        // Main never waits for Broadcast
 {const auto r=e.broadcastLatencyReport();
  if(!r.compensated||r.fault||r.channelAlign!=100||r.busAlign!=64||r.tracks.size()!=2||r.busPlugin[1]!=64||r.busCompensation[0]!=64||r.busCompensation[1]!=0)return fail(__LINE__);
  for(auto& l:r.tracks){if(l.total!=164)return fail(__LINE__);if(l.index==a&&(l.plugin!=100||l.compensation!=0))return fail(__LINE__);if(l.index==t&&(l.plugin!=50||l.compensation!=50))return fail(__LINE__);}
  if(std::abs(r.ms(r.channelAlign+r.busAlign)-164000.0/fs)>1e-9)return fail(__LINE__);
  const auto lat=e.broadcastLatency();if(lat.pdc!=164||lat.total()!=r.total)return fail(__LINE__);
  testLogLine("broadcast pdc: base "+String(base)+" smp, compensated "+String(c0)+" smp, alignment 164 smp = "+String(r.ms(164),3)+" ms, processing "+String(r.processing)+" smp");}
 // ---- Bypassed effect while running: the plan follows (track A now 0, longest 50 + 64) ----
 trackRack(e,a).slots[0].bypass=true;
 if(arrival(b,2,bcOut)!=base+114||arrival(b,0,bcOut)!=base+114||arrival(b,3,bcOut)!=base+114)return fail(__LINE__);
 trackRack(e,a).slots[0].bypass=false;
 // ---- Reordered chain: same total, still aligned ----
 e.enabled=false;if(!e.reorderInsert(e.broadcastTrackRackIndex(1),0,3))return fail(__LINE__);e.enabled=true;
 if(trackRack(e,t).slots[3].plugin==nullptr||arrival(b,3,bcOut)!=base+164||arrival(b,0,bcOut)!=base+164)return fail(__LINE__);
 // ---- Latency change reported while running (100 -> 20): re-planned, still aligned ----
 e.enabled=false;put(trackRack(e,a),0,std::make_unique<VariableDelay>(100));e.enabled=true;
 if(arrival(b,2,bcOut)!=base+164)return fail(__LINE__);
 trackRack(e,a).slots[0].plugin->setLatencySamples(20);
 if(arrival(b,2,bcOut)!=base+114||arrival(b,0,bcOut)!=base+114||arrival(b,3,bcOut)!=base+114)return fail(__LINE__);
 // ---- Program Master rack (master insert compensation): the whole programme moves, reported, Main untouched ----
 e.enabled=false;put(e.broadcastInserts,0,std::make_unique<DelayEffect>(48));e.enabled=true;
 if(arrival(b,0,bcOut)!=base+114+48||arrival(b,3,bcOut)!=base+114+48||arrival(b,0,mainOut)!=mainBase)return fail(__LINE__);
 if(e.broadcastLatencyReport().master!=48)return fail(__LINE__);
 // ---- Over the 8192-sample limit: Broadcast falls back to Low latency, flags it; Main and LIVE are untouched ----
 e.enabled=false;for(int k=1;k<3;++k)put(e.broadcastBusInserts[k],2,std::make_unique<DelayEffect>(4096));put(e.broadcastBusInserts[1],3,std::make_unique<DelayEffect>(4096));e.enabled=true;
 b.run(4);
 if(!e.broadcastAlignmentFault.load()||!e.enabled.load()||e.alignmentFault.load())return fail(__LINE__);
 if(!contains(e.broadcastLatencyReport().notes,"Broadcast latency compensation is unavailable")||!contains(e.routingWarnings(),"Broadcast latency compensation is unavailable"))return fail(__LINE__);
 if(arrival(b,0,bcOut)!=base+48||arrival(b,2,bcOut)!=base+48||arrival(b,0,mainOut)!=mainBase)return fail(__LINE__);   // master rack still runs
 return true;
}

inline bool testPdcIsolation(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 auto tB=std::make_unique<Bench>(3),uB=std::make_unique<Bench>(3);if(!tB->ready||!uB->ready)return fail(__LINE__);
 for(auto* b:{tB.get(),uB.get()}){Engine& x=b->e;broadcastOn(x,0);x.ch[1].bus=1;x.ch[2].bus=2;if(!x.setControlRoomPair(cr::speakerA,7))return fail(__LINE__);x.monitorSource=Engine::monitorMain;
  if(addTrack(x,3,1)<0)return fail(__LINE__);b->amp[0]=.2f;b->amp[1]=.15f;b->amp[2]=.1f;b->amp[3]=.12f;}
 Engine& u=uB->e;
 // 1) Main PDC with Main latency effects in U only: Broadcast outputs stay bit-identical to T.
 put(u.channelInserts[0],0,std::make_unique<DelayEffect>(96));put(u.busInserts[1],0,std::make_unique<DelayEffect>(40));if(!u.setCompensated(true))return fail(__LINE__);
 for(auto* b:{tB.get(),uB.get()})b->e.enabled=true;
 for(int k=0;k<120;++k){tB->run();uB->run();if(!routetest::same(tB->out,uB->out,2)||!routetest::same(tB->out,uB->out,3))return fail(__LINE__);}
 if(routetest::same(tB->out,uB->out,0))return fail(__LINE__);   // Main itself did change (sanity)
 // 2) Broadcast Compensated with Broadcast latency effects in U only (Main PDC off again): Main and Control Room bit-identical.
 for(auto* b:{tB.get(),uB.get()})b->e.enabled=false;
 if(!u.setCompensated(false))return fail(__LINE__);u.channelInserts[0].slots[0].plugin.reset();u.busInserts[1].slots[0].plugin.reset();
 put(u.broadcastBusInserts[1],0,std::make_unique<DelayEffect>(200));put(pdctest::trackRack(u,u.broadcastChannelCount()-1),0,std::make_unique<DelayEffect>(77));put(u.broadcastInserts,0,std::make_unique<DelayEffect>(33));
 if(!u.setBroadcastCompensated(true))return fail(__LINE__);
 for(auto* b:{tB.get(),uB.get()})b->e.enabled=true;
 for(int k=0;k<120;++k){tB->run();uB->run();for(int o:{0,1,14,15})if(!routetest::same(tB->out,uB->out,o))return fail(__LINE__);}
 if(routetest::same(tB->out,uB->out,2))return fail(__LINE__);   // Broadcast itself did change (sanity)
 // CPU: callback time per 256-sample block, both engines with the same signals (evidence only, not asserted).
 {auto time=[&](Bench& b){const auto t0=juce::Time::getHighResolutionTicks();b.run(2000);return 1e6*juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks()-t0)/2000.0;};
  const double plain=time(*tB),comp=time(*uB);
  testLogLine("pdc cpu: callback "+String(plain,1)+" us/block without Broadcast PDC, "+String(comp,1)+" us/block with Broadcast Compensated (3 delay effects, 310 smp alignment); block budget "+String(1e6*block/fs,0)+" us");}
 // 3) Nothing armed or went LIVE by itself; the A/V delay and Main stayed on their own paths.
 if(u.auxPair[0].load()!=-1||u.auxPair[1].load()!=2||u.auxPair[2].load()!=3||u.broadcastCopyPair[0].load()!=-1||u.busDirect[0].first.load()!=-1||u.alignmentSamples.load()!=0)return fail(__LINE__);
 // 4) Mode switches are refused while LIVE (no unexpected latency mid-show).
 if(u.setBroadcastCompensated(false)||u.setCompensated(true)||!u.broadcastQualityMode.load()||u.compensated.load())return fail(__LINE__);
 return true;
}

inline bool testPdcSendsSidechain(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 // ---- Subgroup sends: ch1 > Drums > Instruments [64] > Main, ch2 > Instruments; both buses send to AUX 2 (outputs 5/6) ----
 for(const bool pre:{false,true}){
  auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
  e.ch[1].bus=1;if(e.setBusOutput(0,1).isNotEmpty())return fail(__LINE__);put(e.busInserts[1],0,std::make_unique<DelayEffect>(64));
  for(int bus:{0,1}){e.auxSend[(size_t)(bus*auxMixCount+1)]=1.f;if(!e.setAuxSendPre(bus,1,pre))return fail(__LINE__);}e.auxGain[1]=1.f;
  if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;
  const int main0=arrival(b,0,0),main1=arrival(b,1,0),aux0=arrival(b,0,4),aux1=arrival(b,1,4);
  if(main0<0||main0!=main1||aux1!=main1||aux0!=aux1)return fail(__LINE__);
  // One peak only on AUX 2 for channel 1 (its Drums send and the Instruments send it feeds arrive together, not 64 apart).
  {b.run(48);b.impulseInput=0;b.impulseAt=impulseAt;int peaks=0;for(int k=0;k<6;++k){b.run();for(int i=0;i<block;++i)if(std::abs(b.out.getSample(4,i))>1e-3f)++peaks;}if(peaks!=1)return fail(__LINE__);}
  if(e.busSendDelay[0]!=64||e.busSendDelay[1]!=0||e.sendAlignFault.load())return fail(__LINE__);
  testLogLine(String("pdc sends (")+(pre?"pre":"post")+"-fader): Main "+String(main0)+", AUX "+String(aux0)+" smp");}
 // ---- Sidechain keys: on a bus rack after a 64-sample effect, and on a channel rack after a 32-sample effect ----
 {auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
  e.ch[1].bus=1;put(e.busInserts[1],0,std::make_unique<DelayEffect>(64));put(e.busInserts[1],1,std::make_unique<KeyedEffect>());
  put(e.channelInserts[0],0,std::make_unique<DelayEffect>(32));put(e.channelInserts[0],1,std::make_unique<KeyedEffect>());
  if(e.setInsertKey(e.channelCount()+1,1,2).isNotEmpty()||e.setInsertKey(0,1,3).isNotEmpty())return fail(__LINE__);
  if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;b.run(8);
  const int total=e.alignmentSamples.load();if(total!=64)return fail(__LINE__);   // Drums: channel 1 rack 32; Instruments rack 64 (the longest path)
  // Key of the bus effect (input 3) and of the channel effect (input 4) reach Main exactly when the programme would.
  const int busKey=arrival(b,2,0),chKey=arrival(b,3,0);
  if(busKey!=impulseAt+total||chKey!=impulseAt+total)return fail(__LINE__);
  if(e.busInserts[1].keyUnaligned.load()||e.channelInserts[0].keyUnaligned.load())return fail(__LINE__);
  // Low latency mode: the delays are bypassed, keys are not delayed.
  e.enabled=false;if(!e.setCompensated(false))return fail(__LINE__);e.enabled=true;if(arrival(b,2,0)!=impulseAt||arrival(b,3,0)!=impulseAt)return fail(__LINE__);}
 return true;
}

inline bool testPdcCrashSafe(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 // ---- Crash-safe effect (helper process) reporting 64 samples, aborting after 30 blocks ----
 {auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
  juce::String error;auto fx=sandbox::SandboxedPlugin::create(sandbox::TestSandboxEffect::description("delay64crash"),fs,block,error);if(!fx)return fail(__LINE__);
  auto* raw=fx.get();if(raw->getLatencySamples()!=64)return fail(__LINE__);put(e.channelInserts[0],0,std::move(fx));
  if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;
  const int before0=arrival(b,0,0,4),before1=arrival(b,1,0,4);
  if(before0!=impulseAt+64||before1!=before0)return fail(__LINE__);
  for(int i=0;i<300&&!raw->crashed();++i){b.run();juce::Thread::sleep(10);}
  if(!raw->crashed())return fail(__LINE__);
  const int after0=arrival(b,0,0),after1=arrival(b,1,0);
  if(after0!=impulseAt+64||after1!=after0||raw->fallbackBlocks()==0)return fail(__LINE__);
  if(!contains(e.latencyReport().notes,"passes through delayed by 64 samples"))return fail(__LINE__);
  testLogLine("pdc crash-safe: before crash "+String(before0)+", after "+String(after0)+" smp ("+String((int)raw->fallbackBlocks())+" fallback blocks)");}
 // ---- Same on a Broadcast track ----
 {auto bench=std::make_unique<Bench>(1);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;broadcastOn(e,0);const int tr=addTrack(e,2,0);if(tr<0)return fail(__LINE__);
  juce::String error;auto fx=sandbox::SandboxedPlugin::create(sandbox::TestSandboxEffect::description("delay64crash"),fs,block,error);if(!fx)return fail(__LINE__);auto* raw=fx.get();
  put(trackRack(e,tr),0,std::move(fx));if(!e.setBroadcastCompensated(true))return fail(__LINE__);e.enabled=true;
  const int ref=arrival(b,0,2,4);if(ref<0||arrival(b,2,2,4)!=ref)return fail(__LINE__);
  for(int i=0;i<300&&!raw->crashed();++i){b.run();juce::Thread::sleep(10);}
  if(!raw->crashed()||arrival(b,2,2)!=ref||arrival(b,0,2)!=ref)return fail(__LINE__);
  if(!contains(e.broadcastLatencyReport().notes,"stopped"))return fail(__LINE__);}
 // ---- Runaway latency effect: the guard bypasses it and the plan re-aligns both paths at zero ----
 {auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
  put(e.channelInserts[0],0,std::make_unique<RunawayDelay>(20));if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;b.run(40);
  if(e.channelInserts[0].slots[0].fault.load()!=faultInvalidOutput||!e.channelInserts[0].slots[0].bypass.load())return fail(__LINE__);
  if(arrival(b,0,0)!=impulseAt||arrival(b,1,0)!=impulseAt||e.alignmentSamples.load()!=0)return fail(__LINE__);}
 return true;
}

inline bool testHardwareInsert(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 constexpr int send=10,ret=6,gear=300;   // outputs 11/12 -> outboard -> inputs 7/8; 300-sample round trip
 // Synthetic loopback: inputs 7/8 receive outputs 11/12 delayed by `gear` samples (when connected).
 struct Loop{std::array<std::vector<float>,2> ring{{std::vector<float>(8192,0.f),std::vector<float>(8192,0.f)}};long long written=0;bool connected=true;float noise=0.f;std::uint32_t seed=7;};
 auto runLoop=[&](Bench& b,Loop& l,int blocks){juce::AudioIODeviceCallbackContext ctx{};
  for(int k=0;k<blocks;++k){b.in.clear();
   if(b.impulseInput>=0&&b.impulseAt>=0){b.in.setSample(b.impulseInput,b.impulseAt,.5f);b.impulseInput=-1;}
   for(int c=0;c<2;++c)for(int i=0;i<block;++i){const long long at=l.written+i-gear;float v=l.connected&&at>=0?l.ring[(size_t)c][(size_t)(at%8192)]:0.f;
    if(l.noise>0.f){l.seed=l.seed*1664525u+1013904223u;v+=l.noise*((float)(l.seed>>8)/16777216.f-.5f);}b.in.setSample(ret+c,i,v);}
   b.out.clear();b.e.audioDeviceIOCallbackWithContext(b.ip.data(),routetest::ins,b.op.data(),routetest::outs,block,ctx);
   for(int c=0;c<2;++c)for(int i=0;i<block;++i)l.ring[(size_t)c][(size_t)((l.written+i)%8192)]=b.out.getSample(send+c,i);
   l.written+=block;}};
 auto measure=[&](Bench& b,Loop& l)->hwinsert::LoopMeasure::Result{if(b.e.startInsertMeasurement(send,ret).isNotEmpty())return {};
  for(int k=0;k<400&&b.e.loopMeasure.status()!=hwinsert::LoopMeasure::done&&b.e.loopMeasure.status()!=hwinsert::LoopMeasure::aborted;++k)runLoop(b,l,1);return b.e.insertMeasurementResult();};
 auto bench=std::make_unique<Bench>(2);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;
 // ---- Measurement ----
 {Loop l;const auto r=measure(b,l);if(!r.ok||r.samples!=gear||std::abs(r.ms-1000.0*gear/fs)>1e-9||r.confidence<4.f)return fail(__LINE__);
  testLogLine("hardware insert: measured "+String(r.samples)+" smp ("+String(r.ms,3)+" ms), confidence "+String(r.confidence,1)+", return "+String(r.returnLevelDb,1)+" dB");}
 {Loop l;l.noise=.02f;const auto r=measure(b,l);if(!r.ok||r.samples!=gear)return fail(__LINE__);}                // -40 dBFS-ish noise on the return
 {Loop l;l.connected=false;const auto r=measure(b,l);if(r.ok||!r.error.contains("No return signal"))return fail(__LINE__);}
 // ---- Refusals: LIVE, ports that carry something else, return that feeds the mix ----
 {const int was=e.broadcastPair.load();e.broadcastPair=1;e.enabled=true;b.run(1);if(!e.startInsertMeasurement(send,ret).contains("Set the Broadcast Master to No output"))return fail(__LINE__);e.enabled=false;   // refused while the Broadcast Master is on a physical output (on air)
  if(e.startInsertMeasurement(2,ret).isEmpty())return fail(__LINE__);           // outputs 3/4 = Broadcast Master
  e.broadcastPair=was;}
 if(e.startInsertMeasurement(send,0).isEmpty())return fail(__LINE__);           // input 1 feeds channel 1
 if(e.startInsertMeasurement(send+1,ret).isEmpty())return fail(__LINE__);       // not a pair start
 // ---- Hardware insert on the Drums bus, compensated like a plug-in: ch1 (Drums) and ch2 (Instruments) arrive together ----
 e.ch[1].bus=1;
 if(e.addExternalInsert(e.channelCount(),0,send,ret,gear).isNotEmpty())return fail(__LINE__);
 if(e.addExternalInsert(e.channelCount()+1,0,send,ret,gear).isEmpty())return fail(__LINE__);   // ports already used
 if(e.setOutputPair(2,send/2)||e.setControlRoomPair(cr::speakerA,send/2)||e.setBusDirect(2,send,false).isEmpty())return fail(__LINE__);   // conflicts refused
 if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;
 Loop l;auto at=[&](int input){runLoop(b,l,24);b.impulseInput=input;b.impulseAt=impulseAt;float best=0;int pos=-1;for(int k=0;k<24;++k){runLoop(b,l,1);for(int i=0;i<block;++i){const float v=std::abs(b.out.getSample(0,i));if(v>best){best=v;pos=k*block+i;}}}return best>1e-3f?pos:-1;};
 const int h0=at(0),h1=at(1);if(h0!=impulseAt+gear||h1!=h0)return fail(__LINE__);
 auto* hw=e.externalInsertAt(e.channelCount(),0);if(!hw||!hw->sending.load())return fail(__LINE__);
 // ---- LIVE off: nothing is sent to the gear; the path stays aligned (latency-preserving pass-through) ----
 e.enabled=false;runLoop(b,l,2);bool silent=true;for(int i=0;i<block;++i)silent&=b.out.getSample(send,i)==0.f&&b.out.getSample(send+1,i)==0.f;if(!silent)return fail(__LINE__);
 // ---- Gear disconnected while LIVE: the return is silent, the report says the insert path carries nothing unusual ----
 e.enabled=true;l.connected=false;if(at(1)!=impulseAt+gear)return fail(__LINE__);
 // ---- Project identifier and restored-insert safety ----
 {int s=0,r=0,lat=0;if(!hwinsert::ExternalInsert::parse(hwinsert::ExternalInsert::identifier(send,ret,gear),s,r,lat)||s!=send||r!=ret||lat!=gear)return fail(__LINE__);
  if(hwinsert::ExternalInsert::parse("hwinsert:1:2:99999",s,r,lat)||hwinsert::ExternalInsert::parse("vst:1:2:3",s,r,lat))return fail(__LINE__);
  hwinsert::DeviceIo io;hwinsert::ExternalInsert restored(io,send,ret,gear);if(restored.portsConfirmed.load())return fail(__LINE__);}
 e.enabled=false;
 {auto* x=const_cast<hwinsert::ExternalInsert*>(hw);x->portsConfirmed=false;if(!contains(e.latencyReport().notes,"confirm its ports"))return fail(__LINE__);
  if(e.confirmExternalInsert(e.channelCount(),0).isNotEmpty()||!x->portsConfirmed.load())return fail(__LINE__);}
 return true;
}

inline bool testBroadcastAvSync(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace pdctest;
 auto bench=std::make_unique<Bench>(1);if(!bench->ready)return fail(__LINE__);Engine& e=bench->e;Bench& b=*bench;broadcastOn(e,0);
 e.deviceInputLatency=64;e.deviceOutputLatency=96;   // as the driver would report them
 if(!e.setBroadcastAvSync(true,100))return fail(__LINE__);
 e.enabled=true;const int arrive=arrival(b,0,2,40);
 const auto lat=e.broadcastLatency();const int video=4800,expected=video-(64+96+lat.processing());
 if(e.broadcastAvAppliedSamples.load()!=expected||e.broadcastAvResidualSamples.load()!=0)return fail(__LINE__);
 if(arrive!=impulseAt+lat.processing()+expected)return fail(__LINE__);                       // sample-exact
 {const auto r=e.broadcastLatencyReport();if(!r.avAuto||r.residual!=0||r.avDelay!=expected||r.video!=video)return fail(__LINE__);
  testLogLine("a/v sync: video "+String(r.ms(video),2)+" ms, audio path "+String(r.ms(64+96+r.processing),3)+" ms, A/V delay "+String(r.avDelay)+" smp, residual "+String(r.residual)+" smp");}
 // Refused while LIVE; a change of the video path while LIVE is held (no gap on air) until the operator re-syncs.
 if(e.setBroadcastAvSync(true,120))return fail(__LINE__);
 e.broadcastVideoDelayMs=120;b.run(4);
 if(e.broadcastAvAppliedSamples.load()!=expected||!e.broadcastLatencyReport().avHeld||!contains(e.broadcastLatencyReport().notes,"held while the Broadcast output is on air"))return fail(__LINE__);
 e.requestAvResync();b.run(2);if(e.broadcastAvAppliedSamples.load()!=expected+960||e.broadcastAvResidualSamples.load()!=0)return fail(__LINE__);
 // Video path shorter than the audio path: no negative delay; the report asks for video delay.
 e.enabled=false;if(!e.setBroadcastAvSync(true,1))return fail(__LINE__);e.enabled=true;b.run(4);
 if(e.broadcastAvAppliedSamples.load()!=0||e.broadcastAvResidualSamples.load()<=0||!contains(e.broadcastLatencyReport().notes,"later than the video"))return fail(__LINE__);
 // Manual mode keeps the operator's A/V delay exactly as before.
 e.enabled=false;if(!e.setBroadcastAvSync(false,0)||!e.setBroadcastDelayMs(40))return fail(__LINE__);e.enabled=true;b.run(4);
 if(e.broadcastAvAppliedSamples.load()!=1920||e.broadcastLatency().avDelay!=1920)return fail(__LINE__);
 return true;
}
}
