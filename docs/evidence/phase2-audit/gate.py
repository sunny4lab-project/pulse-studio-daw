"""From repository root, compare actual gate methods with an editor holding ownership."""
import pathlib,subprocess,tempfile
prelude=r'''
#include <atomic>
#include <thread>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
namespace pulse {struct CallbackDeadline {
 static void raise(std::atomic<std::uint32_t>& a,std::uint32_t v) {
  auto cur=a.load(std::memory_order_relaxed);
  while(cur<v&&!a.compare_exchange_weak(cur,v,std::memory_order_relaxed)){}
 }
};}
struct Gate{
 std::atomic<bool> callbackGate{true};
 std::atomic<double> rate{48000};
 std::atomic<std::uint64_t> gateWaits{0};
 std::atomic<std::uint32_t> gateWaitMaxMicros{0};
'''
main=r'''
};
int main(){
 Gate g;
 for(int n:{16,32,64}){
  double t[2000],sum=0;int missed=0;
  for(auto& x:t){
   auto a=std::chrono::steady_clock::now();
   if(g.acquireGateForBlock(n)||!g.callbackGate.load())return 2;
   x=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-a).count();
   sum+=x;missed+=x>n/0.048;
  }
  std::sort(t,t+2000);
  printf("%d,%.3f,%.3f,%.3f,%.3f,%.3f,%d\n",n,sum/2000,t[1899],t[1979],t[1997],t[1999],missed);
 }
}
'''
print('revision,block,mean_us,p95_us,p99_us,p999_us,max_us,over_deadline')
with tempfile.TemporaryDirectory() as d:
 for rev in ['d4d4e31','119d46b']:
  src=subprocess.check_output(['git','show',rev+':Source/AudioEngine.h'],text=True)
  method=src[src.index(' bool acquireGateForBlock('):src.index(' bool acquireCallbackGate(')]
  path=pathlib.Path(d)/'gate.cpp'
  path.write_text(prelude+method+main)
  subprocess.run(['g++','-std=c++17','-O3',str(path),'-o',d+'/gate'],check=True)
  for line in subprocess.check_output([d+'/gate'],text=True).splitlines(): print(rev+','+line)
