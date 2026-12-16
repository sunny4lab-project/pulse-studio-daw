#pragma once
#include "StageProfile.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "NativeInstrumentPlugin.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>
#include <cstdint>
#include <cstring>
#include <thread>
#include "Platform.h"
// Out-of-process plugin hosting ("sandbox"). A sandboxed effect runs in a helper copy of Pulse
// Studio started with JUCE's child-process channel. If the plugin crashes or hangs, only the helper
// is affected: the slot passes its input through (dry), is flagged, and the show keeps running.
//
//  - Control (load, prepare, state, editor) travels over the JUCE coordinator/worker pipe.
//  - Audio travels through shared memory. Per block the audio thread writes the input, bumps a
//    request counter, wakes the helper and waits for the matching response for at most half the
//    block time (cross-process futex on Linux, named events on Windows, spin + short sleeps on
//    macOS). A late block is passed through dry; the helper's late result is discarded.
//  - Parameters are proxied: host/automation writes go into a shared mailbox and are applied by the
//    helper before processing the next block, so timeline automation works for sandboxed effects.
// Costs: one context switch pair per block and one helper process per sandboxed effect.
namespace pulse::sandbox {

inline constexpr const char* processId="pulsesbx";
inline constexpr int maxFrames=4096,maxParams=128,mailbox=64,maxMidiEvents=256;
inline constexpr std::uint32_t magicValue=0x50534258u; // "PSBX"

struct Shared {
 std::atomic<std::uint32_t> magic{0},request{0},response{0},helperAlive{0},heartbeat{0}; // heartbeat: bumped every 20 ms by the helper
 std::atomic<std::int32_t> frames{0};
 std::atomic<std::uint32_t> paramCount{0};
 std::int32_t paramIndex[mailbox];float paramValue[mailbox];
 float audio[2][2][maxFrames]; // [request parity][channel][frame]: a late block never shares a buffer with the next one
 // MIDI for instruments, per request parity like the audio (short messages only).
 struct MidiEvent{std::int32_t offset;std::uint8_t size;std::uint8_t data[3];};
 std::int32_t midiCount[2];MidiEvent midi[2][maxMidiEvents];
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free,"shared counters must be lock-free");

// ---- Per-callback budget ----------------------------------------------------------------------
// The audio callback marks its deadline once; every sandboxed effect processed inside it waits only
// for the time that is left, so several slow helpers can never add up past the device deadline.
using Clock=std::chrono::steady_clock;
inline Clock::time_point& callbackDeadline()noexcept{thread_local Clock::time_point t{};return t;}
struct CallbackBudget {
 const Clock::time_point previous=callbackDeadline();
 // fraction: share of the block helpers may use (P3A-12: adaptive, see helperBudgetFraction; default 0.7 as before).
 CallbackBudget(int frames,double rate,Clock::time_point start=Clock::now(),double fraction=.7)noexcept{
  if(frames<=0||rate<=0)return;
  const auto end=start+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::clamp(fraction,.05,.7)*frames/rate));
  callbackDeadline()=previous==Clock::time_point{}?end:std::min(previous,end);
 }
 ~CallbackBudget(){callbackDeadline()=previous;}
 CallbackBudget(const CallbackBudget&)=delete;CallbackBudget& operator=(const CallbackBudget&)=delete;
};

// P3A-12 (PH2-01): the helper budget must leave room for the work that follows the helpers in the same callback.
// With a fixed 70 % budget, a callback whose other DSP takes more than ~25 % of the block missed the deadline every
// time a helper was slow (stage profile: every simulated miss waited on helpers, ~0.9-1.0 ms of a 1.33 ms block).
// reserveSeconds: recent peak of the callback's own work (wall time minus helper waits). The helpers get what is left
// of 90 % of the block, between 40 % (they always get a chance) and 70 % (the previous fixed value).
inline double helperBudgetFraction(double reserveSeconds,double periodSeconds)noexcept{
 if(!(periodSeconds>0)||!std::isfinite(reserveSeconds))return .7;
 return std::clamp((.9*periodSeconds-std::max(0.0,reserveSeconds))/periodSeconds,.4,.7);
}

// Keep the measured peak through isolated spikes as well as sustained
// load. Reset it when the callback period changes (old seconds no longer
// represent the same fraction of the block). Never relax a live deadline.
struct WorkReserve {
 double peak=0, period=0;
 double fraction(double seconds)const noexcept{
  return helperBudgetFraction(seconds==period?peak:0.0,seconds);
 }
 void observe(double own,double seconds)noexcept{
  if(!(seconds>0)||!std::isfinite(own))return;
  if(period!=seconds){peak=0;period=seconds;}
  peak=std::max(std::clamp(own,0.0,.5*period),peak*.995);
 }
};

// A wake is only a hint. Never accept a reply observed at or after the original limit.
template<class Read,class Now,class Pause>
inline bool awaitReply(std::uint32_t wanted,Clock::time_point end,Read read,Now now,Pause pause)noexcept{
 for(;;){
  const auto seen=read();
  const auto t=now();
  if(t>=end)return false;
  if(seen==wanted)return true;
  if(!pause(seen,end-t))return false;
 }
}

// How long a sandboxed effect may wait for its helper on the calling thread.
// RealTime (device callback, default): half the block, capped by CallbackBudget.
// ReadAhead (Arrangement render thread, which runs ~0.3 s ahead): twice the block; after 8 late
//   blocks in a row the effect is treated as stalled and passes audio through until restarted.
// Offline (export): up to 2 s per block; late blocks are counted so the export can fail.
enum class WaitPolicy{RealTime,ReadAhead,Offline};
inline bool needsReplyWake(WaitPolicy policy,Clock::time_point limit)noexcept{
 return policy!=WaitPolicy::RealTime&&limit==Clock::time_point{};
}
inline WaitPolicy& waitPolicy()noexcept{thread_local WaitPolicy policy=WaitPolicy::RealTime;return policy;}
struct WaitPolicyScope{
 explicit WaitPolicyScope(WaitPolicy p)noexcept:previous(waitPolicy()){waitPolicy()=p;}
 ~WaitPolicyScope(){waitPolicy()=previous;}
 WaitPolicyScope(const WaitPolicyScope&)=delete;WaitPolicyScope& operator=(const WaitPolicyScope&)=delete;
 WaitPolicy previous;
};
constexpr int stallAfterLateBlocks=8;

using platform::SharedMemory;using platform::Doorbell;

// ---- Control messages (XML in a MemoryBlock) -------------------------------------------------
inline juce::MemoryBlock pack(const juce::XmlElement& x){const auto s=x.toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());return {s.toRawUTF8(),s.getNumBytesAsUTF8()};}
inline std::unique_ptr<juce::XmlElement> unpack(const juce::MemoryBlock& m){return juce::parseXML(m.toString());}

// Built-in effect used by the regression tests (only inside the helper): stereo gain with test modes.
// fileOrIdentifier "gain" | "crash" (aborts in processBlock) | "hang" (stalls 1 s every block).
class TestSandboxEffect final : public juce::AudioPluginInstance {
public:
 // "synth": instrument test mode, outputs 0.25 while a note is held; "synthcrash": aborts on a note.
 explicit TestSandboxEffect(const juce::String& m):AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),mode(m){
  auto g=std::make_unique<GainParam>();gain=g.get();addHostedParameter(std::move(g));if(isDelay())setLatencySamples(delaySamples);}
 const juce::String getName()const override{return "Sandbox test "+mode;}
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m)override{
  if(isSynth()){for(const auto meta:m){const auto msg=meta.getMessage();if(msg.isNoteOn()){if(mode=="synthcrash")std::abort();++held;}else if(msg.isNoteOff()&&held>0)--held;}
   for(int c=0;c<b.getNumChannels();++c)juce::FloatVectorOperations::fill(b.getWritePointer(c),held>0?.25f:0.f,b.getNumSamples());return;}
  if(mode=="crash")std::abort();
  if(mode=="hang")std::this_thread::sleep_for(std::chrono::seconds(1));
  if(isDelay()){   // Phase 6: pure 64-sample delay reporting its latency; "delay64crash" aborts after 30 blocks
   if(mode=="delay64crash"&&++blocks>30)std::abort();
   for(int i=0;i<b.getNumSamples();++i){for(int c=0;c<2&&c<b.getNumChannels();++c){const float x=b.getSample(c,i);b.setSample(c,i,ring[(size_t)c][(size_t)cursor]);ring[(size_t)c][(size_t)cursor]=x;}cursor=(cursor+1)%delaySamples;}
   return;}
  b.applyGain(gain->getValue()*2.f);
 }
 double getTailLengthSeconds()const override{return 0;}
 bool acceptsMidi()const override{return isSynth();}
 bool producesMidi()const override{return false;}
 bool hasEditor()const override{return false;}
 juce::AudioProcessorEditor* createEditor()override{return nullptr;}
 bool isSynth()const{return mode.startsWith("synth");}
 bool isDelay()const{return mode.startsWith("delay64");}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock& m)override{const float v=gain->getValue();m.replaceAll(&v,sizeof v);}
 void setStateInformation(const void* d,int n)override{if(n==(int)sizeof(float)){float v;std::memcpy(&v,d,sizeof v);gain->setValue(v);}}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName=formatName();d.fileOrIdentifier=mode;d.numInputChannels=2;d.numOutputChannels=2;}
 static juce::String formatName(){return "Pulse Sandbox Test";}
 static juce::PluginDescription description(const juce::String& mode){juce::PluginDescription d;d.name="Sandbox test "+mode;d.pluginFormatName=formatName();d.fileOrIdentifier=mode;d.numInputChannels=2;d.numOutputChannels=2;d.isInstrument=mode.startsWith("synth");return d;}
private:
 struct GainParam final : HostedParameter {
  std::atomic<float> v{.25f};
  float getValue()const override{return v.load();}void setValue(float x)override{v.store(juce::jlimit(0.f,1.f,x));}
  float getDefaultValue()const override{return .25f;}juce::String getName(int m)const override{return juce::String("Gain").substring(0,m);}
  juce::String getLabel()const override{return {};}float getValueForText(const juce::String& t)const override{return t.getFloatValue();}
  juce::String getParameterID()const override{return "gain";}
 };
 juce::String mode;GainParam* gain=nullptr;int held=0;
 static constexpr int delaySamples=64;std::array<std::array<float,delaySamples>,2> ring{};int cursor=0,blocks=0;
};

// ---- Helper process side ------------------------------------------------------------------
class Worker final : public juce::ChildProcessWorker, private juce::Thread {
public:
 Worker():juce::Thread("Pulse sandbox audio"){juce::addDefaultFormatsToManager(formats);native::addFormat(formats);}
 ~Worker()override{stopAudio();beating=false;if(beatThread.joinable())beatThread.join();}
 void handleConnectionLost()override{stopAudio();juce::MessageManager::callAsync([]{if(auto* app=juce::JUCEApplicationBase::getInstance())app->systemRequestedQuit();});}
 void handleMessageFromCoordinator(const juce::MemoryBlock& m)override{
  auto x=unpack(m);if(!x)return;const auto cmd=x->getTagName();
  juce::XmlElement reply("Reply");reply.setAttribute("id",x->getIntAttribute("id"));
  if(cmd=="Load")load(*x,reply);
  else if(cmd=="Prepare"){stopAudio();if(plugin){plugin->releaseResources();rate=x->getDoubleAttribute("rate",48000);block=x->getIntAttribute("block",512);plugin->prepareToPlay(rate,block);reply.setAttribute("latency",plugin->getLatencySamples());}startAudio();reply.setAttribute("ok",plugin!=nullptr);}
  else if(cmd=="GetState"){juce::MemoryBlock s;if(plugin){const juce::ScopedLock l(lock);
    const auto& params=plugin->getParameters();
    for(auto* v:x->getChildWithTagNameIterator("Pending")){
     const int i=v->getIntAttribute("index",-1);
     if(juce::isPositiveAndBelow(i,params.size()))params[i]->setValue(juce::jlimit(0.f,1.f,(float)v->getDoubleAttribute("value")));
    }
    plugin->getStateInformation(s);}reply.setAttribute("state",s.toBase64Encoding());reply.setAttribute("ok",plugin!=nullptr);}
  else if(cmd=="SetState"){juce::MemoryBlock s;bool ok=plugin&&s.fromBase64Encoding(x->getStringAttribute("state"));if(ok){const juce::ScopedLock l(lock);plugin->setStateInformation(s.getData(),(int)s.getSize());reply.setAttribute("latency",plugin->getLatencySamples());
    auto* values=reply.createNewChildElement("Values");
    for(auto* p:plugin->getParameters())values->createNewChildElement("P")->setAttribute("value",(double)p->getValue());}reply.setAttribute("ok",ok);}
  else if(cmd=="Quit"){reply.setAttribute("ok",true);sendMessageToCoordinator(pack(reply));stopAudio();juce::MessageManager::callAsync([]{if(auto* app=juce::JUCEApplicationBase::getInstance())app->systemRequestedQuit();});return;}
  else if(cmd=="ShowEditor"){juce::MessageManager::callAsync([this]{showEditor();});reply.setAttribute("ok",plugin!=nullptr&&plugin->hasEditor());}
  else return;
  sendMessageToCoordinator(pack(reply));
 }
private:
 juce::AudioPluginFormatManager formats;std::unique_ptr<juce::AudioPluginInstance> plugin;SharedMemory memory;Shared* shared=nullptr;Doorbell requestBell,responseBell;
 double rate=48000;int block=512;juce::CriticalSection lock;std::unique_ptr<juce::DocumentWindow> editorWindow;
 juce::AudioBuffer<float> wide;   // for plugins with more than two channels (multi-output instruments)
 std::atomic<bool> beating{false};std::thread beatThread;
 void startHeartbeat(){if(beating.exchange(true))return;beatThread=std::thread([this]{while(beating.load()){if(shared)shared->heartbeat.fetch_add(1,std::memory_order_relaxed);std::this_thread::sleep_for(std::chrono::milliseconds(20));}});}
 void load(const juce::XmlElement& x,juce::XmlElement& reply){
  juce::PluginDescription d;juce::String error;
  if(auto* dx=x.getChildByName("PLUGIN"))d.loadFromXml(*dx);
  rate=x.getDoubleAttribute("rate",48000);block=x.getIntAttribute("block",512);
  const auto name=x.getStringAttribute("shm");
  if(!memory.open(name.toStdString(),sizeof(Shared))||!requestBell.open((name+"q").toStdString())||!responseBell.open((name+"r").toStdString())){reply.setAttribute("error","Sandbox could not open shared audio memory.");return;}
  shared=static_cast<Shared*>(memory.data());
  if(d.pluginFormatName==TestSandboxEffect::formatName())plugin=std::make_unique<TestSandboxEffect>(d.fileOrIdentifier);
  else plugin=formats.createPluginInstance(d,rate,block,error);
  if(!plugin){reply.setAttribute("error",error.isEmpty()?juce::String("Plugin failed to load in the sandbox."):error);return;}
  plugin->enableAllBuses();plugin->prepareToPlay(rate,block);
  reply.setAttribute("ok",true);reply.setAttribute("name",plugin->getName());reply.setAttribute("latency",plugin->getLatencySamples());
  reply.setAttribute("ins",plugin->getTotalNumInputChannels());reply.setAttribute("outs",plugin->getTotalNumOutputChannels());reply.setAttribute("midi",plugin->acceptsMidi());
  wide.setSize(std::max({2,plugin->getTotalNumInputChannels(),plugin->getTotalNumOutputChannels()}),maxFrames);reply.setAttribute("editor",plugin->hasEditor());
  auto* params=reply.createNewChildElement("Params");int count=0;
  for(auto* p:plugin->getParameters()){if(count>=maxParams)break;auto* px=params->createNewChildElement("P");px->setAttribute("name",p->getName(64));px->setAttribute("value",(double)p->getValue());px->setAttribute("default",(double)p->getDefaultValue());px->setAttribute("label",p->getLabel());++count;}
  shared->helperAlive.store(1,std::memory_order_release);startHeartbeat();startAudio();
 }
 void startAudio(){if(shared&&plugin&&!isThreadRunning()&&!startRealtimeThread(juce::Thread::RealtimeOptions{}.withPriority(9)))startThread(juce::Thread::Priority::highest);} // realtime may need privileges
 void stopAudio(){signalThreadShouldExit();if(shared)requestBell.ring(shared->request);stopThread(2000);}
 void run()override{
  // PH2-01: start from the last answered request, not the current one. The host may ring for
  // its first block between Prepare's reply and this line (thread start-up); sampling `request`
  // here silently skipped that block, so the host waited its whole budget and passed it dry.
  std::uint32_t seen=shared->response.load(std::memory_order_acquire);
  juce::MidiBuffer midi;midi.ensureSize(maxMidiEvents*8);
  while(!threadShouldExit()){
   if(!requestBell.waitChange(shared->request,seen,.1,false))continue;   // idle wait: block, never spin
   const std::uint32_t req=shared->request.load(std::memory_order_acquire);seen=req;
   const int n=juce::jlimit(0,maxFrames,(int)shared->frames.load(std::memory_order_relaxed));
   {const juce::ScopedLock l(lock);
    const auto pc=std::min<std::uint32_t>(shared->paramCount.load(std::memory_order_acquire),(std::uint32_t)mailbox);
    auto& params=plugin->getParameters();
    for(std::uint32_t i=0;i<pc;++i){const int idx=shared->paramIndex[i];if(juce::isPositiveAndBelow(idx,params.size()))params[idx]->setValue(juce::jlimit(0.f,1.f,shared->paramValue[i]));}
    auto& slot=shared->audio[req&1u];midi.clear();
    const int events=juce::jlimit(0,maxMidiEvents,(int)shared->midiCount[req&1u]);
    for(int i=0;i<events;++i){const auto& ev=shared->midi[req&1u][i];if(ev.size>=1&&ev.size<=3)midi.addEvent(ev.data,ev.size,juce::jlimit(0,std::max(0,n-1),(int)ev.offset));}
    try{
     if(wide.getNumChannels()<=2){float* ch[]={slot[0],slot[1]};juce::AudioBuffer<float> b(ch,2,n);plugin->processBlock(b,midi);}
     else{juce::AudioBuffer<float> b(wide.getArrayOfWritePointers(),wide.getNumChannels(),n);b.clear();for(int c=0;c<2;++c)b.copyFrom(c,0,slot[c],n);plugin->processBlock(b,midi);
      const bool stereo=plugin->getTotalNumOutputChannels()>1;std::memcpy(slot[0],b.getReadPointer(0),sizeof(float)*(size_t)n);std::memcpy(slot[1],b.getReadPointer(stereo?1:0),sizeof(float)*(size_t)n);}
    }catch(...){}}
   shared->response.store(req,std::memory_order_release);responseBell.ring(shared->response);
  }
 }
 void showEditor(){
  if(!plugin||!plugin->hasEditor())return;
  if(!editorWindow){editorWindow=std::make_unique<juce::DocumentWindow>(plugin->getName()+" (sandboxed)",juce::Colours::black,juce::DocumentWindow::closeButton);
   editorWindow->setUsingNativeTitleBar(true);editorWindow->setContentOwned(plugin->createEditorIfNeeded(),true);}
  editorWindow->setVisible(true);editorWindow->toFront(true);
 }
};
// Call first in JUCEApplication::initialise(); returns the worker if this process is a sandbox helper.
inline std::unique_ptr<Worker> startWorkerIfRequested(const juce::String& commandLine){
 if(!commandLine.contains(processId))return nullptr;
 auto w=std::make_unique<Worker>();if(!w->initialiseFromCommandLine(commandLine,processId))return nullptr;return w;
}

// ---- Host side ------------------------------------------------------------------------------
class SandboxedPlugin final : public juce::AudioPluginInstance {
public:
 // Launches a helper, loads the effect there and waits for it (message thread; may block a few seconds).
 static std::unique_ptr<SandboxedPlugin> create(const juce::PluginDescription& d,double rate,int block,juce::String& error){
  std::unique_ptr<SandboxedPlugin> p(new SandboxedPlugin(d));error=p->start(rate,block);if(error.isNotEmpty())return nullptr;return p;}
 ~SandboxedPlugin()override{if(!crashed()){juce::XmlElement x("Quit");call(x,500);}coordinator.reset();memory.close();} // explicit quit: JUCE's kill message can be lost on disconnect

 bool crashed()const noexcept{return dead.load(std::memory_order_relaxed);}
 // Stopped responding in time on the Arrangement render thread (helper still alive); passes audio through.
 bool stalled()const noexcept{return stall.load(std::memory_order_relaxed);}
 bool stopped()const noexcept{return crashed()||stalled();}
 // The helper is dead if its heartbeat has not moved for 0.5 s since it was last seen moving.
 // Called after a late block and during control calls (cheap: two atomic loads).
 bool checkAlive()noexcept{
  if(crashed()||!shared)return false;const auto beat=shared->heartbeat.load(std::memory_order_relaxed);const auto now=(juce::int64)juce::Time::getMillisecondCounter();
  if(beat!=lastBeat.load(std::memory_order_relaxed)){lastBeat.store(beat,std::memory_order_relaxed);lastBeatMs.store(now,std::memory_order_relaxed);return true;}
  if(now-lastBeatMs.load(std::memory_order_relaxed)>500){dead=true;return false;}
  return true;
 }
 std::uint32_t lateBlocks()const noexcept{return late.load(std::memory_order_relaxed);}
 float lastWaitMs()const noexcept{return lastWait.load(std::memory_order_relaxed);}   // diagnostics: time the last block waited for the helper
 // Arrangement racks only: helper that ran out of time 8 times in a row on the render thread.
 std::uint32_t submittedForTest()const noexcept{return sequence;} // process thread only
 void stallForTest()noexcept{stall=true;}
 bool showEditorWindow(){juce::XmlElement x("ShowEditor");auto r=call(x,3000);return r&&r->getBoolAttribute("ok");}
 bool remoteEditor()const noexcept{return editor;}
 const juce::MemoryBlock& cachedState()const noexcept{return lastState;} // last state read or written (for restarting after a crash)

 const juce::String getName()const override{return description.name;}
 void prepareToPlay(double r,int b)override{
  sampleRate=r>0?r:48000;if(crashed())return;
  juce::XmlElement x("Prepare");x.setAttribute("rate",sampleRate);x.setAttribute("block",b);
  if(auto reply=call(x,5000))setLatencySamples(reply->getIntAttribute("latency",getLatencySamples()));
 }
 void releaseResources()override{}
 // Phase 6 crash-safe latency: every fallback (crashed, stalled, late) passes the input through delayed by the latency the
 // effect reported, so a compensated mix stays sample-aligned while the effect is out. The history ring is allocated once.
 static constexpr int maxFallbackLatency=4096;
 int fallbackLatency()const noexcept{return std::clamp(getLatencySamples(),0,maxFallbackLatency);}
 std::uint32_t fallbackBlocks()const noexcept{return fallbacks.load(std::memory_order_relaxed);}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midiIn)override{
  const int n=buffer.getNumSamples();
  if(n>maxFrames||buffer.getNumChannels()<2)return;                              // unusable block: dry
  const auto entered=Clock::now();lastWait.store(0.f,std::memory_order_relaxed);
  const int historyStart=history.cursor;history.write(buffer,n);
  auto fallback=[&]{fallbacks.fetch_add(1,std::memory_order_relaxed);if(instrument)buffer.clear();else history.readDelayed(buffer,n,historyStart,fallbackLatency());};
  if(stopped()||!shared){fallback();return;}                                    // latency-preserving pass-through
  const auto policy=waitPolicy();
  const double seconds=policy==WaitPolicy::Offline?2.0:(policy==WaitPolicy::ReadAhead?2.0:.5)*n/sampleRate;
  auto end=entered+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
  const auto limit=callbackDeadline();
  if(limit!=Clock::time_point{})end=std::min(end,limit);
  auto missed=[&]{
   late.fetch_add(1,std::memory_order_relaxed);checkAlive();
   if(policy==WaitPolicy::ReadAhead&&++lateRun>=stallAfterLateBlocks)stall=true;
   fallback();
  };
  // The two parity slots share frames and the parameter mailbox. Timeout does
  // not transfer ownership. Discard late audio only after the helper releases it.
  auto response=[&]{return shared->response.load(std::memory_order_acquire);};
  if(response()!=sequence){missed();return;}
  if(Clock::now()>=end){late.fetch_add(1,std::memory_order_relaxed);fallback();return;}
  std::uint32_t count=0;for(auto* p:proxies)if(count<(std::uint32_t)mailbox&&p->dirty.exchange(false,std::memory_order_acq_rel)){shared->paramIndex[count]=p->index;shared->paramValue[count]=p->current.load(std::memory_order_relaxed);++count;}
  shared->paramCount.store(count,std::memory_order_release);
  const std::uint32_t req=++sequence;auto& slot=shared->audio[req&1u];
  for(int c=0;c<2;++c)std::memcpy(slot[c],buffer.getReadPointer(c),sizeof(float)*(size_t)n);
  {int events=0;if(instrument)for(const auto meta:midiIn){if(events>=maxMidiEvents)break;const int size=meta.numBytes;if(size<1||size>3)continue;   // short messages only (no SysEx)
    auto& ev=shared->midi[req&1u][events++];ev.offset=meta.samplePosition;ev.size=(std::uint8_t)size;std::memcpy(ev.data,meta.data,(size_t)size);}
   shared->midiCount[req&1u]=events;}
  shared->frames.store(n,std::memory_order_relaxed);shared->request.store(req,std::memory_order_release);requestBell.ring(shared->request);
  const auto waitStart=Clock::now();
  const bool replied=awaitReply(req,end,response,[]{return Clock::now();},
   [&](std::uint32_t seen,Clock::duration left){
    if(crashed())return false;
    if(needsReplyWake(policy,limit))
     return responseBell.waitChange(shared->response,seen,std::chrono::duration<double>(left).count(),false);
    // No kernel sleep, scheduler yield or lock on the device thread.
    for(int i=0;i<16&&response()==seen;++i)std::atomic_signal_fence(std::memory_order_acq_rel);
    return true;
   });
  {const auto waited=Clock::now()-waitStart;lastWait.store(std::chrono::duration<float,std::milli>(waited).count(),std::memory_order_relaxed);prof::sandboxWaitNs()+=std::chrono::duration_cast<std::chrono::nanoseconds>(waited).count();}   // P3A-10
  if(!replied){missed();return;}
  lateRun=0;
  for(int c=0;c<2;++c)std::memcpy(buffer.getWritePointer(c),slot[c],sizeof(float)*(size_t)n);
 }
 double getTailLengthSeconds()const override{return 0;}
 bool acceptsMidi()const override{return instrument;}
 bool producesMidi()const override{return false;}
 bool hasEditor()const override{return false;}               // the editor opens in the helper (showEditorWindow)
 juce::AudioProcessorEditor* createEditor()override{return nullptr;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock& m)override{
  // State capture runs off the audio thread with the rack quiesced. A timed-out
  // audio request may still own the mailbox. Include unsent edits as well.
  const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);
  while(shared&&shared->response.load(std::memory_order_acquire)!=shared->request.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<until)juce::Thread::sleep(1);
  juce::XmlElement x("GetState");
  for(auto* p:proxies)if(p->dirty.load(std::memory_order_acquire)){
   auto* v=x.createNewChildElement("Pending");v->setAttribute("index",p->index);v->setAttribute("value",(double)p->current.load());
  }
  if(auto r=call(x,5000);r&&r->getBoolAttribute("ok"))lastState.fromBase64Encoding(r->getStringAttribute("state"));m=lastState;}
 void setStateInformation(const void* d,int n)override{
  lastState.replaceAll(d,(size_t)std::max(0,n));juce::XmlElement x("SetState");x.setAttribute("state",lastState.toBase64Encoding());
  if(auto r=call(x,5000);r&&r->getBoolAttribute("ok")){
   setLatencySamples(r->getIntAttribute("latency",getLatencySamples()));
   if(auto* values=r->getChildByName("Values")){
    int i=0;for(auto* v:values->getChildIterator()){
     if(i>=proxies.size())break;
     auto* p=proxies[i++];p->current.store((float)v->getDoubleAttribute("value"));p->dirty.store(false);
    }
   }
  }}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d=description;}
private:
 struct Proxy final : HostedParameter {
  juce::String getParameterID()const override{return juce::String(index);}
  Proxy(int i,juce::String n,float v,float def,juce::String l):index(i),name(std::move(n)),label(std::move(l)),fallback(def){current=v;}
  float getValue()const override{return current.load(std::memory_order_relaxed);}
  void setValue(float v)override{current.store(juce::jlimit(0.f,1.f,v),std::memory_order_relaxed);dirty.store(true,std::memory_order_release);}
  float getDefaultValue()const override{return fallback;}
  juce::String getName(int max)const override{return name.substring(0,max);}
  juce::String getLabel()const override{return label;}
  float getValueForText(const juce::String& t)const override{return t.getFloatValue();}
  int index;juce::String name,label;float fallback;std::atomic<float> current{0};std::atomic<bool> dirty{false};
 };
 class Coordinator final : public juce::ChildProcessCoordinator {
 public:
  explicit Coordinator(SandboxedPlugin& o):owner(o){}
  ~Coordinator()override{killWorkerProcess();}
  void handleMessageFromWorker(const juce::MemoryBlock& m)override{owner.receive(m);}
  void handleConnectionLost()override{owner.dead=true;owner.replyReady.signal();}
 private:SandboxedPlugin& owner;
 };
 explicit SandboxedPlugin(const juce::PluginDescription& d):AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),description(d){}
 juce::String start(double rate,int block){
  sampleRate=rate>0?rate:48000;
  // A write to the pipe of a helper that has exited must fail, not terminate Pulse Studio (SIGPIPE).
  static const bool pipeSignalIgnored=[]{platform::ignoreBrokenPipeSignal();return true;}();juce::ignoreUnused(pipeSignalIgnored);
  static std::atomic<int> counter{0};
  const auto name="psbx"+juce::String::toHexString(juce::Random::getSystemRandom().nextInt())+"_"+juce::String(++counter); // <= 31 chars (macOS limit)
  if(!memory.create(name.toStdString(),sizeof(Shared))||!requestBell.create((name+"q").toStdString())||!responseBell.create((name+"r").toStdString()))return "Could not create shared audio memory for the sandbox.";
  shared=new(memory.data()) Shared();shared->magic=magicValue;
  coordinator=std::make_unique<Coordinator>(*this);
  if(!coordinator->launchWorkerProcess(juce::File::getSpecialLocation(juce::File::currentExecutableFile),processId,0,0))return "Could not start the plugin sandbox process.";
  juce::XmlElement x("Load");x.setAttribute("shm",name);x.setAttribute("rate",sampleRate);x.setAttribute("block",block);x.addChildElement(description.createXml().release());
  auto reply=call(x,20000);
  if(!reply)return crashed()?"The plugin stopped its sandbox process while loading.":"The plugin sandbox did not respond.";
  if(!reply->getBoolAttribute("ok"))return reply->getStringAttribute("error","The plugin failed to load in the sandbox.");
  instrument=description.isInstrument;
  if(instrument){if(!reply->getBoolAttribute("midi")||reply->getIntAttribute("outs")<1)return "This plugin does not accept MIDI or has no audio outputs.";}
  else if(reply->getIntAttribute("ins")!=2||reply->getIntAttribute("outs")!=2)return "Only stereo 2-in/2-out effects are supported";
  lastBeatMs=(juce::int64)juce::Time::getMillisecondCounter();lastBeat=shared->heartbeat.load();
  setLatencySamples(reply->getIntAttribute("latency"));editor=reply->getBoolAttribute("editor");
  if(auto* ps=reply->getChildByName("Params")){int i=0;for(auto* p:ps->getChildIterator()){auto proxy=std::make_unique<Proxy>(i++,p->getStringAttribute("name"),(float)p->getDoubleAttribute("value"),(float)p->getDoubleAttribute("default"),p->getStringAttribute("label"));proxies.add(proxy.get());addHostedParameter(std::move(proxy));}}
  return {};
 }
 // One control request at a time (message thread). Returns the reply or nullptr on timeout/crash.
 std::unique_ptr<juce::XmlElement> call(juce::XmlElement& x,int timeoutMs){
  if(!coordinator||crashed())return nullptr;const juce::ScopedLock l(callLock);
  const int id=++nextId;x.setAttribute("id",id);{const juce::ScopedLock r(replyLock);pending.reset();}replyReady.reset();
  if(!coordinator->sendMessageToWorker(pack(x)))return nullptr;
  const auto until=juce::Time::getMillisecondCounter()+(juce::uint32)timeoutMs;
  while(juce::Time::getMillisecondCounter()<until){replyReady.wait(50);const juce::ScopedLock r(replyLock);if(pending&&pending->getIntAttribute("id")==id)return std::move(pending);if(!checkAlive()&&shared->helperAlive.load())return nullptr;if(crashed())return nullptr;}
  return nullptr;
 }
 void receive(const juce::MemoryBlock& m){auto x=unpack(m);if(!x)return;{const juce::ScopedLock r(replyLock);pending=std::move(x);}replyReady.signal();}

 juce::PluginDescription description;std::unique_ptr<Coordinator> coordinator;SharedMemory memory;Shared* shared=nullptr;Doorbell requestBell,responseBell;
 struct History {   // input history for the latency-preserving fallback (audio thread only after construction)
  static constexpr int size=maxFrames+maxFallbackLatency+1;std::array<std::vector<float>,2> ring{{std::vector<float>((size_t)size,0.f),std::vector<float>((size_t)size,0.f)}};int cursor=0;
  void write(const juce::AudioBuffer<float>& b,int n)noexcept{for(int c=0;c<2;++c){const float* x=b.getReadPointer(c);auto& r=ring[(size_t)c];int w=cursor;for(int i=0;i<n;++i){r[(size_t)w]=x[i];if(++w==size)w=0;}}cursor=(cursor+n)%size;}
  void readDelayed(juce::AudioBuffer<float>& b,int n,int start,int latency)const noexcept{if(latency<=0)return;
   for(int c=0;c<2;++c){float* y=b.getWritePointer(c);const auto& r=ring[(size_t)c];int k=((start-latency)%size+size)%size;for(int i=0;i<n;++i){y[i]=r[(size_t)k];if(++k==size)k=0;}}}
 } history;
 std::atomic<std::uint32_t> fallbacks{0};
 bool instrument=false;double sampleRate=48000;std::uint32_t sequence=0;std::atomic<bool> dead{false},stall{false};int lateRun=0;std::atomic<std::uint32_t> lastBeat{0};std::atomic<juce::int64> lastBeatMs{0};std::atomic<std::uint32_t> late{0};std::atomic<float> lastWait{0.f};bool editor=false;
 juce::Array<Proxy*> proxies;juce::MemoryBlock lastState;
 juce::CriticalSection callLock,replyLock;std::unique_ptr<juce::XmlElement> pending;juce::WaitableEvent replyReady;int nextId=0;
};

}
