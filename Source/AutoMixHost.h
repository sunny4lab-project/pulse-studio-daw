#pragma once
// AI Mix Assistant host: runs one AutoMixEngine per mixer on the message thread and writes each
// engine's offsets to that mixer's own AI gain (FOH channels, Broadcast channels, FOH buses,
// Broadcast buses). Measurements come from the existing meters; the audio callback only multiplies
// the offset into its existing gain stage (no allocation, no added latency).
//
// Safety: FOH control is disabled until the operator allows it; loading a project never starts
// automatic control; a mixer that is already ridden by the legacy Autonomous / Hybrid modes cannot
// start Live; recorded automation owns its channels; any fader move by the operator takes priority.
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_events/juce_events.h>
#include "AudioEngine.h"
#include "AutoMixEngine.h"

namespace pulse::aimix {

enum class Target : int { FOH = 0, Broadcast = 1, FohBuses = 2, BroadcastBuses = 3 };
constexpr int targetCount = 4;
inline const char* targetName(Target t) {
  switch (t) { case Target::FOH: return "FOH mixer"; case Target::Broadcast: return "Broadcast mixer"; case Target::FohBuses: return "FOH buses"; default: return "Broadcast buses"; }
}

class Host final : private juce::Timer {
 public:
  static constexpr int tickHz = 15;
  explicit Host(::Engine& engine) : e(engine) { startTimerHz(tickHz); }
  ~Host() override { stopTimer(); }

  // Hooks from the UI (all optional).
  std::function<juce::String(int)> fohName, broadcastName;          // channel display names
  std::function<bool(Target)> legacyRiding;                           // legacy Autonomous/Hybrid active on that mixer
  std::function<void(Target, const juce::String&)> onLog;
  std::function<void()> onChanged;
  // Phase 5 operating-mode gate (ProMixHost.h): explanation when a mode or Apply is not allowed on
  // that mixer now (empty = allowed). Bypass: the mixer's AI gains read unity while the engine keeps
  // its state, so releasing bypass returns to the AI mix.
  std::function<juce::String(Target, Mode)> modeGate;
  std::function<juce::String(Target)> applyGate;
  std::function<void(Target, pulse::aimix::Engine&)> onBeforeStep;   // Phase 5: Hybrid ownership and limits
  void setBypassed(Target t, bool on) { if (bypassed[(size_t)t] == on) return; bypassed[(size_t)t] = on; apply(t); log(t, on ? "AI bypassed: unity gains" : "AI bypass released"); }
  bool isBypassed(Target t) const { return bypassed[(size_t)t]; }

  pulse::aimix::Engine& engine(Target t) { return engines[(size_t)t]; }
  const pulse::aimix::Engine& engine(Target t) const { return engines[(size_t)t]; }
  bool fohAllowed() const { return allowFoh; }
  void setFohAllowed(bool on) {
    allowFoh = on;
    if (!on) for (auto t : {Target::FOH, Target::FohBuses}) if (engines[(size_t)t].settings.mode != Mode::Off && engines[(size_t)t].settings.mode != Mode::Suggest) stop(t);
  }
  static bool isFoh(Target t) { return t == Target::FOH || t == Target::FohBuses; }

  // Starts a mode. Returns an explanation when refused (empty on success).
  juce::String start(Target t, Mode m) {
    if (m == Mode::Off) { stop(t); return {}; }
    const bool moving = m == Mode::Live || m == Mode::LearnBalance;
    if (moving && isFoh(t) && !allowFoh) return "FOH automatic control is disabled. Allow AI on FOH first.";
    if (moving && legacyRiding && legacyRiding(t)) return juce::String(targetName(t)) + " is already ridden by the Autonomous or Hybrid mode. Set it to Manual or Assisted first.";
    if (modeGate) { const auto why = modeGate(t, m); if (why.isNotEmpty()) return why; }
    sync(t);
    auto& g = engines[(size_t)t];
    if (m == Mode::LearnBalance) g.startLearning(now(), 10.0);
    g.start(m);
    log(t, juce::String("Started: ") + modeName(m));
    return {};
  }
  void stop(Target t) { engines[(size_t)t].settings.mode = Mode::Off; log(t, "Stopped: offsets held"); }
  void hold(Target t) { engines[(size_t)t].settings.mode = Mode::Hold; log(t, "Hold"); }
  void restore(Target t) { engines[(size_t)t].restorePrevious(); log(t, "Restoring the previous mix"); }
  bool undo(Target t) { const bool ok = engines[(size_t)t].undo(); if (ok) { apply(t); log(t, "Undo"); } return ok; }
  int learn(Target t) { sync(t); measure(t); const int n = engines[(size_t)t].learnNow(); log(t, "Learned the current mix as the reference (" + juce::String(n) + " channels)"); return n; }
  int applySuggestions(Target t, const std::vector<int>& channels = {}) {
    if (isFoh(t) && !allowFoh) return 0;
    if (applyGate && applyGate(t).isNotEmpty()) return 0;
    const int n = engines[(size_t)t].applyRecommendations(channels); apply(t);
    if (n) log(t, "Applied " + juce::String(n) + " recommended level(s)");
    return n;
  }
  // Per-channel operator controls (strip and row menus).
  void setChannelEnabled(Target t, int i, bool on) { auto& g = engines[(size_t)t]; if (i >= 0 && i < g.size()) g.config[(size_t)i].excluded = !on; }
  void setChannelLocked(Target t, int i, bool on) { auto& g = engines[(size_t)t]; if (i >= 0 && i < g.size()) g.config[(size_t)i].locked = on; }
  void setChannelManual(Target t, int i, bool on) { auto& g = engines[(size_t)t]; if (i < 0 || i >= g.size()) return; if (on) g.config[(size_t)i].manual = true; else g.releaseManual(i); }
  // Runs one tick now (tests drive the host without a message loop).
  void tickForTest(double seconds = 1.0 / tickHz) { tick(seconds); }
  double clockForTest = -1;

  // Names of a mixer's channels (for persistence and reconciliation).
  std::vector<std::string> names(Target t) const {
    std::vector<std::string> v; const int n = count(t);
    for (int i = 0; i < n; ++i) {
      juce::String s = t == Target::FOH ? (fohName ? fohName(i) : "IN " + juce::String(i + 1)) : t == Target::Broadcast ? (broadcastName ? broadcastName(i) : "BC " + juce::String(i + 1))
                     : t == Target::FohBuses ? "Bus " + juce::String(i + 1) : "Broadcast bus " + juce::String(i + 1);
      v.push_back(s.toStdString());
    }
    return v;
  }
  int count(Target t) const { return t == Target::FOH ? e.channelCount() : t == Target::Broadcast ? e.broadcastChannelCount() : B; }

  // Project section <AIMix fohAllowed="0"><Engine target="1">...</Engine></AIMix>.
  // Written only when something differs from the defaults, so projects that never used AI Mix stay
  // readable by 0.29.0-rc2.
  void save(juce::XmlElement& root) const {
    bool used = allowFoh;
    for (int t = 0; t < targetCount && !used; ++t) { pulse::aimix::Engine fresh; fresh.resize(count((Target)t)); used = engines[(size_t)t].save(names((Target)t)) != fresh.save(names((Target)t)); }
    if (!used) return;
    auto* x = root.createNewChildElement("AIMix");
    x->setAttribute("fohAllowed", allowFoh ? 1 : 0);
    for (int t = 0; t < targetCount; ++t) { auto* y = x->createNewChildElement("Engine"); y->setAttribute("target", t); y->addTextElement(juce::String(engines[(size_t)t].save(names((Target)t)))); }
  }
  // Loading is in two steps so a project is validated completely before anything is applied;
  // channel settings are matched by name when committed (after the project's channels exist).
  struct Staged { std::array<std::string, targetCount> text; std::array<bool, targetCount> present{}; bool allowFoh = false; juce::String note; };
  juce::String stage(const juce::XmlElement& root, Staged& out) const {
    out = Staged{};
    auto* x = root.getChildByName("AIMix");
    if (!x) return {};
    if (!x->hasAttribute("fohAllowed") || (x->getIntAttribute("fohAllowed") != 0 && x->getIntAttribute("fohAllowed") != 1) || x->getNumChildElements() > targetCount) return "Invalid AI Mix section.";
    for (auto* y : x->getChildIterator()) {
      const int t = y->getIntAttribute("target", -1);
      if (!y->hasTagName("Engine") || t < 0 || t >= targetCount || out.present[(size_t)t]) return "Invalid AI Mix section.";
      pulse::aimix::Engine probe; Mode was = Mode::Off;
      out.text[(size_t)t] = y->getAllSubText().toStdString();
      if (!probe.load(out.text[(size_t)t], {}, &was)) return "Invalid AI Mix settings.";
      out.present[(size_t)t] = true;
      if (was != Mode::Off && was != Mode::Suggest) out.note = "AI Mix was running when the project was saved; it stays off until you start it.";
    }
    out.allowFoh = x->getIntAttribute("fohAllowed") == 1;
    return {};
  }
  // Applies a staged section. Automatic control is never started, and FOH control must be allowed
  // again in this session.
  void commit(Staged&& s) {
    for (int t = 0; t < targetCount; ++t) {
      pulse::aimix::Engine next;
      if (!s.present[(size_t)t] || !next.load(s.text[(size_t)t], names((Target)t))) next.resize(count((Target)t));
      engines[(size_t)t] = std::move(next);
      lastNames[(size_t)t] = names((Target)t);
    }
    allowFoh = false; restoredNote = s.note;
    if (s.allowFoh) restoredNote = (restoredNote.isNotEmpty() ? restoredNote + " " : juce::String()) + "FOH AI control must be allowed again for this session.";
    resetGains();
    if (onChanged) onChanged();
  }
  juce::String load(const juce::XmlElement& root) { Staged s; auto error = stage(root, s); if (error.isEmpty()) commit(std::move(s)); return error; }
  juce::String restoredNoteText() const { return restoredNote; }
  juce::String takeRestoredNote() { auto n = restoredNote; restoredNote.clear(); return n; }

  // Last measured inputs, for the panel.
  const std::vector<ChannelInput>& inputs(Target t) const { return in[(size_t)t]; }

 private:
  ::Engine& e;
  std::array<pulse::aimix::Engine, targetCount> engines;
  std::array<std::vector<ChannelInput>, targetCount> in;
  std::array<std::vector<float>, targetCount> lastFader;
  std::array<std::vector<std::string>, targetCount> lastNames;
  std::array<unsigned, targetCount> lastRecalls{};
  bool allowFoh = false;
  std::array<bool, targetCount> bypassed{};
  juce::String restoredNote;
  double lastTick = -1;

  double now() const { return clockForTest >= 0 ? clockForTest : juce::Time::getMillisecondCounterHiRes() * .001; }
  void log(Target t, const juce::String& text) { if (onLog) onLog(t, text); if (onChanged) onChanged(); }
  static float db(float linear) { return juce::Decibels::gainToDecibels(linear, -120.f); }

  void resetGains() {
    for (int i = 0; i < e.channelCount(); ++i) { e.ch[(size_t)i].aiGain = 1.f; e.ch[(size_t)i].aiState = 0; }
    for (int i = 0; i < e.broadcastChannelCount(); ++i) { e.broadcastChannel(i).aiBroadcastGain = 1.f; e.broadcastChannel(i).aiBroadcastState = 0; }
    for (auto& g : e.busAiGain) g = 1.f;
    for (auto& g : e.broadcastBusAiGain) g = 1.f;
    for (auto& f : lastFader) f.clear();
  }
  // Keeps engine channels in step with the console (by name).
  void sync(Target t) {
    auto n = names(t); auto& g = engines[(size_t)t];
    if (n != lastNames[(size_t)t]) { if (lastNames[(size_t)t].empty()) g.resize((int)n.size()); else g.reconcile(lastNames[(size_t)t], n); lastNames[(size_t)t] = n; lastFader[(size_t)t].clear(); }
    if (g.size() != (int)n.size()) g.resize((int)n.size());
  }
  void measure(Target t) {
    auto& v = in[(size_t)t]; const int n = count(t); v.resize((size_t)n); const auto channelNames = names(t);
    auto& faders = lastFader[(size_t)t]; const bool first = (int)faders.size() != n; faders.resize((size_t)n);
    const auto& g = engines[(size_t)t];
    const auto bcMode = pulse::bcauto::modeFromInt(e.broadcastAutomationMode);
    const unsigned recalls = isFoh(t) ? e.fohRecalls.load() : e.broadcastRecalls.load();
    const bool recalled = recalls != lastRecalls[(size_t)t]; lastRecalls[(size_t)t] = recalls;
    for (int i = 0; i < n; ++i) {
      auto& c = v[(size_t)i]; c = {}; c.name = channelNames[(size_t)i];
      float fader = 1.f;
      if (t == Target::FOH) {
        const auto& ch = e.ch[(size_t)i];
        c.role = juce::jlimit(1, 7, ch.mixRole.load());
        const int dca = ch.dca.load();   // a DCA move is an operator move of its member channels
        fader = ch.gain.load() * (dca >= 0 && dca < ::Engine::dcaCount ? (e.dcaMute[(size_t)dca].load() ? 0.f : e.dcaGain[(size_t)dca].load()) : 1.f); c.muted = ch.mute.load();
        c.peakDb = db(ch.peak.load()); c.levelDb = c.peakDb - 3.f;   // input meter (peak); the engine averages it over seconds
        for (int b = 0; b < 3; ++b) c.spectrum[(size_t)b * 2 + 1] = ch.bandEnergy[(size_t)b].load();   // coarse low / mid / high
      } else if (t == Target::Broadcast) {
        const auto& bc = e.broadcastChannel(i);
        c.role = juce::jlimit(1, 7, bc.mixRole.load());
        fader = bc.broadcastGain.load(); c.muted = bc.broadcastMute.load();
        c.peakDb = db(bc.broadcastInputPeak.load());
        const bool followsFoh = bc.broadcastSource.load() == -2 && i < e.channelCount();
        if (followsFoh) c.peakDb = db(e.ch[(size_t)i].peak.load());
        c.levelDb = c.peakDb - 3.f;
        if (followsFoh) for (int b = 0; b < 3; ++b) c.spectrum[(size_t)b * 2 + 1] = e.ch[(size_t)i].bandEnergy[(size_t)b].load();
        c.automationOwned = bcMode != pulse::bcauto::Mode::Off && e.broadcastAutomation.has(i) && e.transport.isPlaying();
      } else {
        const bool foh = t == Target::FohBuses;
        fader = foh ? e.busGain[(size_t)i].load() : e.broadcastBusGain[(size_t)i].load();
        c.muted = foh ? e.busMute[(size_t)i].load() : e.broadcastBusMute[(size_t)i].load();
        const float post = foh ? std::max(e.busLeft[(size_t)i].load(), e.busRight[(size_t)i].load()) : std::max(e.broadcastBusL[(size_t)i].load(), e.broadcastBusR[(size_t)i].load());
        // Bus meters are post-fader and post-AI: remove both to get the bus's own level.
        const float applied = i < g.size() ? g.appliedDb(i) : 0.f;
        c.peakDb = db(post) - db(fader) - applied; c.levelDb = c.peakDb - 3.f;
        c.automationOwned = !foh && bcMode != pulse::bcauto::Mode::Off && e.broadcastMixAutomation.has(i) && e.transport.isPlaying();
      }
      c.faderDb = db(fader);
      c.faderMoved = !first && std::abs(fader - faders[(size_t)i]) > 1e-6f && !c.automationOwned;
      c.automationMoved = c.faderMoved && recalled;   // a scene or cue recall moved it, not the operator
      faders[(size_t)i] = fader;
    }
  }
  // Channel + bus AI offsets together never exceed these (the bus part is shared, so the channel
  // part gives way).
  static constexpr float cumulativeRaiseDb = 6.f, cumulativeCutDb = -18.f;
  float busOffsetFor(Target t, int i) const {
    if (t == Target::FOH) { const int b = juce::jlimit(0, B - 1, e.ch[(size_t)i].bus.load()); return engines[(size_t)Target::FohBuses].appliedDb(b); }
    if (t == Target::Broadcast) { const int b = juce::jlimit(0, B - 1, e.broadcastChannel(i).broadcastBus.load()); return engines[(size_t)Target::BroadcastBuses].appliedDb(b); }
    return 0.f;
  }
 public:
  // Channel offset actually applied (after the cumulative limit), for indicators and tests.
  float appliedChannelDb(Target t, int i) const {
    const auto& g = engines[(size_t)t]; if (i < 0 || i >= g.size()) return 0.f;
    const float own = juce::jlimit(-12.f, 12.f, g.appliedDb(i)), bus = busOffsetFor(t, i);
    return juce::jlimit(cumulativeCutDb - bus, cumulativeRaiseDb - bus, own);
  }
  bool limitedByBus(Target t, int i) const { const auto& g = engines[(size_t)t]; return i >= 0 && i < g.size() && std::abs(appliedChannelDb(t, i) - juce::jlimit(-12.f, 12.f, g.appliedDb(i))) > 1e-3f; }
  // Indicator state: 0 AI not involved, 1 AI adjusting, 2 AI offset held, 3 locked, 4 manual,
  // 5 automation, 6 excluded.
  int indicator(Target t, int i) const {
    const auto& g = engines[(size_t)t]; if (i < 0 || i >= g.size()) return 0;
    const auto& s = g.states()[(size_t)i]; const auto m = g.settings.mode;
    const bool running = m == Mode::Live || m == Mode::LearnBalance;
    switch (s.owner) {
      case Owner::Locked: return 3; case Owner::Manual: return 4; case Owner::Automation: return 5; case Owner::Excluded: case Owner::Engineer: return 6;
      default: break;
    }
    if (running && s.owner == Owner::AI) return 1;
    return std::abs(g.appliedDb(i)) > .05f ? 2 : 0;
  }
 private:
  void apply(Target t) {
    const auto& g = engines[(size_t)t]; const int n = std::min(g.size(), count(t));
    const bool off = bypassed[(size_t)t];
    for (int i = 0; i < n; ++i) {
      if (off) {
        switch (t) {
          case Target::FOH: e.ch[(size_t)i].aiGain = 1.f; e.ch[(size_t)i].aiState = 0; break;
          case Target::Broadcast: e.broadcastChannel(i).aiBroadcastGain = 1.f; e.broadcastChannel(i).aiBroadcastState = 0; break;
          case Target::FohBuses: e.busAiGain[(size_t)i] = 1.f; break;
          case Target::BroadcastBuses: e.broadcastBusAiGain[(size_t)i] = 1.f; break;
        }
        continue;
      }
      const float gain = juce::Decibels::decibelsToGain(appliedChannelDb(t, i));
      switch (t) {
        case Target::FOH: e.ch[(size_t)i].aiGain = gain; e.ch[(size_t)i].aiState = indicator(t, i); break;
        case Target::Broadcast: e.broadcastChannel(i).aiBroadcastGain = gain; e.broadcastChannel(i).aiBroadcastState = indicator(t, i); break;
        case Target::FohBuses: e.busAiGain[(size_t)i] = juce::Decibels::decibelsToGain(juce::jlimit(cumulativeCutDb, cumulativeRaiseDb, g.appliedDb(i))); break;
        case Target::BroadcastBuses: e.broadcastBusAiGain[(size_t)i] = juce::Decibels::decibelsToGain(juce::jlimit(cumulativeCutDb, cumulativeRaiseDb, g.appliedDb(i))); break;
      }
    }
  }
  void timerCallback() override {
    const double t = now(); const double dt = lastTick < 0 ? 1.0 / tickHz : t - lastTick; lastTick = t; tick(dt);
  }
  void tick(double dt) {
    for (int k : {(int)Target::FohBuses, (int)Target::BroadcastBuses, (int)Target::FOH, (int)Target::Broadcast}) {   // buses first: channels are limited against them
      const auto t = (Target)k; auto& g = engines[(size_t)k];
      sync(t);
      if (isFoh(t) && !allowFoh && g.settings.mode != Mode::Suggest && !g.restoringPrevious()) g.settings.mode = Mode::Off;
      if (g.settings.mode == Mode::Live && legacyRiding && legacyRiding(t)) { g.settings.mode = Mode::Hold; log(t, "Held: the legacy Autonomous/Hybrid mode took over"); }
      if ((g.settings.mode == Mode::Live || g.settings.mode == Mode::LearnBalance) && modeGate) { const auto why = modeGate(t, g.settings.mode); if (why.isNotEmpty()) { g.settings.mode = Mode::Hold; log(t, "Held: " + why); } }
      if (onBeforeStep) onBeforeStep(t, g);
      measure(t);
      MixInput mix; mix.now = clockForTest >= 0 ? clockForTest : now();
      if (isFoh(t)) { mix.shortLufs = e.shortLufs.load(); mix.integratedLufs = e.integratedLufs.load(); mix.truePeakDb = db(e.estimatedTruePeak.load()); mix.dynamicsReductionDb = e.limiterEnabled.load() ? e.limiterReduction.load() : 0.f; }
      else {
        // Broadcast loudness is metered after the Program Master output gain. Remove that gain so turning the output
        // down is not answered by the AI pushing the channels up; muted output (gain 0) reads as no measurement.
        const float out = e.broadcastMasterGain.load(), outDb = out > 1.0e-4f ? db(out) : -200.f;
        const auto fromOutput = [&](float v) { return v > -99.f && outDb > -100.f ? v - outDb : -100.f; };
        mix.shortLufs = fromOutput(e.broadcastShortLufs.load()); mix.integratedLufs = fromOutput(e.broadcastIntegratedLufs.load());
        mix.truePeakDb = db(e.broadcastTruePeakEstimate.load()) - (outDb > -100.f ? outDb : 0.f);
        mix.dynamicsReductionDb = std::max(e.broadcastLimiterCurrentDb.load(), e.broadcastGlueCurrentDb.load() * .5f);
      }
      g.step(in[(size_t)k], mix, dt);
      apply(t);
    }
    if (onChanged) onChanged();
  }
};

}  // namespace pulse::aimix
