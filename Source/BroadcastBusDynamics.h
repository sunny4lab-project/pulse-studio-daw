#pragma once
// Broadcast master bus dynamics, ahead of the true-peak limiter.
//
// A two-band compressor: a 4th-order Linkwitz-Riley crossover at 120 Hz splits the broadcast mix into
// a low band (kick, bass, low toms) and the rest. Each band has its own gentle, stereo-linked
// compressor, so a loud kick or bass note is controlled in the low band without pulling the vocals
// and the rest of the mix down, and the upper band gets light "glue" compression. The bands sum back
// flat (Linkwitz-Riley sums to an all-pass), so with no gain reduction the tone is unchanged.
//
// Look-ahead: the audio is delayed by lookaheadMs while the detectors see it undelayed, so each band
// starts reducing before a kick or bass peak arrives instead of letting it through to the limiter.
// The delay is applied whether the compressor is on or off, so A/V sync never jumps when it is toggled.
//
// Real-time safe: no allocation, fixed state, parameters read once per block. Off by default.
#include <algorithm>
#include <array>
#include <cmath>

namespace pulse {

struct BroadcastBusDynamics {
 static constexpr double crossoverHz=120.0;
 // Fixed, deliberately gentle ballistics (broadcast bus practice).
 static constexpr float lowRatio=4.f,lowAttackMs=5.f,lowReleaseMs=150.f,lookaheadMs=5.f;
 static constexpr int maxLookahead=1024;   // samples; 5 ms needs 960 at 192 kHz
 static int lookaheadSamples(double rate){return std::clamp((int)std::lround(lookaheadMs*.001*rate),0,maxLookahead-1);}
 static constexpr float glueRatio=2.f,glueAttackMs=30.f,glueReleaseMs=250.f;
 static constexpr float kneeDb=6.f,detectorMs=10.f,lowDetectorMs=20.f,fadeMs=20.f;
 static constexpr float minThresholdDb=-40.f,maxThresholdDb=0.f,maxMakeupDb=12.f;

 struct Settings{bool enabled=false;float lowThresholdDb=-18.f,glueThresholdDb=-18.f,makeupDb=0.f;};

 // Linkwitz-Riley 4th order = two cascaded 2nd-order Butterworth sections (Q = 1/sqrt 2).
 struct Biquad{double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
  double process(double x){const double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
  void reset(){z1=z2=0;}};
 struct Crossover{Biquad lp[2],hp[2];
  void configure(double rate){const double w=2*3.14159265358979323846*crossoverHz/rate,c=std::cos(w),s=std::sin(w),alpha=s/(2*0.70710678118654752);
   const double a0=1+alpha;Biquad l,h;
   l.b0=(1-c)/2/a0;l.b1=(1-c)/a0;l.b2=(1-c)/2/a0;l.a1=-2*c/a0;l.a2=(1-alpha)/a0;
   h.b0=(1+c)/2/a0;h.b1=-(1+c)/a0;h.b2=(1+c)/2/a0;h.a1=l.a1;h.a2=l.a2;
   for(auto& f:lp){const double z1=f.z1,z2=f.z2;f=l;f.z1=z1;f.z2=z2;}for(auto& f:hp){const double z1=f.z1,z2=f.z2;f=h;f.z1=z1;f.z2=z2;}}
  void split(double x,double& low,double& high){low=lp[1].process(lp[0].process(x));high=hp[1].process(hp[0].process(x));}
  void reset(){for(auto& f:lp)f.reset();for(auto& f:hp)f.reset();}};

 // Stereo-linked feed-forward compressor: RMS detector, soft knee, attack/release on the gain (dB).
 struct Band{float power=0,reductionDb=0;
  void reset(){power=0;reductionDb=0;}
  float gainDb(float l,float r,float thresholdDb,float ratio,float detector,float attack,float release){
   const float p=std::max(l*l,r*r);power+=detector*(p-power);
   const float level=10.f*std::log10(power+1.e-12f),over=level-thresholdDb;
   float target=0.f;const float slope=1.f/ratio-1.f;
   if(2*over>kneeDb)target=slope*over;else if(2*over>-kneeDb){const float k=over+kneeDb/2;target=slope*k*k/(2*kneeDb);}
   reductionDb+=(target<reductionDb?attack:release)*(target-reductionDb);
   return reductionDb;}};

 std::array<Crossover,2> crossover;Band low,glue;
 std::array<std::array<float,maxLookahead>,6> delay{};int delayCursor=0;   // low L/R, high L/R, dry L/R
 double lastRate=0;float mix=0,makeup=1,peakLowDb=0,peakGlueDb=0;bool active=false;int warmup=0;   // samples left before the fade-in starts

 void reset(){for(auto& c:crossover)c.reset();low.reset();glue.reset();mix=0;active=false;peakLowDb=peakGlueDb=0;}
 void clearDelay(){for(auto& d:delay)d.fill(0.f);delayCursor=0;}
 static float coefficient(float ms,double rate){return 1.f-std::exp(-1000.f/(std::max(.1f,ms)*(float)rate));}
 static Settings sanitise(Settings s){
  auto clamp=[](float v,float lo,float hi,float fallback){return std::isfinite(v)?std::clamp(v,lo,hi):fallback;};
  s.lowThresholdDb=clamp(s.lowThresholdDb,minThresholdDb,maxThresholdDb,-18.f);
  s.glueThresholdDb=clamp(s.glueThresholdDb,minThresholdDb,maxThresholdDb,-18.f);
  s.makeupDb=clamp(s.makeupDb,0.f,maxMakeupDb,0.f);return s;}

 // In place. Switching on or off crossfades over 20 ms. While off only the fixed delay runs.
 void process(float* l,float* r,int n,double rate,Settings settings){
  if(!l||!r||n<=0)return;
  settings=sanitise(settings);
  rate=std::isfinite(rate)?std::max(8000.,rate):48000.;
  const int look=lookaheadSamples(rate);
  if(rate!=lastRate){for(auto& c:crossover)c.configure(rate);clearDelay();lastRate=rate;}
  auto tap=[&](int line,float in){auto& d=delay[(size_t)line];const int at=(delayCursor-look+maxLookahead)%maxLookahead;const float out=look>0?d[(size_t)at]:in;d[(size_t)delayCursor]=in;return out;};
  auto advance=[&]{delayCursor=(delayCursor+1)%maxLookahead;};
  if(!settings.enabled&&!active){
   for(int i=0;i<n;++i){const float x0=std::isfinite(l[i])?l[i]:0.f,x1=std::isfinite(r[i])?r[i]:0.f;l[i]=tap(4,x0);r[i]=tap(5,x1);advance();}
   return;}
  // Switching on: run the filters and detectors silently for 50 ms (filters settle, band delay lines
  // fill) before fading in, so the fade never blends in a start-up transient.
  if(!active){for(auto& c:crossover)c.reset();low.reset();glue.reset();mix=0;active=true;warmup=look+(int)(.05*rate);}
  const float detector=coefficient(detectorMs,rate),lowDetector=coefficient(lowDetectorMs,rate);
  const float la=coefficient(lowAttackMs,rate),lr=coefficient(lowReleaseMs,rate),ga=coefficient(glueAttackMs,rate),gr=coefficient(glueReleaseMs,rate);
  const float fade=1.f/std::max(1.f,fadeMs*.001f*(float)rate),target=settings.enabled?1.f:0.f;
  const float makeupTarget=std::pow(10.f,settings.makeupDb/20.f),makeupStep=coefficient(50.f,rate);
  for(int i=0;i<n;++i){
   const float x0=std::isfinite(l[i])?l[i]:0.f,x1=std::isfinite(r[i])?r[i]:0.f;
   double lo0,hi0,lo1,hi1;crossover[0].split(x0,lo0,hi0);crossover[1].split(x1,lo1,hi1);
   const float lowDb=low.gainDb((float)lo0,(float)lo1,settings.lowThresholdDb,lowRatio,lowDetector,la,lr);
   const float glueDb=glue.gainDb((float)hi0,(float)hi1,settings.glueThresholdDb,glueRatio,detector,ga,gr);
   const float dl0=tap(0,(float)lo0),dl1=tap(1,(float)lo1),dh0=tap(2,(float)hi0),dh1=tap(3,(float)hi1),dry0=tap(4,x0),dry1=tap(5,x1);advance();
   const float gl=std::pow(10.f,lowDb/20.f),gg=std::pow(10.f,glueDb/20.f);
   makeup+=makeupStep*(makeupTarget-makeup);
   const float y0=(dl0*gl+dh0*gg)*makeup,y1=(dl1*gl+dh1*gg)*makeup;
   if(warmup>0)--warmup;else mix=mix<target?std::min(target,mix+fade):std::max(target,mix-fade);
   l[i]=dry0+(y0-dry0)*mix;r[i]=dry1+(y1-dry1)*mix;
   peakLowDb=std::max(peakLowDb,-lowDb);peakGlueDb=std::max(peakGlueDb,-glueDb);
  }
  if(!settings.enabled&&mix<=0.f){active=false;warmup=0;}
 }
};
}
