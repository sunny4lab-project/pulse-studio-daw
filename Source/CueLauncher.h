#pragma once
// Message-thread side of quantized launches (see LaunchQuantize.h).
//
// launch() either acts now (transport stopped, or quantize = Immediately) or
// arms the engine's PendingCue for the next boundary. The audio callback moves
// the transport at the exact sample; anything else (a broadcast scene recall)
// runs here on a 5 ms poll right after the boundary. Only one cue is pending:
// a new launch replaces it, and Stop cancels it.
#include <juce_events/juce_events.h>
#include "AudioEngine.h"

namespace pulse::launch {

class CueLauncher final : private juce::Timer {
 public:
  struct Request {
    juce::String label;                 // shown while pending, e.g. "Chorus"
    double jumpTo = -1.0;               // transport seconds, or <0 for none
    double sectionEnd = -1.0;           // for Quantize::Section
    std::function<void()> action;       // message thread, after the boundary
  };

  explicit CueLauncher(Engine& engine) : e(engine) {}
  ~CueLauncher() override { onChange = nullptr; cancel(); }

  Quantize quantize() const { return quantizeFromInt(e.launchQuantize.load()); }
  void setQuantize(Quantize q) { e.launchQuantize = (int)q; notify(); }

  // Returns true if the request is now pending, false if it ran immediately.
  bool launch(Request r) {
    cancel();
    const auto q = quantize();
    if (r.jumpTo >= 0.0) r.jumpTo = juce::jlimit(0.0, std::max(0.0, e.transport.getLengthInSeconds()), r.jumpTo);
    if (q == Quantize::Immediate || !e.transport.isPlaying()) {
      if (r.jumpTo >= 0.0) e.transport.setPosition(r.jumpTo);
      if (r.action) r.action();
      notify();
      return false;
    }
    const double now = e.transport.getCurrentPosition();
    at = boundaryAfter(now, (double)e.projectBpm.load(), e.projectBeats.load(), q, r.sectionEnd);
    pending = std::move(r);
    id = e.launchCue.arm(at, pending.jumpTo);
    startTimer(5);
    notify();
    return true;
  }

  void cancel() {
    if (id == 0) return;
    e.launchCue.cancel();
    id = 0;
    pending = {};
    stopTimer();
    notify();
  }

  bool isPending() const { return id != 0; }
  double pendingTime() const { return at; }
  juce::String pendingLabel() const { return id ? pending.label : juce::String(); }
  // "Chorus at bar 17", "Scene 2 at bar 9, beat 3"
  juce::String pendingText() const {
    if (!id) return {};
    const double bpm = (double)e.projectBpm.load();
    const int beats = std::max(1, e.projectBeats.load());
    const int bar = barAt(at + 1e-6, bpm, beats);
    const int beat = (int)std::floor(std::fmod((at + 1e-6) * bpm / 60.0, (double)beats)) + 1;
    return pending.label + " at bar " + juce::String(bar) + (beat > 1 ? ", beat " + juce::String(beat) : juce::String());
  }

  std::function<void()> onChange;  // pending state changed (for repaint)

  // Test hook: what the 5 ms poll does.
  void pollForTest() { timerCallback(); }

 private:
  void notify() { if (onChange) onChange(); }
  void timerCallback() override {
    if (!id) { stopTimer(); return; }
    if (e.launchCue.fired(id)) {
      auto action = std::move(pending.action);
      id = 0;
      pending = {};
      stopTimer();
      if (action) action();
      notify();
    } else if (!e.transport.isPlaying()) {
      cancel();  // stopped before the boundary: nothing happens
    }
  }

  Engine& e;
  Request pending;
  std::uint32_t id = 0;
  double at = 0.0;
};

}  // namespace pulse::launch
