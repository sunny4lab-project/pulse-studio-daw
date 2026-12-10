#pragma once
// Offline AI Mix comparison for real multitrack recordings (`--automix-compare <folder>`).
//
// The folder holds one WAV per channel (mono or stereo, same sample rate) and optional text files:
//   roles.txt      name=lead|speech|choir|backing|drums|bass|keys|guitar|general   (default general)
//   manual.txt     name=dB      the operator's manual fader levels (default 0 dB)
//   reference.txt  name=dB      an operator-approved reference mix (optional)
//   settings.txt   profile=0..3 strength=gentle|balanced|strong learn=reference|none
//                  service=0..7 (Phase 5 service profile for clarity and tonal targets, default 0)
//   reference-mix.wav  optional: the operator's own manual reference mix of the same recording
// Phase 5 (AI-P5-01) adds per mix: vocal clarity index, share of time the leading voice is masked, tonal balance
// error (against the reference mix if given, else the service profile), peak-to-loudness ratio and
// clipped samples, and per stem: the source the AI recognises without its role versus the role.
// The AI engine (AutoMixEngine.h, the same code as the console) runs on the stems' meter levels at
// 15 Hz, starting from the manual mix; its offsets are applied with per-sample smoothing. Three
// mixes are written loudness-matched (-23 LUFS integrated) under blind names A/B/C with a key file,
// with objective measurements (metrics.json, report.md) and a listening sheet to fill in.
// Nothing here replaces listening: the report says so.
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "AutoMixEngine.h"
#include "MasterDSP.h"
#include "ProMix.h"

namespace pulse::aimix::compare {

struct Stem { juce::String name; int role = general; float manualDb = 0, referenceDb = 0; bool hasReference = false; juce::AudioBuffer<float> audio; juce::String word; };
// The source a stem should be recognised as, from its role word or file name (Unknown when unclear).
inline pulse::promix::Source expectedSource(juce::String w) {
  using S = pulse::promix::Source; w = w.trim().toLowerCase();
  if (w.startsWith("speech") || w.startsWith("pastor") || w.startsWith("speak") || w.startsWith("sermon")) return S::Speech;
  if (w.startsWith("lead") || w == "vocal" || w == "vox" || w.startsWith("choir") || w.startsWith("back") || w.startsWith("bgv") || w.startsWith("harm")) return S::Vocal;
  if (w.startsWith("drum") || w.startsWith("kick") || w.startsWith("snare") || w.startsWith("over") || w.startsWith("perc")) return S::Drums;
  if (w.startsWith("bass")) return S::Bass;
  if (w.startsWith("gtr") || w.startsWith("guitar")) return S::Guitar;
  if (w.startsWith("key") || w.startsWith("piano") || w.startsWith("organ") || w.startsWith("synth") || w.startsWith("pad")) return S::Keys;
  return S::Unknown;
}


inline int roleFromWord(juce::String w) {
  w = w.trim().toLowerCase();
  if (w.startsWith("lead") || w == "vocal" || w == "vox") return leadVocal;
  if (w.startsWith("speech") || w.startsWith("pastor") || w.startsWith("speak")) return speech;
  if (w.startsWith("choir") || w.startsWith("back") || w.startsWith("bgv") || w.startsWith("harm")) return backingVocal;
  if (w.startsWith("drum") || w.startsWith("kick") || w.startsWith("snare") || w.startsWith("perc") || w.startsWith("over")) return drums;
  if (w.startsWith("bass")) return bass;
  if (w.startsWith("key") || w.startsWith("piano") || w.startsWith("organ") || w.startsWith("gtr") || w.startsWith("guitar") || w.startsWith("synth") || w.startsWith("pad")) return keys;
  return general;
}
inline juce::StringPairArray readPairs(const juce::File& f) {
  juce::StringPairArray p; if (!f.existsAsFile()) return p;
  juce::StringArray lines; lines.addLines(f.loadFileAsString());
  for (auto l : lines) { l = l.upToFirstOccurrenceOf("#", false, false).trim(); if (l.containsChar('=')) p.set(l.upToFirstOccurrenceOf("=", false, false).trim(), l.fromFirstOccurrenceOf("=", false, false).trim()); }
  return p;
}

struct Report { juce::String text, error; juce::var json; };

inline float dbOf(double power) { return power > 1e-20 ? (float)(10.0 * std::log10(power)) : -200.f; }

inline Report run(const juce::File& folder, const juce::File& outFolder) {
  Report out;
  juce::AudioFormatManager formats; formats.registerBasicFormats();
  std::vector<Stem> stems; double rate = 0; int length = 0;
  auto roles = readPairs(folder.getChildFile("roles.txt")), manual = readPairs(folder.getChildFile("manual.txt")), reference = readPairs(folder.getChildFile("reference.txt")), settingsFile = readPairs(folder.getChildFile("settings.txt"));
  for (auto& f : folder.findChildFiles(juce::File::findFiles, false, "*.wav")) {
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));
    if (!r) { out.error = "Cannot read " + f.getFileName(); return out; }
    if (rate == 0) rate = r->sampleRate; else if (std::abs(rate - r->sampleRate) > .5) { out.error = "All stems need the same sample rate (" + f.getFileName() + ")."; return out; }
    if (r->lengthInSamples > (juce::int64)(rate * 60 * 90)) { out.error = f.getFileName() + " is longer than 90 minutes."; return out; }
    Stem s; s.name = f.getFileNameWithoutExtension(); s.audio.setSize(2, (int)r->lengthInSamples);
    r->read(&s.audio, 0, (int)r->lengthInSamples, 0, true, r->numChannels > 1);
    if (r->numChannels == 1) { s.audio.copyFrom(1, 0, s.audio, 0, 0, s.audio.getNumSamples()); s.audio.applyGain(juce::Decibels::decibelsToGain(-3.f)); }
    s.word = roles.containsKey(s.name) ? roles[s.name] : s.name;
    s.role = roleFromWord(s.word);
    s.manualDb = manual.containsKey(s.name) ? manual[s.name].getFloatValue() : 0.f;
    if (reference.containsKey(s.name)) { s.hasReference = true; s.referenceDb = reference[s.name].getFloatValue(); }
    length = std::max(length, s.audio.getNumSamples()); stems.push_back(std::move(s));
  }
  if (stems.size() < 2) { out.error = "Put at least two WAV stems in " + folder.getFullPathName() + "."; return out; }
  const bool haveReference = std::any_of(stems.begin(), stems.end(), [](const Stem& s) { return s.hasReference; });
  const int service = juce::jlimit(0, (int)pulse::promix::profiles().size() - 1, settingsFile.getValue("service", "0").getIntValue());
  // Optional operator reference mix (a rendered WAV): loudness, dynamics and tonal balance only.
  pulse::promix::Reference refMix; juce::String refMixNote;
  if (auto rf = folder.getChildFile("reference-mix.wav"); rf.existsAsFile()) {
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(rf));
    if (r && r->lengthInSamples < (juce::int64)(r->sampleRate * 60 * 90)) {
      juce::AudioBuffer<float> b(2, (int)r->lengthInSamples); r->read(&b, 0, (int)r->lengthInSamples, 0, true, r->numChannels > 1);
      if (r->numChannels == 1) b.copyFrom(1, 0, b, 0, 0, b.getNumSamples());
      refMix = pulse::promix::analyseReference(b.getReadPointer(0), b.getReadPointer(1), (size_t)b.getNumSamples(), r->sampleRate);
      refMixNote = refMix.valid ? juce::String("reference-mix.wav analysed") : "reference-mix.wav not usable: " + juce::String(refMix.error);
    } else refMixNote = "reference-mix.wav could not be read";
  }
  for (auto& s : stems) if (s.audio.getNumSamples() < length) s.audio.setSize(2, length, true, true);

  // --- Run the engine at 15 Hz on the stems' meters ---
  Engine engine; engine.resize((int)stems.size());
  engine.settings.profile = juce::jlimit(0, 3, settingsFile.getValue("profile", "0").getIntValue());
  const auto strength = settingsFile.getValue("strength", "balanced").toLowerCase();
  engine.settings.strength = strength == "gentle" ? Strength::Gentle : strength == "strong" ? Strength::Strong : Strength::Balanced;
  const int hop = (int)std::lround(rate / 15.0), frames = length / hop + 1;
  std::vector<ChannelInput> in(stems.size());
  std::vector<std::vector<float>> offsets(stems.size(), std::vector<float>((size_t)frames, 0.f));
  std::vector<std::vector<float>> level(stems.size(), std::vector<float>((size_t)frames, -120.f));
  std::vector<std::vector<int>> content(stems.size(), std::vector<int>((size_t)frames, 0));
  auto meter = [&](size_t i, int f) {
    const int start = f * hop, n = std::min(hop, length - start); float peak = 0;
    if (n > 0) for (int c = 0; c < 2; ++c) peak = std::max(peak, stems[i].audio.getMagnitude(c, start, n));
    return juce::Decibels::gainToDecibels(peak, -120.f);
  };
  // Optional: learn the operator's reference balance from the whole recording played at the
  // reference faders (as Learn would on the console during a rehearsal).
  if (haveReference && settingsFile.getValue("learn", "reference") == "reference") {
    Engine learner; learner.resize((int)stems.size()); learner.startLearning(0, frames / 15.0 + 1);
    for (int f = 0; f < frames; ++f) {
      for (size_t i = 0; i < stems.size(); ++i) { auto& c = in[i]; c = {}; c.name = stems[i].name.toStdString(); c.role = stems[i].role; c.peakDb = meter(i, f); c.levelDb = c.peakDb - 3.f; c.faderDb = stems[i].referenceDb; }
      MixInput mix; mix.now = f / 15.0; learner.step(in, mix, 1.0 / 15.0);
    }
    MixInput end; end.now = frames / 15.0 + 2; learner.step(in, end, 1.0 / 15.0);   // closes the learning window
    for (size_t i = 0; i < stems.size(); ++i) engine.config[i] = learner.config[i];
  }
  engine.start(Mode::Live);
  int moves = 0, reversals = 0, noiseRaises = 0; float maxRate = 0, maxCut = 0, maxRaise = 0, maxDuck = 0;
  std::vector<int> lastDir(stems.size(), 0);
  const auto t0 = std::chrono::steady_clock::now();
  for (int f = 0; f < frames; ++f) {
    for (size_t i = 0; i < stems.size(); ++i) { auto& c = in[i]; c = {}; c.name = stems[i].name.toStdString(); c.role = stems[i].role; c.peakDb = meter(i, f); c.levelDb = c.peakDb - 3.f; c.faderDb = stems[i].manualDb; level[i][(size_t)f] = c.levelDb; }
    MixInput mix; mix.now = f / 15.0;
    std::vector<float> before; for (int i = 0; i < engine.size(); ++i) before.push_back(engine.appliedDb(i));
    engine.step(in, mix, 1.0 / 15.0);
    for (size_t i = 0; i < stems.size(); ++i) {
      const float o = engine.appliedDb((int)i), d = o - before[i];
      offsets[i][(size_t)f] = o; content[i][(size_t)f] = (int)engine.states()[i].content;
      maxRate = std::max(maxRate, std::abs(d) * 15.f); maxCut = std::min(maxCut, o); maxRaise = std::max(maxRaise, o); maxDuck = std::min(maxDuck, engine.states()[i].duckDb);
      if (std::abs(d) > 1e-4f) ++moves;
      const int dir = d > 1e-4f ? 1 : d < -1e-4f ? -1 : 0;
      if (dir) { if (lastDir[i] && dir != lastDir[i]) ++reversals; lastDir[i] = dir; }
      const auto ct = engine.states()[i].content;
      if (d > 1e-4f && (ct == Content::Silent || ct == Content::Noise)) ++noiseRaises;
    }
  }
  const double engineMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

  // --- Phase 5: band power per stem at 5 Hz (FFT), recognition without the role ---
  const int aHop = 3, aFrames = frames / aHop + 1;
  std::vector<std::vector<pulse::promix::Bands>> bands(stems.size(), std::vector<pulse::promix::Bands>((size_t)aFrames));
  std::vector<pulse::promix::Source> recognised(stems.size(), pulse::promix::Source::Unknown); std::vector<float> recognisedConfidence(stems.size(), 0.f);
  {
    pulse::spectrum::Analyzer fft; std::vector<float> mono((size_t)pulse::spectrum::fftSize);
    for (size_t i = 0; i < stems.size(); ++i) {
      pulse::promix::Tracker tr; std::map<int, float> votes;
      for (int a = 0; a < aFrames; ++a) {
        const int start = a * aHop * hop; if (start + pulse::spectrum::fftSize > length) break;
        for (int k = 0; k < pulse::spectrum::fftSize; ++k) mono[(size_t)k] = .5f * (stems[i].audio.getSample(0, start + k) + stems[i].audio.getSample(1, start + k));
        const auto res = fft.analyze(mono.data(), pulse::spectrum::fftSize, rate);
        for (int b = 0; b < pulse::promix::bandCount; ++b) bands[i][(size_t)a][(size_t)b] = res.valid ? res.power[(size_t)b] : 0.f;
        const float crest = res.valid && res.meanSquare > 1e-10f && res.peak > 0.f ? 20.f * std::log10(res.peak) - 10.f * std::log10(res.meanSquare) : -1.f;
        for (int k = 0; k < aHop && a * aHop + k < frames; ++k) tr.push(meter(i, a * aHop + k), bands[i][(size_t)a], true, k == 0 ? crest : -1.f);
        if (tr.samples() >= 45 && a % 15 == 0) { const auto r = pulse::promix::recognise(tr.features(pulse::promix::general, 0.f, false)); if (r.source != pulse::promix::Source::Unknown) votes[(int)r.source] += r.confidence; }
      }
      float best = 0, total = 0; for (auto& [src, w] : votes) { total += w; if (w > best) { best = w; recognised[i] = (pulse::promix::Source)src; } }
      recognisedConfidence[i] = total > 0 ? best / total : 0.f;
    }
  }
  // --- Render the three mixes ---
  auto render = [&](int which) {   // 0 manual, 1 AI, 2 reference
    juce::AudioBuffer<float> mix(2, length); mix.clear();
    for (size_t i = 0; i < stems.size(); ++i) {
      const float base = which == 2 ? stems[i].referenceDb : stems[i].manualDb;
      for (int s = 0; s < length; ++s) {
        float db = base;
        if (which == 1) { const int f = s / hop; const float a = offsets[i][(size_t)std::max(0, f - 1)], b = offsets[i][(size_t)std::min(frames - 1, f)]; db += a + (b - a) * (float)(s - f * hop) / (float)hop; }
        const float g = juce::Decibels::decibelsToGain(db);
        mix.addSample(0, s, stems[i].audio.getSample(0, s) * g); mix.addSample(1, s, stems[i].audio.getSample(1, s) * g);
      }
    }
    return mix;
  };
  struct Measured { float integrated = -100, lra = 0, peak = 0, vocalToRest = 0, choirSpread = 0, restDuringVoice = 0, restWithoutVoice = 0;
                    float clarity = -1, voiceMaskedPercent = 0, tonalError = 0, plr = 0; int clipped = 0; };
  auto measure = [&](const juce::AudioBuffer<float>& mix, int which) {
    Measured m; pulse::LoudnessMeter lm(false); lm.reset(rate);
    std::vector<float> st; const int block = (int)rate / 10;
    for (int s = 0; s < length; s += block) { const int n = std::min(block, length - s); lm.process(mix.getReadPointer(0, s), mix.getReadPointer(1, s), n); if (s > rate * 3) st.push_back(lm.getShortTerm()); }
    m.integrated = lm.getIntegrated(); m.peak = juce::Decibels::gainToDecibels(std::max(mix.getMagnitude(0, 0, length), mix.getMagnitude(1, 0, length)), -120.f);
    std::vector<float> gated; for (float v : st) if (v > m.integrated - 20.f && v > -70.f) gated.push_back(v);
    if (gated.size() > 10) { std::sort(gated.begin(), gated.end()); m.lra = gated[gated.size() * 95 / 100] - gated[gated.size() / 10]; }
    // Balance measures from the stems' post-gain levels per frame.
    double vr = 0; int vrN = 0; double during = 0, without = 0; int dN = 0, wN = 0; double spread = 0; int sN = 0;
    for (int f = 0; f < frames; ++f) {
      double voice = 0, rest = 0; std::vector<float> choir;
      for (size_t i = 0; i < stems.size(); ++i) {
        if (level[i][(size_t)f] < -60.f) continue;
        const float gain = (which == 2 ? stems[i].referenceDb : stems[i].manualDb) + (which == 1 ? offsets[i][(size_t)f] : 0.f);
        const double p = std::pow(10.0, (level[i][(size_t)f] + gain) / 10.0);
        if (voiceRole(stems[i].role)) voice += p; else rest += p;
        if (stems[i].role == backingVocal) choir.push_back(level[i][(size_t)f] + gain);
      }
      if (voice > 0 && rest > 0) { vr += dbOf(voice) - dbOf(rest); ++vrN; during += dbOf(rest); ++dN; }
      else if (rest > 0) { without += dbOf(rest); ++wN; }
      if (choir.size() >= 2) { float mean = 0; for (float v : choir) mean += v; mean /= (float)choir.size(); float var = 0; for (float v : choir) var += (v - mean) * (v - mean); spread += std::sqrt(var / choir.size()); ++sN; }
    }
    m.vocalToRest = vrN ? (float)(vr / vrN) : 0.f; m.choirSpread = sN ? (float)(spread / sN) : 0.f;
    m.restDuringVoice = dN ? (float)(during / dN) : 0.f; m.restWithoutVoice = wN ? (float)(without / wN) : 0.f;
    // Phase 5: clarity and competing frequencies from the stems' bands at their gains in this mix.
    {
      double cl = 0; int clN = 0, masked = 0, voiced = 0;
      std::vector<pulse::promix::ChannelView> view(stems.size());
      for (int a = 0; a < aFrames; ++a) {
        const int f = std::min(frames - 1, a * aHop);
        for (size_t i = 0; i < stems.size(); ++i) {
          auto& v = view[i]; v.name = stems[i].name.toStdString(); v.priority = voiceRole(stems[i].role) ? 4 : 3;
          auto& ft = v.features; ft = {}; ft.power = bands[i][(size_t)a]; ft.fine = true; ft.peakDb = level[i][(size_t)f] + 3.f; ft.rmsDb = level[i][(size_t)f];
          ft.role = stems[i].role == keys ? pulse::promix::keysGuitar : stems[i].role; ft.faderDb = (which == 2 ? stems[i].referenceDb : stems[i].manualDb) + (which == 1 ? offsets[i][(size_t)f] : 0.f);
          v.recognition = pulse::promix::recognise(ft);
        }
        const int voice = pulse::promix::leadingVoice(view);
        if (voice >= 0) { const float c = pulse::promix::clarityIndex(view, voice); if (c >= 0) { cl += c; ++clN; } ++voiced;
          for (const auto& c : pulse::promix::maskingConflicts(view)) if (c.severity >= .15f && c.masked == voice) { ++masked; break; } }
      }
      m.clarity = clN ? (float)(cl / clN) : -1.f; m.voiceMaskedPercent = voiced ? 100.f * (float)masked / (float)voiced : 0.f;
      const auto ref = pulse::promix::analyseReference(mix.getReadPointer(0), mix.getReadPointer(1), (size_t)length, rate);
      pulse::promix::Bands target = refMix.valid ? refMix.tonal : pulse::promix::Bands{};
      if (!refMix.valid) { pulse::promix::Bands tp{}; for (int b = 0; b < pulse::promix::bandCount; ++b) tp[(size_t)b] = pulse::promix::dbToPower(pulse::promix::profile(service).tonal[(size_t)b]); target = pulse::promix::normaliseTonal(tp); }
      if (ref.valid) { m.tonalError = pulse::promix::compareTonal(ref.tonal, target).errorDb; m.plr = ref.plrDb; }
      for (int c = 0; c < 2; ++c) { const float* x = mix.getReadPointer(c); for (int k = 0; k < length; ++k) if (std::abs(x[k]) >= .999f) ++m.clipped; }
    }
    return m;
  };
  juce::StringArray names{"Manual mix", "AI-balanced mix"}; if (haveReference) names.add("Reference mix");
  std::vector<juce::AudioBuffer<float>> mixes; std::vector<Measured> measured;
  for (int k = 0; k < names.size(); ++k) { mixes.push_back(render(k)); measured.push_back(measure(mixes.back(), k)); }
  // Balance error against the reference (per stem, active frames).
  // Balance error against the reference: per-stem level difference over the stem's active frames,
  // with the overall level difference removed (balance shape only); silent and noise-only stems
  // are left out.
  auto errorVsReference = [&](int which) {
    if (!haveReference) return 0.f; std::vector<double> d;
    for (size_t i = 0; i < stems.size(); ++i) { if (!stems[i].hasReference) continue; double acc = 0; int k = 0, noisy = 0;
      for (int f = 0; f < frames; ++f) if (level[i][(size_t)f] > -60.f) { acc += (stems[i].manualDb + (which == 1 ? offsets[i][(size_t)f] : 0.f)) - stems[i].referenceDb; ++k; if (content[i][(size_t)f] == (int)Content::Noise) ++noisy; }
      if (k > frames / 20 && noisy * 2 < k) d.push_back(acc / k); }
    if (d.empty()) return 0.f; double mean = 0; for (double v : d) mean += v; mean /= (double)d.size();
    double sum = 0; for (double v : d) sum += (v - mean) * (v - mean); return (float)std::sqrt(sum / (double)d.size());
  };
  // Loudness-matched blind files.
  outFolder.createDirectory();
  std::vector<int> order(names.size()); for (int k = 0; k < names.size(); ++k) order[(size_t)k] = k;
  std::mt19937 rng((unsigned)juce::Time::currentTimeMillis()); std::shuffle(order.begin(), order.end(), rng);
  juce::String key; juce::WavAudioFormat wav;
  for (int k = 0; k < names.size(); ++k) {
    const int which = order[(size_t)k]; auto buffer = mixes[(size_t)which];
    const float gain = measured[(size_t)which].integrated > -70.f ? juce::Decibels::decibelsToGain(-23.f - measured[(size_t)which].integrated) : 1.f;
    buffer.applyGain(gain);
    const auto label = juce::String::charToString((juce::juce_wchar)('A' + k));
    auto file = outFolder.getChildFile("Mix " + label + ".wav"); file.deleteFile();
    if (auto os = std::unique_ptr<juce::OutputStream>(file.createOutputStream())) {
      std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), rate, 2, 24, {}, 0));
      if (w) { os.release(); w->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples()); }
    }
    key << "Mix " << label << " = " << names[which] << juce::String::formatted(" (matched by %+.1f dB)\n", juce::Decibels::gainToDecibels(gain));
  }
  outFolder.getChildFile("KEY - open after listening.txt").replaceWithText(key);
  // Report.
  auto* root = new juce::DynamicObject(); juce::var json(root);
  root->setProperty("stems", (int)stems.size()); root->setProperty("seconds", length / rate); root->setProperty("profile", profiles()[(size_t)engine.settings.profile].name);
  root->setProperty("strength", strengthName(engine.settings.strength)); root->setProperty("engineMsTotal", engineMs); root->setProperty("engineUsPerTick", engineMs * 1000.0 / frames);
  juce::Array<juce::var> mixesJson;
  juce::String t; t << "# AI Mix comparison\n\nFolder: `" << folder.getFullPathName() << "`, " << (int)stems.size() << " stems, " << juce::String(length / rate, 1) << " s, profile " << profiles()[(size_t)engine.settings.profile].name << ", " << strengthName(engine.settings.strength) << ".\n\n";
  t << "| Mix | Integrated LUFS (before matching) | LRA (LU) | Sample peak (dBFS) | Vocal over the rest (dB) | Choir spread (dB) | Accompaniment with / without voice (dB) | Balance-shape error vs reference (dB) |\n| --- | --- | --- | --- | --- | --- | --- | --- |\n";
  for (int k = 0; k < names.size(); ++k) {
    const auto& m = measured[(size_t)k]; const float err = k == 2 ? 0.f : errorVsReference(k);
    t << "| " << names[k] << " | " << juce::String(m.integrated, 1) << " | " << juce::String(m.lra, 1) << " | " << juce::String(m.peak, 1) << " | " << juce::String(m.vocalToRest, 1) << " | " << juce::String(m.choirSpread, 1)
      << " | " << juce::String(m.restDuringVoice, 1) << " / " << juce::String(m.restWithoutVoice, 1) << " | " << (haveReference ? juce::String(err, 2) : juce::String("-")) << " |\n";
    auto* o = new juce::DynamicObject(); o->setProperty("name", names[k]); o->setProperty("integratedLufs", m.integrated); o->setProperty("lra", m.lra); o->setProperty("samplePeakDb", m.peak);
    o->setProperty("vocalOverRestDb", m.vocalToRest); o->setProperty("choirSpreadDb", m.choirSpread); o->setProperty("restDuringVoiceDb", m.restDuringVoice); o->setProperty("restWithoutVoiceDb", m.restWithoutVoice);
    if (haveReference && k < 2) o->setProperty("balanceErrorVsReferenceDb", err);
    mixesJson.add(juce::var(o));
  }
  root->setProperty("mixes", mixesJson);
  // Phase 5 table.
  t << "\n| Mix | Vocal clarity index (0-1) | Time the leading voice is masked (%) | Tonal balance error vs " << (refMix.valid ? "reference-mix.wav" : juce::String("profile '") + pulse::promix::profile(service).name + "'") << " (dB) | Peak-to-loudness (dB) | Clipped samples |\n| --- | --- | --- | --- | --- | --- |\n";
  for (int k = 0; k < names.size(); ++k) { const auto& m = measured[(size_t)k];
    t << "| " << names[k] << " | " << (m.clarity >= 0 ? juce::String(m.clarity, 3) : juce::String("-")) << " | " << juce::String(m.voiceMaskedPercent, 1) << " | " << juce::String(m.tonalError, 1) << " | " << juce::String(m.plr, 1) << " | " << m.clipped << " |\n";
    auto& o = mixesJson.getReference(k); if (auto* d = o.getDynamicObject()) { d->setProperty("clarityIndex", m.clarity); d->setProperty("voiceMaskedPercent", m.voiceMaskedPercent); d->setProperty("tonalErrorDb", m.tonalError); d->setProperty("plrDb", m.plr); d->setProperty("clippedSamples", m.clipped); } }
  root->setProperty("mixes", mixesJson);
  if (refMix.valid) { t << "\nreference-mix.wav: " << juce::String(refMix.integratedLufs, 1) << " LUFS integrated, LRA " << juce::String(refMix.lraLu, 1) << " LU, peak-to-loudness " << juce::String(refMix.plrDb, 1) << " dB, " << refMix.clippedSamples << " clipped samples.\n";
    auto* rj = new juce::DynamicObject(); rj->setProperty("integratedLufs", refMix.integratedLufs); rj->setProperty("lra", refMix.lraLu); rj->setProperty("plrDb", refMix.plrDb); rj->setProperty("clippedSamples", refMix.clippedSamples); root->setProperty("referenceMix", juce::var(rj)); }
  else if (refMixNote.isNotEmpty()) t << "\n" << refMixNote << "\n";
  t << "\nClarity index: importance-weighted voice-to-accompaniment ratio per band (ANSI S3.5 octave weights), not a calibrated SII and not a listening result.\n";
  // Recognition without the role, against the role word / file name.
  { int known = 0, agree = 0; juce::Array<juce::var> rec;
    t << "\n| Stem | Expected (role / name) | Recognised without role | Vote share |\n| --- | --- | --- | --- |\n";
    for (size_t i = 0; i < stems.size(); ++i) { const auto exp = expectedSource(stems[i].word); if (exp != pulse::promix::Source::Unknown) { ++known; if (exp == recognised[i]) ++agree; }
      t << "| " << stems[i].name << " | " << pulse::promix::sourceName(exp) << " | " << pulse::promix::sourceName(recognised[i]) << " | " << juce::String(juce::roundToInt(recognisedConfidence[i] * 100)) << "% |\n";
      auto* o = new juce::DynamicObject(); o->setProperty("stem", stems[i].name); o->setProperty("expected", pulse::promix::sourceName(exp)); o->setProperty("recognised", pulse::promix::sourceName(recognised[i])); rec.add(juce::var(o)); }
    t << "\nRecognition agreement: " << agree << " of " << known << " stems with a known source.\n";
    root->setProperty("recognition", rec); root->setProperty("recognitionAgreement", known ? (double)agree / known : 0.0); }
  auto* st = new juce::DynamicObject(); st->setProperty("maxRateDbPerS", maxRate); st->setProperty("maxCutDb", maxCut); st->setProperty("maxRaiseDb", maxRaise); st->setProperty("maxDuckDb", maxDuck);
  st->setProperty("directionChangesPerMinute", reversals / std::max(1.0 / 60.0, length / rate / 60.0)); st->setProperty("raisesOnSilentOrNoise", noiseRaises); root->setProperty("stability", juce::var(st));
  t << "\nAI movement: max rate " << juce::String(maxRate, 2) << " dB/s, largest cut " << juce::String(maxCut, 1) << " dB, largest raise " << juce::String(maxRaise, 1) << " dB, deepest ducking " << juce::String(maxDuck, 1)
    << " dB, " << juce::String(reversals / std::max(1.0 / 60.0, length / rate / 60.0), 2) << " direction changes per minute, " << noiseRaises << " raises on silent or noise-only frames. Engine "
    << juce::String(engineMs * 1000.0 / frames, 1) << " us per 15 Hz tick.\n\n";
  t << "| Stem | Role | Manual dB | Reference dB | AI offset mean / min / max (dB) | Content (last) | Direction changes |\n| --- | --- | --- | --- | --- | --- | --- |\n";
  for (size_t i = 0; i < stems.size(); ++i) {
    double mean = 0; int n = 0; float lo = 0, hi = 0, prev = 0; int rev = 0, dir = 0;
    for (int f = 0; f < frames; ++f) { const float o = offsets[i][(size_t)f]; if (level[i][(size_t)f] > -60.f) { mean += o; ++n; } lo = std::min(lo, o); hi = std::max(hi, o);
      const float d = o - prev; prev = o; const int nd = d > 1e-4f ? 1 : d < -1e-4f ? -1 : 0; if (nd) { if (dir && nd != dir) ++rev; dir = nd; } }
    static const char* roleNames[] = {"", "general", "lead", "speech", "choir", "drums", "bass", "keys"};
    t << "| " << stems[i].name << " | " << roleNames[juce::jlimit(1, 7, stems[i].role)] << " | " << juce::String(stems[i].manualDb, 1) << " | " << (stems[i].hasReference ? juce::String(stems[i].referenceDb, 1) : juce::String("-"))
      << " | " << juce::String(n ? mean / n : 0.0, 1) << " / " << juce::String(lo, 1) << " / " << juce::String(hi, 1) << " | " << contentName((Content)content[i][(size_t)frames - 1]) << " | " << rev << " |\n";
  }
  t << "\n";
  t << "Files `Mix A/B/C.wav` are loudness-matched to -23 LUFS integrated and named blind; the key is in `KEY - open after listening.txt`.\n\n";
  t << "**Objective measurements do not approve a mix. Listen to A/B/C on the show monitors before opening the key and fill in `LISTENING_SHEET.md`.**\n";
  outFolder.getChildFile("report.md").replaceWithText(t); outFolder.getChildFile("metrics.json").replaceWithText(juce::JSON::toString(json));
  juce::String sheet; sheet << "# Loudness-matched listening sheet\n\nListener: ________  Date: ________  Monitors / room: ________\n\nListen to each mix in full before opening the key. Score 1 (poor) to 5 (excellent); note times of problems.\n\n";
  sheet << "| Criterion | Mix A | Mix B | Mix C | Notes |\n| --- | --- | --- | --- | --- |\n";
  for (auto c : {"Vocal intelligibility", "Instrumental presence", "Choir balance", "Musical dynamics kept", "Stability (no pumping or hunting)", "Noise (nothing raised that should stay low)", "Ducking not excessive", "Overall preference"}) sheet << "| " << c << " | | | | |\n";
  sheet << "\nApproved for live use (AI-balanced mix): yes / no / with changes: ____________________\n";
  outFolder.getChildFile("LISTENING_SHEET.md").replaceWithText(sheet);
  out.text = t; out.json = json; return out;
}

}  // namespace pulse::aimix::compare
