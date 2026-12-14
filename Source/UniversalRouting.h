#pragma once
// Universal audio I/O model (UNI-IO-01): one description of sources and destinations for every backend and device.
//
// - Source kinds: physical, virtual, network or internal. Device kinds are a display hint derived from generic
//   transport words (never a manufacturer or model) and can be overridden per device by the operator.
// - Output targets: any two physical output channels as a stereo pair (consecutive or not), or any single channel as
//   a true mono output. Consecutive odd/even pairs keep their classic pair ids (0 = Out 1/2); every other target lives
//   in one of `customSlots` custom pair ids, which the engine mixes internally and copies to the chosen channels at the
//   end of each block. Routing code keeps working in pair ids; conflicts are checked on physical channels.
// - Channel aliases: operator names for driver channels, per backend and device, shown wherever a channel is listed.
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <vector>
#include "OutputMix.h"

namespace pulse::io {

// ---- Source and destination kinds ----
enum class Kind { physical = 0, virtualDevice = 1, network = 2, internal = 3 };
inline juce::String kindName(Kind k) {
  switch (k) {
  case Kind::virtualDevice: return "Virtual";
  case Kind::network: return "Network";
  case Kind::internal: return "Internal";
  default: return "Physical";
  }
}
inline juce::String kindTag(Kind k) {
  switch (k) {
  case Kind::virtualDevice: return "VIRT";
  case Kind::network: return "NET";
  case Kind::internal: return "INT";
  default: return "HW";
  }
}
inline juce::String kindExplanation(Kind k) {
  switch (k) {
  case Kind::virtualDevice: return "Virtual device: software audio (loopback or virtual cable) exposed by a driver. No hardware latency or clock.";
  case Kind::network: return "Network audio: channels carried over a network by a driver. Latency and clock follow the network driver.";
  case Kind::internal: return "Internal source: produced inside Pulse Studio (instrument, bus, return). No driver involved.";
  default: return "Physical hardware channel on the audio interface.";
  }
}
// Classification hint from generic words only (protocol and transport names), never vendor or model names.
inline Kind classify(const juce::String &backend, const juce::String &device) {
  const auto s = (" " + backend + " " + device + " ").toLowerCase();
  for (auto *w : {"dante", "aes67", "ravenna", "avb", "netjack", "network", " ndi", "ethernet", " rtp", " ip audio", "audio over ip"})
    if (s.contains(w))
      return Kind::network;
  for (auto *w : {"virtual", "loopback", "loop back", "cable", "null", "dummy", "monitor of", "stereo mix", "what you hear"})
    if (s.contains(w))
      return Kind::virtualDevice;
  return Kind::physical;
}
inline int kindFromString(const juce::String &s) {
  for (int k = 0; k <= 3; ++k)
    if (s.equalsIgnoreCase(kindName((Kind)k)))
      return k;
  return -1;
}

// ---- Output targets ----
constexpr int customSlots = 16;
constexpr int customBase = maxOutputChannels / 2 - customSlots; // pair ids customBase .. customBase+customSlots-1
constexpr int physicalOutputLimit = 2 * customBase;              // physical outputs addressable by routes
inline bool isCustom(int pair) { return pair >= customBase && pair < customBase + customSlots; }
inline int customIndex(int pair) { return isCustom(pair) ? pair - customBase : -1; }

struct Target {
  int left = -1, right = -1; // physical output channels (0-based); right -1 = mono
  bool mono() const { return right < 0; }
  bool valid() const { return left >= 0 && left < physicalOutputLimit && right >= -1 && right < physicalOutputLimit && right != left; }
  bool regular() const { return left >= 0 && left % 2 == 0 && right == left + 1; }
  bool covers(int c) const { return c >= 0 && (c == left || c == right); }
  bool overlaps(const Target &o) const { return covers(o.left) || covers(o.right); }
  bool operator==(const Target &o) const { return left == o.left && right == o.right; }
  bool operator!=(const Target &o) const { return !(*this == o); }
  juce::String encode() const { return juce::String(left) + "," + juce::String(right); }
  static Target decode(const juce::String &s) {
    Target t;
    if (!s.containsChar(','))
      return t;
    t.left = s.upToFirstOccurrenceOf(",", false, false).trim().getIntValue();
    t.right = s.fromFirstOccurrenceOf(",", false, false).trim().getIntValue();
    if (!s.upToFirstOccurrenceOf(",", false, false).trim().containsOnly("0123456789") || !t.valid())
      return {};
    return t;
  }
};
inline Target regularPair(int pair) { return pair >= 0 && pair < customBase ? Target{2 * pair, 2 * pair + 1} : Target{}; }

// "N | driver name" entries (Engine::activeChannelNames) -> the name part, or "Out N".
inline juce::String channelLabel(int c, const juce::StringArray &names, bool input = false) {
  if (c >= 0 && c < names.size()) {
    const auto n = names[c];
    return n.containsChar('|') ? n.fromFirstOccurrenceOf("|", false, false).trim() : n;
  }
  return juce::String(input ? "In " : "Out ") + juce::String(c + 1);
}
inline juce::String targetLabel(const Target &t, const juce::StringArray &names) {
  if (!t.valid())
    return "No output";
  auto num = [](int c) { return juce::String(c + 1); };
  if (t.mono())
    return "Out " + num(t.left) + " (mono): " + channelLabel(t.left, names).upToFirstOccurrenceOf(" (disabled)", false, false);
  return "Out " + num(t.left) + " + " + num(t.right) + ": " + channelLabel(t.left, names).upToFirstOccurrenceOf(" (disabled)", false, false) + " / " +
         channelLabel(t.right, names).upToFirstOccurrenceOf(" (disabled)", false, false);
}

// Explains why a target cannot be used on a device with `available` outputs, or empty.
inline juce::String targetRefusal(const Target &t, int available) {
  if (!t.valid())
    return t.left == t.right && t.left >= 0 ? "Choose two different channels for a stereo pair, or Mono." : "Choose an output channel.";
  if (t.left >= available || t.right >= available)
    return "Output " + juce::String(juce::jmax(t.left, t.right) + 1) + " is not on this device (" + juce::String(available) + " outputs).";
  return {};
}

// ---- Input pairs ----
// Stereo input pairs the operator can pick: any two different physical inputs (nonconsecutive allowed). Consecutive
// odd/even pairs are offered first as suggestions; the right input can be any other input.
inline std::vector<std::pair<int, int>> suggestedInputPairs(const juce::BigInteger &enabled) {
  std::vector<std::pair<int, int>> r;
  for (int i = enabled.findNextSetBit(0); i >= 0; i = enabled.findNextSetBit(i + 1))
    if (i % 2 == 0 && enabled[i + 1])
      r.push_back({i, i + 1});
  return r;
}

// ---- Channel aliases and device kind overrides (application preferences, per backend + device) ----
class Aliases {
  juce::File file;
  std::unique_ptr<juce::XmlElement> root;
  void load() {
    if (root)
      return;
    if (file.existsAsFile() && file.getSize() < 4 * 1024 * 1024)
      if (auto x = juce::XmlDocument::parse(file); x && x->hasTagName("PulseChannelAliases"))
        root = std::move(x);
    if (!root)
      root = std::make_unique<juce::XmlElement>("PulseChannelAliases");
  }
  juce::XmlElement *device(const juce::String &type, const juce::String &name, bool create) {
    load();
    for (auto *x : root->getChildWithTagNameIterator("Device"))
      if (x->getStringAttribute("type") == type && x->getStringAttribute("name") == name)
        return x;
    if (!create)
      return nullptr;
    auto *x = root->createNewChildElement("Device");
    x->setAttribute("type", type);
    x->setAttribute("name", name);
    return x;
  }
  bool save() {
    if (file == juce::File{})
      return true;
    return file.getParentDirectory().createDirectory().wasOk() && root->writeTo(file);
  }

public:
  static constexpr int maxAliasLength = 32;
  explicit Aliases(juce::File f = {}) : file(std::move(f)) {}
  void setFile(const juce::File &f) {
    file = f;
    root.reset();
  }
  // Empty when the channel has no alias.
  juce::String get(const juce::String &type, const juce::String &dev, bool input, int channel) {
    if (auto *d = device(type, dev, false))
      for (auto *c : d->getChildWithTagNameIterator(input ? "In" : "Out"))
        if (c->getIntAttribute("ch", -1) == channel)
          return c->getStringAttribute("alias");
    return {};
  }
  // An empty alias removes it. Aliases are trimmed, single-line, at most maxAliasLength characters.
  bool set(const juce::String &type, const juce::String &dev, bool input, int channel, juce::String alias) {
    if (channel < 0 || channel >= 4096 || dev.isEmpty())
      return false;
    alias = alias.replaceCharacters("\r\n\t|", "    ").trim().substring(0, maxAliasLength);
    auto *d = device(type, dev, alias.isNotEmpty());
    if (!d)
      return true;
    for (auto *c : d->getChildWithTagNameIterator(input ? "In" : "Out"))
      if (c->getIntAttribute("ch", -1) == channel) {
        if (alias.isEmpty())
          d->removeChildElement(c, true);
        else
          c->setAttribute("alias", alias);
        return save();
      }
    if (alias.isNotEmpty()) {
      auto *c = d->createNewChildElement(input ? "In" : "Out");
      c->setAttribute("ch", channel);
      c->setAttribute("alias", alias);
    }
    return save();
  }
  // Phase 3 hardware channel layout (ChannelLayout.h): which enabled channels are offered as Mono and which pairs as
  // Stereo, stored as the hidden ones (hex bit strings) on the same per-device entry. Empty = default (all offered).
  juce::String layoutValue(const juce::String &type, const juce::String &dev, bool input, bool pairs) {
    if (auto *d = device(type, dev, false))
      return d->getStringAttribute(juce::String(pairs ? "pairOff" : "monoOff") + (input ? "In" : "Out"));
    return {};
  }
  bool setLayoutValue(const juce::String &type, const juce::String &dev, bool input, bool pairs, const juce::String &value) {
    if (dev.isEmpty() || value.length() > 1100)
      return false;
    auto *d = device(type, dev, value.isNotEmpty());
    if (!d)
      return true;
    const juce::String key = juce::String(pairs ? "pairOff" : "monoOff") + (input ? "In" : "Out");
    if (value.isEmpty())
      d->removeAttribute(key);
    else
      d->setAttribute(key, value);
    return save();
  }
  // Stereo pair aliases (pair p = channels 2p, 2p+1), shown instead of "L / R" channel aliases when set.
  juce::String pairAlias(const juce::String &type, const juce::String &dev, bool input, int pair) {
    if (auto *d = device(type, dev, false))
      for (auto *c : d->getChildWithTagNameIterator(input ? "InPair" : "OutPair"))
        if (c->getIntAttribute("pair", -1) == pair)
          return c->getStringAttribute("alias");
    return {};
  }
  bool setPairAlias(const juce::String &type, const juce::String &dev, bool input, int pair, juce::String alias) {
    if (pair < 0 || pair >= 2048 || dev.isEmpty())
      return false;
    alias = alias.replaceCharacters("\r\n\t|", "    ").trim().substring(0, maxAliasLength);
    auto *d = device(type, dev, alias.isNotEmpty());
    if (!d)
      return true;
    const char *tag = input ? "InPair" : "OutPair";
    for (auto *c : d->getChildWithTagNameIterator(tag))
      if (c->getIntAttribute("pair", -1) == pair) {
        if (alias.isEmpty())
          d->removeChildElement(c, true);
        else
          c->setAttribute("alias", alias);
        return save();
      }
    if (alias.isNotEmpty()) {
      auto *c = d->createNewChildElement(tag);
      c->setAttribute("pair", pair);
      c->setAttribute("alias", alias);
    }
    return save();
  }
  juce::StringArray allPairAliases(const juce::String &type, const juce::String &dev, bool input, int pairs) {
    juce::StringArray r;
    pairs = juce::jlimit(0, 2048, pairs);
    for (int i = 0; i < pairs; ++i)
      r.add({});
    if (auto *d = device(type, dev, false))
      for (auto *c : d->getChildWithTagNameIterator(input ? "InPair" : "OutPair"))
        if (const int p = c->getIntAttribute("pair", -1); p >= 0 && p < pairs)
          r.set(p, c->getStringAttribute("alias"));
    return r;
  }
  // Operator's kind for a device, or -1 (use classify()).
  int kindOverride(const juce::String &type, const juce::String &dev) {
    if (auto *d = device(type, dev, false))
      return d->getIntAttribute("kind", -1);
    return -1;
  }
  bool setKindOverride(const juce::String &type, const juce::String &dev, int kind) {
    if (dev.isEmpty() || kind < -1 || kind > 2)
      return false;
    auto *d = device(type, dev, kind >= 0);
    if (!d)
      return true;
    if (kind < 0)
      d->removeAttribute("kind");
    else
      d->setAttribute("kind", kind);
    return save();
  }
  Kind kindOf(const juce::String &type, const juce::String &dev) {
    const int o = kindOverride(type, dev);
    return o >= 0 ? (Kind)o : classify(type, dev);
  }
  // Aliases of channels 0..count-1 (empty strings where none), one lookup per call.
  juce::StringArray all(const juce::String &type, const juce::String &dev, bool input, int count) {
    juce::StringArray r;
    count = juce::jlimit(0, 4096, count);
    for (int i = 0; i < count; ++i)
      r.add({});
    if (auto *d = device(type, dev, false))
      for (auto *c : d->getChildWithTagNameIterator(input ? "In" : "Out"))
        if (const int ch = c->getIntAttribute("ch", -1); ch >= 0 && ch < count)
          r.set(ch, c->getStringAttribute("alias"));
    return r;
  }
  int count() {
    load();
    int n = 0;
    for (auto *d : root->getChildIterator())
      n += d->getNumChildElements();
    return n;
  }
};

} // namespace pulse::io
