#pragma once
// Phase 5 (AI-P5-01) unit tests: ProMix.h and the AutoMixEngine Phase 5 extensions. Synthetic
// inputs only; real-recording validation is separate (docs/AI_PHASE5_REPORT.md).
#include "ProMix.h"
#include "AutoMixEngine.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

namespace promixtest {
using namespace pulse::promix;

// Features from band levels in dB (power), a peak and an rms.
inline Features feat(std::array<float, bandCount> db, float peak, float rms, int role = general, float spread = 3.f, float pause = .05f, float noise = -80.f, bool fine = true) {
  Features f; for (int b = 0; b < bandCount; ++b) f.power[(size_t)b] = dbToPower(db[(size_t)b]);
  f.peakDb = peak; f.rmsDb = rms; f.role = role; f.spreadDb = spread; f.pauseRatio = pause; f.noiseFloorDb = noise; f.fine = fine; return f;
}
inline ChannelView view(const std::string& name, Features f, int priority = 3) { ChannelView v; v.name = name; v.features = f; v.priority = priority; return v; }
const std::array<float, bandCount> bassDb{-20, -18, -22, -35, -45, -55, -60, -70, -80};
const std::array<float, bandCount> voiceDb{-70, -50, -38, -28, -24, -24, -28, -38, -55};
const std::array<float, bandCount> keysDb{-50, -34, -30, -30, -30, -32, -35, -45, -60};
const std::array<float, bandCount> drumDb{-26, -28, -34, -38, -38, -36, -32, -30, -40};
const std::array<float, bandCount> guitarDb{-70, -55, -40, -32, -27, -25, -26, -36, -50};

inline void sine(std::vector<float>& v, double hz, float amp, double rate, size_t from = 0, size_t to = 0) { if (!to) to = v.size(); for (size_t i = from; i < to; ++i) v[i] = amp * (float)std::sin(6.283185307179586 * hz * (double)i / rate); }

inline void run() {
  // ---- Operating modes are distinct
  {
    const auto m = rules(OpMode::Manual), a = rules(OpMode::Assisted), au = rules(OpMode::Autonomous), h = rules(OpMode::Hybrid);
    assert(!m.approvedApply && !m.automatic && !m.managedSubset);
    assert(a.approvedApply && !a.automatic && !a.managedSubset);
    assert(au.approvedApply && au.automatic && !au.managedSubset);
    assert(h.approvedApply && h.automatic && h.managedSubset);
    assert(std::string(opModeName(OpMode::Hybrid)) == "Hybrid");
    Limits l; l.maxGainChangeDb = 99.f; l.maxEqChangeDb = NAN; l.sanitise(); assert(l.maxGainChangeDb == 12.f && l.maxEqChangeDb == 3.f);
    assert(profiles().size() >= 8);
    for (const auto& p : profiles()) assert(p.balanceProfile >= 0 && p.balanceProfile <= 3 && p.clarityTarget > .4f && p.clarityTarget < .9f);
  }
  // ---- Source recognition
  {
    auto r = recognise(feat(bassDb, -10, -20)); assert(r.source == Source::Bass && r.confidence > .5f && !r.fromRole);
    r = recognise(feat(drumDb, -4, -24, general, 8.f)); assert(r.source == Source::Drums);
    r = recognise(feat(voiceDb, -10, -22, general, 7.f, .45f)); assert(r.source == Source::Speech);
    r = recognise(feat(voiceDb, -10, -20, general, 3.f, .05f)); assert(r.source == Source::Vocal);
    r = recognise(feat(keysDb, -14, -22, general, 2.f)); assert(r.source == Source::Keys);
    // Without a role, a guitar and a singing voice share the same bands: the result may be either, never with high confidence (documented limitation).
    r = recognise(feat(guitarDb, -12, -22, general, 4.f)); assert((r.source == Source::Guitar || r.source == Source::Vocal) && r.confidence < .8f);
    r = recognise(feat(guitarDb, -12, -22, general, 1.f)); assert(r.source == Source::Guitar);
    r = recognise(feat(guitarDb, -12, -22, keysGuitar)); assert(r.source == Source::Guitar && r.fromRole);
    r = recognise(feat(bassDb, -12, -22, speechRole)); assert(r.source == Source::Speech && r.fromRole);   // the operator's role wins
    auto coarse = feat(bassDb, -10, -20); coarse.fine = false; assert(recognise(coarse).confidence < recognise(feat(bassDb, -10, -20)).confidence);
    assert(recognise(feat(voiceDb, -80, -90)).source == Source::Unknown);   // silent
  }
  // ---- Tracker statistics
  {
    Tracker t; Bands b{}; b[4] = 1e-3f;
    for (int i = 0; i < 150; ++i) t.push(i % 10 < 5 ? -10.f : -35.f, b, true);
    auto f = t.features(general, 0.f, false);
    assert(std::abs(f.peakDb + 10.f) < .01f && f.pauseRatio > .4f && f.spreadDb > 10.f && f.fine);
    Tracker c; for (int i = 0; i < 150; ++i) c.push(-.1f, b, false);
    assert(c.features(general, 0, false).clipCount == 150 && !c.features(general, 0, false).fine);
    Tracker n; for (int i = 0; i < 150; ++i) n.push(NAN, b, true); assert(std::isfinite(n.features(general, 0, false).peakDb));
  }
  // ---- Gain staging, processing recommendations, issues
  {
    std::vector<ChannelView> ch{view("Hot vocal", feat(voiceDb, -.2f, -10.f, leadVocal)), view("Quiet keys", feat(keysDb, -40.f, -48.f, keysGuitar, 2.f, .05f, -90.f)), view("Hiss", feat(keysDb, -48.f, -52.f, general, .5f, 0.f, -54.f))};
    ch[0].features.clipCount = 4;
    Limits lim; lim.maxTrimStepDb = 4.f;
    auto a = analyse(ch, 0, lim);
    auto find = [&](int c, Kind k) -> const Recommendation* { for (auto& r : a.recommendations) if (r.channel == c && r.kind == k) return &r; return nullptr; };
    auto t0 = find(0, Kind::Trim); assert(t0 && t0->to < 0.f && t0->to >= -4.f && t0->priority == 0);
    auto t1 = find(1, Kind::Trim); assert(t1 && t1->to > 0.f && t1->to <= 4.f);
    assert(!find(2, Kind::Trim));   // noise-like low channel is never raised
    bool clip = false; for (auto& i : a.issues) clip |= i.channel == 0 && i.type == IssueType::Clipping; assert(clip);
    // Sibilant, inconsistent, noisy voice with rumble.
    auto f = feat({-18, -24, -34, -28, -26, -26, -28, -14, -30}, -8.f, -22.f, leadVocal, 9.f, .35f, -48.f);
    std::vector<ChannelView> v{view("Vocal", f)};
    a = analyse(v, 0, Limits{});
    auto has = [&](Kind k) -> const Recommendation* { for (const auto& r : a.recommendations) if (r.kind == k) return &r; return nullptr; };
    assert(has(Kind::DeEss) && has(Kind::DeEss)->to == -30.f);
    assert(has(Kind::Compressor) && has(Kind::Compressor)->value2 >= 2.f);
    assert(has(Kind::Gate) && has(Kind::Gate)->to > -50.f);
    assert(has(Kind::HighPass) && has(Kind::HighPass)->to == 100.f);
    bool noisy = false, inconsistent = false; for (auto& i : a.issues) { noisy |= i.type == IssueType::Noise; inconsistent |= i.type == IssueType::Inconsistent; }
    assert(noisy && inconsistent);
    // Tone bypass: no tone recommendations.
    v[0].processing.toneBypass = true; a = analyse(v, 0, Limits{}); assert(!has(Kind::DeEss) && !has(Kind::HighPass));
    // Already processed: no repeated recommendation.
    v[0].processing.toneBypass = false; v[0].processing.highPassHz = 100.f; v[0].processing.compRatio = 3.f; v[0].processing.deEssDb = -30.f; v[0].processing.gateDb = -44.f;
    a = analyse(v, 0, Limits{}); assert(!has(Kind::HighPass) && !has(Kind::Compressor) && !has(Kind::Gate));
  }
  // ---- Masking, clarity, vocal clarity optimisation
  {
    std::vector<ChannelView> ch{view("Lead", feat(voiceDb, -10, -20, leadVocal), 4), view("Keys", feat(keysDb, -10, -20, keysGuitar)), view("Bass", feat(bassDb, -10, -20, bassRole)), view("Kick", feat(drumDb, -4, -24, drumsRole))};
    ch[1].features.faderDb = 6.f;   // keys pushed: competes with the vocal
    auto a = analyse(ch, 0, Limits{});
    bool keysMasks = false, lows = false;
    for (auto& c : a.conflicts) { if (c.masked == 0 && c.masker == 1) keysMasks = true; if (c.band <= 1 && (c.masker == 3 || c.masker == 2)) lows = true; }
    assert(keysMasks && lows);
    const Recommendation* cut = nullptr; for (auto& r : a.recommendations) if (r.channel == 1 && r.kind == Kind::EqBand && r.key == "1:mask") cut = &r;
    assert(cut && cut->to < 0.f && cut->to >= -3.f);
    for (auto& r : a.recommendations) assert(!(r.channel == 0 && r.key == "0:mask"));   // the lead vocal is never cut for an instrument
    // Retuned band: the AI leaves it alone.
    ch[1].processing.eqFreqHz[(size_t)cut->param] = 8000.f; auto b = analyse(ch, 0, Limits{});
    for (auto& r : b.recommendations) assert(!(r.channel == 1 && r.param == cut->param && r.kind == Kind::EqBand));
    ch[1].processing.eqFreqHz = stripEqFrequencies();
    // Clarity index: monotonic in the vocal level.
    assert(a.voice == 0);
    const float low = clarityIndex(ch, 0); ch[0].features.faderDb = 10.f; const float high = clarityIndex(ch, 0);
    assert(low >= 0.f && high <= 1.f && high > low + .1f);
    ch[0].features.faderDb = 0.f; ch[1].features.faderDb = 14.f;
    auto c = analyse(ch, 0, Limits{}); bool presence = false; for (auto& r : c.recommendations) presence |= r.key == "0:presence";
    assert(c.clarity < profile(0).clarityTarget && presence);
    // Limits: the EQ cut and boost never exceed maxEqChangeDb.
    Limits tight; tight.maxEqChangeDb = 1.f; auto d = analyse(ch, 0, tight); for (auto& r : d.recommendations) if (r.kind == Kind::EqBand) assert(std::abs(r.to) <= 1.f + 1e-4f);
  }
  // ---- Loudness (BS.1770) and reference-track analysis
  {
    const double rate = 48000; std::vector<float> l((size_t)rate * 10), r((size_t)rate * 10);
    sine(l, 997, .1f, rate); sine(r, 997, .1f, rate);   // -20 dBFS sine in both channels: -20.0 LUFS
    auto lr = measureLoudness(l.data(), r.data(), l.size(), rate); assert(std::abs(lr.integratedLufs + 20.f) < .15f && lr.lraLu < .5f);
    std::vector<float> m((size_t)rate * 10); sine(m, 997, 1.f, rate); auto mono = measureLoudness(m.data(), nullptr, m.size(), rate); assert(std::abs(mono.integratedLufs + 3.01f) < .15f);
    // 44.1 kHz: same result (rate-independent K-weighting).
    std::vector<float> m44((size_t)44100 * 10); sine(m44, 997, 1.f, 44100.0); assert(std::abs(measureLoudness(m44.data(), nullptr, m44.size(), 44100.0).integratedLufs + 3.01f) < .15f);
    // Dynamic programme: 10 dB steps give a loudness range near 10 LU.
    std::vector<float> dyn((size_t)rate * 40); for (int s = 0; s < 4; ++s) sine(dyn, 997, s % 2 ? .1f : .0316f, rate, (size_t)(s * 10 * rate), (size_t)((s + 1) * 10 * rate));
    auto dl = measureLoudness(dyn.data(), nullptr, dyn.size(), rate); assert(dl.lraLu > 7.f && dl.lraLu < 11.f);
    // Reference: dark versus bright noise; comparison sign and recommendation direction.
    std::mt19937 rng(7); std::normal_distribution<float> nd(0.f, .1f);
    std::vector<float> dark((size_t)rate * 6), bright((size_t)rate * 6); float lp = 0, prev = 0;
    for (size_t i = 0; i < dark.size(); ++i) { const float x = nd(rng); lp += .05f * (x - lp); dark[i] = lp * 4.f; bright[i] = x - prev; prev = x; }
    auto rd = analyseReference(dark.data(), nullptr, dark.size(), rate), rb = analyseReference(bright.data(), nullptr, bright.size(), rate);
    assert(rd.valid && rb.valid && rd.tonal[7] < rb.tonal[7] - 10.f && rd.integratedLufs > -60.f && rd.plrDb > 0.f);
    auto cmp = compareTonal(rb.tonal, rd.tonal); assert(cmp.errorDb > 5.f && cmp.deltaDb[7] > 0.f);
    auto recs = tonalRecommendations(cmp, Limits{}, "the reference"); bool cutHigh = false; for (auto& x : recs) { if (x.param == 7) cutHigh = x.to < 0.f; assert(std::abs(x.to) <= 3.f && !x.appliable()); }
    assert(cutHigh);
    assert(!analyseReference(dark.data(), nullptr, 1000, rate).valid);   // too short
    std::vector<float> silent((size_t)rate * 4, 0.f); assert(!analyseReference(silent.data(), nullptr, silent.size(), rate).valid);
  }
  // ---- Mix quality assessment
  {
    std::vector<ChannelView> good{view("Lead", feat(voiceDb, -10, -20, leadVocal), 4), view("Keys", feat(keysDb, -14, -24, keysGuitar)), view("Bass", feat(bassDb, -12, -22, bassRole))};
    good[1].features.faderDb = -8.f; good[2].features.faderDb = -4.f;
    MixMeters m; m.shortLufs = -16.f; m.integratedLufs = -16.f; m.truePeakDb = -4.f; m.targetLufs = -16.f;
    auto ag = analyse(good, 0, Limits{}); auto qg = assess(good, ag, m, 0);
    auto bad = good; bad[1].features.faderDb = 12.f; bad[0].features.clipCount = 5; bad[0].features.peakDb = 0.f;
    MixMeters mb = m; mb.shortLufs = -9.f; mb.truePeakDb = .5f;
    auto ab = analyse(bad, 0, Limits{}); auto qb = assess(bad, ab, mb, 0);
    assert(qg.valid && qb.valid && qg.score > qb.score + 20.f && qb.clipping >= 1 && !qb.notes.empty());
    std::vector<ChannelView> none; Analysis an; assert(!assess(none, an, m, 0).valid);
  }
  // ---- Approval queue
  {
    Queue q; Recommendation r{1, Kind::EqBand, 6, 0.f, -2.f, 0.f, .8f, 1, "1:mask", "Keys", "cut"};
    q.update({r}); auto p = q.pending(); assert(p.size() == 1); const auto id = p[0].first;
    q.update({r}); assert(q.pending()[0].first == id);   // same proposal keeps its id
    Recommendation got; assert(q.take(id, got) && got.to == -2.f && !q.take(id, got) && q.pending().empty());
    q.update({r}); assert(q.pending().empty());   // taken: hidden until it clears
    q.update({}); q.update({r}); assert(q.pending().size() == 1);
    q.dismiss(q.pending()[0].first); assert(q.pending().empty());
    Recommendation info{-1, Kind::Info, 3, 0, -1, 0, .5f, 2, "tone:3", "t", "d"}; q.update({info}); assert(q.pending().empty());   // information is never queued
  }
  // ---- Processing journal: smooth glide, operator override, undo, bypass, restore
  {
    std::vector<Processing> p(2);
    Journal j; Recommendation cut{1, Kind::EqBand, 6, 0.f, -3.f, 0.f, 1.f, 1, "1:mask", "", ""};
    j.begin(cut, p[1]);
    float last = 0.f; int steps = 0;
    while (j.busy() && steps < 100) { j.advance(p, .1f); assert(std::abs(p[1].eqGainDb[6] - last) <= .1f + 1e-5f); last = p[1].eqGainDb[6]; ++steps; }
    assert(std::abs(p[1].eqGainDb[6] + 3.f) < 1e-4f && steps == 30);
    // Bypass and back.
    assert(j.setBypassed(p, true) == 1 && p[1].eqGainDb[6] == 0.f); assert(j.advance(p, .1f) == 0);
    assert(j.setBypassed(p, false) == 1 && std::abs(p[1].eqGainDb[6] + 3.f) < 1e-4f);
    // Undo returns to the value before the AI.
    assert(j.undo(p) && p[1].eqGainDb[6] == 0.f);
    // Operator override mid-glide: the AI stops and the operator's value is kept, even by undo.
    Recommendation hp{0, Kind::HighPass, 0, 0.f, 100.f, 0.f, 1.f, 1, "0:hpf", "", ""}; j.begin(hp, p[0]);
    j.advance(p, .1f); assert(p[0].highPassHz > 0.f && p[0].highPassHz <= 30.f);
    p[0].highPassHz = 70.f; j.advance(p, .1f); assert(p[0].highPassHz == 70.f && !j.busy());
    j.undo(p); assert(p[0].highPassHz == 70.f);
    // Compressor threshold and ratio, then restore everything.
    Recommendation comp{0, Kind::Compressor, 0, -18.f, -24.f, 3.f, 1.f, 1, "0:comp", "", ""}; j.begin(comp, p[0]);
    Recommendation de{1, Kind::DeEss, 0, -80.f, -30.f, 0.f, 1.f, 1, "1:deess", "", ""}; j.begin(de, p[1]);
    for (int i = 0; i < 200 && j.busy(); ++i) j.advance(p, .1f);
    assert(p[0].compRatio == 3.f && std::abs(p[0].compThresholdDb + 24.f) < 1e-4f && std::abs(p[1].deEssDb + 30.f) < 1e-4f);
    assert(j.restoreAll(p) >= 2 && p[0].compRatio == 1.f && p[0].compThresholdDb == -18.f && p[1].deEssDb == -80.f);
  }
  // ---- AutoMixEngine Phase 5 extensions: Hybrid engineer ownership, total and rate limits
  {
    using namespace pulse::aimix;
    Engine e; e.resize(3); e.settings.mode = Mode::Live; e.settings.strength = Strength::Strong; e.config[0].priority = 4;
    std::vector<ChannelInput> in(3); in[0].role = pulse::aimix::leadVocal; in[1].role = pulse::aimix::keys; in[2].role = pulse::aimix::keys;
    MixInput mix; double t = 0; float maxStep = 0, prev1 = 0, lowest = 0;
    for (int k = 0; k < 15 * 60; ++k) {
      t += 1.0 / 15; mix.now = t;
      in[0].levelDb = -20.f + (k % 7 == 0 ? -12.f : 0.f); in[0].peakDb = in[0].levelDb + 6.f;
      in[1].levelDb = -6.f; in[1].peakDb = -3.f; in[2].levelDb = -6.f; in[2].peakDb = -3.f;
      if (k == 0) { e.settings.totalLimitDb = 2.f; e.settings.rateLimitDbPerSecond = .3f; }
      if (k == 15 * 30) { e.engineerOwned = {false, false, true}; }
      e.step(in, mix, 1.0 / 15);
      if (k > 0 && k < 15 * 30) { maxStep = std::max(maxStep, std::abs(e.states()[1].offsetDb - prev1)); assert(e.states()[1].offsetDb >= -2.f - .05f); lowest = std::min(lowest, e.states()[1].offsetDb); }
      prev1 = e.states()[1].offsetDb;
    }
    assert(maxStep <= .3f / 15.f + 1e-4f && lowest < -1.5f);   // it did move, within both limits
    assert(e.states()[2].owner == Owner::Engineer && std::abs(e.states()[2].offsetDb) < .05f && e.states()[1].owner == Owner::AI);
    assert(std::string(ownerName(Owner::Engineer)) == "Engineer");
    // Engineer channels are skipped by Apply.
    e.settings.mode = Mode::Suggest; e.setOffsetsForTest({0, 0, 0}); e.step(in, mix, 1.0 / 15); e.applyRecommendations(); assert(e.states()[2].offsetDb == 0.f);
  }
  std::cout << "Phase 5 ProMix tests passed\n";
}
}  // namespace promixtest
