#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace pulse {
// Fixed 4x polyphase windowed-sinc reconstruction of stereo intersample peaks.
// A monitoring/limiting guard, not a certified BS.1770 true-peak meter.
struct OversampledPeak4x {
 static constexpr int taps=24,phases=4;
 std::array<std::array<double,taps>,phases> coefficients{};
 std::array<float,taps> historyL{},historyR{};
 int cursor=0;

 void prepare(){
  constexpr double pi=3.14159265358979323846;
  constexpr int centre=11;
  for(int phase=0;phase<phases;++phase){
   double total=0;
   for(int k=0;k<taps;++k){
    const double x=k-centre+phase/(double)phases;
    const double sinc=std::abs(x)<1.e-12?1.0:std::sin(pi*x)/(pi*x);
    const double window=.42-.5*std::cos(2*pi*k/(taps-1))+.08*std::cos(4*pi*k/(taps-1));
    total+=coefficients[(size_t)phase][(size_t)k]=sinc*window;
   }
   for(auto& c:coefficients[(size_t)phase])c/=total;
  }
  reset();
 }
 void reset(){historyL.fill(0);historyR.fill(0);cursor=0;}
 float process(float l,float r){
  historyL[(size_t)cursor]=std::isfinite(l)?l:0.f;
  historyR[(size_t)cursor]=std::isfinite(r)?r:0.f;
  cursor=(cursor+1)%taps;
  float peak=std::max(std::abs(l),std::abs(r));
  for(int phase=1;phase<phases;++phase){
   double sumL=0,sumR=0;int index=cursor;
   for(int k=0;k<taps;++k){
    if(--index<0)index=taps-1;
    const double coeff=coefficients[(size_t)phase][(size_t)k];
    sumL+=coeff*historyL[(size_t)index];sumR+=coeff*historyR[(size_t)index];
   }
   peak=std::max(peak,(float)std::max(std::abs(sumL),std::abs(sumR)));
  }
  return peak;
 }
};

struct BroadcastTruePeakLimiter {
 // 48 samples (1 ms at 48 kHz) of broadcast-only output lookahead.
 static constexpr int latencySamples=48;
 OversampledPeak4x detector,postMeter;
 std::array<float,latencySamples> delayL{},delayR{};
 int delayCursor=0,hold=0;float gain=1.f,reduction=0.f,heldPostPeak=0.f;
 bool prepared=false;

 void prepare(){detector.prepare();postMeter.prepare();prepared=true;reset();}
 void reset(){detector.reset();postMeter.reset();delayL.fill(0);delayR.fill(0);delayCursor=hold=0;gain=1.f;reduction=heldPostPeak=0.f;}
 void measureOutput(const float* l,const float* r,int n){
  for(int i=0;i<n;++i)heldPostPeak=std::max(heldPostPeak,postMeter.process(l[i],r[i]));
 }
 void process(float* l,float* r,int n,double rate,float ceilingDb,float releaseMs,bool enabled){
  if(!l||!r||n<=0)return;
  if(!enabled){reset();return;}
  // prepare() is called at audio-device start, never from the callback.
  if(!prepared){for(int i=0;i<n;++i){l[i]=0;r[i]=0;}return;}
  rate=std::isfinite(rate)?std::max(8000.,rate):48000.;
  const float ceiling=std::pow(10.f,(std::clamp(ceilingDb,-12.f,0.f)-.15f)/20.f);
  const float release=1.f-std::exp(-1000.f/(std::max(20.f,releaseMs)*(float)rate));
  float lowest=1.f;
  for(int i=0;i<n;++i){
   const float a=std::isfinite(l[i])?l[i]:0.f,b=std::isfinite(r[i])?r[i]:0.f;
   const float peak=detector.process(a,b);
   const float target=peak>ceiling?ceiling/peak:1.f;
   if(target<gain){gain=target;hold=latencySamples;}
   else if(hold>0)--hold;
   else gain=std::min(target,gain+release*(target-gain));
   const float delayedL=delayL[(size_t)delayCursor],delayedR=delayR[(size_t)delayCursor];
   delayL[(size_t)delayCursor]=a;delayR[(size_t)delayCursor]=b;
   delayCursor=(delayCursor+1)%latencySamples;
   l[i]=delayedL*gain;r[i]=delayedR*gain;
   lowest=std::min(lowest,gain);
  }
  reduction=-20.f*std::log10(std::max(lowest,1.e-9f));
 }
};
}
