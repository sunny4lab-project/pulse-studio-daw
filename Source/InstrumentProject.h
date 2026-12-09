#pragma once
// Project format 16: the instrument rack.
//   <Instruments><Instrument slot="0" sandbox="1" midiDevice="..." midiChannel="0" state="base64"><PLUGIN .../></Instrument>...</Instruments>
// A slot appears when it holds an instrument or has a MIDI input assignment. Staging is strict
// (a malformed section rejects the project); an instrument that cannot be opened on this
// computer is reported and its slot left empty, so the rest of the project still opens.
#include "AudioEngine.h"
#include "PluginSafety.h"

namespace pulse {

struct InstrumentProject {
  static constexpr size_t maxStateBytes = 32u * 1024u * 1024u;
  struct Staged { int slot = 0; bool hasPlugin = false, sandbox = false; juce::PluginDescription description; juce::MemoryBlock state; juce::String midiDevice; int midiChannel = 0; };

  static juce::String save(Engine& e, juce::XmlElement& root) {
    juce::XmlElement list("Instruments");
    for (int k = 0; k < instrumentSlots; ++k) {
      auto& slot = e.instrumentSlot(k);
      if (!slot.loaded() && slot.midiDevice.isEmpty() && slot.midiChannel.load() == 0) continue;
      auto* x = list.createNewChildElement("Instrument");
      x->setAttribute("slot", k);
      x->setAttribute("midiDevice", slot.midiDevice);
      x->setAttribute("midiChannel", slot.midiChannel.load());
      if (auto* p = slot.instance(); p && slot.loaded()) {
        juce::MemoryBlock state; p->getStateInformation(state);
        if (state.getSize() > maxStateBytes) return "Instrument state exceeds the project size limit.";
        x->setAttribute("sandbox", slot.sandboxed() != nullptr);
        x->setAttribute("state", state.toBase64Encoding());
        x->addChildElement(slot.loadedDescription().createXml().release());
      }
    }
    if (list.getNumChildElements() > 0) root.addChildElement(new juce::XmlElement(list));
    return {};
  }

  static juce::String stage(const juce::XmlElement& root, int version, std::vector<Staged>& out) {
    out.clear();
    auto* list = root.getChildByName("Instruments");
    if (!list) return {};
    if (version < 16) return "Invalid instrument section.";
    if (list->getNumChildElements() > instrumentSlots) return "Too many instruments.";
    std::array<bool, instrumentSlots> seen{};
    for (auto* x : list->getChildIterator()) {
      Staged s;
      s.slot = x->getIntAttribute("slot", -1);
      if (!x->hasTagName("Instrument") || s.slot < 0 || s.slot >= instrumentSlots || seen[(size_t)s.slot] || x->getNumChildElements() > 1) return "Invalid instrument slot.";
      seen[(size_t)s.slot] = true;
      s.midiDevice = x->getStringAttribute("midiDevice").substring(0, 512);
      s.midiChannel = x->getIntAttribute("midiChannel", -1);
      if (s.midiChannel < 0 || s.midiChannel > 16) return "Invalid instrument MIDI channel.";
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
  static void apply(Engine& e, const std::vector<Staged>& staged) {
    for (int k = 0; k < instrumentSlots; ++k) { e.instrumentSlot(k).unload(); e.instrumentSlot(k).setMidiInput({}, 0); }
    for (auto& s : staged) {
      auto& slot = e.instrumentSlot(s.slot);
      slot.setMidiInput(s.midiDevice, s.midiChannel);
      if (!s.hasPlugin) continue;
      const auto error = slot.load(e.pluginFormats, s.description, s.sandbox, &s.state);
      if (error.isNotEmpty()) pluginsafety::notices().add("Instrument " + juce::String(s.slot + 1) + " (" + s.description.name + ") was not restored: " + error);
    }
  }
};

}  // namespace pulse
