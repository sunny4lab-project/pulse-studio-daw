#pragma once
// Phase 9 (INST-P9-01) allocation probe for the realtime-safety tests: replaces the global operator new / delete with
// thin malloc / free wrappers that count calls made on a thread while it is "armed". Outside an armed scope the only
// cost is one thread-local flag check. Include in exactly one translation unit (Main.cpp).
#include <atomic>
#include <cstdlib>
#include <new>
#include "AudioThreadAlloc.h"

namespace pulse::allocprobe {
inline thread_local bool armed = false;
inline std::atomic<long> allocations{0}, releases{0};
// Counts allocations and frees made by this thread while alive.
struct Scope {
  Scope() { allocations = 0; releases = 0; armed = true; }
  ~Scope() { armed = false; }
  long count() const { return allocations.load() + releases.load(); }
};
inline void* allocate(std::size_t n) { if (armed) allocations.fetch_add(1, std::memory_order_relaxed); if (pulse::rtalloc::audioThread) pulse::rtalloc::audioAllocations.fetch_add(1, std::memory_order_relaxed); return std::malloc(n ? n : 1); }
inline void release(void* p) { if (p && armed) releases.fetch_add(1, std::memory_order_relaxed); if (p && pulse::rtalloc::audioThread) pulse::rtalloc::audioAllocations.fetch_add(1, std::memory_order_relaxed); std::free(p); }
}  // namespace pulse::allocprobe

void* operator new(std::size_t n) { if (void* p = pulse::allocprobe::allocate(n)) return p; throw std::bad_alloc(); }
void* operator new[](std::size_t n) { if (void* p = pulse::allocprobe::allocate(n)) return p; throw std::bad_alloc(); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return pulse::allocprobe::allocate(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return pulse::allocprobe::allocate(n); }
void operator delete(void* p) noexcept { pulse::allocprobe::release(p); }
void operator delete[](void* p) noexcept { pulse::allocprobe::release(p); }
void operator delete(void* p, std::size_t) noexcept { pulse::allocprobe::release(p); }
void operator delete[](void* p, std::size_t) noexcept { pulse::allocprobe::release(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { pulse::allocprobe::release(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { pulse::allocprobe::release(p); }
