#pragma once
// Phase 5 professional AI mixing (AI-P5-01): analysis, recommendations, operating modes, profiles,
// reference-track analysis and mix quality assessment. Standard library only, message thread or
// offline only (never the audio callback); unit-tested in tests/dsp.cpp.
//
// What this layer adds on top of the verified AI Auto Mix engine (AutoMixEngine.h) and the AI
// Engineer rules (MixAnalysis.h):
//  - source recognition (speech, singing, drums, bass, keys, guitar) with a confidence;
//  - gain staging (input trim) targets per source;
//  - pairwise frequency masking / competing-frequency detection;
//  - EQ, compression, de-essing and gate recommendations, each bounded and explained;
//  - a vocal clarity index (band-importance weighted voice-to-accompaniment ratio);
//  - clipping, excessive-noise and inconsistent-level detection;
//  - genre and worship-service profiles (balance, tonal target, loudness);
//  - reference-track analysis (BS.1770 loudness, loudness range, crest, tonal balance);
//  - a real-time mix quality score;
//  - four operating modes (Manual, Assisted, Autonomous, Hybrid) with their rules;
//  - a processing journal for undo, bypass and restore of every processing change.
// The level riding itself stays in AutoMixEngine (offsets, ownership, limits, slew); this layer
// decides what that engine may do and what processing it may suggest or apply.
//
// All thresholds are heuristics chosen for live worship and speech mixing. None of them is a
// trained model, and the clarity index is not a calibrated ANSI S3.5 SII.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "ChannelSpectrum.h"

namespace pulse::promix {

constexpr int bandCount = spectrum::bandCount;   // 9 bands, edges in ChannelSpectrum.h
using Bands = std::array<float, bandCount>;
inline const Bands& bandCentres() { static const Bands c{40.f, 113.f, 224.f, 446.f, 889.f, 1768.f, 3536.f, 7071.f, 14142.f}; return c; }
inline float powerDb(float p) { return 10.f * std::log10(std::max(1e-12f, p)); }
inline float dbToPower(float db) { return std::pow(10.f, db / 10.f); }
inline float roundHalf(float v) { return std::round(v * 2.f) / 2.f; }
inline std::string fmt(const char* f, double v) { char b[256]; std::snprintf(b, sizeof b, f, v); return b; }

// ---------------------------------------------------------------------------------------------
// Operating modes
enum class OpMode : int { Manual = 0, Assisted = 1, Autonomous = 2, Hybrid = 3 };
constexpr int opModeCount = 4;
inline const char* opModeName(OpMode m) {
  switch (m) { case OpMode::Assisted: return "Assisted"; case OpMode::Autonomous: return "Autonomous"; case OpMode::Hybrid: return "Hybrid"; default: return "Manual"; }
}
inline const char* opModeDescription(OpMode m) {
  switch (m) {
    case OpMode::Assisted: return "The AI proposes; nothing changes until you approve each proposal";
    case OpMode::Autonomous: return "The AI adjusts levels (and, if allowed, processing) within your limits";
    case OpMode::Hybrid: return "The AI manages only the channels you hand to it; you control the rest";
    default: return "Analysis and recommendations only; the AI changes nothing";
  }
}
struct ModeRules {
  bool approvedApply = false;   // the operator may approve individual proposals
  bool automatic = false;       // the AI may move levels by itself (AutoMixEngine Live / Learn and balance)
  bool managedSubset = false;   // only channels handed to the AI are managed
};
inline ModeRules rules(OpMode m) {
  switch (m) {
    case OpMode::Assisted: return {true, false, false};
    case OpMode::Autonomous: return {true, true, false};
    case OpMode::Hybrid: return {true, true, true};
    default: return {false, false, false};
  }
}

// Operator-defined limits (per mix).
struct Limits {
  // Defaults are no tighter than the AI Mix engine's own limits (12 dB, 6 dB/s), so the verified
  // behaviour is unchanged until the operator lowers them.
  float maxGainChangeDb = 12.f;    // largest AI level offset either way (caps AutoMixEngine balance + ducking)
  float maxGainRateDbPerSec = 6.f; // fastest AI level movement
  float maxTrimStepDb = 3.f;       // largest single gain-staging (trim) change
  float maxEqChangeDb = 3.f;       // largest EQ cut or boost the AI may set
  bool allowProcessing = false;    // Autonomous may apply processing (never on channels that also feed Broadcast)
  void sanitise() {
    auto fin = [](float v, float lo, float hi, float d) { return std::isfinite(v) ? std::clamp(v, lo, hi) : d; };
    maxGainChangeDb = fin(maxGainChangeDb, .5f, 12.f, 12.f); maxGainRateDbPerSec = fin(maxGainRateDbPerSec, .1f, 6.f, 6.f);
    maxTrimStepDb = fin(maxTrimStepDb, .5f, 12.f, 3.f); maxEqChangeDb = fin(maxEqChangeDb, .5f, 6.f, 3.f);
  }
};

// ---------------------------------------------------------------------------------------------
// Profiles: genre and worship-service mixing targets.
struct Profile {
  const char* name;
  int balanceProfile;      // AutoMixEngine profile (0 Worship band, 1 Speech and sermon, 2 Choir, 3 Concert)
  float mainLufs, broadcastLufs;
  Bands tonal;             // target band levels of the whole mix (dB, relative; only the shape matters)
  float clarityTarget;     // vocal clarity index the mix should reach while a voice leads (0..1)
  float plrLowDb, plrHighDb;   // acceptable peak-to-loudness ratio of the mix
  float voiceCompRatio;    // compression suggested for inconsistent voices
};
inline const std::vector<Profile>& profiles() {
  static const std::vector<Profile> p{
    {"Contemporary worship", 0, -16.f, -16.f, {-3.f, 0.f, -1.f, -3.f, -4.f, -6.f, -8.f, -11.f, -17.f}, .62f, 8.f, 16.f, 3.f},
    {"Traditional hymns and organ", 2, -18.f, -18.f, {-8.f, -3.f, -1.f, -1.f, -2.f, -5.f, -8.f, -12.f, -19.f}, .55f, 9.f, 18.f, 2.f},
    {"Gospel", 3, -15.f, -16.f, {-2.f, 0.f, -1.f, -3.f, -4.f, -5.f, -7.f, -10.f, -16.f}, .60f, 8.f, 15.f, 3.f},
    {"Acoustic worship", 0, -18.f, -17.f, {-10.f, -4.f, -2.f, -2.f, -3.f, -5.f, -7.f, -10.f, -16.f}, .65f, 9.f, 18.f, 2.5f},
    {"Choir and orchestra", 2, -20.f, -18.f, {-10.f, -4.f, -2.f, -1.f, -2.f, -4.f, -7.f, -11.f, -18.f}, .55f, 10.f, 20.f, 2.f},
    {"Speech and sermon", 1, -20.f, -18.f, {-24.f, -12.f, -5.f, -2.f, 0.f, -1.f, -4.f, -10.f, -20.f}, .75f, 9.f, 18.f, 3.f},
    {"Prayer and communion", 1, -22.f, -19.f, {-16.f, -8.f, -4.f, -2.f, -1.f, -2.f, -5.f, -10.f, -19.f}, .72f, 9.f, 20.f, 2.5f},
    {"Rock and pop concert", 3, -14.f, -14.f, {-1.f, 0.f, -2.f, -4.f, -4.f, -5.f, -7.f, -9.f, -15.f}, .55f, 7.f, 13.f, 3.5f}};
  return p;
}
inline const Profile& profile(int i) { return profiles()[(size_t)std::clamp(i, 0, (int)profiles().size() - 1)]; }

// ---------------------------------------------------------------------------------------------
// Source recognition
enum class Source : int { Unknown = 0, Speech, Vocal, Drums, Bass, Keys, Guitar, Instrument };
inline const char* sourceName(Source s) {
  switch (s) { case Source::Speech: return "Speech"; case Source::Vocal: return "Vocal"; case Source::Drums: return "Drums"; case Source::Bass: return "Bass";
    case Source::Keys: return "Keys"; case Source::Guitar: return "Guitar"; case Source::Instrument: return "Instrument"; default: return "Unknown"; }
}
inline bool isVoice(Source s) { return s == Source::Speech || s == Source::Vocal; }
// Mixer roles (same ids as the strip's role selector).
enum Role : int { general = 1, leadVocal = 2, speechRole = 3, backingVocal = 4, drumsRole = 5, bassRole = 6, keysGuitar = 7 };

// Measurements of one channel over the last seconds (from the meters, and the FFT when available).
struct Features {
  Bands power{};              // band power (linear); coarse estimates when !fine
  bool fine = false;          // true: FFT bands; false: spread from the engine's three bands
  float peakDb = -120.f;      // highest input peak in the window (pre-fader, dBFS)
  float rmsDb = -120.f;       // mean input level of the active part of the window (dBFS)
  float spreadDb = 0.f;       // standard deviation of the active level (consistency)
  float pauseRatio = 0.f;     // share of the window more than 15 dB under the top (syllabic gaps)
  float noiseFloorDb = -120.f;
  int clipCount = 0;          // ticks in the window with input peaks at or above -0.3 dBFS
  int role = general;
  float faderDb = 0.f;        // effective fader (fader x DCA x AI) in dB
  bool muted = false;
  float measuredCrestDb = -1.f; // sample peak over RMS of FFT capture blocks (-1 = not measured)
  bool active() const { return !muted && peakDb > -50.f && rmsDb > -65.f; }
  // Crest factor: measured on sample blocks when available, else estimated from the meter window.
  float crestDb() const { return measuredCrestDb >= 0.f ? measuredCrestDb : peakDb - rmsDb; }
  float total() const { float t = 0; for (float p : power) t += p; return t; }
  float share(int a, int b) const { const float t = total(); if (t <= 1e-20f) return 0.f; float s = 0; for (int k = std::max(0, a); k <= std::min(bandCount - 1, b); ++k) s += power[(size_t)k]; return s / t; }
};
// Spreads the engine's three bands (<250 Hz, 250 Hz-2 kHz, >2 kHz) over the nine bands.
inline Bands fromThreeBands(float low, float mid, float high) {
  Bands b{};
  const float l = std::max(0.f, low) / 3.f, m = std::max(0.f, mid) / 3.f, h = std::max(0.f, high) / 3.f;
  b[0] = l; b[1] = l; b[2] = l; b[3] = m; b[4] = m; b[5] = m; b[6] = h; b[7] = h; b[8] = h;
  return b;
}

// Keeps the slow statistics of one channel (call at the control rate, about 15 Hz).
class Tracker {
 public:
  static constexpr int window = 150;   // 10 s at 15 Hz
  // `blockCrestDb`: sample peak over RMS of a captured block (FFT capture), or negative when none.
  void push(float peakDb, const Bands& power, bool fine, float blockCrestDb = -1.f) {
    if (std::isfinite(blockCrestDb) && blockCrestDb >= 0.f) { crest = crestCount ? crest + .2f * (std::min(blockCrestDb, 40.f) - crest) : std::min(blockCrestDb, 40.f); ++crestCount; }
    if (!std::isfinite(peakDb)) peakDb = -120.f;
    peakDb = std::clamp(peakDb, -120.f, 12.f);
    peaks[(size_t)write] = peakDb; write = (write + 1) % window; count = std::min(count + 1, window);
    const float a = fine ? .25f : .1f;
    for (int b = 0; b < bandCount; ++b) { const float p = std::isfinite(power[(size_t)b]) ? std::max(0.f, power[(size_t)b]) : 0.f; smooth[(size_t)b] += a * (p - smooth[(size_t)b]); }
    if (fine) lastFine = 0; else ++lastFine;
  }
  Features features(int role, float faderDb, bool muted) const {
    Features f; f.role = role; f.faderDb = faderDb; f.muted = muted; f.power = smooth; f.fine = lastFine < window; f.measuredCrestDb = crestCount ? crest : -1.f;
    if (count == 0) return f;
    float hi = -120.f; double e = 0; int n = 0;
    for (int k = 0; k < count; ++k) { const float v = peaks[(size_t)k]; hi = std::max(hi, v); if (v >= -.3f) ++f.clipCount; }
    for (int k = 0; k < count; ++k) { const float v = peaks[(size_t)k]; if (v > hi - 30.f && v > -70.f) { e += std::pow(10.0, (v - 3.f) / 10.0); ++n; } }
    f.peakDb = hi; f.rmsDb = n ? (float)(10.0 * std::log10(e / n)) : -120.f;
    double mean = 0, var = 0; int m = 0, pauses = 0;
    for (int k = 0; k < count; ++k) { const float v = peaks[(size_t)k]; if (v < hi - 15.f) ++pauses; if (v > hi - 30.f && v > -70.f) { mean += v; ++m; } }
    mean = m ? mean / m : 0;
    for (int k = 0; k < count; ++k) { const float v = peaks[(size_t)k]; if (v > hi - 30.f && v > -70.f) var += (v - mean) * (v - mean); }
    f.spreadDb = m > 1 ? (float)std::sqrt(var / m) : 0.f;
    f.pauseRatio = (float)pauses / (float)count;
    // Noise floor: the quietest tenth of the window, measurable only when the channel has real
    // pauses (at least 15 dB under its top); a steady source has no measurable floor.
    std::vector<float> sorted(peaks.begin(), peaks.begin() + count); std::sort(sorted.begin(), sorted.end());
    const float p10 = sorted[(size_t)(count / 10)];
    f.noiseFloorDb = count >= 30 && hi - p10 >= 15.f ? p10 - 3.f : -120.f;
    return f;
  }
  int samples() const { return count; }
  void reset() { *this = Tracker{}; }
 private:
  std::array<float, window> peaks{};
  int write = 0, count = 0, lastFine = 1 << 20;
  Bands smooth{};
  float crest = 0.f; int crestCount = 0;
};

struct Recognition { Source source = Source::Unknown; float confidence = 0.f; bool fromRole = false; std::string reason; };
inline Recognition recognise(const Features& f) {
  Recognition r;
  if (!f.active()) { r.reason = "No signal"; return r; }
  const float scale = f.fine ? 1.f : .7f;   // coarse bands give weaker evidence
  const float low = f.share(0, 2), sub = f.share(0, 0), voice = f.share(3, 6), presence = f.share(5, 6), top = f.share(6, 8), crest = f.crestDb();
  const bool syllabic = f.pauseRatio > .25f && (f.spreadDb > 4.f || f.pauseRatio > .4f);   // gaps between syllables or phrases
  // The operator's role wins; the spectrum only refines it (speech vs singing, keys vs guitar).
  switch (f.role) {
    case leadVocal: case backingVocal: r.source = syllabic && f.pauseRatio > .4f ? Source::Speech : Source::Vocal; r.confidence = .9f; r.fromRole = true; r.reason = "Mixer role"; return r;
    case speechRole: r.source = Source::Speech; r.confidence = .95f; r.fromRole = true; r.reason = "Mixer role"; return r;
    case drumsRole: r.source = Source::Drums; r.confidence = .95f; r.fromRole = true; r.reason = "Mixer role"; return r;
    case bassRole: r.source = Source::Bass; r.confidence = .95f; r.fromRole = true; r.reason = "Mixer role"; return r;
    case keysGuitar: {
      const bool guitar = f.fine && low < .2f && presence > .25f;
      r.source = guitar ? Source::Guitar : Source::Keys; r.confidence = f.fine ? .75f : .6f; r.fromRole = true;
      r.reason = guitar ? "Keys/guitar role; little low end and strong 1.25-5 kHz: guitar" : "Keys/guitar role"; return r;
    }
    default: break;
  }
  // General role: features only.
  if (low > .65f && top < .08f && crest < 20.f) { r.source = Source::Bass; r.confidence = std::min(1.f, (.5f + (low - .65f) * 1.5f)) * scale; r.reason = fmt("%.0f%% of energy below 315 Hz", low * 100.0); }
  else if (crest > 14.f && low > .15f && top > .12f) { r.source = Source::Drums; r.confidence = std::min(1.f, .5f + (crest - 14.f) * .05f) * scale; r.reason = fmt("Crest factor %.0f dB with energy at both ends", crest); }
  else if (voice > .6f && sub < .05f && (f.spreadDb > 2.f || f.pauseRatio > .2f)) {
    r.source = syllabic ? Source::Speech : Source::Vocal;
    r.confidence = std::min(syllabic ? .9f : .75f, .45f + (voice - .6f) + (syllabic ? f.pauseRatio * .4f : .1f)) * scale;   // sustained midrange could also be a guitar
    r.reason = fmt("%.0f%% of energy at 315 Hz-5 kHz", voice * 100.0) + (syllabic ? ", syllabic gaps" : ", sustained");
  }
  else if (f.fine && low < .2f && presence > .3f && crest < 16.f) { r.source = Source::Guitar; r.confidence = .55f; r.reason = "Mid and upper-mid focus, little low end"; }
  else if (crest < 12.f && f.spreadDb < 4.f && low > .1f) { r.source = Source::Keys; r.confidence = .5f * scale; r.reason = "Sustained, broad spectrum"; }
  else { r.source = Source::Instrument; r.confidence = .35f * scale; r.reason = "No clear pattern"; }
  r.confidence = std::clamp(r.confidence, 0.f, 1.f);
  return r;
}

// ---------------------------------------------------------------------------------------------
// Recommendations
enum class Kind : int { Trim = 0, HighPass, EqBand, DeEss, Compressor, Gate, Level, Info };
inline const char* kindName(Kind k) {
  switch (k) { case Kind::Trim: return "Gain staging"; case Kind::HighPass: return "High-pass"; case Kind::EqBand: return "EQ"; case Kind::DeEss: return "De-esser";
    case Kind::Compressor: return "Compressor"; case Kind::Gate: return "Gate"; case Kind::Level: return "Level"; default: return "Note"; }
}
// Strip EQ bands (AudioEngine Channel::eqFreq defaults): 120, 1000, 6500, 60, 250, 500, 2500, 12000 Hz.
inline const std::array<float, 8>& stripEqFrequencies() { static const std::array<float, 8> f{120.f, 1000.f, 6500.f, 60.f, 250.f, 500.f, 2500.f, 12000.f}; return f; }
inline int stripBandFor(int analysisBand) {
  static const std::array<int, bandCount> map{3, 0, 4, 5, 1, 6, 6, 2, 7};   // nearest strip band to each analysis band
  return map[(size_t)std::clamp(analysisBand, 0, bandCount - 1)];
}

// Channel processing the AI may read and change (strip parameters).
struct Processing {
  float trimDb = 0.f, highPassHz = 0.f, deEssDb = -80.f, compThresholdDb = -18.f, compRatio = 1.f, gateDb = -80.f;
  std::array<float, 8> eqGainDb{};
  std::array<float, 8> eqFreqHz = stripEqFrequencies();
  bool toneBypass = false;
  // A strip EQ band the AI may use: flat, and still near its default frequency (not retuned by the operator).
  bool bandFree(int b) const { b = std::clamp(b, 0, 7); const float d = stripEqFrequencies()[(size_t)b]; return std::abs(eqGainDb[(size_t)b]) < .01f && eqFreqHz[(size_t)b] > d * .75f && eqFreqHz[(size_t)b] < d * 1.25f; }
};

struct Recommendation {
  int channel = -1;            // -1 = the mix output
  Kind kind = Kind::Info;
  int param = 0;               // strip EQ band for Kind::EqBand; compressor: 0 threshold (ratio in value2)
  float from = 0.f, to = 0.f, value2 = 0.f;
  float confidence = 0.f;
  int priority = 2;            // 0 protect, 1 clarity / tone, 2 polish, 3 information
  std::string key, title, detail;
  bool sharedWithBroadcast = false;   // the change would also reach the Broadcast mix (shared channel processing)
  bool appliable() const { return kind != Kind::Info && kind != Kind::Level && channel >= 0; }
};

struct Conflict { int a = -1, b = -1, band = 0; float severity = 0.f; int masked = -1, masker = -1; };
enum class IssueType : int { Clipping = 0, Noise, Inconsistent };
inline const char* issueName(IssueType t) { return t == IssueType::Clipping ? "Clipping" : t == IssueType::Noise ? "Excessive noise" : "Inconsistent level"; }
struct Issue { int channel = -1; IssueType type = IssueType::Clipping; float value = 0.f; std::string detail; };

struct ChannelView { std::string name; Features features; Processing processing; Recognition recognition; int priority = 3; bool sharedWithBroadcast = false; };

// Band-importance weights for intelligibility (octave-band SII importance, ANSI S3.5 Table 3, mapped
// to the nearest analysis band: 250 Hz .0617, 500 .1671, 1k .2373, 2k .2648, 4k .2142, 8k .0549).
inline const Bands& importance() { static const Bands w{0.f, 0.f, .0617f, .1671f, .2373f, .2648f, .2142f, .0549f, 0.f}; return w; }

// Vocal clarity index of one voice against everything else (post-fader): the importance-weighted
// share of bands where the voice is above the accompaniment, mapped from -15..+15 dB to 0..1.
inline float clarityIndex(const std::vector<ChannelView>& ch, int voice) {
  if (voice < 0 || voice >= (int)ch.size()) return -1.f;
  const auto& v = ch[(size_t)voice].features; if (!v.active()) return -1.f;
  double sum = 0;
  for (int b = 0; b < bandCount; ++b) {
    const float w = importance()[(size_t)b]; if (w <= 0) continue;
    const float vp = v.power[(size_t)b] * dbToPower(v.faderDb);
    float rest = 1e-12f;
    for (int i = 0; i < (int)ch.size(); ++i) if (i != voice && ch[(size_t)i].features.active()) rest += ch[(size_t)i].features.power[(size_t)b] * dbToPower(ch[(size_t)i].features.faderDb);
    const float snr = std::clamp(powerDb(vp) - powerDb(rest), -15.f, 15.f);
    sum += w * (snr + 15.f) / 30.f;
  }
  return (float)(sum / .9998);
}
inline int leadingVoice(const std::vector<ChannelView>& ch) {
  int best = -1; float bestScore = -1e9f;
  for (int i = 0; i < (int)ch.size(); ++i) {
    const auto& c = ch[(size_t)i]; if (!c.features.active() || !isVoice(c.recognition.source)) continue;
    const float score = (c.features.role == leadVocal || c.features.role == speechRole ? 100.f : 0.f) + c.priority * 10.f + c.features.rmsDb + c.features.faderDb;
    if (score > bestScore) { bestScore = score; best = i; }
  }
  return best;
}

// Pairwise competing-frequency detection on post-fader band levels (315 Hz - 10 kHz for the
// midrange, 20-160 Hz for kick/bass). A lower-priority channel masks a higher-priority one in a band
// when it is no more than 6 dB under it there (or louder) and the band carries a real part of each
// channel's energy. Severity grows from 0 (6 dB under) to 1 (6 dB over), weighted by band importance.
inline std::vector<Conflict> maskingConflicts(const std::vector<ChannelView>& ch) {
  std::vector<Conflict> out;
  auto rank = [&](int i) {   // who is protected: voices, then bass in the lows, then priority
    const auto& c = ch[(size_t)i];
    return (isVoice(c.recognition.source) ? 1000.f : 0.f) + c.priority * 10.f + (c.features.role == leadVocal || c.features.role == speechRole ? 50.f : 0.f);
  };
  for (int i = 0; i < (int)ch.size(); ++i) for (int j = i + 1; j < (int)ch.size(); ++j) {
    const auto& a = ch[(size_t)i].features; const auto& b = ch[(size_t)j].features;
    if (!a.active() || !b.active()) continue;
    const float ta = a.total(), tb = b.total(); if (ta <= 1e-20f || tb <= 1e-20f) continue;
    for (int k = 0; k < bandCount; ++k) {
      const bool lows = k <= 1, mids = k >= 3 && k <= 7; if (!lows && !mids) continue;
      if (lows && !((ch[(size_t)i].recognition.source == Source::Bass && ch[(size_t)j].recognition.source == Source::Drums) || (ch[(size_t)j].recognition.source == Source::Bass && ch[(size_t)i].recognition.source == Source::Drums))) continue;
      const float sa = a.power[(size_t)k] / ta, sb = b.power[(size_t)k] / tb;
      const float need = a.fine && b.fine ? .15f : .3f;   // coarse bands are three times wider in effect
      if (sa < need || sb < need) continue;
      const bool aWins = rank(i) >= rank(j); const int pi = aWins ? i : j, mi = aWins ? j : i;
      const auto& fp = ch[(size_t)pi].features; const auto& fm = ch[(size_t)mi].features;
      const float lp = powerDb(fp.power[(size_t)k]) + fp.faderDb, lm = powerDb(fm.power[(size_t)k]) + fm.faderDb;
      if (lm < lp - 6.f) continue;   // the protected channel is clearly ahead in this band
      Conflict c; c.a = i; c.b = j; c.band = k; c.masked = pi; c.masker = mi;
      const float closeness = std::clamp((lm - lp + 6.f) / 12.f, 0.f, 1.f);   // 0 at 6 dB under, 1 at 6 dB over
      c.severity = std::clamp(closeness * (lows ? .6f : std::max(.2f, importance()[(size_t)k] * 4.f)) * std::min(1.f, std::min(sa, sb) * 4.f), 0.f, 1.f);
      out.push_back(c);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Conflict& x, const Conflict& y) { return x.severity > y.severity; });
  return out;
}

inline std::vector<Issue> detectIssues(const std::vector<ChannelView>& ch) {
  std::vector<Issue> out;
  for (int i = 0; i < (int)ch.size(); ++i) {
    const auto& f = ch[(size_t)i].features; if (f.muted) continue;
    if (f.clipCount > 0) out.push_back({i, IssueType::Clipping, f.peakDb, fmt("%d clipped meter frames in 10 s", f.clipCount) + fmt(", peak %.1f dBFS", f.peakDb)});
    if (!f.active()) continue;
    const float snr = f.rmsDb - f.noiseFloorDb;
    if (f.noiseFloorDb > -50.f || snr < 20.f) out.push_back({i, IssueType::Noise, f.noiseFloorDb, fmt("Noise floor %.0f dBFS", f.noiseFloorDb) + fmt(", %.0f dB under the signal", snr)});
    const Source s = ch[(size_t)i].recognition.source;
    const float limit = s == Source::Speech ? 8.f : s == Source::Drums ? 10.f : 6.f;   // speech and drums move more by nature
    if (f.spreadDb > limit) out.push_back({i, IssueType::Inconsistent, f.spreadDb, fmt("Level varies %.1f dB (standard deviation)", f.spreadDb)});
  }
  return out;
}

struct Analysis {
  std::vector<Recommendation> recommendations;
  std::vector<Conflict> conflicts;
  std::vector<Issue> issues;
  int voice = -1; float clarity = -1.f;
};

// Builds recommendations for one mix. Pure: same inputs, same output.
inline Analysis analyse(std::vector<ChannelView>& ch, int profileIndex, const Limits& limitsIn) {
  Analysis a; Limits lim = limitsIn; lim.sanitise(); const auto& prof = profile(profileIndex);
  for (auto& c : ch) c.recognition = recognise(c.features);
  a.conflicts = maskingConflicts(ch); a.issues = detectIssues(ch);
  a.voice = leadingVoice(ch); a.clarity = clarityIndex(ch, a.voice);
  auto add = [&](Recommendation r) { r.sharedWithBroadcast = r.channel >= 0 && r.channel < (int)ch.size() && ch[(size_t)r.channel].sharedWithBroadcast; a.recommendations.push_back(std::move(r)); };
  for (int i = 0; i < (int)ch.size(); ++i) {
    const auto& c = ch[(size_t)i]; const auto& f = c.features; const auto& p = c.processing; const auto src = c.recognition.source;
    const std::string id = std::to_string(i) + ":", nm = c.name.empty() ? "CH " + std::to_string(i + 1) : c.name;
    if (f.muted || f.peakDb <= -50.f) continue;
    const float conf = c.recognition.confidence;
    // Gain staging: input peaks per source, with clipping first.
    const float targetPeak = src == Source::Drums ? -8.f : src == Source::Bass ? -12.f : isVoice(src) ? -12.f : -14.f;
    const float snr = f.rmsDb - f.noiseFloorDb;
    if (f.peakDb > -3.f || f.clipCount > 0) {
      const float to = std::clamp(roundHalf(p.trimDb + std::max(-lim.maxTrimStepDb, targetPeak - f.peakDb)), -24.f, 24.f);
      if (to < p.trimDb - .25f) add({i, Kind::Trim, 0, p.trimDb, to, 0.f, 1.f, 0, id + "trim", nm + ": input too hot", fmt("Peak %.1f dBFS", f.peakDb) + (f.clipCount ? fmt(" (%d clipped frames)", f.clipCount) : std::string()) + fmt(". Lower trim to %.1f dB.", to)});
    } else if (f.peakDb < targetPeak - 10.f && snr > 15.f && f.spreadDb > 1.f) {   // a dead-steady low channel is more likely hum or hiss: not raised
      const float to = std::clamp(roundHalf(p.trimDb + std::min(lim.maxTrimStepDb, targetPeak - f.peakDb)), -24.f, 24.f);
      if (to > p.trimDb + .25f) add({i, Kind::Trim, 0, p.trimDb, to, 0.f, std::max(.5f, conf), 2, id + "trim", nm + ": input low", fmt("Peak %.1f dBFS", f.peakDb) + fmt(", target about %.0f dBFS for ", targetPeak) + sourceName(src) + fmt(". Raise trim to %.1f dB (or the preamp).", to)});
    }
    if (p.toneBypass) continue;
    const float lowShare = f.share(0, 1), sub = f.share(0, 0);
    // High-pass by source.
    if (p.highPassHz < 60.f && (isVoice(src) || src == Source::Keys || src == Source::Guitar) && (f.fine ? (lowShare > .2f || sub > .08f) : f.share(0, 2) > .45f)) {
      const float hz = src == Source::Speech ? 120.f : src == Source::Vocal ? 100.f : src == Source::Guitar ? 90.f : 60.f;
      add({i, Kind::HighPass, 0, p.highPassHz, hz, 0.f, conf, 1, id + "hpf", nm + ": low-end build-up", fmt("%.0f%% of energy below 160 Hz", lowShare * 100.0) + fmt(". High-pass at %.0f Hz.", hz)});
    }
    // Mud (315-630 Hz) on voices, keys and guitar, against the profile's tonal shape.
    if (f.fine && (isVoice(src) || src == Source::Keys || src == Source::Guitar) && p.bandFree(5)) {
      const float mud = f.share(3, 3), ref = f.share(4, 5) + 1e-6f;
      if (mud > .3f && mud / ref > 1.2f) { const float cut = -std::min(lim.maxEqChangeDb, 2.f); add({i, Kind::EqBand, 5, p.eqGainDb[5], cut, 0.f, conf * .8f, 2, id + "mud", nm + ": boxy low-mids", fmt("%.0f%% of energy at 315-630 Hz", mud * 100.0) + fmt(". Cut %.1f dB at 500 Hz.", cut)}); }
    }
    // Voice presence for clarity (2.5 kHz), only when not sibilant and the mix lacks clarity.
    if (isVoice(src) && i == a.voice && a.clarity >= 0 && a.clarity < prof.clarityTarget && p.bandFree(6) && f.share(7, 7) < .15f && (f.fine ? f.share(5, 6) < .5f : f.share(6, 8) < .4f)) {
      const float boost = std::min(lim.maxEqChangeDb, 1.5f);
      add({i, Kind::EqBand, 6, p.eqGainDb[6], boost, 0.f, conf * .7f, 1, id + "presence", nm + ": add presence for clarity", fmt("Clarity index %.2f", a.clarity) + fmt(" (profile target %.2f)", prof.clarityTarget) + fmt(". Boost %.1f dB at 2.5 kHz.", boost)});
    }
    // De-esser.
    const float sib = f.share(7, 7);
    if (isVoice(src) && (f.fine ? sib > .2f : f.share(6, 8) > .45f)) {
      if (p.deEssDb <= -79.f) add({i, Kind::DeEss, 0, p.deEssDb, -30.f, 0.f, conf * (f.fine ? 1.f : .7f), 1, id + "deess", nm + ": sibilance", fmt("%.0f%% of energy at 5-10 kHz", sib * 100.0) + ". Enable the de-esser at -30 dB."});
      else if (f.fine && sib > .3f && p.deEssDb > -40.f) { const float to = std::max(-40.f, p.deEssDb - 4.f); add({i, Kind::DeEss, 0, p.deEssDb, to, 0.f, conf * .8f, 1, id + "deess", nm + ": still sibilant", fmt("%.0f%% of energy at 5-10 kHz with the de-esser on", sib * 100.0) + fmt(". Lower its threshold to %.0f dB.", to)}); }
    }
    // Compression for inconsistent levels (voices and bass; drums are left to the operator).
    const float spreadLimit = src == Source::Speech ? 8.f : 6.f;
    if ((isVoice(src) || src == Source::Bass) && f.spreadDb > spreadLimit && p.compRatio <= 1.5f) {
      const float ratio = src == Source::Bass ? 4.f : prof.voiceCompRatio, th = std::clamp(std::round(f.rmsDb + 2.f), -40.f, -6.f);
      add({i, Kind::Compressor, 0, p.compThresholdDb, th, ratio, conf * .8f, 1, id + "comp", nm + ": inconsistent level", fmt("Level varies %.1f dB", f.spreadDb) + fmt(". Compress %.1f:1", ratio) + fmt(" from %.0f dB.", th)});
    }
    // Gate / expander for noisy voice channels with pauses.
    if (isVoice(src) && p.gateDb <= -79.f && f.noiseFloorDb > -55.f && f.pauseRatio > .2f && snr > 12.f) {
      const float th = std::round(f.noiseFloorDb + 6.f);
      add({i, Kind::Gate, 0, p.gateDb, th, 0.f, conf * .7f, 2, id + "gate", nm + ": noise between phrases", fmt("Noise floor %.0f dBFS", f.noiseFloorDb) + fmt(". Gate at %.0f dB.", th)});
    }
  }
  // Masking: one cut per masker (the strongest conflict), on an unused strip EQ band.
  std::vector<bool> cut(ch.size(), false);
  for (const auto& c : a.conflicts) {
    if (c.masker < 0 || cut[(size_t)c.masker] || c.severity < .15f) continue;
    const auto& m = ch[(size_t)c.masker]; if (m.processing.toneBypass || (isVoice(m.recognition.source) && !isVoice(ch[(size_t)c.masked].recognition.source))) continue;
    const int sb = stripBandFor(c.band); if (!m.processing.bandFree(sb)) continue;
    const float depth = -std::min(lim.maxEqChangeDb, roundHalf(1.f + c.severity * 2.f));
    cut[(size_t)c.masker] = true;
    const std::string mn = m.name.empty() ? "CH " + std::to_string(c.masker + 1) : m.name, vn = ch[(size_t)c.masked].name.empty() ? "CH " + std::to_string(c.masked + 1) : ch[(size_t)c.masked].name;
    Recommendation r{c.masker, Kind::EqBand, sb, m.processing.eqGainDb[(size_t)sb], depth, 0.f, std::min(m.recognition.confidence, ch[(size_t)c.masked].recognition.confidence) * .8f, 1,
      std::to_string(c.masker) + ":mask", mn + ": competing with " + vn,
      std::string("Both strong at ") + spectrum::bandName(c.band) + fmt(" (severity %.2f)", c.severity) + fmt(". Cut %.1f dB", depth) + fmt(" at %.0f Hz on ", stripEqFrequencies()[(size_t)sb]) + mn + "."};
    add(r);
  }
  std::stable_sort(a.recommendations.begin(), a.recommendations.end(), [](const Recommendation& x, const Recommendation& y) { return x.priority != y.priority ? x.priority < y.priority : x.channel < y.channel; });
  return a;
}

// ---------------------------------------------------------------------------------------------
// Loudness (ITU-R BS.1770-4 K-weighting and gating; EBU Tech 3342 loudness range).
constexpr double kPi = 3.14159265358979323846;
class KWeighting {
 public:
  explicit KWeighting(double rate) {
    // Pre-filter (high shelf) and RLB high-pass, coefficients for any sample rate (BS.1770 / libebur128 design).
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = .7071752369554196;
    double K = std::tan(kPi * f0 / rate), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, .4996667741545416), a0 = 1.0 + K / Q + K * K;
    pb = {(Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0}; pa = {1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
    const double f1 = 38.13547087602444, Q1 = .5003270373238773; K = std::tan(kPi * f1 / rate);
    hb = {1.0, -2.0, 1.0}; hpa = {1.0, 2.0 * (K * K - 1.0) / (1.0 + K / Q1 + K * K), (1.0 - K / Q1 + K * K) / (1.0 + K / Q1 + K * K)};
  }
  double process(double x) {
    const double y1 = pb[0] * x + pz1; pz1 = pb[1] * x - pa[1] * y1 + pz2; pz2 = pb[2] * x - pa[2] * y1;
    const double y2 = hb[0] * y1 + hz1; hz1 = hb[1] * y1 - hpa[1] * y2 + hz2; hz2 = hb[2] * y1 - hpa[2] * y2;
    return y2;
  }
 private:
  std::array<double, 3> pb{}, pa{}, hb{}, hpa{}; double pz1 = 0, pz2 = 0, hz1 = 0, hz2 = 0;
};
struct LoudnessResult { float integratedLufs = -100.f, lraLu = 0.f, maxShortTermLufs = -100.f; };
// Stereo (or mono when right is null) programme loudness.
inline LoudnessResult measureLoudness(const float* left, const float* right, size_t n, double rate) {
  LoudnessResult r; if (!left || n == 0 || !(rate >= 8000.0)) return r;
  KWeighting kl(rate), kr(rate);
  const size_t hop = (size_t)std::max(1.0, std::round(rate * .1));   // 100 ms
  std::vector<double> hops; double acc = 0; size_t k = 0;
  for (size_t i = 0; i < n; ++i) {
    const double xl = kl.process(std::isfinite(left[i]) ? left[i] : 0.f), xr = right ? kr.process(std::isfinite(right[i]) ? right[i] : 0.f) : 0.0;
    acc += xl * xl + xr * xr;
    if (++k == hop) { hops.push_back(acc / (double)hop); acc = 0; k = 0; }
  }
  auto lufs = [](double ms) { return ms > 1e-15 ? -.691 + 10.0 * std::log10(ms) : -200.0; };
  std::vector<double> blocks, shorts;   // 400 ms momentary blocks (75 % overlap) and 3 s short-term blocks
  for (size_t i = 3; i < hops.size(); ++i) blocks.push_back((hops[i] + hops[i - 1] + hops[i - 2] + hops[i - 3]) / 4.0);
  for (size_t i = 29; i < hops.size(); i += 1) { double s = 0; for (size_t j = i - 29; j <= i; ++j) s += hops[j]; shorts.push_back(s / 30.0); }
  double sum = 0; int cnt = 0;
  for (double b : blocks) if (lufs(b) > -70.0) { sum += b; ++cnt; }
  if (cnt) {
    const double gate = lufs(sum / cnt) - 10.0; double s2 = 0; int c2 = 0;
    for (double b : blocks) if (lufs(b) > -70.0 && lufs(b) > gate) { s2 += b; ++c2; }
    if (c2) r.integratedLufs = (float)lufs(s2 / c2);
  }
  std::vector<double> st; double ss = 0; int sc = 0;
  for (double b : shorts) { r.maxShortTermLufs = std::max(r.maxShortTermLufs, (float)lufs(b)); if (lufs(b) > -70.0) { ss += b; ++sc; } }
  if (sc) {
    const double gate = lufs(ss / sc) - 20.0;
    for (double b : shorts) if (lufs(b) > -70.0 && lufs(b) > gate) st.push_back(lufs(b));
    if (st.size() >= 2) { std::sort(st.begin(), st.end()); auto pct = [&](double q) { return st[(size_t)std::clamp((int)std::lround(q * (double)(st.size() - 1)), 0, (int)st.size() - 1)]; }; r.lraLu = (float)(pct(.95) - pct(.10)); }
  }
  return r;
}

// ---------------------------------------------------------------------------------------------
// Reference-track analysis and comparison
struct Reference {
  bool valid = false; std::string error;
  float integratedLufs = -100.f, lraLu = 0.f, samplePeakDb = -120.f, plrDb = 0.f, crestDb = 0.f;
  Bands tonal{};   // band level relative to the mean of bands 1..7 (dB)
  int clippedSamples = 0;
  double seconds = 0;
};
inline Bands normaliseTonal(const Bands& power) {
  Bands t{}; double mean = 0; for (int b = 1; b <= 7; ++b) mean += powerDb(power[(size_t)b]); mean /= 7.0;
  for (int b = 0; b < bandCount; ++b) t[(size_t)b] = powerDb(power[(size_t)b]) - (float)mean;
  return t;
}
inline Reference analyseReference(const float* left, const float* right, size_t n, double rate) {
  Reference r; if (!left || !(rate >= 8000.0)) { r.error = "No audio"; return r; }
  if ((double)n < rate * 3.0) { r.error = "Reference is shorter than 3 seconds"; return r; }
  r.seconds = (double)n / rate;
  const auto loud = measureLoudness(left, right, n, rate); r.integratedLufs = loud.integratedLufs; r.lraLu = loud.lraLu;
  double ms = 0; float peak = 0;
  for (size_t i = 0; i < n; ++i) { const float l = std::isfinite(left[i]) ? left[i] : 0.f, rr = right && std::isfinite(right[i]) ? right[i] : l; peak = std::max({peak, std::abs(l), std::abs(rr)}); ms += .5 * ((double)l * l + (double)rr * rr); if (std::abs(l) >= .999f || std::abs(rr) >= .999f) ++r.clippedSamples; }
  r.samplePeakDb = 20.f * std::log10(std::max(1e-6f, peak));
  r.crestDb = r.samplePeakDb - (float)(10.0 * std::log10(std::max(1e-12, ms / (double)n)));
  r.plrDb = r.samplePeakDb - r.integratedLufs;
  // Tonal balance: average FFT band power over up to 200 frames spread across the file.
  spectrum::Analyzer fft; std::vector<float> mono((size_t)spectrum::fftSize); Bands acc{}; int frames = 0;
  const size_t usable = n - (size_t)spectrum::fftSize, step = std::max<size_t>((size_t)spectrum::fftSize, usable / 200);
  for (size_t s = 0; s <= usable; s += step) {
    for (int i = 0; i < spectrum::fftSize; ++i) mono[(size_t)i] = right ? .5f * (left[s + (size_t)i] + right[s + (size_t)i]) : left[s + (size_t)i];
    const auto res = fft.analyze(mono.data(), spectrum::fftSize, rate);
    if (!res.valid) continue;
    for (int b = 0; b < bandCount; ++b) acc[(size_t)b] += res.power[(size_t)b];
    ++frames;
  }
  if (!frames || r.integratedLufs <= -70.f) { r.error = "Reference is silent"; return r; }
  for (auto& v : acc) v /= (float)frames;
  r.tonal = normaliseTonal(acc); r.valid = true;
  return r;
}
struct TonalComparison { Bands deltaDb{}; float errorDb = 0.f; int worstBand = -1; };
// mix - reference per band (bands 1..7 weighted equally for the error).
inline TonalComparison compareTonal(const Bands& mixTonal, const Bands& referenceTonal) {
  TonalComparison c; double e = 0; float worst = 0;
  for (int b = 0; b < bandCount; ++b) c.deltaDb[(size_t)b] = mixTonal[(size_t)b] - referenceTonal[(size_t)b];
  for (int b = 1; b <= 7; ++b) { const float d = c.deltaDb[(size_t)b]; e += d * d; if (std::abs(d) > worst) { worst = std::abs(d); c.worstBand = b; } }
  c.errorDb = (float)std::sqrt(e / 7.0);
  return c;
}
// Mix-bus EQ suggestions toward a reference or profile tonal target (recommendations only).
inline std::vector<Recommendation> tonalRecommendations(const TonalComparison& c, const Limits& lim, const std::string& against) {
  std::vector<Recommendation> out;
  for (int b = 1; b <= 7; ++b) {
    const float d = c.deltaDb[(size_t)b]; if (std::abs(d) < 3.f) continue;
    const float g = std::clamp(-roundHalf(d * .5f), -lim.maxEqChangeDb, lim.maxEqChangeDb);
    out.push_back({-1, Kind::Info, b, 0.f, g, 0.f, .6f, 2, "tone:" + std::to_string(b), std::string("Mix ") + (d > 0 ? "heavy" : "light") + " at " + spectrum::bandName(b),
      fmt("%.1f dB ", std::abs(d)) + (d > 0 ? "above " : "below ") + against + fmt(". Consider %+.1f dB there on the mix bus, or fix it at the source channels.", g)});
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// Real-time mix quality assessment
struct MixMeters { float shortLufs = -100.f, integratedLufs = -100.f, truePeakDb = -100.f, targetLufs = -16.f; bool outputClipping = false; };
struct Quality {
  float score = 0.f;                 // 0..100
  float clarity = -1.f;              // -1 = no voice leading
  float tonalErrorDb = 0.f, loudnessErrorLu = 0.f, plrDb = 0.f;
  int clipping = 0, noisy = 0, inconsistent = 0, conflicts = 0;
  Bands mixTonal{};
  std::vector<std::string> notes;
  bool valid = false;
};
// Estimated tonal balance of the mix from channel inputs and their effective faders.
inline Bands mixTonal(const std::vector<ChannelView>& ch) {
  Bands p{}; for (const auto& c : ch) if (c.features.active()) for (int b = 0; b < bandCount; ++b) p[(size_t)b] += c.features.power[(size_t)b] * dbToPower(c.features.faderDb);
  return normaliseTonal(p);
}
inline Quality assess(const std::vector<ChannelView>& ch, const Analysis& a, const MixMeters& m, int profileIndex, const Reference* reference = nullptr) {
  Quality q; const auto& prof = profile(profileIndex);
  int active = 0; for (const auto& c : ch) if (c.features.active()) ++active;
  if (!active) { q.notes.push_back("No signal"); return q; }
  q.valid = true; float score = 100.f;
  q.clarity = a.clarity;
  if (q.clarity >= 0.f && q.clarity < prof.clarityTarget) { const float pen = std::min(25.f, (prof.clarityTarget - q.clarity) * 100.f); score -= pen; q.notes.push_back(fmt("Vocal clarity %.2f", q.clarity) + fmt(" under the profile target %.2f", prof.clarityTarget)); }
  q.mixTonal = mixTonal(ch);
  Bands target = reference && reference->valid ? reference->tonal : prof.tonal;
  if (!(reference && reference->valid)) { Bands tp{}; for (int b = 0; b < bandCount; ++b) tp[(size_t)b] = dbToPower(prof.tonal[(size_t)b]); target = normaliseTonal(tp); }
  q.tonalErrorDb = compareTonal(q.mixTonal, target).errorDb;
  if (q.tonalErrorDb > 3.f) { score -= std::min(15.f, (q.tonalErrorDb - 3.f) * 3.f); q.notes.push_back(fmt("Tonal balance %.1f dB from ", q.tonalErrorDb) + (reference && reference->valid ? "the reference" : "the profile")); }
  const float targetLufs = reference && reference->valid ? reference->integratedLufs : m.targetLufs;
  if (m.shortLufs > -60.f) {
    q.loudnessErrorLu = m.shortLufs - targetLufs;
    if (std::abs(q.loudnessErrorLu) > 2.f) { score -= std::min(15.f, (std::abs(q.loudnessErrorLu) - 2.f) * 3.f); q.notes.push_back(fmt("Loudness %+.1f LU from target", q.loudnessErrorLu)); }
    q.plrDb = m.truePeakDb - (m.integratedLufs > -60.f ? m.integratedLufs : m.shortLufs);
    if (q.plrDb < prof.plrLowDb) { score -= std::min(10.f, (prof.plrLowDb - q.plrDb) * 2.f); q.notes.push_back(fmt("Peak-to-loudness %.1f dB: over-compressed", q.plrDb)); }
    else if (q.plrDb > prof.plrHighDb + 4.f) { score -= std::min(5.f, (q.plrDb - prof.plrHighDb - 4.f)); q.notes.push_back(fmt("Peak-to-loudness %.1f dB: very dynamic", q.plrDb)); }
  }
  for (const auto& i : a.issues) { if (i.type == IssueType::Clipping) ++q.clipping; else if (i.type == IssueType::Noise) ++q.noisy; else ++q.inconsistent; }
  for (const auto& c : a.conflicts) if (c.severity >= .15f) ++q.conflicts;
  if (m.outputClipping || m.truePeakDb > -.1f) { score -= 15.f; q.notes.push_back("Output over 0 dBTP"); }
  score -= std::min(20.f, q.clipping * 10.f); score -= std::min(15.f, q.conflicts * 3.f); score -= std::min(9.f, q.noisy * 3.f); score -= std::min(6.f, q.inconsistent * 2.f);
  if (q.clipping) q.notes.push_back(std::to_string(q.clipping) + " channel(s) clipping");
  if (q.conflicts) q.notes.push_back(std::to_string(q.conflicts) + " competing-frequency conflict(s)");
  if (q.noisy) q.notes.push_back(std::to_string(q.noisy) + " noisy channel(s)");
  if (q.inconsistent) q.notes.push_back(std::to_string(q.inconsistent) + " inconsistent channel(s)");
  q.score = std::clamp(score, 0.f, 100.f);
  return q;
}

// ---------------------------------------------------------------------------------------------
// Approval queue (Assisted) and processing journal (undo, bypass, restore)
class Queue {
 public:
  // Replaces the pending proposals with the current analysis, keeping ids of unchanged keys so an
  // approval refers to what the operator saw. Dismissed keys stay hidden until they clear.
  void update(const std::vector<Recommendation>& recs) {
    std::map<std::string, Item> next;
    for (const auto& r : recs) {
      if (!r.appliable()) continue;
      auto it = items.find(r.key);
      Item i; i.rec = r; i.id = it != items.end() && std::abs(it->second.rec.to - r.to) < .01f ? it->second.id : ++counter;
      next[r.key] = i;
    }
    for (auto it = dismissed.begin(); it != dismissed.end();) it = next.count(*it) ? std::next(it) : dismissed.erase(it);
    items.swap(next);
  }
  std::vector<std::pair<std::uint64_t, Recommendation>> pending() const {
    std::vector<std::pair<std::uint64_t, Recommendation>> v;
    for (const auto& [k, i] : items) if (!dismissed.count(k)) v.push_back({i.id, i.rec});
    std::stable_sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.second.priority != y.second.priority ? x.second.priority < y.second.priority : x.second.channel < y.second.channel; });
    return v;
  }
  // Takes a proposal for applying; false if it is no longer pending.
  bool take(std::uint64_t id, Recommendation& out) {
    for (auto it = items.begin(); it != items.end(); ++it) if (it->second.id == id && !dismissed.count(it->first)) { out = it->second.rec; dismissed.insert(it->first); return true; }
    return false;
  }
  void dismiss(std::uint64_t id) { for (auto& [k, i] : items) if (i.id == id) dismissed.insert(k); }
  void clear() { items.clear(); dismissed.clear(); }
 private:
  struct Item { std::uint64_t id = 0; Recommendation rec; };
  std::map<std::string, Item> items; std::set<std::string> dismissed; std::uint64_t counter = 0;
};

// One parameter the AI changed: where it was, what the AI set, and the glide toward it.
struct Change { int channel = -1; Kind kind = Kind::Info; int param = 0; float before = 0.f, target = 0.f, written = 0.f, before2 = 0.f, target2 = 0.f; bool done = false, parked = false; };
class Journal {
 public:
  // Starts a change (the glide toward r.to begins on the next advance()).
  void begin(const Recommendation& r, const Processing& now) {
    for (auto& o : history) if (!o.done && o.channel == r.channel && o.kind == r.kind && o.param == r.param) o.done = true;   // one glide per parameter
    Change c; c.channel = r.channel; c.kind = r.kind; c.param = r.param; c.before = valueOf(now, r.kind, r.param); c.written = c.before; c.target = r.to;
    if (r.kind == Kind::Compressor) { c.before2 = now.compRatio; c.target2 = r.value2; }
    history.push_back(c); if (history.size() > 64) history.erase(history.begin());
  }
  // Moves every open change one step (max `stepDb` per call for dB parameters, 10 Hz for the high-pass)
  // and writes the new values into `p` (indexed by channel). An operator edit (value no longer what
  // the AI wrote) ends the change and leaves the operator's value.
  int advance(std::vector<Processing>& p, float stepDb) {
    int n = 0; if (bypassed) return 0;
    for (auto& c : history) {
      if (c.done || c.channel < 0 || c.channel >= (int)p.size()) continue;
      auto& proc = p[(size_t)c.channel];
      const float cur = valueOf(proc, c.kind, c.param);
      if (std::abs(cur - c.written) > .01f) { c.done = true; c.target = cur; continue; }   // operator took over
      const float step = c.kind == Kind::HighPass ? 10.f : c.kind == Kind::Gate || c.kind == Kind::DeEss ? std::max(stepDb, 2.f) : stepDb;
      float next = c.written + std::clamp(c.target - c.written, -step, step);
      if (c.kind == Kind::HighPass && c.written <= 0.f && c.target > 0.f) next = std::min(c.target, 20.f + step);   // from off, start at the bottom
      if ((c.kind == Kind::DeEss || c.kind == Kind::Gate) && c.written <= -79.f) next = std::max(c.target, -60.f);      // from off: just above the off position
      setValue(proc, c.kind, c.param, next); c.written = next; ++n;
      if (c.kind == Kind::Compressor) proc.compRatio = c.target2;
      if (std::abs(next - c.target) < 1e-4f) c.done = true;
    }
    return n;
  }
  bool busy() const { for (const auto& c : history) if (!c.done) return true; return false; }
  // Bypass: every parameter the AI changed returns to its value before the AI (where the operator has
  // not changed it since); releasing bypass puts the AI values back. Open glides pause while bypassed.
  int setBypassed(std::vector<Processing>& p, bool on) {
    if (on == bypassed) return 0;
    int n = 0;
    for (auto it = history.rbegin(); it != history.rend(); ++it) {
      auto& c = *it; if (c.channel < 0 || c.channel >= (int)p.size()) continue;
      auto& proc = p[(size_t)c.channel]; const float cur = valueOf(proc, c.kind, c.param);
      if (on && std::abs(cur - c.written) <= .01f) { setValue(proc, c.kind, c.param, c.before); if (c.kind == Kind::Compressor) proc.compRatio = c.before2; c.parked = true; ++n; }
      else if (!on && c.parked && std::abs(cur - c.before) <= .01f) { setValue(proc, c.kind, c.param, c.written); if (c.kind == Kind::Compressor) proc.compRatio = c.target2; c.parked = false; ++n; }
      else c.parked = false;
    }
    bypassed = on; return n;
  }
  bool isBypassed() const { return bypassed; }
  // Undo the last change: the parameter returns to its value before the AI touched it (unless the
  // operator has changed it since, which is kept).
  bool undo(std::vector<Processing>& p) {
    if (bypassed) setBypassed(p, false);
    while (!history.empty()) {
      auto c = history.back(); history.pop_back();
      if (c.channel < 0 || c.channel >= (int)p.size()) continue;
      auto& proc = p[(size_t)c.channel];
      if (std::abs(valueOf(proc, c.kind, c.param) - c.written) > .01f) return true;   // operator owns it now
      setValue(proc, c.kind, c.param, c.before); if (c.kind == Kind::Compressor) proc.compRatio = c.before2;
      lastUndone = c; return true;
    }
    return false;
  }
  // Restore: undo every change the AI made, newest first.
  int restoreAll(std::vector<Processing>& p) { int n = 0; while (undo(p)) ++n; return n; }
  std::size_t size() const { return history.size(); }
  const std::vector<Change>& changes() const { return history; }
  static float valueOf(const Processing& p, Kind k, int param) {
    switch (k) {
      case Kind::Trim: return p.trimDb; case Kind::HighPass: return p.highPassHz; case Kind::EqBand: return p.eqGainDb[(size_t)std::clamp(param, 0, 7)];
      case Kind::DeEss: return p.deEssDb; case Kind::Compressor: return p.compThresholdDb; case Kind::Gate: return p.gateDb; default: return 0.f;
    }
  }
  static void setValue(Processing& p, Kind k, int param, float v) {
    switch (k) {
      case Kind::Trim: p.trimDb = std::clamp(v, -24.f, 24.f); break; case Kind::HighPass: p.highPassHz = std::clamp(v, 0.f, 400.f); break;
      case Kind::EqBand: p.eqGainDb[(size_t)std::clamp(param, 0, 7)] = std::clamp(v, -18.f, 18.f); break;
      case Kind::DeEss: p.deEssDb = std::clamp(v, -80.f, 0.f); break; case Kind::Compressor: p.compThresholdDb = std::clamp(v, -60.f, 0.f); break;
      case Kind::Gate: p.gateDb = std::clamp(v, -80.f, 0.f); break; default: break;
    }
  }
 private:
  std::vector<Change> history; bool bypassed = false;
 public:
  Change lastUndone;
};

}  // namespace pulse::promix
