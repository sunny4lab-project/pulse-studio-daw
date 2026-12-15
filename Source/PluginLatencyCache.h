#pragma once
// Phase 3 audit (P3A-11): plug-in latency known before activation.
//
// A plug-in's latency is only reported by a running instance, and it can depend on the sample rate and block size, so
// it cannot be known before the plug-in has been opened at least once. What can be done:
//   1. Every load already opens and prepares the instance away from the audio graph (Engine::changeInsertDescription).
//      Its reported latency is now assessed there, before the instance is published to the callback, and an effect
//      that would delay FOH is published bypassed until the operator accepts it (hold mode, used by the plug-in rack).
//   2. The latency reported at each load is remembered per plug-in identifier, sample rate and block size, so the
//      plug-in browser shows it before the plug-in is opened again ("last reported").
// Nothing here runs on the audio thread.
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace pulse {

class PluginLatencyCache {
public:
  struct Entry {
    int samples = -1;
    double rate = 0;
    int block = 0;
  };
  static juce::String key(const juce::PluginDescription &d) { return d.createIdentifierString(); }
  void setFile(const juce::File &f) {
    file = f;
    entries.clear();
    if (auto x = file.existsAsFile() && file.getSize() < 1024 * 1024 ? juce::XmlDocument::parse(file) : nullptr; x && x->hasTagName("PluginLatency"))
      for (auto *e : x->getChildWithTagNameIterator("Plugin")) {
        Entry v{e->getIntAttribute("samples", -1), e->getDoubleAttribute("rate", 0), e->getIntAttribute("block", 0)};
        if (v.samples >= 0 && v.samples <= 1 << 20 && v.rate > 0 && v.block > 0)
          entries[e->getStringAttribute("id") + "|" + juce::String(v.rate, 0) + "|" + juce::String(v.block)] = v;
      }
  }
  void remember(const juce::PluginDescription &d, double rate, int block, int samples) {
    if (samples < 0 || rate <= 0 || block <= 0)
      return;
    entries[key(d) + "|" + juce::String(rate, 0) + "|" + juce::String(block)] = {samples, rate, block};
    save();
  }
  // Exact match for this rate and block, else any earlier report for the plug-in (flagged as `exact = false`).
  Entry lookup(const juce::PluginDescription &d, double rate, int block, bool *exact = nullptr) const {
    if (exact)
      *exact = false;
    const auto k = key(d);
    if (auto it = entries.find(k + "|" + juce::String(rate, 0) + "|" + juce::String(block)); it != entries.end()) {
      if (exact)
        *exact = true;
      return it->second;
    }
    for (auto &[name, v] : entries)
      if (name.startsWith(k + "|"))
        return v;
    return {};
  }
  // One line for the browser, e.g. "Latency: 512 samples (10.67 ms) last reported at 48 kHz / 256", or unknown.
  juce::String describe(const juce::PluginDescription &d, double rate, int block) const {
    bool exact = false;
    const auto v = lookup(d, rate, block, &exact);
    if (v.samples < 0)
      return "Latency: not known until first loaded (it is measured before the effect goes live).";
    const auto ms = juce::String(1000.0 * v.samples / std::max(8000.0, v.rate), 2);
    return "Latency: " + juce::String(v.samples) + " samples (" + ms + " ms), last reported at " + juce::String(v.rate / 1000.0, 1) + " kHz / " + juce::String(v.block) +
           (exact ? juce::String() : juce::String(" (other settings; may differ now)"));
  }
  int size() const { return (int)entries.size(); }

private:
  void save() const {
    if (file == juce::File{})
      return;
    juce::XmlElement x("PluginLatency");
    for (auto &[name, v] : entries) {
      auto *e = x.createNewChildElement("Plugin");
      e->setAttribute("id", name.upToFirstOccurrenceOf("|", false, false));
      e->setAttribute("samples", v.samples);
      e->setAttribute("rate", v.rate);
      e->setAttribute("block", v.block);
    }
    if (file.getParentDirectory().createDirectory().wasOk())
      x.writeTo(file);
  }
  juce::File file;
  std::map<juce::String, Entry> entries;
};

} // namespace pulse
