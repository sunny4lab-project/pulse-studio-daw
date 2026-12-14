#pragma once
// Phase 2 (PH2-01 classification): counts heap allocations and frees made on a live audio callback thread, in the shipped
// application (not only in tests). CallbackDeadline::Scope marks the callback thread for the length of each block; the
// global operator new / delete in AllocationProbe.h (one translation unit) add to the counter while the mark is set.
// A non-zero count points at an allocating plug-in or engine path; it is reported, never acted on.
#include <atomic>
#include <cstdint>
namespace pulse::rtalloc {
inline thread_local bool audioThread=false;
inline std::atomic<std::uint64_t> audioAllocations{0};
}
