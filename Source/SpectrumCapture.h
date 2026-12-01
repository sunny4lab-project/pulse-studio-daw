#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>

namespace pulse {
// A single outstanding frame from the audio callback to the message thread.
class SpectrumCapture {
public:
 static constexpr int fftOrder = 10;
 static constexpr std::size_t frameSize = 1u << fftOrder;
 struct Frame {
  std::array<std::array<float, frameSize>, 2> channels{};
  double rate = 0;
 };

 void request() noexcept {
  auto expected = State::idle;
  state.compare_exchange_strong(expected, State::requested, std::memory_order_release);
 }

 void push(const float* left, const float* right, int samples, double rate) noexcept {
  if (state.load(std::memory_order_acquire) != State::requested || samples <= 0 || rate <= 0)
   return;
  if (frame.rate != rate) {
   frame.rate = rate;
   filled = 0;
  }
  const auto count = std::min(static_cast<std::size_t>(samples), frameSize - filled);
  std::copy_n(left, count, frame.channels[0].data() + filled);
  std::copy_n(right, count, frame.channels[1].data() + filled);
  filled += count;
  if (filled == frameSize) {
   filled = 0;
   state.store(State::ready, std::memory_order_release);
  }
 }

 bool read(Frame& destination) noexcept {
  if (state.load(std::memory_order_acquire) != State::ready)
   return false;
  destination = frame;
  state.store(State::idle, std::memory_order_release);
  return true;
 }

private:
 enum class State { idle, requested, ready };
 static_assert(std::atomic<State>::is_always_lock_free);
 std::atomic<State> state{State::idle};
 Frame frame;
 std::size_t filled = 0;
};
}
