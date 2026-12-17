#pragma once
#include "../InsertRack.h"
#include "../PluginSandbox.h"
#include "EnterpriseTheme.h"
// PH12 channel-strip alternatives: a compact, collapsible insert list for mixer strips.
// Each row shows the loaded plugin name, a bypass light (click to bypass / enable) and an editor button.
// Style 1 "Console": collapsed to one summary row by default, opens to the slots.
// Style 2 "Studio plate": always open, three rows.
// Style 3 "Rail": loaded slots as pills plus one empty slot, collapsible.
// Message thread only; repaints only when the shown state changes.
namespace pulse::strip {

struct InsertList final : juce::Component, public juce::TooltipClient {
  int style = 1;
  bool open = false;
  const pulse::InsertRack* rack = nullptr;
  std::function<void(int)> onOpenRack, onBypass, onEditor;   // slot index
  std::function<void()> onLayout;                            // open / closed changed the strip's height
  // PH12 unified mixer: a fixed block (header + fixedRows when open) so every fader in a bank has the same travel;
  // the header toggles the whole bank through onToggleAll. unavailable = this channel has no insert rack.
  int fixedRows = -1; std::function<void(bool)> onToggleAll; juce::String unavailable;
  juce::String badge; juce::Colour badgeColour; juce::String badgeTip;   // optional status tag at the right of the header

  static constexpr int rowHeight = 15;
  struct Row { juce::String name; int state = 0; };   // 0 empty, 1 active, 2 bypassed, 3 stopped/fault
  std::vector<Row> rows; int loaded = 0;

  static juce::String shortName(const juce::String& n) { return n.upToFirstOccurrenceOf(" (", false, false).trim(); }
  bool refresh() {
    std::vector<Row> next; int count = 0;
    if (rack != nullptr)
      for (int s = 0; s < pulse::insertsPerRack; ++s) {
        const auto& x = rack->slots[(size_t)s];
        if (!x.plugin) { next.push_back({}); continue; }
        ++count;
        auto* remote = dynamic_cast<const pulse::sandbox::SandboxedPlugin*>(x.plugin.get());
        const bool stopped = remote && remote->stopped();
        next.push_back({x.plugin->getName(), stopped || x.fault.load() != pulse::faultNone ? 3 : x.bypass.load() ? 2 : 1});
      }
    const bool changed = count != loaded || next.size() != rows.size() || !std::equal(next.begin(), next.end(), rows.begin(), [](const Row& a, const Row& b) { return a.name == b.name && a.state == b.state; });
    if (changed) { rows = std::move(next); loaded = count; repaint(); }
    return changed;
  }
  // Slots shown as rows, in order: loaded slots, then the first empty slot (to add one).
  std::vector<int> shownSlots() const {
    std::vector<int> v; int firstEmpty = -1;
    for (int s = 0; s < (int)rows.size(); ++s) { if (rows[(size_t)s].state != 0) v.push_back(s); else if (firstEmpty < 0) firstEmpty = s; }
    if (firstEmpty >= 0) v.push_back(firstEmpty);
    return v;
  }
  bool collapsible() const { return style != 2; }
  int preferredHeight() const {
    if (fixedRows >= 0) return rowHeight + (open ? fixedRows * rowHeight : 0) + 1;
    if (style == 2) return 3 * rowHeight + 2;
    const int listed = (int)shownSlots().size();
    return rowHeight + (open ? std::min(listed, 4) * rowHeight : 0) + 1;
  }
  static juce::Colour stateColour(int st) { return st == 1 ? pulse::look::c(0xffc4f58a) : st == 2 ? pulse::look::c(0xff5d6670) : st == 3 ? pulse::look::c(0xffefb379) : pulse::look::c(0x00000000); }

  void paint(juce::Graphics& g) override {
    auto r = getLocalBounds();
    const auto font = juce::Font(juce::FontOptions(9.5f));
    g.setFont(font);
    if (collapsible()) {
      auto head = r.removeFromTop(rowHeight);
      g.setColour(pulse::look::c(0xff1a1e23)); g.fillRoundedRectangle(head.toFloat().reduced(1.f, .5f), 3.f);
      g.setColour(PulseTheme::muted);
      const juce::String chevron = juce::String::fromUTF8(open ? "\xe2\x96\xbe" : "\xe2\x96\xb8");
      g.drawText(chevron, head.removeFromLeft(12), juce::Justification::centred, false);
      if (badge.isNotEmpty()) { g.setFont(juce::Font(juce::FontOptions(7.5f, juce::Font::bold))); const int bw = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), badge) + 6;
        auto chip = head.removeFromRight(std::min(bw, head.getWidth() / 2)).toFloat().reduced(.5f, 2.f); g.setColour(badgeColour.withAlpha(.16f)); g.fillRoundedRectangle(chip, 2.f);
        g.setColour(badgeColour); g.drawRoundedRectangle(chip, 2.f, .8f); g.drawText(badge, chip, juce::Justification::centred, false); g.setFont(font); }
      int active = 0; for (auto& x : rows) if (x.state == 1) ++active;
      if (unavailable.isNotEmpty()) { g.setColour(PulseTheme::muted); g.drawText(unavailable, head.reduced(2, 0), juce::Justification::centredLeft, true); return; }
      g.setColour(loaded ? PulseTheme::text : PulseTheme::muted);
      g.drawText(loaded == 0 ? juce::String("Inserts") : "FX " + juce::String(loaded) + (active < loaded ? " (" + juce::String(loaded - active) + " byp)" : juce::String()), head.reduced(2, 0), juce::Justification::centredLeft, true);
      if (!open) return;
    }
    const auto shown = shownSlots();
    const int maxRows = fixedRows >= 0 ? fixedRows : style == 2 ? 3 : 4;
    for (int i = 0; i < (int)shown.size() && i < maxRows; ++i) paintRow(g, r.removeFromTop(rowHeight), shown[(size_t)i]);
    if (style == 2 || fixedRows >= 0) for (int i = (int)shown.size(); i < maxRows; ++i) paintRow(g, r.removeFromTop(rowHeight), -1);
  }
  void paintRow(juce::Graphics& g, juce::Rectangle<int> row, int slot) {
    const Row x = slot >= 0 ? rows[(size_t)slot] : Row{};
    auto box = row.toFloat().reduced(1.f, .75f);
    if (style == 3) {
      if (x.state == 0) { g.setColour(PulseTheme::border.withAlpha(.7f)); g.drawRoundedRectangle(box, box.getHeight() * .5f, 1.f); }
      else { g.setColour(pulse::look::c(0xff252b31)); g.fillRoundedRectangle(box, box.getHeight() * .5f); }
    } else {
      g.setColour(x.state == 0 ? pulse::look::c(0xff181b1f) : pulse::look::c(0xff22272d)); g.fillRoundedRectangle(box, 2.5f);
      g.setColour(PulseTheme::border.withAlpha(x.state == 0 ? .45f : .8f)); g.drawRoundedRectangle(box, 2.5f, .8f);
    }
    auto inner = row.reduced(3, 0);
    if (x.state == 0) { g.setColour(PulseTheme::muted.withAlpha(.8f)); g.drawText(slot < 0 ? juce::String() : juce::String("+"), inner, juce::Justification::centred, false); return; }
    auto light = inner.removeFromLeft(9).toFloat().withSizeKeepingCentre(6.f, 6.f);
    g.setColour(stateColour(x.state)); g.fillEllipse(light);
    auto edit = inner.removeFromRight(11);
    g.setColour(PulseTheme::muted); g.drawText("e", edit, juce::Justification::centred, false);
    g.setColour(x.state == 1 ? PulseTheme::text : PulseTheme::muted);
    g.drawFittedText(shortName(x.name), inner.reduced(2, 0), juce::Justification::centredLeft, 1, 1.f);
  }
  // Which slot and part is under a point: part 0 name, 1 bypass light, 2 editor; slot -2 is the summary row.
  std::pair<int, int> hit(juce::Point<int> p) const {
    auto r = getLocalBounds();
    if (collapsible()) { if (r.removeFromTop(rowHeight).contains(p)) return {-2, 0}; if (!open) return {-1, 0}; }
    const auto shown = shownSlots();
    if (unavailable.isNotEmpty()) return {-1, 0};
    for (int i = 0; i < (int)shown.size() && i < (fixedRows >= 0 ? fixedRows : style == 2 ? 3 : 4); ++i) {
      auto row = r.removeFromTop(rowHeight);
      if (!row.contains(p)) continue;
      const int s = shown[(size_t)i];
      if (rows[(size_t)s].state == 0) return {s, 0};
      if (p.x < row.getX() + 13) return {s, 1};
      if (p.x > row.getRight() - 14) return {s, 2};
      return {s, 0};
    }
    return {-1, 0};
  }
  void mouseDown(const juce::MouseEvent& ev) override {
    const auto [slot, part] = hit(ev.getPosition());
    if (slot == -2) { if (onToggleAll) { onToggleAll(!open); return; } open = !open; if (onLayout) onLayout(); repaint(); return; }
    if (slot < 0) return;
    if (ev.mods.isPopupMenu() || part == 0) { if (onOpenRack) onOpenRack(slot); return; }
    if (part == 1 && onBypass) onBypass(slot);
    if (part == 2 && onEditor) onEditor(slot);
  }
  juce::String getTooltip() override {
    const auto [slot, part] = hit(getMouseXYRelative());
    if (slot == -2 && badgeTip.isNotEmpty() && getMouseXYRelative().x > getWidth() / 2) return badgeTip;
    if (slot == -2) return unavailable.isNotEmpty() ? juce::String("This channel has no insert rack of its own") : onToggleAll ? juce::String(open ? "Hide inserts on every strip" : "Show inserts on every strip") : juce::String(open ? "Hide inserts" : "Show inserts");
    if (slot < 0) return {};
    const auto& x = rows[(size_t)slot];
    if (x.state == 0) return "Empty insert " + juce::String(slot + 1) + ": click to choose an effect";
    const juce::String st = x.state == 1 ? "active" : x.state == 2 ? "bypassed" : "stopped (passing audio through)";
    return x.name + " (insert " + juce::String(slot + 1) + ", " + st + "). Light: bypass / enable. e: open editor. Name: open insert rack.";
  }
};

}  // namespace pulse::strip
