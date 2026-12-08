#pragma once
// End-to-end delay compensation of the shared reverb/delay sends.
// An impulse goes through channels or Arrangement tracks with different plugin
// latencies; in compensated mode the dry signal and the delay-send echo must each
// arrive at one sample (nothing smeared across the latency differences). In
// low-latency mode, delayed effects are skipped, so dry and echo stay immediate.
#include "TestDiagnostics.h"
#include "ConsolidatedTests.h"
#include "PerformanceBench.h"

namespace pulse {

// Indices of non-silent samples, grouped into clusters of adjacent samples.
inline std::vector<std::pair<int, float>> impulsePeaks(const juce::AudioBuffer<float>& b, int channel) {
  std::vector<std::pair<int, float>> peaks;
  for (int i = 0; i < b.getNumSamples(); ++i)
    if (std::abs(b.getSample(channel, i)) > 1.0e-4f) peaks.push_back({i, b.getSample(channel, i)});
  return peaks;
}

inline bool testSendCompensation() {
  using namespace juce;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  constexpr int block = 256;
  // ---- Live mixer: channel and bus plugin latency, bus sends to the delay return.
  for (const bool compensated : {true, false}) {
    Engine e;
    if (!e.addChannels({0, 1, 2})) return fail(__LINE__);
    e.playback.setSize(2, block); e.pluginBuffer.setSize(2, block);
    for (auto& bus : e.buses) bus.setSize(2, block);
    e.ch[0].bus = 0; e.ch[1].bus = 0; e.ch[2].bus = 1;
    for (auto& c : e.ch) { c.gain = 1; c.mute = false; c.pan = 0; }
    e.master = 1;
    e.channelInserts[0].slots[0].plugin = std::make_unique<TestDelayEffect>(12);
    e.busInserts[0].slots[0].plugin = std::make_unique<TestDelayEffect>(8);
    e.channelInserts[0].prepare(48000, block); e.busInserts[0].prepare(48000, block);
    if (!e.setCompensated(compensated)) return fail(__LINE__);
    e.sends.prepare(48000, block * 2);
    e.sends.enabled = true; e.sends.reverbReturn = 0.f; e.sends.delayReturn = 1.f; e.sends.feedback = 0.f; e.sends.delayMs = 2.5f;
    for (int b = 0; b < busCount; ++b) { e.sends.delaySend[b] = 0.f; e.sends.reverbSend[b] = 0.f; }
    e.sends.delaySend[0] = 1.f; e.sends.delaySend[1] = 1.f;
    AudioBuffer<float> input(3, block), output(2, block), all(2, block * 2);
    input.clear();
    const float* ins[] = {input.getReadPointer(0), input.getReadPointer(1), input.getReadPointer(2)};
    float* outs[] = {output.getWritePointer(0), output.getWritePointer(1)};
    e.enabled = true;
    for (int i = 0; i < 32; ++i) e.audioDeviceIOCallbackWithContext(ins, 3, outs, 2, block, {});
    for (int i = 0; i < 3; ++i) input.setSample(i, 0, .1f);
    for (int k = 0; k < 2; ++k) {
      e.audioDeviceIOCallbackWithContext(ins, 3, outs, 2, block, {});
      for (int c = 0; c < 2; ++c) all.copyFrom(c, k * block, output, c, 0, block);
      input.clear();
    }
    const auto peaks = impulsePeaks(all, 0);
    String text;
    for (auto& p : peaks) text << " " << p.first << ":" << String(p.second, 4);
    testLogLine(String(compensated ? "compensated" : "low-latency") + " bus sends:" + text);
    const int dry = compensated ? 20 : 0;
    const int echo = (int)(2.5 * .001 * 48000);
    // Exactly two arrivals: the dry impulse and one echo, the echo a delay-time after the dry.
    if (peaks.size() != 2 || peaks[0].first != dry) return fail(__LINE__);
    if (std::abs(peaks[1].first - (dry + echo)) > 1) return fail(__LINE__);
  }
  return true;
}

// Arrangement tracks with different track-FX latency, each sending to the delay
// return. Needs the engine's transport, so it runs from Main with a timeline.
inline bool testArrangementSendCompensation(Engine& e, const juce::File& dir) {
  using namespace juce;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  constexpr int blockSize = 256;
  auto impulse = dir.getChildFile("send-impulse.wav");
  {
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os(impulse.createOutputStream());
    if (!os) return fail(__LINE__);
    std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(), 48000, 2, 24, {}, 0));
    if (!w) return fail(__LINE__);
    os.release();
    AudioBuffer<float> b(2, 48000); b.clear();
    b.setSample(0, 4800, .25f); b.setSample(1, 4800, .25f);
    if (!w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples())) return fail(__LINE__);
  }
  TimelineSession model;
  for (int i = 0; i < 2; ++i) {
    TimelineTrack t;
    t.name = i ? "Late" : "Early";
    AudioClip clip; clip.file = impulse; clip.length = 48000;
    t.clips.push_back(clip);
    t.sends = {0.f, 1.f};
    t.inserts = std::make_shared<InsertRack>();
    if (i) { t.inserts->slots[0].plugin = std::make_unique<TestDelayEffect>(64); t.inserts->visibleSlots = 1; }
    model.tracks.push_back(t);
  }
  bool ok = true;
  auto done = [&](int line) { ok = false; return fail(line); };
  for (const bool compensated : {true, false}) {
    if (!e.setCompensated(compensated)) return done(__LINE__);
    if (e.setTimeline(model, 0).isNotEmpty()) return done(__LINE__);
    bench::SyntheticDevice device(48000, blockSize, 2, 2);
    e.audioDeviceAboutToStart(&device);
    e.sends.enabled = true; e.sends.reverbReturn = 0.f; e.sends.delayReturn = 1.f; e.sends.feedback = 0.f; e.sends.delayMs = 2.5f;
    std::vector<float> zero(blockSize), l(blockSize), r(blockSize);
    const float* ins[2]{zero.data(), zero.data()};
    float* outs[2]{l.data(), r.data()};
    AudioBuffer<float> all(2, 9600); all.clear();
    e.transport.setPosition(0); e.transport.start();
    int written = 0;
    for (int k = 0; k < 20000 && written < all.getNumSamples(); ++k) {
      const double p = e.transport.getCurrentPosition();
      e.audioDeviceIOCallbackWithContext(ins, 2, outs, 2, blockSize, {});
      if (e.transport.getCurrentPosition() == p) { Thread::sleep(2); continue; }  // read-ahead catching up
      const int n = std::min(blockSize, all.getNumSamples() - written);
      all.copyFrom(0, written, l.data(), n);
      written += n;
    }
    e.transport.stop();
    e.audioDeviceStopped();
    const auto peaks = impulsePeaks(all, 0);
    String text;
    for (auto& p : peaks) text << " " << p.first << ":" << String(p.second, 4);
    testLogLine(String(compensated ? "compensated" : "low-latency") + " track sends:" + text);
    const int echo = (int)(2.5 * .001 * 48000);
    if (compensated) {
      // Both tracks' dry impulses meet, and so do both echoes.
      if (peaks.size() != 2 || std::abs(peaks[1].first - peaks[0].first - echo) > 1) return done(__LINE__);
    } else {
      // The delayed effect is skipped: no compensation needed, both arrive at the file position.
      if (peaks.size() != 2 || peaks[0].first != 4800 || std::abs(peaks[1].first - 4800 - echo) > 1) return done(__LINE__);
    }
  }
  e.setCompensated(false);
  return ok;
}

}  // namespace pulse
