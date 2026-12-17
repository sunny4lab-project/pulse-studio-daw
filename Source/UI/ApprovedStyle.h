#pragma once
// Approved UI consistency (checkpoint 10, design/approved-ui/README.md): workspaces and Settings pages without their
// own approved image keep their layout and functions and take the approved control style and palette. styleTree marks
// the combo boxes, text buttons and text fields of a page so ConsoleLook draws them in the approved style; it never
// changes bounds, text, state or callbacks, and it is undone exactly (only what it marked is unmarked).
// Strip buttons (M / S / R), insert slots, timeline header actions and multi-line buttons keep their own look.
#include <juce_gui_basics/juce_gui_basics.h>
namespace pulse::approvedui {
inline void styleTree(juce::Component &root, bool on) {
  static const juce::Identifier marker("pulseStyledTree");
  std::function<void(juce::Component &)> walk = [&](juce::Component &c) {
    auto &p = c.getProperties();
    auto mark = [&](const char *prop) {
      if (on) {
        if (!p.contains(prop)) {
          p.set(prop, true);
          p.set(marker, prop);
          c.repaint();
        }
      } else if (p.contains(marker) && p[marker].toString() == prop) {
        p.remove(prop);
        p.remove(marker);
        c.repaint();
      }
    };
    if (dynamic_cast<juce::ComboBox *>(&c) != nullptr)
      mark("pulseApprovedCombo");
    else if (auto *t = dynamic_cast<juce::TextButton *>(&c)) {
      const auto text = t->getButtonText();
      if (!p.contains("pulseApproved") && !p.contains("insertState") && !p.contains("timelineHeaderAction") && text.length() > 2 && !text.containsChar('\n'))
        mark("pulseApprovedPill");
    } else if (auto *e = dynamic_cast<juce::TextEditor *>(&c)) {
      if (!p.contains("pulseApprovedSearch") && !e->isMultiLine())
        mark("pulseApprovedField");
    }
    for (auto *child : c.getChildren())
      walk(*child);
  };
  walk(root);
}
} // namespace pulse::approvedui
