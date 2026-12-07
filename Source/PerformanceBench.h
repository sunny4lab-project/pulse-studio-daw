#pragma once
#include "AudioEngine.h"
#include "ConsolidatedTests.h"
#include "PluginSandbox.h"
#include <chrono>
#include <vector>
#if JUCE_LINUX
 #include <fstream>
 #include <sys/resource.h>
#elif JUCE_MAC
 #include <mach/mach.h>
 #include <sys/resource.h>
#elif JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <psapi.h>
#endif
// PERF-01 baseline: repeatable, device-free measurement of the real audio callback under a
// sustained live-mix load. A synthetic device prepares the engine exactly as a hardware start
// would; the callback is then driven back-to-back (not paced) and every call is timed against
// its buffer deadline. Process memory is sampled after warm-up and at the end to expose growth.
// Run:  "Pulse Studio" --benchmark [--seconds=60] [--channels=32] [--block=256] [--rate=48000]
//                       [--plugins=1] [--gate]       (report: PulseStudio-benchmark.json)
// Results describe compute cost on this machine; they are not a substitute for the hardware
// acceptance protocol (driver behaviour, real plugins, physical dropouts).
namespace pulse::bench {

struct Config {int channels=32,block=256,pluginsPerChannel=0;double rate=48000,seconds=60;bool gate=false,sandbox=false;}; // sandbox: plugins run in helper processes
struct Result {
 Config config;long long callbacks=0;double wallSeconds=0,audioSeconds=0;
 double p50=0,p95=0,p99=0,p999=0,max=0,mean=0;  // percent of the buffer deadline
 long long overBudget=0,overHalf=0;
 double cpuSeconds=0;                           // process user+system time during the run
 long long rssWarmKb=-1,rssEndKb=-1,rssPeakKb=-1;
 bool outputFinite=true;
 juce::StringArray failures;                    // filled only for --gate
};

inline long long residentKb(){
#if JUCE_LINUX
 std::ifstream f("/proc/self/status");std::string line;
 while(std::getline(f,line))if(line.rfind("VmRSS:",0)==0)return std::atoll(line.c_str()+6);
 return -1;
#elif JUCE_MAC
 mach_task_basic_info info{};mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
 return task_info(mach_task_self(),MACH_TASK_BASIC_INFO,(task_info_t)&info,&count)==KERN_SUCCESS?(long long)(info.resident_size/1024):-1;
#elif JUCE_WINDOWS
 PROCESS_MEMORY_COUNTERS pmc{};return GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof pmc)?(long long)(pmc.WorkingSetSize/1024):-1;
#else
 return -1;
#endif
}
inline long long peakResidentKb(){
#if JUCE_LINUX || JUCE_MAC
 rusage u{};getrusage(RUSAGE_SELF,&u);
 #if JUCE_MAC
 return (long long)(u.ru_maxrss/1024);
 #else
 return (long long)u.ru_maxrss;
 #endif
#elif JUCE_WINDOWS
 PROCESS_MEMORY_COUNTERS pmc{};return GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof pmc)?(long long)(pmc.PeakWorkingSetSize/1024):-1;
#else
 return -1;
#endif
}
inline double processCpuSeconds(){
#if JUCE_LINUX || JUCE_MAC
 rusage u{};getrusage(RUSAGE_SELF,&u);
 return u.ru_utime.tv_sec+u.ru_utime.tv_usec*1e-6+u.ru_stime.tv_sec+u.ru_stime.tv_usec*1e-6;
#elif JUCE_WINDOWS
 FILETIME a,b,k,us;if(!GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&us))return -1;
 auto t=[](FILETIME f){return (double)(((unsigned long long)f.dwHighDateTime<<32)|f.dwLowDateTime)*1e-7;};return t(k)+t(us);
#else
 return -1;
#endif
}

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
 c.channels=juce::jlimit(1,128,c.channels);c.block=juce::jlimit(32,4096,c.block);c.rate=juce::jlimit(22050.0,192000.0,c.rate);
 c.seconds=juce::jlimit(1.0,3600.0,c.seconds);c.pluginsPerChannel=juce::jlimit(0,4,c.pluginsPerChannel);r.config=c;
 const int ins=c.channels,outs=2*(B+3);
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
 SyntheticDevice device(c.rate,c.block,ins,outs);e.audioDeviceAboutToStart(&device);e.enabled=true;
 // Input: a different tone and noise mix per channel so dynamics and analysis do real work.
 juce::AudioBuffer<float> input(ins,c.block),output(outs,c.block);juce::Random random(1234);
 std::vector<const float*> in((size_t)ins);std::vector<float*> out((size_t)outs);
 for(int i=0;i<ins;++i)in[(size_t)i]=input.getReadPointer(i);for(int o=0;o<outs;++o)out[(size_t)o]=output.getWritePointer(o);
 const long long total=(long long)std::ceil(c.seconds*c.rate/c.block),warm=std::max<long long>(50,total/50);
 std::vector<double> times;times.reserve((size_t)total);
 const double budget=c.block/c.rate;long long phase=0;
 auto fillInput=[&]{for(int i=0;i<ins;++i){auto* p=input.getWritePointer(i);const double f=55.0*std::pow(1.12,i%24);
  for(int s=0;s<c.block;++s)p[s]=.25f*(float)std::sin(6.283185307179586*f*(double)(phase+s)/c.rate)+.05f*(random.nextFloat()*2.f-1.f);}phase+=c.block;};
 for(long long k=0;k<warm;++k){fillInput();e.audioDeviceIOCallbackWithContext(in.data(),ins,out.data(),outs,c.block,{});}
 r.rssWarmKb=residentKb();const double cpu0=processCpuSeconds();const auto wall0=std::chrono::steady_clock::now();
 for(long long k=0;k<total;++k){
  fillInput();
  const auto t0=std::chrono::steady_clock::now();
  e.audioDeviceIOCallbackWithContext(in.data(),ins,out.data(),outs,c.block,{});
  times.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
  if((k&255)==0)for(int o=0;o<2;++o)if(!std::isfinite(output.getSample(o,0)))r.outputFinite=false;
 }
 r.wallSeconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-wall0).count();
 r.cpuSeconds=processCpuSeconds()-cpu0;r.rssEndKb=residentKb();r.rssPeakKb=peakResidentKb();
 e.audioDeviceStopped();
 r.callbacks=total;r.audioSeconds=total*budget;
 double sum=0;for(double t:times){sum+=t;if(t>budget)++r.overBudget;if(t>budget*.5)++r.overHalf;}
 auto pct=[&](double t){return t/budget*100.0;};
 r.mean=pct(sum/(double)times.size());r.max=pct(*std::max_element(times.begin(),times.end()));
 r.p50=pct(percentile(times,.5));r.p95=pct(percentile(times,.95));r.p99=pct(percentile(times,.99));r.p999=pct(percentile(times,.999));
 if(c.gate){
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
 cfg->setProperty("seconds",r.config.seconds);cfg->setProperty("pluginsPerChannel",r.config.pluginsPerChannel);cfg->setProperty("sandboxed",r.config.sandbox);o->setProperty("config",juce::var(cfg));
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
 o->setProperty("outputFinite",r.outputFinite);juce::Array<juce::var> f;for(auto& s:r.failures)f.add(s);o->setProperty("gateFailures",f);
 o->setProperty("note","Device-free callback timing; hardware acceptance (drivers, real plugins, dropouts) is measured separately.");
 return juce::JSON::toString(root,false);
}
inline juce::String summary(const Result& r){
 juce::String s;s<<"Pulse Studio benchmark: "<<r.config.channels<<" channels, "<<r.config.block<<" samples @ "<<r.config.rate/1000<<" kHz, "<<r.config.pluginsPerChannel<<(r.config.sandbox?" sandboxed":"")<<" plugin(s)/channel, "<<r.config.seconds<<" s audio\n";
 s<<"  callback % of deadline: mean "<<juce::String(r.mean,2)<<"  p50 "<<juce::String(r.p50,2)<<"  p95 "<<juce::String(r.p95,2)<<"  p99 "<<juce::String(r.p99,2)<<"  p99.9 "<<juce::String(r.p999,2)<<"  max "<<juce::String(r.max,2)<<"\n";
 s<<"  over deadline: "<<r.overBudget<<"  over half: "<<r.overHalf<<"  realtime factor: "<<juce::String(r.wallSeconds>0?r.audioSeconds/r.wallSeconds:0,1)<<"x\n";
 s<<"  process CPU: "<<juce::String(r.audioSeconds>0?r.cpuSeconds/r.audioSeconds*100:0,2)<<"% of audio time;  RSS "<<r.rssWarmKb/1024<<" MB -> "<<r.rssEndKb/1024<<" MB (growth "<<juce::String((r.rssEndKb-r.rssWarmKb)/1024.0,2)<<" MB, peak "<<r.rssPeakKb/1024<<" MB)\n";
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
  else if(a=="--gate")c.gate=true;
  else if(a=="--sandbox")c.sandbox=true;}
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
