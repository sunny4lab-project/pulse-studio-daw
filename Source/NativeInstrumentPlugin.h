#pragma once
// Phase 9 (INST-P9-01): the native instruments as an AudioPluginInstance ("Pulse Native" format), so the existing
// eight-slot rack hosts them exactly like third-party instruments: same MIDI routing, MIDI effects, Arrangement
// playback, recording, parameter automation, mixer inputs, crash-safe hosting, project recall and bouncing.
//
// Fast preset switching with note-tail preservation: the plugin owns two sound engines. A new preset is installed in
// the idle engine and becomes active at the start of the next audio block; the previous engine keeps rendering its
// held, sustained and releasing notes (and its effect tails) with its own settings until they end. Note-offs,
// pedals and controllers reach both engines, so nothing is left hanging after a switch.
#include "NativeInstrument.h"

namespace pulse::native {

inline constexpr const char* formatName = "Pulse Native";
inline constexpr const char* idPrefix = "pulse-native:";

inline juce::PluginDescription describe(Type t) {
  juce::PluginDescription d;
  d.name = juce::String("Pulse ") + typeName(t); d.descriptiveName = d.name + " (built-in)"; d.pluginFormatName = formatName;
  d.category = "Instrument"; d.manufacturerName = "Pulse Studio"; d.version = "1.0"; d.fileOrIdentifier = juce::String(idPrefix) + typeId(t);
  d.uniqueId = d.deprecatedUid = 0x50530100 + (int)t; d.isInstrument = true; d.numInputChannels = 0; d.numOutputChannels = 2;
  return d;
}
inline juce::Array<juce::PluginDescription> descriptions() { juce::Array<juce::PluginDescription> a; for (int i = 0; i < typeCount; ++i) a.add(describe((Type)i)); return a; }
inline bool isNative(const juce::PluginDescription& d) { return d.pluginFormatName == formatName; }
inline bool typeFromIdentifier(const juce::String& id, Type& t) { return id.startsWith(idPrefix) && typeFromId(id.fromFirstOccurrenceOf(idPrefix, false, false), t); }

class NativeInstrumentPlugin final : public juce::AudioPluginInstance, private juce::Timer {
 public:
  // Host-visible parameter: plain values are kept in the plugin's units; edits mark the parameter dirty for the
  // audio thread (setValue is what both the UI and the rack's automation lanes call).
  struct Param final : juce::AudioPluginInstance::HostedParameter {
    NativeInstrumentPlugin& owner; const int index; std::atomic<float> plain; std::atomic<bool> dirty{false};
    Param(NativeInstrumentPlugin& o, int i) : owner(o), index(i), plain(paramDefs()[(size_t)i].def) {}
    float getValue() const override { return toNormalised(index, plain.load(std::memory_order_relaxed)); }
    void setValue(float n) override { plain.store(fromNormalised(index, n), std::memory_order_relaxed); if (!owner.syncing.load(std::memory_order_relaxed)) { dirty.store(true, std::memory_order_release); owner.anyDirty.store(true, std::memory_order_release); } }
    float getDefaultValue() const override { return toNormalised(index, paramDefs()[(size_t)index].def); }
    juce::String getName(int n) const override { return paramLabel((Type)owner.frontType.load(), index).substring(0, n); }
    juce::String getLabel() const override { return paramDefs()[(size_t)index].unit; }
    juce::String getText(float n, int) const override { return formatParam(index, fromNormalised(index, n)); }
    float getValueForText(const juce::String& t) const override { return toNormalised(index, t.retainCharacters("-0123456789.").getFloatValue()); }
    juce::String getParameterID() const override { return paramDefs()[(size_t)index].id; }
    int getNumSteps() const override { const auto& d = paramDefs()[(size_t)index]; return d.kind >= 2 ? (int)(d.max - d.min) + 1 : AudioProcessor::getDefaultNumParameterSteps(); }
    bool isDiscrete() const override { return paramDefs()[(size_t)index].kind >= 2; }
    bool isBoolean() const override { return paramDefs()[(size_t)index].kind == 3; }
  };

  explicit NativeInstrumentPlugin(Type t) : AudioPluginInstance(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)), constructed(t) {
    for (int i = 0; i < P::Count; ++i) { auto p = std::make_unique<Param>(*this, i); params[(size_t)i] = p.get(); addHostedParameter(std::move(p)); }
    for (auto& e : engines) e.prepare(48000.0);
    Preset init; init.type = t; init.values = typeDefaults(t); init.name = juce::String(typeName(t)); init.category = typeName(t);
    applyPreset(init);
    startTimerHz(25);
  }
  ~NativeInstrumentPlugin() override { stopTimer(); }

  // ---------------------------------------------------------------- message thread
  Type currentType() const { return (Type)frontType.load(); }
  juce::String presetName() const { return frontName; }
  MapPtr sampleMap() const { return frontMap; }
  const juce::StringArray& missingSamples() const { return missing; }

  // The sound as it is now (parameters as edited), as a self-contained preset.
  Preset currentPreset() const {
    Preset p; p.type = currentType(); p.name = frontName; p.category = frontCategory; p.tags = frontTags;
    for (int i = 0; i < P::Count; ++i) p.values[(size_t)i] = params[(size_t)i]->plain.load();
    if (isSampler(p.type) && frontMap && frontMap->generated.isEmpty()) p.samples = mapToXml(*frontMap)->toString(juce::XmlElement::TextFormat().singleLine().withoutHeader());
    return p;
  }
  // Installs a preset (any instrument type). Audible from the next audio block; notes already sounding keep their
  // sound. Returns a notice when samples are missing (the rest of the preset still loads).
  juce::String applyPreset(const Preset& preset) {
    missing.clear(); juce::String notice;
    MapPtr map;
    if (isSampler(preset.type)) {
      if (preset.samples.isNotEmpty()) { if (auto x = juce::parseXML(preset.samples)) { juce::String e; map = mapFromXml(*x, e, missing); if (e.isNotEmpty()) notice = e; } else notice = "Invalid sample map."; }
      if (!map) map = gen::named(preset.type == Type::Drums ? "drums" : "feltkeys");
      if (!missing.isEmpty()) notice = juce::String(missing.size()) + " sample file(s) not found: " + missing.joinIntoString(", ").substring(0, 300);
    }
    syncing.store(true);
    for (int i = 0; i < P::Count; ++i) { const float v = clampParam(i, preset.values[(size_t)i]); if (params[(size_t)i]->plain.load() != v) params[(size_t)i]->setValueNotifyingHost(toNormalised(i, v)); params[(size_t)i]->plain.store(v); }
    syncing.store(false);
    frontType.store((int)preset.type); frontName = preset.name; frontCategory = preset.category; frontTags = preset.tags;
    post(preset.type, map);
    updateHostDisplay(ChangeDetails().withProgramChanged(true).withParameterInfoChanged(true));
    return notice;
  }
  // Replaces only the sample map (sampler editing / import); parameters stay.
  void setSampleMap(MapPtr map) { if (!isSampler(currentType())) return; post(currentType(), std::move(map)); }
  juce::String importSamples(const juce::Array<juce::File>& files, bool replace) {
    juce::String error; auto made = mapFromFiles(files, currentType() == Type::Drums, error);
    if (!made) return error;
    auto m = std::make_shared<SampleMap>(); m->name = made->name;
    if (!replace && frontMap && frontMap->generated.isEmpty()) m->zones = frontMap->zones;
    for (auto& z : made->zones) m->zones.push_back(z);
    setSampleMap(m); return error;
  }
  void updateZone(int index, const Zone& z) {
    if (!frontMap || !juce::isPositiveAndBelow(index, (int)frontMap->zones.size())) return;
    auto m = std::make_shared<SampleMap>(); m->name = frontMap->name; m->zones = frontMap->zones; m->zones[(size_t)index] = z; setSampleMap(m);
  }
  void removeZone(int index) {
    if (!frontMap || !juce::isPositiveAndBelow(index, (int)frontMap->zones.size())) return;
    auto m = std::make_shared<SampleMap>(); m->name = frontMap->name; m->zones = frontMap->zones; m->zones.erase(m->zones.begin() + index); setSampleMap(m);
  }

  // Program list for MIDI program change / fast switching (stored in the plugin state).
  void setPrograms(std::vector<Preset> list) { programs = std::move(list); if (programs.size() > 128) programs.resize(128); currentProgram = programs.empty() ? 0 : std::clamp(currentProgram, 0, (int)programs.size() - 1); }
  const std::vector<Preset>& programList() const { return programs; }

  // Sample / sound preview (message thread): plays through the instrument like MIDI input, never touching any output
  // path other than this slot's. Ends by itself after `seconds`.
  void previewNote(int key, int velocity, double seconds = 1.2) {
    pushPreview({std::clamp(key, 0, 127), std::clamp(velocity, 1, 127)});
    scheduled.push_back({std::clamp(key, 0, 127), juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0});
  }

  // Diagnostics (tests / status): written by the audio thread.
  std::atomic<int> sounding{0}, activeEngine{0}, switches{0}, programRequests{0};
  std::atomic<float> peak{0.f};
  const SoundEngine& engine(int k) const { return engines[(size_t)(k & 1)]; }

  // ---------------------------------------------------------------- AudioProcessor
  const juce::String getName() const override { return juce::String("Pulse ") + typeName(currentType()) + (frontName.isNotEmpty() && frontName != typeName(currentType()) ? " - " + frontName : juce::String()); }
  void fillInPluginDescription(juce::PluginDescription& d) const override { d = describe(constructed); }
  void prepareToPlay(double sampleRate, int) override {
    rate = sampleRate > 0 ? sampleRate : 48000.0;
    for (auto& e : engines) e.prepare(rate);   // audio stopped: buffers and effect lines are (re)allocated here
  }
  void releaseResources() override {}
  double getTailLengthSeconds() const override { return 8.0; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool hasEditor() const override { return true; }
  juce::AudioProcessorEditor* createEditor() override;
  int getNumPrograms() override { return std::max(1, (int)programs.size()); }
  int getCurrentProgram() override { return currentProgram; }
  void setCurrentProgram(int index) override { if (!juce::isPositiveAndBelow(index, (int)programs.size())) return; currentProgram = index; applyPreset(programs[(size_t)index]); }
  const juce::String getProgramName(int index) override { return juce::isPositiveAndBelow(index, (int)programs.size()) ? programs[(size_t)index].name : frontName; }
  void changeProgramName(int index, const juce::String& n) override { if (juce::isPositiveAndBelow(index, (int)programs.size())) programs[(size_t)index].name = n; }
  bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }

  void getStateInformation(juce::MemoryBlock& out) override {
    juce::XmlElement x("PulseInstrument"); x.setAttribute("version", 1); x.setAttribute("program", currentProgram);
    x.addChildElement(currentPreset().toXml().release());
    if (!programs.empty()) { auto* list = x.createNewChildElement("Programs"); for (auto& p : programs) list->addChildElement(p.toXml().release()); }
    copyXmlToBinary(x, out);
  }
  void setStateInformation(const void* data, int size) override { lastStateError = restoreState(data, size); }
  juce::String restoreState(const void* data, int size) {
    auto x = getXmlFromBinary(data, size);
    if (!x || !x->hasTagName("PulseInstrument") || x->getIntAttribute("version") != 1) return "Invalid native instrument state.";
    auto* current = x->getChildByName("PulsePreset"); if (!current) return "Invalid native instrument state.";
    Preset p; juce::String error; if (!Preset::fromXml(*current, p, error)) return error;
    std::vector<Preset> list;
    if (auto* l = x->getChildByName("Programs")) { if (l->getNumChildElements() > 128) return "Too many programs."; for (auto* c : l->getChildIterator()) { Preset q; if (!Preset::fromXml(*c, q, error)) return error; list.push_back(std::move(q)); } }
    setPrograms(std::move(list)); currentProgram = std::clamp(x->getIntAttribute("program", 0), 0, std::max(0, (int)programs.size() - 1));
    return applyPreset(p);
  }
  juce::String lastStateError;

  void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);
    if (n <= 0 || buffer.getNumChannels() < 1) return;
    takePendingSound();
    if (anyDirty.exchange(false, std::memory_order_acq_rel)) {
      auto& e = engines[(size_t)active];
      for (int i = 0; i < P::Count; ++i) if (params[(size_t)i]->dirty.exchange(false, std::memory_order_acq_rel)) e.p[(size_t)i] = params[(size_t)i]->plain.load(std::memory_order_relaxed);
    }
    float* L = buffer.getWritePointer(0); float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    float* right = R ? R : monoScratch.data();
    if (!R && (int)monoScratch.size() < n) return;   // mono host buffer larger than prepared (never in the rack)
    drainPreview();
    int pos = 0;
    for (const auto meta : midi) { const int at = std::clamp(meta.samplePosition, 0, n); renderSpan(L, right, pos, at); handle(meta.getMessage()); pos = at; }
    renderSpan(L, right, pos, n);
    float pk = 0.f;
    for (int i = 0; i < n; ++i) { L[i] = dsp::safety(L[i]); right[i] = dsp::safety(right[i]); pk = std::max(pk, std::max(std::abs(L[i]), std::abs(right[i]))); }
    if (!R) for (int i = 0; i < n; ++i) L[i] = .5f * (L[i] + right[i]);
    peak.store(std::max(pk, peak.load(std::memory_order_relaxed) * .9f), std::memory_order_relaxed);
    sounding.store(engines[0].soundingVoices() + engines[1].soundingVoices(), std::memory_order_relaxed);
    const auto g0 = engines[0].map ? engines[0].map->generation : ~0ull, g1 = engines[1].map ? engines[1].map->generation : ~0ull;
    inUseGeneration.store(std::min(engines[0].oldestMapGeneration(g0), engines[1].oldestMapGeneration(g1)), std::memory_order_release);
  }

 private:
  friend struct Param;
  const Type constructed;
  std::array<Param*, P::Count> params{};
  std::array<SoundEngine, 2> engines; int active = 0; double rate = 48000;
  std::atomic<bool> syncing{false}, anyDirty{false};
  std::atomic<int> frontType{0};
  juce::String frontName, frontCategory, frontTags; MapPtr frontMap; juce::StringArray missing;
  std::vector<Preset> programs; int currentProgram = 0;
  std::vector<float> monoScratch = std::vector<float>(8192, 0.f);
  // pending sound (message thread -> audio thread)
  struct Pending { Type type = Type::Piano; Values values{}; const SampleMap* map = nullptr; };
  juce::SpinLock pendingLock; Pending pending; std::atomic<std::uint64_t> pendingSeq{0}; std::uint64_t appliedSeq = 0;
  std::vector<MapPtr> liveMaps; std::uint64_t nextGeneration = 1; std::atomic<std::uint64_t> inUseGeneration{0};
  // preview notes (message thread -> audio thread)
  struct PreviewNote { int key = 60, velocity = 0; };
  juce::AbstractFifo previewFifo{64}; std::array<PreviewNote, 64> previewQueue{};
  struct Scheduled { int key; double at; }; std::vector<Scheduled> scheduled;
  std::atomic<int> pendingProgram{-1};

  void post(Type type, MapPtr map) {
    if (map) { auto owned = std::make_shared<SampleMap>(*map); owned->generation = nextGeneration++; map = owned; liveMaps.push_back(map); }
    frontMap = map;
    Pending p; p.type = type; p.map = map.get(); for (int i = 0; i < P::Count; ++i) p.values[(size_t)i] = params[(size_t)i]->plain.load();
    { const juce::SpinLock::ScopedLockType lock(pendingLock); pending = p; pendingSeq.fetch_add(1, std::memory_order_acq_rel); }
    collectMaps();
  }
  // Frees sample maps no engine or voice can reach any more (message thread).
  void collectMaps() {
    const auto inUse = inUseGeneration.load(std::memory_order_acquire);
    liveMaps.erase(std::remove_if(liveMaps.begin(), liveMaps.end(), [&](const MapPtr& m) { return m != frontMap && m->generation < inUse; }), liveMaps.end());
  }
  // Audio thread: installs the newest pending sound in the idle engine and makes it active.
  void takePendingSound() {
    const auto seq = pendingSeq.load(std::memory_order_acquire);
    if (seq == appliedSeq) return;
    Pending p;
    { const juce::SpinLock::ScopedTryLockType lock(pendingLock); if (!lock.isLocked()) return; p = pending; appliedSeq = pendingSeq.load(std::memory_order_relaxed); }
    const int next = appliedSeq == 1 ? active : 1 - active;   // the very first sound goes straight into engine 0
    engines[(size_t)next].configure(p.type, p.values, p.map);
    active = next; activeEngine.store(next, std::memory_order_relaxed); switches.fetch_add(1, std::memory_order_relaxed);
  }
  void renderSpan(float* L, float* R, int from, int to) {
    for (int i = from; i < to;) {
      const int m = std::min(maxChunk, to - i);
      for (auto& e : engines) e.render(L + i, R + i, m);
      i += m;
    }
  }
  void handle(const juce::MidiMessage& m) {
    const int c = m.getChannel() - 1; if (c < 0) return;
    if (m.isNoteOn()) engines[(size_t)active].noteOn(c, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) for (auto& e : engines) e.noteOff(c, m.getNoteNumber());
    else if (m.isController()) for (auto& e : engines) e.controller(c, m.getControllerNumber(), m.getControllerValue());
    else if (m.isPitchWheel()) for (auto& e : engines) e.pitchBend(c, m.getPitchWheelValue());
    else if (m.isChannelPressure()) for (auto& e : engines) e.channelPressure(c, m.getChannelPressureValue());
    else if (m.isAftertouch()) for (auto& e : engines) e.polyPressure(c, m.getNoteNumber(), m.getAfterTouchValue());
    else if (m.isProgramChange()) { pendingProgram.store(m.getProgramChangeNumber(), std::memory_order_release); programRequests.fetch_add(1, std::memory_order_relaxed); }
  }
  void pushPreview(PreviewNote n) { const auto w = previewFifo.write(1); if (w.blockSize1 > 0) previewQueue[(size_t)w.startIndex1] = n; else if (w.blockSize2 > 0) previewQueue[(size_t)w.startIndex2] = n; }
  void drainPreview() {
    const auto r = previewFifo.read(previewFifo.getNumReady());
    auto play = [&](const PreviewNote& n) { if (n.velocity > 0) engines[(size_t)active].noteOn(0, n.key, n.velocity / 127.f); else for (auto& e : engines) e.noteOff(0, n.key); };
    for (int i = 0; i < r.blockSize1; ++i) play(previewQueue[(size_t)(r.startIndex1 + i)]);
    for (int i = 0; i < r.blockSize2; ++i) play(previewQueue[(size_t)(r.startIndex2 + i)]);
  }
  void timerCallback() override {
    const int program = pendingProgram.exchange(-1, std::memory_order_acq_rel);
    if (program >= 0 && program < (int)programs.size()) setCurrentProgram(program);
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (auto it = scheduled.begin(); it != scheduled.end();) { if (it->at <= now) { pushPreview({it->key, 0}); it = scheduled.erase(it); } else ++it; }
    collectMaps();
  }
 public:
  // Tests: runs the message-thread housekeeping now (program changes, preview note-offs, map collection).
  void pollForTest() { timerCallback(); }
  void endPreviewsForTest() { for (auto& s : scheduled) s.at = 0; timerCallback(); }
  int liveMapCount() const { return (int)liveMaps.size(); }
};

// ------------------------------------------------------------------------------------------------ plugin format
class NativeFormat final : public juce::AudioPluginFormat {
 public:
  juce::String getName() const override { return formatName; }
  void findAllTypesForFile(juce::OwnedArray<juce::PluginDescription>& results, const juce::String& id) override { Type t; if (typeFromIdentifier(id, t)) results.add(new juce::PluginDescription(describe(t))); }
  bool fileMightContainThisPluginType(const juce::String& id) override { return id.startsWith(idPrefix); }
  juce::String getNameOfPluginFromIdentifier(const juce::String& id) override { Type t; return typeFromIdentifier(id, t) ? describe(t).name : id; }
  bool pluginNeedsRescanning(const juce::PluginDescription&) override { return false; }
  bool doesPluginStillExist(const juce::PluginDescription& d) override { Type t; return typeFromIdentifier(d.fileOrIdentifier, t); }
  bool canScanForPlugins() const override { return false; }   // built in: never part of a third-party scan
  bool isTrivialToScan() const override { return true; }
  juce::StringArray searchPathsForPlugins(const juce::FileSearchPath&, bool, bool) override { juce::StringArray s; for (int i = 0; i < typeCount; ++i) s.add(juce::String(idPrefix) + typeId((Type)i)); return s; }
  juce::FileSearchPath getDefaultLocationsToSearch() override { return {}; }
  bool requiresUnblockedMessageThreadDuringCreation(const juce::PluginDescription&) const override { return false; }
 protected:
  void createPluginInstance(const juce::PluginDescription& d, double rate, int block, PluginCreationCallback callback) override {
    Type t; if (!isNative(d) || !typeFromIdentifier(d.fileOrIdentifier, t)) { callback(nullptr, "Unknown Pulse Studio instrument."); return; }
    auto p = std::make_unique<NativeInstrumentPlugin>(t); p->prepareToPlay(rate > 0 ? rate : 48000.0, block > 0 ? block : 512);
    callback(std::move(p), {});
  }
};
// Registers the built-in instruments with a plugin format manager (engine, crash-safe helper, bounce helper).
inline void addFormat(juce::AudioPluginFormatManager& m) { for (auto* f : m.getFormats()) if (f->getName() == formatName) return; m.addFormat(std::make_unique<NativeFormat>()); }
inline NativeInstrumentPlugin* asNative(juce::AudioProcessor* p) { return dynamic_cast<NativeInstrumentPlugin*>(p); }

}  // namespace pulse::native
