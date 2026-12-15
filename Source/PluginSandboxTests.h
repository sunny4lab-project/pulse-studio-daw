#pragma once
#include "TestDiagnostics.h"
#include "PluginSandbox.h"
#include "InsertRack.h"
#include <algorithm>
#include <vector>
namespace pulse {
// End-to-end: real helper processes, shared memory and the test effect built into the helper.
inline bool testPluginSandbox(){
 using sandbox::SandboxedPlugin;using sandbox::TestSandboxEffect;auto fail=[](int line){return testFailure(__FILE__,line);};
 constexpr int n=256;constexpr double rate=48000;juce::MidiBuffer midi;
 juce::AudioBuffer<float> buffer(2,n);auto fill=[&](float v){for(int c=0;c<2;++c)juce::FloatVectorOperations::fill(buffer.getWritePointer(c),c?-v:v,n);};
 auto processed=[&](SandboxedPlugin& p,float in){fill(in);p.processBlock(buffer,midi);return buffer.getSample(0,10);};
 juce::String error;
 // Simulated stale wakes consume the original interval, even if the last ID matches.
 {using C=sandbox::Clock;
  const auto start=C::now();const auto end=start+C::duration(3);
  auto t=start;std::uint32_t reply=4;bool shrinking=true;
  auto pause=[&](std::uint32_t seen,C::duration left){
   shrinking&=seen==reply&&left==end-t;++reply;t+=C::duration(1);return reply<=8;
  };
  if(sandbox::awaitReply(7,end,[&]{return reply;},[&]{return t;},pause)||!shrinking||t!=end)return fail(__LINE__);
  t=start;reply=4;
  if(!sandbox::awaitReply(6,end,[&]{return reply;},[&]{return t;},pause)||!shrinking)return fail(__LINE__);
  sandbox::CallbackBudget expired(n,rate,start-std::chrono::seconds(1));
  const auto limit=sandbox::callbackDeadline();
  {sandbox::CallbackBudget inner(n,rate);if(sandbox::callbackDeadline()!=limit)return fail(__LINE__);}
  if(sandbox::callbackDeadline()!=limit||limit>=start)return fail(__LINE__);
 }
 // Real-time callers poll. A nested callback deadline also forbids a kernel wait.
 {using P=sandbox::WaitPolicy;
  if(sandbox::needsReplyWake(P::RealTime,{})||sandbox::needsReplyWake(P::Offline,sandbox::Clock::now())||
     !sandbox::needsReplyWake(P::Offline,{})||!sandbox::needsReplyWake(P::ReadAhead,{}))return fail(__LINE__);
 }
 // Exhaust the callback before publication. Check both channels across the
 // preallocated history wrap, including the boundary inside a 256-frame block.
 {auto delayed=SandboxedPlugin::create(TestSandboxEffect::description("delay64"),rate,n,error);
  if(!delayed)return fail(__LINE__);
  delayed->prepareToPlay(rate,n);
  sandbox::CallbackBudget expired(n,rate,sandbox::Clock::now()-std::chrono::seconds(1));
  for(int k=1;k<=40;++k){
   fill(k*.01f);delayed->processBlock(buffer,midi);
   for(int i=0;i<n;++i){
    const float want=(i<64?k-1:k)*.01f;
    if(buffer.getSample(0,i)!=want||buffer.getSample(1,i)!=-want)return fail(__LINE__);
   }
  }
  if(delayed->submittedForTest()!=0||delayed->fallbackBlocks()!=40)return fail(__LINE__);
 }
 // Audio round trip through the helper: default gain 0.25 (normalised) = x0.5.
 auto gain=SandboxedPlugin::create(TestSandboxEffect::description("gain"),rate,n,error);
 if(!gain||error.isNotEmpty())return fail(__LINE__);
 gain->prepareToPlay(rate,n);
 int ok=0;for(int i=0;i<200;++i)if(std::abs(processed(*gain,.4f)-.2f)<1e-6f&&std::abs(buffer.getSample(1,10)+.2f)<1e-6f)++ok;
 if(ok<190)return fail(__LINE__);                                          // allows a few late blocks on a busy machine
 // Parameter proxy: host-side setValue reaches the helper before the next block.
 if(gain->getParameters().size()!=1||gain->getParameters()[0]->getName(16)!="Gain")return fail(__LINE__);
 gain->getParameters()[0]->setValue(.5f);
 bool applied=false;for(int i=0;i<20&&!applied;++i)applied=std::abs(processed(*gain,.4f)-.4f)<1e-6f;
 if(!applied)return fail(__LINE__);
 // PH2-01: the first block after Prepare (helper audio thread restarted) must be processed.
 // The helper used to sample the request counter when its thread started, so a request rung
 // during thread start-up was skipped and that block came back late and dry. The Offline
 // policy (2 s budget) takes scheduling noise out: a skipped request is the only way to fail.
 {gain->getParameters()[0]->setValue(.75f);                                // x1.5, so a dry block (x1) is visible
  const auto lateBefore=gain->lateBlocks();int dryFirst=0;
  for(int i=0;i<40;++i){gain->prepareToPlay(rate,n);sandbox::WaitPolicyScope offline(sandbox::WaitPolicy::Offline);
   if(std::abs(processed(*gain,.4f)-.6f)>1e-6f)++dryFirst;}
  gain->getParameters()[0]->setValue(.5f);
  testLogLine("  first block after Prepare: "+juce::String(dryFirst)+" of 40 dry, late "+juce::String((int)(gain->lateBlocks()-lateBefore)));
  if(dryFirst!=0||gain->lateBlocks()!=lateBefore)return fail(__LINE__);
  bool restored=false;for(int i=0;i<20&&!restored;++i)restored=std::abs(processed(*gain,.4f)-.4f)<1e-6f;if(!restored)return fail(__LINE__);}
 // State round trip into a second sandbox.
 juce::MemoryBlock state;gain->getStateInformation(state);if(state.getSize()!=sizeof(float))return fail(__LINE__);
 auto second=SandboxedPlugin::create(TestSandboxEffect::description("gain"),rate,n,error);if(!second)return fail(__LINE__);
 second->prepareToPlay(rate,n);second->setStateInformation(state.getData(),(int)state.getSize());
 applied=false;for(int i=0;i<20&&!applied;++i)applied=std::abs(processed(*second,.4f)-.4f)<1e-6f;if(!applied)return fail(__LINE__);
 // Inside a live insert rack the wrapper is just another plugin.
 {InsertRack rack;rack.slots[0].plugin=SandboxedPlugin::create(TestSandboxEffect::description("gain"),rate,n,error);if(!rack.slots[0].plugin)return fail(__LINE__);
  rack.prepare(rate,n);std::array<float,n> l{},r{};bool good=false;
  for(int i=0;i<20&&!good;++i){l.fill(.4f);r.fill(.4f);rack.process(l.data(),r.data(),n,midi,false);good=std::abs(l[0]-.2f)<1e-6f;}
  if(!good||rack.slots[0].fault.load()!=faultNone)return fail(__LINE__);}
 // A plugin that crashes takes down only its helper: the host passes audio through and flags it.
 auto crash=SandboxedPlugin::create(TestSandboxEffect::description("crash"),rate,n,error);if(!crash)return fail(__LINE__);
 crash->prepareToPlay(rate,n);
 if(std::abs(processed(*crash,.4f)-.4f)>1e-6f)return fail(__LINE__);      // dry
 for(int i=0;i<300&&!crash->crashed();++i){processed(*crash,.4f);juce::Thread::sleep(10);}
 if(!crash->crashed())return fail(__LINE__);
 {const auto t0=juce::Time::getMillisecondCounterHiRes();const float out=processed(*crash,.3f);
  if(std::abs(out-.3f)>1e-6f||juce::Time::getMillisecondCounterHiRes()-t0>1.0)return fail(__LINE__);}  // immediate dry pass-through
 juce::MemoryBlock none;crash->getStateInformation(none);                  // control calls fail fast, no hang
 // A plugin that hangs: each block returns within the deadline, dry, and is counted late.
 auto hang=SandboxedPlugin::create(TestSandboxEffect::description("hang"),rate,n,error);if(!hang)return fail(__LINE__);
 hang->prepareToPlay(rate,n);
 // Shared CI machines occasionally delay a timed wake-up, so take the median of 5 blocks; every one must be dry and late.
 auto median=[](std::vector<double> v){std::sort(v.begin(),v.end());return v[v.size()/2];};
 const double blockMs=n/rate*1000.0;
 {std::vector<double> times;bool dry=true;for(int i=0;i<5;++i){const auto t0=juce::Time::getMillisecondCounterHiRes();dry&=std::abs(processed(*hang,.4f)-.4f)<1e-6f;times.push_back(juce::Time::getMillisecondCounterHiRes()-t0);}
  testLogLine("  hung helper: block "+juce::String(blockMs,2)+" ms, waits "+juce::String(times[0],2)+" "+juce::String(times[1],2)+" "+juce::String(times[2],2)+" "+juce::String(times[3],2)+" "+juce::String(times[4],2)+" ms, late "+juce::String((int)hang->lateBlocks()));
  if(!dry||median(times)>blockMs*.8||hang->lateBlocks()!=5)return fail(__LINE__);}
 // Four more blocks elapsed while the first request still owned both mailboxes.
 if(hang->submittedForTest()!=1||hang->fallbackBlocks()!=5)return fail(__LINE__);
 // Shared budget: two hung effects in one audio callback still finish within the callback's 70% budget.
 {auto hang2=SandboxedPlugin::create(TestSandboxEffect::description("hang"),rate,n,error);if(!hang2)return fail(__LINE__);hang2->prepareToPlay(rate,n);
  juce::Thread::sleep(1100);                                                 // let the first helper finish its stalled block
  std::vector<double> times;
  for(int i=0;i<5;++i){const auto t0=juce::Time::getMillisecondCounterHiRes();{sandbox::CallbackBudget budget(n,rate);processed(*hang,.4f);processed(*hang2,.4f);}times.push_back(juce::Time::getMillisecondCounterHiRes()-t0);}
  testLogLine("  two hung helpers in one callback: "+juce::String(times[0],2)+" "+juce::String(times[1],2)+" "+juce::String(times[2],2)+" "+juce::String(times[3],2)+" "+juce::String(times[4],2)+" ms (budget "+juce::String(blockMs*.7,2)+" ms)");
  if(median(times)>blockMs*.8)return fail(__LINE__);
  if(std::abs(buffer.getSample(0,10)-.4f)>1e-6f)return fail(__LINE__);}
 // The old response releases ownership without being mixed into a later block.
 if(hang->submittedForTest()!=2)return fail(__LINE__);
 // Load failures are reported, not fatal.
 juce::PluginDescription missing;missing.name="Missing";missing.pluginFormatName="VST3";missing.fileOrIdentifier="/nonexistent/plugin.vst3";
 if(SandboxedPlugin::create(missing,rate,n,error)||error.isEmpty())return fail(__LINE__);
 return true;
}
}
