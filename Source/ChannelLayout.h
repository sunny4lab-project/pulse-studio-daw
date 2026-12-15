#pragma once
// Phase 3 (P3-IO): hardware channel layout and the simplified Mono / Stereo source lists.
//
// The driver decides which channels exist and which are enabled (Channels..., AudioChannelConfig.h). On top of that
// the operator decides, per backend and device, which enabled channels are offered as Mono sources and which
// consecutive pairs are offered as Stereo sources. Ordinary selectors list only those. Nothing here routes audio: a
// choice is (left, right) on physical channels, exactly what Channel::source / rightSource and output pair ids hold.
//
// Defaults: every enabled channel is a Mono source and every consecutive odd/even pair with both channels enabled is a
// Stereo source, so an unconfigured device (and every project made before Phase 3) lists what it always listed.
// Storage records only what the operator switched off, so channels a device gains later appear without setup.
// Custom (nonconsecutive) pairs stay under Advanced. A current assignment that is not in the normal list is always
// shown as "Current: ..." so nothing is silently rerouted.
#include <juce_core/juce_core.h>
#include <vector>
#include "UniversalRouting.h"
#include "SourceId.h"

namespace pulse::layout {

struct Layout {
  juce::BigInteger monoOff, pairOff; // channel index / pair index (pair p = channels 2p, 2p+1) the operator hid
  bool mono(int c) const { return c >= 0 && !monoOff[c]; }
  bool pair(int p) const { return p >= 0 && !pairOff[p]; }
  bool operator==(const Layout &o) const { return monoOff == o.monoOff && pairOff == o.pairOff; }
  bool operator!=(const Layout &o) const { return !(*this == o); }
  bool isDefault() const { return monoOff.isZero() && pairOff.isZero(); }
};

enum class Section { none = 0, mono, stereo, instrument, current };
inline juce::String sectionName(Section s) {
  switch (s) {
  case Section::mono: return "Mono";
  case Section::stereo: return "Stereo";
  case Section::instrument: return "Instruments";
  case Section::current: return "Current";
  default: return {};
  }
}

struct Choice {
  int left = -1, right = -1; // physical (or instrument virtual) channels; right -1 = mono
  Section section = Section::none;
  io::Kind kind = io::Kind::physical;
  juce::String label, detail; // label for menus; detail for tooltips (driver channel names)
  bool stereo() const { return right >= 0; }
  bool matches(int l, int r) const { return left == l && right == (l < 0 ? -1 : r); }
};

// Operator-facing names. `aliases` holds operator aliases (empty where none); `driver` the driver's channel names.
inline juce::String channelNumberName(bool input, int c) { return juce::String(input ? "Input " : "Output ") + juce::String(c + 1); }
inline juce::String monoLabel(bool input, int c, const juce::StringArray &aliases) {
  const auto a = c >= 0 && c < aliases.size() ? aliases[c] : juce::String();
  return channelNumberName(input, c) + (a.isNotEmpty() ? " - " + a : juce::String());
}
inline juce::String pairLabel(bool input, int p, const juce::StringArray &aliases, const juce::String &pairAlias = {}) {
  const int l = 2 * p, r = l + 1;
  auto base = juce::String(input ? "Input " : "Output ") + juce::String(l + 1) + "/" + juce::String(r + 1);
  if (pairAlias.isNotEmpty())
    return base + " - " + pairAlias;
  const auto al = l < aliases.size() ? aliases[l] : juce::String(), ar = r < aliases.size() ? aliases[r] : juce::String();
  if (al.isNotEmpty() || ar.isNotEmpty())
    return base + " - " + (al.isNotEmpty() ? al : juce::String(input ? "In " : "Out ") + juce::String(l + 1)) + " / " + (ar.isNotEmpty() ? ar : juce::String(input ? "In " : "Out ") + juce::String(r + 1));
  return base;
}
inline juce::String customLabel(bool input, int l, int r, const juce::StringArray &aliases) {
  if (r < 0)
    return monoLabel(input, l, aliases);
  return juce::String(input ? "Inputs " : "Outputs ") + juce::String(l + 1) + " + " + juce::String(r + 1);
}

// Everything the source lists depend on (cheap equality check for "rebuild only when changed").
struct Device {
  juce::BigInteger enabled;                      // channels the driver has enabled
  int span = 0;                                  // channels the driver offers (enabled or not)
  Layout layout;                                 // operator's Mono / Stereo choice
  juce::StringArray aliases, driverNames, pairAliases; // per channel / per pair; may be shorter than span
  io::Kind kind = io::Kind::physical;
};

inline bool monoOffered(const Device &d, int c) { return c >= 0 && d.enabled[c] && d.layout.mono(c); }
inline bool pairOffered(const Device &d, int p) { return p >= 0 && d.enabled[2 * p] && d.enabled[2 * p + 1] && d.layout.pair(p); }
inline int offeredMonoCount(const Device &d) {
  int n = 0;
  for (int c = d.enabled.findNextSetBit(0); c >= 0; c = d.enabled.findNextSetBit(c + 1))
    n += d.layout.mono(c) ? 1 : 0;
  return n;
}
inline int offeredPairCount(const Device &d) {
  int n = 0;
  for (int c = d.enabled.findNextSetBit(0); c >= 0; c = d.enabled.findNextSetBit(c + 1))
    if (c % 2 == 0 && pairOffered(d, c / 2))
      ++n;
  return n;
}

inline juce::String driverDetail(const Device &d, int c) {
  return c >= 0 && c < d.driverNames.size() && d.driverNames[c].isNotEmpty() ? "Driver name: " + d.driverNames[c] : juce::String();
}

// Instruments: one stereo choice per rack slot (virtual inputs, internal). `names` gives the loaded instrument's name
// per slot, empty when the slot is empty.
struct Instruments {
  int firstInput = -1, slots = 0;
  juce::StringArray names;
};

// Ordinary input list: No input, Mono, Stereo, Instruments; plus "Current: ..." when the channel's assignment is not
// one of those (custom pair, disabled or missing channel), so opening the list never changes a route.
inline std::vector<Choice> inputChoices(const Device &d, const Instruments &inst, int curL, int curR) {
  std::vector<Choice> r;
  r.push_back({-1, -1, Section::none, io::Kind::physical, "No input", "The channel receives no audio."});
  for (int c = d.enabled.findNextSetBit(0); c >= 0 && c < src::hardwareLimit; c = d.enabled.findNextSetBit(c + 1))
    if (d.layout.mono(c))
      r.push_back({c, -1, Section::mono, d.kind, monoLabel(true, c, d.aliases), driverDetail(d, c)});
  for (int c = d.enabled.findNextSetBit(0); c >= 0 && c < src::hardwareLimit; c = d.enabled.findNextSetBit(c + 1))
    if (c % 2 == 0 && pairOffered(d, c / 2)) {
      const int p = c / 2;
      r.push_back({c, c + 1, Section::stereo, d.kind, pairLabel(true, p, d.aliases, p < d.pairAliases.size() ? d.pairAliases[p] : juce::String()),
                   (driverDetail(d, c) + " " + driverDetail(d, c + 1)).trim()});
    }
  for (int k = 0; k < inst.slots; ++k) {
    const int at = inst.firstInput + 2 * k;
    const auto n = k < inst.names.size() ? inst.names[k] : juce::String();
    const auto label = (k == 0 ? juce::String("Live instrument") : "Instrument " + juce::String(k + 1)) + (n.isNotEmpty() ? " - " + n : juce::String());
    r.push_back({at, at + 1, Section::instrument, io::Kind::internal, label, "Internal source: instrument rack slot " + juce::String(k + 1) + "."});
  }
  bool found = false;
  for (auto &c : r)
    found |= c.matches(curL, curR);
  if (!found && curL >= -1) { // -2 and below are special sources (Broadcast "shared"), listed by the caller
    Choice cur;
    cur.left = curL;
    cur.right = curL < 0 ? -1 : curR;
    cur.section = Section::current;
    const bool instrument = inst.slots > 0 && curL >= inst.firstInput && curL < inst.firstInput + 2 * inst.slots;
    cur.kind = instrument ? io::Kind::internal : d.kind;
    juce::String why;
    for (int ch : {cur.left, cur.right})
      if (ch >= 0 && !instrument && !d.enabled[ch])
        why = ch < d.span ? " (not enabled)" : " (not on this device)";
    if (instrument)
      cur.label = "Current: instrument " + juce::String((curL - inst.firstInput) / 2 + 1) + (cur.right < 0 ? " (one side)" : " (custom)");
    else
      cur.label = "Current: " + customLabel(true, cur.left, cur.right, d.aliases) + why;
    cur.detail = "Kept as assigned. Choose another source to change it; custom pairs are edited under Advanced.";
    r.insert(r.begin() + 1, cur);
  }
  return r;
}

// Ordinary output list: Stereo pairs and Mono outputs offered by the layout. Pair ids are not decided here (a mono
// output or a nonconsecutive pair needs a custom slot from the engine).
inline std::vector<Choice> outputChoices(const Device &d) {
  std::vector<Choice> r;
  for (int c = d.enabled.findNextSetBit(0); c >= 0 && c < io::physicalOutputLimit; c = d.enabled.findNextSetBit(c + 1))
    if (c % 2 == 0 && pairOffered(d, c / 2)) {
      const int p = c / 2;
      r.push_back({c, c + 1, Section::stereo, d.kind, pairLabel(false, p, d.aliases, p < d.pairAliases.size() ? d.pairAliases[p] : juce::String()), {}});
    }
  for (int c = d.enabled.findNextSetBit(0); c >= 0 && c < io::physicalOutputLimit; c = d.enabled.findNextSetBit(c + 1))
    if (d.layout.mono(c))
      r.push_back({c, -1, Section::mono, d.kind, monoLabel(false, c, d.aliases) + " (mono)", "True mono output: plays (L+R)/2 on this channel."});
  return r;
}

// Hardware channel page rows: one per channel with its Mono switch, and one per consecutive pair with its Stereo switch.
struct Row {
  bool pair = false;
  int index = 0; // channel (mono row) or pair index
  bool driverEnabled = false, offered = false;
};
inline std::vector<Row> rows(const Device &d) {
  std::vector<Row> r;
  for (int c = 0; c < d.span; ++c) {
    if (c % 2 == 0 && c + 1 < d.span)
      r.push_back({true, c / 2, d.enabled[c] && d.enabled[c + 1], d.layout.pair(c / 2)});
    r.push_back({false, c, d.enabled[c], d.layout.mono(c)});
  }
  return r;
}

// Persistence of a layout inside the per-device aliases file (no second preference store).
inline juce::String encode(const juce::BigInteger &b) { return b.isZero() ? juce::String() : b.toString(16); }
inline juce::BigInteger decode(const juce::String &s) {
  juce::BigInteger b;
  if (s.isNotEmpty() && s.containsOnly("0123456789abcdefABCDEF") && s.length() <= 1100)
    b.parseString(s, 16);
  if (b.getHighestBit() >= 4096)
    b.clear();
  return b;
}

} // namespace pulse::layout
