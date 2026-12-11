#pragma once
// Phase 9 (INST-P9-01) native instruments: instrument types, the parameter set, presets and the realtime sound engine.
// The engine runs inside NativeInstrumentPlugin (NativeInstrumentPlugin.h), an AudioPluginInstance that the existing
// eight-slot instrument rack (LiveInstrument.h) hosts exactly like a VST3 / AU instrument.
//
//   Acoustic piano      modal synthesis: inharmonic partials with two-stage decay, strike position, hammer noise,
//                       dampers (none above F6, like a real piano), sustain / sostenuto / soft pedal
//   Electric piano      tine FM with velocity bark, bell partial, pickup drive, stereo tremolo, chorus
//   Tonewheel organ     91 continuously running tonewheels, 9 drawbars with foldback, single-trigger percussion,
//                       key click, scanner vibrato / chorus V1-C3, overdrive, rotary speaker with horn / drum inertia
//   Polyphonic synth    2 polyBLEP oscillators + sub + noise, unison, 12 / 24 dB SVF, filter and amp envelopes
//   Bass synth          the synth voice in mono legato mode with glide
//   Strings and pads    unison ensemble voices, slow envelopes, motion LFO, chorus and long reverb
//   Drum sampler        one-shot zones, choke groups, round robin (generated kit by default)
//   Multisample player  key / velocity zones, velocity layers, round robin, loop points, trimming
//
// Realtime rules: voices, buffers and effect lines are allocated in prepare(); the audio thread never allocates,
// locks (only try-locks) or blocks. Every engine output passes a finite check and a soft safety knee.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "NativeSampler.h"
#include <bitset>

namespace pulse::native {

enum class Type { Piano = 0, ElectricPiano, Organ, PolySynth, Bass, Drums, Multisample, StringsPads };
inline constexpr int typeCount = 8;
inline const char* typeId(Type t) { static const char* ids[] = {"piano", "epiano", "organ", "synth", "bass", "drums", "multisample", "pads"}; return ids[(int)t]; }
inline const char* typeName(Type t) { static const char* n[] = {"Acoustic Piano", "Electric Piano", "Tonewheel Organ", "Poly Synth", "Bass Synth", "Drum Sampler", "Multisample Player", "Strings & Pads"}; return n[(int)t]; }
inline bool typeFromId(const juce::String& id, Type& out) { for (int i = 0; i < typeCount; ++i) if (id == typeId((Type)i)) { out = (Type)i; return true; } return false; }
inline bool isSampler(Type t) { return t == Type::Drums || t == Type::Multisample; }
inline bool isSynth(Type t) { return t == Type::PolySynth || t == Type::Bass || t == Type::StringsPads; }

// ------------------------------------------------------------------------------------------------ parameters
namespace P {
enum : int { Level, Attack, Decay, Sustain, Release, Cutoff, Resonance, FilterEnv, FilterDecay, KeyTrack, FilterMode, Velocity, BendRange, Vibrato, LfoRate,
             Aftertouch, Polyphony, Mono, Glide, Osc1Wave, Osc2Wave, Osc2Semi, Osc2Detune, OscMix, Unison, Spread, Sub, Noise, Tone, Width, Character, Drive,
             Tremolo, TremoloRate, ChorusMix, DelayMix, DelayTime, DelayFeedback, ReverbMix, ReverbSize,
             Draw16, Draw513, Draw8, Draw4, Draw223, Draw2, Draw135, Draw113, Draw1, PercOn, PercThird, PercFast, Click, VibChorus, RotaryMix, RotarySpeed, Count };
}
struct ParamDef { const char* id; const char* name; float min, max, def; int kind; const char* unit; };   // kind 0 linear, 1 log, 2 integer, 3 switch
inline const std::array<ParamDef, P::Count>& paramDefs() {
  static const std::array<ParamDef, P::Count> d{{
      {"level", "Level", -48, 6, -3, 0, "dB"}, {"attack", "Attack", .001f, 8, .005f, 1, "s"}, {"decay", "Decay", .01f, 12, 1, 1, "s"}, {"sustain", "Sustain", 0, 1, .8f, 0, ""},
      {"release", "Release", .005f, 12, .3f, 1, "s"}, {"cutoff", "Cutoff", 30, 20000, 20000, 1, "Hz"}, {"resonance", "Resonance", 0, 1, .1f, 0, ""}, {"filterEnv", "Filter envelope", -1, 1, 0, 0, ""},
      {"filterDecay", "Filter decay", .01f, 12, .8f, 1, "s"}, {"keyTrack", "Key tracking", 0, 1, .5f, 0, ""}, {"filterMode", "Filter mode", 0, 3, 0, 2, ""}, {"velocity", "Velocity sensitivity", 0, 1, .8f, 0, ""},
      {"bendRange", "Pitch bend range", 0, 24, 2, 2, "st"}, {"vibrato", "Mod wheel vibrato", 0, 1, .3f, 0, ""}, {"lfoRate", "LFO rate", .05f, 12, 5.5f, 1, "Hz"}, {"aftertouch", "Aftertouch amount", 0, 1, .5f, 0, ""},
      {"polyphony", "Polyphony", 1, 64, 32, 2, ""}, {"mono", "Mono legato", 0, 1, 0, 3, ""}, {"glide", "Glide", 0, 1, 0, 0, "s"}, {"osc1Wave", "Osc 1 wave", 0, 3, 0, 2, ""},
      {"osc2Wave", "Osc 2 wave", 0, 3, 0, 2, ""}, {"osc2Semi", "Osc 2 semitones", -24, 24, 0, 2, "st"}, {"osc2Detune", "Osc 2 detune", -50, 50, 7, 0, "ct"}, {"oscMix", "Osc mix", 0, 1, .5f, 0, ""},
      {"unison", "Unison voices", 1, 7, 1, 2, ""}, {"spread", "Unison spread", 0, 1, .3f, 0, ""}, {"sub", "Sub oscillator", 0, 1, 0, 0, ""}, {"noise", "Noise", 0, 1, 0, 0, ""},
      {"tone", "Tone", -1, 1, 0, 0, ""}, {"width", "Stereo width", 0, 1, .6f, 0, ""}, {"character", "Character", 0, 1, .5f, 0, ""}, {"drive", "Drive", 0, 1, 0, 0, ""},
      {"tremolo", "Tremolo", 0, 1, 0, 0, ""}, {"tremoloRate", "Tremolo rate", .1f, 10, 4.5f, 1, "Hz"}, {"chorus", "Chorus", 0, 1, 0, 0, ""}, {"delayMix", "Delay", 0, 1, 0, 0, ""},
      {"delayTime", "Delay time", .02f, 1.5f, .375f, 1, "s"}, {"delayFeedback", "Delay feedback", 0, .85f, .35f, 0, ""}, {"reverb", "Reverb", 0, 1, .15f, 0, ""}, {"reverbSize", "Reverb size", 0, 1, .6f, 0, ""},
      {"draw16", "Drawbar 16'", 0, 8, 8, 2, ""}, {"draw513", "Drawbar 5 1/3'", 0, 8, 8, 2, ""}, {"draw8", "Drawbar 8'", 0, 8, 8, 2, ""}, {"draw4", "Drawbar 4'", 0, 8, 0, 2, ""},
      {"draw223", "Drawbar 2 2/3'", 0, 8, 0, 2, ""}, {"draw2", "Drawbar 2'", 0, 8, 0, 2, ""}, {"draw135", "Drawbar 1 3/5'", 0, 8, 0, 2, ""}, {"draw113", "Drawbar 1 1/3'", 0, 8, 0, 2, ""},
      {"draw1", "Drawbar 1'", 0, 8, 0, 2, ""}, {"percussion", "Percussion", 0, 1, 0, 3, ""}, {"percThird", "Percussion third", 0, 1, 0, 3, ""}, {"percFast", "Percussion fast", 0, 1, 1, 3, ""},
      {"click", "Key click", 0, 1, .4f, 0, ""}, {"vibChorus", "Vibrato / chorus", 0, 6, 6, 2, ""}, {"rotary", "Rotary speaker", 0, 1, 1, 0, ""}, {"rotarySpeed", "Rotary speed", 0, 2, 1, 2, ""},
  }};
  return d;
}
inline int paramIndex(const juce::String& id) { const auto& d = paramDefs(); for (int i = 0; i < P::Count; ++i) if (id == d[(size_t)i].id) return i; return -1; }
inline float clampParam(int i, float v) {
  const auto& d = paramDefs()[(size_t)i];
  if (!std::isfinite(v)) v = d.def;
  v = std::clamp(v, d.min, d.max);
  if (d.kind >= 2) v = std::round(v);
  return v;
}
inline float toNormalised(int i, float v) {
  const auto& d = paramDefs()[(size_t)i]; v = clampParam(i, v);
  if (d.kind == 1) return (float)(std::log(v / d.min) / std::log(d.max / d.min));
  return (v - d.min) / (d.max - d.min);
}
inline float fromNormalised(int i, float n) {
  const auto& d = paramDefs()[(size_t)i]; n = std::clamp(std::isfinite(n) ? n : 0.f, 0.f, 1.f);
  if (d.kind == 1) return clampParam(i, (float)(d.min * std::pow(d.max / d.min, n)));
  return clampParam(i, d.min + n * (d.max - d.min));
}
using Values = std::array<float, P::Count>;

inline Values typeDefaults(Type t) {
  Values v{}; const auto& d = paramDefs(); for (int i = 0; i < P::Count; ++i) v[(size_t)i] = d[(size_t)i].def;
  auto set = [&](std::initializer_list<std::pair<int, float>> l) { for (auto& [i, x] : l) v[(size_t)i] = x; };
  switch (t) {
    case Type::Piano: set({{P::Velocity, .85f}, {P::Release, .15f}, {P::Character, .55f}, {P::Tone, .1f}, {P::ReverbMix, .18f}, {P::Polyphony, 64}, {P::Width, .7f}, {P::Decay, 1}}); break;
    case Type::ElectricPiano: set({{P::Character, .35f}, {P::Drive, .2f}, {P::Tremolo, .25f}, {P::TremoloRate, 4.2f}, {P::ChorusMix, .15f}, {P::ReverbMix, .15f}, {P::Polyphony, 48}, {P::Decay, 1}, {P::Release, .12f}}); break;
    case Type::Organ: set({{P::Polyphony, 64}, {P::ReverbMix, .12f}, {P::Drive, .15f}, {P::Velocity, 0}}); break;
    case Type::PolySynth: set({{P::Osc2Detune, 8}, {P::Cutoff, 3200}, {P::Resonance, .2f}, {P::FilterEnv, .35f}, {P::FilterDecay, .6f}, {P::Decay, .8f}, {P::Sustain, .7f}, {P::Release, .35f}, {P::ChorusMix, .25f}, {P::Polyphony, 16}}); break;
    case Type::Bass: set({{P::Mono, 1}, {P::Glide, .04f}, {P::Osc2Wave, 1}, {P::Osc2Semi, -12}, {P::Osc2Detune, 0}, {P::OscMix, .35f}, {P::Sub, .5f}, {P::Cutoff, 900}, {P::Resonance, .25f}, {P::FilterEnv, .4f},
                          {P::FilterDecay, .3f}, {P::Attack, .002f}, {P::Decay, .5f}, {P::Sustain, .8f}, {P::Release, .08f}, {P::Polyphony, 1}, {P::ReverbMix, 0}, {P::Width, 0}, {P::Drive, .2f}}); break;
    case Type::StringsPads: set({{P::Unison, 5}, {P::Spread, .45f}, {P::Osc2Detune, 5}, {P::Cutoff, 2600}, {P::FilterEnv, .1f}, {P::Attack, .6f}, {P::Decay, 2}, {P::Sustain, .9f}, {P::Release, 1.8f},
                                 {P::ChorusMix, .45f}, {P::ReverbMix, .45f}, {P::ReverbSize, .85f}, {P::Polyphony, 24}, {P::Character, .3f}, {P::Velocity, .4f}, {P::Vibrato, .2f}}); break;
    case Type::Drums: set({{P::Polyphony, 32}, {P::ReverbMix, .08f}, {P::Velocity, .9f}, {P::Release, .05f}, {P::Width, .5f}, {P::Attack, .001f}, {P::Sustain, 1}}); break;
    case Type::Multisample: set({{P::Polyphony, 48}, {P::Attack, .002f}, {P::Sustain, 1}, {P::Release, .4f}, {P::ReverbMix, .2f}}); break;
  }
  return v;
}
// Which parameters each instrument shows in its editor (all exist for automation), and their names there.
inline std::vector<int> visibleParams(Type t) {
  using namespace P;
  switch (t) {
    case Type::Piano: return {Level, Character, Tone, Velocity, Decay, Release, Width, ReverbMix, ReverbSize, ChorusMix, BendRange, Polyphony};
    case Type::ElectricPiano: return {Level, Character, Drive, Velocity, Decay, Release, Tremolo, TremoloRate, ChorusMix, DelayMix, DelayTime, ReverbMix, Tone, Vibrato, BendRange, Polyphony};
    case Type::Organ: return {Level, Draw16, Draw513, Draw8, Draw4, Draw223, Draw2, Draw135, Draw113, Draw1, PercOn, PercThird, PercFast, Click, VibChorus, RotaryMix, RotarySpeed, Drive, ReverbMix, Tone};
    case Type::Drums: return {Level, Velocity, Tone, Cutoff, Resonance, Decay, Release, Width, Drive, ReverbMix, ReverbSize, Polyphony};
    case Type::Multisample: return {Level, Attack, Decay, Sustain, Release, Cutoff, Resonance, FilterEnv, Velocity, Vibrato, Aftertouch, BendRange, Tone, Width, ChorusMix, DelayMix, ReverbMix, ReverbSize, Polyphony, Mono, Glide};
    default: return {Level, Osc1Wave, Osc2Wave, Osc2Semi, Osc2Detune, OscMix, Unison, Spread, Sub, Noise, Cutoff, Resonance, FilterMode, FilterEnv, FilterDecay, KeyTrack, Attack, Decay, Sustain, Release,
                     Velocity, Vibrato, LfoRate, Aftertouch, BendRange, Polyphony, Mono, Glide, Character, Drive, Width, ChorusMix, DelayMix, DelayTime, DelayFeedback, ReverbMix, ReverbSize};
  }
}
inline juce::String paramLabel(Type t, int i) {
  if (t == Type::Piano) { if (i == P::Character) return "Hammer hardness"; if (i == P::Decay) return "Ring time"; if (i == P::Release) return "Damper"; if (i == P::Tone) return "Brightness"; }
  if (t == Type::ElectricPiano) { if (i == P::Character) return "Bell"; if (i == P::Drive) return "Bark"; if (i == P::Decay) return "Ring time"; }
  if (t == Type::StringsPads && i == P::Character) return "Motion";
  if (t == Type::Drums && i == P::Decay) return "Decay scale";
  if (isSynth(t) && i == P::Character) return "Filter motion";
  return paramDefs()[(size_t)i].name;
}
inline juce::String formatParam(int i, float v) {
  const auto& d = paramDefs()[(size_t)i];
  if (d.kind == 3) return v >= .5f ? "On" : "Off";
  if (i == P::FilterMode) { static const char* m[] = {"Low-pass 24", "Low-pass 12", "Band-pass", "High-pass"}; return m[(int)clampParam(i, v)]; }
  if (i == P::Osc1Wave || i == P::Osc2Wave) { static const char* w[] = {"Saw", "Square", "Triangle", "Sine"}; return w[(int)clampParam(i, v)]; }
  if (i == P::VibChorus) { static const char* w[] = {"Off", "V1", "C1", "V2", "C2", "V3", "C3"}; return w[(int)clampParam(i, v)]; }
  if (i == P::RotarySpeed) { static const char* w[] = {"Stop", "Slow", "Fast"}; return w[(int)clampParam(i, v)]; }
  if (d.kind == 2) return juce::String((int)v) + (juce::String(d.unit).isEmpty() ? "" : " " + juce::String(d.unit));
  if (juce::String(d.unit) == "s") return v < 1 ? juce::String(v * 1000, 0) + " ms" : juce::String(v, 2) + " s";
  if (juce::String(d.unit) == "Hz") return v < 1000 ? juce::String(v, 1) + " Hz" : juce::String(v / 1000, 2) + " kHz";
  if (juce::String(d.unit) == "dB") return juce::String(v, 1) + " dB";
  return juce::String(v, 2) + (juce::String(d.unit).isEmpty() ? "" : " " + juce::String(d.unit));
}

// ------------------------------------------------------------------------------------------------ presets
// A complete sound: instrument type, every parameter, and (samplers) the sample map. Self-contained, so a slot's
// program list never depends on the library being present.
struct Preset {
  juce::String name = "Init", category, tags, author = "Pulse Studio";
  Type type = Type::Piano;
  Values values = typeDefaults(Type::Piano);
  juce::String samples;   // <Samples> XML for samplers (empty = the type's generated set)
  bool factory = false;
  std::unique_ptr<juce::XmlElement> toXml() const {
    auto x = std::make_unique<juce::XmlElement>("PulsePreset");
    x->setAttribute("version", 1); x->setAttribute("name", name); x->setAttribute("category", category); x->setAttribute("tags", tags); x->setAttribute("author", author); x->setAttribute("type", typeId(type));
    const auto defaults = typeDefaults(type);
    for (int i = 0; i < P::Count; ++i) if (values[(size_t)i] != defaults[(size_t)i]) { auto* p = x->createNewChildElement("Param"); p->setAttribute("id", paramDefs()[(size_t)i].id); p->setAttribute("value", values[(size_t)i]); }
    if (samples.isNotEmpty()) if (auto s = juce::parseXML(samples)) x->addChildElement(s.release());
    return x;
  }
  static bool fromXml(const juce::XmlElement& x, Preset& out, juce::String& error) {
    if (!x.hasTagName("PulsePreset") || x.getIntAttribute("version", 0) != 1) { error = "Not a Pulse Studio preset."; return false; }
    Preset p; if (!typeFromId(x.getStringAttribute("type"), p.type)) { error = "Unknown instrument type in preset."; return false; }
    p.name = x.getStringAttribute("name").substring(0, 120).trim(); if (p.name.isEmpty()) { error = "Preset has no name."; return false; }
    p.category = x.getStringAttribute("category").substring(0, 60); p.tags = x.getStringAttribute("tags").substring(0, 300); p.author = x.getStringAttribute("author").substring(0, 120);
    p.values = typeDefaults(p.type);
    for (auto* c : x.getChildIterator()) {
      if (c->hasTagName("Param")) {
        const int i = paramIndex(c->getStringAttribute("id")); const double v = c->getDoubleAttribute("value", std::numeric_limits<double>::quiet_NaN());
        if (i < 0 || !std::isfinite(v)) { error = "Invalid preset parameter."; return false; }
        p.values[(size_t)i] = clampParam(i, (float)v);
      } else if (c->hasTagName("Samples")) { if (!isSampler(p.type)) { error = "Samples in a non-sampler preset."; return false; } p.samples = c->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader()); }
      else { error = "Invalid preset element."; return false; }
    }
    out = std::move(p); return true;
  }
  Preset clone() const { Preset p; p.name = name; p.category = category; p.tags = tags; p.author = author; p.type = type; p.values = values; p.samples = samples; p.factory = factory; return p; }
  Preset() = default; Preset(Preset&&) = default; Preset& operator=(Preset&&) = default;
  Preset(const Preset& o) { *this = o.clone(); }
  Preset& operator=(const Preset& o) { if (this != &o) { name = o.name; category = o.category; tags = o.tags; author = o.author; type = o.type; values = o.values; samples = o.samples; factory = o.factory; } return *this; }
};

// ------------------------------------------------------------------------------------------------ engine
inline constexpr int maxVoices = 96;     // physical voices; Polyphony limits the sounding ones, the rest fade stolen notes
inline constexpr int maxChunk = 256;     // internal render block
inline constexpr int maxPartials = 40;
inline constexpr int wheelCount = 92;    // tonewheels: MIDI 24 .. 115

struct Voice {
  bool active = false, gate = false, sustained = false, sostenuto = false, fading = false;
  Type kind = Type::Piano;
  int key = 60, channel = 0; float vel = 0.f, note = 60.f, targetNote = 60.f, glideStep = 0.f;
  std::uint64_t order = 0; juce::int64 age = 0; float fade = 1.f, fadeMul = 1.f, panL = 1.f, panR = 1.f;
  float polyPressure = 0.f;
  dsp::Adsr amp, filt; dsp::Svf f1, f2; dsp::Rng rng;
  // synth
  std::array<dsp::Osc, 7> o1, o2; dsp::Osc sub; float lastPitchRatio = -1.f; int unison = 1;
  // piano (modal partials)
  int partials = 0; float pitchRatio = 1.f, damped = 1.f, hammer = 0.f, hammerMul = 0.f, hammerLp = 0.f;
  std::array<float, maxPartials> re{}, im{}, cr{}, ci{}, a1{}, a2{}, d1{}, d2{}, w{};
  // electric piano
  double pc = 0, pm = 0, pb = 0; float epAmp = 0, epMul = 1, epIndex = 0, epIndexMul = 1, bell = 0, bellMul = 1, releaseMul = 1;
  // sampler
  const Zone* zone = nullptr; const SampleData* sample = nullptr; double pos = 0, inc = 1; float zoneGain = 1.f; std::uint64_t mapGen = 0;
};

class SoundEngine {
 public:
  Values p = typeDefaults(Type::Piano);
  Type type = Type::Piano;
  const SampleMap* map = nullptr;

  void prepare(double sampleRate) {
    rate = sampleRate > 0 ? sampleRate : 48000.0;
    chorus.prepare(rate); delay.prepare(rate); rotary.prepare(rate); scanner.prepare(rate);
    reverb.setSampleRate(rate);
    for (auto* b : {&bufL, &bufR, &organBuf}) b->assign(maxChunk, 0.f);
    level.setTime(0.03, rate); expr.setTime(0.02, rate); level.reset(dsp::dbToGain(p[P::Level])); expr.reset(1.f);
    for (int w = 0; w < wheelCount; ++w) { const double inc = dsp::tau * dsp::noteHz(24 + w) / rate; wheelCr[(size_t)w] = (float)std::cos(inc); wheelCi[(size_t)w] = (float)std::sin(inc); wheelRe[(size_t)w] = 1.f; wheelIm[(size_t)w] = 0.f; }
    wheelK = (float)(1.0 - std::exp(-1.0 / (0.003 * rate)));
    reset();
  }
  void reset() {
    for (auto& v : voices) v.active = false;
    chorus.reset(); delay.reset(); rotary.reset(); scanner.reset(); reverb.reset();
    resetControllers(); wheelGain.fill(0.f); wheelTarget.fill(0.f); percGain.fill(0.f); percTarget.fill(0.f); organKeys.reset(); percEnv = 0.f; click = 0.f;
    toneLp[0] = toneLp[1] = 0.f; quietSamples = 0; idle = true; monoCount = 0; rrCounter.fill(0);
  }
  void resetControllers() { for (int c = 0; c < 16; ++c) { bend[(size_t)c] = 0.f; pressure[(size_t)c] = 0.f; sustain[(size_t)c] = false; sostenuto[(size_t)c] = false; soft[(size_t)c] = false; } mod = 0.f; expression = 1.f; volume = 1.f; }

  // Audio thread. Installs a new sound; voices still sounding from the previous sound fade out quickly.
  void configure(Type t, const Values& values, const SampleMap* m) {
    for (auto& v : voices) if (v.active) startFade(v, 0.012);
    organKeys.reset(); wheelTarget.fill(0.f); percTarget.fill(0.f); monoCount = 0;
    type = t; p = values; map = m;
  }

  // ---- events (audio thread)
  void noteOn(int channel, int key, float velocity) {
    if (velocity <= 0.f) { noteOff(channel, key); return; }
    idle = false; quietSamples = 0;
    const int c = std::clamp(channel, 0, 15);
    if (soft[(size_t)c]) velocity *= .72f;
    if (type == Type::Organ) { organNoteOn(key); return; }
    if (isSampler(type)) { samplerNoteOn(c, key, velocity); return; }
    if (isSynth(type) && p[P::Mono] >= .5f) { monoNoteOn(c, key, velocity); return; }
    // a key struck again while its previous strikes still ring: keep at most two per key
    int same = 0; Voice* oldest = nullptr;
    for (auto& v : voices) if (v.active && !v.fading && v.key == key && v.channel == c) { ++same; if (!oldest || v.order < oldest->order) oldest = &v; }
    if (same >= 2 && oldest) startFade(*oldest, 0.03);
    if (auto* v = allocate()) startVoice(*v, c, key, velocity);
  }
  void noteOff(int channel, int key) {
    const int c = std::clamp(channel, 0, 15);
    if (type == Type::Organ) organNoteOff(key);
    if (isSynth(type) && p[P::Mono] >= .5f && monoNoteOff(c, key)) return;
    for (auto& v : voices) if (v.active && v.gate && v.key == key && v.channel == c) {
      v.gate = false;
      if (v.kind == Type::Drums || (v.zone && v.zone->oneShot)) continue;   // one-shots ignore note-off
      if (sustain[(size_t)c]) v.sustained = true; else if (!v.sostenuto) release(v);
    }
  }
  void controller(int channel, int number, int value) {
    const int c = std::clamp(channel, 0, 15); const float x = std::clamp(value, 0, 127) / 127.f;
    switch (number) {
      case 1: mod = x; break;
      case 7: volume = x * x; break;
      case 11: expression = x; break;
      case 64: { const bool down = value >= 64; if (sustain[(size_t)c] && !down) for (auto& v : voices) if (v.active && v.channel == c && v.sustained && !v.gate && !v.sostenuto) { v.sustained = false; release(v); }
                 sustain[(size_t)c] = down; break; }
      case 66: { const bool down = value >= 64;
                 if (down && !sostenuto[(size_t)c]) for (auto& v : voices) if (v.active && v.channel == c && v.gate) v.sostenuto = true;
                 if (!down && sostenuto[(size_t)c]) for (auto& v : voices) if (v.active && v.channel == c && v.sostenuto) { v.sostenuto = false; if (!v.gate) { if (sustain[(size_t)c]) v.sustained = true; else release(v); } }
                 sostenuto[(size_t)c] = down; break; }
      case 67: soft[(size_t)c] = value >= 64; break;
      case 120: for (auto& v : voices) if (v.active) startFade(v, 0.004); organKeys.reset(); wheelTarget.fill(0.f); percTarget.fill(0.f); break;   // all sound off
      case 121: resetControllers(); break;
      case 123: allNotesOff(c); break;
      default: break;
    }
  }
  void pitchBend(int channel, int value) { bend[(size_t)std::clamp(channel, 0, 15)] = std::clamp((value - 8192) / 8192.f, -1.f, 1.f); }
  void channelPressure(int channel, int value) { pressure[(size_t)std::clamp(channel, 0, 15)] = std::clamp(value, 0, 127) / 127.f; }
  void polyPressure(int channel, int key, int value) { for (auto& v : voices) if (v.active && v.key == key && v.channel == std::clamp(channel, 0, 15)) v.polyPressure = std::clamp(value, 0, 127) / 127.f; }
  void allNotesOff(int c) {
    sustain[(size_t)c] = false; sostenuto[(size_t)c] = false;
    for (auto& v : voices) if (v.active && v.channel == c) { v.gate = false; v.sustained = false; v.sostenuto = false; if (!(v.zone && v.zone->oneShot)) release(v); }
    if (type == Type::Organ) { organKeys.reset(); wheelTarget.fill(0.f); percTarget.fill(0.f); }
    monoCount = 0;
  }
  void panic() { for (int c = 0; c < 16; ++c) allNotesOff(c); for (auto& v : voices) if (v.active) startFade(v, 0.006); organKeys.reset(); wheelTarget.fill(0.f); percTarget.fill(0.f); }

  // ---- rendering (audio thread): adds n <= maxChunk samples to L / R
  void render(float* L, float* R, int n) {
    if (idle) return;
    std::fill(bufL.begin(), bufL.begin() + n, 0.f); std::fill(bufR.begin(), bufR.begin() + n, 0.f);
    int sounding = 0;
    for (auto& v : voices) if (v.active) { ++sounding; renderVoice(v, n); }
    renderOrgan(n);
    applyEffects(n);
    float peak = 0.f;
    const float target = dsp::dbToGain(p[P::Level]) * volume;
    for (int i = 0; i < n; ++i) {
      const float g = level.next(target), e = expr.next(expression * expression);
      const float l = bufL[(size_t)i] * g * e, r = bufR[(size_t)i] * g * e;
      L[i] += l; R[i] += r; peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
    }
    if (sounding == 0 && !organSounding() && peak < 1e-5f) { quietSamples += n; if (quietSamples > (juce::int64)(rate * 3)) { idle = true; chorus.reset(); delay.reset(); rotary.reset(); scanner.reset(); reverb.reset(); } }
    else quietSamples = 0;
  }

  int activeVoices() const { int k = 0; for (auto& v : voices) if (v.active && !v.fading) ++k; return k; }
  int soundingVoices() const { int k = 0; for (auto& v : voices) if (v.active) ++k; return k + (organSounding() ? (int)organKeys.count() : 0); }
  bool silent() const { return idle; }
  bool organSounding() const { for (int w = 0; w < wheelCount; ++w) if (wheelGain[(size_t)w] > 1e-5f || wheelTarget[(size_t)w] > 0.f) return true; return percEnv > 1e-4f && organKeys.any(); }
  std::uint64_t oldestMapGeneration(std::uint64_t current) const { std::uint64_t g = current; for (auto& v : voices) if (v.active && v.sample) g = std::min(g, v.mapGen); return g; }
  float rotorHz() const { return rotary.hornHz; }
  int heldKeys() const { int k = 0; for (auto& v : voices) if (v.active && v.gate) ++k; return k + (int)organKeys.count(); }

 private:
  double rate = 48000;
  std::array<Voice, maxVoices> voices; std::uint64_t counter = 0;
  std::array<float, 16> bend{}, pressure{}; std::array<bool, 16> sustain{}, sostenuto{}, soft{};
  float mod = 0.f, expression = 1.f, volume = 1.f, lfoPhase = 0.f, motionPhase = 0.f;
  std::vector<float> bufL, bufR, organBuf;
  dsp::Chorus chorus; dsp::StereoDelay delay; dsp::Rotary rotary; dsp::Scanner scanner; dsp::AutoPan autopan; juce::Reverb reverb;
  dsp::Smooth level, expr; float toneLp[2] = {0, 0}; juce::int64 quietSamples = 0; bool idle = true;
  // organ
  std::array<float, wheelCount> wheelRe{}, wheelIm{}, wheelCr{}, wheelCi{}, wheelGain{}, wheelTarget{}, percGain{}, percTarget{};
  std::bitset<128> organKeys; float percEnv = 0.f, wheelK = .01f, click = 0.f; dsp::Rng clickRng; dsp::Svf clickHp;
  // mono legato
  std::array<std::pair<int, float>, 16> monoStack{}; int monoCount = 0;
  std::array<std::uint32_t, 128> rrCounter{};

  // ---- voice management
  Voice* allocate() {
    const int limit = std::clamp((int)p[P::Polyphony], 1, 64);
    int sounding = 0; Voice* free = nullptr;
    for (auto& v : voices) { if (v.active && !v.fading) ++sounding; else if (!v.active && !free) free = &v; }
    while (sounding >= limit) {   // steal: oldest released voice first, then the oldest held one
      Voice* victim = nullptr;
      for (auto& v : voices) if (v.active && !v.fading && !v.gate && (!victim || v.order < victim->order)) victim = &v;
      if (!victim) for (auto& v : voices) if (v.active && !v.fading && (!victim || v.order < victim->order)) victim = &v;
      if (!victim) break;
      startFade(*victim, 0.005); --sounding;
    }
    if (!free) {   // every physical voice busy (fades included): reuse the quietest fading voice
      for (auto& v : voices) if (v.active && v.fading && (!free || v.fade < free->fade)) free = &v;
      if (!free) return nullptr;
    }
    return free;
  }
  static void startFadeImpl(Voice& v, double seconds, double rate) { if (!v.fading) { v.fading = true; v.fadeMul = dsp::decayCoeff(seconds, rate); } }
  void startFade(Voice& v, double seconds) { startFadeImpl(v, seconds, rate); }
  void release(Voice& v) {
    v.amp.off(); v.filt.off();
    if (v.kind == Type::Piano) v.damped = v.key >= 89 ? 1.f : dsp::decayCoeff(std::max(.02, (double)p[P::Release] * (1.0 + (88 - v.key) / 50.0)), rate);
    if (v.kind == Type::ElectricPiano) v.releaseMul = dsp::decayCoeff(std::max(.02f, p[P::Release]), rate);
  }
  float velGain(float vel) const { const float s = p[P::Velocity]; return (1.f - s) + s * vel * vel; }

  void startVoice(Voice& v, int c, int key, float vel) {
    v = Voice{}; v.active = true; v.gate = true; v.kind = type; v.key = key; v.channel = c; v.vel = vel; v.note = v.targetNote = (float)key; v.order = ++counter;
    v.rng.seed((std::uint32_t)(counter * 2654435761u)); v.sostenuto = false;
    const float panPos = std::clamp((key - 64) / 40.f, -1.f, 1.f) * p[P::Width] * .6f;
    v.panL = std::sqrt(.5f * (1.f - panPos)); v.panR = std::sqrt(.5f * (1.f + panPos));
    switch (type) {
      case Type::Piano: startPiano(v); break;
      case Type::ElectricPiano: startEp(v); break;
      default: startSynth(v); break;
    }
  }

  // ---- acoustic piano
  void startPiano(Voice& v) {
    const double f0 = dsp::noteHz(v.key), B = 0.00012 * std::exp((v.key - 21) * 0.038), hardness = .3 + .7 * p[P::Character];
    const double tau0 = 16.0 * std::exp(-(v.key - 21) * 0.032) * p[P::Decay] + .25;
    const double expo = 2.3 - 1.4 * hardness * (.35 + .65 * v.vel), strike = 1.0 / 7.3;
    int n = 0; double norm = 0;
    for (int k = 1; k <= 28 && n < maxPartials - 3; ++k) {
      const double fk = f0 * k * std::sqrt(1 + B * k * k); if (fk > rate * .45 || fk > 18000) break;
      const double a = std::pow(k, -expo) * std::abs(std::sin(dsp::pi * k * strike)) + 1e-4;
      const double t1 = tau0 / (1 + .45 * (k - 1)) * .22, t2 = tau0 / (1 + .25 * (k - 1));
      const int strings = k <= 3 && v.key > 32 ? 2 : 1;
      for (int s = 0; s < strings; ++s) {
        const double detune = strings == 2 ? (s ? 1.0006 : .9994) : 1.0;
        addPartial(v, n++, fk * detune, a / strings, dsp::decayCoeff(t1, rate), dsp::decayCoeff(t2, rate), .62f);
        norm += a / strings;
      }
    }
    v.partials = n;
    const float g = (float)(.3 / std::max(norm, 1e-3)) * (.08f + .92f * velGain(v.vel));
    for (int i = 0; i < n; ++i) { v.a1[(size_t)i] *= g; v.a2[(size_t)i] *= g; }
    v.hammer = .05f * v.vel * v.vel * (float)hardness; v.hammerMul = dsp::decayCoeff(.004, rate); v.damped = 1.f; v.pitchRatio = 1.f;
  }
  void addPartial(Voice& v, int i, double hz, double amp, float m1, float m2, float split) {
    const double inc = dsp::tau * hz / rate; v.w[(size_t)i] = (float)inc;
    v.cr[(size_t)i] = (float)std::cos(inc); v.ci[(size_t)i] = (float)std::sin(inc); v.re[(size_t)i] = 0.f; v.im[(size_t)i] = 1.f;   // starts at sin = 0 (im is the output)
    v.re[(size_t)i] = 1.f; v.im[(size_t)i] = 0.f;
    v.a1[(size_t)i] = (float)(amp * split); v.a2[(size_t)i] = (float)(amp * (1 - split)); v.d1[(size_t)i] = m1; v.d2[(size_t)i] = m2;
  }
  void renderPiano(Voice& v, int n) {
    const float ratio = std::exp2(bend[(size_t)v.channel] * p[P::BendRange] / 12.f);
    if (std::abs(ratio - v.pitchRatio) > 1e-6f) { v.pitchRatio = ratio; for (int i = 0; i < v.partials; ++i) { v.cr[(size_t)i] = std::cos(v.w[(size_t)i] * ratio); v.ci[(size_t)i] = std::sin(v.w[(size_t)i] * ratio); } }
    const float damp = v.damped; const int P_ = v.partials; float energy = 0.f;
    float* re = v.re.data(); float* im = v.im.data(); const float* cr = v.cr.data(); const float* ci = v.ci.data(); float* a1 = v.a1.data(); float* a2 = v.a2.data(); const float* d1 = v.d1.data(); const float* d2 = v.d2.data();
    const float bright = 1.f + .6f * p[P::Tone];
    for (int s = 0; s < n; ++s) {
      float sum = 0.f;
      for (int i = 0; i < P_; ++i) {
        const float r = re[i] * cr[i] - im[i] * ci[i], m = im[i] * cr[i] + re[i] * ci[i];
        re[i] = r; im[i] = m; a1[i] *= d1[i] * damp; a2[i] *= d2[i] * damp; sum += m * (a1[i] + a2[i]);
      }
      // hammer felt noise, low-passed
      if (v.hammer > 1e-6f) { v.hammerLp += .35f * (v.rng.next() - v.hammerLp); sum += v.hammerLp * v.hammer; v.hammer *= v.hammerMul; }
      sum *= v.fade; if (v.fading) v.fade *= v.fadeMul;
      bufL[(size_t)s] += sum * v.panL * bright; bufR[(size_t)s] += sum * v.panR * bright;
    }
    for (int i = 0; i < P_; ++i) { const float mag = std::sqrt(re[i] * re[i] + im[i] * im[i]); if (mag > 0) { re[i] /= mag; im[i] /= mag; } energy += a1[i] + a2[i]; }
    // drop partials that have died away (keeps the inner loop short)
    for (int i = 0; i < v.partials;) {
      if (v.a1[(size_t)i] + v.a2[(size_t)i] < 2e-6f) { const int last = --v.partials;
        v.re[(size_t)i] = v.re[(size_t)last]; v.im[(size_t)i] = v.im[(size_t)last]; v.cr[(size_t)i] = v.cr[(size_t)last]; v.ci[(size_t)i] = v.ci[(size_t)last]; v.a1[(size_t)i] = v.a1[(size_t)last]; v.a2[(size_t)i] = v.a2[(size_t)last]; v.d1[(size_t)i] = v.d1[(size_t)last]; v.d2[(size_t)i] = v.d2[(size_t)last]; v.w[(size_t)i] = v.w[(size_t)last];
      } else ++i;
    }
    if (energy < 3e-5f || v.partials == 0 || (v.fading && v.fade < 1e-4f)) v.active = false;
  }

  // ---- electric piano (tine FM)
  void startEp(Voice& v) {
    const float vg = velGain(v.vel);
    v.epAmp = .22f * (.1f + .9f * vg); v.epMul = dsp::decayCoeff((6.5 - (v.key - 30) * .055) * p[P::Decay], rate);
    v.epIndex = (.25f + 2.2f * v.vel * v.vel) * (.6f + .8f * p[P::Drive]); v.epIndexMul = dsp::decayCoeff(.9, rate);
    v.bell = .35f * p[P::Character] * (.3f + .7f * v.vel); v.bellMul = dsp::decayCoeff(.35, rate); v.releaseMul = 1.f;
    v.pc = v.pm = v.pb = 0;
  }
  void renderEp(Voice& v, int n) {
    const double hz = dsp::noteHz(v.key + bend[(size_t)v.channel] * p[P::BendRange] + vibrato(v) * .35f);
    const double ic = dsp::tau * hz / rate, ib = dsp::tau * hz * 14.0 / rate; const bool bellOk = hz * 14 < rate * .45;
    const float drive = 1.f + 3.f * p[P::Drive];
    for (int s = 0; s < n; ++s) {
      v.pm += ic; v.pc += ic; v.pb += ib;
      if (v.pc > dsp::tau) { v.pc -= dsp::tau; v.pm -= dsp::tau; } if (v.pb > dsp::tau) v.pb -= dsp::tau;
      float y = (float)std::sin(v.pc + v.epIndex * std::sin(v.pm)) * v.epAmp;
      if (bellOk) y += (float)std::sin(v.pb) * v.bell * v.epAmp;
      y = std::tanh(y * drive + .15f * y * y * drive) / drive;   // pickup: soft, slightly asymmetric
      v.epAmp *= v.epMul * v.releaseMul; v.epIndex *= v.epIndexMul; v.bell *= v.bellMul;
      y *= v.fade; if (v.fading) v.fade *= v.fadeMul;
      bufL[(size_t)s] += y * v.panL; bufR[(size_t)s] += y * v.panR;
    }
    if (v.epAmp < 2e-5f || (v.fading && v.fade < 1e-4f)) v.active = false;
  }

  // ---- synth voice (poly / bass / pads; also the multisample filter)
  float vibrato(const Voice& v) const {
    const float depth = mod * p[P::Vibrato] + (pressure[(size_t)v.channel] + v.polyPressure) * p[P::Aftertouch] * .4f;
    return depth * std::sin((float)dsp::tau * lfoPhase);
  }
  void startSynth(Voice& v) {
    v.amp.set(rate, p[P::Attack], p[P::Decay], p[P::Sustain], p[P::Release]); v.amp.on();
    v.filt.set(rate, std::min(p[P::Attack], 2.f), p[P::FilterDecay], 0.f, p[P::Release]); v.filt.on();
    v.unison = std::clamp((int)p[P::Unison], 1, 7);
    for (int u = 0; u < 7; ++u) { v.o1[(size_t)u].phase = v.rng.next() * .5f + .5f; v.o2[(size_t)u].phase = v.rng.next() * .5f + .5f; }
    v.sub.phase = 0.f; v.f1.reset(); v.f2.reset();
  }
  void renderSynth(Voice& v, int n) {
    const float vg = velGain(v.vel);
    const int w1 = (int)p[P::Osc1Wave], w2 = (int)p[P::Osc2Wave], mode = (int)p[P::FilterMode], uni = v.unison;
    const float mix = p[P::OscMix], subLevel = p[P::Sub], noise = p[P::Noise], spread = p[P::Spread];
    const float bendSt = bend[(size_t)v.channel] * p[P::BendRange];
    const float drive = p[P::Drive];
    for (int s0 = 0; s0 < n; s0 += 16) {
      const int m = std::min(16, n - s0);
      // glide (mono)
      if (v.note != v.targetNote) { const float d = v.targetNote - v.note; v.note = std::abs(d) <= v.glideStep * m ? v.targetNote : v.note + (d > 0 ? 1.f : -1.f) * v.glideStep * m; }
      const float pitch = v.note + bendSt + vibrato(v) * .5f;
      const float base = (float)(dsp::noteHz(pitch) / rate), base2 = base * std::exp2((p[P::Osc2Semi] + p[P::Osc2Detune] / 100.f) / 12.f);
      const float motion = p[P::Character] * .8f * std::sin((float)dsp::tau * motionPhase + v.order * .7f);
      const float at = (pressure[(size_t)v.channel] + v.polyPressure) * p[P::Aftertouch];
      const float fenv = v.filt.level;
      const double cutoff = p[P::Cutoff] * std::exp2(p[P::FilterEnv] * 6.f * fenv + p[P::KeyTrack] * (v.note - 60.f) / 12.f + (vg - .7f) * 1.2f * p[P::Velocity] + at * 2.f + motion);
      v.f1.set(cutoff, p[P::Resonance], rate); v.f2.set(cutoff, p[P::Resonance] * .5, rate);
      for (int s = s0; s < s0 + m; ++s) {
        float a = 0.f, b = 0.f;
        for (int u = 0; u < uni; ++u) {
          const float det = uni == 1 ? 0.f : (u / (float)(uni - 1) - .5f) * spread * .03f;
          a += v.o1[(size_t)u].next(w1, base * (1.f + det)); b += v.o2[(size_t)u].next(w2, base2 * (1.f - det));
        }
        float x = (a * (1.f - mix) + b * mix) / std::sqrt((float)uni);
        if (subLevel > 0) x += subLevel * v.sub.next(1, base * .5f);
        if (noise > 0) x += noise * v.rng.next();
        float y;
        if (mode == 0) { v.f1.process(x); y = v.f2.process(v.f1.lp); }
        else { v.f1.process(x); y = mode == 1 ? v.f1.lp : mode == 2 ? v.f1.bp : v.f1.hp; }
        if (drive > 0) y = std::tanh(y * (1.f + 4.f * drive)) / (1.f + drive);
        const float e = v.amp.next(); v.filt.next();
        y *= e * .2f * (.15f + .85f * vg) * v.fade; if (v.fading) v.fade *= v.fadeMul;
        bufL[(size_t)s] += y * v.panL; bufR[(size_t)s] += y * v.panR;
      }
    }
    if (!v.amp.active() || (v.fading && v.fade < 1e-4f)) v.active = false;
  }
  void monoNoteOn(int c, int key, float vel) {
    for (int i = 0; i < monoCount; ++i) if (monoStack[(size_t)i].first == key) { std::copy(monoStack.begin() + i + 1, monoStack.begin() + monoCount, monoStack.begin() + i); --monoCount; break; }
    if (monoCount == (int)monoStack.size()) { std::copy(monoStack.begin() + 1, monoStack.end(), monoStack.begin()); --monoCount; }
    monoStack[(size_t)monoCount++] = {key, vel};
    Voice* cur = nullptr; for (auto& v : voices) if (v.active && !v.fading && v.kind == type && (!cur || v.order > cur->order)) cur = &v;
    if (cur && (cur->gate || cur->sustained) && cur->amp.active()) {   // legato: glide, no retrigger
      cur->targetNote = (float)key; cur->key = key; cur->gate = true; cur->sustained = false;
      cur->glideStep = glideStep(cur->note, (float)key); if (p[P::Glide] <= 0.f) cur->note = (float)key; return;
    }
    const float from = cur ? cur->note : (float)key;
    if (cur) startFade(*cur, 0.004);
    if (auto* v = allocate()) { startVoice(*v, c, key, vel); if (cur && p[P::Glide] > 0.f) { v->note = from; v->glideStep = glideStep(from, (float)key); } }
  }
  bool monoNoteOff(int c, int key) {
    int at = -1; for (int i = 0; i < monoCount; ++i) if (monoStack[(size_t)i].first == key) at = i;
    if (at < 0) return false;
    std::copy(monoStack.begin() + at + 1, monoStack.begin() + monoCount, monoStack.begin() + at); --monoCount;
    Voice* cur = nullptr; for (auto& v : voices) if (v.active && !v.fading && v.kind == type && (!cur || v.order > cur->order)) cur = &v;
    if (!cur || cur->key != key) return true;
    if (monoCount > 0) { const int back = monoStack[(size_t)monoCount - 1].first; cur->key = back; cur->targetNote = (float)back; cur->glideStep = glideStep(cur->note, (float)back); if (p[P::Glide] <= 0.f) cur->note = (float)back; return true; }
    cur->gate = false; if (sustain[(size_t)c]) cur->sustained = true; else release(*cur);
    return true;
  }
  float glideStep(float from, float to) const { const float g = p[P::Glide]; return g <= 0.f ? 1000.f : std::abs(to - from) / (float)(g * rate); }

  // ---- sampler (drums / multisample)
  void samplerNoteOn(int c, int key, float vel) {
    if (!map || map->zones.empty()) return;
    const int v127 = std::clamp((int)std::lround(vel * 127.f), 1, 127);
    int maxRr = 0; for (auto& z : map->zones) if (z.matches(key, v127)) maxRr = std::max(maxRr, z.roundRobin);
    const int pick = maxRr > 0 ? (int)(rrCounter[(size_t)key]++ % (std::uint32_t)maxRr) + 1 : 0;
    for (auto& z : map->zones) {
      if (!z.matches(key, v127) || !z.sample || z.sample->frames() < 2) continue;
      if (z.roundRobin != 0 && z.roundRobin != pick) continue;
      if (z.choke > 0) for (auto& o : voices) if (o.active && o.zone && o.zone->choke == z.choke && o.mapGen == map->generation && !o.fading) startFade(o, 0.006);
      auto* v = allocate(); if (!v) return;
      *v = Voice{}; v->active = true; v->gate = true; v->kind = type; v->key = key; v->channel = c; v->vel = vel; v->note = (float)key; v->order = ++counter;
      v->zone = &z; v->sample = z.sample.get(); v->mapGen = map->generation; v->pos = (double)std::clamp<juce::int64>(z.start, 0, z.sample->frames() - 2);
      const float decayScale = type == Type::Drums ? p[P::Decay] : 1.f;
      if (type == Type::Drums) v->amp.set(rate, p[P::Attack], std::max(.05f, decayScale * 2.5f), 0.f, p[P::Release]); else v->amp.set(rate, p[P::Attack], p[P::Decay], p[P::Sustain], p[P::Release]);
      v->amp.on();
      v->filt.set(rate, .001f, std::max(.05f, p[P::Decay]), 0.f, p[P::Release]); v->filt.on();
      v->zoneGain = dsp::dbToGain(z.gainDb) * (.1f + .9f * velGain(vel));
      const float panPos = std::clamp(z.pan + (type == Type::Multisample ? std::clamp((key - 64) / 40.f, -1.f, 1.f) * p[P::Width] * .4f : 0.f), -1.f, 1.f);
      v->panL = std::sqrt(.5f * (1.f - panPos)) * 1.4142f; v->panR = std::sqrt(.5f * (1.f + panPos)) * 1.4142f;
      v->f1.reset(); v->f2.reset();
    }
  }
  void renderSample(Voice& v, int n) {
    const auto& z = *v.zone; const auto& d = *v.sample;
    const double semis = (v.key - z.root) + z.tune / 100.0 + (type == Type::Drums ? 0.0 : bend[(size_t)v.channel] * p[P::BendRange] + vibrato(v) * .5);
    v.inc = std::exp2(semis / 12.0) * d.rate / rate;
    const juce::int64 end = z.endFrame(); const bool loop = z.hasLoop() && z.loopEnd <= end; const double loopLen = loop ? (double)(z.loopEnd - z.loopStart) : 0;
    const float* L = d.left.data(); const float* R = d.stereo() ? d.right.data() : L; const juce::int64 frames = d.frames();
    const bool filtered = p[P::Cutoff] < 19500.f;
    if (filtered) { const double cutoff = p[P::Cutoff] * std::exp2(p[P::FilterEnv] * 5.f * v.filt.level + (velGain(v.vel) - .7f) * p[P::Velocity]); v.f1.set(cutoff, p[P::Resonance], rate); v.f2.set(cutoff, p[P::Resonance], rate); }
    auto at = [&](const float* x, juce::int64 i) { return x[(size_t)std::clamp<juce::int64>(i, 0, frames - 1)]; };
    for (int s = 0; s < n; ++s) {
      if (loop && v.pos >= (double)z.loopEnd) v.pos -= loopLen;
      if (v.pos >= (double)end - 1) { v.active = false; break; }
      const juce::int64 i = (juce::int64)v.pos; const float t = (float)(v.pos - (double)i);
      auto hermite = [&](const float* x) { const float xm = at(x, i - 1), x0 = at(x, i), x1 = at(x, i + 1), x2 = at(x, i + 2);
        const float c1 = .5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.f * x1 - .5f * x2, c3 = .5f * (x2 - xm) + 1.5f * (x0 - x1); return ((c3 * t + c2) * t + c1) * t + x0; };
      float l = hermite(L), r = d.stereo() ? hermite(R) : l;
      if (filtered) { l = v.f1.process(l); r = v.f2.process(r); }
      const float e = v.amp.next() * v.zoneGain * v.fade; v.filt.next(); if (v.fading) v.fade *= v.fadeMul;
      bufL[(size_t)s] += l * e * v.panL * .5f; bufR[(size_t)s] += r * e * v.panR * .5f;
      v.pos += v.inc;
    }
    if (!v.amp.active() || (v.fading && v.fade < 1e-4f)) v.active = false;
  }

  void renderVoice(Voice& v, int n) {
    ++v.age;
    if (v.sample) { renderSample(v, n); return; }
    switch (v.kind) {
      case Type::Piano: renderPiano(v, n); break;
      case Type::ElectricPiano: renderEp(v, n); break;
      default: renderSynth(v, n); break;
    }
  }

  // ---- tonewheel organ
  static constexpr int drawOffset[9] = {-12, 7, 0, 12, 19, 24, 28, 31, 36};
  static int wheelFor(int note) { while (note < 24) note += 12; while (note > 24 + wheelCount - 1) note -= 12; return note - 24; }
  static float drawLevel(float d) { return d <= 0.f ? 0.f : std::pow(10.f, (d - 8.f) * 3.f / 20.f); }
  void organTargets() {
    wheelTarget.fill(0.f); percTarget.fill(0.f);
    const bool perc = p[P::PercOn] >= .5f; const int percOffset = p[P::PercThird] >= .5f ? 19 : 12;
    for (int k = 0; k < 128; ++k) if (organKeys[(size_t)k]) {
      for (int d = 0; d < 9; ++d) { if (perc && d == 8) continue;   // percussion takes the 1' drawbar's keying contact
        wheelTarget[(size_t)wheelFor(k + drawOffset[d])] += drawLevel(p[(size_t)(P::Draw16 + d)]); }
      if (perc) percTarget[(size_t)wheelFor(k + percOffset)] += 1.f;
    }
  }
  void organNoteOn(int key) {
    if (organKeys.none()) percEnv = 1.f;   // single trigger: only when every key was up
    organKeys.set((size_t)std::clamp(key, 0, 127)); organTargets(); click = std::max(click, p[P::Click]);
  }
  void organNoteOff(int key) { if (!organKeys[(size_t)std::clamp(key, 0, 127)]) return; organKeys.reset((size_t)std::clamp(key, 0, 127)); organTargets(); click = std::max(click, p[P::Click] * .6f); }
  void renderOrgan(int n) {
    if (type != Type::Organ && !organSounding()) return;
    if (!organSounding() && click < 1e-4f) return;
    const float percMul = dsp::decayCoeff(p[P::PercFast] >= .5f ? .55 : 1.6, rate), clickMul = dsp::decayCoeff(.006, rate);
    const float normal = p[P::PercOn] >= .5f ? .7f : 1.f, k = wheelK;
    float* out = organBuf.data();
    for (int s = 0; s < n; ++s) {
      float sum = 0.f, perc = 0.f;
      for (int w = 0; w < wheelCount; ++w) {
        auto& g = wheelGain[(size_t)w]; auto& pg = percGain[(size_t)w];
        g += (wheelTarget[(size_t)w] - g) * k; pg += (percTarget[(size_t)w] - pg) * k;
        if (g < 1e-6f && pg < 1e-6f) { const float r = wheelRe[(size_t)w] * wheelCr[(size_t)w] - wheelIm[(size_t)w] * wheelCi[(size_t)w]; wheelIm[(size_t)w] = wheelIm[(size_t)w] * wheelCr[(size_t)w] + wheelRe[(size_t)w] * wheelCi[(size_t)w]; wheelRe[(size_t)w] = r; continue; }
        const float r = wheelRe[(size_t)w] * wheelCr[(size_t)w] - wheelIm[(size_t)w] * wheelCi[(size_t)w], m = wheelIm[(size_t)w] * wheelCr[(size_t)w] + wheelRe[(size_t)w] * wheelCi[(size_t)w];
        wheelRe[(size_t)w] = r; wheelIm[(size_t)w] = m; sum += g * m; perc += pg * m;
      }
      float y = sum * .045f * normal + perc * percEnv * .09f;
      percEnv *= percMul;
      if (click > 1e-4f) { clickHp.set(2500, .3, rate); y += clickHp.process(clickRng.next()) * click * .12f; click *= clickMul; }
      out[s] = y;
    }
    for (int w = 0; w < wheelCount; ++w) { const float mag = std::sqrt(wheelRe[(size_t)w] * wheelRe[(size_t)w] + wheelIm[(size_t)w] * wheelIm[(size_t)w]); if (mag > 0) { wheelRe[(size_t)w] /= mag; wheelIm[(size_t)w] /= mag; } }
    scanner.process(out, n, (int)p[P::VibChorus]);
    if (p[P::Drive] > 0.f) { const float d = 1.f + 6.f * p[P::Drive]; for (int s = 0; s < n; ++s) out[s] = std::tanh(out[s] * d) / std::tanh(d) * .8f; }
    int speed = (int)p[P::RotarySpeed]; if (mod >= .5f) speed = 2;   // mod wheel up = fast rotor (half-moon switch)
    float tmpL[maxChunk], tmpR[maxChunk];
    rotary.process(out, tmpL, tmpR, n, speed, p[P::RotaryMix]);
    for (int s = 0; s < n; ++s) { bufL[(size_t)s] += tmpL[s]; bufR[(size_t)s] += tmpR[s]; }
  }

  // ---- instrument effects
  void applyEffects(int n) {
    float* L = bufL.data(); float* R = bufR.data();
    if (type == Type::ElectricPiano || p[P::Tremolo] > 0.f) autopan.process(L, R, n, p[P::Tremolo], p[P::TremoloRate], rate);
    lfoPhase += (float)(p[P::LfoRate] * n / rate); if (lfoPhase >= 1.f) lfoPhase -= std::floor(lfoPhase);
    motionPhase += (float)(.11 * n / rate); if (motionPhase >= 1.f) motionPhase -= 1.f;
    chorus.process(L, R, n, p[P::ChorusMix], type == Type::StringsPads ? .45f : .8f, type == Type::StringsPads ? 4.f : 2.5f);
    delay.process(L, R, n, p[P::DelayMix] * .6f, p[P::DelayTime], p[P::DelayFeedback]);
    if (p[P::Tone] != 0.f) {
      const float a = (float)(1.0 - std::exp(-dsp::tau * 900.0 / rate)), t = p[P::Tone];
      for (int s = 0; s < n; ++s) for (int c = 0; c < 2; ++c) { float* x = c ? R : L; toneLp[c] += a * (x[s] - toneLp[c]); const float hi = x[s] - toneLp[c]; x[s] = toneLp[c] * (1.f - .4f * t) + hi * (1.f + .8f * t); }
    }
    if (p[P::ReverbMix] > 0.f) {
      juce::Reverb::Parameters rp; rp.roomSize = .45f + .53f * p[P::ReverbSize]; rp.damping = .45f; rp.width = 1.f; rp.wetLevel = .45f * p[P::ReverbMix]; rp.dryLevel = 1.f - .35f * p[P::ReverbMix];
      reverb.setParameters(rp); reverb.processStereo(L, R, n);
    }
  }
};

}  // namespace pulse::native
