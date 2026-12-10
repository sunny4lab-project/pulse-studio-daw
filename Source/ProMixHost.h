#pragma once
// Phase 5 professional AI mixing host (AI-P5-01). Message thread only.
//
// Runs the ProMix analysis for the Main (FOH) mix and the Broadcast mix independently, owns the
// operating mode, limits, profile, Hybrid channel hand-over, bypass and the processing journal of
// each mix, and gates the AI Auto Mix engines (AutoMixHost.h) so they only do what the mode allows:
//   Manual      analysis and recommendations only: Live, Learn and balance and Apply are refused;
//   Assisted    proposals are applied one by one when the operator approves them; no automatic moves;
//   Autonomous  the AI rides levels (and, when allowed, applies processing) within the limits;
//   Hybrid      as Autonomous, but only on channels the engineer handed to the AI.
//
// Isolation: Main and Broadcast each have their own mode, limits, analysis, queue and journal.
// Level changes go to each mix's own AI gains (aiGain / aiBroadcastGain), never to the other mix.
// Channel-strip processing (trim, EQ, dynamics) feeds Broadcast as well when the broadcast channel
// follows the mixer, so the AI never applies such a change automatically, and the Broadcast mix
// never proposes strip processing at all: those become notes for the Main mix.
// Safety: nothing here touches LIVE, output arming, recording, routing or device state; loading a
// project never starts automatic control.
#include <chrono>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include "AudioEngine.h"
#include "AutoMixHost.h"
#include "ProMix.h"

namespace pulse::promix {

enum class Mix : int { Main = 0, Broadcast = 1 };
constexpr int mixCount = 2;
inline const char* mixName(Mix m) { return m == Mix::Main ? "Main Stereo" : "Broadcast"; }
inline Mix mixOf(pulse::aimix::Target t) { return t == pulse::aimix::Target::FOH || t == pulse::aimix::Target::FohBuses ? Mix::Main : Mix::Broadcast; }
// Autonomous keeps the verified AI Auto Mix behaviour (Start still has to be pressed; FOH must still be
// allowed; processing is never automatic unless allowed). Owner decision pending on Assisted.
constexpr OpMode defaultMode = OpMode::Autonomous;

class Host final : private juce::Timer {
 public:
  static constexpr int tickHz = 15;
  Host(::Engine& engine, pulse::aimix::Host& autoMix) : e(engine), ai(autoMix) {
    ai.modeGate = [this](pulse::aimix::Target t, pulse::aimix::Mode m) { return gate(mixOf(t), m); };
    ai.applyGate = [this](pulse::aimix::Target t) { return rules(state(mixOf(t)).mode).approvedApply ? juce::String() : juce::String(mixName(mixOf(t))) + " is in Manual mode: the AI only recommends."; };
    ai.onBeforeStep = [this](pulse::aimix::Target t, pulse::aimix::Engine& g) { prepareEngine(t, g); };
    startTimerHz(tickHz);
  }
  ~Host() override { stopTimer(); e.aiAnalysis = false; if (ownCapture) e.channelCapture.cancel(); ai.modeGate = nullptr; ai.applyGate = nullptr; ai.onBeforeStep = nullptr; }

  struct MixState {
    OpMode mode = defaultMode;
    Limits limits;
    int profile = 0;
    std::set<std::string> managed;     // Hybrid: channels handed to the AI (by name)
    bool bypass = false;
    std::vector<ChannelView> view;
    Analysis analysis;
    Quality quality;
    Queue queue;
    Journal journal;
    Reference reference; juce::String referenceName;
    std::map<std::string, double> autoApplied;   // key -> time, so the same automatic change is not repeated
    juce::StringArray log;
  };
  MixState& state(Mix m) { return mixes[(size_t)m]; }
  const MixState& state(Mix m) const { return mixes[(size_t)m]; }

  // Hooks (optional).
  std::function<const pulse::spectrum::Result*(int)> fftFor;   // FFT bands of a mixer channel when the AI Engineer measured them
  std::function<bool()> engineerOwnsCapture;                    // the AI Engineer page is servicing the FFT capture now
  // Phase 5 analysis on/off (default on). Off: no FFT capture for the AI, no analysis, no proposals,
  // no automatic processing; modes, limits and the AI Mix engines are unaffected.
  void setAnalysisEnabled(bool on) { analysisOn = on; if (!on) { e.aiAnalysis = false; if (ownCapture) { e.channelCapture.cancel(); if (e.channelCapture.ready_channel() >= 0) e.channelCapture.release(); ownCapture = false; } } }
  bool analysisEnabled() const { return analysisOn; }
  std::function<juce::String(int)> fohName, broadcastName;
  std::function<void()> onChanged;

  // --- Operator controls --------------------------------------------------------------------
  // Changing the mode never starts anything; a mode without automatic moves holds running engines.
  juce::String setMode(Mix m, OpMode mode) {
    auto& s = state(m); if (s.mode == mode) return {};
    s.mode = mode; s.queue.clear();
    juce::String note = juce::String(mixName(m)) + ": " + opModeName(mode) + " - " + opModeDescription(mode);
    if (!rules(mode).automatic) for (auto t : targets(m)) { auto& g = ai.engine(t); if (g.settings.mode == pulse::aimix::Mode::Live || g.settings.mode == pulse::aimix::Mode::LearnBalance) ai.hold(t); }
    log(m, note); return note;
  }
  void setLimits(Mix m, Limits l) { l.sanitise(); state(m).limits = l; log(m, "Limits changed"); }
  void setProfile(Mix m, int p) {
    p = juce::jlimit(0, (int)profiles().size() - 1, p); state(m).profile = p;
    const auto& pr = profile(p);
    for (auto t : targets(m)) { auto& g = ai.engine(t); g.settings.profile = pr.balanceProfile; g.settings.targetLufs = m == Mix::Main ? pr.mainLufs : pr.broadcastLufs; }
    log(m, juce::String("Profile: ") + pr.name);
  }
  void setManaged(Mix m, int channel, bool handedToAi) {
    const auto n = names(m); if (channel < 0 || channel >= (int)n.size()) return;
    if (handedToAi) state(m).managed.insert(n[(size_t)channel]); else state(m).managed.erase(n[(size_t)channel]);
  }
  bool isManaged(Mix m, int channel) const { const auto n = names(m); return channel >= 0 && channel < (int)n.size() && state(m).managed.count(n[(size_t)channel]) > 0; }
  // Bypass: AI level offsets read unity and AI processing changes return to their previous values;
  // releasing bypass returns to the AI mix. Engines keep their state.
  void setBypass(Mix m, bool on) {
    auto& s = state(m); if (s.bypass == on) return; s.bypass = on;
    for (auto t : targets(m)) ai.setBypassed(t, on);
    if (m == Mix::Main) { auto p = readProcessing(); s.journal.setBypassed(p, on); writeProcessing(p); }
    log(m, on ? "AI bypassed" : "AI bypass released");
  }
  // Approves one pending proposal (Assisted, Autonomous, Hybrid). Returns an explanation.
  juce::String approve(Mix m, std::uint64_t id) {
    auto& s = state(m);
    if (!rules(s.mode).approvedApply) return juce::String(mixName(m)) + " is in Manual mode: the AI only recommends.";
    if (s.bypass) return "Release AI bypass first.";
    Recommendation r; if (!s.queue.take(id, r)) return "That proposal is no longer pending.";
    if (m != Mix::Main || r.channel < 0 || r.channel >= e.channelCount()) return "Only Main mixer channels take processing changes.";
    auto p = readProcessing(); s.journal.begin(r, p[(size_t)r.channel]);
    log(m, juce::String("Approved: ") + r.title + (r.sharedWithBroadcast ? " (also changes Broadcast: shared channel processing)" : ""));
    return r.sharedWithBroadcast ? "Applied. This channel also feeds Broadcast, so Broadcast hears the change too." : "Applied.";
  }
  void dismiss(Mix m, std::uint64_t id) { state(m).queue.dismiss(id); }
  // Undo the last AI change of this mix: processing first (Main), then the level engines.
  bool undo(Mix m) {
    auto& s = state(m);
    if (m == Mix::Main && s.journal.size()) { auto p = readProcessing(); const bool ok = s.journal.undo(p); writeProcessing(p); if (ok) { log(m, "Undo: processing change"); return true; } }
    bool any = false; for (auto t : targets(m)) any = ai.undo(t) || any;
    if (any) log(m, "Undo: levels");
    return any;
  }
  // Restore the previous settings: every AI processing change undone, levels glide back to before Start.
  int restore(Mix m) {
    auto& s = state(m); int n = 0;
    if (m == Mix::Main) { auto p = readProcessing(); n = s.journal.restoreAll(p); writeProcessing(p); }
    for (auto t : targets(m)) ai.restore(t);
    log(m, "Restore previous settings (" + juce::String(n) + " processing change(s) undone)");
    return n;
  }
  // Reference track: analysed now, kept for this session (not saved in the project).
  juce::String loadReference(Mix m, const juce::File& file) {
    juce::AudioFormatManager f; f.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(f.createReaderFor(file));
    if (!r) return "Cannot read " + file.getFileName();
    if (r->lengthInSamples > (juce::int64)(r->sampleRate * 60 * 20)) return "Use a reference of at most 20 minutes.";
    juce::AudioBuffer<float> b((int)std::max(1u, std::min(2u, r->numChannels)), (int)r->lengthInSamples);
    r->read(&b, 0, (int)r->lengthInSamples, 0, true, b.getNumChannels() > 1);
    auto res = analyseReference(b.getReadPointer(0), b.getNumChannels() > 1 ? b.getReadPointer(1) : nullptr, (size_t)b.getNumSamples(), r->sampleRate);
    if (!res.valid) return juce::String(res.error);
    state(m).reference = res; state(m).referenceName = file.getFileName();
    log(m, "Reference: " + file.getFileName() + juce::String::formatted(" (%.1f LUFS, LRA %.1f LU)", res.integratedLufs, res.lraLu));
    return {};
  }
  void setReferenceForTest(Mix m, const Reference& r) { state(m).reference = r; state(m).referenceName = "test"; }
  void clearReference(Mix m) { state(m).reference = {}; state(m).referenceName.clear(); }
  std::vector<Recommendation> referenceRecommendations(Mix m) const {
    const auto& s = state(m); if (!s.reference.valid || !s.quality.valid) return {};
    return tonalRecommendations(compareTonal(s.quality.mixTonal, s.reference.tonal), s.limits, "the reference");
  }

  // --- Ticking ------------------------------------------------------------------------------
  void tickForTest(double seconds = 1.0 / tickHz) { tick(seconds); }
  double clockForTest = -1;

  // --- Projects: optional <AIPro> section, written only when something differs from the defaults.
  void save(juce::XmlElement& root) const {
    bool used = false;
    for (const auto& s : mixes) used = used || s.mode != defaultMode || s.profile != 0 || !s.managed.empty() || !sameLimits(s.limits, Limits{});
    if (!used) return;
    auto* x = root.createNewChildElement("AIPro"); x->setAttribute("version", 1);
    for (int i = 0; i < mixCount; ++i) {
      const auto& s = mixes[(size_t)i]; auto* y = x->createNewChildElement("Mix");
      y->setAttribute("id", i); y->setAttribute("mode", (int)s.mode); y->setAttribute("profile", s.profile);
      y->setAttribute("maxGain", s.limits.maxGainChangeDb); y->setAttribute("rate", s.limits.maxGainRateDbPerSec); y->setAttribute("trim", s.limits.maxTrimStepDb);
      y->setAttribute("eq", s.limits.maxEqChangeDb); y->setAttribute("processing", s.limits.allowProcessing ? 1 : 0);
      for (const auto& n : s.managed) y->createNewChildElement("Managed")->setAttribute("name", juce::String(n));
    }
  }
  struct Staged { bool present = false; std::array<OpMode, mixCount> mode{defaultMode, defaultMode}; std::array<int, mixCount> profile{}; std::array<Limits, mixCount> limits{}; std::array<std::set<std::string>, mixCount> managed; };
  // Strict: any invalid value refuses the whole section (and the project) before anything changes.
  juce::String stage(const juce::XmlElement& root, Staged& out) const {
    out = Staged{}; auto* x = root.getChildByName("AIPro"); if (!x) return {};
    if (x->getIntAttribute("version", -1) != 1 || x->getNumChildElements() > mixCount) return "Invalid AI mixing section.";
    std::array<bool, mixCount> seen{};
    for (auto* y : x->getChildIterator()) {
      const int id = y->getIntAttribute("id", -1), mode = y->getIntAttribute("mode", -1), prof = y->getIntAttribute("profile", -1), proc = y->getIntAttribute("processing", -1);
      if (!y->hasTagName("Mix") || id < 0 || id >= mixCount || seen[(size_t)id] || mode < 0 || mode >= opModeCount || prof < 0 || prof >= (int)profiles().size() || (proc != 0 && proc != 1)) return "Invalid AI mixing section.";
      Limits l; l.maxGainChangeDb = (float)y->getDoubleAttribute("maxGain", -1); l.maxGainRateDbPerSec = (float)y->getDoubleAttribute("rate", -1); l.maxTrimStepDb = (float)y->getDoubleAttribute("trim", -1); l.maxEqChangeDb = (float)y->getDoubleAttribute("eq", -1); l.allowProcessing = proc == 1;
      Limits c = l; c.sanitise(); if (!sameLimits(c, l)) return "Invalid AI mixing limits.";
      std::set<std::string> managed;
      for (auto* z : y->getChildIterator()) { if (!z->hasTagName("Managed") || z->getStringAttribute("name").isEmpty() || managed.size() >= 1024) return "Invalid AI mixing section."; managed.insert(z->getStringAttribute("name").toStdString()); }
      seen[(size_t)id] = true; out.mode[(size_t)id] = (OpMode)mode; out.profile[(size_t)id] = prof; out.limits[(size_t)id] = l; out.managed[(size_t)id] = std::move(managed);
    }
    out.present = true; return {};
  }
  void commit(Staged&& s) {
    for (int i = 0; i < mixCount; ++i) {
      auto& m = mixes[(size_t)i]; const Mix mix = (Mix)i;
      m.mode = s.present ? s.mode[(size_t)i] : defaultMode; m.limits = s.present ? s.limits[(size_t)i] : Limits{}; m.managed = s.present ? s.managed[(size_t)i] : std::set<std::string>{};
      m.profile = s.present ? s.profile[(size_t)i] : 0; m.queue.clear(); m.journal = Journal{}; m.autoApplied.clear(); m.bypass = false;
      for (auto t : targets(mix)) ai.setBypassed(t, false);
      if (s.present) for (auto t : targets(mix)) ai.engine(t).settings.profile = profile(m.profile).balanceProfile;   // the AI Mix section keeps its own target loudness
    }
    if (onChanged) onChanged();
  }
  juce::String load(const juce::XmlElement& root) { Staged s; auto err = stage(root, s); if (err.isEmpty()) commit(std::move(s)); return err; }

  // Names used for Hybrid hand-over (same as AI Mix).
  std::vector<std::string> names(Mix m) const { return ai.names(m == Mix::Main ? pulse::aimix::Target::FOH : pulse::aimix::Target::Broadcast); }
  // Last measured cost of one tick (µs), for the benchmark and the report.
  double lastTickMicros() const { return tickMicros; }

 private:
  ::Engine& e; pulse::aimix::Host& ai;
  std::array<MixState, mixCount> mixes;
  std::array<std::vector<Tracker>, mixCount> trackers;
  int analyseCountdown = 0; double tickMicros = 0, lastTick = -1;
  bool analysisOn = true, ownCapture = false; double captureStarted = 0;
  pulse::spectrum::Analyzer fft; pulse::spectrum::Scheduler spectra;
  // Services the shared one-channel capture while the AI Engineer page does not (same scheme as the page).
  void serviceCapture() {
    auto& cap = e.channelCapture; const double t = now();
    if (engineerOwnsCapture && engineerOwnsCapture()) { ownCapture = false; return; }
    e.aiAnalysis = true;
    if (const int ch = cap.ready_channel(); ch >= 0) {
      if (ch < e.channelCount()) { auto r = fft.analyze(cap.data(), pulse::spectrum::fftSize, e.rate.load()); r.time = t; spectra.store(ch, r); }
      cap.release(); ownCapture = false;
    } else if (cap.busy() && t - captureStarted > pulse::spectrum::Scheduler::captureTimeout) { cap.cancel(); ownCapture = false; }
    if (!cap.busy() && cap.ready_channel() < 0) {
      std::vector<bool> active((size_t)e.channelCount());
      for (int i = 0; i < e.channelCount(); ++i) active[(size_t)i] = !e.ch[(size_t)i].mute.load() && e.ch[(size_t)i].peak.load() > .0032f;
      if (const int next = spectra.next(active, t); next >= 0 && cap.request(next)) { captureStarted = t; ownCapture = true; }
    }
  }
  const pulse::spectrum::Result* fftResult(int ch) const {
    const pulse::spectrum::Result* mine = spectra.get(ch, now());
    const pulse::spectrum::Result* page = fftFor ? fftFor(ch) : nullptr;
    if (mine && page) return mine->time >= page->time ? mine : page;
    return mine ? mine : page;
  }

  static bool sameLimits(const Limits& a, const Limits& b) { return a.maxGainChangeDb == b.maxGainChangeDb && a.maxGainRateDbPerSec == b.maxGainRateDbPerSec && a.maxTrimStepDb == b.maxTrimStepDb && a.maxEqChangeDb == b.maxEqChangeDb && a.allowProcessing == b.allowProcessing; }
  static std::array<pulse::aimix::Target, 2> targets(Mix m) { using T = pulse::aimix::Target; return m == Mix::Main ? std::array<T, 2>{T::FOH, T::FohBuses} : std::array<T, 2>{T::Broadcast, T::BroadcastBuses}; }
  double now() const { return clockForTest >= 0 ? clockForTest : juce::Time::getMillisecondCounterHiRes() * .001; }
  void log(Mix m, const juce::String& t) { auto& l = state(m).log; l.add(t); while (l.size() > 50) l.remove(0); if (onChanged) onChanged(); }
  static float db(float linear) { return juce::Decibels::gainToDecibels(linear, -120.f); }

  juce::String gate(Mix m, pulse::aimix::Mode mode) const {
    const bool moving = mode == pulse::aimix::Mode::Live || mode == pulse::aimix::Mode::LearnBalance;
    if (!moving) return {};
    const auto& s = state(m);
    if (!rules(s.mode).automatic) return juce::String(mixName(m)) + " is in " + opModeName(s.mode) + " mode: the AI does not move levels by itself. Choose Autonomous or Hybrid.";
    if (s.bypass) return juce::String(mixName(m)) + " AI is bypassed.";
    return {};
  }
  // Called by the AI Mix host before each engine step: Hybrid ownership and the operator limits.
  void prepareEngine(pulse::aimix::Target t, pulse::aimix::Engine& g) {
    const Mix m = mixOf(t); const auto& s = state(m);
    g.settings.totalLimitDb = s.limits.maxGainChangeDb; g.settings.rateLimitDbPerSecond = s.limits.maxGainRateDbPerSec;
    const bool channels = t == pulse::aimix::Target::FOH || t == pulse::aimix::Target::Broadcast;
    if (!rules(s.mode).managedSubset) { g.engineerOwned.clear(); return; }
    const auto n = channels ? names(m) : std::vector<std::string>{};
    g.engineerOwned.assign((size_t)g.size(), !channels);   // Hybrid: buses stay with the engineer
    if (channels) for (int i = 0; i < g.size() && i < (int)n.size(); ++i) g.engineerOwned[(size_t)i] = s.managed.count(n[(size_t)i]) == 0;
  }

  std::vector<Processing> readProcessing() const {
    std::vector<Processing> v((size_t)e.channelCount());
    for (int i = 0; i < e.channelCount(); ++i) {
      const auto& c = e.ch[(size_t)i]; auto& p = v[(size_t)i];
      p.trimDb = c.trimDb.load(); p.highPassHz = c.hp.load(); p.deEssDb = c.deessThreshold.load(); p.compThresholdDb = c.threshold.load(); p.compRatio = c.ratio.load(); p.gateDb = c.gateThreshold.load(); p.toneBypass = c.toneBypass.load();
      for (int b = 0; b < 8; ++b) { p.eqGainDb[(size_t)b] = c.eqGain[(size_t)b].load(); p.eqFreqHz[(size_t)b] = c.eqFreq[(size_t)b].load(); }
    }
    return v;
  }
  void writeProcessing(const std::vector<Processing>& v) {
    const auto before = readProcessing();
    for (int i = 0; i < e.channelCount() && i < (int)v.size(); ++i) {
      auto& c = e.ch[(size_t)i]; const auto& p = v[(size_t)i]; const auto& o = before[(size_t)i];
      auto set = [](std::atomic<float>& a, float now, float was) { if (std::abs(now - was) > 1e-6f) a.store(now); };
      set(c.trimDb, p.trimDb, o.trimDb); set(c.hp, p.highPassHz, o.highPassHz); set(c.deessThreshold, p.deEssDb, o.deEssDb); set(c.threshold, p.compThresholdDb, o.compThresholdDb);
      set(c.ratio, p.compRatio, o.compRatio); set(c.gateThreshold, p.gateDb, o.gateDb);
      for (int b = 0; b < 8; ++b) set(c.eqGain[(size_t)b], p.eqGainDb[(size_t)b], o.eqGainDb[(size_t)b]);
    }
  }

  void measure(Mix m) {
    auto& tr = trackers[(size_t)m]; auto& s = state(m);
    const int n = m == Mix::Main ? e.channelCount() : e.broadcastChannelCount();
    if ((int)tr.size() != n) tr.assign((size_t)n, Tracker{});
    const auto chNames = names(m); const auto proc = m == Mix::Main ? readProcessing() : std::vector<Processing>{};
    s.view.resize((size_t)n);
    const auto& owners = ai.engine(m == Mix::Main ? pulse::aimix::Target::FOH : pulse::aimix::Target::Broadcast);
    for (int i = 0; i < n; ++i) {
      auto& v = s.view[(size_t)i]; const auto keep = v.recognition; v = {}; v.recognition = keep;   // recognition is refreshed by the analysis (5 Hz)
      v.name = i < (int)chNames.size() ? chNames[(size_t)i] : std::string();
      v.priority = i < (int)owners.config.size() ? owners.config[(size_t)i].priority : 3;
      int fohIndex = -1; float peak = 0.f, fader = 1.f; bool muted = false; int role = general;
      if (m == Mix::Main) {
        const auto& c = e.ch[(size_t)i]; fohIndex = i; peak = c.peak.load(); muted = c.mute.load(); role = c.mixRole.load();
        const int dca = c.dca.load(); fader = c.gain.load() * (dca >= 0 && dca < ::Engine::dcaCount ? (e.dcaMute[(size_t)dca].load() ? 0.f : e.dcaGain[(size_t)dca].load()) : 1.f) * c.aiGain.load();
        v.processing = proc[(size_t)i];
        v.sharedWithBroadcast = c.broadcastSource.load() == -2;
      } else {
        const auto& b = e.broadcastChannel(i); role = b.mixRole.load(); muted = b.broadcastMute.load(); fader = b.broadcastGain.load() * b.aiBroadcastGain.load();
        const bool follows = b.broadcastSource.load() == -2 && i < e.channelCount();
        fohIndex = follows ? i : -1; peak = follows ? e.ch[(size_t)i].peak.load() : b.broadcastInputPeak.load();
        v.processing.toneBypass = true;   // Broadcast never proposes strip processing (shared with Main or not present)
      }
      Bands bands{}; bool fine = false; float crest = -1.f;
      if (fohIndex >= 0) {
        const pulse::spectrum::Result* r = fftResult(fohIndex);
        if (r && r->valid) { for (int k = 0; k < bandCount; ++k) bands[(size_t)k] = r->power[(size_t)k]; fine = true; if (r->meanSquare > 1e-10f && r->peak > 0.f) crest = 20.f * std::log10(r->peak) - 10.f * std::log10(r->meanSquare); }
        else { const auto& c = e.ch[(size_t)fohIndex]; bands = fromThreeBands(c.bandEnergy[0].load(), c.bandEnergy[1].load(), c.bandEnergy[2].load()); }
      }
      { float total = 0; for (float b : bands) total += b; if (total <= 1e-20f) { const float p = peak * peak * .5f; bands = fromThreeBands(p * .3f, p * .5f, p * .2f); fine = false; } }   // no spectrum yet: neutral shape, recognition stays uncertain
      tr[(size_t)i].push(db(peak), bands, fine, crest);
      v.features = tr[(size_t)i].features(juce::jlimit(1, 7, role), db(fader), muted || fader <= 1e-4f);
    }
  }
  MixMeters meters(Mix m) const {
    MixMeters x; x.targetLufs = m == Mix::Main ? profile(state(m).profile).mainLufs : profile(state(m).profile).broadcastLufs;
    if (m == Mix::Main) { x.shortLufs = e.shortLufs.load(); x.integratedLufs = e.integratedLufs.load(); x.truePeakDb = db(e.estimatedTruePeak.load()); }
    else { x.shortLufs = e.broadcastShortLufs.load(); x.integratedLufs = e.broadcastIntegratedLufs.load(); x.truePeakDb = db(e.broadcastTruePeakEstimate.load()); }
    return x;
  }
  bool aiOwns(Mix m, int i) const {
    const auto& g = ai.engine(m == Mix::Main ? pulse::aimix::Target::FOH : pulse::aimix::Target::Broadcast);
    if (i < 0 || i >= g.size()) return false;
    const auto o = g.states()[(size_t)i].owner; const auto& k = g.config[(size_t)i];
    if (k.locked || k.excluded || k.manual) return false;
    return o == pulse::aimix::Owner::AI || o == pulse::aimix::Owner::Paused;
  }

  void timerCallback() override { const double t = now(); const double dt = lastTick < 0 ? 1.0 / tickHz : t - lastTick; lastTick = t; tick(dt); }
  void tick(double) {
    const auto started = std::chrono::steady_clock::now();
    if (!analysisOn) { tickMicros = 0; return; }
    serviceCapture();
    const bool analyseNow = --analyseCountdown <= 0; if (analyseNow) analyseCountdown = 3;   // analysis at 5 Hz, measurement at 15 Hz
    for (int k = 0; k < mixCount; ++k) {
      const Mix m = (Mix)k; auto& s = state(m);
      measure(m);
      if (analyseNow) {
        s.analysis = analyse(s.view, s.profile, s.limits);
        if (m == Mix::Broadcast)   // strip processing is Main's: keep it as information only
          for (auto& r : s.analysis.recommendations) if (r.kind != Kind::Info && r.kind != Kind::Level) { r.detail += " Change it from the Main mix (the channel strip is shared)."; r.kind = Kind::Info; }
        s.quality = assess(s.view, s.analysis, meters(m), s.profile, s.reference.valid ? &s.reference : nullptr);
        s.queue.update(rules(s.mode).approvedApply && !s.bypass ? s.analysis.recommendations : std::vector<Recommendation>{});
        if (m == Mix::Main) autonomousProcessing(s);
      }
      if (m == Mix::Main && !s.bypass) { auto p = readProcessing(); if (s.journal.advance(p, .1f)) writeProcessing(p); }   // 0.1 dB per tick = 1.5 dB/s
    }
    tickMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
  }
  // Autonomous / Hybrid with processing allowed: protective and clarity changes (priority 0-1) with
  // enough confidence, only on AI-owned channels that do not feed Broadcast, each key at most once a minute.
  void autonomousProcessing(MixState& s) {
    if (!rules(s.mode).automatic || !s.limits.allowProcessing || s.bypass || !ai.fohAllowed()) return;   // Main automatic changes need "Allow AI on FOH" too
    const double t = now(); auto p = readProcessing(); const auto n = names(Mix::Main);
    for (const auto& r : s.analysis.recommendations) {
      if (!r.appliable() || r.priority > 1 || r.confidence < .6f || r.sharedWithBroadcast || r.channel >= (int)p.size()) continue;
      if (!aiOwns(Mix::Main, r.channel)) continue;
      if (rules(s.mode).managedSubset && (r.channel >= (int)n.size() || !s.managed.count(n[(size_t)r.channel]))) continue;
      auto it = s.autoApplied.find(r.key); if (it != s.autoApplied.end() && t - it->second < 60.0) continue;
      s.autoApplied[r.key] = t; s.journal.begin(r, p[(size_t)r.channel]);
      log(Mix::Main, juce::String("Automatic: ") + r.title);
    }
  }
};

}  // namespace pulse::promix
