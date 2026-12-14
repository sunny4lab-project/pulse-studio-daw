#pragma once
// Phase 3: one way to show the simplified Mono / Stereo source list (ChannelLayout.h) in a popup menu or a combo box.
// Menu ids are base + index into the choices vector; combo ids are index + 1. Callers apply a choice themselves, so
// their existing guards (routing lock, feedback, recording) and refusal messages are unchanged.
#include <juce_gui_basics/juce_gui_basics.h>
#include "../ChannelLayout.h"

namespace pulse::srcui {

inline int findChoice(const std::vector<layout::Choice> &choices, int l, int r) {
  for (size_t i = 0; i < choices.size(); ++i)
    if (choices[i].matches(l, r))
      return (int)i;
  return -1;
}

// No input / Current at the top, then Mono, Stereo and Instruments submenus (ticked where the channel is).
inline void addChoices(juce::PopupMenu &m, const std::vector<layout::Choice> &choices, int base, int curL, int curR, bool enabled) {
  juce::PopupMenu mono, stereo, inst;
  bool inMono = false, inStereo = false, inInst = false;
  for (size_t i = 0; i < choices.size(); ++i) {
    const auto &c = choices[i];
    const bool ticked = c.matches(curL, curR);
    juce::PopupMenu::Item item(c.label);
    item.itemID = base + (int)i;
    item.isEnabled = enabled;
    item.isTicked = ticked;
    switch (c.section) {
    case layout::Section::mono: mono.addItem(item); inMono |= ticked; break;
    case layout::Section::stereo: stereo.addItem(item); inStereo |= ticked; break;
    case layout::Section::instrument: inst.addItem(item); inInst |= ticked; break;
    default: m.addItem(item); break;
    }
  }
  auto sub = [&](const char *name, juce::PopupMenu &p, bool ticked, const char *empty) {
    if (p.getNumItems() == 0)
      p.addItem(-1, empty, false);
    m.addSubMenu(name, p, enabled, nullptr, ticked);
  };
  sub("Mono", mono, inMono, "No mono inputs enabled (Settings > Input Configuration)");
  sub("Stereo", stereo, inStereo, "No stereo pairs enabled (Settings > Input Configuration)");
  if (inst.getNumItems() > 0)
    sub("Instruments", inst, inInst, "");
}

// Combo box with section headings; selected item = current assignment. Returns true when the items changed.
inline void fillBox(juce::ComboBox &box, const std::vector<layout::Choice> &choices, int curL, int curR) {
  box.clear(juce::dontSendNotification);
  auto section = layout::Section::none;
  bool first = true;
  for (size_t i = 0; i < choices.size(); ++i) {
    const auto &c = choices[i];
    if (c.section != section && (c.section == layout::Section::mono || c.section == layout::Section::stereo || c.section == layout::Section::instrument)) {
      if (!first)
        box.addSeparator();
      box.addSectionHeading(layout::sectionName(c.section));
    }
    section = c.section;
    first = false;
    box.addItem(c.label, (int)i + 1);
  }
  const int k = findChoice(choices, curL, curR);
  box.setSelectedId(k >= 0 ? k + 1 : 0, juce::dontSendNotification);
}

inline juce::String kindText(const layout::Choice &c) {
  return c.section == layout::Section::none ? juce::String() : io::kindName(c.kind);
}

} // namespace pulse::srcui
