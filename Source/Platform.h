#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
// Operating-system calls used by the benchmark and the plugin sandbox. Implemented in Platform.cpp,
// the only file that includes <windows.h> or POSIX headers: those headers define names such as
// Rectangle, min and max that clash with JUCE and the standard library everywhere else.
namespace pulse::platform {

long long residentKb();          // current resident memory, -1 if unknown
long long peakResidentKb();      // peak resident memory, -1 if unknown
double processCpuSeconds();      // user + system CPU time of this process, -1 if unknown
// Phase 2 (PH2-01 classification): CPU time consumed by the calling thread, in nanoseconds; -1 if unknown. Cheap enough to
// call twice per audio callback. Windows counts thread cycles (QueryThreadCycleTime) and converts them with a rate measured
// once by calibrateThreadCpuClock() (call it off the audio thread, e.g. at device start; it spins for about 20 ms once).
std::int64_t threadCpuNanoseconds();
void calibrateThreadCpuClock();
void ignoreBrokenPipeSignal();   // POSIX: writes to a closed pipe fail instead of ending the process
// Helper processes only (plugin scan, plugin sandbox, instrument render): a crash or abort() ends the
// process at once with a failure exit code, without the operating system's crash reporter. Windows
// Error Reporting (WerFault) otherwise keeps a crashed helper alive for about two seconds, so the
// host saw a crashing plugin as "Timed out" (PLUG-01, Windows testPluginScanning). On macOS it also
// keeps ReportCrash from loading the machine while the host's audio callback runs.
void exitImmediatelyOnCrash();

// Named shared memory, created by one process and opened by another.
class SharedMemory {
public:
 SharedMemory()=default;~SharedMemory();
 SharedMemory(const SharedMemory&)=delete;SharedMemory& operator=(const SharedMemory&)=delete;
 bool create(const std::string& name,std::size_t bytes);
 bool open(const std::string& name,std::size_t bytes);
 void* data()const{return ptr;}
 void close();
private:
 bool map(const std::string& name,std::size_t bytes,bool make);
 void* ptr=nullptr;std::size_t size=0;bool owner=false;std::string key;
 std::intptr_t handle=-1;    // fd on POSIX, HANDLE on Windows
};

// Cross-process wake-up for a 32-bit counter in shared memory: futex on Linux, a named event on
// Windows, spin and short sleeps on macOS.
class Doorbell {
public:
 Doorbell()=default;~Doorbell();
 Doorbell(const Doorbell&)=delete;Doorbell& operator=(const Doorbell&)=delete;
 bool create(const std::string& name);
 bool open(const std::string& name);
 void ring(std::atomic<std::uint32_t>& word);
 // Waits while word==seen, up to timeoutSec. Returns true once it differs.
 // precise: must not overrun the timeout (audio thread). Relaxed waits may overrun but never spin.
 bool waitChange(std::atomic<std::uint32_t>& word,std::uint32_t seen,double timeoutSec,bool precise=true);
private:
 void* event=nullptr;
};

}
