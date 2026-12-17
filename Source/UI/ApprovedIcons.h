#pragma once
// Small vector icons and an icon button for the approved UI (design/approved-ui/*.png).
#include "EnterpriseTheme.h"

namespace pulse::icons {
enum class Kind { plus, pencil, dots, chevronDown, chevronLeft, chevronRight, prev, next, play, pause, stop, loop, click, speaker, headphones, sliders, bars };
inline void draw(juce::Graphics &g, Kind k, juce::Rectangle<float> r, juce::Colour c, float stroke = 1.7f) {
  using juce::Path;
  const juce::PathStrokeType st(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
  g.setColour(c);
  const auto cx = r.getCentreX(), cy = r.getCentreY(), s = std::min(r.getWidth(), r.getHeight());
  Path p;
  switch (k) {
  case Kind::plus:
    g.drawLine(cx - s * .38f, cy, cx + s * .38f, cy, stroke);
    g.drawLine(cx, cy - s * .38f, cx, cy + s * .38f, stroke);
    return;
  case Kind::pencil:
    p.startNewSubPath(cx - s * .34f, cy + s * .34f);
    p.lineTo(cx - s * .26f, cy + s * .1f);
    p.lineTo(cx + s * .2f, cy - s * .36f);
    p.lineTo(cx + s * .36f, cy - s * .2f);
    p.lineTo(cx - s * .1f, cy + s * .26f);
    p.closeSubPath();
    g.strokePath(p, st);
    return;
  case Kind::dots:
    for (int i = -1; i <= 1; ++i)
      g.fillEllipse(cx + i * s * .32f - 2.f, cy - 2.f, 4.f, 4.f);
    return;
  case Kind::chevronDown:
    p.startNewSubPath(cx - s * .25f, cy - s * .12f);
    p.lineTo(cx, cy + s * .13f);
    p.lineTo(cx + s * .25f, cy - s * .12f);
    g.strokePath(p, st);
    return;
  case Kind::chevronLeft:
  case Kind::chevronRight: {
    const float d = k == Kind::chevronLeft ? -1.f : 1.f;
    p.startNewSubPath(cx - d * s * .12f, cy - s * .25f);
    p.lineTo(cx + d * s * .13f, cy);
    p.lineTo(cx - d * s * .12f, cy + s * .25f);
    g.strokePath(p, st);
    return;
  }
  case Kind::prev:
  case Kind::next: {
    const float d = k == Kind::next ? 1.f : -1.f;
    p.addTriangle(cx - d * s * .25f, cy - s * .27f, cx - d * s * .25f, cy + s * .27f, cx + d * s * .17f, cy);
    g.fillPath(p);
    g.fillRect(juce::Rectangle<float>(d > 0 ? cx + s * .19f : cx - s * .19f - 3.f, cy - s * .27f, 3.f, s * .54f));
    return;
  }
  case Kind::play:
    p.addTriangle(cx - s * .22f, cy - s * .3f, cx - s * .22f, cy + s * .3f, cx + s * .3f, cy);
    g.fillPath(p);
    return;
  case Kind::pause:
    g.fillRoundedRectangle(cx - s * .24f, cy - s * .28f, s * .16f, s * .56f, 1.5f);
    g.fillRoundedRectangle(cx + s * .08f, cy - s * .28f, s * .16f, s * .56f, 1.5f);
    return;
  case Kind::stop:
    g.fillRoundedRectangle(cx - s * .25f, cy - s * .25f, s * .5f, s * .5f, 2.f);
    return;
  case Kind::loop:
    g.drawRoundedRectangle(cx - s * .38f, cy - s * .22f, s * .76f, s * .44f, s * .22f, stroke);
    return;
  case Kind::click: { // metronome
    p.startNewSubPath(cx - s * .26f, cy + s * .34f);
    p.lineTo(cx - s * .12f, cy - s * .34f);
    p.lineTo(cx + s * .12f, cy - s * .34f);
    p.lineTo(cx + s * .26f, cy + s * .34f);
    p.closeSubPath();
    g.strokePath(p, st);
    g.drawLine(cx, cy + s * .18f, cx + s * .28f, cy - s * .3f, stroke);
    return;
  }
  case Kind::speaker:
    p.startNewSubPath(cx - s * .36f, cy - s * .12f);
    p.lineTo(cx - s * .2f, cy - s * .12f);
    p.lineTo(cx - s * .02f, cy - s * .3f);
    p.lineTo(cx - s * .02f, cy + s * .3f);
    p.lineTo(cx - s * .2f, cy + s * .12f);
    p.lineTo(cx - s * .36f, cy + s * .12f);
    p.closeSubPath();
    g.strokePath(p, st);
    for (int i = 1; i <= 2; ++i) {
      Path a;
      a.addCentredArc(cx - s * .02f, cy, s * .16f * i + 1.f, s * .16f * i + 1.f, 0.f, .6f, 2.55f, true);
      g.strokePath(a, st);
    }
    return;
  case Kind::headphones: {
    Path a;
    a.addCentredArc(cx, cy + s * .05f, s * .32f, s * .32f, 0.f, -1.75f, 1.75f, true);
    g.strokePath(a, st);
    g.fillRoundedRectangle(cx - s * .38f, cy + s * .02f, s * .16f, s * .3f, 2.f);
    g.fillRoundedRectangle(cx + s * .22f, cy + s * .02f, s * .16f, s * .3f, 2.f);
    return;
  }
  case Kind::sliders:
    for (int i = 0; i < 3; ++i) {
      const float y = cy + (i - 1) * s * .26f, kx = cx + (i == 1 ? .14f : -.14f) * s;
      g.drawLine(cx - s * .38f, y, cx + s * .38f, y, stroke * .9f);
      g.fillEllipse(kx - 3.f, y - 3.f, 6.f, 6.f);
    }
    return;
  case Kind::bars:
    for (int i = 0; i < 4; ++i) {
      const float h = s * (.3f + .16f * (float)((i * 2 + 1) % 4));
      g.fillRoundedRectangle(cx - s * .34f + i * s * .2f, cy + s * .32f - h, s * .1f, h, 1.f);
    }
    return;
  }
}

// Icon button: optional outline / filled background, optional text after the icon.
struct Button final : juce::Button {
  Kind kind;
  bool framed;
  float iconSize;
  explicit Button(Kind k, const juce::String &name, bool frame = false, float size = 18.f) : juce::Button(name), kind(k), framed(frame), iconSize(size) {
    setTooltip(name);
    setTitle(name);
    setWantsKeyboardFocus(true);
  }
  void paintButton(juce::Graphics &g, bool hover, bool down) override {
    auto r = getLocalBounds().toFloat().reduced(.5f);
    const bool on = getToggleState();
    if (framed || hover || on) {
      g.setColour(on ? PulseTheme::selection.brighter(.1f) : framed ? PulseTheme::strip.brighter(hover ? (down ? .1f : .05f) : 0.f) : PulseTheme::strip.withAlpha(.7f));
      g.fillRoundedRectangle(r, 6.f);
      if (framed) {
        g.setColour(on ? PulseTheme::text.withAlpha(.55f) : PulseTheme::border.brighter(.2f));
        g.drawRoundedRectangle(r, 6.f, 1.f);
      }
    }
    if (hasKeyboardFocus(false)) {
      g.setColour(PulseTheme::accent.brighter(.3f));
      g.drawRoundedRectangle(r.reduced(1.f), 5.f, 1.3f);
    }
    if (custom) {
      custom(g, getLocalBounds());
      return;
    }
    auto ic = getLocalBounds().toFloat();
    if (text.isNotEmpty()) {
      auto t = getLocalBounds().reduced(10, 0);
      if (showIcon) {
        draw(g, kind, t.removeFromLeft((int)iconSize + 4).toFloat().withSizeKeepingCentre(iconSize, iconSize), PulseTheme::icon.withAlpha(isEnabled() ? 1.f : .4f));
        t.removeFromLeft(8);
      }
      g.setColour(PulseTheme::text.withAlpha(isEnabled() ? 1.f : .45f));
      g.setFont(PulseTheme::font(textSize));
      const int tw = std::min(t.getWidth() - (trailingChevron ? 24 : 0), (int)juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), text) + 2);
      g.drawFittedText(text, t.removeFromLeft(tw), juce::Justification::centredLeft, 1, .85f);
      if (trailingChevron)
        draw(g, trailing, t.removeFromLeft(26).toFloat().withSizeKeepingCentre(16.f, 16.f), PulseTheme::icon);
      return;
    }
    draw(g, kind, ic.withSizeKeepingCentre(iconSize, iconSize), (on ? PulseTheme::text : PulseTheme::icon).withAlpha(isEnabled() ? 1.f : .4f));
  }
  juce::String text;
  float textSize = 18.f;
  bool trailingChevron = false, showIcon = true;
  Kind trailing = Kind::chevronDown;
  std::function<void(juce::Graphics &, juce::Rectangle<int>)> custom; // draws the content instead of icon / text
};
} // namespace pulse::icons

namespace pulse::live {
// DCA group names shown on stage (the Stage DCA controls used the same names).
inline const char *dcaLabel(int d) {
  static const char *labels[] = {"Drums", "Bass", "Keys", "Guitars", "Lead", "BGVs", "Pastor", "Other"};
  return d >= 0 && d < 8 ? labels[d] : "DCA";
}
} // namespace pulse::live
