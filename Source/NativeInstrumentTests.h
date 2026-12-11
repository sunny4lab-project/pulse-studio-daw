#pragma once
// Phase 9 native instrument regression tests (INST-P9-01, docs/NATIVE_INSTRUMENTS.md). Every check runs the real code:
// the plugin's processBlock with MIDI, the rack slot (LiveInstrument) and the Engine's MIDI router, the sound library
// on a temporary folder, project save / reopen through the app, and the Engine callback. Engines are heap-allocated.
//  testNativePlayback      all eight instruments play, stay finite and in range, and fall silent after release; they
//                          load through the plugin format, the rack slot and the plugin browser list
//  testNativePolyphony     polyphony limit and voice stealing without clicks, 64-voice piano, re-strikes, organ
//                          full polyphony, mono legato with glide and last-note priority
//  testNativeExpression    velocity, pitch bend, mod wheel vibrato, sustain / sostenuto / soft pedals, expression,
//                          channel and polyphonic aftertouch, all notes off / all sound off
//  testNativeOrgan         drawbar registrations, foldback, single-trigger percussion, key click, rotary speeds and
//                          the mod wheel switch, velocity independence, swell pedal
//  testSamplerImport       WAV, AIFF and FLAC import (mono / stereo, 44.1 / 48 kHz), name-based mapping, velocity
//                          layers, sample-rate correct pitch, bad files refused
//  testSamplerMapping      key and velocity zones, round robin, loop points, trim, preview, waveform peaks, zone
//                          editing in the sampler editor
//  testDrumSampler         generated kit, choke groups, one-shots, round-robin snare, felt-keys velocity layers
//  testSoundLibrary        factory worship presets, categories, search, favorites, user presets, library import,
//                          every factory preset loads and sounds
//  testPresetSwitching     fast switching (next block), tails and sustained notes preserved, level continuity,
//                          program change, rapid switching without stuck notes, sample map lifetime
//  testKeyboardLayering    splits, layers, velocity windows, transpose, note-offs across changes, channel
//                          assignments, slot volume, all eight slots, performance sets, templates, program change
//  testNativeRecall        project save / reopen (format 19 only when used), identical playback, strict loading
//  testNativeCpuLoad       realtime cost of every instrument under heavy polyphony
//  testNativeAudioSafety   no allocations or frees in processBlock, MIDI fuzzing, panic, finite bounded output,
//                          smooth level changes, unload while playing
//  testNativeIsolation     native instruments, previews and preset switching leave Main, Broadcast and Control
//                          Room outputs bit-identical
#include "TestDiagnostics.h"
#include "AllocationProbe.h"
#include "InstrumentProject.h"
#include "Pages/SoundLibraryPanel.h"
#include "BroadcastPdcTests.h"
#include "AudioEditingTests.h"

namespace pulse {
namespace nativetest {
using namespace native;
using juce::String;
constexpr double fs = 48000.0; constexpr int block = 256;

struct Rig {
  std::unique_ptr<NativeInstrumentPlugin> p; juce::AudioBuffer<float> buf{2, block}; juce::MidiBuffer midi; std::vector<float> L, R;
  explicit Rig(Type t) : p(std::make_unique<NativeInstrumentPlugin>(t)) { p->prepareToPlay(fs, block); midi.ensureSize(4096); }
  explicit Rig(const Preset& preset) : Rig(preset.type) { p->applyPreset(preset); }
  void set(int i, float v) { p->getParameters()[i]->setValueNotifyingHost(toNormalised(i, v)); }
  void send(const juce::MidiMessage& m, int at = 0) { midi.addEvent(m, at); }
  void on(int key, int vel = 100, int ch = 1) { send(juce::MidiMessage::noteOn(ch, key, (juce::uint8)vel)); }
  void off(int key, int ch = 1) { send(juce::MidiMessage::noteOff(ch, key)); }
  void cc(int n, int v, int ch = 1) { send(juce::MidiMessage::controllerEvent(ch, n, v)); }
  void run(int blocks = 1) { for (int b = 0; b < blocks; ++b) { p->processBlock(buf, midi); midi.clear(); for (int i = 0; i < block; ++i) { L.push_back(buf.getSample(0, i)); R.push_back(buf.getSample(1, i)); } } }
  void seconds(double s) { run((int)std::ceil(s * fs / block)); }
  size_t now() const { return L.size(); }
  void clear() { L.clear(); R.clear(); }
  // renders until both engines are idle (or `limit` seconds); returns seconds taken
  double untilSilent(double limit = 15) { int n = 0; const int max = (int)(limit * fs / block); while (n < max && !(p->engine(0).silent() && p->engine(1).silent())) { run(); ++n; } return n * block / fs; }
};
inline float rms(const std::vector<float>& x, size_t a, size_t b) { b = std::min(b, x.size()); if (b <= a) return 0.f; double s = 0; for (size_t i = a; i < b; ++i) s += (double)x[i] * x[i]; return (float)std::sqrt(s / (double)(b - a)); }
inline float peakOf(const std::vector<float>& x, size_t a = 0, size_t b = SIZE_MAX) { b = std::min(b, x.size()); float p = 0; for (size_t i = a; i < b; ++i) p = std::max(p, std::abs(x[i])); return p; }
inline bool finite(const std::vector<float>& x) { for (auto v : x) if (!std::isfinite(v)) return false; return true; }
inline float maxStep(const std::vector<float>& x, size_t a, size_t b) { b = std::min(b, x.size()); float m = 0; for (size_t i = a + 1; i < b; ++i) m = std::max(m, std::abs(x[i] - x[i - 1])); return m; }
// Frequency from positive-going zero crossings (linear interpolation).
inline double freq(const std::vector<float>& x, size_t a, size_t b) {
  b = std::min(b, x.size()); double first = -1, last = -1; int n = 0;
  for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) { const double t = (double)(i - 1) + x[i - 1] / (x[i - 1] - x[i]); if (first < 0) first = t; last = t; ++n; }
  return n < 2 ? 0 : (n - 1) * fs / (last - first);
}
inline double goertzel(const std::vector<float>& x, size_t a, size_t b, double hz) {
  b = std::min(b, x.size()); const double w = 2 * dsp::pi * hz / fs, c = 2 * std::cos(w); double s1 = 0, s2 = 0;
  for (size_t i = a; i < b; ++i) { const double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
  return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double)std::max<size_t>(1, b - a);
}
// Clean sine synth: one sine oscillator, filter open, no effects.
inline Preset sine(Type t = Type::PolySynth) {
  Preset p; p.type = t; p.name = "Test sine"; p.values = typeDefaults(t);
  auto& v = p.values; v[P::Osc1Wave] = 3; v[P::OscMix] = 0; v[P::Sub] = 0; v[P::Noise] = 0; v[P::Unison] = 1; v[P::Cutoff] = 20000; v[P::FilterEnv] = 0; v[P::Drive] = 0;
  v[P::ChorusMix] = 0; v[P::ReverbMix] = 0; v[P::DelayMix] = 0; v[P::Tremolo] = 0; v[P::Attack] = .002f; v[P::Sustain] = 1; v[P::Release] = .05f; v[P::Vibrato] = 0; v[P::Character] = 0; v[P::Width] = 0;
  v[P::Velocity] = 1; v[P::Aftertouch] = 0; v[P::Glide] = 0; return p;
}
inline Preset dryOrgan(const char* bars) {
  Preset p; p.type = Type::Organ; p.name = "Test organ"; p.values = typeDefaults(Type::Organ);
  for (int i = 0; i < 9; ++i) p.values[(size_t)(P::Draw16 + i)] = (float)(bars[i] - '0');
  p.values[P::RotaryMix] = 0; p.values[P::VibChorus] = 0; p.values[P::Drive] = 0; p.values[P::ReverbMix] = 0; p.values[P::Click] = 0; return p;
}
inline juce::AudioBuffer<float> tone(int channels, int frames, double hz, double rate, float amp = .5f) {
  juce::AudioBuffer<float> b(channels, frames);
  for (int c = 0; c < channels; ++c) for (int i = 0; i < frames; ++i) b.setSample(c, i, amp * (float)std::sin(2 * dsp::pi * hz * i / rate));
  return b;
}
inline bool writeAudio(juce::AudioFormat& format, const juce::File& f, const juce::AudioBuffer<float>& b, double rate, int bits) {
  f.deleteFile(); auto stream = f.createOutputStream(); if (!stream) return false;
  std::unique_ptr<juce::AudioFormatWriter> w(format.createWriterFor(stream.get(), rate, (unsigned)b.getNumChannels(), bits, {}, 0)); if (!w) return false; stream.release();
  return w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
inline SamplePtr made(const String& name, std::vector<float> data, double rate = fs) { auto d = std::make_shared<SampleData>(); d->name = name; d->source = "generated:test-" + name; d->rate = rate; d->left = std::move(data); return d; }
inline std::vector<float> sineData(double hz, double seconds, double rate = fs, double silenceFirst = 0) { std::vector<float> v((size_t)(seconds * rate)); for (size_t i = 0; i < v.size(); ++i) v[i] = i < silenceFirst * rate ? 0.f : .5f * (float)std::sin(2 * dsp::pi * hz * i / rate); return v; }
struct Dir { juce::File dir; Dir() { dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("pulse-native-test", ""); dir.createDirectory(); } ~Dir() { dir.deleteRecursively(); } juce::File file(const String& n) const { return dir.getChildFile(n); } };
}  // namespace nativetest

// ------------------------------------------------------------------------------------------------ playback
inline bool testNativePlayback() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  for (int t = 0; t < typeCount; ++t) {
    Rig r((Type)t);
    for (int k : {48, 52, 55, 60}) r.on(k, 100);
    if (t == (int)Type::Drums) { r.on(36); r.on(38); r.on(42); }
    r.seconds(.6); const size_t held = r.now();
    for (int k : {48, 52, 55, 60}) r.off(k);
    const double tail = r.untilSilent(20);
    const float pk = peakOf(r.L, 0, held), level = rms(r.L, 0, held);
    testLogLine(String("Native ") + typeName((Type)t) + ": peak " + String(juce::Decibels::gainToDecibels(pk), 1) + " dBFS, rms " + String(juce::Decibels::gainToDecibels(level), 1) + " dBFS, silent " + String(tail, 2) + " s after release");
    if (!finite(r.L) || !finite(r.R) || pk < .01f || pk > 1.2f || level < .002f) return fail(__LINE__);
    if (tail >= 20 || r.p->sounding.load() != 0) return fail(__LINE__);
    r.run(4); if (peakOf(r.L, r.now() - 4 * block) != 0.f) return fail(__LINE__);
  }
  // through the plugin format manager (as the rack, crash-safe helper and bounce helper do)
  juce::AudioPluginFormatManager formats; native::addFormat(formats); native::addFormat(formats);
  if (formats.getNumFormats() != 1) return fail(__LINE__);
  for (auto& d : native::descriptions()) {
    juce::String error; auto inst = formats.createPluginInstance(d, fs, block, error);
    if (!inst || error.isNotEmpty() || !inst->acceptsMidi() || inst->getTotalNumOutputChannels() != 2 || !native::asNative(inst.get())) return fail(__LINE__);
    juce::PluginDescription back; inst->fillInPluginDescription(back); if (!back.isDuplicateOf(d) || !back.isInstrument) return fail(__LINE__);
  }
  { juce::OwnedArray<juce::PluginDescription> found; native::NativeFormat f; f.findAllTypesForFile(found, "pulse-native:organ"); if (found.size() != 1 || f.fileMightContainThisPluginType("C:/Plugins/x.vst3")) return fail(__LINE__); }
  // in a rack slot (the existing eight-slot instrument rack)
  auto e = std::make_unique<Engine>();
  auto& slot = e->instrumentSlot(3);
  if (slot.load(e->pluginFormats, native::describe(Type::ElectricPiano), false).isNotEmpty() || !slot.loaded() || !slot.name().contains("Electric Piano")) return fail(__LINE__);
  slot.prepare(fs, block);
  auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
  slot.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 64, (juce::uint8)100).withTimeStamp(now()));
  float heard = 0; for (int k = 0; k < 40; ++k) { slot.render(block, false, 0); for (int i = 0; i < block; ++i) heard = std::max(heard, std::abs(slot.leftChannel()[i])); }
  if (heard < .01f) return fail(__LINE__);
  slot.panic(); for (int k = 0; k < 400; ++k) slot.render(block, false, 0);
  if (auto* p = native::asNative(slot.instance()); !p || p->sounding.load() != 0) return fail(__LINE__);
  // the instrument browser always lists the built-in instruments
  if (native::descriptions().size() != typeCount) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ polyphony
inline bool testNativePolyphony() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  { auto pr = sine(); pr.values[P::Polyphony] = 8; Rig r(pr);
    for (int k = 0; k < 8; ++k) r.on(60 + k, 90);
    r.run(20); const size_t before = r.now();
    for (int k = 8; k < 12; ++k) r.on(60 + k, 90);
    r.run(20);
    if (r.p->engine(r.p->activeEngine).activeVoices() != 8) return fail(__LINE__);
    // stealing fades the oldest voice over 5 ms: no step larger than the voices' own waveform slope
    const float step = maxStep(r.L, before, r.now()), normal = maxStep(r.L, before - 2000, before);
    testLogLine("Native polyphony: 8-voice limit with 4 stolen notes, largest step " + String(step, 4) + " (held chord " + String(normal, 4) + ")");
    if (step > normal * 2.0f + .02f) return fail(__LINE__);
    for (int k = 0; k < 12; ++k) r.off(60 + k);
    r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__); }
  { Rig r(Type::Piano); for (int k = 0; k < 64; ++k) r.on(30 + k, 80); r.run(4);
    if (r.p->engine(r.p->activeEngine).activeVoices() != 64) return fail(__LINE__);
    if (!finite(r.L) || peakOf(r.L) > 1.2f) return fail(__LINE__);
    // repeated strikes of one key with the pedal down keep at most two ringing strikes per key
    for (int k = 0; k < 64; ++k) r.off(30 + k); r.cc(64, 127); r.run(); r.untilSilent(); r.clear();
    for (int n = 0; n < 6; ++n) { r.on(60, 100); r.run(2); r.off(60); r.run(2); }
    int ringing = 0; for (int k = 0; k < 2; ++k) ringing += r.p->engine(k).activeVoices();
    if (ringing > 2) return fail(__LINE__);
    r.cc(64, 0); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__); }
  { Rig r(dryOrgan("888000000")); for (int k = 36; k < 56; ++k) r.on(k); r.run(8);
    if (r.p->engine(r.p->activeEngine).heldKeys() != 20) return fail(__LINE__);
    for (int k = 36; k < 56; ++k) r.off(k); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__); }
  // mono legato bass with glide: one voice, glides between held notes, returns to the previous held note
  { auto pr = sine(Type::Bass); pr.values[P::Mono] = 1; pr.values[P::Glide] = .3f; pr.values[P::Polyphony] = 1; Rig r(pr);
    r.on(45); r.seconds(.3); const double f1 = freq(r.L, r.now() - 9600, r.now());
    r.on(57); r.run(8); const double mid = freq(r.L, r.now() - 1024, r.now()); r.seconds(.7); const double f2 = freq(r.L, r.now() - 9600, r.now());
    if (r.p->engine(r.p->activeEngine).activeVoices() != 1) return fail(__LINE__);
    r.off(57); r.seconds(.5); const double f3 = freq(r.L, r.now() - 9600, r.now());
    testLogLine("Native mono bass: A2 " + String(f1, 1) + " Hz, glide passes " + String(mid, 1) + " Hz, A3 " + String(f2, 1) + " Hz, back to " + String(f3, 1) + " Hz");
    if (std::abs(f1 - 110) > 1 || std::abs(f2 - 220) > 1.5 || std::abs(f3 - 110) > 1 || !(mid > 112 && mid < 218)) return fail(__LINE__);
    r.off(45); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ expression
inline bool testNativeExpression() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto loud = [](const Preset& p, int vel) { Rig r(p); r.on(60, vel); r.seconds(.3); return rms(r.L, 4800, r.now()); };
  { auto p = sine(); const float soft = loud(p, 30), hard = loud(p, 120); if (hard < soft * 3) return fail(__LINE__);
    p.values[P::Velocity] = 0; if (std::abs(loud(p, 30) - loud(p, 120)) > 1e-3f * loud(p, 120)) return fail(__LINE__); }
  { Rig r(sine()); r.send(juce::MidiMessage::pitchWheel(1, 16383)); r.on(69); r.seconds(.3); const double up = freq(r.L, 4800, r.now());
    r.send(juce::MidiMessage::pitchWheel(1, 0)); r.seconds(.3); const double down = freq(r.L, r.now() - 9600, r.now());
    testLogLine("Native pitch bend (2 st): " + String(up, 2) + " Hz up, " + String(down, 2) + " Hz down (A4 = 440)");
    if (std::abs(up - 440 * std::exp2(2 * 8191 / 8192.0 / 12)) > 1.5 || std::abs(down - 440 * std::exp2(-2 / 12.0)) > 1.5) return fail(__LINE__);
    r.set(P::BendRange, 12); r.run(); r.seconds(.2); if (std::abs(freq(r.L, r.now() - 6000, r.now()) - 220) > 1.5) return fail(__LINE__); }
  { auto p = sine(); p.values[P::Vibrato] = 1; p.values[P::LfoRate] = 5;
    auto spread = [&](int mod) { Rig r(p); r.cc(1, mod); r.on(69); r.seconds(.2); double lo = 1e9, hi = 0; for (int k = 0; k < 20; ++k) { r.run(4); const double f = freq(r.L, r.now() - 1024, r.now()); lo = std::min(lo, f); hi = std::max(hi, f); } return hi - lo; };
    const double flat = spread(0), wide = spread(127); testLogLine("Native mod wheel vibrato: " + String(flat, 2) + " Hz spread at 0, " + String(wide, 2) + " Hz at 127");
    if (flat > 1.0 || wide < 8.0) return fail(__LINE__); }
  // sustain pedal holds released notes; lifting it releases them (and the piano's dampers)
  for (auto t : {Type::Piano, Type::PolySynth, Type::ElectricPiano, Type::Multisample}) {
    Rig r(t); r.cc(64, 127); r.on(60); r.run(4); r.off(60); r.seconds(.5);
    if (rms(r.L, r.now() - 4800, r.now()) < 1e-4f || r.p->sounding.load() == 0) return fail(__LINE__);
    r.cc(64, 0); const double tail = r.untilSilent(); if (tail >= 15 || r.p->sounding.load() != 0) return fail(__LINE__);
  }
  // sostenuto: only the notes held when the pedal went down are kept
  { Rig r(sine()); r.on(60); r.run(); r.cc(66, 127); r.run(); r.off(60); r.on(64); r.run(4); r.off(64); r.seconds(.4);
    const auto& e = r.p->engine(r.p->activeEngine); if (e.activeVoices() != 1) return fail(__LINE__);
    r.cc(66, 0); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__); }
  // soft pedal (piano) and expression (all)
  { Rig a(Type::Piano), b(Type::Piano); b.cc(67, 127); a.on(60, 100); b.on(60, 100); a.seconds(.3); b.seconds(.3); if (rms(b.L, 0, b.now()) >= rms(a.L, 0, a.now()) * .95f) return fail(__LINE__); }
  { Rig r(sine()); r.on(60); r.seconds(.3); const float full = rms(r.L, r.now() - 4800, r.now()); r.cc(11, 40); r.seconds(.2); const float low = rms(r.L, r.now() - 4800, r.now());
    if (low > full * .2f) return fail(__LINE__); }
  // aftertouch opens the synth filter (channel and polyphonic)
  { auto p = sine(); p.values[P::Osc1Wave] = 0; p.values[P::Cutoff] = 400; p.values[P::Aftertouch] = 1; p.values[P::KeyTrack] = 0;
    auto bright = [&](int kind) { Rig r(p); r.on(48); r.run(); if (kind == 1) r.send(juce::MidiMessage::channelPressureChange(1, 127)); if (kind == 2) r.send(juce::MidiMessage::aftertouchChange(1, 48, 127)); r.seconds(.3);
      std::vector<float> d; for (size_t i = r.now() - 9600; i < r.now(); ++i) d.push_back(r.L[i] - r.L[i - 1]); return rms(d, 0, d.size()) / std::max(1e-6f, rms(r.L, r.now() - 9600, r.now())); };
    const float none = bright(0), channel = bright(1), poly = bright(2);
    testLogLine("Native aftertouch brightness: none " + String(none, 3) + ", channel " + String(channel, 3) + ", poly " + String(poly, 3));
    if (channel < none * 1.5f || poly < none * 1.5f) return fail(__LINE__); }
  // all notes off / all sound off
  { Rig r(Type::StringsPads); for (int k : {60, 64, 67}) r.on(k); r.seconds(1); r.cc(123, 0); const double t1 = r.untilSilent(); if (r.p->sounding.load() != 0 || t1 >= 15) return fail(__LINE__);
    for (int k : {60, 64, 67}) r.on(k); r.seconds(1); r.cc(120, 0); r.run(4); if (r.p->engine(r.p->activeEngine).activeVoices() != 0) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ organ
inline bool testNativeOrgan() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const double f0 = dsp::noteHz(57);   // A3 = 220 Hz
  auto spectrum = [&](const char* bars) { Rig r(dryOrgan(bars)); r.on(57); r.seconds(.4); const size_t a = r.now() - 9600, b = r.now(); return std::array<double, 4>{goertzel(r.L, a, b, f0 / 2), goertzel(r.L, a, b, f0), goertzel(r.L, a, b, f0 * 2), goertzel(r.L, a, b, f0 * 3)}; };
  { const auto eight = spectrum("008000000"), sixteen = spectrum("808000000"), four = spectrum("008800000");
    if (eight[1] < 10 * eight[0] || eight[1] < 10 * eight[2]) return fail(__LINE__);
    if (sixteen[0] < .3 * sixteen[1] || four[2] < .3 * four[1]) return fail(__LINE__); }
  { Rig r(dryOrgan("888000000")); r.on(57, 20); r.seconds(.3); const float soft = rms(r.L, r.now() - 4800, r.now());
    Rig s(dryOrgan("888000000")); s.on(57, 127); s.seconds(.3); const float hard = rms(s.L, s.now() - 4800, s.now()); if (std::abs(soft - hard) > hard * .01f) return fail(__LINE__); }
  // percussion: second harmonic at the attack decays; single trigger (no re-trigger while a key is held)
  { auto p = dryOrgan("888000000"); p.values[P::PercOn] = 1; Rig r(p); r.on(57); r.run(2); const double early = goertzel(r.L, 0, r.now(), f0 * 2);
    r.seconds(1.5); const double late = goertzel(r.L, r.now() - 4800, r.now(), f0 * 2); if (early < 3 * late) return fail(__LINE__);
    r.on(64); r.run(2); const double legato = goertzel(r.L, r.now() - 512, r.now(), dsp::noteHz(76));
    r.off(57); r.off(64); r.seconds(.3); r.on(64); r.run(2); const double fresh = goertzel(r.L, r.now() - 512, r.now(), dsp::noteHz(76));
    testLogLine("Native organ percussion: attack " + String(early, 5) + " vs 1.5 s " + String(late, 5) + "; legato key " + String(legato, 5) + " vs fresh " + String(fresh, 5));
    if (fresh < 3 * legato) return fail(__LINE__); }
  // key click
  { auto p = dryOrgan("888000000"); Rig a(p); p.values[P::Click] = 1; Rig b(p); a.on(57); b.on(57); a.run(1); b.run(1);
    std::vector<float> da, db; for (int i = 1; i < 240; ++i) { da.push_back(a.L[(size_t)i] - a.L[(size_t)i - 1]); db.push_back(b.L[(size_t)i] - b.L[(size_t)i - 1]); }
    testLogLine("Native key click: " + String(rms(db, 0, db.size()), 5) + " vs " + String(rms(da, 0, da.size()), 5));
    if (rms(db, 0, db.size()) < 1.5f * rms(da, 0, da.size())) return fail(__LINE__); }
  // rotary: slow / fast speeds with inertia, mod wheel switches to fast
  { auto p = dryOrgan("888000000"); p.values[P::RotaryMix] = 1; p.values[P::RotarySpeed] = 1; Rig r(p); r.on(57); r.seconds(3);
    const float slow = r.p->engine(r.p->activeEngine).rotorHz(); r.cc(1, 127); r.run(); const float justAfter = r.p->engine(r.p->activeEngine).rotorHz(); r.seconds(3); const float fast = r.p->engine(r.p->activeEngine).rotorHz();
    testLogLine("Native rotary: horn " + String(slow, 2) + " Hz slow, " + String(justAfter, 2) + " Hz just after the switch, " + String(fast, 2) + " Hz fast");
    if (std::abs(slow - .8f) > .1f || justAfter > 2.f || std::abs(fast - 6.8f) > .3f || !finite(r.L)) return fail(__LINE__); }
  // swell (expression) pedal
  { Rig r(dryOrgan("888000000")); r.on(57); r.seconds(.3); const float full = rms(r.L, r.now() - 4800, r.now()); r.cc(11, 64); r.seconds(.2); if (rms(r.L, r.now() - 4800, r.now()) > full * .35f) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ sampler import
inline bool testSamplerImport() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  Dir d; juce::WavAudioFormat wav; juce::AiffAudioFormat aiff; juce::FlacAudioFormat flac;
  if (!writeAudio(wav, d.file("Test_A4.wav"), tone(1, 44100, 440, 44100), 44100, 16)) return fail(__LINE__);
  if (!writeAudio(aiff, d.file("Test_A5_v1.aiff"), tone(2, 48000, 880, 48000), 48000, 24)) return fail(__LINE__);
  if (!writeAudio(flac, d.file("Test_A5_v2.flac"), tone(1, 48000, 880, 48000, .8f), 48000, 16)) return fail(__LINE__);
  d.file("notes.txt").replaceWithText("not audio"); d.file("Broken_C4.wav").replaceWithText("RIFF....WAVEfmt garbage");
  juce::String error;
  auto a = loadSample(d.file("Test_A4.wav"), error); auto b = loadSample(d.file("Test_A5_v1.aiff"), error); auto c = loadSample(d.file("Test_A5_v2.flac"), error);
  if (!a || !b || !c || a->rate != 44100 || a->frames() != 44100 || a->stereo() || !b->stereo() || b->frames() != 48000 || c->stereo()) return fail(__LINE__);
  if (std::abs(peakOf(c->left) - .8f) > .01f || std::abs(peakOf(b->right) - .5f) > .01f) return fail(__LINE__);
  if (loadSample(d.file("notes.txt"), error) || loadSample(d.file("Broken_C4.wav"), error) || error.isEmpty()) return fail(__LINE__);
  if (loadSample(d.file("Test_A4.wav"), error).get() != a.get()) return fail(__LINE__);   // cached: switching presets never re-reads files
  if (parseNoteName("C4") != 60 || parseNoteName("F#3") != 54 || parseNoteName("Db4") != 61 || parseNoteName("c-1") != 0 || parseNoteName("Kick") != -1) return fail(__LINE__);
  { auto n = parseSampleName("Piano_C#4_v3_rr2.wav"); if (n.root != 61 || n.layer != 3 || n.rr != 2) return fail(__LINE__); }
  { auto n = parseSampleName("Snare_38.wav"); if (n.root != 38 || n.layer != -1) return fail(__LINE__); }
  // mapping from names: roots, key ranges split between roots, velocity layers
  error.clear();
  auto map = mapFromFiles({d.file("Test_A4.wav"), d.file("Test_A5_v1.aiff"), d.file("Test_A5_v2.flac"), d.file("notes.txt")}, false, error);
  if (!map || map->zones.size() != 3) return fail(__LINE__);
  for (auto& z : map->zones) {
    if (z.sample.get() == a.get()) { if (z.root != 69 || z.keyLow != 0 || z.keyHigh != 75) return fail(__LINE__); }
    else if (z.root != 81 || z.keyLow != 76 || z.keyHigh != 127) return fail(__LINE__);
    else if (z.sample.get() == b.get() && (z.velLow != 1 || z.velHigh != 63)) return fail(__LINE__);
    else if (z.sample.get() == c.get() && (z.velLow != 64 || z.velHigh != 127)) return fail(__LINE__);
  }
  // import into the multisample player; pitch is right whatever the file's sample rate
  Rig r(Type::Multisample); r.set(P::ReverbMix, 0); r.set(P::Release, .01f);
  if (r.p->importSamples({d.file("Test_A4.wav"), d.file("Test_A5_v1.aiff"), d.file("Test_A5_v2.flac")}, true).isNotEmpty() || r.p->sampleMap()->zones.size() != 3) return fail(__LINE__);
  r.on(69, 100); r.seconds(.3); const double atRoot = freq(r.L, 2400, r.now()); r.off(69); r.untilSilent();
  r.on(57, 100); r.seconds(.3); const double octaveDown = freq(r.L, r.now() - 9600, r.now()); r.off(57); r.untilSilent();
  r.on(81, 30); r.seconds(.2); const float soft = rms(r.L, r.now() - 4800, r.now()); r.off(81); r.untilSilent();
  r.on(81, 120); r.seconds(.2); const float hardLayer = rms(r.L, r.now() - 4800, r.now()); r.off(81); r.untilSilent();
  testLogLine("Sampler import: 44.1 kHz WAV A4 plays " + String(atRoot, 2) + " Hz at its root, " + String(octaveDown, 2) + " Hz an octave down; AIFF / FLAC velocity layers rms " + String(soft, 3) + " / " + String(hardLayer, 3));
  if (std::abs(atRoot - 440) > 1 || std::abs(octaveDown - 220) > .7 || hardLayer < soft * 1.3f) return fail(__LINE__);
  if (r.p->importSamples({d.file("notes.txt")}, true).isEmpty()) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ sampler mapping
inline bool testSamplerMapping() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto m = std::make_shared<SampleMap>(); m->name = "Test map";
  auto zone = [&](SamplePtr s, int root, int lo, int hi, int vlo, int vhi, int rr = 0) { Zone z; z.sample = std::move(s); z.root = root; z.keyLow = lo; z.keyHigh = hi; z.velLow = vlo; z.velHigh = vhi; z.roundRobin = rr; m->zones.push_back(z); return (int)m->zones.size() - 1; };
  zone(made("soft", sineData(300, 1)), 60, 60, 64, 1, 63); zone(made("hard", sineData(600, 1)), 60, 60, 64, 64, 127);
  zone(made("rr1", sineData(800, 1)), 67, 65, 70, 1, 127, 1); zone(made("rr2", sineData(1000, 1)), 67, 65, 70, 1, 127, 2);
  const int looped = zone(made("loop", sineData(500, .1)), 72, 72, 72, 1, 127);
  m->zones[(size_t)looped].loop = true; m->zones[(size_t)looped].loopStart = 960; m->zones[(size_t)looped].loopEnd = 960 + 96 * 20;   // whole cycles of 500 Hz
  const int trimmed = zone(made("trim", sineData(700, 1, fs, .25)), 74, 74, 74, 1, 127);
  m->zones[(size_t)trimmed].start = 12000; m->zones[(size_t)trimmed].end = 24000;
  Rig r(Type::Multisample); r.set(P::ReverbMix, 0); r.set(P::Release, .005f); r.set(P::Velocity, 0); r.p->setSampleMap(m);
  auto hit = [&](int key, int vel, double seconds = .12) { r.on(key, vel); r.seconds(seconds); const double f = freq(r.L, r.now() - 4000, r.now()); r.off(key); r.untilSilent(); return f; };
  if (std::abs(hit(60, 40) - 300) > 3 || std::abs(hit(60, 100) - 600) > 4 || std::abs(hit(62, 100) - 600 * std::exp2(2 / 12.0)) > 5) return fail(__LINE__);
  if (hit(80, 100) != 0) return fail(__LINE__);   // unmapped key: nothing plays
  const double rr1 = hit(67, 100), rr2 = hit(67, 100), rr3 = hit(67, 100);
  if (std::abs(rr1 - 800) > 6 || std::abs(rr2 - 1000) > 8 || std::abs(rr3 - 800) > 6) return fail(__LINE__);
  // loop: a 0.1 s sample sustains while the key is held
  r.on(72); r.seconds(1); if (rms(r.L, r.now() - 4800, r.now()) < .05f || std::abs(freq(r.L, r.now() - 4800, r.now()) - 500) > 4) return fail(__LINE__); r.off(72); r.untilSilent();
  // trim: starts at the tone (skips 0.25 s of silence), ends at 0.5 s
  r.clear(); r.on(74); r.run(2); if (rms(r.L, 0, 512) < .05f) return fail(__LINE__); r.seconds(.4); if (rms(r.L, r.now() - 2400, r.now()) != 0.f) return fail(__LINE__); r.off(74); r.untilSilent();
  // preview plays the zone through the instrument and ends by itself
  r.clear(); r.p->previewNote(60, 100, 10); r.run(8); if (rms(r.L, 0, r.now()) < .01f) return fail(__LINE__);
  r.p->endPreviewsForTest(); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__);
  // waveform display data
  { const auto peaks = m->zones[0].sample->peaks(100); if (peaks.size() != 100 || std::abs(peaks[50].second - .5f) > .02f || std::abs(peaks[50].first + .5f) > .02f) return fail(__LINE__);
    const auto part = m->zones[(size_t)trimmed].sample->peaks(10, 0, 12000); if (part.size() != 10 || part[5].second != 0.f) return fail(__LINE__); }
  // the sampler editor edits zones (root moved to 62: the same key now plays a whole tone lower)
  { native::NativeEditor editor(*r.p); auto* panel = editor.samplerForTest(); if (!panel || editor.controlCount() < 10) return fail(__LINE__);
    panel->selectZoneForTest(1); panel->setFieldForTest(0, 62);
    if (r.p->sampleMap()->zones[1].root != 62) return fail(__LINE__);
    if (std::abs(hit(62, 100) - 600) > 4) return fail(__LINE__); }
  // the map survives a save / restore of the plugin state (zones with generated test data are not files: excluded)
  { juce::MemoryBlock state; r.p->getStateInformation(state); Rig q(Type::Piano); q.p->setStateInformation(state.getData(), (int)state.getSize());
    if (q.p->currentType() != Type::Multisample || !q.p->sampleMap()) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ drums
inline bool testDrumSampler() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  Rig r(Type::Drums); r.set(P::ReverbMix, 0);
  auto map = r.p->sampleMap(); if (!map || map->generated != "drums") return fail(__LINE__);
  for (int key : {36, 38, 42, 46, 49, 51}) { bool found = false; for (auto& z : map->zones) found |= z.keyLow == key; if (!found) return fail(__LINE__); }
  // one-shot: the kick plays on after an immediate note-off
  r.on(36); r.run(); r.off(36); r.seconds(.1); if (rms(r.L, r.now() - 2400, r.now()) < .01f) return fail(__LINE__); r.untilSilent();
  // choke: a closed hi-hat cuts the ringing open hi-hat
  auto openHat = [&](bool choke) { Rig x(Type::Drums); x.set(P::ReverbMix, 0); x.on(46, 110); x.seconds(.15); if (choke) x.on(42, 1); x.seconds(.2); return rms(x.L, x.now() - 2400, x.now()); };
  const float ringing = openHat(false), choked = openHat(true);
  testLogLine("Drum choke: open hat " + String(ringing, 4) + " rms ringing, " + String(choked, 4) + " after a closed hat");
  if (choked > ringing * .25f) return fail(__LINE__);
  // round robin: consecutive snares are different recordings
  { Rig x(Type::Drums); x.set(P::ReverbMix, 0); x.on(38, 100); x.seconds(.3); x.on(38, 100); x.seconds(.3);
    const size_t half = (size_t)(.3 * fs / block) * block; double diff = 0; for (size_t i = 0; i < 4000; ++i) diff += std::abs(x.L[i] - x.L[half + i]); if (diff < 1.0) return fail(__LINE__); }
  // felt keys: two velocity layers (different spectra), round robin
  { Rig x(Type::Multisample); x.set(P::ReverbMix, 0); x.set(P::Velocity, 0);
    auto bright = [&](int vel) { x.clear(); x.on(60, vel); x.seconds(.2); x.off(60); std::vector<float> d; for (size_t i = 1; i < x.now(); ++i) d.push_back(x.L[i] - x.L[i - 1]); const float b = rms(d, 0, d.size()) / std::max(1e-6f, rms(x.L, 0, x.now())); x.untilSilent(); return b; };
    if (bright(120) < bright(40) * 1.1f) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ sound library
inline bool testSoundLibrary() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  Dir d; SoundLibrary lib(d.file("Library"));
  const auto factory = factoryPresets(); if (factory.size() < 25 || (int)lib.entries().size() != (int)factory.size()) return fail(__LINE__);
  for (auto c : {"Piano", "Electric Piano", "Organ", "Synth", "Bass", "Pads", "Strings", "Drums", "Multisample"}) if (!lib.categories().contains(c)) return fail(__LINE__);
  for (auto n : {"Sunday Grand", "Warm Worship Keys", "Gospel B3 Full", "Hymn Organ", "Ambient Swell Pad", "Worship Kit", "Felt Keys"}) if (!lib.findByName(n)) return fail(__LINE__);
  { const auto g = lib.search("gospel"); if (g.size() < 3) return fail(__LINE__); for (int i : g) if (!(lib.entries()[(size_t)i].preset.name + lib.entries()[(size_t)i].preset.tags).containsIgnoreCase("gospel")) return fail(__LINE__); }
  { const auto h = lib.search("organ hymn"); if (h.size() != 1 || lib.entries()[(size_t)h[0]].preset.name != "Hymn Organ") return fail(__LINE__); }
  if (lib.search("", "Pads").size() < 3 || !lib.search("zzzz-nothing").empty()) return fail(__LINE__);
  // favorites persist
  const auto grand = lib.findByName("Sunday Grand")->id;
  if (!lib.setFavorite(grand, true) || !lib.isFavorite(grand) || lib.search("", {}, true).size() != 1) return fail(__LINE__);
  { SoundLibrary again(d.file("Library")); if (!again.isFavorite(grand)) return fail(__LINE__); }
  // user preset: save from a plugin's edited sound, recall it exactly, delete it
  Rig r(lib.findByName("Warm Worship Pad")->preset); r.set(P::Cutoff, 900); r.set(P::Attack, 2.5f); r.run();
  auto edited = r.p->currentPreset(); edited.name = "Our Sunday Pad"; juce::String id;
  if (lib.saveUserPreset(edited, &id).isNotEmpty() || !lib.find(id) || !lib.find(id)->user) return fail(__LINE__);
  { SoundLibrary again(d.file("Library")); auto* e = again.find(id); if (!e) return fail(__LINE__);
    Rig q(Type::Piano); q.p->applyPreset(e->preset); if (q.p->currentType() != Type::StringsPads) return fail(__LINE__);
    for (int i = 0; i < P::Count; ++i) if (std::abs(q.p->currentPreset().values[(size_t)i] - edited.values[(size_t)i]) > 1e-4f * std::max(1.f, std::abs(edited.values[(size_t)i]))) return fail(__LINE__); }
  if (lib.search("sunday pad").size() != 1 || lib.search("", "User").size() != 1) return fail(__LINE__);
  if (lib.deleteUserPreset(grand).isEmpty() || lib.deleteUserPreset(id).isNotEmpty() || lib.find(id)) return fail(__LINE__);
  // import: a folder with a preset and samples, and a single preset file
  { auto src = d.file("Choir Ahh"); src.createDirectory(); juce::WavAudioFormat wav;
    for (auto [name, hz] : std::vector<std::pair<const char*, double>>{{"Ahh_C3.wav", 130.81}, {"Ahh_C4.wav", 261.63}, {"Ahh_C5.wav", 523.25}}) if (!writeAudio(wav, src.getChildFile(name), tone(1, 24000, hz, 48000), 48000, 16)) return fail(__LINE__);
    Preset extra = factory[3]; extra.name = "Imported Grand"; if (!extra.toXml()->writeTo(src.getChildFile("grand.pulsepreset"))) return fail(__LINE__);
    int count = 0; if (lib.importLibrary(src, count).isNotEmpty() || count != 2) return fail(__LINE__);
    auto* choir = lib.findByName("Choir Ahh"); auto* imported = lib.findByName("Imported Grand"); if (!choir || !imported || choir->preset.type != Type::Multisample) return fail(__LINE__);
    if (!d.file("Library").getChildFile("Samples").getChildFile("Choir Ahh").getChildFile("Ahh_C4.wav").existsAsFile()) return fail(__LINE__);
    Rig q(choir->preset); if (q.p->sampleMap()->zones.size() != 3 || !q.p->missingSamples().isEmpty()) return fail(__LINE__);
    q.set(P::ReverbMix, 0); q.on(60); q.seconds(.2); if (std::abs(freq(q.L, 2400, q.now()) - 261.63) > 2) return fail(__LINE__);
    const auto file = d.file("single.pulsepreset"); Preset one = factory[0]; one.name = "Single Import"; one.toXml()->writeTo(file);
    if (lib.importLibrary(file, count).isNotEmpty() || count != 1 || !lib.findByName("Single Import")) return fail(__LINE__);
    d.file("bad.pulsepreset").replaceWithText("<PulsePreset version=\"1\" type=\"kazoo\" name=\"x\"/>"); if (lib.importLibrary(d.file("bad.pulsepreset"), count).isEmpty()) return fail(__LINE__); }
  // every factory preset loads cleanly and sounds
  for (auto& p : factory) {
    Rig q(Type::Piano); if (q.p->applyPreset(p).isNotEmpty() || q.p->presetName() != p.name) return fail(__LINE__);
    q.on(p.type == Type::Drums ? 38 : 60, 100); q.on(p.type == Type::Drums ? 36 : 64, 100); q.seconds(.5);
    if (!finite(q.L) || peakOf(q.L) < .005f || peakOf(q.L) > 1.2f) { testLogLine("Factory preset failed: " + p.name); return fail(__LINE__); }
  }
  // the library panel loads into the selected rack slot
  { auto e = std::make_unique<Engine>(); SoundLibraryPanel panel(*e, lib); panel.slot = [] { return 5; };
    panel.setSearchForTest("gospel b3"); if (panel.rowCount() != 1 || panel.loadEntry(0).isNotEmpty()) return fail(__LINE__);
    auto* p = native::asNative(e->instrumentSlot(5).instance()); if (!p || p->presetName() != "Gospel B3 Full" || !e->instrumentSlot(5).name().contains("Gospel B3")) return fail(__LINE__);
    if (panel.saveCurrentAs("Our B3").isNotEmpty() || !lib.findByName("Our B3")) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ preset switching
inline bool testPresetSwitching() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto factory = factoryPresets();
  auto byName = [&](const char* n) { for (auto& p : factory) if (p.name == n) return p; return factory[0]; };
  Rig r(byName("Sunday Grand")); r.run();
  r.on(60, 100); r.seconds(.4); const int before = r.p->activeEngine.load(); const int switches = r.p->switches.load();
  const float lastBlock = rms(r.L, r.now() - block, r.now());
  r.p->applyPreset(byName("Ambient Swell Pad"));   // the piano note is still held
  r.run();
  if (r.p->switches.load() != switches + 1 || r.p->activeEngine.load() == before) return fail(__LINE__);   // applied at the next block
  const float firstBlock = rms(r.L, r.now() - block, r.now());
  testLogLine("Preset switch while holding a piano note: block rms " + String(lastBlock, 4) + " before, " + String(firstBlock, 4) + " after");
  if (r.p->engine(before).activeVoices() != 1 || firstBlock < lastBlock * .7f || firstBlock > lastBlock * 1.4f + 1e-4f) return fail(__LINE__);   // tail kept, no level jump
  r.on(64, 100); r.run(2);
  if (r.p->engine(1 - before).activeVoices() != 1 || r.p->engine(before).activeVoices() != 1) return fail(__LINE__);   // new notes on the new sound
  r.off(60); r.off(64); r.run();
  if (r.p->engine(before).heldKeys() != 0 || r.p->engine(1 - before).heldKeys() != 0) return fail(__LINE__);
  r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__);
  // sustain pedal across a transition: notes sustained on the old sound end when the pedal lifts
  r.cc(64, 127); r.on(67); r.run(2); r.off(67); r.run(2); const int old = r.p->activeEngine.load();
  r.p->applyPreset(byName("Warm Worship Keys")); r.run(4);
  if (r.p->engine(old).activeVoices() != 1) return fail(__LINE__);
  r.on(72); r.run(2); r.off(72); r.run(2); if (r.p->engine(1 - old).activeVoices() != 1) return fail(__LINE__);   // pedal still down for the new sound too
  r.cc(64, 0); r.untilSilent(); if (r.p->sounding.load() != 0) return fail(__LINE__);
  // program change switches through the slot's program list
  r.p->setPrograms({byName("Sunday Grand"), byName("Gospel B3 Full"), byName("Lush Strings")});
  r.send(juce::MidiMessage::programChange(1, 2)); r.run(); r.p->pollForTest();
  if (r.p->presetName() != "Lush Strings" || r.p->getCurrentProgram() != 2 || r.p->programRequests.load() != 1) return fail(__LINE__);
  r.send(juce::MidiMessage::programChange(1, 99)); r.run(); r.p->pollForTest(); if (r.p->presetName() != "Lush Strings") return fail(__LINE__);
  // rapid switching between every type while playing: bounded, finite, nothing stuck, sample maps freed
  r.clear();
  for (int k = 0; k < 60; ++k) {
    r.p->applyPreset(factory[(size_t)k % factory.size()]); r.on(48 + k % 24, 90); r.run(2);
    if (k % 3 == 0) r.cc(64, k % 2 ? 0 : 127);
    r.off(48 + (k + 20) % 24); r.run();
  }
  r.cc(64, 0); for (int k = 0; k < 24; ++k) r.off(48 + k); r.cc(123, 0);
  if (!finite(r.L) || peakOf(r.L) > 1.21f) return fail(__LINE__);
  r.untilSilent(20); r.p->pollForTest();
  if (r.p->sounding.load() != 0 || r.p->liveMapCount() > 3) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ keyboard layering
inline bool testKeyboardLayering() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  auto e = std::make_unique<Engine>(); const auto factory = factoryPresets();
  auto byName = [&](const char* n) { for (auto& p : factory) if (p.name == n) return p; return factory[0]; };
  for (int k = 0; k < instrumentSlots; ++k) { if (perform::loadSound(*e, k, factory[(size_t)k * 3 % factory.size()]).isNotEmpty() || !e->instrumentSlot(k).loaded()) return fail(__LINE__); e->instrumentSlot(k).prepare(fs, block); }
  // what each slot receives through the Engine's MIDI router
  auto route = [&](const juce::MidiMessage& m) { e->midiRouter.handleIncomingMidiMessage(nullptr, m.withTimeStamp(juce::Time::getMillisecondCounterHiRes() * .001)); };
  auto received = [&](int k) { juce::MidiBuffer b; e->instrumentSlot(k).collector.removeNextBlockOfMessages(b, block); std::vector<juce::MidiMessage> out; for (const auto m : b) out.push_back(m.getMessage()); return out; };
  auto flush = [&] { for (int k = 0; k < instrumentSlots; ++k) received(k); };
  for (int k = 2; k < instrumentSlots; ++k) e->instrumentSlot(k).perform.enabled = false;
  // split: slot 0 bass below C4 (transposed down an octave), slot 1 piano from C4
  auto& s0 = e->instrumentSlot(0).perform; auto& s1 = e->instrumentSlot(1).perform;
  s0.keyHigh = 59; s0.transpose = -12; s1.keyLow = 60;
  flush(); route(juce::MidiMessage::noteOn(1, 48, (juce::uint8)100)); route(juce::MidiMessage::noteOn(1, 72, (juce::uint8)100));
  { auto a = received(0), b = received(1); if (a.size() != 1 || a[0].getNoteNumber() != 36 || b.size() != 1 || b[0].getNoteNumber() != 72) return fail(__LINE__); }
  // transpose and split changed while keys are held: the note-offs still reach the notes that started
  s0.transpose = 0; s0.keyHigh = 40; s1.keyLow = 80;
  route(juce::MidiMessage::noteOff(1, 48)); route(juce::MidiMessage::noteOff(1, 72));
  { auto a = received(0), b = received(1); if (a.size() != 1 || !a[0].isNoteOff() || a[0].getNoteNumber() != 36 || b.size() != 1 || !b[0].isNoteOff() || b[0].getNoteNumber() != 72) return fail(__LINE__); }
  // layer: both full range; velocity window
  s0.reset(); s1.reset(); flush(); route(juce::MidiMessage::noteOn(1, 64, (juce::uint8)90));
  if (received(0).size() != 1 || received(1).size() != 1) return fail(__LINE__);
  route(juce::MidiMessage::noteOff(1, 64)); flush();
  s1.velLow = 100; route(juce::MidiMessage::noteOn(1, 65, (juce::uint8)90)); if (received(0).size() != 1 || !received(1).empty()) return fail(__LINE__);
  route(juce::MidiMessage::noteOn(1, 66, (juce::uint8)110)); if (received(0).size() != 1 || received(1).size() != 1) return fail(__LINE__);
  route(juce::MidiMessage::noteOff(1, 65)); route(juce::MidiMessage::noteOff(1, 66)); flush();
  // a slot that stops taking notes still gets the note-off for a held key (tail preserved, nothing stuck)
  route(juce::MidiMessage::noteOn(1, 70, (juce::uint8)100)); flush(); s1.enabled = false;
  route(juce::MidiMessage::noteOn(1, 71, (juce::uint8)110)); if (!received(1).empty()) return fail(__LINE__);
  route(juce::MidiMessage::noteOff(1, 70)); { auto b = received(1); if (b.size() != 1 || !b[0].isNoteOff()) return fail(__LINE__); }
  route(juce::MidiMessage::noteOff(1, 71)); flush(); s1.enabled = true;
  // MIDI channel assignment
  e->instrumentSlot(1).setMidiInput({}, 2);
  route(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100)); route(juce::MidiMessage::noteOn(2, 62, (juce::uint8)100));
  { auto b = received(1); if (b.size() != 1 || b[0].getNoteNumber() != 62 || b[0].getChannel() != 2) return fail(__LINE__); }
  route(juce::MidiMessage::noteOff(1, 60)); route(juce::MidiMessage::noteOff(2, 62)); flush(); e->instrumentSlot(1).setMidiInput({}, 0);
  // slot volume: half volume is exactly half the slot output, ramped (no jump)
  { auto& a = e->instrumentSlot(6); a.perform.enabled = true; auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
    a.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100).withTimeStamp(now()));
    for (int k = 0; k < 20; ++k) a.render(block, false, 0);
    float full = 0; for (int i = 0; i < block; ++i) full = std::max(full, std::abs(a.leftChannel()[i]));
    a.perform.volume = .5f; a.render(block, false, 0); float maxJump = 0; for (int i = 1; i < block; ++i) maxJump = std::max(maxJump, std::abs(a.leftChannel()[i] - a.leftChannel()[i - 1]));
    float half = 0; for (int k = 0; k < 2; ++k) { a.render(block, false, 0); for (int i = 0; i < block; ++i) half = std::max(half, std::abs(a.leftChannel()[i])); }
    testLogLine("Native slot volume: full " + String(full, 4) + ", half " + String(half, 4) + ", largest step at the change " + String(maxJump, 4));
    if (full < 1e-3f || half > full * .7f || half < full * .3f) return fail(__LINE__);
    a.perform.volume = 1.f; a.panic(); for (int k = 0; k < 200; ++k) a.render(block, false, 0); a.perform.enabled = false; }
  // all eight slots play at once
  for (int k = 0; k < instrumentSlots; ++k) e->instrumentSlot(k).perform.reset();
  flush(); route(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100));
  { int heard = 0; for (int k = 0; k < instrumentSlots; ++k) { auto& a = e->instrumentSlot(k); float p = 0; for (int b = 0; b < 120; ++b) { a.render(block, false, 0); for (int i = 0; i < block; ++i) p = std::max(p, std::abs(a.leftChannel()[i])); }   // pads swell in slowly
      heard += p > 1e-3f; }
    if (heard != instrumentSlots) return fail(__LINE__); }
  route(juce::MidiMessage::noteOff(1, 60));
  // performance sets: capture, change, recall; template; program change recall
  e->instrumentSlot(0).perform.keyHigh = 52; e->instrumentSlot(1).perform.keyLow = 53; e->instrumentSlot(1).perform.volume = .8f;
  e->performanceSets.push_back(perform::capture(*e, "Song 1"));
  if (!e->performanceSets[0].slots[0].hasPreset || e->performanceSets[0].slots[0].keyHigh != 52) return fail(__LINE__);
  perform::resetSplits(*e); if (perform::recall(*e, perform::makeTemplate(2)).isNotEmpty()) return fail(__LINE__);
  if (native::asNative(e->instrumentSlot(1).instance())->presetName() != "Gospel B3 Full" || e->instrumentSlot(0).perform.keyHigh.load() != 47 || e->instrumentSlot(5).perform.enabled.load()) return fail(__LINE__);
  e->performanceSets.push_back(perform::capture(*e, "Song 2"));
  e->performanceProgramChange = true; route(juce::MidiMessage::programChange(1, 0));
  if (!perform::poll(*e) || e->activePerformanceSet != 0 || e->instrumentSlot(0).perform.keyHigh.load() != 52 || std::abs(e->instrumentSlot(1).perform.volume.load() - .8f) > 1e-6f) return fail(__LINE__);
  if (native::asNative(e->instrumentSlot(1).instance())->presetName() == "Gospel B3 Full") return fail(__LINE__);
  if (!e->instrumentSlot(5).perform.enabled.load()) return fail(__LINE__);
  e->performanceProgramChange = false; route(juce::MidiMessage::programChange(1, 1)); if (perform::poll(*e)) return fail(__LINE__);
  for (int k = 0; k < perform::templateNames().size(); ++k) if (perform::recall(*e, perform::makeTemplate(k)).isNotEmpty()) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ project recall
inline bool testNativeRecall(const std::function<bool(const std::function<bool(RecallHost&)>&)>& withNewApp) {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  Dir d; const auto project = d.file("instruments.pulse"), plain = d.file("plain.pulse"); const auto factory = factoryPresets();
  auto byName = [&](const char* n) { for (auto& p : factory) if (p.name == n) return p; return factory[0]; };
  // a project without Phase 9 features is written exactly as before (format < 19)
  if (!withNewApp([&](RecallHost& h) { return h.save(plain).isEmpty(); })) return fail(__LINE__);
  if (auto x = juce::XmlDocument::parse(plain); !x || x->getIntAttribute("version") >= InstrumentProject::formatVersion) return fail(__LINE__);
  std::vector<float> reference;
  auto play = [&](Engine& e) { std::vector<float> out; auto* p = native::asNative(e.instrumentSlot(1).instance()); if (!p) return out; Rig r(Type::Piano); juce::MemoryBlock st; p->getStateInformation(st); r.p->setStateInformation(st.getData(), (int)st.getSize()); r.on(60); r.on(67); r.seconds(.5); return r.L; };
  if (!withNewApp([&](RecallHost& h) {
        Engine& e = *h.e;
        if (perform::loadSound(e, 1, byName("Gospel B3 Full")).isNotEmpty() || perform::loadSound(e, 2, byName("Worship Kit")).isNotEmpty()) return false;
        auto* p = native::asNative(e.instrumentSlot(1).instance()); p->getParameters()[P::Draw4]->setValueNotifyingHost(toNormalised(P::Draw4, 6));
        p->setPrograms({byName("Hymn Organ"), byName("Gospel B3 Full")});
        e.instrumentSlot(1).perform.keyLow = 48; e.instrumentSlot(1).perform.transpose = 12; e.instrumentSlot(1).perform.volume = .7f; e.instrumentSlot(2).perform.enabled = false; e.instrumentSlot(2).setMidiInput({}, 10);
        e.performanceSets.push_back(perform::capture(e, "Opening")); e.performanceSets.push_back(perform::makeTemplate(0)); e.activePerformanceSet = 1; e.performanceProgramChange = true;
        reference = play(e);
        return h.save(project).isEmpty(); })) return fail(__LINE__);
  { auto x = juce::XmlDocument::parse(project); if (!x || x->getIntAttribute("version") != InstrumentProject::formatVersion) return fail(__LINE__); }
  if (!withNewApp([&](RecallHost& h) {
        if (h.load(project).isNotEmpty()) return false;
        Engine& e = *h.e; auto* p = native::asNative(e.instrumentSlot(1).instance()); auto* drums = native::asNative(e.instrumentSlot(2).instance());
        if (!p || !drums || p->presetName() != "Gospel B3 Full" || p->currentType() != Type::Organ || drums->currentType() != Type::Drums) return false;
        if (std::abs(p->currentPreset().values[P::Draw4] - 6) > 1e-4f || p->programList().size() != 2 || p->programList()[0].name != "Hymn Organ") return false;
        auto& s = e.instrumentSlot(1).perform; if (s.keyLow.load() != 48 || s.transpose.load() != 12 || std::abs(s.volume.load() - .7f) > 1e-6f || e.instrumentSlot(2).perform.enabled.load() || e.instrumentSlot(2).midiChannel.load() != 10) return false;
        if (e.performanceSets.size() != 2 || e.performanceSets[0].name != "Opening" || !e.performanceSets[0].slots[1].hasPreset || e.activePerformanceSet != 1 || !e.performanceProgramChange.load()) return false;
        const auto again = play(e); return again == reference && !again.empty(); })) return fail(__LINE__);
  // strict loading: Phase 9 data in an older format, and malformed sets, reject the project
  auto rejects = [&](const std::function<void(juce::XmlElement&)>& damage) {
    auto x = juce::XmlDocument::parse(project); if (!x) return false; damage(*x);
    std::vector<InstrumentProject::Staged> staged; InstrumentProject::StagedSets sets; return InstrumentProject::stage(*x, x->getIntAttribute("version"), staged, sets).isNotEmpty(); };
  if (!rejects([](juce::XmlElement& x) { x.setAttribute("version", 18); })) return fail(__LINE__);
  if (!rejects([](juce::XmlElement& x) { x.getChildByName("Instruments")->getChildByName("PerformanceSets")->getChildElement(0)->createNewChildElement("Slot")->setAttribute("index", 99); })) return fail(__LINE__);
  if (!rejects([](juce::XmlElement& x) { for (auto* i : x.getChildByName("Instruments")->getChildIterator()) if (i->hasAttribute("keyLow")) i->setAttribute("keyLow", 200); })) return fail(__LINE__);
  if (!rejects([](juce::XmlElement& x) { x.getChildByName("Instruments")->setAttribute("activeSet", 7); })) return fail(__LINE__);
  // the older project still opens
  if (!withNewApp([&](RecallHost& h) { return h.load(plain).isEmpty(); })) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ CPU load
inline bool testNativeCpuLoad() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto factory = factoryPresets(); bool ok = true; String report;
  for (int t = 0; t < typeCount; ++t) {
    const Preset* pick = nullptr; for (auto& p : factory) if (p.type == (Type)t) { pick = &p; break; }
    NativeInstrumentPlugin p(pick->type); p.applyPreset(*pick); p.prepareToPlay(fs, block); juce::AudioBuffer<float> b(2, block); juce::MidiBuffer m; m.ensureSize(4096);
    const int voices = t == (int)Type::Piano ? 64 : t == (int)Type::Bass ? 1 : 32;
    p.processBlock(b, m);
    for (int k = 0; k < voices; ++k) m.addEvent(juce::MidiMessage::noteOn(1, (t == (int)Type::Drums ? 35 : 36) + k % 48, (juce::uint8)100), 0);
    m.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    const int blocks = (int)(4.0 * fs / block); const auto t0 = juce::Time::getHighResolutionTicks();
    for (int k = 0; k < blocks; ++k) { if (t == (int)Type::Drums && k % 20 == 0) for (int n = 0; n < 8; ++n) m.addEvent(juce::MidiMessage::noteOn(1, 36 + n * 2, (juce::uint8)100), 0); p.processBlock(b, m); m.clear(); }
    const double used = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - t0) / (blocks * block / fs);
    report << typeName((Type)t) << " " << String(used * 100, 1) << "% (" << voices << " voices), ";
    if (used > .5) ok = false;
  }
  testLogLine("Native instrument CPU (one core, 48 kHz, 256-sample blocks): " + report.dropLastCharacters(2));
  if (!ok) return fail(__LINE__);
  return true;
}

// ------------------------------------------------------------------------------------------------ audio safety
inline bool testNativeAudioSafety() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); };
  const auto factory = factoryPresets();
  // no allocation or free on the audio thread: notes, pedals, bends, pressure, program change, preset switches,
  // sampler voices, choke groups, previews, panic
  long allocations = 0;
  for (int t = 0; t < typeCount; ++t) {
    Rig r((Type)t); r.p->setPrograms({factory[0], factory[1]}); r.run(2);
    juce::Random rnd(t + 1);
    for (int k = 0; k < 300; ++k) {
      if (k % 50 == 10) { r.p->applyPreset(factory[(size_t)(k / 50 + t) % factory.size()]); r.p->previewNote(60 + k % 12, 90, 0); }   // message thread, between blocks
      for (int n = 0; n < 6; ++n) {
        const int what = rnd.nextInt(8), key = 30 + rnd.nextInt(70), ch = 1 + rnd.nextInt(3);
        if (what < 3) r.on(key, 1 + rnd.nextInt(127), ch); else if (what < 5) r.off(key, ch); else if (what == 5) r.cc(rnd.nextBool() ? 64 : 1, rnd.nextInt(128), ch);
        else if (what == 6) r.send(juce::MidiMessage::pitchWheel(ch, rnd.nextInt(16384))); else r.send(juce::MidiMessage::aftertouchChange(ch, key, rnd.nextInt(128)));
      }
      if (k == 150) r.send(juce::MidiMessage::programChange(1, 1));
      if (k == 299) { r.midi.clear(); } if (k == 299) for (int c = 1; c <= 16; ++c) { r.cc(64, 0, c); r.cc(123, 0, c); }
      { allocprobe::Scope probe; r.p->processBlock(r.buf, r.midi); allocations += probe.count(); }
      r.midi.clear();
      for (int i = 0; i < block; ++i) { const float v = r.buf.getSample(0, i); if (!std::isfinite(v) || std::abs(v) > 1.21f) return fail(__LINE__); }
      if (k % 40 == 0) r.p->pollForTest();
    }
    r.p->endPreviewsForTest(); r.untilSilent(20); r.p->pollForTest();
    if (r.p->sounding.load() != 0) { testLogLine(String("Stuck notes after fuzzing ") + typeName((Type)t)); return fail(__LINE__); }
  }
  // the probe itself works (sanity): an allocation inside a scope is counted. Direct operator calls through a volatile
  // pointer, because clang may elide a new-expression / delete pair (it did on macOS).
  { static void* volatile sink = nullptr; allocprobe::Scope probe; sink = ::operator new(16); ::operator delete(sink); if (probe.count() != 2) return fail(__LINE__); }
  testLogLine("Native audio safety: " + String(allocations) + " allocations / frees in 2400 fuzzed processBlock calls across all instruments; no stuck notes");
  if (allocations != 0) return fail(__LINE__);
  // level changes are smoothed (no jump when the level parameter moves 9 dB)
  { Rig r(sine()); r.on(69); r.seconds(.2); const float before = maxStep(r.L, r.now() - 2000, r.now()); r.set(P::Level, 6); r.run(); const float during = maxStep(r.L, r.now() - block, r.now()); if (during > before * 1.25f + 1e-3f) return fail(__LINE__); }
  // the safety knee keeps a dense, loud chord bounded
  { Rig r(Type::StringsPads); r.set(P::Level, 6); for (int k = 0; k < 24; ++k) r.on(36 + k * 2, 127); r.seconds(2); if (peakOf(r.L) > 1.2f || !finite(r.L)) return fail(__LINE__); }
  // unloading a slot while it plays, and the rack panic, are safe
  { auto e = std::make_unique<Engine>(); auto& s = e->instrumentSlot(0); if (perform::loadSound(*e, 0, factory[0]).isNotEmpty()) return fail(__LINE__); s.prepare(fs, block);
    auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
    for (int k = 0; k < 10; ++k) s.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 50 + k, (juce::uint8)100).withTimeStamp(now()));
    for (int k = 0; k < 10; ++k) s.render(block, false, 0);
    e->midiPanic(); for (int k = 0; k < 600; ++k) s.render(block, false, 0);
    if (native::asNative(s.instance())->sounding.load() != 0) return fail(__LINE__);
    for (int k = 0; k < 10; ++k) s.collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 50 + k, (juce::uint8)100).withTimeStamp(now()));
    s.render(block, false, 0); s.unload(); s.render(block, false, 0); if (s.loaded()) return fail(__LINE__); }
  return true;
}

// ------------------------------------------------------------------------------------------------ isolation
inline bool testNativeIsolation() {
  using namespace nativetest; auto fail = [](int line) { return testFailure(__FILE__, line); }; using namespace pdctest;
  auto tB = std::make_unique<Bench>(3), uB = std::make_unique<Bench>(3); if (!tB->ready || !uB->ready) return fail(__LINE__);
  for (auto* b : {tB.get(), uB.get()}) { Engine& x = b->e; broadcastOn(x, 0); x.ch[1].bus = 1; if (!x.setControlRoomPair(cr::speakerA, 7)) return fail(__LINE__); x.monitorSource = Engine::monitorMain;
    if (addTrack(x, 3, 1) < 0) return fail(__LINE__); b->amp[0] = .2f; b->amp[1] = .15f; b->amp[2] = .1f; b->amp[3] = .12f; }
  Engine& u = uB->e; const auto factory = factoryPresets();
  if (perform::loadSound(u, 1, factory[0]).isNotEmpty() || perform::loadSound(u, 4, factory[8]).isNotEmpty()) return fail(__LINE__);
  for (int k : {1, 4}) u.instrumentSlot(k).prepare(nativetest::fs, nativetest::block);
  for (auto* b : {tB.get(), uB.get()}) b->e.enabled = true;
  bool same = true; auto now = [] { return juce::Time::getMillisecondCounterHiRes() * .001; };
  auto* piano = native::asNative(u.instrumentSlot(1).instance());
  for (int k = 0; k < 400; ++k) {
    if (k % 25 == 0) u.instrumentSlot(1).collector.addMessageToQueue(juce::MidiMessage::noteOn(1, 60 + k % 12, (juce::uint8)100).withTimeStamp(now()));
    if (k % 25 == 12) u.instrumentSlot(1).collector.addMessageToQueue(juce::MidiMessage::noteOff(1, 60 + (k - 12) % 12).withTimeStamp(now()));
    if (k == 40) u.midiRouter.handleIncomingMidiMessage(nullptr, juce::MidiMessage::noteOn(1, 40, (juce::uint8)100).withTimeStamp(now()));
    if (k == 60) u.midiRouter.handleIncomingMidiMessage(nullptr, juce::MidiMessage::noteOff(1, 40).withTimeStamp(now()));
    if (k == 100) piano->applyPreset(factory[5]);
    if (k == 150) piano->previewNote(64, 100, .1);
    if (k == 200) { u.instrumentSlot(1).perform.keyLow = 50; u.instrumentSlot(1).perform.volume = .5f; }
    if (k == 250) perform::recall(u, perform::makeTemplate(0));
    if (k == 300) u.midiPanic();
    tB->run(); uB->run();
    for (int o : {0, 1, 2, 3, 14, 15}) same = same && routetest::same(tB->out, uB->out, o);
  }
  testLogLine(String("Native isolation: 400 LIVE blocks with two native instruments playing, preset switch, preview, split change, template recall, panic: Main, Broadcast, Control Room ") + (same ? "bit-identical" : "DIFFERENT"));
  if (!same || u.instrumentSlot(1).peak.load() < 0.f) return fail(__LINE__);
  return true;
}

}  // namespace pulse
