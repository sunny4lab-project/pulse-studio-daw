#pragma once
// Phase 4 advanced routing regression tests (docs/ROUTING.md). Each group runs the real Engine callback on a virtual
// 8-in / 16-out driver (DeviceChannelTests.h) with synthetic signals and synthetic plug-ins. Engines are heap-allocated
// (the Windows main-thread stack is 1 MB).
//  testRoutingGraph        - bus graph order, cycle breaking, alignment planner, signal-graph cycles, snapshot codec
//  testBusRouting          - bus-to-bus subgroups, bus-to-output (direct outs, stereo and mono), arming, conflicts,
//                            independent mono / stereo channel routing, activity indicators, warnings, signal flow
//  testRoutingSends        - pre / post-fader AUX and FX sends
//  testRoutingSidechain    - compressor key input, sidechain plug-in layouts and key delivery
//  testRoutingLatency      - plug-in delay compensation through a bus chain, latency report
//  testRoutingFeedback     - loop prevention: bus loops, loopback inputs, AUX and Control Room paths, audio-thread guard
//  testRoutingIsolation    - Main routing changes never alter Broadcast or Control Room outputs; edits refused while
//                            LIVE, recording or locked; nothing arms or goes LIVE by itself
//  testRoutingPresets      - store / recall / refusal / collisions; project save and load (RoutingProject.h)
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "AdvancedRouting.h"
#include "RoutingProject.h"
#include "DeviceChannelTests.h"

namespace pulse {
namespace routetest {
constexpr int block=256,ins=8,outs=16;constexpr double fs=48000.0,pi=3.14159265358979323846;
// Plain synthetic effect base (stereo, no editor, no state).
class TestEffect : public juce::AudioPluginInstance {
public:
 using juce::AudioPluginInstance::AudioPluginInstance;
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 double getTailLengthSeconds()const override{return 0;}
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool hasEditor()const override{return false;}
 juce::AudioProcessorEditor* createEditor()override{return nullptr;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock&)override{}
 void setStateInformation(const void*,int)override{}
};
// Reports and applies a fixed latency (pure delay).
class DelayEffect final : public TestEffect {
 int delay;std::array<std::vector<float>,2> ring;int cursor=0;
public:
 explicit DelayEffect(int samples):TestEffect(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),delay(samples){setLatencySamples(samples);for(auto& r:ring)r.assign((size_t)samples+1,0.f);}
 const juce::String getName()const override{return "Test delay";}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{const int size=(int)ring[0].size();
  for(int i=0;i<b.getNumSamples();++i){const int read=(cursor+size-delay)%size;for(int c=0;c<2;++c){const float x=b.getSample(c,i);b.setSample(c,i,ring[(size_t)c][(size_t)read]);ring[(size_t)c][(size_t)cursor]=x;}cursor=(cursor+1)%size;}}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Routing Test";d.fileOrIdentifier="pulse-test-delay";d.uniqueId=81;d.numInputChannels=2;d.numOutputChannels=2;}
};
// Sidechain effect: replaces the main signal with its key (so the test can see exactly what key arrived).
// monoKeyOnly: accepts only a mono key bus. The key bus is off by default, like most hosts expect.
class KeyedEffect final : public TestEffect {
 bool monoOnly;
public:
 int keyedBlocks=0;
 explicit KeyedEffect(bool monoKeyOnly=false):TestEffect(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo()).withInput("Sidechain",juce::AudioChannelSet::stereo(),false)),monoOnly(monoKeyOnly){}
 const juce::String getName()const override{return "Test keyed";}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{
  if(l.getMainInputChannelSet()!=juce::AudioChannelSet::stereo()||l.getMainOutputChannelSet()!=juce::AudioChannelSet::stereo())return false;
  if(l.inputBuses.size()<2)return true;const auto key=l.getChannelSet(true,1);
  return key.isDisabled()||key==juce::AudioChannelSet::mono()||(!monoOnly&&key==juce::AudioChannelSet::stereo());}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{
  const int keyChannels=getBusCount(true)>1?getChannelCountOfBus(true,1):0;if(keyChannels==0)return;++keyedBlocks;
  if(b.getNumChannels()<2+keyChannels)return;
  for(int c=0;c<2;++c)b.copyFrom(c,0,b,2+std::min(c,keyChannels-1),0,b.getNumSamples());}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Routing Test";d.fileOrIdentifier="pulse-test-keyed";d.uniqueId=82;d.numInputChannels=2;d.numOutputChannels=2;}
};
// One engine on the virtual "Driver A" (inputs 1-8, outputs 1-16), driven block by block from the test.
struct Bench {
 devtest::Rig rig;Engine& e;juce::AudioBuffer<float> in{ins,block},out{outs,block};std::vector<const float*> ip;std::vector<float*> op;
 std::array<float,ins> amp{};std::array<double,ins> freq{};double phase=0;int impulseInput=-1,impulseAt=-1;bool ready=false;
 explicit Bench(int channels=4):e(*rig.e){
  std::vector<int> sources;for(int c=0;c<channels;++c)sources.push_back(c);
  if(!e.addChannels(sources))return;
  for(auto& c:e.ch){c.gain=1.f;c.mute=false;c.bus=0;}
  if(rig.open(devtest::sharedType,"Driver A","Driver A",{0,1,2,3,4,5,6,7},{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}).isNotEmpty())return;
  e.master=1.f;for(int k=0;k<ins;++k){freq[(size_t)k]=110.0*(k+1);}
  for(int k=0;k<ins;++k)ip.push_back(in.getReadPointer(k));for(int k=0;k<outs;++k)op.push_back(out.getWritePointer(k));
  ready=e.devices.getCurrentAudioDevice()&&e.pluginBuffer.getNumSamples()>=block;}
 void run(int blocks=1){juce::AudioIODeviceCallbackContext ctx{};
  for(int b=0;b<blocks;++b){in.clear();
   for(int k=0;k<ins;++k)if(amp[(size_t)k]>0.f)for(int i=0;i<block;++i)in.setSample(k,i,amp[(size_t)k]*(float)std::sin(2*pi*freq[(size_t)k]*(phase+i)/fs));
   if(impulseInput>=0&&impulseAt>=0&&impulseAt<block){in.setSample(impulseInput,impulseAt,.5f);impulseInput=-1;}
   phase+=block;out.clear();e.audioDeviceIOCallbackWithContext(ip.data(),ins,op.data(),outs,block,ctx);}}
 // Computed by hand: AudioBuffer::getMagnitude reports 0 after clear() when the callback wrote through raw pointers.
 float peak(int o)const{float p=0.f;for(int i=0;i<block;++i)p=std::max(p,std::abs(out.getSample(o,i)));return p;}
 bool silent(int o)const{for(int i=0;i<block;++i)if(out.getSample(o,i)!=0.f)return false;return true;}
};
inline bool same(const juce::AudioBuffer<float>& a,const juce::AudioBuffer<float>& b,int channel){for(int i=0;i<a.getNumSamples();++i)if(a.getSample(channel,i)!=b.getSample(channel,i))return false;return true;}
inline bool near(float a,float b,float tolerance){return std::abs(a-b)<=tolerance;}
inline bool contains(const juce::StringArray& list,const juce::String& text){for(auto& s:list)if(s.contains(text))return true;return false;}
}

inline bool testRoutingGraph(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routing;
 // Order: sources first; cycles detected; breakCycles sends looped buses to Main and keeps the rest.
 {std::array<int,4> t{{1,2,toMain,toNone}},o{};if(!busOrder(t,o))return fail(__LINE__);
  std::array<int,4> pos{};for(int k=0;k<4;++k)pos[(size_t)o[(size_t)k]]=k;if(!(pos[0]<pos[1]&&pos[1]<pos[2]))return fail(__LINE__);
  if(!wouldCycle(t,2,0)||wouldCycle(t,3,0)||!wouldCycle(t,1,1))return fail(__LINE__);
  std::array<int,4> loop{{1,2,0,toMain}};if(busOrder(loop,o)||breakCycles(loop)!=1||!busOrder(loop,o))return fail(__LINE__);
  if(loop[3]!=toMain)return fail(__LINE__);int toMainCount=0;for(int x:loop)toMainCount+=x==toMain;if(toMainCount!=2)return fail(__LINE__);
  std::array<int,4> bad{{7,-5,2,2}};if(breakCycles(bad)<2||!busOrder(bad,o))return fail(__LINE__);}
 // Alignment planner: channel latencies 0/30 on bus 0, bus 0 (20) feeds bus 1, bus 1 (10) feeds Main, Arrangement on bus 1 at 5.
 {std::array<int,3> t{{1,toMain,toMain}},o{};busOrder(t,o);
  std::array<int,3> chMax{{30,0,0}},lat{{20,10,0}};std::array<bool,3> used{{true,false,false}};
  auto p=planBusAlignment(t,o,chMax,used,lat,0b010u,5,8192);
  if(!p.valid||p.arrival[0]!=30||p.arrival[1]!=50||p.total!=60||p.busDelay[0]!=0||p.busDelay[1]!=0||p.arrangementDelay[1]!=45)return fail(__LINE__);
  std::array<bool,3> used2{{true,false,true}};std::array<int,3> chMax2{{30,0,100}};auto q=planBusAlignment(t,o,chMax2,used2,lat,0u,0,8192);   // bus 2 direct to Main is the longest path
  if(!q.valid||q.total!=100||q.busDelay[1]!=40||q.busDelay[2]!=0)return fail(__LINE__);
  std::array<int,3> none{{toNone,toMain,toMain}};busOrder(none,o);auto r=planBusAlignment(none,o,chMax,used,lat,0u,0,8192);if(!r.valid||r.total!=0||r.busDelay[0]!=0)return fail(__LINE__);
  auto over=planBusAlignment(t,o,chMax,used,lat,0u,0,40);if(over.valid)return fail(__LINE__);}
 // Signal graph cycle and paths.
 {SignalGraph g;g.link({Node::input,0},{Node::channel,0});g.link({Node::channel,0},{Node::bus,0});g.link({Node::bus,0},{Node::main,0});g.link({Node::main,0},{Node::output,0});
  if(!g.cycle().empty()||g.paths({Node::input,0}).size()!=1)return fail(__LINE__);
  g.link({Node::output,0},{Node::input,0});if(g.cycle().size()<5)return fail(__LINE__);}
 // Snapshot codec: round trip, strict rejection.
 {Snapshot s;s.channels.push_back({0,1,2,-2,-1,9,4});s.channels.push_back({-1,-1,0,3,4,8,-1});s.buses[1].output=2;s.buses[2].output=toNone;s.buses[2].directFirst=8;s.buses[2].directMono=true;s.buses[3].fxPre=true;s.buses[3].auxPre[1]=true;s.masterPair=0;s.auxPair={{1,2,-1,-1,-1,-1,-1,-1}};s.copyPair={{5,-1,-1,-1,-1,-1,-1,-1}};
  const auto text=encode(s,3,2);Snapshot d;if(!decode(text,3,2,4096,d)||!(d==s))return fail(__LINE__);
  for(const std::string& bad:std::vector<std::string>{std::string("v2")+text.substr(2),text.substr(0,text.size()-1)+"x",std::string("v1|0|"),std::string("v1|0,1,2,3,-1,-1|;;;;;;;;;|")})if(decode(bad,3,2,4096,d))return fail(__LINE__);
  Snapshot loop=s;loop.buses[2].output=1;if(decode(encode(loop,3,2),3,2,4096,d))return fail(__LINE__);
  Snapshot empty;if(!decode(encode(empty,3,2),3,2,4096,d)||!d.channels.empty())return fail(__LINE__);}
 return true;
}

inline bool testBusRouting(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 // ---- Bus-to-bus: Drums > Instruments > Main is bit-identical to Drums > Main at unity, and follows the parent fader. ----
 {auto t=std::make_unique<Bench>(1),u=std::make_unique<Bench>(1);if(!t->ready||!u->ready)return fail(__LINE__);
  if(u->e.setBusOutput(0,1).isNotEmpty()||u->e.busOutput[0].load()!=1)return fail(__LINE__);
  for(auto* b:{t.get(),u.get()}){b->amp[0]=.2f;b->e.enabled=true;}
  for(int k=0;k<20;++k){t->run();u->run();if(!same(t->out,u->out,0)||!same(t->out,u->out,1))return fail(__LINE__);}
  if(u->e.busPeak[1].load()<=0.f||t->e.busPeak[1].load()!=0.f)return fail(__LINE__);
  u->e.busGain[1]=.5f;t->run();u->run();if(!near(u->peak(0),.5f*t->peak(0),1e-4f))return fail(__LINE__);
  u->e.busMute[1]=true;u->run();if(!u->silent(0))return fail(__LINE__);u->e.busMute[1]=false;u->e.busGain[1]=1.f;
  // Solo of the child keeps its parent audible; solo of an unrelated bus silences both.
  u->e.busSolo[0]=true;u->run();if(u->peak(0)<=0.f)return fail(__LINE__);u->e.busSolo[0]=false;u->e.busSolo[5]=true;u->run();if(!u->silent(0))return fail(__LINE__);u->e.busSolo[5]=false;
  // Bus to nowhere: Main is silent from it.
  u->e.enabled=false;if(u->e.setBusOutput(1,routing::toNone).isNotEmpty())return fail(__LINE__);u->e.enabled=true;u->run(2);if(!u->silent(0))return fail(__LINE__);
  if(!contains(u->e.routingWarnings(),"has no output"))return fail(__LINE__);}
 // ---- Bus-to-output: direct outs, stereo and mono, arming, conflicts. ----
 {auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
  e.ch[1].bus=1;b->amp[0]=.2f;b->amp[1]=.3f;
  if(e.setBusDirect(0,8,false).isNotEmpty())return fail(__LINE__);                 // outputs 9/10
  if(e.setBusDirect(1,8,true).isEmpty()||e.setBusDirect(1,9,true).isEmpty())return fail(__LINE__);   // taken by bus 0
  if(e.setBusDirect(1,2,true).isEmpty())return fail(__LINE__);                      // AUX 1 pair (outputs 3/4)
  if(e.setBusDirect(1,0,true).isEmpty())return fail(__LINE__);                      // Main pair
  if(e.setBusDirect(1,16,true).isEmpty()||e.setBusDirect(1,15,false).isEmpty())return fail(__LINE__);   // not on the device
  if(e.setBusDirect(1,10,true).isNotEmpty())return fail(__LINE__);                  // mono, output 11
  if(e.setOutputPair(2,4)||e.setBroadcastCopyPair(0,4)||e.setControlRoomPair(cr::speakerA,5)||e.setControlRoomPair(cr::headphones,4))return fail(__LINE__);
  if(!e.transmittedUses(4)||!e.transmittedUses(5)||e.transmittedUses(6))return fail(__LINE__);
  // Never active until armed; arming refused while LIVE; LIVE + armed carries the bus.
  e.enabled=true;b->run(20);if(!b->silent(8)||!b->silent(9)||!b->silent(10)||e.busDirect[0].active.load())return fail(__LINE__);
  if(e.armBusDirect(0,true)||e.busDirect[0].armed.load())return fail(__LINE__);
  e.enabled=false;if(!e.armBusDirect(0,true)||!e.armBusDirect(1,true)||e.enabled.load())return fail(__LINE__);
  e.enabled=true;b->run(3);
  // Stereo direct = bus 0 post-fader (channel 1, panned centre); mono direct = (L+R)/2 of bus 1.
  if(b->peak(8)<=0.f||!near(b->peak(8),b->peak(9),1e-4f)||!e.busDirect[0].active.load()||e.busDirect[0].peakL.load()<=0.f)return fail(__LINE__);
  {float maxDiff=0.f;
   e.ch[0].mute=true;b->run(30);for(int i=0;i<block;++i)maxDiff=std::max(maxDiff,std::abs(b->out.getSample(0,i)-b->out.getSample(10,i)));
   if(maxDiff>1e-5f||b->peak(10)<=0.f||!b->silent(8))return fail(__LINE__);   // only bus 1 (channel 2) left: Main L/R and the mono direct carry the same mono signal
   e.ch[0].mute=false;b->run(30);}
  e.busGain[0]=.5f;b->run(2);const float half=b->peak(8);e.busGain[0]=1.f;b->run(2);if(!near(half,.5f*b->peak(8),1e-4f))return fail(__LINE__);
  // Disarm with the auxiliaries; a device reopen disarms too.
  e.disarmAux();if(e.busDirect[0].armed.load()||e.busDirect[1].armed.load())return fail(__LINE__);b->run();if(!b->silent(8)||!b->silent(10))return fail(__LINE__);
  // A conflicting assignment loaded from elsewhere yields to Main and is reported.
  e.enabled=false;e.armBusDirect(0,true);e.enabled=true;e.masterPair=4;b->run(2);if(e.busDirect[0].active.load()||e.busDirect[0].available.load())return fail(__LINE__);
  if(!contains(e.routingWarnings(),"conflicts with another destination"))return fail(__LINE__);e.masterPair=0;e.enabled=false;e.disarmAux();
  // Activity indicators: input 1 and 2 active, input 8 silent.
  b->run();if(e.inputActivity[0].load()<=0.f||e.inputActivity[1].load()<=0.f||e.inputActivity[7].load()!=0.f)return fail(__LINE__);
  // Signal flow: input to final output.
  // Signal flow shows what carries signal now (AUX 2 send up, AUX 3 send at zero); feedback checks also count the AUX 3 path.
  e.auxSend[0*auxMixCount+1]=.5f;
  {const auto p=e.signalPaths(0);if(!contains(p,"Input 1 > Channel 1 > Drums > Main mix > Output 1")||!contains(p,"Drums > Output 9")||!contains(p,"Drums > AUX 2 > Output 5")||contains(p,"AUX 3"))return fail(__LINE__);
   juce::StringArray names{"Kick"};if(!contains(e.signalPaths(0,nullptr,&names),"Input 1 > Kick > Drums"))return fail(__LINE__);
   auto reachesAux3=[&](const routing::SignalGraph& g){for(auto& path:g.paths({routing::Node::bus,0}))for(int i:path)if(g.nodes[(size_t)i]==routing::NodeId{routing::Node::aux,2})return true;return false;};
   if(!reachesAux3(e.signalGraph(true))||reachesAux3(e.signalGraph(false)))return fail(__LINE__);}
  // Unavailable devices and routes.
  e.ch[1].source=12;if(!contains(e.routingWarnings(),"Channel 2: input 13 is unavailable"))return fail(__LINE__);e.ch[1].source=1;
  e.ch[0].keySource=30;if(!contains(e.routingWarnings(),"sidechain key input 31 is unavailable"))return fail(__LINE__);e.ch[0].keySource=-1;
  b->rig.e->devices.closeAudioDevice();if(!contains(e.routingWarnings(),"No running audio device")||!contains(e.routingWarnings(),"direct out: output 9 is unavailable"))return fail(__LINE__);}
 // ---- Independent mono and stereo channel routing ----
 {auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
  if(e.patchChannel(0,0,-1).isNotEmpty()||e.patchChannel(1,1,2).isNotEmpty()||e.setChannelBus(1,1).isNotEmpty())return fail(__LINE__);
  if(e.setBusDirect(0,10,true).isNotEmpty()||e.setBusDirect(1,8,false).isNotEmpty()||e.setBusOutput(0,routing::toNone).isNotEmpty()||e.setBusOutput(1,routing::toNone).isNotEmpty())return fail(__LINE__);
  e.armBusDirect(0,true);e.armBusDirect(1,true);b->amp[0]=.1f;b->amp[1]=.2f;b->amp[2]=.4f;e.enabled=true;b->run(40);
  if(!b->silent(0)||!b->silent(1))return fail(__LINE__);                                    // neither bus reaches Main
  if(!near(b->peak(8),.2f,.02f)||!near(b->peak(9),.4f,.04f))return fail(__LINE__);         // stereo: left input on L, right input on R
  if(!near(b->peak(10),.1f*std::sqrt(.5f),.01f))return fail(__LINE__);                      // mono channel, equal-power centre, mono fold
  // Independence: silencing input 3 silences only output 10; silencing input 2 only output 9.
  b->amp[2]=0.f;b->run(3);if(!b->silent(9)||b->peak(8)<=0.f||b->peak(10)<=0.f)return fail(__LINE__);
  b->amp[2]=.4f;b->amp[1]=0.f;b->run(3);if(!b->silent(8)||b->peak(9)<=0.f)return fail(__LINE__);}
 return true;
}

inline bool testRoutingSends(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 auto b=std::make_unique<Bench>(1);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
 // AUX 2 on outputs 5/6, armed; Drums sends at unity.
 e.auxArmed[1]=true;e.auxGain[1]=1.f;e.auxSend[0*auxMixCount+1]=1.f;b->amp[0]=.2f;e.enabled=true;b->run(30);
 const float unity=b->peak(4);if(unity<=0.f)return fail(__LINE__);
 e.busGain[0]=.5f;b->run(2);if(!near(b->peak(4),.5f*unity,1e-4f))return fail(__LINE__);         // post-fader follows the fader
 if(e.setAuxSendPre(0,1,true))return fail(__LINE__);                                             // refused while LIVE
 e.enabled=false;if(!e.setAuxSendPre(0,1,true))return fail(__LINE__);e.auxArmed[1]=true;e.enabled=true;b->run(2);
 if(!near(b->peak(4),unity,1e-4f))return fail(__LINE__);                                         // pre-fader ignores the fader
 e.busGain[0]=0.f;b->run(2);if(!near(b->peak(4),unity,1e-4f)||!b->silent(0))return fail(__LINE__);   // fader down: Main silent, monitor mix intact
 e.busMute[0]=true;b->run();if(!b->silent(4))return fail(__LINE__);e.busMute[0]=false;            // pre-fader follows the mute
 // FX sends: reverb return in Main with the bus fader closed only when pre-fader.
 e.enabled=false;e.sends.enabled=true;e.sends.prepare(fs,block);e.sends.reverbSend[0]=1.f;e.sends.reverbReturn=1.f;e.enabled=true;
 b->run(10);if(!b->silent(0))return fail(__LINE__);
 e.enabled=false;if(!e.setFxSendPre(0,true))return fail(__LINE__);e.enabled=true;b->run(10);if(b->peak(0)<=1e-4f)return fail(__LINE__);
 e.enabled=false;e.setFxSendPre(0,false);e.setAuxSendPre(0,1,false);
 if(e.fxSendPre[0].load()||e.auxSendPre[1].load())return fail(__LINE__);
 return true;
}

inline bool testRoutingSidechain(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 // ---- Compressor key ----
 auto levelWith=[&](int key,float keyAmp,float& out)->bool{auto b=std::make_unique<Bench>(1);if(!b->ready)return false;Engine& e=b->e;
  e.ch[0].threshold=-30.f;e.ch[0].ratio=10.f;if(!e.setChannelKey(0,key))return false;b->amp[0]=.1f;b->amp[1]=keyAmp;e.enabled=true;b->run(60);out=b->peak(0);return true;};
 float internal=0,silentKey=0,loudKey=0,quietKey=0;
 if(!levelWith(-1,0.f,internal)||!levelWith(1,0.f,silentKey)||!levelWith(1,.9f,loudKey)||!levelWith(1,.005f,quietKey))return fail(__LINE__);
 {auto b=std::make_unique<Bench>(1);if(!b->ready)return fail(__LINE__);b->amp[0]=.1f;b->e.enabled=true;b->run(60);const float dry=b->peak(0);
  if(!(internal<dry*.6f))return fail(__LINE__);                        // -20 dBFS over a -30 dB threshold compresses on its own signal
  if(!near(silentKey,dry,dry*.02f)||!near(quietKey,dry,dry*.02f))return fail(__LINE__);   // key below threshold: untouched
  if(!(loudKey<internal))return fail(__LINE__);}                      // loud key: deeper reduction than the channel itself causes
 {auto b=std::make_unique<Bench>(1);if(!b->ready)return fail(__LINE__);b->e.enabled=true;if(b->e.setChannelKey(0,1))return fail(__LINE__);b->e.enabled=false;   // refused while LIVE
  if(b->e.setChannelKey(0,-2)||b->e.setChannelKey(5,1))return fail(__LINE__);}
 // ---- Sidechain plug-in layouts ----
 {KeyedEffect plain;if(configureInsertLayout(plain,false)!=0||plain.getTotalNumInputChannels()!=2)return fail(__LINE__);
  if(configureInsertLayout(plain,true)!=2||plain.getTotalNumInputChannels()!=4)return fail(__LINE__);
  if(configureInsertLayout(plain,false)!=0||plain.getTotalNumInputChannels()!=2)return fail(__LINE__);
  KeyedEffect mono(true);if(configureInsertLayout(mono,true)!=1||mono.getTotalNumInputChannels()!=3)return fail(__LINE__);
  DelayEffect d(0);if(configureInsertLayout(d,true)!=-1||configureInsertLayout(d,false)!=0||supportsSidechain(d))return fail(__LINE__);}
 // ---- Key delivery on a channel insert (stereo and mono keys), silent when unassigned ----
 for(const bool monoKey:{false,true}){
  auto b=std::make_unique<Bench>(1);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
  auto fx=std::make_unique<KeyedEffect>(monoKey);auto* raw=fx.get();
  {auto& slot=e.channelInserts[0].slots[0];slot.plugin=std::move(fx);e.channelInserts[0].prepare(fs,block);}
  if(e.setInsertKey(0,0,2).isNotEmpty()||e.channelInserts[0].slots[0].keyChannels!=(monoKey?1:2))return fail(__LINE__);
  if(e.setInsertKey(e.rackCount(),0,2).isEmpty()||e.setInsertKey(0,1,2).isEmpty())return fail(__LINE__);   // master rack / empty slot
  b->amp[0]=.2f;b->amp[2]=.3f;b->freq[2]=900.0;e.enabled=true;b->run(40);
  if(raw->keyedBlocks<40)return fail(__LINE__);
  // The effect outputs its key: Main now carries input 3 (equal-power centre), not input 1.
  {double withKey=0,withMain=0;for(int i=0;i<block;++i){withKey+=b->out.getSample(0,i)*b->in.getSample(2,i);withMain+=b->out.getSample(0,i)*b->in.getSample(0,i);}
   if(withKey<=0||std::abs(withMain)>withKey*.1)return fail(__LINE__);}
  e.enabled=false;if(e.setInsertKey(0,0,-1).isNotEmpty())return fail(__LINE__);e.enabled=true;b->run(3);if(!b->silent(0))return fail(__LINE__);   // silent key
  // Reordering keeps the key with its effect.
  e.enabled=false;e.setInsertKey(0,0,2);if(!e.reorderInsert(0,0,3)||e.channelInserts[0].slots[3].keyChannels!=(monoKey?1:2)||e.channelInserts[0].slots[3].keySource.load()!=2||e.channelInserts[0].slots[0].keyChannels!=0)return fail(__LINE__);}
 return true;
}

inline bool testRoutingLatency(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 constexpr int L=64;
 // Channel 1 > Drums [64-sample effect] > Instruments > Main; channel 2 > Instruments > Main.
 auto b=std::make_unique<Bench>(2);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
 e.ch[1].bus=1;if(e.setBusOutput(0,1).isNotEmpty())return fail(__LINE__);
 e.busInserts[0].slots[0].plugin=std::make_unique<DelayEffect>(L);e.busInserts[0].prepare(fs,block);
 auto arrival=[&](int input)->int{b->impulseInput=input;b->impulseAt=40;int found=-1;
  for(int k=0;k<4&&found<0;++k){b->run();float best=0;int at=-1;for(int i=0;i<block;++i)if(std::abs(b->out.getSample(0,i))>best){best=std::abs(b->out.getSample(0,i));at=i;}if(best>1e-3f)found=k*block+at;}
  b->run(4);return found;};
 // Low latency mode: the latency effect is bypassed and reported as such.
 e.enabled=true;b->run(40);
 {const auto r=e.latencyReport();if(r.compensated||r.total!=0||!contains(r.notes,"bypassed in Low latency mode"))return fail(__LINE__);}
 const int a0=arrival(0),a1=arrival(1);if(a0<0||a0!=a1)return fail(__LINE__);
 // Compensated: both paths arrive together, 64 samples later.
 e.enabled=false;if(!e.setCompensated(true))return fail(__LINE__);e.enabled=true;b->run(40);
 const int c0=arrival(0),c1=arrival(1);if(c0<0||c0!=c1||c0!=a0+L)return fail(__LINE__);
 if(e.alignmentSamples.load()!=L||e.alignmentFault.load())return fail(__LINE__);
 {const auto r=e.latencyReport();if(!r.compensated||r.total!=L||r.channels.size()!=2)return fail(__LINE__);
  for(auto& l:r.channels){if(!l.reachesMain||l.total!=L)return fail(__LINE__);if(l.channel==1&&l.compensation!=L)return fail(__LINE__);if(l.channel==0&&(l.compensation!=0||l.buses!=L))return fail(__LINE__);}}
 // Instruments to nowhere: no Main path, nothing to align.
 e.enabled=false;e.setBusOutput(1,routing::toNone);e.enabled=true;b->run(2);if(e.alignmentSamples.load()!=0||!b->silent(0))return fail(__LINE__);
 // Over the 8192-sample limit: LIVE turns off, and the fault is reported.
 e.enabled=false;if(e.setBusOutput(1,2).isNotEmpty())return fail(__LINE__);
 for(int x:{1,2}){e.busInserts[x].slots[0].plugin=std::make_unique<DelayEffect>(4096);e.busInserts[x].prepare(fs,block);}   // 64 + 4096 + 4096 > 8192
 e.enabled=true;b->run();
 if(e.enabled.load()||!e.alignmentFault.load()||!contains(e.routingWarnings(),"Latency compensation exceeded"))return fail(__LINE__);
 return true;
}

inline bool testRoutingFeedback(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 auto b=std::make_unique<Bench>(4);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
 // Bus loops: Drums > Instruments > Vocals > Main; Vocals back to Drums or to itself is refused.
 if(e.setBusOutput(0,1).isNotEmpty()||e.setBusOutput(1,2).isNotEmpty())return fail(__LINE__);
 if(e.setBusOutput(2,0).isEmpty()||e.setBusOutput(2,2).isEmpty()||e.busOutput[2].load()!=routing::toMain)return fail(__LINE__);
 // Loopback input 6 returns output 1 (Main left): a channel on it must not reach Main.
 e.ch[3].source=-1;if(e.declareLoopback(5,0).isNotEmpty())return fail(__LINE__);
 {const auto error=e.patchChannel(3,5,-1);if(!error.contains("Feedback loop")||e.ch[3].source.load()!=-1)return fail(__LINE__);}
 // Feedback prevention stays mandatory with LIVE on and Allow live routing edits on.
 {e.enabled=true;e.allowLiveRoutingEdits=true;const auto error=e.patchChannel(3,5,-1);e.allowLiveRoutingEdits=false;e.enabled=false;
  if(!error.contains("Feedback loop")||e.ch[3].source.load()!=-1)return fail(__LINE__);}
 // On a bus that feeds nothing but monitor mixes it is allowed; closing the path afterwards is refused.
 if(e.setChannelBus(3,3).isNotEmpty()||e.setBusOutput(3,routing::toNone).isNotEmpty()||e.patchChannel(3,5,-1).isNotEmpty())return fail(__LINE__);
 if(e.setBusOutput(3,routing::toMain).isEmpty()||e.setChannelBus(3,0).isEmpty()||e.busOutput[3].load()!=routing::toNone||e.ch[3].bus.load()!=3)return fail(__LINE__);
 // Direct outputs: output 13 returns on input 7; channel 3 on bus 3 (direct to output 13) cannot take input 7.
 if(e.setBusDirect(3,12,true).isNotEmpty()||e.declareLoopback(6,12).isNotEmpty()||e.setChannelBus(2,3).isNotEmpty())return fail(__LINE__);
 if(!e.patchChannel(2,6,-1).contains("Output 13")||e.ch[2].source.load()!=2)return fail(__LINE__);
 // Declaring a loopback that closes an existing path is refused: input 2 feeds Main and (through the AUX sends) AUX 2.
 if(!e.declareLoopback(1,0).contains("Feedback loop")||!e.declareLoopback(1,4).contains("AUX"))return fail(__LINE__);
 // Control Room speakers count too (the monitor source can be switched to Main during the show).
 if(!e.setControlRoomPair(cr::speakerA,7)||!e.declareLoopback(1,14).contains("Feedback loop"))return fail(__LINE__);
 if(e.loopbacks.size()!=2)return fail(__LINE__);
 // Audio-thread guard: a cycle written behind the setters' back is broken to Main for the block.
 e.declareLoopback(5,-1);e.declareLoopback(6,-1);if(!e.loopbacks.empty())return fail(__LINE__);
 e.busOutput[1]=0;b->amp[0]=.2f;e.enabled=true;b->run(20);
 if(e.brokenBusCycles.load()==0||b->peak(0)<=0.f||!std::isfinite(b->peak(0)))return fail(__LINE__);
 if(!contains(e.routingWarnings(),"broke a bus loop")||!contains(e.routingWarnings(),"Feedback loop"))return fail(__LINE__);
 return true;
}

inline bool testRoutingIsolation(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 auto tB=std::make_unique<Bench>(3),uB=std::make_unique<Bench>(3);if(!tB->ready||!uB->ready)return fail(__LINE__);
 // Broadcast on AUX 1 (outputs 3/4) with copies on 11/12 and 13/14; Control Room speakers on 15/16.
 for(auto* b:{tB.get(),uB.get()}){Engine& x=b->e;x.ch[1].bus=1;x.ch[2].bus=2;for(auto& c:x.ch)c.broadcastGain=1.f;x.broadcastDirectEnabled=true;x.auxGain[0]=1.f;x.broadcastLimiter.prepare();
  if(!x.setBroadcastCopyPair(0,5)||!x.setBroadcastCopyPair(1,6)||!x.setControlRoomPair(cr::speakerA,7))return fail(__LINE__);
  x.auxArmed[0]=true;x.broadcastCopyArmed[0]=true;x.broadcastCopyArmed[1]=true;x.enabled=true;b->amp[0]=.2f;b->amp[1]=.15f;b->amp[2]=.1f;}
 Engine& u=uB->e;
 for(int k=0;k<240;++k){
  // Main-side Phase 4 routing exercised every block (written directly: the setters refuse while LIVE).
  const int pattern=k%6;u.busOutput[0]=pattern==1?1:pattern==2?routing::toNone:routing::toMain;u.busOutput[1]=pattern==3?2:routing::toMain;u.busOutput[2]=pattern==4?routing::toNone:routing::toMain;
  u.busDirect[0].first=(k/7)%2?8:-1;u.busDirect[0].mono=(k/11)%2;u.busDirect[0].armed=(k/5)%2;u.busDirect[1].first=(k/13)%2?10:-1;u.busDirect[1].armed=true;
  for(int a=0;a<auxMixCount;++a)u.auxSendPre[(size_t)a]=(k/(3+a))%2;u.fxSendPre[0]=(k/9)%2;
  tB->run();uB->run();
  for(int c:{2,3,10,11,12,13,14,15})if(!same(tB->out,uB->out,c))return fail(__LINE__);}   // Broadcast 1-3 and the Control Room (Program) bit-identical
 if(uB->peak(2)<=0.f||uB->peak(10)<=0.f)return fail(__LINE__);
 // Nothing armed or switched on by the routing; LIVE untouched.
 if(!u.enabled.load()||!u.auxArmed[0].load()||u.auxArmed[1].load()||u.auxArmed[2].load())return fail(__LINE__);
 // Refused during LIVE, recording and while locked; nothing changes.
 {const auto before=u.captureRouting();
  if(u.setBusOutput(3,4).isEmpty()||u.setBusDirect(3,8,false).isEmpty()||u.patchChannel(0,3,-1).isEmpty()||u.setChannelBus(0,5).isEmpty()||u.setInsertKey(0,0,1).isEmpty())return fail(__LINE__);
  if(u.setAuxSendPre(0,0,true)||u.setFxSendPre(0,true)||u.setChannelKey(0,1)||u.declareLoopback(1,1).isEmpty())return fail(__LINE__);
  if(u.allowLiveRoutingEdits.load()||u.stripRouteGuard().isEmpty())return fail(__LINE__);   // strip input/bus refused while LIVE by default
  // Override: channel input and bus may change while LIVE, nothing else does; loops are still refused.
  u.allowLiveRoutingEdits=true;
  if(u.stripRouteGuard().isNotEmpty()||!u.canEditChannelRoutes()||u.setBusOutput(3,4).isEmpty()||u.setBusDirect(3,8,false).isEmpty())return fail(__LINE__);
  if(!u.routingWarnings().joinIntoString("|").contains("Allow live routing edits is ON"))return fail(__LINE__);
  {const int ob=u.ch[0].bus.load();if(u.setChannelBus(0,5).isNotEmpty()||u.ch[0].bus.load()!=5)return fail(__LINE__);u.ch[0].bus=ob;}
  u.routingLock=true;if(u.stripRouteGuard().isEmpty()||u.canEditChannelRoutes()||u.setChannelBus(0,5).isEmpty())return fail(__LINE__);u.routingLock=false;
  u.allowLiveRoutingEdits=false;
  juce::String error;u.storeRoutingPreset(0,"Show");u.recallRoutingPreset(0,error);if(error.isEmpty())return fail(__LINE__);
  u.enabled=false;u.disarmAux();const auto file=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("pulse-routing-rec",".wav");
  if(u.stripRouteGuard().isNotEmpty())return fail(__LINE__);
  if(!u.recordInputs(file))return fail(__LINE__);if(u.setBusOutput(3,4).isEmpty()||u.setBusDirect(3,8,false).isEmpty()||u.stripRouteGuard().isEmpty())return fail(__LINE__);
  u.allowLiveRoutingEdits=true;if(u.stripRouteGuard().isEmpty()||u.canEditChannelRoutes()||u.patchChannel(0,3,-1).isEmpty())return fail(__LINE__);u.allowLiveRoutingEdits=false;u.multitrack.stop();file.deleteFile();   // recording protection is mandatory
  u.routingLock=true;if(u.setBusOutput(3,4).isEmpty()||u.patchChannel(0,3,-1).isEmpty()||u.setAuxSendPre(0,0,true)||u.stripRouteGuard().isEmpty())return fail(__LINE__);u.routingLock=false;
  if(!(u.captureRouting()==before))return fail(__LINE__);
  if(u.setBusOutput(3,4).isNotEmpty())return fail(__LINE__);}   // idle and unlocked: allowed
 return true;
}

inline bool testRoutingPresets(){
 auto fail=[](int line){return testFailure(__FILE__,line);};using namespace routetest;
 auto b=std::make_unique<Bench>(3);if(!b->ready)return fail(__LINE__);Engine& e=b->e;
 // Preset A.
 if(e.setBusOutput(0,1).isNotEmpty()||e.setBusDirect(1,8,false).isNotEmpty()||e.setBusDirect(2,12,true).isNotEmpty()||!e.setAuxSendPre(1,2,true)||!e.setFxSendPre(2,true)||!e.setChannelKey(1,4)||e.patchChannel(2,6,7).isNotEmpty())return fail(__LINE__);
 if(!e.storeRoutingPreset(0,"  Show A  ")||e.routingPresets[0].name!="Show A")return fail(__LINE__);
 const auto a=e.captureRouting();
 // Change everything, store B.
 e.setBusOutput(0,routing::toMain);e.setBusDirect(1,-1,false);e.setBusDirect(2,-1,false);e.setAuxSendPre(1,2,false);e.setFxSendPre(2,false);e.setChannelKey(1,-1);e.patchChannel(2,2,-1);e.setChannelBus(0,4);
 if(!e.setOutputPair(2,4))return fail(__LINE__);e.storeRoutingPreset(1,"");if(e.routingPresets[1].name!="Routing 2")return fail(__LINE__);
 const auto bRoutes=e.captureRouting();if(a==bRoutes)return fail(__LINE__);
 // Recall A: identical routes, everything disarmed, LIVE off.
 e.armBusDirect(1,true);e.auxArmed[1]=true;
 {juce::String error;const auto notes=e.recallRoutingPreset(0,error);if(error.isNotEmpty()||!(e.captureRouting()==a))return fail(__LINE__);
  if(e.enabled.load()||e.auxArmed[1].load())return fail(__LINE__);for(auto& d:e.busDirect)if(d.armed.load())return fail(__LINE__);}
 {juce::String error;e.recallRoutingPreset(1,error);if(error.isNotEmpty()||!(e.captureRouting()==bRoutes))return fail(__LINE__);
  e.recallRoutingPreset(5,error);if(error.isEmpty())return fail(__LINE__);}
 // Refused while LIVE or locked.
 {juce::String error;e.enabled=true;e.recallRoutingPreset(0,error);if(error.isEmpty()||!(e.captureRouting()==bRoutes))return fail(__LINE__);e.enabled=false;
  e.routingLock=true;e.recallRoutingPreset(0,error);if(error.isEmpty())return fail(__LINE__);e.routingLock=false;}
 // A preset whose direct output now collides with the Control Room keeps the rest and reports it; one that would loop is refused.
 {if(!e.setControlRoomPair(cr::headphones,6))return fail(__LINE__);juce::String error;const auto notes=e.recallRoutingPreset(0,error);
  if(error.isNotEmpty()||!contains(notes,"direct out collided")||e.busDirect[2].first.load()!=-1||e.busDirect[1].first.load()!=8||e.busOutput[0].load()!=1)return fail(__LINE__);
  e.setControlRoomPair(cr::headphones,-1);
  if(e.declareLoopback(6,0).isEmpty())return fail(__LINE__);   // input 7 feeds channel 3 > Main in preset A
  e.recallRoutingPreset(1,error);if(e.declareLoopback(6,0).isNotEmpty())return fail(__LINE__);
  const auto beforeRefusal=e.captureRouting();e.recallRoutingPreset(0,error);if(!error.contains("Feedback loop")||!(e.captureRouting()==beforeRefusal))return fail(__LINE__);e.declareLoopback(6,-1);}
 // Channel-count change: the overlap is recalled and the difference reported.
 {pulse::routing::Snapshot small=a;small.channels.resize(1);juce::String error;const auto notes=e.applyRouting(small,error);if(error.isNotEmpty()||!contains(notes,"the first 1 were recalled"))return fail(__LINE__);}
 // ---- Project save and load ----
 {juce::String error;e.recallRoutingPreset(0,error);}
 e.ch[0].keySource=3;e.declareLoopback(7,15);e.routingLock=true;e.armBusDirect(1,true);
 juce::XmlElement root("PulseProject");root.setAttribute("version",16);RoutingProject::save(e,root);
 if(root.getNumChildElements()!=0)return fail(__LINE__);   // attributes only
 auto f=std::make_unique<Bench>(3);if(!f->ready)return fail(__LINE__);Engine& g=f->e;
 const auto notes=RoutingProject::load(g,root);if(!notes.isEmpty())return fail(__LINE__);
 {auto expected=e.captureRouting();auto got=g.captureRouting();for(auto& c:expected.channels){c.source=-99;c.rightSource=-99;c.broadcastSource=-99;c.broadcastRightSource=-99;c.bus=0;c.broadcastBus=0;}
  for(auto& c:got.channels){c.source=-99;c.rightSource=-99;c.broadcastSource=-99;c.broadcastRightSource=-99;c.bus=0;c.broadcastBus=0;}   // channel patches belong to the main project section
  if(!(expected==got))return fail(__LINE__);}
 if(!g.routingLock.load()||g.loopbacks.size()!=1||g.loopbacks[0]!=std::make_pair(7,15)||g.enabled.load())return fail(__LINE__);
 for(auto& d:g.busDirect)if(d.armed.load())return fail(__LINE__);
 for(int i=0;i<2;++i)if(!g.routingPresets[(size_t)i].used||g.routingPresets[(size_t)i].name!=e.routingPresets[(size_t)i].name||!(g.routingPresets[(size_t)i].routes==e.routingPresets[(size_t)i].routes))return fail(__LINE__);
 if(g.routingPresets[2].used)return fail(__LINE__);
 // A project without Phase 4 attributes loads the pre-Phase-4 routing.
 {juce::XmlElement old("PulseProject");old.setAttribute("version",16);RoutingProject::load(g,old);
  for(int x=0;x<B;++x){if(g.busOutput[(size_t)x].load()!=routing::toMain||g.busDirect[(size_t)x].first.load()!=-1||g.fxSendPre[(size_t)x].load())return fail(__LINE__);for(int a2=0;a2<auxMixCount;++a2)if(g.auxSendPre[(size_t)(x*auxMixCount+a2)].load())return fail(__LINE__);}
  for(auto& c:g.ch)if(c.keySource.load()!=-1)return fail(__LINE__);if(!g.loopbacks.empty()||g.routingLock.load())return fail(__LINE__);for(auto& p:g.routingPresets)if(p.used)return fail(__LINE__);}
 // Damaged attributes are repaired, not trusted.
 {juce::XmlElement bad("PulseProject");bad.setAttribute("rtBusOut0",1);bad.setAttribute("rtBusOut1",0);bad.setAttribute("rtBusOut2",44);bad.setAttribute("rtDirect3",0);bad.setAttribute("rtDirect4",10);
  bad.setAttribute("rtKey0",-7);bad.setAttribute("rtPreset0","v1|garbage");bad.setAttribute("rtLoopbacks","2:0,x,9:1");bad.setAttribute("rtAuxPre0",99);
  const auto n2=RoutingProject::load(g,bad);
  std::array<int,B> t=g.busTargets();std::array<int,B> o{};if(!routing::busOrder(t,o)||g.busOutput[2].load()!=routing::toMain)return fail(__LINE__);
  if(g.busDirect[3].first.load()!=-1||g.busDirect[4].first.load()!=10||g.ch[0].keySource.load()!=-1||g.routingPresets[0].used)return fail(__LINE__);
  if(!contains(n2,"loop")||!contains(n2,"collided")||!contains(n2,"preset 1 was invalid")||!contains(n2,"Loopback input 3"))return fail(__LINE__);
  if(g.loopbacks.size()!=1||g.loopbacks[0]!=std::make_pair(9,1))return fail(__LINE__);}
 return true;
}
}
