#pragma once
// AI Auto Mix and intelligent fader balancing (message thread only; standard library only,
// unit-tested in tests/dsp.cpp).
//
// One Engine instance controls one mixer: FOH channels, Broadcast channels, FOH buses or Broadcast
// buses. Each instance has its own settings, state and gain offsets, so an adjustment in one mixer
// can never reach another. The engine never moves a fader: it produces a separate AI gain offset per
// channel (dB), which the host applies in the existing gain stage (no added latency). Faders,
// recorded automation and scenes keep working unchanged underneath.
//
// Control ownership per channel, in priority order: Excluded (AI returns to 0 dB), Locked (offset
// frozen), Manual (the operator moved the fader: offset frozen for manualHoldSeconds), Automation
// (a recorded lane drives the fader: offset frozen), AI.
//
// Balancing works on slow levels (seconds), corrects only part of each deviation and only beyond a
// dead band, moves at a bounded rate with direction-change dwell, never raises silent or noisy
// channels, never pushes a channel into its headroom limit, caps how far instruments duck under
// vocals, and backs off when the mix output nears its ceiling. It does not normalize every channel
// to the same loudness: targets are the operator's learned reference mix or a profile's role
// offsets, relative to the leading voice.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace pulse::aimix {

enum class Mode : int { Off = 0, Suggest = 1, LearnBalance = 2, Live = 3, Hold = 4, ManualOverride = 5 };
constexpr int modeCount = 6;
inline const char* modeName(Mode m) {
  switch (m) { case Mode::Suggest: return "Suggest only"; case Mode::LearnBalance: return "Learn and balance"; case Mode::Live: return "Live auto mix";
    case Mode::Hold: return "Hold"; case Mode::ManualOverride: return "Manual override"; default: return "Off"; }
}
enum class Strength : int { Gentle = 0, Balanced = 1, Strong = 2 };
inline const char* strengthName(Strength s) { return s == Strength::Gentle ? "Gentle" : s == Strength::Strong ? "Strong" : "Balanced"; }
enum class Owner : int { AI = 0, Manual, Automation, Locked, Excluded, Paused, Engineer };   // Engineer: Hybrid mode, not handed to the AI (Phase 5)
inline const char* ownerName(Owner o) {
  switch (o) { case Owner::Manual: return "Manual"; case Owner::Automation: return "Automation"; case Owner::Locked: return "Locked";
    case Owner::Excluded: return "Excluded"; case Owner::Paused: return "Paused"; case Owner::Engineer: return "Engineer"; default: return "AI"; }
}
enum class Content : int { Unknown = 0, Silent, Noise, Speech, Singing, Instrument };
inline const char* contentName(Content c) {
  switch (c) { case Content::Silent: return "Silent"; case Content::Noise: return "Noise"; case Content::Speech: return "Speech";
    case Content::Singing: return "Singing"; case Content::Instrument: return "Instrument"; default: return "Unknown"; }
}
// Mixer roles (same ids as the mixer role selector).
enum Role : int { general = 1, leadVocal = 2, speech = 3, backingVocal = 4, drums = 5, bass = 6, keys = 7 };   // MixAnalysis.h ids
inline bool voiceRole(int r) { return r == leadVocal || r == backingVocal || r == speech; }

// Mixing profiles: level of each role relative to the leading voice (dB) and instrument ducking
// while a voice leads. Index by role-1.
struct Profile { const char* name; std::array<float, 7> relative; float duckDb; };
inline const std::array<Profile, 4>& profiles() {
  static const std::array<Profile, 4> p{{
    {"Worship band", {-6.f, 0.f, 0.f, -5.f, -4.f, -5.f, -6.f}, 2.f},
    {"Speech and sermon", {-10.f, 0.f, 0.f, -8.f, -12.f, -12.f, -10.f}, 4.f},
    {"Choir", {-6.f, 0.f, 0.f, -2.f, -6.f, -7.f, -5.f}, 2.f},
    {"Concert", {-5.f, 0.f, 0.f, -4.f, -2.f, -3.f, -4.f}, 1.f}}};
  return p;
}
constexpr float maxDuckDb = 6.f;   // hard ceiling for the configurable instrument ducking limit

struct Settings {
  Mode mode = Mode::Off;
  Strength strength = Strength::Balanced;
  int profile = 0;
  float speedDbPerSecond = 0.f;   // 0 = from strength
  float sensitivityDb = 0.f;      // dead band; 0 = from strength
  float maxMoveDb = 0.f;          // largest offset either way; 0 = from strength
  float targetLufs = -16.f;
  bool maintainLoudness = false;  // keep the mix output near targetLufs with a common offset
  float ceilingDbTP = -1.f;
  float manualHoldSeconds = 8.f;  // after a fader move; 0 = manual ownership until released per channel
  float duckLimitDb = 4.f;        // instrument ducking under a voice, enforced separately from maxMove
  float totalLimitDb = 0.f;       // Phase 5 operator limit on the whole offset either way (0 = none); not saved here (ProMixHost saves it)
  float rateLimitDbPerSecond = 0.f; // Phase 5 operator limit on the movement speed (0 = none); not saved here
  bool manualUntilReleased() const { return manualHoldSeconds <= 0.f; }
  float duckLimit() const { return std::clamp(duckLimitDb, 0.f, maxDuckDb); }
  float speed() const { return speedDbPerSecond > 0 ? speedDbPerSecond : strength == Strength::Gentle ? 0.5f : strength == Strength::Strong ? 2.f : 1.f; }
  float deadband() const { return sensitivityDb > 0 ? sensitivityDb : strength == Strength::Gentle ? 2.f : strength == Strength::Strong ? 1.f : 1.5f; }
  float maxMove() const { return maxMoveDb > 0 ? maxMoveDb : strength == Strength::Gentle ? 3.f : strength == Strength::Strong ? 8.f : 6.f; }
  float correction() const { return strength == Strength::Gentle ? .4f : strength == Strength::Strong ? .8f : .6f; }
};

// Per-channel operator configuration (kept by channel name in projects).
struct ChannelConfig {
  int priority = 3;            // 1 (lowest) .. 5 (highest)
  bool locked = false, excluded = false;
  bool manual = false;         // operator holds manual ownership until released
  Content classification = Content::Unknown;   // operator classification; Unknown = automatic
  bool hasReference = false; float referenceDb = 0.f;   // learned level relative to the anchor
};

// What the host measures each tick.
struct ChannelInput {
  std::string name;
  int role = general;
  float levelDb = -120.f;   // pre-fader short-term level (RMS, dBFS)
  float peakDb = -120.f;    // pre-fader peak (dBFS)
  float faderDb = 0.f;      // fader as the operator / automation set it
  std::array<float, 8> spectrum{};   // optional log-band energies; all zero = not available
  bool muted = false;
  bool faderMoved = false;      // the operator moved the fader since the last tick
  bool automationOwned = false; // a recorded automation lane drives this fader now
  bool automationMoved = false; // a scene or cue recall moved the fader this tick (owned like automation for the hold time)
};
// Above this much output limiting or bus compression the AI holds its loudness share instead of pushing into it.
constexpr float dynamicsGuardDb = 3.f;
struct MixInput {
  double now = 0;           // seconds
  float shortLufs = -100.f, integratedLufs = -100.f, truePeakDb = -100.f;
  float dynamicsReductionDb = 0.f;   // output limiter / bus compressor working now (dB); the AI never raises into it
};
struct ChannelState {
  float offsetDb = 0.f;          // applied AI balance offset (balance + ducking)
  float commonDb = 0.f;          // this channel's share of the loudness offset (frozen unless AI-owned)
  float duckDb = 0.f;            // ducking part of the recommendation (0 .. -duckLimit)
  float balanceDb = 0.f;         // balance part of the recommendation (within +-maxMove)
  float recommendedDb = 0.f;     // offset the engine would apply (Suggest shows this)
  Owner owner = Owner::AI;
  Content content = Content::Unknown;
  float confidence = 0.f;        // of the content classification, 0..1
  bool needsClassification = false;
  std::string reason;
  // internals
  std::array<float, 64> history{};   // slow tick levels (dBFS), ring
  int historyCount = 0, historyWrite = 0;
  float slowDb = -120.f, noiseFloorDb = -60.f;
  double manualUntil = -1, automationUntil = -1, lastReverse = -100; bool manualLatched = false;
  int lastDirection = 0; bool moving = false;
  int role = general; float faderDb = 0.f; bool muted = false;   // last input, kept for learning and anchoring
};

struct Proposal { int channel; float fromDb, toDb; std::string reason; };

class Engine {
 public:
  Settings settings;
  std::vector<ChannelConfig> config;   // parallel to the inputs (host keeps it in step by name)
  std::vector<bool> engineerOwned;     // Phase 5 Hybrid: channels the engineer keeps (offset glides to 0 like Excluded); set by the host each tick, never saved
  const std::vector<ChannelState>& states() const { return state; }
  float commonOffsetDb() const { return common; }
  std::string status;                  // one-line summary for the panel
  bool learning() const { return learnUntil > 0; }
  double learnRemaining(double now) const { return learnUntil > 0 ? std::max(0.0, learnUntil - now) : 0.0; }

  void resize(int n) { n = std::clamp(n, 0, 512); state.resize((size_t)n); config.resize((size_t)n); }
  int size() const { return (int)state.size(); }

  // Starts learning the operator's current mix as the reference (seconds of signal).
  void startLearning(double now, double seconds = 10.0) {
    learnUntil = now + seconds; learnSum.assign(state.size(), 0.0); learnCount.assign(state.size(), 0);
  }
  // Takes the reference straight from the current slow levels (an instant "learn").
  int learnNow() {
    const int anchor = anchorIndex(); if (anchor < 0) return 0;
    int n = 0;
    for (size_t i = 0; i < state.size(); ++i) {
      if (!signalPresent(state[i])) continue;
      config[i].hasReference = true; config[i].referenceDb = postLevel(i) - postLevel((size_t)anchor); ++n;
    }
    return n;
  }

  // One control tick. dt in seconds (about 1/15). Returns the number of channels whose offset moved.
  int step(const std::vector<ChannelInput>& in, const MixInput& mix, double dt) {
    if (in.size() != state.size()) resize((int)in.size());
    int moved = 0;
    dt = std::clamp(dt, 0.0, 0.5);
    for (size_t i = 0; i < in.size(); ++i) analyse(i, in[i], mix.now);
    if (learnUntil > 0) learnTick(mix.now);
    const int anchor = anchorIndex(); lastAnchor = anchor;
    const bool voiceLeads = anchor >= 0 && voiceRole(in[(size_t)anchor].role) && signalPresent(state[(size_t)anchor]);
    // Output protection: near the ceiling (or far over the loudness target) nothing may rise.
    const bool protect = mix.truePeakDb > settings.ceilingDbTP - 1.f || (mix.shortLufs > -99.f && mix.shortLufs > settings.targetLufs + 4.f)
                      || mix.dynamicsReductionDb > dynamicsGuardDb;
    const bool over = mix.truePeakDb > settings.ceilingDbTP;
    updateCommon(mix, dt, protect, over);
    std::vector<Proposal> next;
    for (size_t i = 0; i < in.size(); ++i) {
      auto& s = state[i]; const auto& c = in[i]; const auto& k = config[i];
      // Ownership
      if (c.automationMoved) s.automationUntil = mix.now + std::max(1.f, settings.manualHoldSeconds > 0 ? settings.manualHoldSeconds : 8.f);
      else if (c.faderMoved) { if (settings.manualUntilReleased()) s.manualLatched = true; else s.manualUntil = mix.now + settings.manualHoldSeconds; }
      const bool manual = k.manual || s.manualLatched || mix.now < s.manualUntil;
      const bool engineer = i < engineerOwned.size() && engineerOwned[i];
      s.owner = k.excluded ? Owner::Excluded : engineer ? Owner::Engineer : k.locked ? Owner::Locked : manual ? Owner::Manual
              : (c.automationOwned || mix.now < s.automationUntil) ? Owner::Automation : (settings.mode == Mode::Hold || settings.mode == Mode::ManualOverride || settings.mode == Mode::Off) ? Owner::Paused : Owner::AI;
      // Desired offset
      float want = s.offsetDb; std::string why;
      if (s.owner == Owner::Excluded) { want = 0.f; why = "Excluded: returning to the fader level"; }
      else if (s.owner == Owner::Engineer) { want = 0.f; why = "Engineer controls this channel (Hybrid)"; }
      else if (anchor < 0) { why = "No leading channel with signal"; }
      else if (!signalPresent(s)) { why = s.content == Content::Noise ? "Noise only: not raised" : "No signal: not raised"; }
      else {
        // Target relative to the leading channel: learned reference, or the profile's role offsets
        // (a choir member leading the choir puts the other members level with it).
        const auto& p = profiles()[(size_t)std::clamp(settings.profile, 0, 3)];
        auto roleRel = [&](size_t j) { return p.relative[(size_t)std::clamp(state[j].role, 1, 7) - 1]; };
        const bool learned = k.hasReference && config[(size_t)anchor].hasReference;
        float rel = learned ? k.referenceDb - config[(size_t)anchor].referenceDb : roleRel(i) - roleRel((size_t)anchor);
        const float target = postLevel((size_t)anchor) + rel;
        float error = target - (postLevel(i) - s.offsetDb);   // full balance offset that would put this channel on target
        if ((size_t)anchor == i) error = 0.f;                  // the leading channel is the reference
        // Two separately limited parts: balance (partial correction, within +-maxMove) and ducking
        // under a leading voice (only instruments not above its priority, never with a learned
        // reference, within duckLimit).
        const float balance = std::clamp(error * settings.correction(), -settings.maxMove(), settings.maxMove());
        const bool ducks = !learned && voiceLeads && !voiceRole(c.role) && (size_t)anchor != i && k.priority <= config[(size_t)anchor].priority;
        const float duck = ducks ? -std::min(p.duckDb, settings.duckLimit()) : 0.f;
        s.balanceDb = balance; s.duckDb = duck;
        float desired = balance + duck;
        const float gap = desired - s.offsetDb;
        if (!s.moving && std::abs(gap) < settings.deadband()) desired = s.offsetDb;
        // Never raise into the headroom limit (peaks), never raise while the output is protected.
        const float headroom = -3.f - (c.peakDb + c.faderDb);
        if (desired > s.offsetDb) desired = std::min(desired, std::max(s.offsetDb, headroom));
        if (protect && desired > s.offsetDb) desired = s.offsetDb;
        if (s.needsClassification && desired > s.offsetDb) desired = s.offsetDb;   // uncertain content: ask, never raise
        want = desired;
        why = s.needsClassification && desired >= s.offsetDb && error - s.offsetDb > settings.deadband() ? std::string("Needs classification: not raised") : describe(c, s, error - s.offsetDb, (size_t)anchor == i, voiceLeads, learned);
      }
      if (over && s.owner == Owner::AI) { want = std::min(want, s.offsetDb - 0.5f); why = "Output over the ceiling: easing down"; }
      want = std::clamp(want, -settings.maxMove() - settings.duckLimit(), settings.maxMove());
      if (settings.totalLimitDb > 0.f) want = std::clamp(want, -settings.totalLimitDb, settings.totalLimitDb);
      s.recommendedDb = want; s.reason = why;
      // Apply
      const bool may = s.owner == Owner::Excluded || s.owner == Owner::Engineer || (s.owner == Owner::AI && (settings.mode == Mode::Live || (settings.mode == Mode::LearnBalance && learnUntil <= 0)));
      if (may) moved += slew(s, want, dt, mix.now, over) ? 1 : 0;
      if (settings.mode == Mode::Suggest && std::abs(want - s.offsetDb) >= .5f) next.push_back({(int)i, s.offsetDb, want, why});
    }
    // Loudness offset: only AI-owned channels follow it (at its own slow rate); excluded channels
    // return to 0; locked, manual and automation-owned channels keep their share frozen.
    for (auto& s : state) {
      const float rate = (float)(.3 * dt + 1e-6);
      if (s.owner == Owner::AI) s.commonDb += std::clamp(common - s.commonDb, -rate * 4.f, rate * 4.f);
      else if (s.owner == Owner::Excluded || s.owner == Owner::Engineer) s.commonDb += std::clamp(-s.commonDb, -rate * 4.f, rate * 4.f);
    }
    proposals.swap(next);
    status = summary(mix);
    return moved;
  }

  // Suggest Only: proposals the operator can review and apply.
  const std::vector<Proposal>& suggestions() const { return proposals; }
  // Applies recommended offsets now (Review -> Apply). Returns changed channels; keeps an undo step.
  int applyRecommendations(const std::vector<int>& channels = {}) {
    pushUndo(); int n = 0;
    for (size_t i = 0; i < state.size(); ++i) {
      if (!channels.empty() && std::find(channels.begin(), channels.end(), (int)i) == channels.end()) continue;
      auto& s = state[i]; if (s.owner != Owner::AI && s.owner != Owner::Paused) continue;
      if (config[i].locked || config[i].excluded) continue;
      const float step = std::clamp(s.recommendedDb - s.offsetDb, -3.f, 3.f);   // no sudden jump: at most 3 dB per apply
      if (std::abs(step) < .05f) continue;
      s.offsetDb += step; ++n;
    }
    return n;
  }
  // Remembers the offsets before Live starts (Restore Previous Mix returns here).
  void start(Mode m) {
    if (m == Mode::Live || m == Mode::LearnBalance) { previous.clear(); previousCommonShare.clear(); for (auto& s : state) { previous.push_back(s.offsetDb); previousCommonShare.push_back(s.commonDb); } previousCommon = common; pushUndo(); }
    settings.mode = m;
  }
  // Restore Previous Mix: glide back to the offsets before Live started (0 dB if never started).
  void restorePrevious() { restoring = true; settings.mode = Mode::Hold; }
  bool restoringPrevious() const { return restoring; }
  bool undo() {
    if (undoStack.empty()) return false;
    const auto& u = undoStack.back();
    for (size_t i = 0; i < state.size() && i < u.offsets.size(); ++i) { state[i].offsetDb = u.offsets[i]; if (i < u.commons.size()) state[i].commonDb = u.commons[i]; }
    common = u.common; undoStack.pop_back(); return true;
  }
  bool canUndo() const { return !undoStack.empty(); }
  // Fixed per-tick glide for Restore (called by step()).
  void setOffsetsForTest(const std::vector<float>& v) { for (size_t i = 0; i < state.size() && i < v.size(); ++i) state[i].offsetDb = v[i]; }

  // Gain the host applies: channel offset plus the common loudness offset (dB).
  float appliedDb(int i) const {
    if (i < 0 || i >= size()) return 0.f;
    const auto& s = state[(size_t)i];
    return s.offsetDb + s.commonDb;
  }
  // Ends a channel's manual ownership (operator release, or a "until released" latch).
  void releaseManual(int i) { if (i >= 0 && i < size()) { state[(size_t)i].manualLatched = false; state[(size_t)i].manualUntil = -1; config[(size_t)i].manual = false; } }

  // Persistence of settings and channel configuration (by channel name). The mode is saved for
  // information only: loading never starts automatic control.
  std::string save(const std::vector<std::string>& names) const {
    std::ostringstream o; o.precision(4);
    o << "v2 " << settings.manualHoldSeconds << ' ' << settings.duckLimitDb << '\n';
    o << "v1 " << (int)settings.mode << ' ' << (int)settings.strength << ' ' << settings.profile << ' ' << settings.speedDbPerSecond << ' ' << settings.sensitivityDb
      << ' ' << settings.maxMoveDb << ' ' << settings.targetLufs << ' ' << (settings.maintainLoudness ? 1 : 0) << ' ' << settings.ceilingDbTP << '\n';
    for (size_t i = 0; i < config.size() && i < names.size(); ++i) {
      const auto& k = config[i];
      if (k.priority == 3 && !k.locked && !k.excluded && !k.manual && k.classification == Content::Unknown && !k.hasReference) continue;
      if (k.manual) o << "manual " << escape(names[i]) << '\n';
      o << "ch " << k.priority << ' ' << (k.locked ? 1 : 0) << ' ' << (k.excluded ? 1 : 0) << ' ' << (int)k.classification << ' ' << (k.hasReference ? 1 : 0) << ' ' << k.referenceDb << ' ' << escape(names[i]) << '\n';
    }
    return o.str();
  }
  // Strict; returns false (and changes nothing) on any error. Mode is restored as Off.
  bool load(const std::string& text, const std::vector<std::string>& names, Mode* savedMode = nullptr) {
    std::istringstream in(text); std::string line; Settings s; std::map<std::string, ChannelConfig> byName; bool header = false;
    float v2hold = 8.f, v2duck = 4.f; std::set<std::string> manualNames;
    while (std::getline(in, line)) {
      if (line.empty()) continue;
      std::istringstream l(line); std::string tag; l >> tag;
      if (tag == "v2") {
        float hold, duck;
        if (!(l >> hold >> duck) || !(hold >= 0 && hold <= 600) || !(duck >= 0 && duck <= maxDuckDb)) return false;
        v2hold = hold; v2duck = duck; continue;
      }
      if (tag == "manual") { std::string name; std::getline(l >> std::ws, name); if (name.empty() || manualNames.count(name)) return false; manualNames.insert(name); continue; }
      if (tag == "v1") {
        int m, st, pr, ml; float sp, se, mm, tl, ce;
        if (!(l >> m >> st >> pr >> sp >> se >> mm >> tl >> ml >> ce) || m < 0 || m >= modeCount || st < 0 || st > 2 || pr < 0 || pr > 3
            || !(sp >= 0 && sp <= 12) || !(se >= 0 && se <= 12) || !(mm >= 0 && mm <= 12) || !(tl >= -40 && tl <= -5) || !(ce >= -12 && ce <= 0) || (ml != 0 && ml != 1)) return false;
        if (savedMode) *savedMode = (Mode)m;
        s.mode = Mode::Off; s.strength = (Strength)st; s.profile = pr; s.speedDbPerSecond = sp; s.sensitivityDb = se; s.maxMoveDb = mm; s.targetLufs = tl; s.maintainLoudness = ml == 1; s.ceilingDbTP = ce;
        header = true;
      } else if (tag == "ch") {
        ChannelConfig k; int lo, ex, cl, hr; float rd; std::string name;
        if (!(l >> k.priority >> lo >> ex >> cl >> hr >> rd) || k.priority < 1 || k.priority > 5 || lo < 0 || lo > 1 || ex < 0 || ex > 1 || cl < 0 || cl > 5 || hr < 0 || hr > 1 || !std::isfinite(rd) || std::abs(rd) > 40) return false;
        std::getline(l >> std::ws, name); name = unescape(name); if (name.empty() || byName.count(name)) return false;
        k.locked = lo == 1; k.excluded = ex == 1; k.classification = (Content)cl; k.hasReference = hr == 1; k.referenceDb = rd; byName[name] = k;
      } else return false;
    }
    if (!header) return false;
    s.manualHoldSeconds = v2hold; s.duckLimitDb = v2duck;
    settings = s; resize((int)names.size());
    for (size_t i = 0; i < names.size(); ++i) { auto it = byName.find(names[i]); config[i] = it == byName.end() ? ChannelConfig{} : it->second; config[i].manual = manualNames.count(names[i]) > 0; state[i] = {}; }
    common = 0.f; undoStack.clear(); proposals.clear(); learnUntil = -1; restoring = false;
    return true;
  }
  // Keeps configuration and offsets with channels of the same name after the console changes.
  void reconcile(const std::vector<std::string>& before, const std::vector<std::string>& after) {
    std::vector<ChannelConfig> k(after.size()); std::vector<ChannelState> s(after.size()); std::vector<bool> used(before.size(), false);
    for (size_t i = 0; i < after.size(); ++i)
      for (size_t j = 0; j < before.size() && j < config.size(); ++j)
        if (!used[j] && before[j] == after[i]) { k[i] = config[j]; s[i] = state[j]; used[j] = true; break; }
    config.swap(k); state.swap(s);
  }

 private:
  std::vector<ChannelState> state;
  std::vector<Proposal> proposals;
  struct Undo { std::vector<float> offsets, commons; float common; };
  std::vector<Undo> undoStack;
  std::vector<float> previous, previousCommonShare; float previousCommon = 0.f; bool restoring = false;
  float common = 0.f;
  double learnUntil = -1; std::vector<double> learnSum; std::vector<int> learnCount;

  void pushUndo() { Undo u; for (auto& s : state) { u.offsets.push_back(s.offsetDb); u.commons.push_back(s.commonDb); } u.common = common; undoStack.push_back(std::move(u)); if (undoStack.size() > 16) undoStack.erase(undoStack.begin()); }
  static bool signalPresent(const ChannelState& s) { return s.content != Content::Silent && s.content != Content::Noise; }
  float postLevel(size_t i) const { return state[i].slowDb + state[i].faderDb + state[i].offsetDb + state[i].commonDb; }

  // Leading channel: the highest-priority voice with signal, else the loudest highest-priority channel.
  int anchorIndex() const {
    int best = -1; float bestScore = -1e9f;
    for (size_t i = 0; i < state.size(); ++i) {
      const auto& s = state[i]; if (!signalPresent(s) || s.muted || config[i].excluded) continue;
      const auto& c = s;
      const bool leadVoice = c.role == leadVocal || c.role == speech || s.content == Content::Speech || (s.content == Content::Singing && c.role != backingVocal);
      const float score = (leadVoice ? 1000.f : 0.f) + config[i].priority * 100.f + (s.slowDb + c.faderDb) * .1f;
      if (score > bestScore) { bestScore = score; best = (int)i; }
    }
    // Stickiness: keep the current leading channel unless another is clearly ahead (no flip-flop
    // between two singers of similar level).
    if (lastAnchor >= 0 && lastAnchor < (int)state.size() && lastAnchor != best && best >= 0) {
      const auto& s = state[(size_t)lastAnchor]; const auto& c = s;
      if (signalPresent(s) && !c.muted && !config[(size_t)lastAnchor].excluded) {
        const bool leadVoice = c.role == leadVocal || c.role == speech || s.content == Content::Speech || (s.content == Content::Singing && c.role != backingVocal);
        const float score = (leadVoice ? 1000.f : 0.f) + config[(size_t)lastAnchor].priority * 100.f + (s.slowDb + c.faderDb) * .1f;
        if (bestScore - score < 1.f) best = lastAnchor;   // within 10 dB at the same rank
      }
    }
    return best;
  }
  mutable int lastAnchor = -1;

  // Content: silence, noise, speech, singing or instrument, with a confidence.
  void analyse(size_t i, const ChannelInput& c, double) {
    auto& s = state[i];
    s.role = c.role; s.faderDb = std::isfinite(c.faderDb) ? c.faderDb : 0.f; s.muted = c.muted || s.faderDb <= -60.f;   // a fader at off counts as muted: never raised
    const float level = std::isfinite(c.levelDb) ? std::clamp(c.levelDb, -120.f, 6.f) : -120.f;
    s.history[(size_t)s.historyWrite] = level; s.historyWrite = (s.historyWrite + 1) % (int)s.history.size(); s.historyCount = std::min(s.historyCount + 1, (int)s.history.size());
    // Slow level: mean energy of the active part of the window (transients barely move it).
    double e = 0; int n = 0; float hi = -120.f, lo = 6.f;
    for (int k = 0; k < s.historyCount; ++k) { const float v = s.history[(size_t)k]; hi = std::max(hi, v); lo = std::min(lo, v); if (v > -70.f) { e += std::pow(10.0, v / 10.0); ++n; } }
    const float active = n > 0 ? (float)(10.0 * std::log10(e / n)) : -120.f;
    s.slowDb = n > 0 ? active : -120.f;
    // Noise floor: follows quiet frames quickly, rises slowly.
    s.noiseFloorDb = level < s.noiseFloorDb ? s.noiseFloorDb + (level - s.noiseFloorDb) * .3f : s.noiseFloorDb + std::min(.05f, level - s.noiseFloorDb);
    // Features over the window.
    int pauses = 0, frames = 0; double mean = 0, var = 0;
    for (int k = 0; k < s.historyCount; ++k) { const float v = s.history[(size_t)k]; ++frames; mean += v; if (v < hi - 15.f) ++pauses; }
    mean /= std::max(1, frames);
    for (int k = 0; k < s.historyCount; ++k) { const double d = s.history[(size_t)k] - mean; var += d * d; }
    const float spread = (float)std::sqrt(var / std::max(1, frames)), pauseRatio = (float)pauses / std::max(1, frames), snr = s.slowDb - s.noiseFloorDb;
    const auto& k = config[i];
    if (s.muted || hi < -65.f || n * 4 < s.historyCount) { s.content = Content::Silent; s.confidence = 1.f; s.needsClassification = false; return; }
    if ((s.slowDb < -45.f && snr < 6.f && spread < 1.5f && hi - lo < 6.f) || (s.slowDb < -40.f && spread < 1.f && hi - lo < 3.f && k.classification == Content::Unknown)) { /* steady and low: hiss or hum */ s.content = Content::Noise; s.confidence = std::clamp((6.f - snr) / 6.f, .5f, 1.f); s.needsClassification = false; return; }
    if (k.classification != Content::Unknown) { s.content = k.classification; s.confidence = 1.f; s.needsClassification = false; return; }
    // Voice evidence from the spectrum (300 Hz - 4 kHz share) when available.
    float voiceShare = -1.f; float total = 0.f; for (float b : c.spectrum) total += b;
    if (total > 1e-20f) voiceShare = (c.spectrum[2] + c.spectrum[3] + c.spectrum[4] + c.spectrum[5]) / total;
    const bool roleVoice = voiceRole(c.role), roleInstrument = c.role == drums || c.role == bass || c.role == keys;
    // Speech: syllabic level changes with gaps; singing: sustained with smaller gaps.
    const float speechScore = std::clamp((pauseRatio - .15f) / .25f, 0.f, 1.f) * .6f + std::clamp((spread - 4.f) / 6.f, 0.f, 1.f) * .4f;
    if (roleInstrument) { s.content = Content::Instrument; s.confidence = .9f; s.needsClassification = false; return; }
    if (roleVoice) {
      const bool sp = c.role == speech ? speechScore > .25f : speechScore > .55f;
      s.content = sp ? Content::Speech : Content::Singing;
      s.confidence = std::clamp(.6f + std::abs(speechScore - (c.role == speech ? .25f : .55f)), .6f, 1.f);
      if (s.historyCount < 20) s.confidence = std::min(s.confidence, .6f);
      s.needsClassification = false; return;
    }
    // General role: decide only with clear evidence, otherwise ask the operator.
    if (voiceShare >= 0 && voiceShare > .7f && speechScore > .6f) { s.content = Content::Speech; s.confidence = std::min(1.f, .5f + speechScore * .5f); }
    else if (voiceShare >= 0 && voiceShare < .35f) { s.content = Content::Instrument; s.confidence = std::min(1.f, .6f + (.35f - voiceShare)); }
    else { s.content = Content::Unknown; s.confidence = voiceShare < 0 ? .3f : .45f; }
    s.needsClassification = s.confidence < .6f || s.content == Content::Unknown;
    if (s.content == Content::Unknown) s.content = Content::Instrument;   // treated cautiously as an instrument until classified
  }

  void learnTick(double now) {
    if (learnSum.size() != state.size()) { learnSum.assign(state.size(), 0.0); learnCount.assign(state.size(), 0); }
    const int anchor = anchorIndex();
    if (anchor >= 0) for (size_t i = 0; i < state.size(); ++i) if (signalPresent(state[i])) { learnSum[i] += postLevel(i) - postLevel((size_t)anchor); ++learnCount[i]; }
    if (now < learnUntil) return;
    for (size_t i = 0; i < state.size(); ++i) if (learnCount[i] > 0) { config[i].hasReference = true; config[i].referenceDb = (float)(learnSum[i] / learnCount[i]); }
    learnUntil = -1;
  }

  // Common offset keeps the output near the target loudness (slow, bounded); protection lowers it.
  void updateCommon(const MixInput& mix, double dt, bool protect, bool over = false) {
    if (restoring) {
      bool done = true;
      for (size_t i = 0; i < state.size(); ++i) { const float to = i < previous.size() ? previous[i] : 0.f; auto& s = state[i]; const float step = (float)(settings.speed() * dt); s.offsetDb += std::clamp(to - s.offsetDb, -step, step); const float toC = i < previousCommonShare.size() ? previousCommonShare[i] : 0.f; s.commonDb += std::clamp(toC - s.commonDb, -step, step); done = done && std::abs(to - s.offsetDb) < 1e-3f && std::abs(toC - s.commonDb) < 1e-3f; }
      const float d = std::clamp(previousCommon - common, -(float)(settings.speed() * dt), (float)(settings.speed() * dt)); common += d; done = done && std::abs(previousCommon - common) < 1e-3f;
      if (done) restoring = false;
      return;
    }
    if (over && common > -settings.maxMove()) { common = std::max(-settings.maxMove(), common - (float)(.5 * dt)); return; }   // over the ceiling: the shared offset eases down too
    if (!settings.maintainLoudness || settings.mode != Mode::Live || mix.shortLufs < -60.f) return;
    const float error = settings.targetLufs - mix.shortLufs;
    if (std::abs(error) < 1.f) return;
    float rate = .3f * (float)dt;
    if (error > 0 && protect) return;
    common = std::clamp(common + std::clamp(error, -rate, rate), -settings.maxMove(), std::min(settings.maxMove(), 6.f));
  }

  // Bounded, rate-limited move with dwell after a direction change (no hunting).
  bool slew(ChannelState& s, float want, double dt, double now, bool force = false) {
    const float gap = want - s.offsetDb;
    if (!force && std::abs(gap) < settings.deadband() * .5f && s.owner != Owner::Excluded && s.owner != Owner::Engineer) { s.moving = false; return false; }
    if (std::abs(gap) < 1e-3f) { s.moving = false; return false; }
    const int dir = gap > 0 ? 1 : -1;
    if (!force && s.lastDirection != 0 && dir != s.lastDirection) { if (now - s.lastReverse < 3.0) return false; s.lastReverse = now; }
    s.lastDirection = dir; s.moving = true;
    const float speed = settings.rateLimitDbPerSecond > 0.f ? std::min(settings.speed(), settings.rateLimitDbPerSecond) : settings.speed();
    const float up = speed * .5f, down = speed;   // rises are slower than cuts
    const float stepMax = (float)((dir > 0 ? up : down) * dt);
    s.offsetDb += std::clamp(gap, -stepMax, stepMax);
    return true;
  }

  std::string describe(const ChannelInput& c, const ChannelState& s, float error, bool anchor, bool voiceLeads, bool reference) const {
    char b[160];
    if (anchor) return "Leading channel: the reference for the balance";
    if (std::abs(error) < settings.deadband()) return "Within the balance window";
    std::snprintf(b, sizeof b, "%s %.1f dB %s its %s target%s", contentName(s.content), std::abs(error), error > 0 ? "below" : "above",
                  reference ? "learned" : "profile", voiceLeads && !voiceRole(c.role) ? " (voice leading)" : "");
    return b;
  }
  std::string summary(const MixInput& mix) const {
    int ai = 0, asks = 0; float conf = 0; int n = 0;
    for (auto& s : state) { ai += s.owner == Owner::AI; asks += s.needsClassification; if (signalPresent(s)) { conf += s.confidence; ++n; } }
    char b[200];
    std::snprintf(b, sizeof b, "%s - %d AI channels, confidence %.0f%%%s%s", modeName(settings.mode), ai, n ? conf / n * 100.f : 0.f,
                  asks ? ", classification needed" : "", learnUntil > 0 ? ", learning" : "");
    (void)mix; return b;
  }
  static std::string escape(const std::string& s) { std::string o; for (char ch : s) o += ch == '\n' ? ' ' : ch; return o; }
  static std::string unescape(const std::string& s) { return s; }
};

}  // namespace pulse::aimix
