#pragma once
// Phase 3 Control Room engine checks (extends the 64-setting monitoring isolation check in BroadcastProgramTests.h):
// signal isolation of Main, Broadcast 1-3, programme recording, arming and LIVE over a 384-block sweep of every Control
// Room control; Main pre / post monitoring; speaker A/B/C and headphone routing; Main channel and bus PFL / AFL; Solo
// Clear; PFL of muted / -inf / unrouted channels and muted buses with the mix bit-identical; dim depth; correlation / mono metering; reference level; presets; output conflict protection; unavailable
// routes; device disconnection and restart; project recall with safe startup.
// Engines are heap-allocated (the Windows main-thread stack is 1 MB).
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "BroadcastOutputProject.h"
#include "PerformanceBench.h"

namespace pulse {
// Synthetic stereo insert that counts processed blocks (unity gain, no latency).
class CountingEffect final : public juce::AudioPluginInstance {
public:
 int blocks=0;
 CountingEffect():AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())){}
 const juce::String getName()const override{return "Counting insert";}
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override{++blocks;}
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
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName="Synthetic Control Room Test";d.fileOrIdentifier="pulse-test-counting";d.uniqueId=73;d.numInputChannels=2;d.numOutputChannels=2;}
};
inline bool testControlRoom(){
 auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
 constexpr int samples=256,outs=32,inputs=4;constexpr double fs=48000.0,pi=3.14159265358979323846;
 constexpr int spkA=7,spkB=8,spkC=9,phones=10;
 auto setup=[&](Engine& x){
  if(!x.addChannel())return false;x.playback.setSize(2,samples);for(auto& b:x.buses)b.setSize(2,samples);
  auto& y=x.ch[0];y.source=0;y.rightSource=1;y.gain=1;y.mute=false;y.bus=3;y.broadcastGain=1.f;
  x.enabled=true;x.master=.5f;x.broadcastMasterGain=1.f;x.broadcastLimiter.prepare();
  x.broadcastPair=1;x.broadcastCopyPair[0]=5;x.broadcastCopyPair[1]=6;return true;};   // Broadcast Master on Out 3/4
 // Inputs 1/2: asymmetric programme (100 Hz 0.2 left, 300 Hz 0.1 right). Inputs 3/4: an external return.
 std::vector<std::vector<float>> in((size_t)inputs,std::vector<float>(samples));const float* ins[inputs];for(int k=0;k<inputs;++k)ins[k]=in[(size_t)k].data();
 double phase=0;float returnSign=1.f;
 auto fill=[&]{for(int i=0;i<samples;++i){const double t=(phase+i)/fs;in[0][(size_t)i]=.2f*(float)std::sin(2*pi*100*t);in[1][(size_t)i]=.1f*(float)std::sin(2*pi*300*t);
   const float r=.25f*(float)std::sin(2*pi*500*t);in[2][(size_t)i]=r;in[3][(size_t)i]=returnSign*r;}phase+=samples;};
 juce::AudioIODeviceCallbackContext ctx{};
 auto ptrs=[](juce::AudioBuffer<float>& b,std::vector<float*>& p){p.resize((size_t)b.getNumChannels());for(int k=0;k<b.getNumChannels();++k)p[(size_t)k]=b.getWritePointer(k);};
 auto isControlRoom=[&](int channel){const int p=channel/2;return p==spkA||p==spkB||p==spkC||p==phones;};

 // ---- 1. Isolation: a twin engine in lockstep while every Control Room control is exercised. ----
 {auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine& t=*tHeap;Engine& u=*uHeap;if(!setup(t)||!setup(u))return fail(__LINE__);
  u.monitorPair=spkA;u.extraSpeakerPair[0]=spkB;u.extraSpeakerPair[1]=spkC;u.headphonePair=phones;u.returnLeft=2;u.returnRight=3;
  const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("pulse-control-room","");dir.createDirectory();
  const auto ft=dir.getChildFile("t.wav"),fu=dir.getChildFile("u.wav");
  if(!t.broadcastRecorder.start(ft,fs,2,samples)||!u.broadcastRecorder.start(fu,fs,2,samples))return fail(__LINE__);
  juce::AudioBuffer<float> ot(outs,samples),ou(outs,samples);std::vector<float*> pt,pu;ptrs(ot,pt);ptrs(ou,pu);
  const int cues[]={-1,0,Engine::cueBusBase+9,Engine::cueMainChannelBase,Engine::cueMainBusBase+3};
  for(int k=0;k<384;++k){
   u.monitorSource=k%Engine::monitorSourceCount;u.selectSpeaker(k%4==3?-1:k%4);u.cueTarget=cues[(k/2)%5];u.cueAfl=(k/3)%2;u.cueToSpeakers=(k/5)%2;
   u.monitorDim=(k/7)%2;u.monitorDimDb=-(float)(6+(k%35));u.monitorMono=(k/11)%2;u.monitorMute=(k/13)%2==1&&k%3==0;u.monitorLevel=(k%5)/4.f;
   u.headphoneLevel=((k+2)%5)/4.f;u.headphoneMute=(k/17)%2==1&&k%2==0;u.monitorDestinationIndex=k%3;
   if(k%29==0)u.storeMonitorPreset((k/29)%pulse::cr::presetCount,"p");if(k%31==0)u.recallMonitorPreset((k/31)%pulse::cr::presetCount);
   if(k%37==0)u.recallReference();if(k%41==0)u.setReferenceFromCurrent();if(k%19==0)u.clearCue();
   fill();ot.clear();ou.clear();t.audioDeviceIOCallbackWithContext(ins,inputs,pt.data(),outs,samples,ctx);u.audioDeviceIOCallbackWithContext(ins,inputs,pu.data(),outs,samples,ctx);
   for(int c=0;c<outs;++c){if(isControlRoom(c))continue;for(int i=0;i<samples;++i)if(ot.getSample(c,i)!=ou.getSample(c,i))return fail(__LINE__);}}
  t.stopBroadcastRecording();u.stopBroadcastRecording();
  // Recorded programme: bit-identical files.
  {juce::WavAudioFormat wav;std::unique_ptr<juce::AudioFormatReader> rt(wav.createReaderFor(ft.createInputStream().release(),true)),ru(wav.createReaderFor(fu.createInputStream().release(),true));
   if(!rt||!ru||rt->lengthInSamples!=ru->lengthInSamples||rt->lengthInSamples<samples*300)return fail(__LINE__);
   const int len=(int)rt->lengthInSamples;juce::AudioBuffer<float> a(2,len),b(2,len);rt->read(&a,0,len,0,true,true);ru->read(&b,0,len,0,true,true);
   for(int c=0;c<2;++c)for(int i=0;i<len;++i)if(a.getSample(c,i)!=b.getSample(c,i))return fail(__LINE__);}
  dir.deleteRecursively();
  // Output assignments, the engine state, transmitted levels and mix state are untouched by the sweep.
  if(!u.enabled.load()||u.broadcastPair.load()!=1||u.broadcastCopyPair[0].load()!=5||u.broadcastCopyPair[1].load()!=6||u.broadcastMasterMute.load())return fail(__LINE__);
  if(u.broadcastMasterGain.load()!=t.broadcastMasterGain.load()||u.master.load()!=t.master.load()||u.ch[0].gain.load()!=t.ch[0].gain.load()||u.ch[0].broadcastGain.load()!=t.ch[0].broadcastGain.load()||u.ch[0].solo.load()||u.ch[0].broadcastSolo.load())return fail(__LINE__);
  for(int d=0;d<Engine::destinationCount;++d)if(u.destinations[(size_t)d].trim.load()!=1.f||u.destinations[(size_t)d].mute.load())return fail(__LINE__);
  if(u.broadcastAutomation.size()!=t.broadcastAutomation.size()||u.broadcastAutomation.pointCount()!=t.broadcastAutomation.pointCount()||u.broadcastMixAutomation.size()!=t.broadcastMixAutomation.size()||u.broadcastMixAutomation.pointCount()!=t.broadcastMixAutomation.pointCount())return fail(__LINE__);
  pulse::testLogLine("control room: 384 settings (6 sources, speakers A/B/C/off, headphones, 5 cue targets PFL/AFL, dim depth, mono, mute, presets, reference, solo clear): Main, Broadcast 1-3 and the recorded programme bit-identical; arming and LIVE unchanged");}

 // ---- 1b. PFL independent of mute, fader, bus assignment and Main / Broadcast routing (twin engine, bit-identical). ----
 {auto tHeap=std::make_unique<Engine>(),uHeap=std::make_unique<Engine>();Engine& t=*tHeap;Engine& u=*uHeap;if(!setup(t)||!setup(u))return fail(__LINE__);
  auto both=[&](auto&& f){f(t);f(u);};
  // Channel EQ (+9 dB at 300 Hz), trim +3 dB, compressor -30 dB 4:1, and a counting insert on both engines.
  both([&](Engine& x){auto& y=x.ch[0];y.eqFreq[1]=300.f;y.eqGain[1]=9.f;y.trimDb=3.f;y.threshold=-30.f;y.ratio=4.f;
   x.pluginBuffer.setSize(2,samples);   /* sized at device start in the app */
   x.channelInserts[0].slots[0].plugin=std::make_unique<CountingEffect>();x.channelInserts[0].prepare(fs,samples);});
  u.monitorPair=spkA;u.monitorLevel=1.f;u.headphonePair=phones;u.headphoneLevel=1.f;u.monitorSource=Engine::monitorMain;
  const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("pulse-control-room-pfl","");dir.createDirectory();
  const auto ft=dir.getChildFile("t.wav"),fu=dir.getChildFile("u.wav");
  if(!t.broadcastRecorder.start(ft,fs,2,samples)||!u.broadcastRecorder.start(fu,fs,2,samples))return fail(__LINE__);
  juce::AudioBuffer<float> ot(outs,samples),ou(outs,samples);std::vector<float*> pt,pu;ptrs(ot,pt);ptrs(ou,pu);int mismatch=0;
  auto step=[&](int blocks){for(int k=0;k<blocks;++k){fill();ot.clear();ou.clear();t.audioDeviceIOCallbackWithContext(ins,inputs,pt.data(),outs,samples,ctx);u.audioDeviceIOCallbackWithContext(ins,inputs,pu.data(),outs,samples,ctx);
   for(int c=0;c<outs;++c){if(isControlRoom(c))continue;for(int i=0;i<samples;++i)if(ot.getSample(c,i)!=ou.getSample(c,i))++mismatch;}}};
  auto cuePeak=[&](int pair){float p=0.f;for(int c=0;c<2;++c)for(int i=0;i<samples;++i)p=std::max(p,std::abs(ou.getSample(2*pair+c,i)));return p;};
  auto inserts=[](Engine& x){return dynamic_cast<CountingEffect*>(x.channelInserts[0].slots[0].plugin.get())->blocks;};
  // Reference: the channel audible on Main and Broadcast, PFL through the normal path.
  u.cueTarget=Engine::cueMainChannelBase;u.cueAfl=false;step(60);const float ref=cuePeak(spkA);
  const float raw=.2f*juce::Decibels::decibelsToGain(3.f);
  if(ref<.01f||std::abs(ref-raw)<.02f)return fail(__LINE__);   // trim, EQ and dynamics are in the PFL, so it differs from the trimmed input
  auto near=[&](float v){return std::abs(v-ref)<=.05f*ref;};
  float got[5]{};
  // 1. Muted channel (Main and Broadcast mute).
  both([](Engine& x){x.ch[0].mute=true;x.ch[0].broadcastMute=true;});step(60);got[0]=cuePeak(spkA);if(!near(got[0])||cuePeak(phones)<got[0]*.99f)return fail(__LINE__);
  // 2. Fader at -inf on Main and Broadcast, not muted.
  both([](Engine& x){x.ch[0].mute=false;x.ch[0].broadcastMute=false;x.ch[0].gain=0.f;x.ch[0].broadcastGain=0.f;});step(60);got[1]=cuePeak(spkA);if(!near(got[1]))return fail(__LINE__);
  // 3. Not feeding Broadcast (no broadcast patch) and silent on Main.
  both([](Engine& x){x.ch[0].broadcastSource=-1;});step(60);got[2]=cuePeak(spkA);if(!near(got[2]))return fail(__LINE__);
  // 4. Unrouted: Main pair not on the device and Broadcast disarmed; the mix does not process the channel at all.
  both([](Engine& x){x.ch[0].gain=1.f;x.ch[0].broadcastGain=1.f;x.ch[0].broadcastSource=-2;x.masterPair=20;x.broadcastPair=20;});step(60);got[3]=cuePeak(spkA);if(!near(got[3]))return fail(__LINE__);
  //    Broadcast-channel PFL of the same channel while Broadcast is off.
  u.cueTarget=0;step(10);got[4]=cuePeak(spkA);if(!near(got[4]))return fail(__LINE__);
  both([](Engine& x){x.masterPair=0;x.broadcastPair=1;x.ch[0].mute=true;x.ch[0].broadcastMute=true;});u.cueTarget=Engine::cueMainChannelBase;step(20);
  // 7. PFL -> AFL -> PFL on the muted channel: AFL is after the mute (silent), PFL comes back.
  u.cueAfl=true;step(3);if(cuePeak(spkA)!=0.f)return fail(__LINE__);u.cueAfl=false;step(20);if(!near(cuePeak(spkA)))return fail(__LINE__);
  // 5. Inserts are post-fader: never run for the cue, never run twice; both engines processed them the same number of times.
  if(inserts(t)!=inserts(u)||inserts(u)==0)return fail(__LINE__);
  // 8. Solo Clear: cue ends, the mix is unchanged (mute, faders, routing identical in both engines).
  u.clearCue();step(3);if(u.cueTarget.load()!=-1||!u.ch[0].mute.load()||!u.ch[0].broadcastMute.load()||u.ch[0].gain.load()!=t.ch[0].gain.load()||u.masterPair.load()!=t.masterPair.load()||u.broadcastPair.load()!=t.broadcastPair.load()||!u.enabled.load())return fail(__LINE__);
  // 6. Buses: muted Main bus and muted Broadcast bus still PFL.
  both([](Engine& x){x.ch[0].mute=false;x.ch[0].broadcastMute=false;x.busMute[3]=true;x.broadcastBusMute[(size_t)std::clamp(x.ch[0].broadcastBus.load(),0,B-1)]=true;});step(20);
  u.cueTarget=Engine::cueMainBusBase+3;step(5);const float mainBus=cuePeak(spkA);
  u.cueTarget=Engine::cueBusBase+std::clamp(u.ch[0].broadcastBus.load(),0,B-1);step(5);const float bcBus=cuePeak(spkA);
  if(mainBus<.01f||bcBus<.01f)return fail(__LINE__);
  u.cueAfl=true;step(3);if(cuePeak(spkA)!=0.f)return fail(__LINE__);u.cueAfl=false;
  // 9. After PFL ends the channel is unmuted in both engines: its state was never changed by the cue, so outputs stay identical.
  u.cueTarget=Engine::cueMainChannelBase;both([](Engine& x){x.busMute[3]=false;x.broadcastBusMute[(size_t)std::clamp(x.ch[0].broadcastBus.load(),0,B-1)]=false;x.ch[0].mute=true;x.ch[0].broadcastMute=true;});step(30);
  u.clearCue();both([](Engine& x){x.ch[0].mute=false;x.ch[0].broadcastMute=false;});step(60);
  if(mismatch!=0)return fail(__LINE__);
  t.stopBroadcastRecording();u.stopBroadcastRecording();
  {juce::WavAudioFormat wav;std::unique_ptr<juce::AudioFormatReader> rt(wav.createReaderFor(ft.createInputStream().release(),true)),ru(wav.createReaderFor(fu.createInputStream().release(),true));
   if(!rt||!ru||rt->lengthInSamples!=ru->lengthInSamples||rt->lengthInSamples<samples*300)return fail(__LINE__);
   const int len=(int)rt->lengthInSamples;juce::AudioBuffer<float> a(2,len),b(2,len);rt->read(&a,0,len,0,true,true);ru->read(&b,0,len,0,true,true);
   for(int c=0;c<2;++c)for(int i=0;i<len;++i)if(a.getSample(c,i)!=b.getSample(c,i))return fail(__LINE__);}
  dir.deleteRecursively();
  pulse::testLogLine("control room PFL: audible "+juce::String(ref,3)+", muted "+juce::String(got[0],3)+", fader -inf "+juce::String(got[1],3)+", no broadcast feed "+juce::String(got[2],3)
   +", unrouted "+juce::String(got[3],3)+" (broadcast cue "+juce::String(got[4],3)+"), trimmed input "+juce::String(raw,3)+"; muted Main bus "+juce::String(mainBus,3)+", muted Broadcast bus "+juce::String(bcBus,3)
   +"; Main, Broadcast 1-3 and recorded programme bit-identical; inserts "+juce::String(inserts(u))+" blocks in both engines");
  // 10. Cost: muted channel, no cue vs fallback PFL, and callback deadline misses (log; generous regression bound).
  both([](Engine& x){x.ch[0].mute=true;x.ch[0].broadcastMute=true;});
  auto time=[&](bool cue){u.cueTarget=cue?Engine::cueMainChannelBase:-1;u.cueAfl=false;for(int k=0;k<50;++k){fill();ou.clear();u.audioDeviceIOCallbackWithContext(ins,inputs,pu.data(),outs,samples,ctx);}
   const auto t0=juce::Time::getHighResolutionTicks();for(int k=0;k<1000;++k){fill();ou.clear();u.audioDeviceIOCallbackWithContext(ins,inputs,pu.data(),outs,samples,ctx);}
   return 1.0e6*(double)(juce::Time::getHighResolutionTicks()-t0)/(double)juce::Time::getHighResolutionTicksPerSecond()/1000.0;};
  const auto missedBefore=u.callbackDeadline.missedDeadlines.load();double off=0,on=0;for(int k=0;k<3;++k){off+=time(false);on+=time(true);}off/=3;on/=3;
  const auto missed=u.callbackDeadline.missedDeadlines.load()-missedBefore;
  pulse::testLogLine("control room PFL cost, 256 samples, muted channel: no cue "+juce::String(off,1)+" us, PFL fallback "+juce::String(on,1)+" us per block (5333 us deadline); missed deadlines "+juce::String((int)missed)+" in 6300 blocks");
  if(on>1000.0)return fail(__LINE__);}

 // ---- 2. Monitoring content on one engine. ----
 auto eHeap=std::make_unique<Engine>();Engine& e=*eHeap;if(!setup(e))return fail(__LINE__);
 juce::AudioBuffer<float> out(outs,samples);std::vector<float*> o;ptrs(out,o);
 auto run=[&](int n){for(int k=0;k<n;++k){fill();out.clear();e.audioDeviceIOCallbackWithContext(ins,inputs,o.data(),outs,samples,ctx);}};
 auto peak=[&](int pair){float p=0.f;for(int c=0;c<2;++c)for(int i=0;i<samples;++i)p=std::max(p,std::abs(out.getSample(2*pair+c,i)));return p;};
 const int mainPair=e.masterPair.load();
 e.monitorPair=spkA;e.extraSpeakerPair[0]=spkB;e.extraSpeakerPair[1]=spkC;e.headphonePair=phones;e.monitorLevel=1.f;e.headphoneLevel=1.f;
 // Main Stereo after the master: speaker output equals the Main output sample for sample.
 e.monitorSource=Engine::monitorMain;run(4);
 if(!e.monitorAvailable.load()||!e.headphoneAvailable.load()||peak(mainPair)<.01f)return fail(__LINE__);
 for(int c=0;c<2;++c)for(int i=0;i<samples;++i)if(out.getSample(2*spkA+c,i)!=out.getSample(2*mainPair+c,i)||out.getSample(2*phones+c,i)!=out.getSample(2*mainPair+c,i))return fail(__LINE__);
 const float mainPost=peak(mainPair);
 // Main before the master: the master fader (0.5) is not applied.
 e.monitorSource=Engine::monitorMainPre;run(4);if(std::abs(peak(spkA)-2.f*mainPost)>.02f)return fail(__LINE__);
 pulse::testLogLine("control room: Main post "+juce::String(mainPost,3)+", Main pre "+juce::String(peak(spkA),3));
 // Broadcast destinations 1-3 independently, each after its own trim.
 e.monitorSource=Engine::monitorDestination;e.destinations[2].trim=.5f;
 for(int d=0;d<Engine::destinationCount;++d){e.monitorDestinationIndex=d;run(4);const int dp=d==0?e.broadcastPair.load():e.broadcastCopyPair[(size_t)d-1].load();
  if(peak(dp)<.01f||std::abs(peak(spkA)-peak(dp))>1e-6f)return fail(__LINE__);}
 e.destinations[2].trim=1.f;
 // Speaker selection: only the chosen set plays; the headphones keep playing; speakers off leaves the headphones alone.
 e.monitorSource=Engine::monitorProgram;
 e.selectSpeaker(1);run(3);if(peak(spkA)!=0.f||peak(spkB)<.01f||peak(spkC)!=0.f||peak(phones)<.01f)return fail(__LINE__);
 e.selectSpeaker(2);run(1);if(peak(spkB)==0.f)return fail(__LINE__);   // the previous set fades out over one block
 run(1);if(peak(spkB)!=0.f||peak(spkC)<.01f)return fail(__LINE__);
 e.selectSpeaker(-1);run(3);if(peak(spkA)!=0.f||peak(spkB)!=0.f||peak(spkC)!=0.f||peak(phones)<.01f||e.monitorAvailable.load())return fail(__LINE__);
 e.selectSpeaker(0);run(3);
 // Independent headphone level and mute.
 const float spkRef=peak(spkA);e.headphoneLevel=.5f;run(3);if(std::abs(peak(phones)-spkRef*.5f)>.01f||std::abs(peak(spkA)-spkRef)>1e-6f)return fail(__LINE__);
 e.headphoneMute=true;run(3);if(peak(phones)!=0.f||peak(spkA)<.01f)return fail(__LINE__);e.headphoneMute=false;e.headphoneLevel=1.f;
 // Dim depth.
 e.monitorDimDb=-10.f;e.monitorDim=true;run(3);if(std::abs(peak(spkA)-spkRef*juce::Decibels::decibelsToGain(-10.f))>.01f||std::abs(peak(phones)-spkRef)>.01f)return fail(__LINE__);
 e.monitorDim=false;e.monitorDimDb=-20.f;
 // Main channel PFL / AFL (channel fader 0.25), Main bus PFL / AFL (bus fader 0.5).
 e.ch[0].gain=.25f;run(20);
 e.cueTarget=Engine::cueMainChannelBase;e.cueAfl=false;run(3);const float chPfl=peak(spkA);e.cueAfl=true;run(3);const float chAfl=peak(spkA);
 if(chPfl<.05f||std::abs(chAfl/chPfl-.25f)>.03f)return fail(__LINE__);
 e.busGain[3]=.5f;e.ch[0].gain=1.f;run(20);
 e.cueTarget=Engine::cueMainBusBase+3;e.cueAfl=false;run(3);const float busPfl=peak(spkA);e.cueAfl=true;run(3);const float busAfl=peak(spkA);
 if(busPfl<.05f||std::abs(busAfl/busPfl-.5f)>.03f)return fail(__LINE__);
 pulse::testLogLine("control room: Main channel PFL "+juce::String(chPfl,3)+" AFL "+juce::String(chAfl,3)+" (fader 0.25); Main bus PFL "+juce::String(busPfl,3)+" AFL "+juce::String(busAfl,3)+" (fader 0.5)");
 e.busGain[3]=1.f;
 // Cue to headphones only: speakers keep the programme.
 e.cueTarget=0;e.cueAfl=false;e.ch[0].broadcastGain=.25f;run(20);e.cueToSpeakers=false;run(3);
 {const float prog=peak(e.broadcastPair.load()),cueHp=peak(phones),spk=peak(spkA);if(std::abs(spk-prog)>.01f||cueHp<prog*2.5f)return fail(__LINE__);}
 // Solo Clear ends the cue everywhere.
 e.clearCue();run(3);if(e.cueTarget.load()!=-1||std::abs(peak(phones)-peak(spkA))>.01f)return fail(__LINE__);
 e.cueToSpeakers=true;e.ch[0].broadcastGain=1.f;run(20);
 // Correlation and mono compatibility: uncorrelated programme, identical return, anti-phase return.
 e.monitorSource=Engine::monitorProgram;run(300);   // ~1.6 s: five meter time constants
 if(!e.monitorCorrelation.valid.load()||std::abs(e.monitorCorrelation.correlation.load())>.2f||std::abs(e.monitorCorrelation.monoDb.load()+3.f)>1.f)return fail(__LINE__);
 e.returnLeft=2;e.returnRight=3;e.monitorSource=Engine::monitorReturn;returnSign=1.f;run(400);
 if(e.monitorCorrelation.correlation.load()<.99f||std::abs(e.monitorCorrelation.monoDb.load())>.1f)return fail(__LINE__);
 returnSign=-1.f;run(800);if(e.monitorCorrelation.correlation.load()>-.99f||e.monitorCorrelation.monoDb.load()>-30.f)return fail(__LINE__);
 pulse::testLogLine("control room correlation: anti-phase return "+juce::String(e.monitorCorrelation.correlation.load(),2)+", mono "+juce::String(e.monitorCorrelation.monoDb.load(),1)+" dB");
 returnSign=1.f;e.monitorMono=true;run(400);if(e.monitorCorrelation.correlation.load()<.99f)return fail(__LINE__);e.monitorMono=false;   // metered before the mono check
 e.returnLeft=-1;e.returnRight=-1;e.monitorSource=Engine::monitorProgram;
 // Reference level.
 e.monitorLevel=juce::Decibels::decibelsToGain(-12.f);e.setReferenceFromCurrent();e.monitorLevel=1.f;e.monitorDim=true;
 if(e.atReference())return fail(__LINE__);e.recallReference();if(!e.atReference()||std::abs(e.monitorLevelDb()+12.f)>.05f)return fail(__LINE__);
 // Presets: listening state only.
 e.selectSpeaker(1);e.monitorSource=Engine::monitorMain;e.headphoneLevel=.25f;e.monitorDimDb=-15.f;e.monitorMono=true;e.cueToSpeakers=false;
 if(!e.storeMonitorPreset(2,"Main on B"))return fail(__LINE__);
 e.selectSpeaker(0);e.monitorSource=Engine::monitorProgram;e.headphoneLevel=1.f;e.monitorDimDb=-20.f;e.monitorMono=false;e.cueToSpeakers=true;e.monitorMute=true;
 if(e.recallMonitorPreset(4)||!e.recallMonitorPreset(2))return fail(__LINE__);
 if(e.activeSpeaker.load()!=1||e.monitorSource.load()!=Engine::monitorMain||e.headphoneLevel.load()!=.25f||e.monitorDimDb.load()!=-15.f||!e.monitorMono.load()||e.cueToSpeakers.load())return fail(__LINE__);
 if(!e.monitorMute.load()||e.monitorPair.load()!=spkA||e.headphonePair.load()!=phones||e.broadcastPair.load()!=1||!e.enabled.load())return fail(__LINE__);   // mute, pairs, output assignments, engine state kept
 e.monitorMute=false;e.monitorMono=false;e.cueToSpeakers=true;e.selectSpeaker(0);e.monitorSource=Engine::monitorProgram;e.headphoneLevel=1.f;e.monitorLevel=1.f;e.monitorDim=false;run(5);

 // ---- 3. Output conflict protection and unavailable routes. ----
 const float b1Ref=peak(e.broadcastPair.load()),mainRef=peak(mainPair);
 // Control Room pairs placed on transmitted pairs (set directly, bypassing the setters) are never written.
 e.headphonePair=mainPair;e.extraSpeakerPair[0]=e.broadcastPair.load();e.selectSpeaker(1);e.monitorDim=true;run(3);
 if(e.headphoneAvailable.load()||e.monitorAvailable.load()||std::abs(peak(mainPair)-mainRef)>.01f||std::abs(peak(e.broadcastPair.load())-b1Ref)>.01f)return fail(__LINE__);
 // Two Control Room outputs on one pair: the first keeps it, the second is not written.
 e.headphonePair=spkA;e.selectSpeaker(0);e.monitorDim=false;run(3);if(!e.monitorAvailable.load()||e.headphoneAvailable.load()||std::abs(peak(spkA)-spkRef)>.01f)return fail(__LINE__);
 if(!e.transmittedUses(mainPair)||!e.transmittedUses(5)||e.transmittedUses(spkC)||!e.controlRoomUses(spkA)||!e.controlRoomUses(spkA,pulse::cr::speakerA)/* headphones are also on A here */||e.controlRoomUses(spkC,pulse::cr::speakerC))return fail(__LINE__);
 // Setters: without a device every pair is refused (Off is always allowed); a route reports no device.
 if(e.setControlRoomPair(pulse::cr::headphones,phones)||e.setMonitorPair(12)||!e.setControlRoomPair(pulse::cr::headphones,-1)||e.headphonePair.load()!=-1)return fail(__LINE__);
 if(e.controlRoomRoute(pulse::cr::speakerA)!=pulse::cr::Route::noDevice||e.controlRoomRoute(pulse::cr::headphones)!=pulse::cr::Route::off)return fail(__LINE__);
 if(e.setOutputPair(0,spkA)||e.setBroadcastCopyPair(0,spkB))return fail(__LINE__);
 e.headphonePair=phones;e.extraSpeakerPair[0]=spkB;run(3);
 // A pair beyond the device's channels (device with 14 outputs): not written, nothing else changes.
 {juce::AudioBuffer<float> small(14,samples);std::vector<float*> ps;ptrs(small,ps);fill();small.clear();e.audioDeviceIOCallbackWithContext(ins,inputs,ps.data(),14,samples,ctx);
  if(e.monitorAvailable.load()||e.headphoneAvailable.load()||e.speakerAvailable[1].load())return fail(__LINE__);
  auto mag=[&](int c){float p=0.f;for(int i=0;i<samples;++i)p=std::max(p,std::abs(small.getSample(c,i)));return p;};   // getMagnitude trusts the buffer's cleared flag
  if(mag(2*mainPair)<.01f||mag(2*e.broadcastPair.load())<.01f)return fail(__LINE__);}
 run(3);if(!e.monitorAvailable.load()||!e.headphoneAvailable.load())return fail(__LINE__);

 // ---- 4. Device disconnection and restart: assignments kept (never re-assigned automatically), engine stopped, Control Room fades in from silence. ----
 e.audioDeviceStopped();
 if(e.enabled.load()||e.broadcastPair.load()!=1||e.broadcastCopyPair[0].load()!=5||e.monitorAvailable.load()||e.headphoneAvailable.load())return fail(__LINE__);
 {pulse::bench::SyntheticDevice dev(fs,samples,inputs,outs);e.audioDeviceAboutToStart(&dev);}
 if(!e.enabled.load()||e.broadcastPair.load()!=1)return fail(__LINE__);   // restart = Audio Engine Connected, saved assignments respected
 const int bcHeld=e.broadcastPair.load();e.broadcastPair=-1;   // Broadcast Master on No output: Out 3/4 must stay silent
 e.monitorSource=Engine::monitorReturn;e.returnLeft=2;e.returnRight=3;run(1);   // the return is monitored with Broadcast on No output
 if(std::abs(out.getSample(2*spkA,0))>.01f||peak(spkA)<.05f)return fail(__LINE__);   // first sample ramps from silence
 if(peak(bcHeld)!=0.f)return fail(__LINE__);   // monitoring never puts anything on air (engine connected, Broadcast Master internal)
 e.broadcastPair=bcHeld;
 e.audioDeviceStopped();

 // ---- 5. Project recall: values, clamping, colliding pairs dropped, safe startup. ----
 {auto sHeap=std::make_unique<Engine>(),lHeap=std::make_unique<Engine>();Engine& s=*sHeap;Engine& l=*lHeap;
  s.monitorPair=spkA;s.extraSpeakerPair[0]=spkB;s.extraSpeakerPair[1]=spkC;s.headphonePair=phones;s.activeSpeaker=2;s.cueToSpeakers=false;
  s.monitorDimDb=-15.f;s.monitorReferenceDb=-12.f;s.monitorReferenceSpl=83;s.monitorLevel=1.f;s.headphoneLevel=juce::Decibels::decibelsToGain(-20.f);s.monitorSource=Engine::monitorMainPre;
  s.cueTarget=Engine::cueMainBusBase+2;s.headphoneMute=true;s.monitorMute=true;s.storeMonitorPreset(1,"Phones check");s.monitorPresets[1].speaker=-1;
  juce::XmlElement root("PulseProject");pulse::BroadcastOutputProject::save(s,root);
  pulse::BroadcastOutputProject::load(l,root);
  if(l.monitorPair.load()!=spkA||l.controlRoomPair(pulse::cr::speakerB)!=spkB||l.controlRoomPair(pulse::cr::speakerC)!=spkC||l.headphonePair.load()!=phones||l.activeSpeaker.load()!=2||l.cueToSpeakers.load())return fail(__LINE__);
  if(l.monitorDimDb.load()!=-15.f||l.monitorReferenceDb.load()!=-12.f||l.monitorReferenceSpl.load()!=83||l.monitorSource.load()!=Engine::monitorMainPre)return fail(__LINE__);
  if(!l.monitorPresets[1].used||l.monitorPresets[1].name!="Phones check"||l.monitorPresets[1].speaker!=-1||l.monitorPresets[0].used)return fail(__LINE__);
  // Safe startup: no cue, no mutes carried over, speakers opened no louder than the reference, headphones kept below it, nothing armed.
  if(l.cueTarget.load()!=-1||l.monitorMute.load()||l.headphoneMute.load()||std::abs(l.monitorLevelDb()+12.f)>.05f||std::abs(juce::Decibels::gainToDecibels(l.headphoneLevel.load())+20.f)>.05f||l.enabled.load()||l.broadcastPair.load()!=-1)return fail(__LINE__);
  // Hostile values: pairs on FOH / AUX / Broadcast copies or duplicated are dropped; NaN and out-of-range clamp; bad presets ignored.
  root.setAttribute("bcHeadphonePair",l.masterPair.load());root.setAttribute("bcSpeakerPair1",spkA);root.setAttribute("bcSpeakerPair2",l.auxPair[1].load());
  root.setAttribute("bcActiveSpeaker",9);root.setAttribute("bcDimDb","nan");root.setAttribute("bcReferenceDb",50.0);root.setAttribute("bcHeadphoneLevel",7.0);root.setAttribute("bcPreset1","1,2");root.setAttribute("bcPreset3","99,9,9,nan,4,-99,1,1,1");root.setAttribute("bcMonitorSource",42);
  pulse::BroadcastOutputProject::load(l,root);
  if(l.headphonePair.load()!=-1||l.controlRoomPair(pulse::cr::speakerB)!=-1||l.controlRoomPair(pulse::cr::speakerC)!=-1||l.activeSpeaker.load()!=2||l.monitorDimDb.load()!=-20.f||l.monitorReferenceDb.load()!=0.f)return fail(__LINE__);
  if(l.headphoneLevel.load()>1.f||l.monitorPresets[1].used||!l.monitorPresets[3].used||l.monitorPresets[3].source!=Engine::monitorSourceCount-1||l.monitorPresets[3].speakerLevel!=.5f||l.monitorPresets[3].dimDb!=-40.f||l.monitorSource.load()!=Engine::monitorSourceCount-1)return fail(__LINE__);
  // Older projects: defaults.
  juce::XmlElement old("PulseProject");auto dHeap=std::make_unique<Engine>();Engine& d=*dHeap;pulse::BroadcastOutputProject::load(d,old);
  if(d.headphonePair.load()!=-1||d.controlRoomPair(pulse::cr::speakerB)!=-1||d.activeSpeaker.load()!=0||!d.cueToSpeakers.load()||d.monitorDimDb.load()!=-20.f||d.monitorReferenceDb.load()!=-10.f)return fail(__LINE__);
  pulse::testLogLine("control room project recall: pairs, speakers, headphones, reference, presets restored; colliding pairs dropped; safe startup (no cue, no mute carried, level <= reference, disarmed)");}

 // ---- 6. Cost (log only): Main + Broadcast with Control Room off vs speakers + headphones + Main AFL cue. ----
 {auto time=[&](bool on){e.monitorPair=on?spkA:-1;e.headphonePair=on?phones:-1;e.cueTarget=on?Engine::cueMainChannelBase:-1;e.cueAfl=true;run(50);const auto t0=juce::Time::getHighResolutionTicks();run(1000);
   return 1.0e6*(double)(juce::Time::getHighResolutionTicks()-t0)/(double)juce::Time::getHighResolutionTicksPerSecond()/1000.0;};
  e.enabled=true;double off=0,on=0;for(int k=0;k<3;++k){off+=time(false);on+=time(true);}
  pulse::testLogLine("control room cost, 256 samples: off "+juce::String(off/3,1)+" us, speakers + headphones + AFL cue + correlation "+juce::String(on/3,1)+" us per block (5333 us deadline)");}
 return true;
}
}
