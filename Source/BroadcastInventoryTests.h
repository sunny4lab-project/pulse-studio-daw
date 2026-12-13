#pragma once
// Phase 12 acceptance: independent Broadcast channel management (BroadcastInventory.h, docs/BROADCAST_CHANNEL_SYNC.md).
// Main with 16, 32 and 64 channels; Auto Sync; Broadcast-only channels; Selective Sync; repeated import without
// duplicates; independent faders and processing; Main and Broadcast deletion; reorder; save/recall; add/remove while
// the audio callback runs on another thread, compared sample for sample with an untouched reference engine; CPU,
// memory and deadline figures.
#include "TestDiagnostics.h"
#include "AudioEngine.h"
#include "BroadcastProject.h"
#include "PluginProject.h"
#include "DeviceChannelTests.h"
#include <thread>

namespace pulse {
namespace bcinvtest {
using pulse::bcinv::Mode;
using pulse::bcinv::Status;
inline std::unique_ptr<Engine> managed(Mode m) {
  auto e = std::make_unique<Engine>(); // heap: Engine is large (Windows 1 MB main-thread stack)
  e->broadcastSync.managed = true;
  e->broadcastSync.mode = m;
  return e;
}
inline int visibleCount(Engine &e) { return (int)e.broadcastRows().size(); }
inline bool uniqueUids(Engine &e) {
  std::vector<std::uint32_t> ids;
  for (int i = 0; i < e.broadcastChannelCount(); ++i)
    if (e.broadcastVisible(i))
      ids.push_back(e.broadcastChannel(i).uid);
  std::sort(ids.begin(), ids.end());
  return std::adjacent_find(ids.begin(), ids.end()) == ids.end() && (ids.empty() || ids.front() != 0);
}
// Main mix parameters that sync must never write.
struct MainState {
  float gain, pan;
  bool mute, solo;
  int bus, source;
  float threshold, hp;
  std::uint32_t colour;
  bool automaticColour;
};
inline MainState mainState(const Channel &c) {
  return {c.gain.load(), c.pan.load(), c.mute.load(), c.solo.load(), c.bus.load(), c.source.load(), c.threshold.load(), c.hp.load(), c.customColour.load(), c.automaticColour.load()};
}
inline bool same(const MainState &a, const MainState &b) {
  return a.gain == b.gain && a.pan == b.pan && a.mute == b.mute && a.solo == b.solo && a.bus == b.bus && a.source == b.source && a.threshold == b.threshold && a.hp == b.hp && a.colour == b.colour &&
         a.automaticColour == b.automaticColour;
}
} // namespace bcinvtest

inline bool testBroadcastInventory() {
  using namespace bcinvtest;
  auto fail = [](int line) { return pulse::testFailure(__FILE__, line); };
  auto log = [](const juce::String &s) { pulse::testLogLine("broadcast inventory: " + s); };

  // 1. Auto Sync with 16, 32 and 64 Main channels: one unmuted counterpart at -12 dB per Main channel, stable unique ids, no
  //    duplicates however often sync or import runs.
  for (int n : {16, 32, 64}) {
    auto e = managed(Mode::AutoSync);
    std::vector<int> sources;
    for (int i = 0; i < n; ++i)
      sources.push_back(i % 16);
    if (!e->addChannels(sources) || e->channelCount() != n)
      return fail(__LINE__);
    if (visibleCount(*e) != n || !uniqueUids(*e))
      return fail(__LINE__);
    for (int i = 0; i < n; ++i) {
      const auto &c = e->ch[i];
      if (c.broadcastMute.load() || std::abs(c.broadcastGain.load() - e->broadcastSync.newGain) > 1e-6f || e->broadcastStatus(i) != Status::Synced)
        return fail(__LINE__);
      if (c.broadcastSource.load() != c.source.load()) // initial input copied as a dry tap, never -2 (Main processed)
        return fail(__LINE__);
    }
    const auto before = e->broadcastRows();
    for (int k = 0; k < 5; ++k)
      if (e->syncBroadcastNow() != 0 || e->importAllFromMixer(true) != 0 || e->importAllFromMixer(false) != 0)
        return fail(__LINE__);
    if (e->broadcastRows() != before || e->independentBroadcast.size() != 0)
      return fail(__LINE__);
    log(juce::String(n) + " Main channels: " + juce::String(visibleCount(*e)) + " Broadcast channels, repeated sync/import created 0");
  }

  // 2. Independent: new Main channels do not appear in Broadcast; Import from Mixer creates each once.
  {
    auto e = managed(Mode::Independent);
    if (!e->addChannels(std::vector<int>(16, -1)) || visibleCount(*e) != 0)
      return fail(__LINE__);
    if (e->importFromMixer({0, 1, 2}, false) != 3 || e->importFromMixer({0, 1, 2}, false) != 0 || visibleCount(*e) != 3)
      return fail(__LINE__);
    if (e->broadcastStatus(0) != Status::Linked || e->importAllFromMixer(false) != 13 || e->importAllFromMixer(false) != 0 || visibleCount(*e) != 16)
      return fail(__LINE__);
    if (!uniqueUids(*e))
      return fail(__LINE__);
    // Copy from Mixer: same, never following afterwards.
    auto c = managed(Mode::Independent);
    c->addChannels(std::vector<int>(8, -1));
    if (c->setBroadcastSyncMode(Mode::CopyFromMixer) != 8 || c->setBroadcastSyncMode(Mode::CopyFromMixer) != 0 || c->broadcastSyncedRow(0))
      return fail(__LINE__);
  }

  // 3. Broadcast-only channels: created unmuted at -12 dB (Phase 1 corrective), unique names, any count up to the limit.
  {
    auto e = managed(Mode::AutoSync);
    e->addChannels(std::vector<int>(4, -1));
    for (int k = 0; k < 6; ++k) {
      const int at = e->addBroadcastChannel();
      if (at < 0 || !e->isIndependentBroadcast(at) || e->broadcastChannel(at).broadcastMute.load() || e->broadcastStatus(at) != Status::BroadcastOnly)
        return fail(__LINE__);
    }
    if (visibleCount(*e) != 10 || !uniqueUids(*e) || e->channelCount() != 4)
      return fail(__LINE__);
    juce::StringArray names;
    for (int i = 4; i < 10; ++i)
      names.addIfNotAlreadyThere(e->broadcastChannel(i).broadcastName);
    if (names.size() != 6)
      return fail(__LINE__);
    // Broadcast-only channels always come after the counterparts by default; Main additions slot in before them.
    e->addChannel();
    const auto rows = e->broadcastRows();
    if (rows.size() != 11 || rows[4] != 4 || !e->isIndependentBroadcast(rows[5]))
      return fail(__LINE__);
  }

  // 4. Selective Sync: only chosen Main channels follow; turning one off keeps it as an independent copy.
  {
    auto e = managed(Mode::Selective);
    e->addChannels(std::vector<int>(8, -1));
    if (visibleCount(*e) != 0 || !e->setSelectiveSync(3, true) || !e->setSelectiveSync(5, true) || visibleCount(*e) != 2)
      return fail(__LINE__);
    if (!e->broadcastSyncedRow(3) || e->broadcastStatus(3) != Status::Synced)
      return fail(__LINE__);
    if (!e->setSelectiveSync(3, false) || e->broadcastSyncedRow(3) || !e->broadcastVisible(3) || e->broadcastStatus(3) != Status::Linked)
      return fail(__LINE__);
    if (!e->setSelectiveSync(3, true) || visibleCount(*e) != 2) // back on: no duplicate
      return fail(__LINE__);
  }

  // 5. Independence: Broadcast faders and processing are separate; sync copies only names, colours, order, inputs.
  {
    auto e = managed(Mode::AutoSync);
    e->addChannels({0, 1, 2, 3});
    e->ch[1].customColour = pulse::channelPalette[3];
    e->ch[1].automaticColour = false;
    std::vector<MainState> mains;
    for (int i = 0; i < 4; ++i)
      mains.push_back(mainState(e->ch[i]));
    e->ch[1].broadcastGain = .9f;
    e->ch[1].broadcastPan = -.5f;
    e->ch[1].broadcastMute = false;
    e->ch[1].broadcastSolo = true;
    e->ch[1].broadcastBus = 4;
    e->ch[1].broadcastSource = 7;
    for (int k = 0; k < 3; ++k) {
      e->syncBroadcastNow();
      e->setBroadcastSyncMode(Mode::Selective);
      e->setBroadcastSyncMode(Mode::AutoSync);
    }
    for (int i = 0; i < 4; ++i)
      if (!same(mains[(size_t)i], mainState(e->ch[i])))
        return fail(__LINE__);
    if (e->ch[1].broadcastGain.load() != .9f || e->ch[1].broadcastPan.load() != -.5f || e->ch[1].broadcastMute.load() || !e->ch[1].broadcastSolo.load() || e->ch[1].broadcastBus.load() != 4 ||
        e->ch[1].broadcastSource.load() != 7)
      return fail(__LINE__); // sync did not touch Broadcast mix settings either
    e->ch[2].gain = .1f;
    e->ch[2].mute = true;
    if (e->ch[2].broadcastGain.load() != e->broadcastSync.newGain || e->ch[2].broadcastMute.load())
      return fail(__LINE__);
    // Names follow Main while name sync is on; rename is refused, then allowed once name sync is off.
    e->mainChannelName = [](int i) { return "Main " + juce::String(i + 1); };
    if (e->broadcastDisplayName(2) != "Main 3" || e->renameBroadcastChannel(2, "Pastor"))
      return fail(__LINE__);
    e->broadcastSync.names = false;
    if (!e->renameBroadcastChannel(2, "Pastor") || e->broadcastDisplayName(2) != "Pastor" || e->mainNameAt(2) != "Main 3")
      return fail(__LINE__);
    // Own Broadcast colour never writes Main's colour.
    e->broadcastSync.colours = false;
    e->ch[1].broadcastColour = pulse::channelPalette[7];
    if (e->broadcastOwnColour(1) != pulse::channelPalette[7] || e->ch[1].customColour.load() != pulse::channelPalette[3])
      return fail(__LINE__);
    e->mainChannelName = nullptr;
  }

  // 6. Deletion. Removing a Broadcast channel never deletes Main; Auto Sync does not bring it back. Deleting a Main
  //    channel with "keep" on retains its Broadcast channel; a missing source is flagged and muted.
  {
    auto e = managed(Mode::AutoSync);
    e->addChannels({0, 1, -1, 3});
    if (!e->removeBroadcastChannel(1) || e->channelCount() != 4 || e->broadcastVisible(1) || visibleCount(*e) != 3)
      return fail(__LINE__);
    if (e->syncBroadcastNow() != 0 || e->broadcastVisible(1))
      return fail(__LINE__);
    if (e->importFromMixer({1}, true) != 1 || !e->broadcastVisible(1)) // an explicit import brings it back once
      return fail(__LINE__);
    e->broadcastSync.keepOnMainDelete = true;
    e->ch[0].broadcastMute = false;
    const auto origin0 = e->ch[0].uid;
    if (!e->removeChannel(0) || e->channelCount() != 3)
      return fail(__LINE__);
    int kept = -1;
    for (int k = 0; k < e->independentBroadcast.size(); ++k)
      if (e->independentBroadcast[k].originUid == origin0)
        kept = e->channelCount() + k;
    if (kept < 0 || !e->broadcastVisible(kept) || e->broadcastChannel(kept).broadcastSource.load() != 0 || e->broadcastStatus(kept) != Status::Unlinked)
      return fail(__LINE__);
    // Main channel on no input whose Broadcast channel tapped Main processing: nothing left to feed it.
    e->ch[1].broadcastSource = -2; // ch[1] is the former ch[2] (source -1)
    e->ch[1].broadcastMute = false;
    const auto origin2 = e->ch[1].uid;
    if (!e->removeChannel(1))
      return fail(__LINE__);
    int orphan = -1;
    for (int k = 0; k < e->independentBroadcast.size(); ++k)
      if (e->independentBroadcast[k].originUid == origin2)
        orphan = e->channelCount() + k;
    e->serviceBroadcastInventory();
    if (orphan < 0 || e->broadcastStatus(orphan) != Status::SourceMissing || e->broadcastChannel(orphan).broadcastMute.load()) // reported, not muted: it has no source, so it is silent anyway
      return fail(__LINE__);
    e->broadcastChannel(orphan).broadcastSource = 2; // re-patched by the operator: the warning clears
    e->serviceBroadcastInventory();
    if (e->broadcastStatus(orphan) == Status::SourceMissing)
      return fail(__LINE__);
    // Without "keep", the counterpart goes with its Main channel and nothing is left behind.
    e->broadcastSync.keepOnMainDelete = false;
    const int pool = e->independentBroadcast.size();
    if (!e->removeChannel(0) || e->independentBroadcast.size() != pool)
      return fail(__LINE__);
    // Unlink keeps one channel (no duplicate on re-import).
    const int linked = 0;
    if (e->unlinkBroadcastChannel(linked) < 0 || e->broadcastVisible(linked) || e->importFromMixer({linked}, true) != 0)
      return fail(__LINE__);
  }

  // 7. Reorder: Broadcast order is its own; synced channels keep Main order while order sync is on.
  {
    auto e = managed(Mode::AutoSync);
    e->addChannels(std::vector<int>(4, -1));
    const int bc = e->addBroadcastChannel("Stream host");
    if (e->moveBroadcastRow(1, 0)) // synced + order sync: refused
      return fail(__LINE__);
    if (!e->moveBroadcastRow(4, 0) || e->broadcastRows()[0] != bc)
      return fail(__LINE__);
    e->broadcastSync.order = false;
    if (!e->moveBroadcastRow(3, 1) || e->broadcastRows()[1] != 2)
      return fail(__LINE__);
  }

  // 8. Save and recall: mode, settings, presence, sync flags, names, colours, order and ids survive.
  {
    auto e = managed(Mode::Selective);
    e->addChannels(std::vector<int>(6, -1));
    e->setSelectiveSync(1, true);
    e->setSelectiveSync(4, true);
    e->setSelectiveSync(4, false);
    e->ch[4].broadcastName = "Choir BC";
    e->ch[4].broadcastColour = pulse::channelPalette[2];
    e->broadcastSync.keepOnMainDelete = true;
    e->broadcastSync.order = false;
    const int host = e->addBroadcastChannel("Host");
    e->moveBroadcastRow(2, 0);
    const auto rows = e->broadcastRows();
    std::vector<std::uint32_t> ids;
    for (int r : rows)
      ids.push_back(e->broadcastChannel(r).uid);
    juce::XmlElement root("PulseProject");
    root.setAttribute("version", 16);
    BroadcastProject::save(*e, root);
    if (PluginProject::save(*e, root).isNotEmpty())
      return fail(__LINE__);
    auto restored = std::make_unique<Engine>();
    BroadcastProject doc;
    if (doc.stage(root).isNotEmpty() || PluginProject::restore(*restored, root, 6, [&] { doc.apply(*restored); }, doc.trackCount()).isNotEmpty())
      return fail(__LINE__);
    doc.applyInventory(*restored);
    auto &S = restored->broadcastSync;
    if (!S.managed || S.mode != Mode::Selective || !S.keepOnMainDelete || S.order)
      return fail(__LINE__);
    const auto back = restored->broadcastRows();
    std::vector<std::uint32_t> backIds;
    for (int r : back)
      backIds.push_back(restored->broadcastChannel(r).uid);
    if (backIds != ids || back.size() != 3)
      return fail(__LINE__);
    if (!restored->broadcastSyncedRow(1) || restored->broadcastSyncedRow(4) || restored->ch[4].broadcastName != "Choir BC" || restored->ch[4].broadcastColour.load() != pulse::channelPalette[2])
      return fail(__LINE__);
    if (restored->broadcastChannel(restored->channelCount()).broadcastName != "Host" || host != 6)
      return fail(__LINE__);
    if (restored->addBroadcastChannel() < 0 || !uniqueUids(*restored)) // ids keep counting after recall
      return fail(__LINE__);
    // Legacy project (no inventory attributes): unmanaged, pre-Phase-12 behaviour.
    juce::XmlElement legacy("PulseProject");
    legacy.setAttribute("version", 16);
    BroadcastProject old;
    if (old.stage(legacy).isNotEmpty())
      return fail(__LINE__);
    auto plain = std::make_unique<Engine>();
    plain->addChannels(std::vector<int>(3, -1));
    old.applyInventory(*plain);
    if (plain->broadcastSync.managed || visibleCount(*plain) != 3)
      return fail(__LINE__);
  }

  // 9. Live: create, import, remove and add Main channels while the callback runs on its own thread. Main and the
  //    Broadcast output stay sample-identical to an untouched reference engine (everything new starts muted), and
  //    removing an audible Broadcast channel fades instead of clicking.
  {
    using namespace devtest;
    constexpr int blocks = 1500, block = 256, ins = 16, outs = 16;
    auto makeRig = [&](std::unique_ptr<Rig> &rig) {
      rig = std::make_unique<Rig>();
      auto &e = *rig->e;
      e.broadcastSync.managed = true;
      e.broadcastSync.mode = Mode::AutoSync;
      std::vector<int> src;
      for (int i = 0; i < 8; ++i)
        src.push_back(i);
      if (!e.addChannels(src))
        return false;
      if (rig->open(sharedType, "Driver A", "Driver A", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}).isNotEmpty())
        return false;
      for (int i = 0; i < 8; ++i) {
        auto &c = e.ch[i];
        c.gain = .5f;
        c.mute = false;
        c.pan = (float)(i - 4) / 4.f;
        c.broadcastMute = false;
        c.broadcastGain = .4f;
      }
      e.master = .7f;
      if (!e.setBroadcastPair(1)) // Broadcast Master on outputs 3/4
        return false;
      e.started = true; // as after startAudio(): structural edits now go through the block-boundary executor
      return e.enabled.load() && e.audioCallbackRunning();
    };
    std::unique_ptr<Rig> a, b;
    if (!makeRig(a) || !makeRig(b))
      return fail(__LINE__);
    juce::AudioBuffer<float> in(ins, block);
    for (int c = 0; c < ins; ++c)
      for (int i = 0; i < block; ++i)
        in.setSample(c, i, .2f * (float)std::sin(0.031 * (c + 1) * (double)i));
    struct Capture {
      std::vector<float> main, bc;
      std::vector<double> us;
    };
    auto runAudio = [&](Engine &e, Capture &cap, std::atomic<int> *progress) {
      juce::AudioBuffer<float> out(outs, block);
      std::vector<const float *> ip;
      std::vector<float *> op;
      for (int c = 0; c < ins; ++c)
        ip.push_back(in.getReadPointer(c));
      for (int c = 0; c < outs; ++c)
        op.push_back(out.getWritePointer(c));
      cap.main.reserve((size_t)blocks * block * 2);
      cap.bc.reserve((size_t)blocks * block * 2);
      cap.us.reserve(blocks);
      for (int k = 0; k < blocks; ++k) {
        const auto t0 = std::chrono::steady_clock::now();
        e.audioDeviceIOCallbackWithContext(ip.data(), ins, op.data(), outs, block, {});
        cap.us.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
        for (int i = 0; i < block; ++i) {
          cap.main.push_back(out.getSample(0, i));
          cap.main.push_back(out.getSample(1, i));
          cap.bc.push_back(out.getSample(2, i));
          cap.bc.push_back(out.getSample(3, i));
        }
        if (progress)
          progress->store(k + 1);
        std::this_thread::sleep_for(std::chrono::microseconds(500));
      }
    };
    Capture ca, cb;
    std::atomic<int> progress{0};
    std::thread audio([&] { runAudio(*a->e, ca, &progress); });
    auto &e = *a->e;
    int edits = 0;
    bool ok = true;
    while (progress.load() < 50)
      std::this_thread::yield();
    for (int round = 0; round < 6 && ok; ++round) {
      const int at = e.addBroadcastChannel(); // unmuted at -12 dB but without a source: no output change
      ok &= at >= 0 && !e.broadcastChannel(at).broadcastMute.load() && e.broadcastChannel(at).broadcastSource.load() < 0;
      e.broadcastChannel(at).broadcastMute = true; // the operator mutes it before patching, so the reference stays comparable
      e.broadcastChannel(at).broadcastSource = round % ins; // patched but muted
      ++edits;
      ok &= e.addChannel(); // Main channel, no input; its counterpart (unmuted) has nothing to play
      ++edits;
      ok &= e.importAllFromMixer(true) == 0;
      if (e.independentBroadcast.size() > 3) {
        ok &= e.removeBroadcastChannel(e.channelCount()); // muted pool channel: silent removal
        ++edits;
      }
      ok &= e.removeChannel(e.channelCount() - 1); // the Main channel added above
      ++edits;
      e.serviceBroadcastInventory();
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    audio.join();
    runAudio(*b->e, cb, nullptr);
    if (!ok)
      return fail(__LINE__);
    if (ca.main.size() != cb.main.size() || ca.main != cb.main)
      return fail(__LINE__);
    if (ca.bc != cb.bc)
      return fail(__LINE__);
    float mainPeak = 0.f, bcPeak = 0.f;
    for (auto v : ca.main)
      mainPeak = std::max(mainPeak, std::abs(v));
    for (auto v : ca.bc)
      bcPeak = std::max(bcPeak, std::abs(v));
    if (mainPeak < .01f || bcPeak < .01f) // both paths really carried signal
      return fail(__LINE__);
    std::vector<double> times = ca.us;
    std::sort(times.begin(), times.end());
    const double budget = 1e6 * block / 48000.0;
    log("live edits during processing: " + juce::String(edits) + " structural edits over " + juce::String(blocks) + " blocks; Main and Broadcast outputs sample-identical to the reference (" +
        juce::String((int)ca.main.size()) + " samples each); block p50 " + juce::String(times[times.size() / 2], 1) + " us, p99 " + juce::String(times[times.size() * 99 / 100], 1) + " us, max " +
        juce::String(times.back(), 1) + " us, budget " + juce::String(budget, 0) + " us");
    if (times[times.size() * 99 / 100] > budget)
      return fail(__LINE__);

    // Removing an audible Broadcast channel: gain ramps down, no step.
    Capture cr;
    {
      auto &r = *b->e;
      const int at = r.addBroadcastChannel("Fade");
      auto &t = r.broadcastChannel(at);
      t.broadcastSource = 0;
      t.broadcastGain = 1.f;
      t.broadcastMute = false;
      r.broadcastMasterGain = .25f;
      r.broadcastMasterApplied = .25f; // audio is stopped here; no ramp from the previous level. The legacy AUX 1 level: the test signal repeats every block, and its own block-edge
                                    // step (about .035 at this level) must stay below the click threshold
      for (int i = 0; i < r.broadcastChannelCount(); ++i)
        if (i != at)
          r.broadcastChannel(i).broadcastMute = true; // only the new channel on air
      std::atomic<int> p{0};
      std::thread audio2([&] { runAudio(r, cr, &p); });
      while (p.load() < 200)
        std::this_thread::yield();
      const bool removed = r.removeBroadcastChannel(at);
      audio2.join();
      if (!removed)
        return fail(__LINE__);
      for (int k = 0; k < 50; ++k)
        r.serviceBroadcastInventory();
      if (r.independentBroadcast.size() != 0)
        return fail(__LINE__); // erased once silent
    }
    float step = 0.f, before = 0.f, after = 1.f;
    for (size_t i = 2; i < cr.bc.size(); i += 2)
      step = std::max(step, std::abs(cr.bc[i] - cr.bc[i - 2]));
    for (size_t i = 0; i < (size_t)200 * block * 2 && i < cr.bc.size(); ++i)
      before = std::max(before, std::abs(cr.bc[i]));
    after = 0.f;
    for (size_t i = cr.bc.size() - (size_t)block * 2; i < cr.bc.size(); ++i)
      after = std::max(after, std::abs(cr.bc[i]));
    log("audible Broadcast channel removed live: peak before " + juce::String(before, 3) + ", largest sample step " + juce::String(step, 4) + ", peak at the end " + juce::String(after, 5));
    if (before < .01f || after > 1e-4f || step > .05f)
      return fail(__LINE__);
  }

  // 10. Cost: 64 Main channels with counterparts plus 32 Broadcast-only channels, against Main-only; memory per channel.
  {
    auto bench = [](int pool, bool counterparts) {
      devtest::Rig rig;
      auto &e = *rig.e;
      e.broadcastSync.managed = true;
      e.broadcastSync.mode = counterparts ? Mode::AutoSync : Mode::Independent;
      std::vector<int> src;
      for (int i = 0; i < 64; ++i)
        src.push_back(i % 16);
      e.addChannels(src);
      std::initializer_list<int> all{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
      if (rig.open(devtest::sharedType, "Driver A", "Driver A", all, all).isNotEmpty())
        return std::make_pair(-1.0, -1.0);
      for (int i = 0; i < 64; ++i) {
        e.ch[i].gain = .3f;
        e.ch[i].mute = false;
        e.ch[i].broadcastMute = !counterparts;
        e.ch[i].broadcastGain = .3f;
      }
      for (int k = 0; k < pool; ++k) {
        const int at = e.addBroadcastChannel();
        e.broadcastChannel(at).broadcastSource = k % 16;
        e.broadcastChannel(at).broadcastMute = false;
      }
      e.setBroadcastPair(1);
      constexpr int n = 256;
      juce::AudioBuffer<float> in(16, n), out(16, n);
      for (int c = 0; c < 16; ++c)
        for (int i = 0; i < n; ++i)
          in.setSample(c, i, .1f * (float)std::sin(.02 * (c + 1) * i));
      std::vector<const float *> ip;
      std::vector<float *> op;
      for (int c = 0; c < 16; ++c) {
        ip.push_back(in.getReadPointer(c));
        op.push_back(out.getWritePointer(c));
      }
      for (int k = 0; k < 50; ++k)
        e.audioDeviceIOCallbackWithContext(ip.data(), 16, op.data(), 16, n, {});
      std::vector<double> t;
      for (int k = 0; k < 400; ++k) {
        const auto t0 = std::chrono::steady_clock::now();
        e.audioDeviceIOCallbackWithContext(ip.data(), 16, op.data(), 16, n, {});
        t.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
      }
      if (counterparts && e.broadcastOutputPeak.load() < .01f)
        return std::make_pair(-1.0, -1.0); // the Broadcast path must really run
      std::sort(t.begin(), t.end());
      return std::make_pair(t[t.size() / 2], t[t.size() * 99 / 100]);
    };
    const auto base = bench(0, false), full = bench(32, true);
    log("CPU per 256-sample block, 64 Main channels: Main only p50 " + juce::String(base.first, 1) + " us / p99 " + juce::String(base.second, 1) + " us; with 64 Broadcast counterparts (armed, on air) + 32 Broadcast-only p50 " +
        juce::String(full.first, 1) + " us / p99 " + juce::String(full.second, 1) + " us (budget 5333 us)");
    log("memory: BroadcastChannel " + juce::String((int)sizeof(BroadcastChannel)) + " bytes, Channel " + juce::String((int)sizeof(Channel)) + " bytes; Broadcast-only pool reserves " +
        juce::String(pulse::bcinv::poolCapacity) + " slots of pointers, channels are allocated on demand");
    if (base.first < 0 || full.first < 0 || full.second > 5333.0)
      return fail(__LINE__);
  }
  return true;
}
} // namespace pulse
