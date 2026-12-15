#include "Dsp.h"
#include "MixCommands.h"
#include "AutoMixEngine.h"
#include <functional>
#include <chrono>
#include <random>
#include "ToneDSP.h"
#include "BroadcastEq.h"
#include "MasterDSP.h"
#include "BroadcastTruePeakLimiter.h"
#include "BroadcastBusDynamics.h"
#include <cstdint>
#include "DelayAlignment.h"
#include "CallbackDeadline.h"
#include "AutoMixControl.h"
#include "ChannelColours.h"
#include "InputAutoPatch.h"
#include "SpectrumCapture.h"
#include "MixAnalysis.h"
#include "LaunchQuantize.h"
#include "BroadcastAutomation.h"
#include "ProMixTests.h"
#include <vector>
#include <algorithm>
#undef NDEBUG
#include <cassert>
#include <iostream>
static void testTone(){
 // Compare the active filter list with the full cascade across all masks.
 // Reconfiguration must retain the histories of bands that remain active.
 {
  pulse::ToneDSP fast; pulse::ToneSettings settings;
  std::array<pulse::PeakFilter,pulse::eqBandCount> reference{};
  for(int mask=0;mask<(1<<pulse::eqBandCount);++mask){
   const double fs=mask<128?48000.:44100.;
   for(int i=0;i<pulse::eqBandCount;++i){
    settings.gain[i]=(mask&(1<<i))?(i%2?3.f:-2.f):0.f;
    reference[i].configure(settings.frequency[i],settings.gain[i],settings.q[i],fs);
   }
   fast.prepare(settings,fs);
   auto copy=fast;
   for(int i=0;i<64;++i){
    const float input=float((i*13+mask)%41-20)*.02f;
    float expected=input;
    for(auto& filter:reference)expected=filter.process(expected);
    assert(fast.process(input)==expected);
    assert(copy.process(input)==expected);
   }
  }
 }

 pulse::ToneDSP dsp;pulse::ToneSettings t;constexpr double rate=48000;
 dsp.prepare(t,rate);assert(dsp.process(.37f)==.37f);assert(dsp.process(INFINITY)==0.f);
 auto measure=[&](float frequency,float amplitude){double power=0;for(int i=0;i<48000;++i){float y=dsp.process(amplitude*std::sin(6.28318530718*frequency*i/rate));assert(std::isfinite(y));if(i>=24000)power+=y*y;}return std::sqrt(power/24000);};
 t.frequency[1]=1000;t.gain[1]=6;dsp.prepare(t,rate);double boosted=measure(1000,.1f);assert(boosted>.135&&boosted<.15);
 t.gain[1]=-6;dsp.prepare(t,rate);double cut=measure(1000,.1f);assert(cut>.03&&cut<.04);
 t.gain[1]=0;t.gate=-30;dsp.prepare(t,rate);assert(measure(1000,.001f)<.0001);
 assert(measure(1000,.5f)>.30);
 t.gate=-80;t.deess=-32;dsp.prepare(t,rate);assert(measure(10000,.5f)<.30);
 t.bypass=true;dsp.prepare(t,rate);assert(dsp.process(.37f)==.37f);
}
static void testBroadcastEq(){
 pulse::BroadcastEq eq;
 const std::array<float,3> flat{};
 float l[]={.25f,-.5f,1.f},r[]={-.125f,.75f,-1.f};
 eq.process(l,r,3,48000,flat,false);
 assert(l[0]==.25f&&l[1]==-.5f&&l[2]==1.f);
 assert(r[0]==-.125f&&r[1]==.75f&&r[2]==-1.f);
 eq.process(l,r,3,48000,flat,true);
 assert(l[0]==.25f&&l[1]==-.5f&&l[2]==1.f);
 assert(r[0]==-.125f&&r[1]==.75f&&r[2]==-1.f);
 auto measure=[&](int band,float frequency,float db){
  eq.reset();std::array<float,3> bands{};bands[(size_t)band]=db;
  std::array<float,256> left{},right{};double power=0;constexpr double rate=48000;
  for(int block=0;block<188;++block){
   for(int i=0;i<256;++i){int sample=block*256+i;left[i]=.1f*std::sin(6.28318530718*frequency*sample/rate);right[i]=0;}
   eq.process(left.data(),right.data(),256,rate,bands,true);
   for(int i=0;i<256;++i){assert(std::isfinite(left[i])&&right[i]==0.f);if(block>=94)power+=left[i]*left[i];}
  }
  return std::sqrt(power/(94*256));
 };
 for(int band=0;band<pulse::BroadcastEq::bands;++band){
  const float frequency=pulse::BroadcastEq::frequency[(size_t)band];
  const double boosted=measure(band,frequency,6.f),cut=measure(band,frequency,-6.f);
  assert(boosted>.13&&boosted<.15);
  assert(cut>.03&&cut<.04);
 }
 eq.process(l,r,3,48000,flat,false);
 assert(l[0]==.25f&&l[1]==-.5f&&l[2]==1.f);
 assert(r[0]==-.125f&&r[1]==.75f&&r[2]==-1.f);
}
static void testMaster(){
 pulse::MasterLimiter limiter;float l[4]={2.f,.5f,-3.f,0.f},r[4]={1.f,.25f,-1.5f,0.f};
 limiter.process(l,r,4,48000,-1,100,true);
 for(int i=0;i<4;++i){assert(std::abs(l[i])<=.89126f);assert(std::abs(r[i])<=.89126f);assert(std::abs(l[i]-2*r[i])<.0001f);}assert(limiter.reduction>10);
 pulse::LoudnessMeter meter;meter.reset(48000);std::array<float,480> a{};
 for(int block=0;block<500;++block){for(int i=0;i<480;++i)a[i]=.1f*std::sin(6.28318530718*1000*(block*480+i)/48000.0);meter.process(a.data(),a.data(),480);}
 assert(meter.getIntegrated()>-21.0&&meter.getIntegrated()<-19.0);
 assert(meter.getMomentary()>-21&&meter.getShortTerm()<-19);
 assert(meter.getHeldPeak()>=.0999f&&meter.getHeldPeak()<.12f);
 meter.reset(48000);a.fill(0);meter.process(a.data(),a.data(),480);assert(meter.getIntegrated()==-100);
}
// Broadcast bus compressor (two bands at 120 Hz, look-ahead, ahead of the limiter).
// Loudness range (EBU Tech 3342 method) and the AI loudness guard used with the Broadcast Program Master.
static void testLoudnessRangeAndGuard(){
 constexpr double pi=3.14159265358979323846,rate=48000.0;
 auto feed=[&](pulse::LoudnessMeter& m,std::initializer_list<std::pair<double,double>> parts){std::vector<float> l(4800),r(4800);double ph=0;
  for(auto [seconds,amp]:parts)for(int b=0;b<(int)(seconds*10);++b){for(int i=0;i<4800;++i){l[(size_t)i]=r[(size_t)i]=(float)(amp*std::sin(ph));ph+=2*pi*1000/rate;}m.process(l.data(),r.data(),4800);}};
 {pulse::LoudnessMeter m(false);m.reset(rate);feed(m,{{60,.1}});const float lra=m.loudnessRange();assert(lra>=0.f&&lra<.5f);}            // steady tone: no range
 {pulse::LoudnessMeter m(false);m.reset(rate);for(int k=0;k<6;++k)feed(m,{{20,.1},{20,.1/std::sqrt(10.0)}});const float lra=m.loudnessRange();assert(lra>8.f&&lra<11.f);}   // 10 dB steps
 {pulse::LoudnessMeter m(false);m.reset(rate);feed(m,{{1,.1}});assert(m.loudnessRange()<0.f);}                                    // not enough data yet
 // AI loudness guard: under target the shared loudness offset rises, unless the output dynamics are already working.
 using namespace pulse::aimix;
 auto rise=[](float dynamicsDb){Engine g;g.settings.maintainLoudness=true;g.settings.targetLufs=-16.f;g.start(Mode::Live);std::vector<ChannelInput> in(2);in[0].name="A";in[1].name="B";
  MixInput mix;mix.shortLufs=-22.f;mix.truePeakDb=-10.f;mix.dynamicsReductionDb=dynamicsDb;for(int k=0;k<60;++k){mix.now=k/15.0;g.step(in,mix,1.0/15);}return g.commonOffsetDb();};
 assert(rise(0.f)>.5f&&std::abs(rise(5.f))<1e-6f&&std::abs(rise(dynamicsGuardDb+.1f))<1e-6f);
}
static void testBroadcastBusDynamics(){
 using D=pulse::BroadcastBusDynamics;constexpr double pi=3.14159265358979323846,rate=48000.0;
 auto amp=[&](const std::vector<float>& x,double f,size_t from,size_t to){double re=0,im=0;for(size_t i=from;i<to;++i){re+=x[i]*std::cos(2*pi*f*i/rate);im-=x[i]*std::sin(2*pi*f*i/rate);}return 2*std::sqrt(re*re+im*im)/(double)(to-from);};
 auto run=[&](D& d,std::vector<float>& l,std::vector<float>& r,D::Settings s){for(size_t i=0;i<l.size();i+=256)d.process(l.data()+i,r.data()+i,(int)std::min<size_t>(256,l.size()-i),rate,s);};
 const int look=D::lookaheadSamples(rate);assert(look==240);
 // Off: an exact copy, delayed by the fixed look-ahead (A/V sync does not change when it is toggled).
 {std::vector<float> l(4096),r(4096);for(int i=0;i<4096;++i){l[(size_t)i]=(float)std::sin(i*.37);r[(size_t)i]=(float)std::cos(i*.11);}auto l0=l,r0=r;D d;run(d,l,r,{});
  for(int i=0;i<4096;++i){const float el=i<look?0.f:l0[(size_t)(i-look)],er=i<look?0.f:r0[(size_t)(i-look)];assert(l[(size_t)i]==el&&r[(size_t)i]==er);}}
 // On, but nothing over threshold: the two bands sum back flat from 30 Hz to 15 kHz.
 for(double f:{30.,60.,120.,250.,1000.,5000.,15000.}){const int N=(int)rate;std::vector<float> l((size_t)N),r((size_t)N);for(int i=0;i<N;++i)l[(size_t)i]=r[(size_t)i]=(float)(.05*std::sin(2*pi*f*i/rate));
  D d;D::Settings s;s.enabled=true;s.lowThresholdDb=0;s.glueThresholdDb=0;run(d,l,r,s);assert(std::abs(20*std::log10(amp(l,f,(size_t)N/2,(size_t)N)/.05))<.01);}
 // Bass stays clean while the low band is reducing (about 7 dB on a -6 dBFS note).
 for(auto [f,limit]:{std::pair<double,double>{30.,.2},{60.,.08},{100.,.05}}){const int N=(int)rate*3;std::vector<float> l((size_t)N),r((size_t)N);for(int i=0;i<N;++i)l[(size_t)i]=r[(size_t)i]=(float)(.5*std::sin(2*pi*f*i/rate));
  D d;D::Settings s;s.enabled=true;run(d,l,r,s);assert(d.low.reductionDb<-4.f);
  double h=0;for(int k=2;k<=8;++k){double a=amp(l,f*k,(size_t)N/2,(size_t)N);h+=a*a;}assert(100*std::sqrt(h)/amp(l,f,(size_t)N/2,(size_t)N)<limit);}
 // Kick, bass and a voice: at about the same loudness, the voice dips far less under each kick
 // with the compressor ahead of the limiter than with the limiter alone.
 {const int N=(int)rate*8;std::vector<float> src((size_t)N);for(int i=0;i<N;++i){double tk=std::fmod(i/rate,.5);src[(size_t)i]=(float)(std::exp(-tk*18)*std::sin(2*pi*55*tk)+.25*std::sin(2*pi*82*i/rate)+.12*(std::sin(2*pi*440*i/rate)+.5*std::sin(2*pi*880*i/rate)+.3*std::sin(2*pi*1320*i/rate)));}
  auto measure=[&](bool on,float driveDb,float makeupDb,double& levelDb,double& dipDb){std::vector<float> l((size_t)N),r((size_t)N);const float g=std::pow(10.f,driveDb/20);for(int i=0;i<N;++i)l[(size_t)i]=r[(size_t)i]=src[(size_t)i]*g;
   D d;D::Settings s;s.enabled=on;s.makeupDb=makeupDb;pulse::BroadcastTruePeakLimiter lim;lim.prepare();
   for(int i=0;i<N;i+=256){const int n=std::min(256,N-i);d.process(l.data()+i,r.data()+i,n,rate,s);lim.process(l.data()+i,r.data()+i,n,rate,-1.f,100.f,true);}
   double sum=0;for(int i=N/2;i<N;++i)sum+=l[(size_t)i]*l[(size_t)i];levelDb=10*std::log10(sum/(N/2));
   double lo=1e9,hi=0;for(int w=N/2;w+480<N;w+=480){double a=amp(l,440,(size_t)w,(size_t)w+480);lo=std::min(lo,a);hi=std::max(hi,a);}dipDb=20*std::log10(hi/lo);};
  double limLevel,limDip,compLevel,compDip;measure(false,4.f,0.f,limLevel,limDip);measure(true,8.f,3.f,compLevel,compDip);
  assert(compLevel>limLevel-.5&&compDip<limDip-2.5);}
 // Switching on and off is smooth (20 ms crossfade) and settles back to the exact delayed copy.
 {const int N=48000;std::vector<float> l((size_t)N),r((size_t)N);for(int i=0;i<N;++i)l[(size_t)i]=r[(size_t)i]=(float)(.5*std::sin(2*pi*200*i/rate));auto l0=l;D d;D::Settings s;
  for(int i=0;i<N;i+=256){s.enabled=(i/256)%40>=10&&(i/256)%40<30;d.process(l.data()+i,r.data()+i,std::min(256,N-i),rate,s);}
  float jump=0;for(int i=1;i<N;++i)jump=std::max(jump,std::abs(l[(size_t)i]-l[(size_t)i-1]));assert(jump<.05f);   // a 200 Hz sine at 0.5 moves at most 0.013 per sample
  for(int i=N-1000;i<N;++i)assert(std::isfinite(l[(size_t)i]));}
 // Out-of-range or non-finite settings are clamped.
 {D::Settings s;s.lowThresholdDb=NAN;s.glueThresholdDb=-90.f;s.makeupDb=99.f;s=D::sanitise(s);assert(s.lowThresholdDb==-18.f&&s.glueThresholdDb==D::minThresholdDb&&s.makeupDb==D::maxMakeupDb);}
}
static void testBroadcastTruePeakLimiter(){
 pulse::BroadcastTruePeakLimiter limiter;limiter.prepare();
 constexpr int latency=pulse::BroadcastTruePeakLimiter::latencySamples;
 std::array<float,latency+2> left{},right{};
 left[0]=.25f;right[0]=-.125f;
 limiter.process(left.data(),right.data(),(int)left.size(),48000,-1.f,100.f,true);
 for(int i=0;i<latency;++i)assert(left[(size_t)i]==0.f&&right[(size_t)i]==0.f);
 assert(std::abs(left[(size_t)latency]-.25f)<.00001f&&std::abs(right[(size_t)latency]+.125f)<.00001f);
 limiter.reset();
 pulse::OversampledPeak4x detector;detector.prepare();
 constexpr double pi=3.14159265358979323846,rate=48000.0;
 float measuredInput=0.f;double measuredOutput=0;std::array<float,128> l{},r{};
 for(int block=0;block<200;++block){
  for(int i=0;i<128;++i){int n=block*128+i;l[(size_t)i]=1.2f*std::sin(2*pi*12000*n/rate+pi/4);r[(size_t)i]=0.f;
   measuredInput=std::max(measuredInput,detector.process(l[(size_t)i],0.f));}
  limiter.process(l.data(),r.data(),128,rate,-1.f,100.f,true);
  limiter.measureOutput(l.data(),r.data(),128);
  for(int i=0;i<128;++i){assert(std::isfinite(l[(size_t)i])&&r[(size_t)i]==0.f);measuredOutput=std::max(measuredOutput,(double)std::abs(l[(size_t)i]));}
 }
 // Discrete samples are < -1 dBFS, but reconstructed intersample peaks exceed 0 dBFS.
 assert(measuredInput>1.1f&&measuredInput<1.25f);
 assert(limiter.gain<.9f&&limiter.heldPostPeak<.92f&&measuredOutput<.9);
 limiter.reset();assert(limiter.heldPostPeak==0.f&&limiter.gain==1.f);
 l.fill(0);r.fill(0);limiter.process(l.data(),r.data(),128,rate,-1.f,100.f,true);
 for(int i=0;i<128;++i)assert(l[(size_t)i]==0.f&&r[(size_t)i]==0.f);
 // Reproducible transient-rich stereo input also stays below the guard ceiling.
 limiter.reset();std::uint32_t seed=0x12345678u;
 for(int block=0;block<256;++block){
  for(int i=0;i<128;++i){seed=seed*1664525u+1013904223u;l[(size_t)i]=1.7f*((seed>>8)&0xffff)/65535.f-.85f;
   seed=seed*1664525u+1013904223u;r[(size_t)i]=1.7f*((seed>>8)&0xffff)/65535.f-.85f;}
  limiter.process(l.data(),r.data(),128,rate,-1.f,100.f,true);
  limiter.measureOutput(l.data(),r.data(),128);
 }
 assert(limiter.heldPostPeak<.92f);
 // Limiting must not distort: a 60 Hz bass note driven about 6 dB over the ceiling stays clean
 // (the stepped gain with a 1 ms hold measured 1.2 % THD here).
 {constexpr int N=48000*3;std::vector<float> bl(N),br(N);for(int i=0;i<N;++i)bl[(size_t)i]=br[(size_t)i]=(float)(1.78*std::sin(2*pi*60*i/rate));
  pulse::BroadcastTruePeakLimiter bass;bass.prepare();for(int i=0;i<N;i+=256)bass.process(bl.data()+i,br.data()+i,std::min(256,N-i),rate,-1.f,100.f,true);
  auto amp=[&](double f){double re=0,im=0;for(int i=N/2;i<N;++i){re+=bl[(size_t)i]*std::cos(2*pi*f*i/rate);im-=bl[(size_t)i]*std::sin(2*pi*f*i/rate);}return 2*std::sqrt(re*re+im*im)/(N/2);};
  double h=0;for(int k=2;k<=8;++k){double a2=amp(60.0*k);h+=a2*a2;}assert(100*std::sqrt(h)/amp(60)<.1);}
 // Independent true-peak check (16x, 128-tap Kaiser interpolation, not the limiter's own detector):
 // full-band noise and an abrupt 19 kHz tone stay at or below -1 dBTP at 44.1, 48 and 96 kHz.
 {auto truePeakDb=[&](const std::vector<float>& x){constexpr int half=64,over=16;double best=0;auto i0=[](double v){double s2=1,t=1;for(int k=1;k<40;++k){t*=(v/(2*k))*(v/(2*k));s2+=t;}return s2;};
   std::vector<double> h((size_t)over*2*half);for(int f=0;f<over;++f)for(int k=-half;k<half;++k){double t=k-(double)f/over;double u=t/half;h[(size_t)(f*2*half+k+half)]=(std::abs(t)<1e-12?1:std::sin(pi*t)/(pi*t))*(std::abs(u)>=1?0:i0(9*std::sqrt(1-u*u))/i0(9));}
   for(size_t n=half;n+half<x.size();++n)for(int f=0;f<over;++f){double v=0;for(int k=-half;k<half;++k)v+=h[(size_t)(f*2*half+k+half)]*x[n-(size_t)k];best=std::max(best,std::abs(v));}
   return 20*std::log10(best);};
  for(double fs:{44100.0,48000.0,96000.0}){const int N=(int)fs/2;std::vector<float> nl((size_t)N),nr((size_t)N),tl((size_t)N),tr((size_t)N);std::uint32_t noise=0x2468aceu;
   for(int i=0;i<N;++i){noise=noise*1664525u+1013904223u;nl[(size_t)i]=1.6f*(((noise>>8)&0xffff)/32767.5f-1.f);noise=noise*1664525u+1013904223u;nr[(size_t)i]=1.6f*(((noise>>8)&0xffff)/32767.5f-1.f);
    tl[(size_t)i]=(float)(1.41*std::sin(2*pi*19000*i/fs+.3));tr[(size_t)i]=-tl[(size_t)i];}
   for(auto* pair:{&nl,&tl}){auto& L=*pair;auto& Rr=pair==&nl?nr:tr;pulse::BroadcastTruePeakLimiter tp;tp.prepare();
    for(int i=0;i<N;i+=256)tp.process(L.data()+i,Rr.data()+i,std::min(256,N-i),fs,-1.f,100.f,true);
    assert(truePeakDb(L)<=-1.0&&truePeakDb(Rr)<=-1.0);}}}
}
static void testDelayPlan(){
 auto p=pulse::DelayPlan<3,2>::calculate({10,40,8},{0,0,1},{20,5},0,100);
 assert(p.valid&&p.total==60&&p.channelDelay[0]==30&&p.channelDelay[1]==0&&p.busDelay[1]==47&&p.playbackDelay==60);
 assert((!pulse::DelayPlan<3,2>::calculate({10,40,8},{0,0,1},{20,5},0,50).valid));
 pulse::StereoAlignDelay d;d.prepare(64);assert(d.configure(3));float l[]={1,0,0,0,0},r[]={.5f,0,0,0,0};d.process(l,r,5);assert(l[0]==0&&l[3]==1&&r[3]==.5f);assert(!d.configure(65));
 // Broadcast A/V sync remains sample-exact across callback block boundaries.
 pulse::StereoAlignDelay av;av.prepare(24);assert(av.configure(6));
 float a1[]={1,2,3,4},b1[]={-1,-2,-3,-4};av.process(a1,b1,4);
 for(int i=0;i<4;++i)assert(a1[i]==0&&b1[i]==0);
 float a2[]={5,6,7,8},b2[]={-5,-6,-7,-8};av.process(a2,b2,4);
 assert(a2[0]==0&&a2[1]==0&&a2[2]==1&&a2[3]==2);
 assert(b2[0]==0&&b2[1]==0&&b2[2]==-1&&b2[3]==-2);
 assert(av.configure(0));float a3[]={9},b3[]={-9};av.process(a3,b3,1);assert(a3[0]==9&&b3[0]==-9);
}
static void testCallbackDeadline(){
 pulse::CallbackDeadline meter;
 // 480 frames at 48 kHz have a 10 ms buffer deadline.
 meter.record(.002,480,48000);assert(meter.latestPermille==200&&meter.peakPermille==200&&meter.missedDeadlines==0);
 meter.record(.012,480,48000);assert(meter.latestPermille==1200&&meter.peakPermille==1200&&meter.missedDeadlines==1);
 meter.record(.001,480,48000);assert(meter.latestPermille==100&&meter.peakPermille==1200&&meter.missedDeadlines==1);
 meter.record(-1,480,48000);meter.record(.1,0,48000);meter.record(.1,480,0);assert(meter.missedDeadlines==1);
 meter.record(1e6,480,48000);assert(meter.peakPermille==100000&&meter.missedDeadlines==2);
 meter.reset();assert(meter.latestPermille==0&&meter.peakPermille==0&&meter.missedDeadlines==0);
 assert(meter.callbacks==0&&meter.maxMicros==0&&meter.percentile(.99)==0);
 // PH2-01 distribution: 990 callbacks at 20%, 9 at 65%, 1 at 120% of the deadline.
 for(int i=0;i<990;++i)meter.record(.002,480,48000);
 for(int i=0;i<9;++i)meter.record(.00655,480,48000);
 meter.record(.012,480,48000);
 assert(meter.callbacks==1000&&meter.missedDeadlines==1&&meter.maxMicros==12000);
 assert(meter.percentile(.5)==21&&meter.percentile(.99)==21&&meter.percentile(.999)==66&&meter.percentile(1)==121);
 meter.record(5.0,480,48000);assert(meter.histogram[pulse::CallbackDeadline::bins-1]==1&&meter.percentile(1)==pulse::CallbackDeadline::bins);
 // Start intervals: on time, then a start 2 periods late (callback itself was short).
 meter.reset();const std::int64_t t0=1000000000,period=10000000;
 meter.recordStart(t0,480,48000);assert(meter.peakIntervalPermille==0);
 meter.recordStart(t0+period,480,48000);assert(meter.peakIntervalPermille==1000&&meter.lateStarts==0);
 meter.recordStart(t0+3*period,480,48000);assert(meter.peakIntervalPermille==2000&&meter.lateStarts==1);
 meter.recordStart(t0+3*period,480,48000);assert(meter.lateStarts==1);   // non-increasing time ignored
 meter.reset();assert(meter.lastStartNs==0&&meter.lateStarts==0&&meter.peakIntervalPermille==0);
}
static void testAutoMixControl(){
 using pulse::AutoMixControl;
 assert(AutoMixControl::targetDb(3,4,false)==-17.f);
 assert(AutoMixControl::targetDb(7,2,true)==AutoMixControl::targetDb(7,2,false)-3.f);
 assert(AutoMixControl::targetDb(2,2,true)==AutoMixControl::targetDb(2,2,false));
 // No signal must never cause gain to rise; all proposals stay near the human anchor.
 assert(AutoMixControl::propose(.5f,0.f,3,4,false)==.5f);
 float down=AutoMixControl::propose(.5f,.9f,7,4,true);
 float up=AutoMixControl::propose(.5f,.0033f,3,4,false);
 assert(down>=.5f*AutoMixControl::gainForDb(-6.f)-.00001f&&down<=.5f);
 assert(up<=.5f*AutoMixControl::gainForDb(3.f)+.00001f);
 assert(AutoMixControl::ride(.5f,1.f,true)==.5f);
 assert(AutoMixControl::ride(.5f,.1f,false)<.5f);
 assert(AutoMixControl::ride(.5f,1.f,false)>.5f);
 assert(AutoMixControl::ride(.5f,.5f,false)==.5f);
}
static void testChannelColours(){
 assert(pulse::channelPaletteSize==12);
 for(auto colour:pulse::channelPalette)assert(pulse::validChannelColour(colour));
 assert(pulse::defaultChannelColour(3)==pulse::channelPalette[0]);
 assert(pulse::defaultChannelColour(2)==pulse::channelPalette[1]);
 assert(pulse::defaultChannelColour(4)==pulse::channelPalette[2]);
 assert(pulse::defaultChannelColour(5)==pulse::channelPalette[6]);
 assert(pulse::defaultChannelColour(1,0)==pulse::channelPalette[6]);
 assert(pulse::defaultChannelColour(1,1)==pulse::channelPalette[7]);
 assert(!pulse::validChannelColour(0x0055cb92u));
}
static void testInputAutoPatch(){
 auto plan=pulse::planInputAutoPatch({-1,0,-1,4,-1},{-1,-1,2,-1,-1},6);
 assert((plan==std::vector<int>{1,-1,-1,-1,3}));
 assert((pulse::planInputAutoPatch({-1,-1,-1,-1},{-1,-1,-1,-1},2)==std::vector<int>{0,1,-1,-1}));
 assert((pulse::planInputAutoPatch({-1,2},{-1,-1},0)==std::vector<int>{-1,-1}));
 assert((pulse::planInputAutoPatch({-1,-1},{-1},4)==std::vector<int>{-1,-1}));
}
static void testSpectrumCapture(){
 pulse::SpectrumCapture capture;
 pulse::SpectrumCapture::Frame frame;
 std::array<float,pulse::SpectrumCapture::frameSize> left{},right{};
 left.fill(.25f);
 right.fill(-.5f);
 capture.push(left.data(),right.data(),1024,48000);
 assert(!capture.read(frame));
 capture.request();
 capture.push(left.data(),right.data(),256,44100);
 capture.push(left.data(),right.data(),768,48000);
 assert(!capture.read(frame));
 capture.push(left.data(),right.data(),256,48000);
 assert(capture.read(frame)&&frame.rate==48000);
 assert(frame.channels[0].front()==.25f&&frame.channels[1].back()==-.5f);
 assert(!capture.read(frame));
}

static void testMixAnalysis(){
 using namespace pulse::mixai;
 auto ch=[](int role,float peakDb,std::array<float,3> band){ChannelMetrics c;c.name="Ch";c.role=role;c.peak=std::pow(10.f,peakDb/20.f);c.meanSquare=c.peak*c.peak*.1f;c.band=band;return c;};
 MasterMetrics quiet;
 auto has=[](const std::vector<Suggestion>& v,Action a,int channel){for(auto& s:v)if(s.action==a&&s.channel==channel)return &s;return (const Suggestion*)nullptr;};
 // Clipping input: trim down to leave 6 dB headroom, rounded to 0.5 dB, highest priority.
 {auto v=evaluate({ch(general,-.3f,{1,1,1})},quiet);auto* s=has(v,Action::setTrim,0);assert(s&&s->priority==0&&std::abs(s->value+5.5f)<.01f&&s->previous==0.f);}
 // Silent, muted and locked channels produce nothing.
 {auto a=ch(general,-60.f,{1,1,1});auto b=ch(general,-.1f,{1,1,1});b.muted=true;auto c=ch(general,-.1f,{1,1,1});c.locked=true;assert(evaluate({a,b,c},quiet).empty());}
 // Quiet input: raise trim, capped at +12 dB.
 {auto v=evaluate({ch(general,-45.f,{1,1,1})},quiet);auto* s=has(v,Action::setTrim,0);assert(s&&std::abs(s->value-12.f)<.01f&&s->priority==2);}
 // Voice with low-end build-up and no HPF: speech 120 Hz, vocal 100 Hz; not when HPF is already on.
 {auto sp=ch(speech,-12.f,{6,3,1});auto vo=ch(leadVocal,-12.f,{6,3,1});auto on=ch(leadVocal,-12.f,{6,3,1});on.highPassHz=90;
  auto v=evaluate({sp,vo,on},quiet);assert(has(v,Action::setHighPass,0)->value==120.f&&has(v,Action::setHighPass,1)->value==100.f&&!has(v,Action::setHighPass,2));}
 // Keys need a stronger low share than voices; bass and drums are never high-passed.
 {auto v=evaluate({ch(keysGuitar,-12.f,{5,4,1}),ch(keysGuitar,-12.f,{7,2,1}),ch(bass,-12.f,{9,1,0}),ch(drums,-12.f,{9,1,0})},quiet);
  assert(!has(v,Action::setHighPass,0)&&has(v,Action::setHighPass,1)&&!has(v,Action::setHighPass,2)&&!has(v,Action::setHighPass,3));}
 // Bright voice: de-esser suggested only when it is off and the tone section is active.
 {auto a=ch(leadVocal,-12.f,{1,4,6});auto b=a;b.deEssDb=-30;auto c=a;c.toneBypass=true;auto v=evaluate({a,b,c},quiet);
  assert(has(v,Action::setDeEss,0)&&has(v,Action::setDeEss,0)->value==-30.f&&!has(v,Action::setDeEss,1)&&!has(v,Action::setDeEss,2));}
 // Masking: loud keys midrange against a quieter vocal gives a bounded presence cut on EQ band 7.
 {auto vo=ch(leadVocal,-12.f,{.1f,.1f,.05f});auto k=ch(keysGuitar,-12.f,{.2f,4.f,.2f});auto v=evaluate({vo,k},quiet);auto* s=has(v,Action::setPresenceCut,1);
  assert(s&&s->value<0.f&&s->value>=-3.f);k.presenceGainDb=-1.f;assert(!has(evaluate({vo,k},quiet),Action::setPresenceCut,1));}
 // Master: true peak over -1 dBTP with the limiter off; loudness outside +-3 LU is advisory only.
 {MasterMetrics m;m.active=true;m.truePeakDb=-.2f;m.shortLufs=-12.f;m.targetLufs=-18.f;auto v=evaluate({},m);
  assert(has(v,Action::enableLimiter,-1)&&v.front().priority==0);bool info=false;for(auto& s:v)info|=s.key=="m:lufs"&&!s.canApply();assert(info);
  m.limiterOn=true;m.shortLufs=-19.f;assert(evaluate({},m).empty());m.active=false;m.limiterOn=false;m.truePeakDb=3.f;assert(evaluate({},m).empty());}
 // Sorted by priority: protection first.
 {auto v=evaluate({ch(general,-45.f,{1,1,1}),ch(general,-.1f,{1,1,1})},quiet);assert(v.size()==2&&v[0].priority==0&&v[1].priority==2);}
 // Analyzer timing: shown after 1.5 s, held 3 s after clearing, dismiss and apply hide it.
 {Analyzer a;std::vector<ChannelMetrics> hot{ch(general,-.1f,{1,1,1})},calm{ch(general,-12.f,{1,1,1})};
  assert(a.update(hot,quiet,1.0).empty());assert(a.update(hot,quiet,.6).size()==1);
  assert(a.update(calm,quiet,2.0).size()==1);assert(a.update(calm,quiet,1.1).empty());
  a.update(hot,quiet,2.0);assert(a.current().size()==1);a.dismiss(a.current()[0].key);assert(a.update(hot,quiet,1.0).empty());
  a.update(calm,quiet,2.0);assert(a.update(calm,quiet,2.0).empty());assert(a.update(hot,quiet,1.0).empty()&&a.update(hot,quiet,1.0).size()==1); // steps are capped at 2 s // dismissal ends when the condition clears
  a.applied(a.current()[0].key);assert(a.current().empty());assert(a.update(hot,quiet,1.0).empty());
  // a brief blip never reaches the screen
  Analyzer b;assert(b.update(hot,quiet,.5).empty()&&b.update(calm,quiet,.5).empty()&&b.update(hot,quiet,.5).empty()&&b.update(calm,quiet,2).empty()&&b.update(hot,quiet,.5).empty());}
}
static void testLaunchQuantize(){
 using namespace pulse::launch;
 // 120 BPM 4/4: beat 0.5 s, bar 2 s. Boundaries are strictly after "now".
 assert(boundaryAfter(3.1,120,4,Quantize::Immediate)==3.1);
 assert(std::abs(boundaryAfter(3.1,120,4,Quantize::Beat)-3.5)<1e-9);
 assert(std::abs(boundaryAfter(3.1,120,4,Quantize::Bar)-4.0)<1e-9);
 assert(std::abs(boundaryAfter(4.0,120,4,Quantize::Bar)-6.0)<1e-9);
 assert(std::abs(boundaryAfter(0.0,120,4,Quantize::Beat)-0.5)<1e-9);
 assert(std::abs(boundaryAfter(3.1,120,4,Quantize::Section,9.0)-9.0)<1e-9);
 assert(std::abs(boundaryAfter(3.1,120,4,Quantize::Section,3.0)-4.0)<1e-9);   // section already ended: next bar
 assert(std::abs(boundaryAfter(1.0,90,3,Quantize::Bar)-2.0)<1e-9);           // 3/4 at 90: bar = 2 s
 {// tempo map: constant map matches the constant-tempo function exactly
  TempoMap c;c.bpm=120;c.beatsPerBar=4;
  for(double t:{0.0,0.3,3.1,4.0,7.99,123.456})for(auto q:{Quantize::Beat,Quantize::Bar,Quantize::Immediate})assert(boundaryAfter(t,c,q)==boundaryAfter(t,120,4,q));
  assert(boundaryAfter(3.1,c,Quantize::Section,9.0)==9.0);
  // 120 bpm 4/4 for bars 1-4 (8 s), then 60 bpm 3/4 from bar 5 (bar = 3 s), then 240 bpm 4/4 from bar 7
  TempoMap m=c;assert(m.set(5,60,3));assert(m.set(7,240,4));assert(!m.set(1,100,4));assert(!m.set(9,10,4));assert(m.count==2);
  assert(m.segment(1).start==8.0&&m.segment(2).start==14.0);
  assert(std::abs(m.secondsAtBar(5)-8.0)<1e-12&&std::abs(m.secondsAtBar(6)-11.0)<1e-12&&std::abs(m.secondsAtBar(7)-14.0)<1e-12&&std::abs(m.secondsAtBar(8)-15.0)<1e-12);
  assert(boundaryAfter(3.1,m,Quantize::Bar)==4.0);                    // before the change: unchanged
  assert(boundaryAfter(7.6,m,Quantize::Beat)==8.0);                   // a change is a beat boundary
  assert(boundaryAfter(7.9,m,Quantize::Bar)==8.0);
  assert(std::abs(boundaryAfter(8.2,m,Quantize::Beat)-9.0)<1e-9);     // 60 bpm beats
  assert(std::abs(boundaryAfter(8.2,m,Quantize::Bar)-11.0)<1e-9);     // 3/4 bar at 60 bpm
  assert(std::abs(boundaryAfter(12.5,m,Quantize::Bar)-14.0)<1e-9);    // capped at the next change
  assert(std::abs(boundaryAfter(14.1,m,Quantize::Beat)-14.25)<1e-9);  // 240 bpm
  assert(std::abs(boundaryAfter(14.1,m,Quantize::Section,20.0)-20.0)<1e-9);
  int bar=0,beat=0;m.barBeatAt(9.5,bar,beat);assert(bar==5&&beat==2);m.barBeatAt(14.6,bar,beat);assert(bar==7&&beat==3);m.barBeatAt(15.1,bar,beat);assert(bar==8&&beat==1);m.barBeatAt(3.9,bar,beat);assert(bar==2&&beat==4);
  assert(m.tempoAt(10.0)==60.0&&m.beatsAt(10.0)==3&&m.tempoAt(1.0)==120.0);
  assert(m.remove(5)&&m.count==1&&m.changes[0].bar==7&&std::abs(m.secondsAtBar(7)-12.0)<1e-12);
  SharedTempo shared;shared.write(m);TempoMap copy;assert(shared.read(copy)&&copy==m);
 }
 assert(barAt(0,120,4)==1&&barAt(1.999,120,4)==1&&barAt(2.0,120,4)==2&&barAt(33.0,120,4)==17);
 assert(quantizeFromInt(9)==Quantize::Section&&quantizeFromInt(-2)==Quantize::Immediate);
 // Block split: boundary 100 samples into a 256-sample block; jump to 10 s.
 PendingCue cue;std::vector<std::pair<int,int>> parts;double seekTo=-1;
 auto render=[&](int o,int c){parts.push_back({o,c});};auto seek=[&](double t){seekTo=t;};
 const double rate=48000,pos=1.0;
 assert(renderWithCue(cue,true,pos,rate,256,render,seek)==-1&&parts.size()==1&&parts[0].second==256); // nothing armed
 parts.clear();auto id=cue.arm(pos+100.0/rate,10.0);assert(cue.armed()&&!cue.fired(id));
 assert(renderWithCue(cue,false,pos,rate,256,render,seek)==-1&&!cue.fired(id));                     // stopped: waits
 parts.clear();
 assert(renderWithCue(cue,true,pos,rate,256,render,seek)==100);
 assert(parts.size()==2&&parts[0]==std::make_pair(0,100)&&parts[1]==std::make_pair(100,156)&&seekTo==10.0);
 assert(cue.fired(id)&&!cue.armed());
 // Boundary beyond this block: untouched. Already passed (late): fires at 0.
 parts.clear();seekTo=-1;id=cue.arm(pos+1.0,-1);
 assert(renderWithCue(cue,true,pos,rate,256,render,seek)==-1&&parts.size()==1&&!cue.fired(id));
 parts.clear();
 assert(renderWithCue(cue,true,pos+2.0,rate,256,render,seek)==0&&parts.size()==1&&parts[0]==std::make_pair(0,256)&&seekTo==-1&&cue.fired(id));
 // Cancel and re-arm: the old id never reports fired.
 auto a=cue.arm(5.0,-1);auto b=cue.arm(6.0,-1);assert(a!=b);cue.cancel();assert(!cue.armed());
 parts.clear();assert(renderWithCue(cue,true,7.0,rate,256,render,seek)==-1&&!cue.fired(a)&&!cue.fired(b));
}
static void testBroadcastAutomation(){
 using namespace pulse::bcauto;
 Lanes L;L.resize(2);float db;bool m;
 assert(!L.has(0)&&!L.valueAt(0,1.0,db,m));
 // Write a pass 1..3 s at 30 Hz: ramp -20 -> -10 dB, mute from 2.5 s.
 for(int k=0;k<=60;++k){double t=1.0+k/30.0;assert(L.write(0,t,-20.f+10.f*(float)(k/60.0),t>=2.5,"Pastor"));}
 assert(L.writing(0));const int raw=(int)L.lane(0)->points.size();L.endPass(0);assert(!L.writing(0));
 const int thin=(int)L.lane(0)->points.size();assert(thin<raw&&thin<=5);           // straight ramp collapses
 assert(L.valueAt(0,2.0,db,m)&&std::abs(db+15.f)<.1f&&!m);
 assert(L.valueAt(0,2.6,db,m)&&m);
 assert(L.valueAt(0,0.0,db,m)&&std::abs(db+20.f)<1e-4f&&!m);                       // before first point: first value
 assert(L.valueAt(0,9.0,db,m)&&std::abs(db+10.f)<1e-4f&&m);                        // after last: last value
 // Overwrite 1.5..2.0 s at -30 dB; outside that stretch the old curve stays.
 for(int k=0;k<=15;++k)L.write(0,1.5+k/30.0,-30.f,false);L.endPass(0);
 assert(L.valueAt(0,1.75,db,m)&&std::abs(db+30.f)<1e-3f);
 assert(L.valueAt(0,1.0,db,m)&&std::abs(db+20.f)<1e-3f);
 assert(L.valueAt(0,2.9,db,m)&&std::abs(db+10.5f)<.1f&&m);
 // A jump backwards starts a new pass instead of erasing everything between.
 const int before=(int)L.lane(0)->points.size();L.write(0,2.8,-6.f,true);L.write(0,0.5,-6.f,false);L.endAllPasses();
 assert((int)L.lane(0)->points.size()==before+2);
 // Rejects bad input; clamps range.
 assert(!L.write(5,1.0,0.f,false)&&!L.write(1,-1.0,0.f,false)&&!L.write(1,1.0,std::nanf(""),false));
 assert(L.write(1,1.0,40.f,false)&&L.valueAt(1,1.0,db,m)&&db==maxDb);L.endAllPasses();
 // Encode/decode round trip and strict decoding.
 std::vector<Point> back;assert(Lanes::decode(Lanes::encode(L.lane(0)->points),back)&&back.size()==L.lane(0)->points.size());
 for(std::size_t i=0;i<back.size();++i)assert(std::abs(back[i].t-L.lane(0)->points[i].t)<1e-6&&std::abs(back[i].db-L.lane(0)->points[i].db)<.01f&&back[i].mute==L.lane(0)->points[i].mute);
 assert(Lanes::decode("",back)&&back.empty());
 assert(!Lanes::decode("1:0:0 0.5:0:0",back)&&!Lanes::decode("1:0:2",back)&&!Lanes::decode("1:99:0",back)&&!Lanes::decode("x",back)&&!Lanes::decode("1:0:0z",back));
 // Reconcile keeps lanes with their channel names across reordering.
 L.reconcile({"Choir","Pastor","New"});assert(L.size()==3&&!L.has(0)&&L.has(1)&&!L.has(2)&&L.lane(1)->name=="Pastor");
 L.clear(1);assert(!L.has(1));
 {// Pan: written, interpolated, thinned with gain, encoded only when non-zero, decodes old 3-field points.
  Lanes P;P.resize(1);float pdb,pan;bool pm;
  for(int k=0;k<=30;++k){double t=k/30.0;assert(P.write(0,t,-6.f,false,-1.f+2.f*(float)(k/30.0),"Vox"));}
  P.endPass(0);assert(P.lane(0)->points.size()<=3);
  assert(P.valueAt(0,.5,pdb,pm,pan)&&std::abs(pan)<.02f&&std::abs(pdb+6.f)<1e-3f);
  assert(P.valueAt(0,1.0,pdb,pm,pan)&&std::abs(pan-1.f)<1e-4f);
  assert(!P.write(0,2.0,0.f,false,std::nanf(""),"Vox"));
  std::vector<Point> q;assert(Lanes::decode(Lanes::encode(P.lane(0)->points),q)&&q.size()==P.lane(0)->points.size()&&std::abs(q.back().pan-1.f)<1e-3f);
  assert(Lanes::decode("1.0:-3.00:0 2.0:-3.00:1:-0.500",q)&&q.size()==2&&q[0].pan==0.f&&std::abs(q[1].pan+.5f)<1e-6f);
  assert(!Lanes::decode("1:0:0:2",q)&&!Lanes::decode("1:0:0:0.5x",q)&&!Lanes::decode("1:0:0:0.5:1",q));
  assert(Lanes::encode({{1.0,-3.f,false,0.f}})=="1.000000:-3.00:0");                // unchanged format without pan
  // Editing: add, replace, move between neighbours, remove, clear a range, find.
  Lanes E;E.resize(1);
  assert(E.setPoint(0,{1.0,-10.f,false,0.f})&&E.setPoint(0,{3.0,-20.f,false,.5f})&&E.setPoint(0,{2.0,-15.f,true,0.f}));
  assert(E.lane(0)->points.size()==3&&E.lane(0)->points[1].t==2.0);
  assert(E.setPoint(0,{2.0,-12.f,false,0.f})&&E.lane(0)->points.size()==3&&E.lane(0)->points[1].db==-12.f);
  assert(E.setPoint(0,{4.0,99.f,false,9.f})&&E.lane(0)->points.back().db==maxDb&&E.lane(0)->points.back().pan==1.f);
  assert(E.movePoint(0,1,9.0,-30.f,0.f)&&E.lane(0)->points[1].t<3.0&&E.lane(0)->points[1].t>2.99&&E.lane(0)->points[1].db==-30.f);  // stays before its neighbour
  assert(E.pointNear(0,1.02,.05)==0&&E.pointNear(0,1.2,.05)==-1);
  assert(E.removePoint(0,0)&&E.lane(0)->points.size()==3&&!E.removePoint(0,7));
  assert(E.clearRange(0,2.5,3.5)==2&&E.lane(0)->points.size()==1);
  E.write(0,10.0,0.f,false);assert(!E.setPoint(0,{11.0,0.f,false,0.f}));E.endAllPasses();   // not while a pass is recording
 }
 // Ride journal: one snapshot a second; "before riding" and N seconds ago.
 RideJournal J;assert(!J.at(10,30));
 J.record(0,{1.f});assert(!J.active()&&!J.at(0,-1));
 J.markStart(100,{.5f,.5f});
 for(int s=101;s<=160;++s)J.record(s,{(float)s,(float)s});
 J.record(160.5,{9.f,9.f});                                                         // under a second: ignored
 assert(J.at(160,-1)&&(*J.at(160,-1))[0]==.5f);
 assert(J.at(160,10)&&(*J.at(160,10))[0]==150.f);
 assert(J.at(160,60)&&(*J.at(160,60))[0]==.5f);
 assert(!J.at(160,120));                                                             // before the journal began
 for(int s=161;s<=400;++s)J.record(s,{(float)s});assert(!J.at(400,200)&&J.at(400,170));
 J.stop();assert(!J.active());
}
static void testChannelSpectrum(){
 using namespace pulse::spectrum;
 Analyzer fft;std::vector<float> x(fftSize);const double rate=48000;
 auto sine=[&](double hz,float a){for(int i=0;i<fftSize;++i)x[(size_t)i]=a*(float)std::sin(6.283185307179586*hz*i/rate);};
 // A sine's power lands in its band and matches the time-domain mean square.
 const double tests[][2]={{50,0},{1000,4},{3000,6},{7000,7},{12000,8}};
 for(auto& t:tests){sine(t[0],.5f);auto r=fft.analyze(x.data(),fftSize,rate);assert(r.valid);
  const int band=(int)t[1];assert(r.share(band,band)>.95f);
  assert(std::abs(r.total()-r.meanSquare)/r.meanSquare<.08f);
  assert(std::abs(r.centroidHz-(float)t[0])<(float)t[0]*.05f+30.f);}
 // Two tones: shares follow their powers.
 for(int i=0;i<fftSize;++i)x[(size_t)i]=(float)(.5*std::sin(6.283185307179586*100*i/rate)+.25*std::sin(6.283185307179586*6000*i/rate));
 {auto r=fft.analyze(x.data(),fftSize,rate);assert(std::abs(r.share(1,1)-.8f)<.05f&&std::abs(r.share(7,7)-.2f)<.05f);
  auto three=r.threeBands();assert(three[0]>three[1]&&three[2]>three[1]);}
 // Silence and bad input.
 std::fill(x.begin(),x.end(),0.f);assert(!fft.analyze(x.data(),fftSize,rate).valid);assert(!fft.analyze(nullptr,fftSize,rate).valid&&!fft.analyze(x.data(),100,rate).valid);
 // Capture: only the requested channel, mono sum, ready when full, then idle again.
 Capture cap;std::vector<float> l(256,.5f),r(256,.1f),other(256,.9f);
 assert(cap.ready_channel()==-1&&cap.request(3)&&!cap.request(4));
 for(int k=0;k<fftSize/256;++k){cap.push(2,other.data(),nullptr,256);cap.push(3,l.data(),r.data(),256);}
 assert(cap.ready_channel()==3&&std::abs(cap.data()[0]-.3f)<1e-6f&&std::abs(cap.data()[fftSize-1]-.3f)<1e-6f);
 cap.push(3,other.data(),nullptr,256);assert(std::abs(cap.data()[0]-.3f)<1e-6f);   // no writes once ready
 cap.release();assert(cap.ready_channel()==-1&&cap.request(5)&&cap.busy());cap.cancel();assert(!cap.busy()&&cap.request(6));cap.cancel();
 // Scheduler: unanalysed channels first, then the oldest; rests when everything is fresh.
 Scheduler sch;std::vector<bool> active{true,false,true,true};
 assert(sch.next(active,10)==0);Result res;res.valid=true;res.time=10;sch.store(0,res);
 assert(sch.next(active,10)==2);res.time=10.2;sch.store(2,res);res.time=10.4;sch.store(3,res);
 assert(sch.next(active,10.9)==-1);                                   // all measured within a second: rest
 assert(sch.next(active,11.1)==0);                                    // then the oldest again
 assert(sch.get(0,15)&&!sch.get(0,25)&&!sch.get(1,15));
 // Spectrum-based rules: rumble, sibilance and vocal-presence masking; three-band fallback unchanged.
 using namespace pulse::mixai;
 ChannelMetrics v;v.name="Pastor";v.role=speech;v.peak=.3f;v.meanSquare=.01f;v.band={1,1,1};v.hasSpectrum=true;
 v.spectrum={.2f,.2f,.1f,.1f,.1f,.1f,.1f,.05f,.05f};                 // 40% below 160 Hz, 20% below 80
 auto list=evaluate({v},{});assert(std::any_of(list.begin(),list.end(),[](const Suggestion& s){return s.action==Action::setHighPass&&s.detail.find("below 160 Hz")!=std::string::npos;}));
 v.spectrum={.01f,.02f,.05f,.1f,.2f,.2f,.15f,.25f,.02f};               // 25% at 5-10 kHz
 list=evaluate({v},{});assert(std::any_of(list.begin(),list.end(),[](const Suggestion& s){return s.action==Action::setDeEss;}));
 assert(std::none_of(list.begin(),list.end(),[](const Suggestion& s){return s.action==Action::setHighPass;}));
 // Broad bands would have flagged this voice as bright (>45% above 2 kHz) but the FFT shows it is not sibilant.
 v.band={.1f,.3f,.6f};v.spectrum={.01f,.02f,.05f,.1f,.1f,.2f,.45f,.05f,.02f};
 list=evaluate({v},{});assert(std::none_of(list.begin(),list.end(),[](const Suggestion& s){return s.action==Action::setDeEss;}));
 ChannelMetrics g;g.name="Guitar";g.role=keysGuitar;g.peak=.3f;g.band={1,1,1};g.hasSpectrum=true;g.spectrum={0,.01f,.05f,.1f,.2f,.4f,.4f,.02f,0};
 v.spectrum={.01f,.02f,.05f,.1f,.2f,.05f,.05f,.02f,.01f};
 list=evaluate({v,g},{});assert(std::any_of(list.begin(),list.end(),[](const Suggestion& s){return s.channel==1&&s.action==Action::setPresenceCut&&s.detail.find("1.25-5 kHz")!=std::string::npos;}));
}
static void testMixCommands(){
 using namespace pulse::mixai;using namespace pulse::mixai::commands;
 auto ch=[](const char* name,int role,float peak,float ms){ChannelState c;c.name=name;c.role=role;c.peak=peak;c.meanSquare=ms;c.band={1,1,1};c.fader=1.f;c.onBroadcast=true;c.broadcastGain=1.f;return c;};
 MixState s;s.channels={ch("Lead",leadVocal,.5f,.01f),ch("Kick",drums,.9f,.02f),ch("Bass",bass,.6f,.0001f),ch("Keys",keysGuitar,.4f,.05f)};
 s.channels[0].band={1,1,3};   // bright voice
 s.plugins={{"Pulse Master","Pulse Audio","Mastering",false},{"Fab EQ","Vendor","EQ",false},{"Big Synth","Vendor","Synth",true}};
 Planner planner;
 // Unknown request: no plan, explanation.
 auto none=planner.plan("make it nice",s);assert(none.changes.empty()&&!none.error.empty());
 // Vocal processing: HPF, compressor, de-esser on the voice only.
 auto v=planner.plan("Tighten up the vocals",s);assert(v.intents.size()==1&&v.intents[0]==Intent::vocal);
 auto find=[](const Plan& p,Param x,int channel=-2){return std::find_if(p.changes.begin(),p.changes.end(),[&](const Change& c){return c.param==x&&(channel==-2||c.channel==channel);});};
 assert(find(v,Param::highPassHz,0)!=v.changes.end()&&find(v,Param::highPassHz,0)->value==90.f);
 assert(find(v,Param::compRatio,0)!=v.changes.end()&&find(v,Param::deEssDb,0)!=v.changes.end());
 assert(std::all_of(v.changes.begin(),v.changes.end(),[](const Change& c){return c.channel==0;}));
 // Locked channels are never planned.
 {auto l=s;l.channels[0].locked=true;auto p=planner.plan("vocal processing",l);assert(p.changes.empty()&&!p.notes.empty());}
 // Balance: the quiet bass is raised toward its role level, at most 6 dB.
 auto b=planner.plan("balance the band",s);auto bass=find(b,Param::faderDb,2);assert(bass!=b.changes.end()&&bass->value>0.f&&bass->value<=3.5f);
 assert(find(b,Param::faderDb,0)==b.changes.end());   // the reference voice is not moved
 auto keys=find(b,Param::faderDb,3);assert(keys!=b.changes.end()&&keys->value<0.f&&keys->value>=-6.f);
 // Named louder: +3 dB on that channel only.
 auto up=planner.plan("make the keys louder",s);assert(up.changes.size()==1&&up.changes[0].channel==3&&std::abs(up.changes[0].value-3.f)<1e-4f);
 // EQ correction: muddy keys get a 250 Hz cut within bounds.
 auto e=planner.plan("the keys sound muddy",s);auto mud=find(e,Param::eqGainDb,3);assert(mud!=e.changes.end()&&mud->band==4&&mud->value==-2.5f);
 // Dynamics: role ratios.
 auto d=planner.plan("compress everything",s);assert(find(d,Param::compRatio,2)->value==4.f&&find(d,Param::compRatio,1)->value==2.5f);
 // Broadcast: speech-forward sends, broadcast master toward -16 LUFS, never past -1 dBTP.
 s.broadcastActive=true;s.broadcastShortLufs=-22.f;s.broadcastTruePeakDb=-2.f;
 auto bc=planner.plan("get the broadcast mix ready",s);auto bm=std::find_if(bc.changes.begin(),bc.changes.end(),[](const Change& c){return c.param==Param::broadcastMasterDb;});
 assert(bm!=bc.changes.end()&&std::abs(bm->value-1.f)<1e-4f);   // limited by 1 dB of true-peak headroom
 // Mastering: limiter on, ceiling -1, bounded master step, installed mastering plugin recommended (not instruments).
 s.master.shortLufs=-24.f;s.master.truePeakDb=-8.f;s.masterDb=-6.f;
 auto m=planner.plan("master to -14 LUFS",s);
 assert(find(m,Param::limiterOn)!=m.changes.end()&&find(m,Param::masterDb)->value==-3.f);
 assert(std::any_of(m.notes.begin(),m.notes.end(),[](const std::string& n){return n.find("Pulse Master")!=std::string::npos;}));
 assert(std::none_of(m.notes.begin(),m.notes.end(),[](const std::string& n){return n.find("Big Synth")!=std::string::npos;}));
 // Several intents in one command; a parameter appears once, keeping its original previous value.
 auto all=planner.plan("vocal clarity and compress the vocals",s);
 assert(std::count_if(all.changes.begin(),all.changes.end(),[](const Change& c){return c.channel==0&&c.param==Param::compRatio;})==1);
 assert(find(all,Param::compRatio,0)->previous==1.f);
}


static void testTempoRelativeLanes(){
 using namespace pulse::bcauto;namespace L=pulse::launch;
 L::TempoMap map;map.bpm=120;map.beatsPerBar=4;   // 2 s bars
 Lanes lanes;lanes.resize(2);lanes.setTempo(map);
 // Inverse of barPosition, across a tempo change (bar 5 at 60 bpm: 4 s bars from 8 s) and a meter change (bar 7, 3/4 at 60).
 assert(map.set(5,60,4));assert(map.set(7,60,3));lanes.setTempo(map);
 for(double s:{0.0,1.0,7.9,8.0,10.0,15.9,16.0,17.5,40.0})assert(std::abs(map.secondsAtBarPosition(map.barPosition(s))-s)<1e-9);
 assert(std::abs(map.secondsAtBarPosition(4.5)-10.0)<1e-9);assert(std::abs(map.secondsAtBarPosition(6.5)-17.5)<1e-9);
 map=L::TempoMap{};map.bpm=120;map.beatsPerBar=4;lanes.setTempo(map);
 // Lane 0 tempo-relative, lane 1 time-based; same write over 4..8 s (bars 3..5 at 120 bpm).
 assert(lanes.setTempoRelative(0,true)&&lanes.tempoRelative(0)&&!lanes.tempoRelative(1));
 for(int k=0;k<=40;++k){const double t=4.0+k*0.1;const float db=-30.f+20.f*k/40.f;assert(lanes.write(0,t,db,false));assert(lanes.write(1,t,db,false));}
 lanes.endAllPasses();
 assert(std::abs(lanes.lane(0)->points.front().t-2.0)<1e-9&&std::abs(lanes.lane(0)->points.back().t-4.0)<1e-9);   // stored in bars
 float a,b;bool m;
 assert(lanes.valueAt(0,6.0,a,m)&&lanes.valueAt(1,6.0,b,m)&&std::abs(a+20.f)<.01f&&std::abs(b+20.f)<.01f);
 // Tempo halves from bar 2: bar 3 now starts at 6 s, bar 4 at 10 s. The tempo lane follows; the time lane does not.
 map.set(2,60,4);lanes.setTempo(map);
 assert(lanes.valueAt(0,10.0,a,m)&&std::abs(a+20.f)<.01f);   // middle of the ride is still at bar 4
 assert(lanes.valueAt(1,6.0,b,m)&&std::abs(b+20.f)<.01f);     // time-based: unchanged
 assert(std::abs(lanes.pointSeconds(0,0)-6.0)<1e-9);
 // Meter change at bar 4 (3/4 at 60 bpm: 3 s bars): bar 4 starts at 10 s, bar 5 at 13 s.
 map.set(4,60,3);lanes.setTempo(map);assert(lanes.valueAt(0,13.0,a,m)&&std::abs(a+10.f)<.01f);
 // Editing in seconds on a tempo lane: setPoint / pointNear / movePoint / clearRange.
 assert(lanes.setPoint(0,{11.5,-3.f,false,0.f}));const int i=lanes.pointNear(0,11.5,1e-6);assert(i>=0&&std::abs(lanes.lane(0)->points[(size_t)i].t-3.5)<1e-9);
 assert(lanes.movePoint(0,i,11.0,-4.f,0.f)&&std::abs(lanes.pointSeconds(0,i)-11.0)<1e-6);
 assert(lanes.clearRange(0,10.9,11.1)==1);
 // A jump of more than half a second while writing starts a new pass (judged in seconds).
 lanes.write(0,20.0,-6.f,false);lanes.write(0,20.1,-6.f,false);lanes.write(0,25.0,-1.f,false);assert(lanes.valueAt(0,20.05,a,m)&&std::abs(a+6.f)<.01f);
 lanes.endAllPasses();
 // Switching back to seconds keeps every point's time.
 std::vector<double> before;for(int k=0;k<(int)lanes.lane(0)->points.size();++k)before.push_back(lanes.pointSeconds(0,k));
 assert(lanes.setTempoRelative(0,false)&&!lanes.tempoRelative(0));
 for(int k=0;k<(int)before.size();++k)assert(std::abs(lanes.lane(0)->points[(size_t)k].t-before[(size_t)k])<1e-6);
 // reconcile keeps the flag.
 lanes.setTempoRelative(1,true);lanes.setName(1,"Pastor");lanes.reconcile({"Other","Pastor"});assert(lanes.tempoRelative(1)&&!lanes.tempoRelative(0));
}


// ---- AI auto mix: synthetic multitrack scenarios ----
namespace automixtest {
using namespace pulse::aimix;
constexpr double dt = 1.0 / 15.0;
struct Track { const char* name; int role; std::function<float(double)> level; float fader = 0.f; float peakOver = 6.f; };
struct Run { std::vector<std::vector<float>> offsets; int reversals = 0; float maxStep = 0; };
// Runs an engine over `seconds` of synthetic levels; returns offset traces.
inline Run run(Engine& e, std::vector<Track>& tracks, double seconds, double t0 = 0, std::function<void(double, std::vector<ChannelInput>&, MixInput&)> tweak = nullptr) {
  Run r; r.offsets.assign(tracks.size(), {}); std::vector<int> lastDir(tracks.size(), 0);
  std::vector<ChannelInput> in(tracks.size());
  for (double t = t0; t < t0 + seconds; t += dt) {
    MixInput mix; mix.now = t;
    for (size_t i = 0; i < tracks.size(); ++i) {
      auto& c = in[i]; c = {}; c.name = tracks[i].name; c.role = tracks[i].role; c.levelDb = tracks[i].level(t); c.peakDb = c.levelDb + tracks[i].peakOver; c.faderDb = tracks[i].fader;
    }
    if (tweak) tweak(t, in, mix);
    std::vector<float> before; for (int i = 0; i < e.size(); ++i) before.push_back(e.states()[(size_t)i].offsetDb);
    e.step(in, mix, dt);
    for (size_t i = 0; i < tracks.size(); ++i) {
      const float o = e.states()[i].offsetDb, d = o - (i < before.size() ? before[i] : 0.f);
      r.offsets[i].push_back(o); r.maxStep = std::max(r.maxStep, std::abs(d));
      const int dir = d > 1e-4f ? 1 : d < -1e-4f ? -1 : 0;
      if (dir != 0) { if (lastDir[i] != 0 && dir != lastDir[i]) ++r.reversals; lastDir[i] = dir; }
    }
  }
  return r;
}
inline float vocal(double t, double from, double to, float db) { if (t < from || t >= to) return -120.f; return db + 3.f * (float)std::sin(t * 2.1) ; }   // sung phrase, sustained
inline float speechLevel(double t, float db) { const double ph = std::fmod(t * 4.0, 1.0); return ph < .55 ? db + 4.f * (float)std::sin(t * 25.0) : -80.f; }   // syllables and gaps
}

static void testAutoMix(){
 using namespace pulse::aimix;using namespace automixtest;
 // Profile maths and defaults.
 {Settings s;assert(s.mode==Mode::Off&&s.speed()==1.f&&s.maxMove()==6.f&&s.correction()==.6f);}
 // 1. Lead vocal enters over a band that is too loud, then leaves (Worship band, Balanced).
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,20,60,-22.f);}},{"Keys",keys,[](double){return -12.f;}},{"Bass",bass,[](double){return -16.f;}},{"Drums",drums,[](double t){return std::fmod(t,.5)<.05?-6.f:-30.f;},0.f,12.f}};
  e.resize(4);for(int i=0;i<3;++i)e.config[(size_t)i].priority=i==0?4:3;
  auto r=run(e,tr,90);
  const float keysDuringVocal=r.offsets[1][(size_t)(55/dt)],keysAfter=r.offsets[1].back();
  assert(keysDuringVocal<-2.f&&keysDuringVocal>=-6.f-2.f-1e-3f);   // balance (<= 6 dB) plus ducking (Worship: 2 dB), each bounded
  assert(keysAfter>keysDuringVocal);                               // eases back after the vocal leaves
  assert(r.maxStep<=1.f*dt+1e-4f);                                 // bounded rate (cuts 1 dB/s)
  for(auto& o:r.offsets)for(float v:o)assert(v>=-10.f-1e-4f&&v<=6.f+1e-4f);
  assert(r.offsets[0].back()==0.f||std::abs(r.offsets[0].back())<.01f);   // the lead is never moved
  assert(r.reversals<=8);
  std::printf("automix lead in/out: keys %.2f dB under vocal, %.2f dB after; max step %.3f dB/tick; reversals %d\n",keysDuringVocal,keysAfter,r.maxStep,r.reversals);
 }
 // 2. Quiet and loud singers in a choir (no lead): the gap shrinks, not to zero (dynamics kept).
 {
  Engine e;e.settings.mode=Mode::Live;e.settings.profile=2;
  std::vector<Track> tr{{"Alto",backingVocal,[](double t){return -16.f+2.f*(float)std::sin(t);}},{"Tenor",backingVocal,[](double t){return -28.f+2.f*(float)std::sin(t+1);}},{"Sop",backingVocal,[](double t){return -20.f+2.f*(float)std::sin(t+2);}}};
  auto r=run(e,tr,120);
  const float gapBefore=12.f,gapAfter=(-16.f+r.offsets[0].back())-(-28.f+r.offsets[1].back());
  assert(gapAfter<gapBefore-3.f&&gapAfter>1.f);
  std::printf("automix choir: loud-quiet gap %.1f -> %.1f dB\n",gapBefore,gapAfter);
 }
 // 3. Multiple simultaneous lead vocals of similar level: the leading channel does not flip-flop.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead A",leadVocal,[](double t){return -20.f+1.5f*(float)std::sin(t*3);}},{"Lead B",leadVocal,[](double t){return -20.f+1.5f*(float)std::sin(t*3+3.14);}},{"Keys",keys,[](double){return -14.f;}}};
  auto r=run(e,tr,90);assert(r.reversals<=4);
  assert(std::abs(r.offsets[0].back())<3.5f&&std::abs(r.offsets[1].back())<3.5f);
 }
 // 4. Speech over music (Speech profile): music ducks under speech, capped; speech detected with confidence.
 {
  Engine e;e.settings.mode=Mode::Live;e.settings.profile=1;
  std::vector<Track> tr{{"Pastor",speech,[](double t){return speechLevel(t,-24.f);}},{"Pad",keys,[](double){return -18.f;}}};
  auto r=run(e,tr,60);
  assert(e.states()[0].content==Content::Speech&&e.states()[0].confidence>=.6f);
  assert(r.offsets[1].back()<-3.f&&r.offsets[1].back()>=-10.f-1e-3f&&e.states()[1].duckDb>=-4.f&&e.states()[1].balanceDb>=-6.f);
  std::printf("automix speech over music: pad %.2f dB, speech confidence %.0f%%\n",r.offsets[1].back(),e.states()[0].confidence*100);
 }
 // 5. Sudden drum transients: slow levels ignore single hits; no hunting.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-20.f);}},{"Drums",drums,[](double t){return std::fmod(t,2.0)<.07?0.f:-28.f;},0.f,6.f}};
  auto r=run(e,tr,120);assert(r.reversals<=4);
  float lo=1e9,hi=-1e9;for(size_t k=(size_t)(60/dt);k<r.offsets[1].size();++k){lo=std::min(lo,r.offsets[1][k]);hi=std::max(hi,r.offsets[1][k]);}
  assert(hi-lo<1.f);   // steady once settled
 }
 // 6. Silent channel and background noise: never raised; classified.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-12.f);}},{"Spare",general,[](double){return -120.f;}},{"Hiss",general,[](double t){return -58.f+.3f*(float)std::sin(t*7);}}};
  auto r=run(e,tr,60);
  for(float v:r.offsets[1])assert(v<=0.f);for(float v:r.offsets[2])assert(v<=0.f);
  assert(e.states()[1].content==Content::Silent&&e.states()[2].content==Content::Noise);
 }
 // 7. Manual override: a fader move freezes that channel's AI offset for the hold time; 8. lock; exclusion.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-22.f);}},{"Keys",keys,[](double){return -10.f;}},{"Gtr",keys,[](double){return -10.f;}},{"Org",keys,[](double){return -10.f;}}};
  e.resize(4);e.config[2].locked=true;
  auto r=run(e,tr,30,0,[](double t,std::vector<ChannelInput>& in,MixInput&){if(t>=10&&t<10.1)in[1].faderMoved=true;});
  const size_t a=(size_t)(10.2/dt),b=(size_t)(17.5/dt);
  assert(std::abs(r.offsets[1][b]-r.offsets[1][a])<1e-4f);           // frozen during the manual hold
  assert(e.states()[1].owner==Owner::AI);                             // AI resumes after the hold
  for(float v:r.offsets[2])assert(v==0.f);                           // locked from the start: untouched
  e.config[3].excluded=true;auto r2=run(e,tr,20,30);assert(std::abs(r2.offsets[3].back())<.01f&&e.states()[3].owner==Owner::Excluded);
 }
 // 9. Automation conflicts: a channel driven by a recorded lane is not moved by the AI.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-22.f);}},{"Keys",keys,[](double){return -10.f;}}};
  auto r=run(e,tr,30,0,[](double,std::vector<ChannelInput>& in,MixInput&){in[1].automationOwned=true;});
  for(float v:r.offsets[1])assert(v==0.f);assert(e.states()[1].owner==Owner::Automation);
 }
 // 10. Output protection: near the ceiling nothing rises; over it the AI eases down.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-12.f);}},{"Keys",keys,[](double){return -40.f;}}};
  auto r=run(e,tr,30,0,[](double,std::vector<ChannelInput>&,MixInput& m){m.truePeakDb=-1.5f;});
  for(float v:r.offsets[1])assert(v<=0.f);
  auto r2=run(e,tr,10,30,[](double,std::vector<ChannelInput>&,MixInput& m){m.truePeakDb=.5f;});
  assert(r2.offsets[1].back()<r2.offsets[1].front()||r2.offsets[1].back()<=-5.f);
 }
 // 11. Maintain loudness: common offset climbs slowly toward the target, bounded.
 {
  Engine e;e.settings.mode=Mode::Live;e.settings.maintainLoudness=true;e.settings.targetLufs=-16.f;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-20.f);}}};
  run(e,tr,10,0,[](double,std::vector<ChannelInput>&,MixInput& m){m.shortLufs=-22.f;m.truePeakDb=-10.f;});
  assert(e.commonOffsetDb()>2.5f&&e.commonOffsetDb()<=3.1f);   // 0.3 dB/s
  run(e,tr,60,10,[](double,std::vector<ChannelInput>&,MixInput& m){m.shortLufs=-22.f;m.truePeakDb=-10.f;});assert(e.commonOffsetDb()<=6.f);
 }
 // 12. Learn the operator's reference mix, then hold it when the sources drift (Learn and Balance).
 {
  Engine e;e.settings.mode=Mode::Live;float keysLevel=-14.f;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-20.f);}},{"Keys",keys,[&](double){return keysLevel;}}};
  e.settings.mode=Mode::Hold;run(e,tr,10);assert(e.learnNow()==2);
  const float ref=e.config[1].referenceDb;assert(std::abs(ref-6.f)<1.5f);   // operator keeps keys about 6 dB over the vocal
  e.start(Mode::Live);keysLevel=-8.f;auto r=run(e,tr,60,10);
  assert(r.offsets[1].back()<-2.f&&r.offsets[1].back()>-6.f);              // pulls back toward the learned balance, partially
  // Learn over time: startLearning collects for 5 s then balances.
  Engine f;f.start(Mode::LearnBalance);f.startLearning(0,5);auto r2=run(f,tr,4);assert(f.learning());for(float v:r2.offsets[1])assert(v==0.f);
  run(f,tr,3,4);assert(!f.learning()&&f.config[1].hasReference);
 }
 // 13. Suggest only: nothing moves; proposals with reasons; Apply is bounded to 3 dB; Undo; Restore.
 {
  Engine e;e.settings.mode=Mode::Suggest;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-22.f);}},{"Keys",keys,[](double){return -8.f;}}};
  auto r=run(e,tr,20);for(float v:r.offsets[1])assert(v==0.f);
  assert(!e.suggestions().empty()&&e.suggestions()[0].channel==1&&!e.suggestions()[0].reason.empty());
  assert(e.applyRecommendations()==1&&e.states()[1].offsetDb>=-3.f-1e-4f&&e.states()[1].offsetDb<-.5f);
  assert(e.undo()&&e.states()[1].offsetDb==0.f);
  e.start(Mode::Live);run(e,tr,30,20);assert(e.states()[1].offsetDb<-1.f);
  e.restorePrevious();run(e,tr,30,50);assert(std::abs(e.states()[1].offsetDb)<.01f&&!e.restoringPrevious()&&e.settings.mode==Mode::Hold);
 }
 // 14. Uncertain general-role channels ask for classification instead of guessing; the answer sticks.
 {
  Engine e;e.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-20.f);}},{"Ch 7",general,[](double t){return -18.f+3.f*(float)std::sin(t*1.3);}}};
  run(e,tr,10);assert(e.states()[1].needsClassification&&e.states()[1].confidence<.6f);
  e.config[1].classification=Content::Singing;run(e,tr,2,10);assert(!e.states()[1].needsClassification&&e.states()[1].content==Content::Singing);
 }
 // 15. Isolation: two engines (FOH and Broadcast) never share state.
 {
  Engine foh,bc;bc.settings.mode=Mode::Live;
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-22.f);}},{"Keys",keys,[](double){return -8.f;}}};
  run(bc,tr,30);auto r=run(foh,tr,30);for(float v:r.offsets[1])assert(v==0.f);assert(bc.states()[1].offsetDb<-1.f);
 }
 // 16. Persistence: strict, by name, and loading never starts automatic control.
 {
  Engine e;e.settings.mode=Mode::Live;e.settings.strength=Strength::Strong;e.settings.profile=2;e.settings.targetLufs=-18.f;e.resize(3);
  e.config[1].locked=true;e.config[2].priority=5;e.config[2].hasReference=true;e.config[2].referenceDb=-4.5f;e.config[0].classification=Content::Speech;
  const auto text=e.save({"Lead","Keys","Choir L"});
  Engine f;Mode was=Mode::Off;assert(f.load(text,{"Choir L","Lead","New"},&was));
  assert(was==Mode::Live&&f.settings.mode==Mode::Off&&f.settings.strength==Strength::Strong&&f.settings.profile==2&&f.settings.targetLufs==-18.f);
  assert(f.config[0].priority==5&&f.config[0].hasReference&&f.config[0].referenceDb==-4.5f&&f.config[1].classification==Content::Speech&&!f.config[2].locked);
  Engine g;assert(!g.load("v1 3 1 0 0 0 0 -16 0 -1\nch 9 0 0 0 0 0 X\n",{"X"}));assert(!g.load("ch 3 0 0 0 0 0 X\n",{"X"}));assert(!g.load("v1 3 1 0 0 0 0 -99 0 -1\n",{}));
 }
 // 17. Extended stability: two simulated hours of a varied multitrack, every tick checked.
 {
  Engine e;e.settings.mode=Mode::Live;e.settings.maintainLoudness=true;std::mt19937 rng(7);std::normal_distribution<float> n(0.f,1.f);
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,std::fmod(t,300)<200?0:1e9,1e9,-20.f);}},{"BV1",backingVocal,[](double t){return vocal(t,0,1e9,-26.f);}},
   {"Pastor",speech,[](double t){return std::fmod(t,600)>450?speechLevel(t,-22.f):-120.f;}},{"Keys",keys,[](double t){return -14.f+4.f*(float)std::sin(t/40);}},
   {"Bass",bass,[](double){return -16.f;}},{"Drums",drums,[](double t){return std::fmod(t,.5)<.05?-4.f:-26.f;},0.f,10.f},{"Hiss",general,[](double){return -62.f;}}};
  const auto t0=std::chrono::steady_clock::now();
  auto r=run(e,tr,7200,0,[&](double,std::vector<ChannelInput>& in,MixInput& m){for(auto& c:in)if(c.levelDb>-100)c.levelDb+=n(rng)*.8f;m.shortLufs=-17.f+n(rng);m.truePeakDb=-4.f;});
  const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t0).count()/r.offsets[0].size();
  for(auto& o:r.offsets)for(float v:o)assert(std::isfinite(v)&&v>=-10.f-1e-4f&&v<=6.f+1e-4f);
  assert(r.maxStep<=1.f*dt+1e-4f);
  const double reversalsPerMinute=r.reversals/120.0;assert(reversalsPerMinute<2.0);
  std::printf("automix 2 h stability: %.1f us per tick for 7 channels, %.2f direction changes per minute (all channels), common %.2f dB\n",us,reversalsPerMinute,e.commonOffsetDb());
 }

 // 19. Corrections from review: manual hold modes, loudness share ownership, separate limits, recall ownership, persistence v2.
 {
  std::vector<Track> tr{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-22.f);}},{"Keys",keys,[](double){return -10.f;}},{"Gtr",keys,[](double){return -10.f;}},{"Bass",bass,[](double){return -18.f;}}};
  // Manual until released: a fader move keeps the channel manual until releaseManual().
  {Engine e;e.settings.mode=Mode::Live;e.settings.manualHoldSeconds=0;
   run(e,tr,30,0,[](double t,std::vector<ChannelInput>& in,MixInput&){if(t>=10&&t<10.1)in[1].faderMoved=true;});
   assert(e.states()[1].owner==Owner::Manual);e.releaseManual(1);run(e,tr,1,30);assert(e.states()[1].owner==Owner::AI);
   // A configured hold of 2 s ends after 2 s; the per-channel manual switch holds until released.
   e.settings.manualHoldSeconds=2;run(e,tr,1.5,31,[](double t,std::vector<ChannelInput>& in,MixInput&){if(t<31.07)in[2].faderMoved=true;});assert(e.states()[2].owner==Owner::Manual);
   run(e,tr,1.5,32.5);assert(e.states()[2].owner==Owner::AI);
   e.config[3].manual=true;run(e,tr,5,34);assert(e.states()[3].owner==Owner::Manual);e.releaseManual(3);run(e,tr,.2,39);assert(e.states()[3].owner==Owner::AI&&!e.config[3].manual);}
  // Loudness share: only AI-owned channels follow the common offset.
  {Engine e;e.settings.mode=Mode::Live;e.settings.maintainLoudness=true;e.settings.targetLufs=-16.f;e.resize(4);e.config[1].locked=true;e.config[2].excluded=true;
   auto r=run(e,tr,12,0,[](double t,std::vector<ChannelInput>& in,MixInput& m){m.shortLufs=-24.f;m.truePeakDb=-12.f;if(t>=5&&t<5.1)in[3].faderMoved=true;});
   assert(e.commonOffsetDb()>3.f);
   assert(e.states()[0].commonDb>3.f);                                    // AI channel follows
   assert(e.states()[1].commonDb==0.f&&e.appliedDb(1)==e.states()[1].offsetDb);   // locked: no share
   assert(e.states()[2].commonDb==0.f&&std::abs(e.appliedDb(2))<1e-4f);  // excluded: none
   const float frozen=e.states()[3].commonDb;assert(frozen<e.states()[0].commonDb-1.f);   // manual since 5 s: share frozen
   auto r2=run(e,tr,8,12,[](double,std::vector<ChannelInput>&,MixInput& m){m.shortLufs=-24.f;m.truePeakDb=-12.f;});
   assert(e.states()[3].commonDb>frozen);}                                 // back to AI: catches up slowly
  // Separate limits: ducking capped at duckLimit while the balance part has its own maxMove.
  {Engine e;e.settings.mode=Mode::Live;e.settings.profile=1;e.settings.duckLimitDb=1.f;e.settings.maxMoveDb=2.f;
   std::vector<Track> sp{{"Pastor",speech,[](double t){return speechLevel(t,-24.f);}},{"Pad",keys,[](double){return -10.f;}}};
   auto r=run(e,sp,60);assert(e.states()[1].duckDb==-1.f&&e.states()[1].balanceDb>=-2.f-1e-4f&&r.offsets[1].back()>=-3.f-1e-3f&&r.offsets[1].back()<-2.f);
   std::printf("automix limits: balance %.2f dB (max 2), ducking %.2f dB (max 1), total %.2f dB\n",e.states()[1].balanceDb,e.states()[1].duckDb,r.offsets[1].back());}
  // A scene/cue recall moving a fader is owned like automation for the hold time, not as a manual move.
  {Engine e;e.settings.mode=Mode::Live;run(e,tr,6,0,[](double t,std::vector<ChannelInput>& in,MixInput&){if(t>=5&&t<5.1){in[1].faderMoved=true;in[1].automationMoved=true;}});assert(e.states()[1].owner==Owner::Automation);
   run(e,tr,8,6);assert(e.states()[1].owner==Owner::AI);}
  // Persistence v2 (hold, ducking limit, manual switches); v1 text from the first candidate still loads.
  {Engine e;e.settings.manualHoldSeconds=0;e.settings.duckLimitDb=2.5f;e.resize(2);e.config[1].manual=true;const auto text=e.save({"Lead","Keys"});
   Engine f;assert(f.load(text,{"Keys","Lead"})&&f.settings.manualUntilReleased()&&f.settings.duckLimitDb==2.5f&&f.config[0].manual&&!f.config[1].manual);
   Engine g;assert(g.load("v1 0 1 0 0 0 0 -16 0 -1\n",{"A"})&&g.settings.manualHoldSeconds==8.f&&g.settings.duckLimitDb==4.f);
   assert(!g.load("v2 -1 4\nv1 0 1 0 0 0 0 -16 0 -1\n",{"A"})&&!g.load("v2 8 9\nv1 0 1 0 0 0 0 -16 0 -1\n",{"A"}));}
 }
 // 18. Objective comparison: original vs AI-balanced vs operator reference (synthetic multitrack).
 {
  // Operator reference: keys 8 dB under the vocal, bass 6 dB under, drums 4 dB under.
  // Original: the sources drift (keys +6 dB, bass -4 dB) after the reference was learned.
  Engine e;e.settings.mode=Mode::Hold;
  auto mk=[](float keysDb,float bassDb){return std::vector<Track>{{"Lead",leadVocal,[](double t){return vocal(t,0,1e9,-20.f);}},{"Keys",keys,[=](double){return keysDb;}},{"Bass",bass,[=](double){return bassDb;}},{"Drums",drums,[](double t){return std::fmod(t,.5)<.05?-12.f:-26.f;},0.f,10.f}};};
  auto ref=mk(-28.f,-26.f);run(e,ref,10);e.learnNow();
  auto drift=mk(-22.f,-30.f);e.start(Mode::Live);auto r=run(e,drift,90,10);
  auto err=[&](bool withAi){double sum=0;int n=0;for(size_t i=1;i<3;++i){const float lvl=(i==1?-22.f:-30.f)+(withAi?r.offsets[i].back():0.f);const float refLvl=i==1?-28.f:-26.f;sum+=std::pow(lvl-refLvl,2.0);++n;}return std::sqrt(sum/n);};
  const double before=err(false),after=err(true);assert(after<before*0.6);
  std::printf("automix vs reference: balance error %.2f dB (original) -> %.2f dB (AI), max offset %.2f dB\n",before,after,std::min(r.offsets[1].back(),r.offsets[2].back()));
 }
}

int main(){promixtest::run();testAutoMix();testTempoRelativeLanes();testMixCommands();testTone();testMixAnalysis();testChannelSpectrum();testLaunchQuantize();testBroadcastAutomation();testBroadcastEq();testMaster();testBroadcastTruePeakLimiter();testBroadcastBusDynamics();testLoudnessRangeAndGuard();testDelayPlan();testCallbackDeadline();testAutoMixControl();testChannelColours();testInputAutoPatch();testSpectrumCapture();pulse::StripDSP d; float y=0; for(int i=0;i<48000;i++)y=d.process(0.5f,1,0,1,1,.01f,.001f,.02f); assert(std::abs(y-.5f)<.001f); for(int i=0;i<48000;i++)y=d.process(.5f,1,pulse::coefficient(80,48000),1,1,.01f,.001f,.02f); assert(std::abs(y)<.001f); d.reset(); for(int i=0;i<48000;i++)y=d.process(.8f,1,0,.2f,4,.01f,.001f,.02f); assert(y<.4f && y>.2f); std::cout<<"DSP tests passed\n";}
