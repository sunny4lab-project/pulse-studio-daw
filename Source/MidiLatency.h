#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <mutex>
#include <vector>
#include <juce_audio_devices/juce_audio_devices.h>
// MIDI input latency measurement for hardware acceptance (MIDI-01).
// With a MIDI cable (or a driver loopback port) from a MIDI output back to the instrument's MIDI
// input, the meter sends numbered probe notes and times their return through the same input path
// the instruments use. Probes are channel-16 notes with velocity 1; they are consumed by the router
// while the meter runs, so instruments never play them. The input latency is estimated as half the
// MIDI round trip; the time to sound adds the audio buffer and the device output latency.
namespace pulse::midilatency {

struct Stats {
 int sent = 0, received = 0;
 double medianMs = 0, minMs = 0, maxMs = 0, jitterMs = 0;   // round trip; jitter = max - min
 bool valid() const { return received > 0; }
 double inputMs() const { return medianMs * 0.5; }
};

inline Stats summarise(std::vector<double> roundTrips, int sent) {
 Stats s; s.sent = sent; s.received = (int)roundTrips.size();
 if (roundTrips.empty()) return s;
 std::sort(roundTrips.begin(), roundTrips.end());
 const auto n = roundTrips.size();
 s.medianMs = n % 2 ? roundTrips[n / 2] : 0.5 * (roundTrips[n / 2 - 1] + roundTrips[n / 2]);
 s.minMs = roundTrips.front(); s.maxMs = roundTrips.back(); s.jitterMs = s.maxMs - s.minMs;
 return s;
}

// Time from a key press to sound at the outputs, in milliseconds.
inline double playingLatencyMs(const Stats& s, int bufferSamples, int outputLatencySamples, double sampleRate) {
 if (!s.valid() || sampleRate <= 0) return 0;
 return s.inputMs() + 1000.0 * (bufferSamples + outputLatencySamples) / sampleRate;
}

inline bool isProbe(const juce::MidiMessage& m) { return m.isNoteOn() && m.getChannel() == 16 && m.getVelocity() == 1; }

class Meter final : private juce::Timer {
public:
 static constexpr int probes = 20;
 static constexpr int intervalMs = 60;
 static constexpr int timeoutMs = 1000;   // after the last probe
 std::function<void(const Stats&)> onFinished;   // message thread

 // Starts sending probes through `send` (normally a MidiOutput). Returns false if already running.
 bool start(std::function<void(const juce::MidiMessage&)> send) {
  if (running.load()) return false;
  sender = std::move(send);
  { std::lock_guard<std::mutex> lock(mutex); sentAt.assign(probes, -1.0); trips.clear(); }
  next = 0; finishedSending = 0; running = true;
  startTimer(intervalMs);
  return true;
 }
 void cancel() { if (!running.exchange(false)) return; stopTimer(); sender = nullptr; }
 bool isRunning() const { return running.load(); }

 // Called from the MIDI input thread for every incoming message. Returns true if the message was a
 // probe (the caller then does not route it to instruments).
 bool received(const juce::MidiMessage& m, double nowMs) {
  if (!running.load(std::memory_order_relaxed) || !isProbe(m)) return false;
  const int k = m.getNoteNumber();
  std::lock_guard<std::mutex> lock(mutex);
  if (k < 0 || k >= (int)sentAt.size() || sentAt[(size_t)k] < 0) return true;
  trips.push_back(nowMs - sentAt[(size_t)k]); sentAt[(size_t)k] = -1.0;
  return true;
 }
 void tickForTest() { timerCallback(); }   // tests drive the meter without a message loop
 Stats result() const { std::lock_guard<std::mutex> lock(mutex); return summarise(trips, next); }

private:
 std::atomic<bool> running{false};
 std::function<void(const juce::MidiMessage&)> sender;
 mutable std::mutex mutex;
 std::vector<double> sentAt, trips;
 int next = 0; double finishedSending = 0;

 void timerCallback() override {
  if (!running.load()) { stopTimer(); return; }
  const double now = juce::Time::getMillisecondCounterHiRes();
  if (next < probes) {
   const auto on = juce::MidiMessage::noteOn(16, next, (juce::uint8)1), off = juce::MidiMessage::noteOff(16, next);
   { std::lock_guard<std::mutex> lock(mutex); sentAt[(size_t)next] = now; }
   if (sender) { sender(on); sender(off); }
   if (++next == probes) finishedSending = now;
   return;
  }
  bool outstanding = false;
  { std::lock_guard<std::mutex> lock(mutex); outstanding = std::any_of(sentAt.begin(), sentAt.end(), [](double t) { return t >= 0; }); }
  if (outstanding && now - finishedSending < timeoutMs) return;
  stopTimer(); running = false; sender = nullptr;
  if (onFinished) onFinished(result());
 }
};

} // namespace pulse::midilatency
