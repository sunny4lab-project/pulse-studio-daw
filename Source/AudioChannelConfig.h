#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <vector>
#include <optional>

// Audio device channel configuration (DEV-02).
//
// Routing in the engine addresses *physical* hardware channels: input 5 is always
// physical input 5, output pair 2 is always physical outputs 5/6. Drivers deliver only
// the enabled channels, packed in order, so the callback expands the packed arrays into
// physical order with a ChannelMap. With contiguous selections starting at channel 1
// (every configuration before DEV-02) the map is the identity and nothing changes.
namespace pulse::devcfg {

constexpr int maxChannels = 4096;

// Physical <-> driver-order mapping for one direction. Built off the audio thread
// (audioDeviceAboutToStart); read in the callback without allocation.
struct ChannelMap {
  std::vector<int> compactOf; // physical index -> index in the driver's packed array, or -1
  int span = 0;               // highest enabled physical channel + 1
  int active = 0;             // number of enabled channels
  bool identity = true;       // enabled channels are exactly 0..span-1
  void configure(const juce::BigInteger &mask, int limit = maxChannels) {
    active = 0;
    span = mask.isZero() ? 0 : std::min(mask.getHighestBit() + 1, limit);
    compactOf.assign((size_t)span, -1);
    for (int i = mask.findNextSetBit(0); i >= 0 && i < span; i = mask.findNextSetBit(i + 1))
      compactOf[(size_t)i] = active++;
    identity = active == span;
  }
  bool enabled(int physical) const { return physical >= 0 && physical < span && compactOf[(size_t)physical] >= 0; }
};

// One explicit device configuration: what the operator asked for.
struct Request {
  juce::String type, inputDevice, outputDevice;
  double sampleRate = 0;
  int bufferSize = 0;
  juce::BigInteger inputs, outputs;
  int totalInputs = -1, totalOutputs = -1; // channels the interface offers, when known (-1: not yet read)
};

// Channel-count choices for one direction, built from what the interface offers. Every count
// from 0 to the interface total is listed (in steps once the list would get long), plus the total.
// Unknown total (driver not opened yet): common counts, and the field stays editable.
inline juce::StringArray countChoices(int total) {
  juce::StringArray items;
  if (total < 0) {
    for (int v : {0, 1, 2, 4, 8, 16, 24, 32, 48, 64, 128, 256})
      items.add(juce::String(v));
    return items;
  }
  total = juce::jmin(total, maxChannels);
  for (int v = 0; v <= total; v += v < 32 ? 1 : v < 128 ? 8 : 64)
    items.add(juce::String(v));
  items.addIfNotAlreadyThere(juce::String(total));
  return items;
}

inline juce::BigInteger firstChannels(int count) {
  juce::BigInteger b;
  if (count > 0)
    b.setRange(0, std::min(count, maxChannels), true);
  return b;
}

// "1-4, 7, 9-10" (1-based) or "none".
inline juce::String channelList(const juce::BigInteger &mask) {
  juce::StringArray parts;
  for (int i = mask.findNextSetBit(0); i >= 0;) {
    int end = i;
    while (mask[end + 1])
      ++end;
    parts.add(end == i ? juce::String(i + 1) : juce::String(i + 1) + "-" + juce::String(end + 1));
    i = mask.findNextSetBit(end + 1);
  }
  return parts.isEmpty() ? juce::String("none") : parts.joinIntoString(", ");
}

inline juce::String operationMode(int ins, int outs) {
  return ins > 0 && outs > 0 ? "Full duplex" : outs > 0 ? "Playback only" : ins > 0 ? "Recording only" : "No channels";
}

// Application-level checks only: everything else is left to the driver, whose own
// refusal is reported verbatim. Returns an empty string when the request may be tried.
inline juce::String validate(const Request &r) {
  if (r.type.isEmpty())
    return "Select an audio backend.";
  if (r.inputDevice.isEmpty() && r.outputDevice.isEmpty())
    return "Select an input device, an output device, or both.";
  if (!r.inputs.isZero() && r.inputDevice.isEmpty())
    return "Inputs are enabled but no input device is selected. Select an input device or set inputs to 0.";
  if (!r.outputs.isZero() && r.outputDevice.isEmpty())
    return "Outputs are enabled but no output device is selected. Select an output device or set outputs to 0.";
  if (r.inputs.isZero() && r.outputs.isZero())
    return "Enable at least one input or output channel. A driver cannot run with no channels at all.";
  if (r.inputs.getHighestBit() >= maxChannels || r.outputs.getHighestBit() >= maxChannels)
    return "Pulse Studio addresses at most " + juce::String(maxChannels) + " channels per direction.";
  if (r.sampleRate < 0 || r.bufferSize < 0 || !std::isfinite(r.sampleRate))
    return "Enter a valid sample rate and buffer size, or leave them at the driver default.";
  return {};
}

// What the backend itself can and cannot do, said plainly instead of silently disabling a control.
inline juce::String backendNote(juce::AudioIODeviceType *t) {
  if (t == nullptr)
    return "No audio backend selected.";
  const auto name = t->getTypeName();
  if (!t->hasSeparateInputsAndOutputs())
    return name + " opens one driver for both directions, so the input device always follows the selected driver (a " + name +
           " limitation, not a Pulse Studio one). Input and output channels are still enabled independently, and either side can be 0.";
  return name + " opens input and output devices independently. Choose <none> on either side for output-only or input-only operation.";
}

// Explains how the running device differs from the request (driver limitation), or empty.
inline juce::String compareWithRequest(const Request &r, const juce::BigInteger &actualIn, const juce::BigInteger &actualOut) {
  juce::StringArray notes;
  if (actualIn != r.inputs)
    notes.add("inputs " + channelList(actualIn) + " instead of the requested " + channelList(r.inputs));
  if (actualOut != r.outputs)
    notes.add("outputs " + channelList(actualOut) + " instead of the requested " + channelList(r.outputs));
  if (notes.isEmpty())
    return {};
  return "The driver enabled " + notes.joinIntoString("; ") + ". This is a driver or hardware limitation; routes on missing channels stay assigned but silent.";
}

inline juce::String stereoNote(const juce::BigInteger &outs) {
  // Mono outputs are supported: a stereo route on a pair with one enabled channel plays (L+R)/2 there.
  juce::StringArray lonely;
  for (int i = outs.findNextSetBit(0); i >= 0; i = outs.findNextSetBit(i + 1))
    if (!outs[i ^ 1])
      lonely.add(juce::String(i + 1));
  if (lonely.isEmpty())
    return {};
  return "Output " + lonely.joinIntoString(", ") + (lonely.size() == 1 ? " has" : " have") +
         " no enabled stereo partner: Main, AUX or Broadcast routed to that pair plays there as mono (L+R)/2. Enable the partner channel for stereo.";
}

// Last working configuration per device (backend + input device + output device),
// so returning to an interface restores its own channels, rate and buffer.
class Preferences {
  juce::File file;
  std::unique_ptr<juce::XmlElement> root;
  static constexpr int maxEntries = 64;
  void load() {
    if (root)
      return;
    if (file.existsAsFile() && file.getSize() < 1024 * 1024)
      if (auto x = juce::XmlDocument::parse(file); x && x->hasTagName("PulseDevicePreferences"))
        root = std::move(x);
    if (!root)
      root = std::make_unique<juce::XmlElement>("PulseDevicePreferences");
  }
  juce::XmlElement *entry(const juce::String &type, const juce::String &in, const juce::String &out) {
    load();
    for (auto *x : root->getChildWithTagNameIterator("Device"))
      if (x->getStringAttribute("type") == type && x->getStringAttribute("input") == in && x->getStringAttribute("output") == out)
        return x;
    return nullptr;
  }

public:
  explicit Preferences(juce::File f = {}) : file(std::move(f)) {}
  void setFile(const juce::File &f) {
    file = f;
    root.reset();
  }
  const juce::File &location() const { return file; }
  std::optional<Request> find(const juce::String &type, const juce::String &in, const juce::String &out) {
    auto *x = entry(type, in, out);
    if (!x)
      return std::nullopt;
    Request r;
    r.type = type;
    r.inputDevice = in;
    r.outputDevice = out;
    r.sampleRate = juce::jmax(0.0, x->getDoubleAttribute("rate"));
    r.bufferSize = juce::jlimit(0, 65536, x->getIntAttribute("buffer"));
    r.totalInputs = x->getIntAttribute("totalIn", -1);
    r.totalOutputs = x->getIntAttribute("totalOut", -1);
    r.inputs.parseString(x->getStringAttribute("in"), 2);
    r.outputs.parseString(x->getStringAttribute("out"), 2);
    if (r.inputs.getHighestBit() >= maxChannels || r.outputs.getHighestBit() >= maxChannels)
      return std::nullopt;
    return r;
  }
  // Keyed by the endpoints the operator selected; stored only after a successful open.
  bool remember(const Request &r) {
    load();
    auto *x = entry(r.type, r.inputDevice, r.outputDevice);
    if (x)
      root->removeChildElement(x, false);
    else
      x = new juce::XmlElement("Device");
    root->insertChildElement(x, 0); // most recent first
    x->setAttribute("type", r.type);
    x->setAttribute("input", r.inputDevice);
    x->setAttribute("output", r.outputDevice);
    x->setAttribute("rate", r.sampleRate);
    x->setAttribute("buffer", r.bufferSize);
    x->setAttribute("in", r.inputs.toString(2));
    x->setAttribute("out", r.outputs.toString(2));
    x->setAttribute("totalIn", r.totalInputs);
    x->setAttribute("totalOut", r.totalOutputs);
    while (root->getNumChildElements() > maxEntries)
      root->removeChildElement(root->getChildElement(root->getNumChildElements() - 1), true);
    if (file == juce::File{})
      return true;
    return file.getParentDirectory().createDirectory().wasOk() && root->writeTo(file);
  }
  int size() {
    load();
    return root->getNumChildElements();
  }
};

} // namespace pulse::devcfg
