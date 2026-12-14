// The only translation unit that includes operating-system headers (see Platform.h).
#include "Platform.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <psapi.h>
 #include <csignal>
 #include <cstdlib>
#else
 #include <csignal>
 #include <ctime>
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <sys/resource.h>
 #include <sys/stat.h>
 #include <unistd.h>
 #if defined(__APPLE__)
  #include <mach/mach.h>
  #if __has_include(<os/os_sync_wait_on_address.h>)
   #include <os/os_sync_wait_on_address.h>   // macOS 14.4+: futex-style wait/wake, usable across processes
   #define PULSE_HAS_OS_SYNC 1
  #endif
 #endif
 #if defined(__linux__)
  #include <fstream>
  #include <linux/futex.h>
  #include <sys/syscall.h>
 #endif
#endif

namespace pulse::platform {

long long residentKb(){
#if defined(__linux__)
 std::ifstream f("/proc/self/status");std::string line;
 while(std::getline(f,line))if(line.rfind("VmRSS:",0)==0)return std::atoll(line.c_str()+6);
 return -1;
#elif defined(__APPLE__)
 mach_task_basic_info info{};mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
 return task_info(mach_task_self(),MACH_TASK_BASIC_INFO,(task_info_t)&info,&count)==KERN_SUCCESS?(long long)(info.resident_size/1024):-1;
#elif defined(_WIN32)
 PROCESS_MEMORY_COUNTERS pmc{};return GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof pmc)?(long long)(pmc.WorkingSetSize/1024):-1;
#else
 return -1;
#endif
}
long long peakResidentKb(){
#if defined(_WIN32)
 PROCESS_MEMORY_COUNTERS pmc{};return GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof pmc)?(long long)(pmc.PeakWorkingSetSize/1024):-1;
#else
 rusage u{};getrusage(RUSAGE_SELF,&u);
 #if defined(__APPLE__)
 return (long long)(u.ru_maxrss/1024);   // bytes on macOS
 #else
 return (long long)u.ru_maxrss;          // kilobytes on Linux
 #endif
#endif
}
double processCpuSeconds(){
#if defined(_WIN32)
 FILETIME a,b,k,us;if(!GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&us))return -1;
 auto t=[](FILETIME f){return (double)(((unsigned long long)f.dwHighDateTime<<32)|f.dwLowDateTime)*1e-7;};return t(k)+t(us);
#else
 rusage u{};getrusage(RUSAGE_SELF,&u);
 return u.ru_utime.tv_sec+u.ru_utime.tv_usec*1e-6+u.ru_stime.tv_sec+u.ru_stime.tv_usec*1e-6;
#endif
}
#if defined(_WIN32)
static std::atomic<double> cyclesPerNanosecond{0.0};
void calibrateThreadCpuClock(){
 if(cyclesPerNanosecond.load()>0.0)return;
 ULONG64 c0=0,c1=0;const auto t0=std::chrono::steady_clock::now();if(!QueryThreadCycleTime(GetCurrentThread(),&c0))return;
 auto t1=t0;volatile unsigned sink=0;do{for(int i=0;i<10000;++i)sink=sink+(unsigned)i;t1=std::chrono::steady_clock::now();}while(t1-t0<std::chrono::milliseconds(20));
 if(!QueryThreadCycleTime(GetCurrentThread(),&c1))return;
 const double ns=(double)std::chrono::duration_cast<std::chrono::nanoseconds>(t1-t0).count();
 if(ns>0&&c1>c0)cyclesPerNanosecond.store((double)(c1-c0)/ns);   // the thread ran (almost) the whole time: cycles per wall ns
}
std::int64_t threadCpuNanoseconds(){
 const double k=cyclesPerNanosecond.load(std::memory_order_relaxed);if(k<=0.0)return -1;
 ULONG64 c=0;if(!QueryThreadCycleTime(GetCurrentThread(),&c))return -1;return (std::int64_t)((double)c/k);
}
#else
void calibrateThreadCpuClock(){}
std::int64_t threadCpuNanoseconds(){
 timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)return -1;return (std::int64_t)t.tv_sec*1000000000LL+t.tv_nsec;
}
#endif
void ignoreBrokenPipeSignal(){
#if !defined(_WIN32)
 ::signal(SIGPIPE,SIG_IGN);
#endif
}
#if defined(_WIN32)
static LONG WINAPI terminateOnUnhandledException(EXCEPTION_POINTERS* info){
 const UINT code=info&&info->ExceptionRecord?(UINT)info->ExceptionRecord->ExceptionCode:3u;
 TerminateProcess(GetCurrentProcess(),code?code:3u);
 return EXCEPTION_EXECUTE_HANDLER;
}
static void terminateOnAbort(int){TerminateProcess(GetCurrentProcess(),3u);}
void exitImmediatelyOnCrash(){
 // No "program has stopped working" box and no WER report for this process. abort() would otherwise
 // call __fastfail (straight to WER, past any exception filter) because _CALL_REPORTFAULT is set.
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
 ::signal(SIGABRT,terminateOnAbort);
 SetUnhandledExceptionFilter(terminateOnUnhandledException);
}
#else
static void exitOnFatalSignal(int signal){_exit(128+signal);}   // async-signal-safe
void exitImmediatelyOnCrash(){
 struct sigaction action{};action.sa_handler=exitOnFatalSignal;sigemptyset(&action.sa_mask);action.sa_flags=SA_RESETHAND;
 for(int s:{SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE})sigaction(s,&action,nullptr);
}
#endif

// ---- SharedMemory -----------------------------------------------------------------------------
SharedMemory::~SharedMemory(){close();}
bool SharedMemory::create(const std::string& name,std::size_t bytes){return map(name,bytes,true);}
bool SharedMemory::open(const std::string& name,std::size_t bytes){return map(name,bytes,false);}
#if defined(_WIN32)
void SharedMemory::close(){
 if(ptr)UnmapViewOfFile(ptr);if(handle!=-1&&handle!=0)CloseHandle((HANDLE)handle);
 ptr=nullptr;handle=-1;owner=false;
}
bool SharedMemory::map(const std::string& name,std::size_t bytes,bool make){
 close();key="Local\\"+name;size=bytes;
 HANDLE h=make?CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,(DWORD)bytes,key.c_str())
              :OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,key.c_str());
 if(!h)return false;handle=(std::intptr_t)h;owner=make;
 ptr=MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,bytes);return ptr!=nullptr;
}
#else
void SharedMemory::close(){
 if(ptr)munmap(ptr,size);if(handle>=0)::close((int)handle);
 if(owner&&!key.empty())shm_unlink(key.c_str());
 ptr=nullptr;handle=-1;owner=false;
}
bool SharedMemory::map(const std::string& name,std::size_t bytes,bool make){
 close();key="/"+name;size=bytes;
 const int fd=shm_open(key.c_str(),make?(O_CREAT|O_EXCL|O_RDWR):O_RDWR,0600);if(fd<0)return false;
 handle=fd;owner=make;
 if(make&&ftruncate(fd,(off_t)bytes)!=0){close();return false;}
 void* p=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(p==MAP_FAILED){close();return false;}
 ptr=p;return true;
}
#endif

// ---- Doorbell ---------------------------------------------------------------------------------
Doorbell::~Doorbell(){
#if defined(_WIN32)
 if(event)CloseHandle((HANDLE)event);
#endif
}
#if defined(_WIN32)
bool Doorbell::create(const std::string& name){event=CreateEventA(nullptr,FALSE,FALSE,("Local\\"+name).c_str());return event!=nullptr;}
bool Doorbell::open(const std::string& name){event=OpenEventA(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,("Local\\"+name).c_str());return event!=nullptr;}
#else
bool Doorbell::create(const std::string&){return true;}
bool Doorbell::open(const std::string&){return true;}
#endif
void Doorbell::ring(std::atomic<std::uint32_t>& word){
#if defined(__linux__)
 syscall(SYS_futex,reinterpret_cast<std::uint32_t*>(&word),FUTEX_WAKE,1,nullptr,nullptr,0);
#elif defined(_WIN32)
 (void)word;SetEvent((HANDLE)event);
#elif defined(PULSE_HAS_OS_SYNC)
 if(__builtin_available(macOS 14.4,*))os_sync_wake_by_address_any(&word,sizeof(std::uint32_t),OS_SYNC_WAKE_BY_ADDRESS_SHARED);
#else
 (void)word;
#endif
}
// Busy-wait hint for the last few ms of a precise wait (no system call, keeps the core).
static inline void cpuRelax()noexcept{
#if defined(__aarch64__)||defined(__arm64__)
 for(int i=0;i<32;++i)__asm__ __volatile__("yield");
#elif defined(__x86_64__)||defined(__i386__)
 for(int i=0;i<32;++i)__builtin_ia32_pause();
#endif
}
bool Doorbell::waitChange(std::atomic<std::uint32_t>& word,std::uint32_t seen,double timeoutSec,bool precise){
 const auto start=std::chrono::steady_clock::now();
 auto left=[&]{return timeoutSec-std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
 for(int i=0;i<64;++i)if(word.load(std::memory_order_acquire)!=seen)return true;   // brief spin
 while(word.load(std::memory_order_acquire)==seen){
  const double remaining=left();if(remaining<=0)return false;
#if defined(__linux__)
  // A timed futex wait can wake late: timer slack (a few hundred microseconds) and, on a
  // shared mapping, the kernel's page lookup, which stalls for milliseconds while the other
  // process is exiting (a crashed helper). For precise waits block only while more than
  // 5 ms is left and spin through the final stretch, as on Windows and macOS.
  if(precise&&remaining<=0.005){cpuRelax();continue;}
  const double sleepFor=precise?remaining-0.004:remaining;
  timespec ts{(time_t)sleepFor,(long)((sleepFor-(double)(time_t)sleepFor)*1e9)};
  syscall(SYS_futex,reinterpret_cast<std::uint32_t*>(&word),FUTEX_WAIT,seen,&ts,nullptr,0);
#elif defined(_WIN32)
  // A timed wait is rounded to the system timer tick (up to 15.6 ms), far longer than an audio
  // budget. Signals wake immediately, so use the event only when there is time to spare and
  // yield-spin through the last stretch before the deadline.
  if(!precise)WaitForSingleObject((HANDLE)event,(DWORD)std::max(1.0,std::ceil(remaining*1000.0)));
  else if(remaining>0.020)WaitForSingleObject((HANDLE)event,(DWORD)((remaining-0.017)*1000.0));
  else SwitchToThread();
#else
 #if defined(PULSE_HAS_OS_SYNC)
  if(__builtin_available(macOS 14.4,*)){
   // Wake-ups are immediate, but a timed wait can end about 1 ms late (timer coalescing),
   // which overruns an audio budget of a few ms. As on Windows: for precise waits, block
   // only while there are more than 3 ms to spare and yield-spin through the final stretch.
   if(!precise)os_sync_wait_on_address_with_timeout(&word,seen,sizeof(std::uint32_t),OS_SYNC_WAIT_ON_ADDRESS_SHARED,OS_CLOCK_MACH_ABSOLUTE_TIME,(std::uint64_t)(remaining*1e9));
   else if(remaining>0.004)os_sync_wait_on_address_with_timeout(&word,seen,sizeof(std::uint32_t),OS_SYNC_WAIT_ON_ADDRESS_SHARED,OS_CLOCK_MACH_ABSOLUTE_TIME,(std::uint64_t)((remaining-0.003)*1e9));
   else cpuRelax();   // spin, don't yield: a yield can hand the core away for a full 10 ms quantum
   continue;
  }
 #endif
  // Fallback: sleeps that can oversleep are kept to a quarter of the time left; near the deadline, yield-spin.
  if(!precise)std::this_thread::sleep_for(std::chrono::duration<double>(std::min(.005,remaining)));
  else if(remaining>0.003)std::this_thread::sleep_for(std::chrono::duration<double>(std::min(100e-6,remaining*.25)));
  else cpuRelax();
#endif
 }
 return true;
}

}
