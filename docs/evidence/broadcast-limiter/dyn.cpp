#include "BroadcastBusDynamics.h"
#include "BroadcastTruePeakLimiter.h"
#include <cstdio>
#include <vector>
#include <complex>
constexpr double PI=3.14159265358979323846,R=48000;
double tone(const std::vector<float>& x,double f,size_t from,size_t to){std::complex<double> s=0;for(size_t i=from;i<to;++i)s+=std::polar((double)x[i],-2*PI*f*(double)i/R);return 2*std::abs(s)/(double)(to-from);}
double lufsish(const std::vector<float>& x,size_t from){double s=0;for(size_t i=from;i<x.size();++i)s+=x[i]*x[i];return 10*std::log10(s/(x.size()-from));}
int main(){
 using D=pulse::BroadcastBusDynamics;
 // 1. Flat when not compressing: thresholds at 0 dBFS, quiet sines.
 double worst=0;for(double f:{30.,60.,100.,120.,150.,300.,1000.,5000.,15000.}){int N=(int)R;std::vector<float> l(N),r(N);for(int i=0;i<N;++i)l[i]=r[i]=(float)(.05*std::sin(2*PI*f*i/R));
  D d;D::Settings s;s.enabled=true;s.lowThresholdDb=0;s.glueThresholdDb=0;for(int i=0;i<N;i+=256)d.process(l.data()+i,r.data()+i,std::min(256,N-i),R,s);
  double a=20*std::log10(tone(l,f,N/2,N)/.05);worst=std::max(worst,std::abs(a));}
 std::printf("1. Response with no compression: within %.3f dB from 30 Hz to 15 kHz\n",worst);
 // 2. Bass distortion in the low band, 60 Hz at -6 dBFS, 12 dB over the low threshold.
 {int N=(int)R*3;std::vector<float> l(N),r(N);for(int i=0;i<N;++i)l[i]=r[i]=(float)(.5*std::sin(2*PI*60*i/R));D d;D::Settings s;s.enabled=true;s.lowThresholdDb=-18;s.glueThresholdDb=-18;
  for(int i=0;i<N;i+=256)d.process(l.data()+i,r.data()+i,std::min(256,N-i),R,s);double f=tone(l,60,N/2,N),h=0;for(int k=2;k<=8;++k){double a=tone(l,60.0*k,N/2,N);h+=a*a;}
  std::printf("2. 60 Hz bass at -6 dBFS through the low band (%.1f dB reduction): THD %.3f %%\n",d.low.reductionDb,100*std::sqrt(h)/f);}
 // 3. Kick + bass + voice, same loudness target: limiter alone vs bus dynamics + limiter.
 int N=(int)R*8;std::vector<float> src(N);for(int i=0;i<N;++i){double tk=std::fmod(i/R,.5);double kick=1.0*std::exp(-tk*18)*std::sin(2*PI*55*tk);
  double bass=.25*std::sin(2*PI*82*i/R);double voice=.12*(std::sin(2*PI*440*i/R)+.5*std::sin(2*PI*880*i/R)+.3*std::sin(2*PI*1320*i/R));src[i]=(float)(kick+bass+voice);}
 auto run=[&](bool dyn,float driveDb,float makeup){std::vector<float> l(N),r(N);float g=std::pow(10.f,driveDb/20);for(int i=0;i<N;++i)l[i]=r[i]=src[i]*g;
  D d;D::Settings s;s.enabled=dyn;s.lowThresholdDb=-18;s.glueThresholdDb=-18;s.makeupDb=makeup;pulse::BroadcastTruePeakLimiter lim;lim.prepare();float maxLim=0;
  for(int i=0;i<N;i+=256){int n=std::min(256,N-i);d.process(l.data()+i,r.data()+i,n,R,s);lim.process(l.data()+i,r.data()+i,n,R,-1,100,true);maxLim=std::max(maxLim,lim.reduction);}
  double lo=1e9,hi=0;const int W=480;for(int w=N/2;w+W<N;w+=W){double a=tone(l,440,w,w+W);lo=std::min(lo,a);hi=std::max(hi,a);}
  std::printf("   %-34s drive %+5.1f dB: level %6.2f dB RMS, voice dip under kicks %5.2f dB, limiter max reduction %4.1f dB, low band %4.1f dB, glue %4.1f dB\n",dyn?"bus dynamics + limiter":"limiter only",driveDb,lufsish(l,N/2),20*std::log10(hi/lo),maxLim,d.peakLowDb,d.peakGlueDb);};
 std::printf("3. Kick + bass + voice into the broadcast output:\n");
 for(float drive:{0.f,4.f,8.f}){run(false,drive,0);run(true,drive,0);run(true,drive,3);run(true,drive,6);}
}
