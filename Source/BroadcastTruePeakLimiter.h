#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace pulse {
// Polyphase windowed-sinc reconstruction of stereo intersample peaks.
// A monitoring/limiting guard, not a certified BS.1770 true-peak meter.
// An intersample peak is reported `delay` samples after the samples it lies between.
// KaiserBetaTenths 0 selects the original Blackman window; otherwise a Kaiser window with beta/10.
template<int Phases,int Taps,int KaiserBetaTenths=0>
struct OversampledPeak {
 static constexpr int taps=Taps,phases=Phases,centre=Taps/2-1,delay=centre+1;
 static_assert(Taps%8==0,"taps must be a multiple of 8");
 std::array<std::array<double,taps>,phases> coefficients{};
 // Single-precision copy in oldest-to-newest order, and a mirrored history, so each phase is one
 // contiguous dot product the compiler can vectorise.
 std::array<std::array<float,taps>,phases> ordered{};
 std::array<float,2*taps> historyL{},historyR{};
 int cursor=0;
 int silentRun=taps;   // consecutive exact-zero inputs; at >= taps the history is all zero, so the result is exactly 0

 void prepare(){
  constexpr double pi=3.14159265358979323846;
  for(int phase=0;phase<phases;++phase){
   double total=0;
   for(int k=0;k<taps;++k){
    const double x=k-centre+phase/(double)phases;
    const double sinc=std::abs(x)<1.e-12?1.0:std::sin(pi*x)/(pi*x);
    const double window=windowAt(k);
    total+=coefficients[(size_t)phase][(size_t)k]=sinc*window;
   }
   for(auto& c:coefficients[(size_t)phase])c/=total;
   for(int j=0;j<taps;++j)ordered[(size_t)phase][(size_t)j]=(float)coefficients[(size_t)phase][(size_t)(taps-1-j)];
  }
  reset();
 }
 static double besselI0(double x){double sum=1,term=1;for(int k=1;k<40;++k){term*=(x/(2*k))*(x/(2*k));sum+=term;}return sum;}
 static double windowAt(int k){constexpr double pi=3.14159265358979323846;
  if(KaiserBetaTenths==0)return .42-.5*std::cos(2*pi*k/(taps-1))+.08*std::cos(4*pi*k/(taps-1));
  const double beta=KaiserBetaTenths/10.0,u=(k-(taps-1)/2.0)/((taps-1)/2.0);
  return besselI0(beta*std::sqrt(std::max(0.0,1-u*u)))/besselI0(beta);}
 void reset(){historyL.fill(0);historyR.fill(0);cursor=0;silentRun=taps;}
 float process(float l,float r){
  const float a=std::isfinite(l)?l:0.f,b=std::isfinite(r)?r:0.f;
  // Exact silence skip (Phase 1 corrective): an idle mixer (e.g. Broadcast with nothing on it) costs no oversampling.
  // Bit-identical: with an all-zero history every phase sums to zero.
  if(a==0.f&&b==0.f){if(silentRun>=taps)return 0.f;++silentRun;}else silentRun=0;
  historyL[(size_t)cursor]=historyL[(size_t)(cursor+taps)]=a;
  historyR[(size_t)cursor]=historyR[(size_t)(cursor+taps)]=b;
  cursor=(cursor+1)%taps;
  const float* wl=historyL.data()+cursor;const float* wr=historyR.data()+cursor;   // oldest .. newest
  float peak=std::max(std::abs(l),std::abs(r));
  for(int phase=1;phase<phases;++phase){
   const float* c=ordered[(size_t)phase].data();
   // Eight independent partial sums (taps is a multiple of 8) so the products can run in parallel.
   float pl[8]{},pr[8]{};
   for(int k=0;k<taps;k+=8)for(int u=0;u<8;++u){pl[u]+=c[k+u]*wl[k+u];pr[u]+=c[k+u]*wr[k+u];}
   const float sumL=((pl[0]+pl[1])+(pl[2]+pl[3]))+((pl[4]+pl[5])+(pl[6]+pl[7]));
   const float sumR=((pr[0]+pr[1])+(pr[2]+pr[3]))+((pr[4]+pr[5])+(pr[6]+pr[7]));
   peak=std::max(peak,std::max(std::abs(sumL),std::abs(sumR)));
  }
  return peak;
 }
};
using OversampledPeak4x=OversampledPeak<4,24>;   // the original guard (BS.1770 uses 4x at 48 kHz)
using OversampledPeak4xLong=OversampledPeak<4,96,80>;   // the limiter's detector and output meter:
                                                        // 96 taps, Kaiser beta 8 (worst measured under-read
                                                        // 0.22 dB on full-band noise, tones within 0.01 dB)

struct BroadcastTruePeakLimiter {
 // Broadcast-only look-ahead true-peak limiter.
 //  - The gain ramps down over rampSamples (4 ms at 48 kHz) instead of stepping, so limiting does not
 //    put clicks or distortion into the programme.
 //  - The lowest required gain is held for holdSamples (10 ms at 48 kHz) before the release starts, so
 //    the gain does not recover between the cycles of a bass note (which distorted low notes and
 //    smeared everything above them).
 //  - Peaks are detected with a 96-tap 4x interpolator (the earlier 24-tap guard under-read full-band
 //    material by about 0.7 dB, more than the ceiling margin); the ceiling keeps 0.25 dB in hand.
 //  - The look-ahead covers the ramp, the detector's own delay and a further margin, so the gain
 //    applied to each sample already accounts for every peak detected up to
 //    detectorDelay+marginSamples samples after it (and holdSamples before it).
 using Detector=OversampledPeak4xLong;
 static constexpr int rampSamples=192,detectorDelay=Detector::delay,marginSamples=36,holdSamples=480;
 static constexpr int latencySamples=rampSamples+detectorDelay+marginSamples;   // 276 samples, 5.75 ms at 48 kHz
 static_assert(holdSamples>=latencySamples+1,"hold must cover the look-ahead");
 static constexpr float marginDb=.25f;
 Detector detector,postMeter;
 std::array<float,latencySamples> delayL{},delayR{};
 std::array<float,rampSamples> ramp{};                 // recent held gains, averaged into the applied gain
 std::array<float,holdSamples+2> minValue{};           // monotonic queue: lowest target over the hold
 std::array<long long,holdSamples+2> minTime{};
 int delayCursor=0,rampCursor=0,minHead=0,minTail=0;long long time=0;double rampSum=rampSamples;
 float held=1.f,gain=1.f,reduction=0.f,heldPostPeak=0.f;
 bool prepared=false;

 void prepare(){detector.prepare();postMeter.prepare();prepared=true;reset();}
 void reset(){detector.reset();postMeter.reset();delayL.fill(0);delayR.fill(0);ramp.fill(1.f);rampSum=rampSamples;
  delayCursor=rampCursor=minHead=minTail=0;time=0;held=gain=1.f;reduction=heldPostPeak=0.f;}
 void measureOutput(const float* l,const float* r,int n){
  for(int i=0;i<n;++i)heldPostPeak=std::max(heldPostPeak,postMeter.process(l[i],r[i]));
 }
 void process(float* l,float* r,int n,double rate,float ceilingDb,float releaseMs,bool enabled){
  if(!l||!r||n<=0)return;
  if(!enabled){reset();return;}
  // prepare() is called at audio-device start, never from the callback.
  if(!prepared){for(int i=0;i<n;++i){l[i]=0;r[i]=0;}return;}
  rate=std::isfinite(rate)?std::max(8000.,rate):48000.;
  const float ceiling=std::pow(10.f,(std::clamp(ceilingDb,-12.f,0.f)-marginDb)/20.f);
  const float release=1.f-std::exp(-1000.f/(std::max(20.f,releaseMs)*(float)rate));
  constexpr int Q=holdSamples+2;   // the window plus the newest sample, with one slot spare
  float lowest=1.f;
  for(int i=0;i<n;++i,++time){
   const float a=std::isfinite(l[i])?l[i]:0.f,b=std::isfinite(r[i])?r[i]:0.f;
   const float peak=detector.process(a,b);
   const float target=peak>ceiling?ceiling/peak:1.f;
   // Lowest target within the hold window (amortised O(1), no allocation).
   while(minHead!=minTail&&minValue[(size_t)((minTail+Q-1)%Q)]>=target)minTail=(minTail+Q-1)%Q;
   minValue[(size_t)minTail]=target;minTime[(size_t)minTail]=time;minTail=(minTail+1)%Q;
   while(minTime[(size_t)minHead]<=time-holdSamples)minHead=(minHead+1)%Q;
   const float required=minValue[(size_t)minHead];
   held=required<held?required:std::min(required,held+release*(required-held));
   rampSum+=(double)held-(double)ramp[(size_t)rampCursor];ramp[(size_t)rampCursor]=held;rampCursor=(rampCursor+1)%rampSamples;
   if(rampCursor==0){double t=0;for(float v:ramp)t+=v;rampSum=t;}   // no drift over long programmes
   gain=std::min(1.f,(float)(rampSum/rampSamples));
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
