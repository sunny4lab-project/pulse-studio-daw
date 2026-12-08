#pragma once
// Editing automation while the Arrangement plays: the change takes effect on the next
// render block, glides over 10 ms instead of jumping, never resets the play position,
// and survives a render thread reading while the message thread publishes edits.
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "PluginSandbox.h"
#include "PerformanceBench.h"
#include <thread>

namespace pulse {

inline bool testLiveAutomationEdit() {
  using namespace juce;
  auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto dir = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-live-automation", "");
  if (!dir.createDirectory().wasOk()) return fail(__LINE__);
  struct Cleanup { File f; ~Cleanup() { f.deleteRecursively(); } } cleanup{dir};
  // A constant 0.5 "DC" clip makes the applied gain readable sample by sample.
  auto dc = dir.getChildFile("dc.wav");
  {
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os(dc.createOutputStream());
    if (!os) return fail(__LINE__);
    std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(), 48000, 2, 24, {}, 0));
    if (!w) return fail(__LINE__);
    os.release();
    AudioBuffer<float> b(2, 48000 * 4);
    for (int c = 0; c < 2; ++c) FloatVectorOperations::fill(b.getWritePointer(c), .5f, b.getNumSamples());
    if (!w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples())) return fail(__LINE__);
  }
  Engine e;
  String error;
  TimelineSession model;
  TimelineTrack t;
  t.name = "DC";
  AudioClip clip; clip.file = dc; clip.length = 48000 * 4;
  t.clips.push_back(clip);
  t.gainAutomation = {{0, 1.f}};
  PluginAutomation lane; lane.slot = 0; lane.parameter = 0; lane.name = "Gain"; lane.points = {{0, .5f}};
  t.pluginAutomation = {lane};
  model.tracks.push_back(t);
  auto source = TimelineSource::create(e.formats, model, error);
  if (!source) return fail(__LINE__);
  source->enableTrackEffects();
  auto& rack = *source->session().tracks[0].inserts;
  rack.slots[0].plugin = std::make_unique<sandbox::TestSandboxEffect>("gain");   // in-process test effect
  auto* param = rack.slots[0].plugin->getParameters()[0];
  source->prepareToPlay(512, timelineRate);
  AudioBuffer<float> out(source->playbackChannelCount(), 512);
  source->setNextReadPosition(0);
  for (int k = 0; k < 4; ++k) { out.clear(); source->getNextAudioBlock({&out, 0, 512}); }
  const float before = out.getSample(0, 511);                       // 0.5 * env 1 * effect gain 1
  if (std::abs(before - .5f) > 1e-3f || std::abs(param->getValue() - .5f) > 1e-5f) return fail(__LINE__);
  const auto position = source->getNextReadPosition();
  // Edit the gain envelope "while playing": 1.0 -> 0.25.
  if (source->setTrackAutomation(0, {{0, .25f}}, {}, {lane}).isNotEmpty()) return fail(__LINE__);
  if (source->getNextReadPosition() != position) return fail(__LINE__);
  out.clear(); source->getNextAudioBlock({&out, 0, 512});
  // First sample continues from where it was; the change is gradual and complete after 480 frames.
  const float first = out.getSample(0, 0);
  float largestStep = std::abs(first - before);
  for (int i = 1; i < 512; ++i) largestStep = std::max(largestStep, std::abs(out.getSample(0, i) - out.getSample(0, i - 1)));
  testLogLine("live automation glide: before " + String(before, 4) + " first " + String(first, 4) + " largest step " + String(largestStep, 4) + " end " + String(out.getSample(0, 511), 5));
  if (std::abs(first - before) > .002f || largestStep > .002f) return fail(__LINE__);      // 0.375 over 480 samples
  if (std::abs(out.getSample(0, 511) - .125f) > 1e-4f) return fail(__LINE__);
  if (source->getNextReadPosition() != position + 512) return fail(__LINE__);
  // Effect parameter (0.5 = unity) -> 0: glides in 64-frame steps from the current value.
  if (source->setTrackAutomation(0, {{0, .25f}}, {}, {{0, 0, "Gain", {{0, 0.f}}}}).isNotEmpty()) return fail(__LINE__);
  out.clear(); source->getNextAudioBlock({&out, 0, 512});
  testLogLine("plugin glide: " + String(out.getSample(0, 32), 4) + " " + String(out.getSample(0, 300), 4) + " " + String(out.getSample(0, 511), 4) + " param " + String(param->getValue(), 4));
  if (std::abs(out.getSample(0, 32) - .125f) > 1e-3f || out.getSample(0, 300) <= 0.f || out.getSample(0, 300) >= .125f) return fail(__LINE__);
  if (out.getSample(0, 511) >= out.getSample(0, 300)) return fail(__LINE__);
  out.clear(); source->getNextAudioBlock({&out, 0, 512});                // glide finished
  if (std::abs(out.getSample(0, 511)) > 1e-4f || std::abs(param->getValue()) > 1e-5f) return fail(__LINE__);
  // The session the editor saves reflects the edit; invalid edits are refused without change.
  if (source->session().tracks[0].gainAutomation.size() != 1 || std::abs(source->session().tracks[0].gainAutomation[0].value - .25f) > 1e-6f) return fail(__LINE__);
  if (source->setTrackAutomation(0, {{0, 9.f}}, {}, {}).isEmpty() || source->setTrackAutomation(3, {}, {}, {}).isEmpty()) return fail(__LINE__);
  // Concurrency: a render thread reads continuously while 2000 edits are published.
  {
    std::atomic<bool> stop{false};
    std::atomic<int> blocks{0};
    std::thread render([&] {
      AudioBuffer<float> b(source->playbackChannelCount(), 512);
      while (!stop.load()) {
        b.clear();
        if (source->getNextReadPosition() > 48000 * 3) source->setNextReadPosition(0);
        source->getNextAudioBlock({&b, 0, 512});
        ++blocks;
      }
    });
    while (blocks.load() == 0) std::this_thread::yield();
    for (int k = 0; k < 2000; ++k)
      if ((k % 10 == 0 ? (std::this_thread::sleep_for(std::chrono::microseconds(500)), true) : true) && source->setTrackAutomation(0, {{0, k % 2 ? 1.f : .5f}, {48000, .75f}}, {{0, (k % 3) * .1f}}, {}).isNotEmpty()) { stop = true; render.join(); return fail(__LINE__); }
    stop = true;
    render.join();
    testLogLine("live automation stress: 2000 edits during " + String(blocks.load()) + " render blocks");
    if (blocks.load() < 100) return fail(__LINE__);
  }
  source->releaseResources();
  // Engine: edits through the engine while the transport plays keep it playing, in place.
  {
    if (e.setTimeline(model, 0).isNotEmpty()) return fail(__LINE__);
    bench::SyntheticDevice device(48000, 256, 2, 2);
    e.audioDeviceAboutToStart(&device);
    std::vector<float> zero(256), l(256), r(256);
    const float* ins[2]{zero.data(), zero.data()};
    float* outs[2]{l.data(), r.data()};
    e.transport.start();
    auto run = [&](int n) { for (int k = 0; k < n; ++k) { const double p = e.transport.getCurrentPosition(); e.audioDeviceIOCallbackWithContext(ins, 2, outs, 2, 256, {}); if (e.transport.getCurrentPosition() == p) Thread::sleep(2); } };
    run(40);
    const double at = e.transport.getCurrentPosition();
    if (e.updateTrackAutomation(0, {{0, .1f}}, {}, {}).isNotEmpty()) return fail(__LINE__);
    if (!e.transport.isPlaying() || e.transport.getCurrentPosition() != at) return fail(__LINE__);
    run(40);
    if (!e.transport.isPlaying() || e.transport.getCurrentPosition() <= at) return fail(__LINE__);
    if (e.timelineSession().tracks[0].gainAutomation.size() != 1 || std::abs(e.timelineSession().tracks[0].gainAutomation[0].value - .1f) > 1e-6f) return fail(__LINE__);
    e.transport.stop();
    e.audioDeviceStopped();
    e.transport.setSource(nullptr);
  }
  return true;
}

}  // namespace pulse
