#pragma once
// Project format 16: the instrument rack.
//   <Instruments><Instrument slot="0" sandbox="1" midiDevice="..." midiChannel="0" state="base64"><PLUGIN .../></Instrument>...</Instruments>
// A slot appears when it holds an instrument or has a MIDI input assignment. Staging is strict
// (a malformed section rejects the project); an instrument that cannot be opened on this
// computer is reported and its slot left empty, so the rest of the project still opens.
// Format 19 (Phase 9, INST-P9-01), written only when used: built-in native instruments (their state carries the
// sound), slot performance attributes keyLow / keyHigh / velLow / velHigh / transpose / volume / enabled, and
//   <Instruments ... programChange="1" activeSet="0"><PerformanceSets><PerformanceSet name=".."><Slot index="0" ...>
//   <PulsePreset .../></Slot></PerformanceSet></PerformanceSets></Instruments>
#include "AudioEngine.h"
#include "PluginSafety.h"
#include "LivePerformance.h"

namespace pulse {

struct InstrumentProject {
  static constexpr size_t maxStateBytes = 32u * 1024u * 1024u;
  static constexpr int formatVersion = 19;
  struct Perform { int keyLow = 0, keyHigh = 127, velLow = 1, velHigh = 127, transpose = 0; float volume = 1.f; bool enabled = true; };
  struct Staged { int slot = 0; bool hasPlugin = false, sandbox = false; juce::PluginDescription description; juce::MemoryBlock state; juce::String midiDevice; int midiChannel = 0; Perform perform; };
  struct StagedSets { std::vector<perform::Set> sets; bool programChange = false; int active = -1; };
  static bool performDefault(const SlotPerformance& p) { return p.isDefault(); }
  // Does the rack use anything that needs format 19?
  static bool needsFormat(Engine& e) {
    if (!e.performanceSets.empty() || e.performanceProgramChange.load()) return true;
    for (int k = 0; k < instrumentSlots; ++k) { auto& s = e.instrumentSlot(k); if (!s.perform.isDefault() || (s.loaded() && native::isNative(s.loadedDescription()))) return true; }
    return false;
  }

  static juce::String save(Engine& e, juce::XmlElement& root) {
    juce::XmlElement list("Instruments");
    for (int k = 0; k < instrumentSlots; ++k) {
      auto& slot = e.instrumentSlot(k);
      if (!slot.loaded() && slot.midiDevice.isEmpty() && slot.midiChannel.load() == 0 && slot.perform.isDefault()) continue;
      auto* x = list.createNewChildElement("Instrument");
      x->setAttribute("slot", k);
      x->setAttribute("midiDevice", slot.midiDevice);
      x->setAttribute("midiChannel", slot.midiChannel.load());
      if (!slot.perform.isDefault()) {
        const auto& p = slot.perform;
        x->setAttribute("keyLow", p.keyLow.load()); x->setAttribute("keyHigh", p.keyHigh.load()); x->setAttribute("velLow", p.velLow.load()); x->setAttribute("velHigh", p.velHigh.load());
        x->setAttribute("transpose", p.transpose.load()); x->setAttribute("volume", p.volume.load()); x->setAttribute("enabled", p.enabled.load());
      }
      if (auto* p = slot.instance(); p && slot.loaded()) {
        juce::MemoryBlock state; p->getStateInformation(state);
        if (state.getSize() > maxStateBytes) return "Instrument state exceeds the project size limit.";
        x->setAttribute("sandbox", slot.sandboxed() != nullptr);
        x->setAttribute("state", state.toBase64Encoding());
        x->addChildElement(slot.loadedDescription().createXml().release());
      }
    }
    if (!e.performanceSets.empty() || e.performanceProgramChange.load()) {
      auto* sets = list.createNewChildElement("PerformanceSets");
      for (auto& set : e.performanceSets) sets->addChildElement(perform::toXml(set).release());
      list.setAttribute("programChange", e.performanceProgramChange.load()); list.setAttribute("activeSet", e.activePerformanceSet);
    }
    if (list.getNumChildElements() > 0) root.addChildElement(new juce::XmlElement(list));
    if (needsFormat(e)) root.setAttribute("version", std::max(root.getIntAttribute("version"), formatVersion));
    return {};
  }

  static juce::String stage(const juce::XmlElement& root, int version, std::vector<Staged>& out) { StagedSets ignored; return stage(root, version, out, ignored); }
  static juce::String stage(const juce::XmlElement& root, int version, std::vector<Staged>& out, StagedSets& sets) {
    out.clear(); sets = {};
    auto* list = root.getChildByName("Instruments");
    if (!list) return {};
    if (version < 16) return "Invalid instrument section.";
    int instruments = 0; for (auto* x : list->getChildIterator()) if (!x->hasTagName("PerformanceSets")) ++instruments;
    if (instruments > instrumentSlots) return "Too many instruments.";
    if (list->hasAttribute("programChange") || list->hasAttribute("activeSet")) { if (version < formatVersion) return "Performance sets require project format 19."; }
    sets.programChange = list->getBoolAttribute("programChange", false); sets.active = list->getIntAttribute("activeSet", -1);
    std::array<bool, instrumentSlots> seen{}; bool seenSets = false;
    for (auto* x : list->getChildIterator()) {
      if (x->hasTagName("PerformanceSets")) {
        if (version < formatVersion || seenSets) return "Invalid performance sets.";
        seenSets = true;
        if (x->getNumChildElements() > perform::maxSets) return "Too many performance sets.";
        for (auto* y : x->getChildIterator()) { perform::Set set; if (const auto error = perform::fromXml(*y, set); error.isNotEmpty()) return error; sets.sets.push_back(std::move(set)); }
        if (sets.active < -1 || sets.active >= (int)sets.sets.size()) return "Invalid active performance set.";
        continue;
      }
      Staged s;
      s.slot = x->getIntAttribute("slot", -1);
      if (!x->hasTagName("Instrument") || s.slot < 0 || s.slot >= instrumentSlots || seen[(size_t)s.slot] || x->getNumChildElements() > 1) return "Invalid instrument slot.";
      seen[(size_t)s.slot] = true;
      s.midiDevice = x->getStringAttribute("midiDevice").substring(0, 512);
      s.midiChannel = x->getIntAttribute("midiChannel", -1);
      if (s.midiChannel < 0 || s.midiChannel > 16) return "Invalid instrument MIDI channel.";
      if (x->hasAttribute("keyLow") || x->hasAttribute("transpose") || x->hasAttribute("volume") || x->hasAttribute("enabled")) {
        if (version < formatVersion) return "Instrument splits and layers require project format 19.";
        auto& p = s.perform; p.keyLow = x->getIntAttribute("keyLow", 0); p.keyHigh = x->getIntAttribute("keyHigh", 127); p.velLow = x->getIntAttribute("velLow", 1); p.velHigh = x->getIntAttribute("velHigh", 127);
        p.transpose = x->getIntAttribute("transpose", 0); p.volume = (float)x->getDoubleAttribute("volume", 1.0); p.enabled = x->getBoolAttribute("enabled", true);
        if (p.keyLow < 0 || p.keyHigh > 127 || p.keyLow > p.keyHigh || p.velLow < 1 || p.velHigh > 127 || p.velLow > p.velHigh || std::abs(p.transpose) > 48 || !std::isfinite(p.volume) || p.volume < 0.f || p.volume > 2.f) return "Invalid instrument split.";
      }
      if (x->getNumChildElements() == 1) {
        if (!s.description.loadFromXml(*x->getChildElement(0)) || !s.description.isInstrument) return "Invalid instrument description.";
        const auto encoded = x->getStringAttribute("state");
        if (encoded.length() > 48 * 1024 * 1024 || !s.state.fromBase64Encoding(encoded) || s.state.getSize() > maxStateBytes) return "Invalid or oversized instrument state.";
        s.hasPlugin = true;
        s.sandbox = x->getBoolAttribute("sandbox", false);
      } else if (x->hasAttribute("state") || x->hasAttribute("sandbox")) return "Invalid instrument slot.";
      out.push_back(std::move(s));
    }
    return {};
  }

  // Message thread, audio stopped (project load). Every slot is cleared first.
  static void apply(Engine& e, const std::vector<Staged>& staged) { apply(e, staged, StagedSets()); }
  static void apply(Engine& e, const std::vector<Staged>& staged, const StagedSets& sets) {
    for (int k = 0; k < instrumentSlots; ++k) { e.instrumentSlot(k).unload(); e.instrumentSlot(k).setMidiInput({}, 0); e.instrumentSlot(k).perform.reset(); }
    e.performanceSets = sets.sets; e.performanceProgramChange = sets.programChange; e.activePerformanceSet = sets.active; e.pendingPerformanceSet = -1;
    for (auto& s : staged) {
      auto& slot = e.instrumentSlot(s.slot);
      slot.setMidiInput(s.midiDevice, s.midiChannel);
      auto& p = slot.perform; p.keyLow = s.perform.keyLow; p.keyHigh = s.perform.keyHigh; p.velLow = s.perform.velLow; p.velHigh = s.perform.velHigh; p.transpose = s.perform.transpose; p.volume = s.perform.volume; p.enabled = s.perform.enabled;
      if (!s.hasPlugin) continue;
      const auto error = slot.load(e.pluginFormats, s.description, s.sandbox, &s.state);
      if (error.isNotEmpty()) pluginsafety::notices().add("Instrument " + juce::String(s.slot + 1) + " (" + s.description.name + ") was not restored: " + error);
      // PH12-04: a reopened project (or a restart) must also open the instrument's MIDI input, or the keyboard
      // reaches nothing until the device setup is saved again. Opening an input never makes sound by itself.
      if (slot.loaded()) for (auto& d : juce::MidiInput::getAvailableDevices())
        if (s.midiDevice.isEmpty() || d.identifier == s.midiDevice) e.devices.setMidiInputDeviceEnabled(d.identifier, true);
    }
  }
};

}  // namespace pulse
