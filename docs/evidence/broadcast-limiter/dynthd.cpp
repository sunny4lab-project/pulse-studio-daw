#include "BroadcastBusDynamics.h"
#include <cstdio>
#include <vector>
#include <complex>
constexpr double PI=3.14159265358979323846,R=48000;
double tone(const std::vector<float>& x,double f,size_t from,size_t to){std::complex<double> s=0;for(size_t i=from;i<to;++i)s+=std::polar((double)x[i],-2*PI*f*(double)i/R);return 2*std::abs(s)/(double)(to-from);}
int main(){for(double f:{30.,40.,60.,100.}){int N=(int)R*3;std::vector<float> l(N),r(N);for(int i=0;i<N;++i)l[i]=r[i]=(float)(.5*std::sin(2*PI*f*i/R));pulse::BroadcastBusDynamics d;pulse::BroadcastBusDynamics::Settings s;s.enabled=true;
 for(int i=0;i<N;i+=256)d.process(l.data()+i,r.data()+i,std::min(256,N-i),R,s);double a=tone(l,f,N/2,N),h=0;for(int k=2;k<=8;++k){double x=tone(l,f*k,N/2,N);h+=x*x;}std::printf("%3.0f Hz at -6 dBFS, %.1f dB reduction: THD %.3f %%\n",f,-d.low.reductionDb,100*std::sqrt(h)/a);}}
