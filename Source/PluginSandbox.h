#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <csignal>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <sys/stat.h>
 #include <unistd.h>
 #include <ctime>
 #if JUCE_LINUX
  #include <linux/futex.h>
  #include <sys/syscall.h>
 #endif
#endif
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
inline constexpr int maxFrames=4096,maxParams=128,mailbox=64;
inline constexpr std::uint32_t magicValue=0x50534258u; // "PSBX"

struct Shared {
 std::atomic<std::uint32_t> magic{0},request{0},response{0},helperAlive{0},heartbeat{0}; // heartbeat: bumped every 20 ms by the helper
 std::atomic<std::int32_t> frames{0};
 std::atomic<std::uint32_t> paramCount{0};
 std::int32_t paramIndex[mailbox];float paramValue[mailbox];
 float audio[2][2][maxFrames]; // [request parity][channel][frame]: a late block never shares a buffer with the next one
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free,"shared counters must be lock-free");

// ---- Per-callback budget ----------------------------------------------------------------------
// The audio callback marks its deadline once; every sandboxed effect processed inside it waits only
// for the time that is left, so several slow helpers can never add up past the device deadline.
using Clock=std::chrono::steady_clock;
inline Clock::time_point& callbackDeadline()noexcept{thread_local Clock::time_point t{};return t;}
struct CallbackBudget {
 CallbackBudget(int frames,double rate)noexcept{if(frames>0&&rate>0)callbackDeadline()=Clock::now()+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(.7*frames/rate));}
 ~CallbackBudget(){callbackDeadline()={};}
 CallbackBudget(const CallbackBudget&)=delete;CallbackBudget& operator=(const CallbackBudget&)=delete;
};

// ---- Shared memory -------------------------------------------------------------------------
class SharedMemory {
public:
 ~SharedMemory(){close();}
 bool create(const juce::String& name,size_t bytes){return map(name,bytes,true);}
 bool open(const juce::String& name,size_t bytes){return map(name,bytes,false);}
 void* data()const{return ptr;}
 void close(){
#if JUCE_WINDOWS
  if(ptr)UnmapViewOfFile(ptr);if(handle)CloseHandle(handle);handle=nullptr;
#else
  if(ptr)munmap(ptr,size);if(fd>=0)::close(fd);fd=-1;if(owner&&key.isNotEmpty())shm_unlink(key.toRawUTF8());
#endif
  ptr=nullptr;owner=false;
 }
private:
 void* ptr=nullptr;size_t size=0;bool owner=false;juce::String key;
#if JUCE_WINDOWS
 HANDLE handle=nullptr;
 bool map(const juce::String& name,size_t bytes,bool make){
  close();key="Local\\"+name;size=bytes;
  handle=make?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,(DWORD)bytes,key.toWideCharPointer())
             :OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,key.toWideCharPointer());
  if(!handle)return false;ptr=MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,bytes);owner=make;return ptr!=nullptr;
 }
#else
 int fd=-1;
 bool map(const juce::String& name,size_t bytes,bool make){
  close();key="/"+name;size=bytes;
  fd=shm_open(key.toRawUTF8(),make?(O_CREAT|O_EXCL|O_RDWR):O_RDWR,0600);if(fd<0)return false;owner=make;
  if(make&&ftruncate(fd,(off_t)bytes)!=0){close();return false;}
  void* p=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(p==MAP_FAILED){close();return false;}
  ptr=p;return true;
 }
#endif
};

// ---- Cross-process wake-up ------------------------------------------------------------------
// Wakes a waiter blocked until `word` differs from the value it last saw.
class Doorbell {
public:
 bool create(const juce::String& name){return init(name,true);}
 bool open(const juce::String& name){return init(name,false);}
 ~Doorbell(){
#if JUCE_WINDOWS
  if(event)CloseHandle(event);
#endif
 }
 void ring(std::atomic<std::uint32_t>& word){
#if JUCE_LINUX
  syscall(SYS_futex,reinterpret_cast<std::uint32_t*>(&word),FUTEX_WAKE,1,nullptr,nullptr,0);
#elif JUCE_WINDOWS
  juce::ignoreUnused(word);SetEvent(event);
#else
  juce::ignoreUnused(word);
#endif
 }
 // Waits while word==seen, up to timeoutSec. Returns true once it differs.
 bool waitChange(std::atomic<std::uint32_t>& word,std::uint32_t seen,double timeoutSec){
  const auto start=std::chrono::steady_clock::now();
  auto left=[&]{return timeoutSec-std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
  for(int i=0;i<64;++i)if(word.load(std::memory_order_acquire)!=seen)return true;   // brief spin
  while(word.load(std::memory_order_acquire)==seen){
   const double remaining=left();if(remaining<=0)return false;
#if JUCE_LINUX
   timespec ts{(time_t)remaining,(long)((remaining-(double)(time_t)remaining)*1e9)};
   syscall(SYS_futex,reinterpret_cast<std::uint32_t*>(&word),FUTEX_WAIT,seen,&ts,nullptr,0);
#elif JUCE_WINDOWS
   WaitForSingleObject(event,(DWORD)std::max(1.0,std::ceil(remaining*1000.0)));
#else
   std::this_thread::sleep_for(std::chrono::microseconds(remaining>0.002?50:10));
#endif
  }
  return true;
 }
private:
#if JUCE_WINDOWS
 HANDLE event=nullptr;
 bool init(const juce::String& name,bool make){auto n=("Local\\"+name).toWideCharPointer();
  event=make?CreateEventW(nullptr,FALSE,FALSE,n):OpenEventW(EVENT_ALL_ACCESS|SYNCHRONIZE,FALSE,n);return event!=nullptr;}
#else
 bool init(const juce::String&,bool){return true;}
#endif
};

// ---- Control messages (XML in a MemoryBlock) -------------------------------------------------
inline juce::MemoryBlock pack(const juce::XmlElement& x){const auto s=x.toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());return {s.toRawUTF8(),s.getNumBytesAsUTF8()};}
inline std::unique_ptr<juce::XmlElement> unpack(const juce::MemoryBlock& m){return juce::parseXML(m.toString());}

// Built-in effect used by the regression tests (only inside the helper): stereo gain with test modes.
// fileOrIdentifier "gain" | "crash" (aborts in processBlock) | "hang" (stalls 1 s every block).
class TestSandboxEffect final : public juce::AudioPluginInstance {
public:
 explicit TestSandboxEffect(const juce::String& m):AudioPluginInstance(BusesProperties().withInput("In",juce::AudioChannelSet::stereo()).withOutput("Out",juce::AudioChannelSet::stereo())),mode(m){
  auto g=std::make_unique<GainParam>();gain=g.get();addHostedParameter(std::move(g));}
 const juce::String getName()const override{return "Sandbox test "+mode;}
 void prepareToPlay(double,int)override{}
 void releaseResources()override{}
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{
  if(mode=="crash")std::abort();
  if(mode=="hang")std::this_thread::sleep_for(std::chrono::seconds(1));
  b.applyGain(gain->getValue()*2.f);
 }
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
 void getStateInformation(juce::MemoryBlock& m)override{const float v=gain->getValue();m.replaceAll(&v,sizeof v);}
 void setStateInformation(const void* d,int n)override{if(n==(int)sizeof(float)){float v;std::memcpy(&v,d,sizeof v);gain->setValue(v);}}
 void fillInPluginDescription(juce::PluginDescription& d)const override{d.name=getName();d.pluginFormatName=formatName();d.fileOrIdentifier=mode;d.numInputChannels=2;d.numOutputChannels=2;}
 static juce::String formatName(){return "Pulse Sandbox Test";}
 static juce::PluginDescription description(const juce::String& mode){juce::PluginDescription d;d.name="Sandbox test "+mode;d.pluginFormatName=formatName();d.fileOrIdentifier=mode;d.numInputChannels=2;d.numOutputChannels=2;return d;}
private:
 struct GainParam final : HostedParameter {
  std::atomic<float> v{.25f};
  float getValue()const override{return v.load();}void setValue(float x)override{v.store(juce::jlimit(0.f,1.f,x));}
  float getDefaultValue()const override{return .25f;}juce::String getName(int m)const override{return juce::String("Gain").substring(0,m);}
  juce::String getLabel()const override{return {};}float getValueForText(const juce::String& t)const override{return t.getFloatValue();}
  juce::String getParameterID()const override{return "gain";}
 };
 juce::String mode;GainParam* gain=nullptr;
};

// ---- Helper process side ------------------------------------------------------------------
class Worker final : public juce::ChildProcessWorker, private juce::Thread {
public:
 Worker():juce::Thread("Pulse sandbox audio"){juce::addDefaultFormatsToManager(formats);}
 ~Worker()override{stopAudio();beating=false;if(beatThread.joinable())beatThread.join();}
 void handleConnectionLost()override{stopAudio();juce::MessageManager::callAsync([]{if(auto* app=juce::JUCEApplicationBase::getInstance())app->systemRequestedQuit();});}
 void handleMessageFromCoordinator(const juce::MemoryBlock& m)override{
  auto x=unpack(m);if(!x)return;const auto cmd=x->getTagName();
  juce::XmlElement reply("Reply");reply.setAttribute("id",x->getIntAttribute("id"));
  if(cmd=="Load")load(*x,reply);
  else if(cmd=="Prepare"){stopAudio();if(plugin){plugin->releaseResources();rate=x->getDoubleAttribute("rate",48000);block=x->getIntAttribute("block",512);plugin->prepareToPlay(rate,block);reply.setAttribute("latency",plugin->getLatencySamples());}startAudio();reply.setAttribute("ok",plugin!=nullptr);}
  else if(cmd=="GetState"){juce::MemoryBlock s;if(plugin){const juce::ScopedLock l(lock);plugin->getStateInformation(s);}reply.setAttribute("state",s.toBase64Encoding());reply.setAttribute("ok",plugin!=nullptr);}
  else if(cmd=="SetState"){juce::MemoryBlock s;bool ok=plugin&&s.fromBase64Encoding(x->getStringAttribute("state"));if(ok){const juce::ScopedLock l(lock);plugin->setStateInformation(s.getData(),(int)s.getSize());reply.setAttribute("latency",plugin->getLatencySamples());}reply.setAttribute("ok",ok);}
  else if(cmd=="Quit"){reply.setAttribute("ok",true);sendMessageToCoordinator(pack(reply));stopAudio();juce::MessageManager::callAsync([]{if(auto* app=juce::JUCEApplicationBase::getInstance())app->systemRequestedQuit();});return;}
  else if(cmd=="ShowEditor"){juce::MessageManager::callAsync([this]{showEditor();});reply.setAttribute("ok",plugin!=nullptr&&plugin->hasEditor());}
  else return;
  sendMessageToCoordinator(pack(reply));
 }
private:
 juce::AudioPluginFormatManager formats;std::unique_ptr<juce::AudioPluginInstance> plugin;SharedMemory memory;Shared* shared=nullptr;Doorbell requestBell,responseBell;
 double rate=48000;int block=512;juce::CriticalSection lock;std::unique_ptr<juce::DocumentWindow> editorWindow;
 std::atomic<bool> beating{false};std::thread beatThread;
 void startHeartbeat(){if(beating.exchange(true))return;beatThread=std::thread([this]{while(beating.load()){if(shared)shared->heartbeat.fetch_add(1,std::memory_order_relaxed);std::this_thread::sleep_for(std::chrono::milliseconds(20));}});}
 void load(const juce::XmlElement& x,juce::XmlElement& reply){
  juce::PluginDescription d;juce::String error;
  if(auto* dx=x.getChildByName("PLUGIN"))d.loadFromXml(*dx);
  rate=x.getDoubleAttribute("rate",48000);block=x.getIntAttribute("block",512);
  const auto name=x.getStringAttribute("shm");
  if(!memory.open(name,sizeof(Shared))||!requestBell.open(name+"q")||!responseBell.open(name+"r")){reply.setAttribute("error","Sandbox could not open shared audio memory.");return;}
  shared=static_cast<Shared*>(memory.data());
  if(d.pluginFormatName==TestSandboxEffect::formatName())plugin=std::make_unique<TestSandboxEffect>(d.fileOrIdentifier);
  else plugin=formats.createPluginInstance(d,rate,block,error);
  if(!plugin){reply.setAttribute("error",error.isEmpty()?juce::String("Plugin failed to load in the sandbox."):error);return;}
  plugin->enableAllBuses();plugin->prepareToPlay(rate,block);
  reply.setAttribute("ok",true);reply.setAttribute("name",plugin->getName());reply.setAttribute("latency",plugin->getLatencySamples());
  reply.setAttribute("ins",plugin->getTotalNumInputChannels());reply.setAttribute("outs",plugin->getTotalNumOutputChannels());reply.setAttribute("editor",plugin->hasEditor());
  auto* params=reply.createNewChildElement("Params");int count=0;
  for(auto* p:plugin->getParameters()){if(count>=maxParams)break;auto* px=params->createNewChildElement("P");px->setAttribute("name",p->getName(64));px->setAttribute("value",(double)p->getValue());px->setAttribute("default",(double)p->getDefaultValue());px->setAttribute("label",p->getLabel());++count;}
  shared->helperAlive.store(1,std::memory_order_release);startHeartbeat();startAudio();
 }
 void startAudio(){if(shared&&plugin&&!isThreadRunning()&&!startRealtimeThread(juce::Thread::RealtimeOptions{}.withPriority(9)))startThread(juce::Thread::Priority::highest);} // realtime may need privileges
 void stopAudio(){signalThreadShouldExit();if(shared)responseBell.ring(shared->request);stopThread(2000);}
 void run()override{
  std::uint32_t seen=shared->request.load(std::memory_order_acquire);
  juce::MidiBuffer midi;
  while(!threadShouldExit()){
   if(!requestBell.waitChange(shared->request,seen,.1))continue;
   const std::uint32_t req=shared->request.load(std::memory_order_acquire);seen=req;
   const int n=juce::jlimit(0,maxFrames,(int)shared->frames.load(std::memory_order_relaxed));
   {const juce::ScopedLock l(lock);
    const auto pc=std::min<std::uint32_t>(shared->paramCount.load(std::memory_order_acquire),(std::uint32_t)mailbox);
    auto& params=plugin->getParameters();
    for(std::uint32_t i=0;i<pc;++i){const int idx=shared->paramIndex[i];if(juce::isPositiveAndBelow(idx,params.size()))params[idx]->setValue(juce::jlimit(0.f,1.f,shared->paramValue[i]));}
    auto& slot=shared->audio[req&1u];float* ch[]={slot[0],slot[1]};juce::AudioBuffer<float> b(ch,2,n);midi.clear();
    try{plugin->processBlock(b,midi);}catch(...){}}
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
 // The helper is dead if its heartbeat has not moved for 0.5 s since it was last seen moving.
 // Called after a late block and during control calls (cheap: two atomic loads).
 bool checkAlive()noexcept{
  if(crashed()||!shared)return false;const auto beat=shared->heartbeat.load(std::memory_order_relaxed);const auto now=(juce::int64)juce::Time::getMillisecondCounter();
  if(beat!=lastBeat.load(std::memory_order_relaxed)){lastBeat.store(beat,std::memory_order_relaxed);lastBeatMs.store(now,std::memory_order_relaxed);return true;}
  if(now-lastBeatMs.load(std::memory_order_relaxed)>500){dead=true;return false;}
  return true;
 }
 std::uint32_t lateBlocks()const noexcept{return late.load(std::memory_order_relaxed);}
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
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)override{
  const int n=buffer.getNumSamples();
  if(crashed()||!shared||n>maxFrames||buffer.getNumChannels()<2)return;          // dry pass-through
  double budget=.5*n/sampleRate;
  if(const auto deadline=callbackDeadline();deadline!=Clock::time_point{}){
   const double left=std::chrono::duration<double>(deadline-Clock::now()).count();
   if(left<=0){late.fetch_add(1,std::memory_order_relaxed);return;}              // callback budget used up: pass through, don't wait
   budget=std::min(budget,left);
  }
  std::uint32_t count=0;for(auto* p:proxies)if(p->dirty.exchange(false,std::memory_order_acq_rel)&&count<(std::uint32_t)mailbox){shared->paramIndex[count]=p->index;shared->paramValue[count]=p->current.load(std::memory_order_relaxed);++count;}
  shared->paramCount.store(count,std::memory_order_release);
  const std::uint32_t req=++sequence;auto& slot=shared->audio[req&1u];
  for(int c=0;c<2;++c)std::memcpy(slot[c],buffer.getReadPointer(c),sizeof(float)*(size_t)n);
  shared->frames.store(n,std::memory_order_relaxed);shared->request.store(req,std::memory_order_release);requestBell.ring(shared->request);
  std::uint32_t got=shared->response.load(std::memory_order_acquire);
  while(got!=req){if(!responseBell.waitChange(shared->response,got,budget)||crashed())break;got=shared->response.load(std::memory_order_acquire);}
  if(got!=req){late.fetch_add(1,std::memory_order_relaxed);checkAlive();for(std::uint32_t i=0;i<count;++i)if(auto* p=proxies[shared->paramIndex[i]])p->dirty=true;return;}   // late: keep dry, resend parameters
  for(int c=0;c<2;++c)std::memcpy(buffer.getWritePointer(c),slot[c],sizeof(float)*(size_t)n);
 }
 double getTailLengthSeconds()const override{return 0;}
 bool acceptsMidi()const override{return false;}
 bool producesMidi()const override{return false;}
 bool hasEditor()const override{return false;}               // the editor opens in the helper (showEditorWindow)
 juce::AudioProcessorEditor* createEditor()override{return nullptr;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return "Default";}
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock& m)override{
  juce::XmlElement x("GetState");if(auto r=call(x,5000);r&&r->getBoolAttribute("ok"))lastState.fromBase64Encoding(r->getStringAttribute("state"));m=lastState;}
 void setStateInformation(const void* d,int n)override{
  lastState.replaceAll(d,(size_t)std::max(0,n));juce::XmlElement x("SetState");x.setAttribute("state",lastState.toBase64Encoding());
  if(auto r=call(x,5000))setLatencySamples(r->getIntAttribute("latency",getLatencySamples()));}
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
#if !JUCE_WINDOWS
  // A write to the pipe of a helper that has exited must fail, not terminate Pulse Studio (SIGPIPE).
  static const bool pipeSignalIgnored=[]{::signal(SIGPIPE,SIG_IGN);return true;}();juce::ignoreUnused(pipeSignalIgnored);
#endif
  static std::atomic<int> counter{0};
  const auto name="psbx"+juce::String::toHexString(juce::Random::getSystemRandom().nextInt())+"_"+juce::String(++counter); // <= 31 chars (macOS limit)
  if(!memory.create(name,sizeof(Shared))||!requestBell.create(name+"q")||!responseBell.create(name+"r"))return "Could not create shared audio memory for the sandbox.";
  shared=new(memory.data()) Shared();shared->magic=magicValue;
  coordinator=std::make_unique<Coordinator>(*this);
  if(!coordinator->launchWorkerProcess(juce::File::getSpecialLocation(juce::File::currentExecutableFile),processId,0,0))return "Could not start the plugin sandbox process.";
  juce::XmlElement x("Load");x.setAttribute("shm",name);x.setAttribute("rate",sampleRate);x.setAttribute("block",block);x.addChildElement(description.createXml().release());
  auto reply=call(x,20000);
  if(!reply)return crashed()?"The plugin stopped its sandbox process while loading.":"The plugin sandbox did not respond.";
  if(!reply->getBoolAttribute("ok"))return reply->getStringAttribute("error","The plugin failed to load in the sandbox.");
  if(reply->getIntAttribute("ins")!=2||reply->getIntAttribute("outs")!=2)return "Only stereo 2-in/2-out effects are supported";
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
 double sampleRate=48000;std::uint32_t sequence=0;std::atomic<bool> dead{false};std::atomic<std::uint32_t> lastBeat{0};std::atomic<juce::int64> lastBeatMs{0};std::atomic<std::uint32_t> late{0};bool editor=false;
 juce::Array<Proxy*> proxies;juce::MemoryBlock lastState;
 juce::CriticalSection callLock,replyLock;std::unique_ptr<juce::XmlElement> pending;juce::WaitableEvent replyReady;int nextId=0;
};

}
