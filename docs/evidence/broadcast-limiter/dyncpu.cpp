#include "BroadcastBusDynamics.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <cstdint>
double run(double rate,bool on){pulse::BroadcastBusDynamics d;pulse::BroadcastBusDynamics::Settings s;s.enabled=on;const int secs=20,N=(int)rate*secs,block=256;std::vector<float> l(block),r(block);std::uint32_t z=1;
 auto t0=std::chrono::steady_clock::now();for(int k=0;k<N;k+=block){for(int i=0;i<block;++i){z=z*1664525u+1013904223u;l[i]=.5f*(((z>>8)&0xffff)/32767.5f-1);r[i]=-l[i];}d.process(l.data(),r.data(),block,rate,s);}
 return std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()/secs*100;}
int main(){for(double rate:{48000.0,96000.0}){double off=0,on=0;for(int k=0;k<3;++k){off+=run(rate,false);on+=run(rate,true);}std::printf("%.0f kHz: compressor off %.2f %% of one core, on %.2f %% (incl. test-signal generation)\n",rate/1000,off/3,on/3);}}
