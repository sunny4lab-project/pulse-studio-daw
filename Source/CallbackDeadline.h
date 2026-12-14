#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include "AudioThreadAlloc.h"
#include "Platform.h"

namespace pulse {
// Lock-free callback telemetry: 1000 units = 100% of the device buffer deadline.
// A deadline miss is a warning, not proof that a driver actually dropped audio.
//
// PH2-01 additions (single writer: the audio thread; any thread may read):
// - a duration histogram in 1% steps up to 300% (plus overflow), so p50/p99/p99.9 of real device
//   callbacks can be reported from the live engine, not only from the synthetic benchmark;
// - the longest callback in microseconds;
// - the interval between callback starts against the buffer period. A callback that finishes in
//   time but starts late (driver, DPC/ISR or scheduler delay) never shows up as a duration miss;
//   lateStarts counts starts more than 1.5 periods after the previous one.
struct CallbackDeadline {
 static constexpr int bins=301;              // bin k = k%..k+1% of the deadline; last bin = 300% and above
 std::atomic<std::uint32_t> latestPermille{0}, peakPermille{0}, missedDeadlines{0};
 std::atomic<std::uint64_t> callbacks{0};
 std::atomic<std::uint32_t> maxMicros{0};
 std::atomic<std::uint32_t> peakIntervalPermille{0}, lateStarts{0};
 std::array<std::atomic<std::uint32_t>,bins> histogram{};
 std::atomic<std::int64_t> lastStartNs{0};   // steady_clock, 0 = no previous callback (after reset)
 // Phase 2 (PH2-01 classification). For every callback over the deadline, the CPU time the callback thread actually used
 // during it is compared with its wall time:
 //   missCpuBound  thread CPU >= 80 % of wall time: the work itself was too long (DSP, plug-ins, allocation, page faults).
 //   missPreempted thread CPU <  50 % of wall time: the thread was not running (OS / VM scheduling, a higher-priority task,
 //                 driver or interrupt work, waiting on a lock). Pulse Studio's audio thread takes no blocking lock, so a
 //                 preempted miss points away from its DSP.
 //   missMixed     in between. missCpuUnknown: no thread clock on this system.
 // blocksWithAllocation / missWithAllocation: blocks in which the callback thread allocated or freed heap memory.
 // maxCpuMicros: the most CPU time one callback used.
 std::atomic<std::uint32_t> missCpuBound{0},missPreempted{0},missMixed{0},missCpuUnknown{0},missWithAllocation{0};
 std::atomic<std::uint64_t> blocksWithAllocation{0};
 std::atomic<std::uint32_t> maxCpuMicros{0};

 void reset() noexcept {
  latestPermille.store(0,std::memory_order_relaxed);
  peakPermille.store(0,std::memory_order_relaxed);
  missedDeadlines.store(0,std::memory_order_relaxed);
  callbacks.store(0,std::memory_order_relaxed);
  maxMicros.store(0,std::memory_order_relaxed);
  peakIntervalPermille.store(0,std::memory_order_relaxed);
  lateStarts.store(0,std::memory_order_relaxed);
  lastStartNs.store(0,std::memory_order_relaxed);
  for(auto& h:histogram)h.store(0,std::memory_order_relaxed);
  for(auto* a:{&missCpuBound,&missPreempted,&missMixed,&missCpuUnknown,&missWithAllocation,&maxCpuMicros})a->store(0,std::memory_order_relaxed);
  blocksWithAllocation.store(0,std::memory_order_relaxed);
 }
 // seconds: wall time of the callback; cpuSeconds: thread CPU time (< 0 unknown); allocated: heap calls during it.
 void classify(double seconds,double cpuSeconds,std::uint64_t allocated,int frames,double sampleRate) noexcept {
  if(frames<=0||!std::isfinite(sampleRate)||sampleRate<=0||!std::isfinite(seconds))return;
  if(allocated>0)blocksWithAllocation.fetch_add(1,std::memory_order_relaxed);
  if(cpuSeconds>=0&&std::isfinite(cpuSeconds))raise(maxCpuMicros,static_cast<std::uint32_t>(std::min(cpuSeconds*1e6,4e9)));
  if(seconds<=(double)frames/sampleRate)return;
  if(allocated>0)missWithAllocation.fetch_add(1,std::memory_order_relaxed);
  if(cpuSeconds<0||!std::isfinite(cpuSeconds)||seconds<=0){missCpuUnknown.fetch_add(1,std::memory_order_relaxed);return;}
  const double share=cpuSeconds/seconds;
  (share>=.8?missCpuBound:share<.5?missPreempted:missMixed).fetch_add(1,std::memory_order_relaxed);
 }

 static void raise(std::atomic<std::uint32_t>& a,std::uint32_t v) noexcept {
  auto cur=a.load(std::memory_order_relaxed);
  while(cur<v&&!a.compare_exchange_weak(cur,v,std::memory_order_relaxed)){}
 }

 void record(double seconds,int frames,double sampleRate) noexcept {
  if(frames<=0||!std::isfinite(seconds)||seconds<0||!std::isfinite(sampleRate)||sampleRate<=0)return;
  const double budget=(double)frames/sampleRate;
  const auto load=static_cast<std::uint32_t>(std::clamp(seconds/budget*1000.0,0.0,100000.0));
  latestPermille.store(load,std::memory_order_relaxed);
  raise(peakPermille,load);
  if(seconds>budget)missedDeadlines.fetch_add(1,std::memory_order_relaxed);
  callbacks.fetch_add(1,std::memory_order_relaxed);
  raise(maxMicros,static_cast<std::uint32_t>(std::min(seconds*1e6,4e9)));
  histogram[(size_t)std::min<std::uint32_t>(load/10,bins-1)].fetch_add(1,std::memory_order_relaxed);
 }

 // Call at the start of each callback with its steady_clock time in nanoseconds.
 void recordStart(std::int64_t nowNs,int frames,double sampleRate) noexcept {
  const auto previous=lastStartNs.exchange(nowNs,std::memory_order_relaxed);
  if(previous==0||frames<=0||!std::isfinite(sampleRate)||sampleRate<=0||nowNs<=previous)return;
  const double period=(double)frames/sampleRate,gap=(double)(nowNs-previous)*1e-9;
  raise(peakIntervalPermille,static_cast<std::uint32_t>(std::clamp(gap/period*1000.0,0.0,100000.0)));
  if(gap>1.5*period)lateStarts.fetch_add(1,std::memory_order_relaxed);
 }

 // Percent of the deadline at or below which a fraction q of the recorded callbacks fall
 // (upper edge of the 1% bin; 301 means "300% or more").
 double percentile(double q) const noexcept {
  std::uint64_t total=0;for(auto& h:histogram)total+=h.load(std::memory_order_relaxed);
  if(total==0)return 0;
  const auto want=std::max<std::uint64_t>(1,(std::uint64_t)std::ceil(std::clamp(q,0.0,1.0)*(double)total));
  std::uint64_t seen=0;
  for(int k=0;k<bins;++k){seen+=histogram[(size_t)k].load(std::memory_order_relaxed);if(seen>=want)return k+1.0;}
  return (double)bins;
 }

 struct Scope {
  CallbackDeadline& meter;
  int frames;
  double sampleRate;
  std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
  std::int64_t cpuStart=platform::threadCpuNanoseconds();
  std::uint64_t allocStart=rtalloc::audioAllocations.load(std::memory_order_relaxed);
  bool wasAudio=rtalloc::audioThread;
  Scope(CallbackDeadline& m,int n,double rate)noexcept:meter(m),frames(n),sampleRate(rate){
   rtalloc::audioThread=true;
   meter.recordStart(std::chrono::duration_cast<std::chrono::nanoseconds>(started.time_since_epoch()).count(),n,rate);
  }
  ~Scope()noexcept {
   const double wall=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
   const std::int64_t cpuEnd=cpuStart>=0?platform::threadCpuNanoseconds():-1;
   const std::uint64_t allocated=rtalloc::audioAllocations.load(std::memory_order_relaxed)-allocStart;
   rtalloc::audioThread=wasAudio;
   meter.record(wall,frames,sampleRate);
   meter.classify(wall,cpuEnd>=0&&cpuEnd>=cpuStart?(double)(cpuEnd-cpuStart)*1e-9:-1.0,allocated,frames,sampleRate);
  }
  Scope(const Scope&)=delete;
  Scope& operator=(const Scope&)=delete;
 };
};
}
