#pragma once
// UNI-IO-01 output selectors: one way to list and choose output destinations everywhere (Main, AUX, Broadcast
// destinations, Control Room). Items keep the selectors' existing ids (pair + 2, first item 1), so existing callers and
// tests are unchanged. Custom targets (nonconsecutive stereo pairs, true mono outputs) appear under "Custom outputs",
// and "Custom pair or mono..." opens a small picker. Choosing there re-selects the box with the new pair id, so the
// caller's own onChange applies it and reports refusals exactly as for a classic pair.
#include "../AudioEngine.h"
#include "../UI/EnterpriseTheme.h"

namespace pulse::ioui {
constexpr int pickerId = 100000;
inline int idFor(int pair) { return pair < 0 ? 1 : pair + 2; }

// What the item list depends on: the output names (aliases included) and the defined custom targets.
inline juce::StringArray key(const juce::StringArray &outs, const Engine &e) {
  auto k = outs;
  for (int s = 0; s < io::customSlots; ++s)
    k.add("#" + e.pairTarget(io::customBase + s).encode());
  k.add("#layout" + juce::String(e.layoutSerial.load())); // Phase 3: Output Configuration changes rebuild the lists
  return k;
}
inline juce::String label(const Engine &e, int pair, const juce::StringArray &outs) {
  if (pair < 0)
    return {};
  if (io::isCustom(pair))
    return io::targetLabel(e.pairTarget(pair), outs);
  const auto labels = Engine::pairLabels(outs);
  return pair < labels.size() ? labels[pair] : "Out " + juce::String(2 * pair + 1) + " / " + juce::String(2 * pair + 2);
}
// fullPairsOnly: true lists only full stereo pairs (Control Room speakers need both channels).
// Phase 3: the lists follow Settings > Output Configuration. Stereo lists the pairs offered there (a pair with one
// enabled channel still plays a mono fold, as before), Mono lists the offered single outputs (true mono, through a
// custom slot allocated only when chosen), and "Advanced: custom pair" keeps nonconsecutive pairs. The current
// assignment is always selectable (select() adds it as unavailable when hidden), so nothing is rerouted.
constexpr int monoBase = 200000;
inline bool isMonoItem(int id) { return id >= monoBase && id < monoBase + io::physicalOutputLimit; }
inline void fill(juce::ComboBox &box, const Engine &engine, const juce::StringArray &outs, const juce::String &noneLabel, bool fullPairsOnly = false) {
  auto &e = const_cast<Engine &>(engine); // layoutDevice reads the device manager; nothing is changed
  box.clear(juce::dontSendNotification);
  box.addItem(noneLabel, 1);
  const auto dev = e.layoutDevice(false);
  const bool layout = dev.span > 0;
  const auto labels = Engine::pairLabels(outs);
  bool heading = false;
  for (int k = 0; k < labels.size(); ++k) {
    if (fullPairsOnly && 2 * k + 1 >= outs.size())
      continue;
    if (layout && (!dev.layout.pair(k) || (!dev.enabled[2 * k] && !dev.enabled[2 * k + 1])))
      continue;
    if (!heading && layout) {
      box.addSectionHeading("Stereo");
      heading = true;
    }
    if (!layout) {
      box.addItem(labels[k], k + 2);
      continue;
    }
    const bool half = !dev.enabled[2 * k] || !dev.enabled[2 * k + 1];
    box.addItem(layout::pairLabel(false, k, dev.aliases, k < dev.pairAliases.size() ? dev.pairAliases[k] : juce::String()) + (half ? " (mono fold: one channel enabled)" : ""), k + 2);
  }
  std::array<bool, io::customSlots> usedAsMono{};
  if (layout && !fullPairsOnly) {
    bool monoHeading = false;
    for (int c = dev.enabled.findNextSetBit(0); c >= 0 && c < io::physicalOutputLimit && c < outs.size(); c = dev.enabled.findNextSetBit(c + 1)) {
      if (!dev.layout.mono(c))
        continue;
      int id = monoBase + c;
      for (int s = 0; s < io::customSlots; ++s)
        if (e.pairTarget(io::customBase + s) == io::Target{c, -1}) {
          id = io::customBase + s + 2;
          usedAsMono[(size_t)s] = true;
        }
      if (!monoHeading) {
        box.addSeparator();
        box.addSectionHeading("Mono");
        monoHeading = true;
      }
      box.addItem(layout::monoLabel(false, c, dev.aliases) + " (mono)", id);
    }
  }
  bool any = false;
  for (int s = 0; s < io::customSlots; ++s)
    if (const auto t = e.pairTarget(io::customBase + s); t.valid() && !usedAsMono[(size_t)s]) {
      if (!any) {
        box.addSeparator();
        box.addSectionHeading("Custom outputs");
        any = true;
      }
      box.addItem(io::targetLabel(t, outs), io::customBase + s + 2);
    }
  box.addSeparator();
  box.addItem(juce::String::fromUTF8("Advanced: custom pair or mono\xe2\x80\xa6"), pickerId);
}
// Selects the pair, adding an "(unavailable)" entry when the device does not offer it.
inline void select(juce::ComboBox &box, const Engine &e, int pair, const juce::StringArray &outs) {
  const int id = idFor(pair);
  if (pair >= 0 && box.indexOfItemId(id) < 0)
    box.addItem(label(e, pair, outs) + " (unavailable)", id);
  box.setSelectedId(id, juce::dontSendNotification);
}

// Two channel lists: left (or mono) and right (or Mono). Shows conflicts before OK.
class Picker final : public juce::Component {
  Engine &e;
  juce::ComboBox left, right;
  juce::Label title, leftLabel, rightLabel, hint;
  juce::TextButton ok{"Use output"}, cancel{"Cancel"};
  juce::StringArray names;
  juce::BigInteger enabled;
  int logical;

  io::Target target() const { return {left.getSelectedId() - 1, right.getSelectedId() - 2}; }
  void update() {
    const auto t = target();
    juce::String why = io::targetRefusal(t, names.size());
    if (why.isEmpty()) {
      const int pair = t.regular() ? t.left / 2 : -1;
      if (pair >= 0)
        why = e.outputRouteRefusal(logical, pair);
      else
        for (int c : {t.left, t.right})
          if (const auto user = e.outputChannelUser(c, logical, logical < 0 ? -1 - logical : -1); c >= 0 && user.isNotEmpty() && why.isEmpty())
            why = "Output " + juce::String(c + 1) + " already carries " + user + ". Choose another channel, or move " + user + " first.";
    }
    juce::StringArray notes;
    if (why.isNotEmpty())
      notes.add(why);
    else {
      notes.add(t.mono() ? "True mono output: plays (L+R)/2 on one channel." : t.regular() ? "Standard stereo pair." : "Stereo on two independent channels.");
      for (int c : {t.left, t.right})
        if (c >= 0 && !enabled[c])
          notes.add("Output " + juce::String(c + 1) + " is not enabled on the device: the destination is processed but silent there until you enable it (Channels...).");
    }
    hint.setText(notes.joinIntoString("\n"), juce::dontSendNotification);
    hint.setColour(juce::Label::textColourId, why.isNotEmpty() ? pulse::look::c(0xfff59e0b) : PulseTheme::muted);
    ok.setEnabled(why.isEmpty());
  }

public:
  std::function<void(int pair)> onChosen;
  int currentPair = -1;
  // logical as in Engine::outputPairUser (0 Main, 1..3 AUX, 4.. Broadcast copies), or -1 - slot for a Control Room slot.
  Picker(Engine &engine, int logicalDestination, int current) : e(engine), logical(logicalDestination), currentPair(current) {
    names = e.channelDisplayNames(false);
    if (auto *d = e.devices.getCurrentAudioDevice())
      enabled = d->getActiveOutputChannels();
    title.setText("Custom output", juce::dontSendNotification);
    PulseTheme::style(title, 13, true);
    leftLabel.setText("Left / mono", juce::dontSendNotification);
    rightLabel.setText("Right", juce::dontSendNotification);
    for (auto *l : {&leftLabel, &rightLabel})
      PulseTheme::style(*l, 11, false, PulseTheme::muted);
    PulseTheme::style(hint, 11, false, PulseTheme::muted);
    hint.setJustificationType(juce::Justification::topLeft);
    right.addItem("Mono (left channel only)", 1);
    for (int c = 0; c < names.size() && c < io::physicalOutputLimit; ++c) {
      const auto n = juce::String(c + 1) + " | " + names[c] + (enabled[c] ? "" : "  (disabled)");
      left.addItem(n, c + 1);
      right.addItem(n, c + 2);
    }
    const auto t = e.pairTarget(current);
    left.setSelectedId(t.valid() ? t.left + 1 : 1, juce::dontSendNotification);
    right.setSelectedId(t.valid() ? t.right + 2 : names.size() > 1 ? 3 : 1, juce::dontSendNotification);
    left.setTitle("Left or mono output channel");
    right.setTitle("Right output channel, or Mono");
    for (auto *b : {&left, &right})
      b->onChange = [this] { update(); };
    ok.setColour(juce::TextButton::buttonColourId, pulse::look::c(0xff2f4227));
    ok.onClick = [this] {
      juce::String why;
      const int pair = e.outputTargetPair(target(), &why);
      if (pair < 0) {
        hint.setText(why, juce::dontSendNotification);
        return;
      }
      if (onChosen)
        onChosen(pair);
      if (auto *box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
    };
    cancel.onClick = [this] {
      if (auto *box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
    };
    for (auto *c : std::array<juce::Component *, 8>{&title, &leftLabel, &rightLabel, &left, &right, &hint, &ok, &cancel})
      addAndMakeVisible(c);
    update();
    setSize(380, 200);
  }
  // Test hooks
  void chooseForTest(int l, int r) {
    left.setSelectedId(l + 1, juce::sendNotificationSync);
    right.setSelectedId(r + 2, juce::sendNotificationSync);
  }
  bool canUseForTest() const { return ok.isEnabled(); }
  juce::String hintForTest() const { return hint.getText(); }
  void confirmForTest() { ok.onClick(); }
  void paint(juce::Graphics &g) override { g.fillAll(PulseTheme::bgPrimary); }
  void resized() override {
    auto r = getLocalBounds().reduced(10);
    title.setBounds(r.removeFromTop(22));
    r.removeFromTop(4);
    for (auto [label, box] : {std::pair{&leftLabel, &left}, std::pair{&rightLabel, &right}}) {
      auto row = r.removeFromTop(26);
      label->setBounds(row.removeFromLeft(80));
      box->setBounds(row);
      r.removeFromTop(6);
    }
    auto buttons = r.removeFromBottom(28);
    ok.setBounds(buttons.removeFromRight(110));
    buttons.removeFromRight(6);
    cancel.setBounds(buttons.removeFromRight(80));
    r.removeFromBottom(4);
    hint.setBounds(r);
  }
};

// Call first in a selector's onChange. When the operator chose "Custom pair or mono...", restores the current
// selection, opens the picker, and returns true; after "Use output" the box is re-selected with the new pair id
// (sendNotificationSync), so the caller's onChange applies it.
inline bool intercept(juce::ComboBox &box, Engine &e, int logicalDestination, int currentPair) {
  if (isMonoItem(box.getSelectedId())) {
    // Phase 3 Mono item: allocate (or reuse) the custom slot for this single output, then apply it like any pair.
    const int channel = box.getSelectedId() - monoBase;
    box.setSelectedId(idFor(currentPair), juce::dontSendNotification);
    juce::String why;
    const int pair = e.outputTargetPair(io::Target{channel, -1}, &why);
    if (pair < 0) {
      if (box.isShowing())
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Output", why.isNotEmpty() ? why : juce::String("That output cannot be used."));
      return true;
    }
    if (box.indexOfItemId(idFor(pair)) < 0)
      box.addItem(label(e, pair, e.activeChannelNames(false)), idFor(pair));
    box.setSelectedId(idFor(pair), juce::sendNotificationSync);
    return true;
  }
  if (box.getSelectedId() != pickerId)
    return false;
  box.setSelectedId(idFor(currentPair), juce::dontSendNotification);
  auto picker = std::make_unique<Picker>(e, logicalDestination, currentPair);
  juce::Component::SafePointer<juce::ComboBox> safe(&box);
  picker->onChosen = [safe, &e](int pair) {
    if (!safe)
      return;
    const auto outs = e.activeChannelNames(false);
    if (safe->indexOfItemId(idFor(pair)) < 0)
      safe->addItem(label(e, pair, outs), idFor(pair));
    safe->setSelectedId(idFor(pair), juce::sendNotificationSync);
  };
  if (box.isShowing())
    juce::CallOutBox::launchAsynchronously(std::move(picker), box.getScreenBounds(), nullptr);
  return true;
}
} // namespace pulse::ioui
