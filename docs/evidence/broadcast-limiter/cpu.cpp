// Build: g++ -O2 -std=c++17 -ISource -iquote <dir with old/BroadcastTruePeakLimiterOld.h> compare.cpp
// old/BroadcastTruePeakLimiterOld.h = `git show 6478b8c:Source/BroadcastTruePeakLimiter.h` with namespace pulse renamed pulse_old.
#include "BroadcastTruePeakLimiter.h"
#include "old/BroadcastTruePeakLimiterOld.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <cstdint>
template<class L> double run(double rate,int block){L lim;lim.prepare();const int secs=20,N=(int)rate*secs;std::vector<float> l(block),r(block);std::uint32_t s=1;
 auto t0=std::chrono::steady_clock::now();for(int k=0;k<N;k+=block){for(int i=0;i<block;++i){s=s*1664525u+1013904223u;l[i]=1.4f*(((s>>8)&0xffff)/32767.5f-1);r[i]=-l[i];}
  lim.process(l.data(),r.data(),block,rate,-1,100,true);lim.measureOutput(l.data(),r.data(),block);}
 return std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()/secs*100;}
int main(){for(double rate:{48000.0,96000.0}){double o=0,n=0;for(int rep=0;rep<3;++rep){o+=run<pulse_old::BroadcastTruePeakLimiter>(rate,256);n+=run<pulse::BroadcastTruePeakLimiter>(rate,256);}
 std::printf("%.0f kHz: old %.2f %% of one core, new %.2f %% (limiter + output true-peak meter, incl. test-signal generation)\n",rate/1000,o/3,n/3);}}
