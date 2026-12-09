// Build: g++ -O2 -std=c++17 -ISource -iquote <dir with old/BroadcastTruePeakLimiterOld.h> compare.cpp
// old/BroadcastTruePeakLimiterOld.h = `git show 6478b8c:Source/BroadcastTruePeakLimiter.h` with namespace pulse renamed pulse_old.
// Old (release-candidate 6478b8c) vs new broadcast limiter, identical inputs.
// Distortion: bass THD, voice IMD over bass, voice pumping under kicks.
// True peak: independent 128-tap Kaiser-windowed sinc interpolation at 16x and 32x.
#include "BroadcastTruePeakLimiter.h"
#include "old/BroadcastTruePeakLimiterOld.h"
#include <cstdio>
#include <vector>
#include <complex>
#include <functional>
#include <cstdint>
constexpr double PI=3.14159265358979323846;

double besselI0(double x){double s=1,t=1;for(int k=1;k<40;++k){t*=(x/(2*k))*(x/(2*k));s+=t;}return s;}
// Independent true peak (dBTP) of both channels at `over`x oversampling, 64 taps either side.
double truePeakDb(const std::vector<float>& l,const std::vector<float>& r,int over,size_t from){
 constexpr int half=64;const double beta=9.0;
 std::vector<std::vector<double>> h((size_t)over,std::vector<double>(2*half));
 for(int f=0;f<over;++f)for(int k=-half;k<half;++k){double x=k-(double)f/over;double sinc=std::abs(x)<1e-12?1:std::sin(PI*x)/(PI*x);
  double w=std::abs(x)>=half?0:besselI0(beta*std::sqrt(1-(x/half)*(x/half)))/besselI0(beta);h[(size_t)f][(size_t)(k+half)]=sinc*w;}
 double pk=0;
 for(const auto* ch:{&l,&r})for(size_t n=std::max<size_t>(from,half);n+half<ch->size();++n){
  pk=std::max(pk,std::abs((double)(*ch)[n]));
  for(int f=1;f<over;++f){double s=0;for(int k=-half;k<half;++k)s+=h[(size_t)f][(size_t)(k+half)]*(*ch)[n-(size_t)k];pk=std::max(pk,std::abs(s));}}
 return 20*std::log10(pk);
}
double tone(const std::vector<float>& x,double f,double R,size_t from){std::complex<double> s=0;for(size_t i=from;i<x.size();++i)s+=std::polar((double)x[i],-2*PI*f*(double)i/R);return 2*std::abs(s)/(double)(x.size()-from);}

using Run=std::function<void(float*,float*,int,double)>;
Run oldRun=[](float* l,float* r,int n,double R){pulse_old::BroadcastTruePeakLimiter lim;lim.prepare();for(int i=0;i<n;i+=256)lim.process(l+i,r+i,std::min(256,n-i),R,-1.f,100.f,true);};
Run newRun=[](float* l,float* r,int n,double R){pulse::BroadcastTruePeakLimiter lim;lim.prepare();for(int i=0;i<n;i+=256)lim.process(l+i,r+i,std::min(256,n-i),R,-1.f,100.f,true);};

int main(){
 const double R=48000;const int N=(int)R*4;
 std::printf("DISTORTION at 48 kHz, limiter driven about 6 dB over its -1 dBTP ceiling\n");
 for(auto [name,run]:{std::pair<const char*,Run>{"old",oldRun},{"new",newRun}}){
  double thd[3];int fi=0;
  for(double f:{40.0,60.0,100.0}){std::vector<float> l(N),r(N);for(int i=0;i<N;++i)l[i]=r[i]=(float)(1.78*std::sin(2*PI*f*i/R));run(l.data(),r.data(),N,R);
   double a=tone(l,f,R,N/2),h=0;for(int k=2;k<=10;++k){double x=tone(l,f*k,R,N/2);h+=x*x;}thd[fi++]=100*std::sqrt(h)/a;}
  std::vector<float> l(N),r(N);for(int i=0;i<N;++i)l[i]=r[i]=(float)(1.4*std::sin(2*PI*60*i/R)+.3*std::sin(2*PI*1000*i/R));run(l.data(),r.data(),N,R);
  double v=tone(l,1000,R,N/2),s=0;for(int k=1;k<=4;++k){double a=tone(l,1000+60.0*k,R,N/2),b=tone(l,1000-60.0*k,R,N/2);s+=a*a+b*b;}
  std::vector<float> kl(N),kr(N);for(int i=0;i<N;++i){double tk=std::fmod(i/R,.5);double kick=2.2*std::exp(-tk*18)*std::sin(2*PI*55*tk);
   double voice=.25*(std::sin(2*PI*440*i/R)+.5*std::sin(2*PI*880*i/R)+.3*std::sin(2*PI*1320*i/R));kl[i]=kr[i]=(float)(kick+voice);}
  run(kl.data(),kr.data(),N,R);double lo=1e9,hi=0;const int W=480;
  for(int w=N/2;w+W<N;w+=W){std::complex<double> c=0;for(int i=w;i<w+W;++i)c+=std::polar((double)kl[i],-2*PI*440*(double)i/R);double a=2*std::abs(c)/W;lo=std::min(lo,a);hi=std::max(hi,a);}
  std::printf("  %s  bass THD 40 Hz %.3f %%, 60 Hz %.3f %%, 100 Hz %.3f %% | voice IMD over 60 Hz bass %.3f %% | voice dip under kicks %.2f dB\n",name,thd[0],thd[1],thd[2],100*std::sqrt(s)/v,20*std::log10(hi/lo));
 }
 std::printf("\nTRUE PEAK after the limiter (ceiling -1.00 dBTP), independent 16x / 32x measurement, worst of both channels\n");
 for(double rate:{44100.0,48000.0,96000.0}){
  const int M=(int)rate*2;std::uint32_t seed=0x12345678u;auto rnd=[&]{seed=seed*1664525u+1013904223u;return ((seed>>8)&0xffff)/65535.0*2-1;};
  struct Sig{const char* name;std::function<void(std::vector<float>&,std::vector<float>&)> make;};
  std::vector<Sig> sigs={
   {"sine near Nyquist/4 (12 kHz, +1.6 dB)",[&](auto& l,auto& r){for(int i=0;i<M;++i){l[i]=(float)(1.2*std::sin(2*PI*12000*i/rate+PI/4));r[i]=(float)(1.2*std::sin(2*PI*12000*i/rate+PI/3));}}},
   {"sine at fs/4 offset phase (+6 dB)",[&](auto& l,auto& r){for(int i=0;i<M;++i){l[i]=r[i]=(float)(2.0*std::sin(2*PI*(rate/4)*i/rate+PI/4));}}},
   {"high sine 19 kHz (+3 dB)",[&](auto& l,auto& r){for(int i=0;i<M;++i){l[i]=(float)(1.41*std::sin(2*PI*19000*i/rate+.3));r[i]=-l[i];}}},
   {"white noise (+4 dB peaks)",[&](auto& l,auto& r){for(int i=0;i<M;++i){l[i]=(float)(1.6*rnd());r[i]=(float)(1.6*rnd());}}},
   {"square-ish clipped bursts",[&](auto& l,auto& r){for(int i=0;i<M;++i){double x=std::sin(2*PI*997*i/rate)*((i/2048)%2?3:0.2);x=std::clamp(x,-1.6,1.6);l[i]=(float)x;r[i]=(float)(-x);}}},
   {"kick + bass + voice programme",[&](auto& l,auto& r){for(int i=0;i<M;++i){double tk=std::fmod(i/rate,.5);double x=2.2*std::exp(-tk*18)*std::sin(2*PI*55*tk)+.9*std::sin(2*PI*82*i/rate)+.3*std::sin(2*PI*1500*i/rate)+.1*rnd();l[i]=(float)x;r[i]=(float)(x*.8);}}},
   {"single-sample impulses (+8 dB)",[&](auto& l,auto& r){for(int i=0;i<M;++i){l[i]=r[i]=0;}for(int i=1000;i<M;i+=3001){l[i]=2.5f;r[i+1]=-2.5f;}}},
  };
  for(auto& sg:sigs){std::vector<float> l(M),r(M);sg.make(l,r);auto ol=l,orr=r,nl=l,nr=r;oldRun(ol.data(),orr.data(),M,rate);newRun(nl.data(),nr.data(),M,rate);
   std::printf("  %6.1f kHz  %-38s old %+6.2f / %+6.2f   new %+6.2f / %+6.2f dBTP\n",rate/1000,sg.name,truePeakDb(ol,orr,16,0),truePeakDb(ol,orr,32,0),truePeakDb(nl,nr,16,0),truePeakDb(nl,nr,32,0));}
 }
}
