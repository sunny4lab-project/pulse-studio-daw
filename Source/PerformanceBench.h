#pragma once
#include "AudioEngine.h"
#include "ConsolidatedTests.h"
#include "PluginSandbox.h"
#include <chrono>
#include <vector>
#include "Platform.h"
#include "AutoMixEngine.h"
#include "ProMix.h"
#include <thread>
#include <functional>
#include <atomic>
#include <fstream>
#if JUCE_LINUX || JUCE_MAC
#include <sys/resource.h>
#endif
// PERF-01 baseline: repeatable, device-free measurement of the real audio callback under a
// sustained live-mix load. A synthetic device prepares the engine exactly as a hardware start
// would; the callback is then driven back-to-back (not paced) and every call is timed against
// its buffer deadline. Process memory is sampled after warm-up and at the end to expose growth.
// Run:  "Pulse Studio" --benchmark [--seconds=60] [--channels=32] [--block=256] [--rate=48000]
//                       [--plugins=1] [--gate] [--ai] [--paced] [--broadcast-mix]   (report: PulseStudio-benchmark.json)
// --ai runs the AI Auto Mix engines for FOH, Broadcast and both bus sets on a 15 Hz side thread with
//      live, non-unity offsets, exactly as the host does (same workload otherwise).
//      Since Phase 5 it also runs the ProMix analysis and quality assessment for Main and Broadcast
//      (15 Hz, three times the console's analysis rate) and services the one-channel FFT capture.
// --paced waits for each buffer deadline like a device would, so CPU figures are per real second.
// PH2-01 diagnostics:
// --realtime  runs the callback loop on a realtime-priority thread, as an audio driver does
//             (the default loop runs on the message thread at normal priority). The report says
//             whether the OS granted realtime priority. Implies --paced: a realtime thread that
//             never sleeps is throttled by the OS (Linux reserves 5% of every second for other
//             tasks, giving a ~50 ms stall once per second), which a driver callback never hits.
// --probe     adds an OS scheduling probe: a thread at the same priority that sleeps 1 ms at a time
//             and records how late it wakes. Over-deadline callbacks that overlap a probe stall
//             point at the OS/driver (DPC, power management, preemption), not at Pulse Studio's DSP.
// --raw=FILE  writes every measured callback (start offset and duration, microseconds) as CSV.
// Results describe compute cost on this machine; they are not a substitute for the hardware
// acceptance protocol (driver behaviour, real plugins, physical dropouts).
namespace pulse::bench {

struct Config {int channels=32,block=256,pluginsPerChannel=0,monitors=0;double rate=48000,seconds=60;bool gate=false,sandbox=false,ai=false,paced=false,realtime=false,probe=false,broadcastMix=false,profile=false,arrangement=false,arrangementOnly=false;juce::String rawFile;}; // sandbox: plugins run in helper processes
struct Result {
 Config config;long long callbacks=0;double wallSeconds=0,audioSeconds=0;
 double p50=0,p95=0,p99=0,p999=0,max=0,mean=0;  // percent of the buffer deadline
 long long overBudget=0,overHalf=0; unsigned linkedMisses=0;
 double cpuSeconds=0;                           // process user+system time during the run
 long long rssWarmKb=-1,rssEndKb=-1,rssPeakKb=-1;
 bool outputFinite=true;
 long long voluntarySwitches=-1,involuntarySwitches=-1;   // context switches of the whole process during the run
 long long worstIndex=-1;double worstAtSeconds=0;          // where the slowest callback happened
 std::vector<double> overDeadlineAt;                       // audio time (s) of each callback over the deadline (first 20)
 double systemCpuPercent=-1;                               // all cores, whole machine, during the run (Linux /proc/stat)
 long long aiTicks=0;double aiTickMeanUs=0,aiTickMaxUs=0;  // --ai side thread
 juce::String thread="message";                 // message | realtime | high (realtime refused)
 long long probeWakes=0,probeLate1ms=0,probeLate5ms=0;double probeMaxLateUs=0;   // --probe
 // --profile (P3A-10): per-stage callback profile (StageProfile.h)
 std::array<double,prof::stageCount> stageMeanUs{},stageMaxUs{},stageMissMeanUs{},worstStageUs{};std::array<long long,prof::stageCount> dominantOnMiss{};
 long long profiledBlocks=0,profiledMisses=0,missWithSandboxWait=0;double sandboxWaitMeanUs=0,sandboxWaitMaxUs=0,sandboxWaitMissMeanUs=0,worstUs=0,worstSandboxUs=0;
 long long overDeadlineWithStall=0;             // over-deadline callbacks overlapping a probe stall >= 1 ms
 long long sandboxLateBlocks=0;                 // sandboxed effects that answered too late (dry blocks)
 juce::StringArray failures;                    // filled only for --gate
 // Phase 2: the engine's own deadline classification (CallbackDeadline) for the measured callbacks.
 long long missCpuBound=0,missPreempted=0,missMixed=0,missCpuUnknown=0,missWithAllocation=0,blocksWithAllocation=0,lateStarts=0;double maxCpuUs=0;
 long long gatedBlocks=0,gateWaits=0;
};
// Runs a function on its own juce::Thread (realtime if the OS allows it) and waits for it.
struct FnThread final : juce::Thread {
 std::function<void()> fn;explicit FnThread(const juce::String& n,std::function<void()> f):juce::Thread(n),fn(std::move(f)){}
 void run()override{fn();}
 // Returns "realtime" or "high" (fallback when realtime priority is refused).
 juce::String launch(bool realtime){if(realtime&&startRealtimeThread(juce::Thread::RealtimeOptions{}.withPriority(9)))return "realtime";startThread(juce::Thread::Priority::highest);return "high";}
};

inline void switches(long long& vol,long long& invol){
#if JUCE_LINUX || JUCE_MAC
 rusage u{};if(getrusage(RUSAGE_SELF,&u)==0){vol=u.ru_nvcsw;invol=u.ru_nivcsw;return;}
#endif
 vol=invol=-1;}
inline bool systemTicks(unsigned long long& busy,unsigned long long& total){std::ifstream f("/proc/stat");std::string cpu;unsigned long long v[10]{};
 if(!(f>>cpu)||cpu!="cpu")return false;for(auto& x:v)f>>x;total=0;for(auto x:v)total+=x;busy=total-v[3]-v[4];return true;}
using platform::residentKb;using platform::peakResidentKb;using platform::processCpuSeconds;

// Minimal device so Engine::audioDeviceAboutToStart prepares everything as for real hardware.
class SyntheticDevice final : public juce::AudioIODevice {
 double rate;int block,ins,outs;
public:
 SyntheticDevice(double r,int b,int in,int out):AudioIODevice("Benchmark","Synthetic"),rate(r),block(b),ins(in),outs(out){}
 juce::StringArray getOutputChannelNames()override{juce::StringArray s;for(int i=0;i<outs;++i)s.add("Out "+juce::String(i+1));return s;}
 juce::StringArray getInputChannelNames()override{juce::StringArray s;for(int i=0;i<ins;++i)s.add("In "+juce::String(i+1));return s;}
 juce::Array<double> getAvailableSampleRates()override{return {rate};}
 juce::Array<int> getAvailableBufferSizes()override{return {block};}
 int getDefaultBufferSize()override{return block;}
 juce::String open(const juce::BigInteger&,const juce::BigInteger&,double,int)override{return {};}
 void close()override{}
 bool isOpen()override{return true;}
 void start(juce::AudioIODeviceCallback*)override{}
 void stop()override{}
 bool isPlaying()override{return true;}
 juce::String getLastError()override{return {};}
 int getCurrentBufferSizeSamples()override{return block;}
 double getCurrentSampleRate()override{return rate;}
 int getCurrentBitDepth()override{return 32;}
 juce::BigInteger getActiveOutputChannels()const override{juce::BigInteger b;b.setRange(0,outs,true);return b;}
 juce::BigInteger getActiveInputChannels()const override{juce::BigInteger b;b.setRange(0,ins,true);return b;}
 int getOutputLatencyInSamples()override{return 0;}
 int getInputLatencyInSamples()override{return 0;}
};

inline double percentile(std::vector<double>& v,double q){
 if(v.empty())return 0;const auto k=(size_t)std::min<double>((double)v.size()-1,std::floor(q*(double)(v.size()-1)+.5));
 std::nth_element(v.begin(),v.begin()+(long)k,v.end());return v[k];
}

inline Result run(const Config& requested){
 Result r;auto c=requested;
 c.channels=juce::jlimit(1,128,c.channels);c.block=juce::jlimit(8,4096,c.block);c.monitors=juce::jlimit(0,pulse::iem::maxMixes,c.monitors);   /* Phase 2: no artificial 32-sample floor; 16 is measurable */c.rate=juce::jlimit(22050.0,192000.0,c.rate);
 c.seconds=juce::jlimit(1.0,3600.0,c.seconds);c.pluginsPerChannel=juce::jlimit(0,4,c.pluginsPerChannel);r.config=c;
 const int ins=c.channels,outs=2*(B+3)+2*c.monitors;
 Engine e;std::vector<int> sources;for(int i=0;i<c.channels;++i)sources.push_back(i);
 if(!e.addChannels(sources)){r.failures.add("Could not allocate channels");return r;}
 // Live-mix workload: every channel active with filter, EQ, dynamics and a bus; sends, limiter and analysis on.
 for(int i=0;i<c.channels;++i){auto& ch=e.ch[i];ch.gain=.4f;ch.mute=false;ch.pan=(float)((i%7)-3)/3.f;ch.hp=80.f;ch.ratio=3.f;ch.threshold=-24.f;
  ch.bus=i%B;ch.eqGain[1]=3.f;ch.eqGain[6]=-2.f;ch.deessThreshold=-30.f;
  for(int k=0;k<c.pluginsPerChannel;++k){
   if(c.sandbox){juce::String err;auto p=sandbox::SandboxedPlugin::create(sandbox::TestSandboxEffect::description("gain"),c.rate,c.block,err);if(!p){r.failures.add("Sandbox: "+err);return r;}e.channelInserts[i].slots[(size_t)k].plugin=std::move(p);}
   else e.channelInserts[i].slots[(size_t)k].plugin=std::make_unique<TestDelayEffect>(0,1.f);}}
 for(int b=0;b<B;++b){e.sends.reverbSend[b]=.2f;e.sends.delaySend[b]=.1f;}
 e.sends.enabled=true;e.limiterEnabled=true;e.analyzeMix=true;e.master=.8f;
 // --broadcast-mix (Phase 1 corrective): the Broadcast mixer carries every channel from its own dry input to the Broadcast
 // Master on outputs 3/4, so both mixers are fully loaded (by default the counterparts follow Main at zero level).
 if(c.broadcastMix){for(int i=0;i<c.channels;++i){auto& ch=e.ch[i];ch.broadcastSource=i;ch.broadcastGain=.25f;ch.broadcastMute=false;ch.broadcastBus=i%B;}e.broadcastPair=1;}
 // --monitors=N (Phase 2): N musician monitor mixes (channel tap, pre-fader), every channel sending, on the pairs after
 // the bench's own outputs. Assigned directly: the synthetic device is not opened through the device manager.
 for(int m=0;m<c.monitors;++m){const int k=e.addMonitorMix("IEM "+juce::String(m+1));if(k<0)break;e.iem[(size_t)k].pair=B+3+m;
  for(int i=0;i<c.channels;++i){e.ch[i].iemSend[(size_t)k]=.3f+.05f*(float)(i%5);e.ch[i].iemPan[(size_t)k]=(float)((i%5)-2)/2.f;}}
 // --arrangement (Phase 4A): every channel also plays an Arrangement clip through its own strip (a linked production
 // track, docs/PHASE4A_TRACKS.md). --arrangement-only: the same clips on Arrangement-only tracks, the Phase 3 path that
 // is mixed after the channels. The clips are a 10 s tone, one after another for the whole run.
 if(c.arrangement||c.arrangementOnly){
  const auto clipFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pulse-bench-arrangement.wav");
  if(!clipFile.existsAsFile()){juce::WavAudioFormat wav;std::unique_ptr<juce::OutputStream> os(clipFile.createOutputStream());std::unique_ptr<juce::AudioFormatWriter> w(os?wav.createWriterFor(os.get(),48000,2,24,{},0):nullptr);
   if(!w){r.failures.add("Could not write the arrangement clip");return r;}os.release();juce::AudioBuffer<float> tone(2,480000);
   for(int s=0;s<tone.getNumSamples();++s){const float v=.1f*(float)std::sin(6.283185307179586*220.0*s/48000.0);tone.setSample(0,s,v);tone.setSample(1,s,v);}w->writeFromAudioSampleBuffer(tone,0,tone.getNumSamples());}
  pulse::TimelineSession s;const int clips=(int)std::ceil((c.seconds+20.0)/10.0);
  for(int i=0;i<c.channels;++i){pulse::TimelineTrack t;t.name="Track "+juce::String(i+1);if(c.arrangement)t.channelUid=e.ch[i].uid;
   for(int k=0;k<clips;++k){pulse::AudioClip a;a.file=clipFile;a.start=(pulse::Frame)k*480000;a.length=480000;t.clips.push_back(a);}s.tracks.push_back(std::move(t));}
  if(const auto err=e.setTimeline(std::move(s),0);err.isNotEmpty()){r.failures.add("Arrangement: "+err);return r;}}
 SyntheticDevice device(c.rate,c.block,ins,outs);e.audioDeviceAboutToStart(&device);e.enabled=true;e.stageProfile.enabled=c.profile;
 if(e.timeline&&e.timeline->getTotalLength()>0){e.transport.setPosition(0);std::this_thread::sleep_for(std::chrono::milliseconds(300));e.transport.start();}
 // --ai: the host's work on a side thread (meters -> engines -> gain atomics), never on the audio thread.
 std::atomic<bool> aiRun{c.ai};std::thread aiThread;std::atomic<long long> aiTicks{0};std::atomic<double> aiSumUs{0},aiMaxUs{0};
 if(c.ai)aiThread=std::thread([&]{using namespace pulse::aimix;
  Engine foh,bc,fohBus,bcBus;for(auto* en:{&foh,&bc}){en->resize(c.channels);en->start(Mode::Live);}for(auto* en:{&fohBus,&bcBus}){en->resize(B);en->start(Mode::Live);}
  std::vector<ChannelInput> ci((size_t)c.channels),bi((size_t)B);for(int i=0;i<c.channels;++i){ci[(size_t)i].name="CH "+std::to_string(i+1);ci[(size_t)i].role=i%7+1;}
  for(int b=0;b<B;++b){bi[(size_t)b].name="Bus "+std::to_string(b+1);}
  // Phase 5 (ProMix.h) work for both mixes at the full 15 Hz (the console analyses at 5 Hz), with the
  // one-channel FFT capture serviced here as ProMixHost does.
  std::vector<pulse::promix::Tracker> trackers((size_t)c.channels);std::vector<pulse::promix::ChannelView> views((size_t)c.channels);
  pulse::spectrum::Analyzer fft;pulse::spectrum::Scheduler spectra;std::vector<bool> activeCh((size_t)c.channels,true);double captureAt=0;
  const auto start=std::chrono::steady_clock::now();auto next=start;double tick=0;
  while(aiRun.load()){next+=std::chrono::microseconds(66667);std::this_thread::sleep_until(next);
   const auto t0=std::chrono::steady_clock::now();tick=std::chrono::duration<double>(t0-start).count();
   for(int i=0;i<c.channels;++i){auto& in=ci[(size_t)i];const float pk=e.ch[i].peak.load();in.peakDb=juce::Decibels::gainToDecibels(pk,-120.f);in.levelDb=in.peakDb-3.f;in.faderDb=juce::Decibels::gainToDecibels(e.ch[i].gain.load(),-120.f);}
   for(int b=0;b<B;++b){auto& in=bi[(size_t)b];in.peakDb=juce::Decibels::gainToDecibels(e.busPeak[(size_t)b].load(),-120.f);in.levelDb=in.peakDb-3.f;}
   MixInput mix;mix.now=tick;mix.shortLufs=e.shortLufs.load();mix.integratedLufs=e.integratedLufs.load();mix.truePeakDb=juce::Decibels::gainToDecibels(e.estimatedTruePeak.load(),-100.f);
   fohBus.step(bi,mix,1.0/15);bcBus.step(bi,mix,1.0/15);foh.step(ci,mix,1.0/15);bc.step(ci,mix,1.0/15);
   {using namespace pulse::promix;auto& cap=e.channelCapture;
    if(const int ch=cap.ready_channel();ch>=0){auto res=fft.analyze(cap.data(),pulse::spectrum::fftSize,c.rate);res.time=tick;spectra.store(ch,res);cap.release();}
    else if(cap.busy()&&tick-captureAt>.5)cap.cancel();
    if(!cap.busy()&&cap.ready_channel()<0){if(const int nx=spectra.next(activeCh,tick);nx>=0&&cap.request(nx))captureAt=tick;}
    for(int i=0;i<c.channels;++i){Bands bands{};bool fine=false;if(const auto* r=spectra.get(i,tick)){for(int k=0;k<bandCount;++k)bands[(size_t)k]=r->power[(size_t)k];fine=true;}else bands=fromThreeBands(1e-4f,1e-4f,1e-4f);
     trackers[(size_t)i].push(ci[(size_t)i].peakDb,bands,fine);views[(size_t)i].name=ci[(size_t)i].name;views[(size_t)i].features=trackers[(size_t)i].features(i%7+1,ci[(size_t)i].faderDb,false);}
    for(int m=0;m<2;++m){auto a=analyse(views,m?5:0,Limits{});MixMeters mm;mm.shortLufs=mix.shortLufs;mm.integratedLufs=mix.integratedLufs;mm.truePeakDb=mix.truePeakDb;(void)assess(views,a,mm,m?5:0);}}
   // Non-unity offsets on every channel and bus (at least +-1 dB) so the gain path is never the unity shortcut.
   for(int i=0;i<c.channels;++i){const float o=foh.states()[(size_t)i].offsetDb+foh.states()[(size_t)i].commonDb;e.ch[i].aiGain=juce::Decibels::decibelsToGain(o!=0?o:(i&1?1.f:-1.f));e.ch[i].aiState=1;
    const float ob=bc.states()[(size_t)i].offsetDb+bc.states()[(size_t)i].commonDb;e.ch[i].aiBroadcastGain=juce::Decibels::decibelsToGain(ob!=0?ob:(i&1?-1.f:1.f));}
   for(int b=0;b<B;++b){e.busAiGain[(size_t)b]=juce::Decibels::decibelsToGain(fohBus.states()[(size_t)b].offsetDb!=0?fohBus.states()[(size_t)b].offsetDb:-.5f);e.broadcastBusAiGain[(size_t)b]=juce::Decibels::decibelsToGain(bcBus.states()[(size_t)b].offsetDb!=0?bcBus.states()[(size_t)b].offsetDb:.5f);}
   const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t0).count();aiTicks++;aiSumUs=aiSumUs.load()+us;if(us>aiMaxUs.load())aiMaxUs=us;}});
 // Input: a different tone and noise mix per channel so dynamics and analysis do real work.
 juce::AudioBuffer<float> input(ins,c.block),output(outs,c.block);juce::Random random(1234);
 std::vector<const float*> in((size_t)ins);std::vector<float*> out((size_t)outs);
 for(int i=0;i<ins;++i)in[(size_t)i]=input.getReadPointer(i);for(int o=0;o<outs;++o)out[(size_t)o]=output.getWritePointer(o);
 const long long total=(long long)std::ceil(c.seconds*c.rate/c.block),warm=std::max<long long>(50,total/50);
 std::vector<double> times;times.reserve((size_t)total);
 const double budget=c.block/c.rate;long long phase=0;
 auto fillInput=[&]{for(int i=0;i<ins;++i){auto* p=input.getWritePointer(i);const double f=55.0*std::pow(1.12,i%24);
  for(int s=0;s<c.block;++s)p[s]=.25f*(float)std::sin(6.283185307179586*f*(double)(phase+s)/c.rate)+.05f*(random.nextFloat()*2.f-1.f);}phase+=c.block;};
 std::vector<double> starts;starts.reserve((size_t)total);              // start of each measured callback, s after wall0
 double cpu0=0;std::chrono::steady_clock::time_point wall0;long long v0=0,i0=0;unsigned long long sb0=0,st0=0;bool sys=false;
 std::atomic<bool> measuring{false},probeRun{c.probe};
 auto lateBefore=[&]{long long n=0;for(auto& rack:e.channelInserts)for(auto& slot:rack.slots)if(auto* p=dynamic_cast<sandbox::SandboxedPlugin*>(slot.plugin.get()))n+=p->lateBlocks();return n;};
 long long sandboxLate0=0;
 auto measure=[&]{
  for(long long k=0;k<warm;++k){fillInput();e.audioDeviceIOCallbackWithContext(in.data(),ins,out.data(),outs,c.block,{});}
  if(e.linkedReader)e.linkedReader->misses=0;
  e.callbackDeadline.reset();e.stageProfile.reset();e.gatedBlocks=0;e.gateWaits=0;r.rssWarmKb=residentKb();cpu0=processCpuSeconds();sandboxLate0=lateBefore();wall0=std::chrono::steady_clock::now();measuring=true;
  switches(v0,i0);sys=systemTicks(sb0,st0);
  for(long long k=0;k<total;++k){
   fillInput();
   if(c.paced)std::this_thread::sleep_until(wall0+std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>((double)k*c.block/c.rate)));
   const auto t0=std::chrono::steady_clock::now();
   e.audioDeviceIOCallbackWithContext(in.data(),ins,out.data(),outs,c.block,{});
   const auto t1=std::chrono::steady_clock::now();
   starts.push_back(std::chrono::duration<double>(t0-wall0).count());times.push_back(std::chrono::duration<double>(t1-t0).count());
   if((k&255)==0)for(int o=0;o<2;++o)if(!std::isfinite(output.getSample(o,0)))r.outputFinite=false;
  }
  if(e.linkedReader)r.linkedMisses=e.linkedReader->misses.load();
  r.wallSeconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-wall0).count();measuring=false;
 };
 // --probe: 1 ms sleeps on a thread of the same priority; a late wake-up is a stall the OS imposed.
 std::vector<std::pair<double,double>> stalls;                         // (start s after wall0, length s) for wakes >= 1 ms late
 std::unique_ptr<FnThread> probe;
 if(c.probe){probe=std::make_unique<FnThread>("PH2-01 probe",[&]{
   while(probeRun.load()){const auto a=std::chrono::steady_clock::now();std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if(!measuring.load())continue;
    const auto b=std::chrono::steady_clock::now();const double late=std::chrono::duration<double>(b-a).count()-0.001;
    ++r.probeWakes;if(late*1e6>r.probeMaxLateUs)r.probeMaxLateUs=late*1e6;
    if(late>=0.001){++r.probeLate1ms;if(late>=0.005)++r.probeLate5ms;if(stalls.size()<100000)stalls.push_back({std::chrono::duration<double>(a-wall0).count(),late+0.001});}}});
  probe->launch(c.realtime);}
 if(c.realtime){FnThread loop("PH2-01 callback loop",measure);r.thread=loop.launch(true);while(loop.isThreadRunning())juce::Thread::sleep(20);loop.stopThread(1000);}
 else measure();
 probeRun=false;if(probe)probe->stopThread(2000);
 r.sandboxLateBlocks=lateBefore()-sandboxLate0;
 {long long v1,i1;switches(v1,i1);if(v0>=0&&v1>=0){r.voluntarySwitches=v1-v0;r.involuntarySwitches=i1-i0;}unsigned long long sb1,st1;if(sys&&systemTicks(sb1,st1)&&st1>st0)r.systemCpuPercent=100.0*(double)(sb1-sb0)/(double)(st1-st0);}
 aiRun=false;if(aiThread.joinable())aiThread.join();r.aiTicks=aiTicks.load();r.aiTickMeanUs=r.aiTicks>0?aiSumUs.load()/(double)r.aiTicks:0;r.aiTickMaxUs=aiMaxUs.load();
 r.cpuSeconds=processCpuSeconds()-cpu0;r.rssEndKb=residentKb();r.rssPeakKb=peakResidentKb();
 {auto& d=e.callbackDeadline;r.missCpuBound=d.missCpuBound.load();r.missPreempted=d.missPreempted.load();r.missMixed=d.missMixed.load();r.missCpuUnknown=d.missCpuUnknown.load();
  r.missWithAllocation=d.missWithAllocation.load();r.blocksWithAllocation=(long long)d.blocksWithAllocation.load();r.lateStarts=d.lateStarts.load();r.maxCpuUs=d.maxCpuMicros.load();
  r.gatedBlocks=(long long)e.gatedBlocks.load();r.gateWaits=(long long)e.gateWaits.load();}
 if(c.profile){auto& p=e.stageProfile;const double blocks=(double)std::max<std::uint64_t>(1,p.blocks.load()),misses=(double)std::max<std::uint64_t>(1,p.misses.load());
  r.profiledBlocks=(long long)p.blocks.load();r.profiledMisses=(long long)p.misses.load();r.missWithSandboxWait=p.missWithSandboxWait.load();
  for(int k=0;k<prof::stageCount;++k){r.stageMeanUs[(size_t)k]=(double)p.sumNs[(size_t)k].load()/blocks/1000.0;r.stageMaxUs[(size_t)k]=(double)p.maxNs[(size_t)k].load()/1000.0;
   r.stageMissMeanUs[(size_t)k]=(double)p.missSumNs[(size_t)k].load()/misses/1000.0;r.dominantOnMiss[(size_t)k]=p.dominantOnMiss[(size_t)k].load();r.worstStageUs[(size_t)k]=(double)p.worstStageNs[(size_t)k].load()/1000.0;}
  r.sandboxWaitMeanUs=(double)p.sandboxSumNs.load()/blocks/1000.0;r.sandboxWaitMaxUs=(double)p.sandboxMaxNs.load()/1000.0;r.sandboxWaitMissMeanUs=(double)p.sandboxOnMissNs.load()/misses/1000.0;
  r.worstUs=(double)p.worstNs.load()/1000.0;r.worstSandboxUs=(double)p.worstSandboxNs.load()/1000.0;e.stageProfile.enabled=false;}
 e.audioDeviceStopped();
 r.callbacks=total;r.audioSeconds=total*budget;
 double sum=0;for(size_t k=0;k<times.size();++k){const double t=times[k];sum+=t;if(t>budget){++r.overBudget;if(r.overDeadlineAt.size()<20)r.overDeadlineAt.push_back((double)k*budget);
   for(auto& st:stalls)if(st.first<starts[k]+t&&st.first+st.second>starts[k]){++r.overDeadlineWithStall;break;}}if(t>budget*.5)++r.overHalf;}
 if(c.rawFile.isNotEmpty()){juce::String csv="index,start_us,duration_us,percent_of_deadline\n";for(size_t k=0;k<times.size();++k)csv<<(juce::int64)k<<","<<juce::String(starts[k]*1e6,1)<<","<<juce::String(times[k]*1e6,1)<<","<<juce::String(times[k]/budget*100,2)<<"\n";
  if(c.probe){csv<<"\nstall_start_us,stall_length_us\n";for(auto& st:stalls)csv<<juce::String(st.first*1e6,1)<<","<<juce::String(st.second*1e6,1)<<"\n";}
  juce::File::getCurrentWorkingDirectory().getChildFile(c.rawFile).replaceWithText(csv);}
 r.worstIndex=(long long)(std::max_element(times.begin(),times.end())-times.begin());r.worstAtSeconds=(double)r.worstIndex*budget;
 auto pct=[&](double t){return t/budget*100.0;};
 r.mean=pct(sum/(double)times.size());r.max=pct(*std::max_element(times.begin(),times.end()));
 r.p50=pct(percentile(times,.5));r.p95=pct(percentile(times,.95));r.p99=pct(percentile(times,.99));r.p999=pct(percentile(times,.999));
 if(c.gate){
  if(r.linkedMisses)r.failures.add("Linked read-ahead underrun");
  if(r.p99>50)r.failures.add("p99 callback "+juce::String(r.p99,1)+"% of deadline (limit 50%)");
  if(r.overBudget>0)r.failures.add(juce::String(r.overBudget)+" callbacks exceeded the deadline");
  if(r.rssWarmKb>0&&r.rssEndKb-r.rssWarmKb>4096)r.failures.add("Resident memory grew "+juce::String((r.rssEndKb-r.rssWarmKb)/1024.0,1)+" MB during the run (limit 4 MB)");
  if(!r.outputFinite)r.failures.add("Non-finite output");
 }
 return r;
}

inline juce::String toJson(const Result& r){
 auto* o=new juce::DynamicObject();juce::var root(o);
 auto* cfg=new juce::DynamicObject();cfg->setProperty("channels",r.config.channels);cfg->setProperty("block",r.config.block);cfg->setProperty("rate",r.config.rate);
 cfg->setProperty("seconds",r.config.seconds);cfg->setProperty("pluginsPerChannel",r.config.pluginsPerChannel);cfg->setProperty("sandboxed",r.config.sandbox);cfg->setProperty("aiAutoMix",r.config.ai);cfg->setProperty("broadcastMix",r.config.broadcastMix);cfg->setProperty("paced",r.config.paced);cfg->setProperty("realtimeRequested",r.config.realtime);cfg->setProperty("probe",r.config.probe);cfg->setProperty("monitorMixes",r.config.monitors);o->setProperty("config",juce::var(cfg));
 o->setProperty("linkedReadMisses",(int)r.linkedMisses);o->setProperty("linked",r.config.arrangement);o->setProperty("arrangementOnly",r.config.arrangementOnly);
 o->setProperty("callbackThread",r.thread);o->setProperty("sandboxLateBlocks",(juce::int64)r.sandboxLateBlocks);
 if(r.config.probe){auto* p=new juce::DynamicObject();p->setProperty("wakes",(juce::int64)r.probeWakes);p->setProperty("late1ms",(juce::int64)r.probeLate1ms);p->setProperty("late5ms",(juce::int64)r.probeLate5ms);
  p->setProperty("maxLateUs",r.probeMaxLateUs);p->setProperty("overDeadlineDuringStall",(juce::int64)r.overDeadlineWithStall);o->setProperty("schedulingProbe",juce::var(p));}
 if(r.config.profile){auto* p=new juce::DynamicObject();p->setProperty("blocks",(juce::int64)r.profiledBlocks);p->setProperty("misses",(juce::int64)r.profiledMisses);
  for(int k=0;k<prof::stageCount;++k){auto* st=new juce::DynamicObject();st->setProperty("meanUs",r.stageMeanUs[(size_t)k]);st->setProperty("maxUs",r.stageMaxUs[(size_t)k]);st->setProperty("meanUsOnMiss",r.stageMissMeanUs[(size_t)k]);
   st->setProperty("dominantOnMiss",(juce::int64)r.dominantOnMiss[(size_t)k]);st->setProperty("worstCallbackUs",r.worstStageUs[(size_t)k]);p->setProperty(prof::stageName(k),juce::var(st));}
  auto* sb=new juce::DynamicObject();sb->setProperty("meanUs",r.sandboxWaitMeanUs);sb->setProperty("maxUs",r.sandboxWaitMaxUs);sb->setProperty("meanUsOnMiss",r.sandboxWaitMissMeanUs);sb->setProperty("missesWithWait",(juce::int64)r.missWithSandboxWait);
  sb->setProperty("worstCallbackUs",r.worstSandboxUs);p->setProperty("sandboxWait",juce::var(sb));p->setProperty("worstCallbackUs",r.worstUs);o->setProperty("stageProfile",juce::var(p));}
 o->setProperty("platform",juce::SystemStats::getOperatingSystemName());o->setProperty("cpu",juce::SystemStats::getCpuModel());
 o->setProperty("logicalCores",juce::SystemStats::getNumCpus());o->setProperty("juce",juce::SystemStats::getJUCEVersion());
 o->setProperty("timestamp",juce::Time::getCurrentTime().toISO8601(true));
 o->setProperty("callbacks",(juce::int64)r.callbacks);o->setProperty("audioSeconds",r.audioSeconds);o->setProperty("wallSeconds",r.wallSeconds);
 o->setProperty("realtimeFactor",r.wallSeconds>0?r.audioSeconds/r.wallSeconds:0.0);
 auto* d=new juce::DynamicObject();for(auto [k,v]:{std::pair<const char*,double>{"mean",r.mean},{"p50",r.p50},{"p95",r.p95},{"p99",r.p99},{"p99_9",r.p999},{"max",r.max}})d->setProperty(k,v);
 d->setProperty("overDeadline",(juce::int64)r.overBudget);d->setProperty("overHalfDeadline",(juce::int64)r.overHalf);o->setProperty("callbackPercentOfDeadline",juce::var(d));
 o->setProperty("processCpuPercentOfAudioTime",r.audioSeconds>0?r.cpuSeconds/r.audioSeconds*100.0:0.0);
 auto* m=new juce::DynamicObject();m->setProperty("afterWarmupKb",(juce::int64)r.rssWarmKb);m->setProperty("endKb",(juce::int64)r.rssEndKb);
 m->setProperty("growthKb",(juce::int64)(r.rssEndKb-r.rssWarmKb));m->setProperty("peakKb",(juce::int64)r.rssPeakKb);o->setProperty("residentMemory",juce::var(m));
 {auto* cs=new juce::DynamicObject();cs->setProperty("voluntary",(juce::int64)r.voluntarySwitches);cs->setProperty("involuntary",(juce::int64)r.involuntarySwitches);o->setProperty("contextSwitches",juce::var(cs));}
 o->setProperty("worstCallbackAtSeconds",r.worstAtSeconds);{juce::Array<juce::var> a;for(auto t:r.overDeadlineAt)a.add(t);o->setProperty("overDeadlineAtSeconds",a);}
 o->setProperty("systemCpuPercentAllCores",r.systemCpuPercent);
 {auto* k=new juce::DynamicObject();k->setProperty("cpuBound",(juce::int64)r.missCpuBound);k->setProperty("preempted",(juce::int64)r.missPreempted);k->setProperty("mixed",(juce::int64)r.missMixed);
  k->setProperty("cpuUnknown",(juce::int64)r.missCpuUnknown);k->setProperty("withAllocation",(juce::int64)r.missWithAllocation);k->setProperty("blocksWithAllocation",(juce::int64)r.blocksWithAllocation);
  k->setProperty("lateStarts",(juce::int64)r.lateStarts);k->setProperty("maxThreadCpuUs",r.maxCpuUs);k->setProperty("gatedSilentBlocks",(juce::int64)r.gatedBlocks);k->setProperty("gateWaits",(juce::int64)r.gateWaits);
  o->setProperty("deadlineClassification",juce::var(k));}
 if(r.config.ai){auto* a=new juce::DynamicObject();a->setProperty("ticks",(juce::int64)r.aiTicks);a->setProperty("meanUs",r.aiTickMeanUs);a->setProperty("maxUs",r.aiTickMaxUs);o->setProperty("aiSideThread",juce::var(a));}
 o->setProperty("outputFinite",r.outputFinite);juce::Array<juce::var> f;for(auto& s:r.failures)f.add(s);o->setProperty("gateFailures",f);
 o->setProperty("note","Device-free callback timing; hardware acceptance (drivers, real plugins, dropouts) is measured separately.");
 return juce::JSON::toString(root,false);
}
inline juce::String summary(const Result& r){
 juce::String s;s<<"Pulse Studio benchmark: "<<r.config.channels<<" channels"<<(r.config.arrangement?" + linked Arrangement tracks":r.config.arrangementOnly?" + Arrangement-only tracks":"")<<", "<<r.config.block<<" samples @ "<<r.config.rate/1000<<" kHz, "<<r.config.pluginsPerChannel<<(r.config.sandbox?" sandboxed":"")<<" plugin(s)/channel, "<<r.config.seconds<<" s audio"<<(r.config.ai?", AI Auto Mix ON":", AI Auto Mix off")<<(r.config.broadcastMix?", Broadcast mix loaded":"")<<(r.config.monitors>0?", "+juce::String(r.config.monitors)+" monitor mixes":juce::String())<<(r.config.paced?", paced":"")<<", thread "<<r.thread<<"\n";
 s<<"  callback % of deadline: mean "<<juce::String(r.mean,2)<<"  p50 "<<juce::String(r.p50,2)<<"  p95 "<<juce::String(r.p95,2)<<"  p99 "<<juce::String(r.p99,2)<<"  p99.9 "<<juce::String(r.p999,2)<<"  max "<<juce::String(r.max,2)<<"\n";
 s<<"  over deadline: "<<r.overBudget<<"  over half: "<<r.overHalf<<"  realtime factor: "<<juce::String(r.wallSeconds>0?r.audioSeconds/r.wallSeconds:0,1)<<"x\n";
 s<<"  process CPU: "<<juce::String(r.audioSeconds>0?r.cpuSeconds/r.audioSeconds*100:0,2)<<"% of audio time;  RSS "<<r.rssWarmKb/1024<<" MB -> "<<r.rssEndKb/1024<<" MB (growth "<<juce::String((r.rssEndKb-r.rssWarmKb)/1024.0,2)<<" MB, peak "<<r.rssPeakKb/1024<<" MB)\n";
 s<<"  context switches: voluntary "<<r.voluntarySwitches<<", involuntary "<<r.involuntarySwitches<<";  slowest callback at "<<juce::String(r.worstAtSeconds,2)<<" s;  whole-machine CPU "<<juce::String(r.systemCpuPercent,1)<<"%\n";
 if(!r.overDeadlineAt.empty()){s<<"  over deadline at (s):";for(auto t:r.overDeadlineAt)s<<" "<<juce::String(t,2);s<<"\n";}
 if(r.config.probe)s<<"  OS scheduling probe: "<<r.probeWakes<<" wakes, late >=1 ms "<<r.probeLate1ms<<", >=5 ms "<<r.probeLate5ms<<", max "<<juce::String(r.probeMaxLateUs/1000.0,2)<<" ms; over-deadline callbacks during a stall: "<<r.overDeadlineWithStall<<" of "<<r.overBudget<<"\n";
 s<<"  deadline misses by cause: CPU-bound "<<r.missCpuBound<<", preempted "<<r.missPreempted<<", mixed "<<r.missMixed<<", unknown "<<r.missCpuUnknown<<"; blocks that allocated "<<r.blocksWithAllocation<<"; max thread CPU "<<juce::String(r.maxCpuUs,0)<<" us\n";
 if(r.config.sandbox)s<<"  sandboxed effects answered late (dry): "<<r.sandboxLateBlocks<<"\n";
 if(r.config.profile){s<<"  stage profile (mean / max / mean on miss us; dominant on miss):";for(int k=0;k<prof::stageCount;++k)s<<" "<<prof::stageName(k)<<" "<<juce::String(r.stageMeanUs[(size_t)k],1)<<"/"<<juce::String(r.stageMaxUs[(size_t)k],0)<<"/"<<juce::String(r.stageMissMeanUs[(size_t)k],0)<<" ("<<r.dominantOnMiss[(size_t)k]<<")";
  s<<"\n  helper wait: mean "<<juce::String(r.sandboxWaitMeanUs,1)<<" us, max "<<juce::String(r.sandboxWaitMaxUs,0)<<" us, on misses "<<juce::String(r.sandboxWaitMissMeanUs,0)<<" us ("<<r.missWithSandboxWait<<" of "<<r.profiledMisses<<" misses waited); worst callback "<<juce::String(r.worstUs,0)<<" us:";
  for(int k=0;k<prof::stageCount;++k)s<<" "<<prof::stageName(k)<<" "<<juce::String(r.worstStageUs[(size_t)k],0);s<<", helper wait "<<juce::String(r.worstSandboxUs,0)<<"\n";}
 if(r.config.ai)s<<"  AI side thread: "<<r.aiTicks<<" ticks, mean "<<juce::String(r.aiTickMeanUs,1)<<" us, max "<<juce::String(r.aiTickMaxUs,1)<<" us\n";
 if(!r.failures.isEmpty())s<<"  GATE FAILED: "<<r.failures.joinIntoString("; ")<<"\n";
 return s;
}
inline Config parse(const juce::StringArray& args){
 Config c;for(auto& a:args){auto val=[&](const char* k){return a.startsWith(k)?a.fromFirstOccurrenceOf("=",false,false):juce::String();};
  if(a.startsWith("--seconds="))c.seconds=val("--seconds=").getDoubleValue();
  else if(a.startsWith("--channels="))c.channels=val("--channels=").getIntValue();
  else if(a.startsWith("--block="))c.block=val("--block=").getIntValue();
  else if(a.startsWith("--rate="))c.rate=val("--rate=").getDoubleValue();
  else if(a.startsWith("--plugins="))c.pluginsPerChannel=val("--plugins=").getIntValue();
  else if(a.startsWith("--monitors="))c.monitors=val("--monitors=").getIntValue();
  else if(a=="--gate")c.gate=true;
  else if(a=="--sandbox")c.sandbox=true;
  else if(a=="--ai")c.ai=true;
  else if(a=="--broadcast-mix")c.broadcastMix=true;
  else if(a=="--paced")c.paced=true;
  else if(a=="--realtime")c.realtime=c.paced=true;
  else if(a=="--probe")c.probe=true;
  else if(a=="--profile")c.profile=true;
  else if(a=="--arrangement")c.arrangement=true;
  else if(a=="--arrangement-only")c.arrangementOnly=true;
  else if(a.startsWith("--raw="))c.rawFile=val("--raw=");}
 return c;
}
// Native regression: the benchmark path runs, produces finite audio and does not grow memory.
// Timing is reported, not asserted: shared CI runners are too noisy for a deadline gate.
inline bool smokeTest(){
 Config c;c.channels=8;c.seconds=2;c.pluginsPerChannel=1;const auto r=run(c);
 if(r.callbacks<=0||!r.outputFinite||!r.failures.isEmpty()||r.max<=0)return testFailure(__FILE__,__LINE__);
 if(r.rssWarmKb>0&&r.rssEndKb-r.rssWarmKb>8192)return testFailure(__FILE__,__LINE__);
 auto json=juce::JSON::parse(toJson(r));if(!json.isObject()||!json["callbackPercentOfDeadline"].isObject())return testFailure(__FILE__,__LINE__);
 return true;
}
}
