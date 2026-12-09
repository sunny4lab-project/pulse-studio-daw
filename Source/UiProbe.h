#pragma once
// UI responsiveness probe ("Pulse Studio" --ui-latency [out.json]).
// Measures what an operator feels while the console is running:
//  - how long input events wait in the message loop (a sampler thread posts a message every 2 ms
//    and records how late it runs; mouse clicks queue in the same loop),
//  - how long real clicks take from mouse-down to the repainted window (events go through the
//    window's ComponentPeer, the same path as the operating system's mouse input),
//  - whether the screen and the audio engine agree after every click (no out-of-sync controls).
// Diagnostic only: it is never started in normal use.
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace pulse::uiprobe {

inline double nowMs(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}

struct Stats {
 std::vector<double> v;
 void add(double x){v.push_back(x);}
 double pct(double p)const{if(v.empty())return 0;auto s=v;std::sort(s.begin(),s.end());return s[(size_t)std::min<double>((double)s.size()-1,p/100.0*(double)(s.size()-1)+.5)];}
 double mean()const{double t=0;for(double x:v)t+=x;return v.empty()?0:t/(double)v.size();}
 double max()const{return v.empty()?0:*std::max_element(v.begin(),v.end());}
 int over(double limit)const{int n=0;for(double x:v)n+=x>limit;return n;}
 juce::var json()const{auto* o=new juce::DynamicObject();o->setProperty("count",(int)v.size());o->setProperty("meanMs",mean());o->setProperty("p50Ms",pct(50));
  o->setProperty("p95Ms",pct(95));o->setProperty("p99Ms",pct(99));o->setProperty("maxMs",max());o->setProperty("over50Ms",over(50));o->setProperty("over100Ms",over(100));return juce::var(o);}
 juce::String line()const{return "p50 "+juce::String(pct(50),2)+" ms, p95 "+juce::String(pct(95),2)+", p99 "+juce::String(pct(99),2)+", max "+juce::String(max(),2)+" ms ("+juce::String((int)v.size())+")";}
};

// Records how late messages run on the message thread, per named phase.
class LoopSampler {
 struct Shared{std::mutex m;int phase=-1;std::vector<Stats> phases;};
 std::shared_ptr<Shared> s=std::make_shared<Shared>();std::atomic<bool> running{true};std::thread th;
public:
 LoopSampler(){th=std::thread([this,sh=s]{while(running.load()){const double t=nowMs();
   juce::MessageManager::callAsync([sh,t]{const double late=nowMs()-t;std::lock_guard<std::mutex> l(sh->m);if(sh->phase>=0)sh->phases[(size_t)sh->phase].add(late);});
   std::this_thread::sleep_for(std::chrono::milliseconds(2));}});}
 ~LoopSampler(){running=false;if(th.joinable())th.join();}
 int begin(){std::lock_guard<std::mutex> l(s->m);s->phases.emplace_back();s->phase=(int)s->phases.size()-1;return s->phase;}
 void end(){std::lock_guard<std::mutex> l(s->m);s->phase=-1;}
 Stats get(int i){std::lock_guard<std::mutex> l(s->m);return s->phases[(size_t)i];}
};

// Real-time paced audio: the engine runs as it would with a device, on its own thread.
class PacedAudio {
 std::atomic<bool> running{true};std::thread th;
public:
 template<class Engine> PacedAudio(Engine& e,int ins,int outs,int block,double rate){
  th=std::thread([this,&e,ins,outs,block,rate]{
   std::vector<std::vector<float>> in((size_t)ins,std::vector<float>((size_t)block)),out((size_t)outs,std::vector<float>((size_t)block));
   std::vector<const float*> ip;std::vector<float*> op;for(auto& c:in)ip.push_back(c.data());for(auto& c:out)op.push_back(c.data());
   double phase=0;auto next=std::chrono::steady_clock::now();const auto period=std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(block/rate));
   while(running.load()){
    for(int c=0;c<ins;++c){const double f=110.0*(1+c%7);const float a=.05f+.02f*(float)(c%5);for(int i=0;i<block;++i)in[(size_t)c][(size_t)i]=a*(float)std::sin(phase*f+c);}
    phase+=2*juce::MathConstants<double>::pi*block/rate;
    e.audioDeviceIOCallbackWithContext(ip.data(),ins,op.data(),outs,block,{});
    next+=period;std::this_thread::sleep_until(next);}});}
 ~PacedAudio(){running=false;if(th.joinable())th.join();}
};

// One click (optionally a drag) through the window's peer; returns mouse-down to repainted window.
inline double click(juce::Component& target,juce::Point<int> local,juce::Point<int> dragBy={}){
 auto* peer=target.getPeer();if(peer==nullptr)return -1;
 auto& top=peer->getComponent();const auto p=top.getLocalPoint(&target,local).toFloat();
 auto ev=[&](juce::Point<float> at,bool down){peer->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse,at,
   down?juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier):juce::ModifierKeys(),juce::MouseInputSource::defaultPressure,juce::MouseInputSource::defaultOrientation,juce::Time::currentTimeMillis());};
 const double t0=nowMs();
 ev(p,false);ev(p,true);
 if(dragBy!=juce::Point<int>()){for(int k=1;k<=8;++k)ev(p+dragBy.toFloat()*(float)k/8.f,true);}
 ev(p+dragBy.toFloat(),false);
 peer->performAnyPendingRepaintsNow();
 return nowMs()-t0;
}

inline void findButtons(juce::Component& c,std::vector<juce::Button*>& out){
 for(auto* ch:c.getChildren()){if(!ch->isShowing())continue;if(auto* b=dynamic_cast<juce::Button*>(ch))out.push_back(b);else findButtons(*ch,out);}
}

} // namespace pulse::uiprobe
