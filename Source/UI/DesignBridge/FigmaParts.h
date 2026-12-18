#pragma once
// Pulse Design Bridge: native Main Mixer parts drawn from the generated Figma specs (hand-maintained).
// Layout and paint helpers for the channel strip, master strip, fader, pan knob, M / S / R buttons, meters, header,
// navigation rail and Sections menu. Every control stays a JUCE component wired to the engine exactly as before:
// these functions only decide where the controls sit and how their chrome is painted. No audio state is read here
// except the values the caller passes in.
#include <limits>
#include "BridgeRender.h"
#include "../Generated/FigmaTokens.h"
#include "../Generated/FigmaStyles.h"
#include "../Generated/FigmaLayout.h"
#include "../Generated/FigmaIcons.h"
#include "../Generated/FigmaComponentMap.h"
#include "../StripParts.h"
#include "../RepaintGate.h"

namespace pulse::bridge {

inline void install() { themeTable() = {figma::themes, (int)(sizeof(figma::themes) / sizeof(figma::themes[0])), figma::themed, figma::themedCount}; emToHeightRef() = figma::emToHeight; }
// True while the bridge draws the Main Mixer (default on; --design-bridge off for A/B checks).
inline bool on() { static const bool once = (install(), true); juce::ignoreUnused(once); return enabled(); }

namespace L = pulse::figma::layout;
namespace S = pulse::figma::style;
namespace T = pulse::figma::text;

// ---------------------------------------------------------------- channel and master strip geometry

// Height the optional sections add above the pan control (same amounts as pulse::strip::approvedStripHeight).
inline int extraHeight(bool io, int insertsHeight, bool sends, int detailHeight) { return (io ? 22 : 0) + (insertsHeight > 0 ? insertsHeight + 4 : 0) + (sends ? 24 : 0) + detailHeight; }
inline int stripHeight(bool io, int insertsHeight, bool sends, int detailHeight) { return (int)L::bank::stripHeight + extraHeight(io, insertsHeight, sends, detailHeight); }

inline bool onWholePixels(juce::Rectangle<float> r) { return r.getX() == std::floor(r.getX()) && r.getY() == std::floor(r.getY()) && r.getWidth() == std::floor(r.getWidth()) && r.getHeight() == std::floor(r.getHeight()); }
// Right edge of the fader slider past the cap, so the cap's drop shadow (radius 5) is not cut off.
inline float faderSpanRight() { return std::max(L::strip::fader.right(), L::strip::faderCap.right() + 5.f); }
struct StripGeometry {
  bool ok = false;               // false: the bounds are too small for the design; the caller keeps its earlier layout
  float kx = 1.f;                // horizontal scale (strip width / design width)
  pulse::strip::Approved a;      // name, bar, io, inserts, sends, detail, pan (slider), fader (slider), meter, readout, buttons
  juce::Rectangle<int> top, knob, panL, panR, meterL, meterR, mute, solo, arm;
  juce::Rectangle<float> knobF, muteF, soloF, armF;   // the same boxes unrounded (Figma puts M / S / R and the Master knob on half pixels)
};
// Places a bridged button on whole pixels around its Figma box and records the box inside it, so the look draws the
// button exactly where Figma does (half-pixel edges included).
inline void placeExact(juce::Component& c, juce::Rectangle<float> f) {
  if (f.isEmpty()) { c.setBounds({}); c.getProperties().remove("pulseFigmaRect"); return; }
  const auto r = f.getSmallestIntegerContainer();
  c.setBounds(r);
  c.getProperties().set("pulseFigmaRect", juce::String(f.getX() - (float)r.getX()) + " " + juce::String(f.getY() - (float)r.getY()) + " " + juce::String(f.getWidth()) + " " + juce::String(f.getHeight()));
}
inline juce::Rectangle<float> exactRect(const juce::Component& c) {
  const auto v = c.getProperties()["pulseFigmaRect"].toString();
  if (v.isEmpty()) return c.getLocalBounds().toFloat();
  const auto t = juce::StringArray::fromTokens(v, " ", "");
  return t.size() == 4 ? juce::Rectangle<float>(t[0].getFloatValue(), t[1].getFloatValue(), t[2].getFloatValue(), t[3].getFloatValue()) : c.getLocalBounds().toFloat();
}

// Figma boxes of the channel strip (4:117) or the master strip (4:1005) placed in `b`. Content below the colour bar is
// bottom-aligned: extra height (optional sections) goes between the bar and the pan control.
inline StripGeometry stripLayout(juce::Rectangle<int> b, bool io, int insertsHeight, bool sends, bool faders, bool meters, int detailHeight, bool master) {
  StripGeometry s;
  const int extra = extraHeight(io, insertsHeight, sends, detailHeight);
  if (b.getHeight() < (int)L::bank::stripHeight + extra - 2 || b.getWidth() < 60) return s;
  s.ok = true;
  const float W = master ? L::master::frame.w : L::strip::frame.w;
  const float kx = s.kx = (float)b.getWidth() / W;
  const float shrink = std::min(1.f, kx);
  const float off = (float)(b.getHeight() - (int)L::bank::stripHeight);   // >= extra
  // Scaled position and width (text boxes, bars); centre-scaled with the design size (knob, buttons).
  auto P = [&](const Box& r, float dy) { return juce::Rectangle<float>((float)b.getX() + r.x * kx, (float)b.getY() + r.y + dy, r.w * kx, r.h).toNearestInt(); };
  auto CF = [&](const Box& r, float dy) { const float w = r.w * shrink, h = r.h * shrink; return juce::Rectangle<float>((float)b.getX() + r.cx() * kx - w * .5f, (float)b.getY() + r.cy() + dy - h * .5f, w, h); };
  auto C = [&](const Box& r, float dy) { return CF(r, dy).toNearestInt(); };
  const auto& top = master ? L::master::top : L::strip::top;
  const auto& name = master ? L::master::name : L::strip::name;
  const auto& bar = master ? L::master::bar : L::strip::bar;
  const auto& pan = master ? L::master::pan : L::strip::pan;
  const auto& panL = master ? L::master::panL : L::strip::panL;
  const auto& panR = master ? L::master::panR : L::strip::panR;
  const auto& fader = master ? L::master::fader : L::strip::fader;
  const auto& cap = master ? L::master::faderCap : L::strip::faderCap;
  const auto& mL = master ? L::master::meterL : L::strip::meterL;
  const auto& mR = master ? L::master::meterR : L::strip::meterR;
  const auto& readout = master ? L::master::readout : L::strip::readout;
  s.top = P(top, 0); s.a.name = P(name, 0); s.a.bar = P(bar, 0);
  // Optional sections, top to bottom, from 6 px under the colour bar.
  {
    juce::Rectangle<int> r(b.getX() + 7, s.a.bar.getBottom() + 6, b.getWidth() - 14, extra);
    if (io) { s.a.io = r.removeFromTop(18); r.removeFromTop(4); }
    if (insertsHeight > 0) { s.a.inserts = r.removeFromTop(insertsHeight); r.removeFromTop(4); }
    if (detailHeight > 0) s.a.detail = r.removeFromTop(detailHeight);
    if (sends) { s.a.sends = r.removeFromTop(22).reduced(0, 1); r.removeFromTop(2); }
  }
  s.knob = C(pan, off); s.knobF = CF(pan, off);
  s.a.pan = s.knob.expanded(6);   // the slider: knob plus room for its drop shadow
  s.panL = P(panL, off); s.panR = P(panR, off); s.a.panLabels = s.panL.getUnion(s.panR);
  if (faders) {
    const float x0 = fader.x, x1 = std::max(fader.x + faderSpanRight() - L::strip::fader.x, cap.right());
    s.a.fader = juce::Rectangle<float>((float)b.getX() + x0 * kx, (float)b.getY() + fader.y + off - cap.h * .5f, (x1 - x0) * kx, fader.h + cap.h).toNearestInt();
  }
  if (meters) { s.meterL = P(mL, off); s.meterR = P(mR, off); s.a.meter = s.meterL.getUnion(s.meterR); }
  s.a.readout = P(readout, off);
  // The fader slider reaches half a cap below the travel, into the readout box; the label gives up the same amount at top
  // and bottom so the components do not overlap and the centred value stays where the design puts it.
  if (faders && s.a.fader.getBottom() > s.a.readout.getY()) { const int d = s.a.fader.getBottom() - s.a.readout.getY(); s.a.readout = s.a.readout.reduced(0, d); }
  if (master) { s.mute = C(L::master::mute, off); s.muteF = CF(L::master::mute, off); s.a.buttons = s.mute; }
  else { s.mute = C(L::strip::mute, off); s.solo = C(L::strip::solo, off); s.arm = C(L::strip::arm, off); s.muteF = CF(L::strip::mute, off); s.soloF = CF(L::strip::solo, off); s.armF = CF(L::strip::arm, off); s.a.buttons = s.mute.getUnion(s.arm); }
  return s;
}

// Bank rules (Figma 4:60): 116 px strips on a 118 px pitch, Master 17 px wider than a strip and 33 px after the last one.
inline constexpr int stripGap() { return (int)L::bank::stripGap; }
inline constexpr int masterGap() { return (int)L::bank::masterGap; }
inline int masterWidthFor(int pitch) { return pitch - stripGap() + (int)L::bank::masterExtra; }
// Standard and Expanded strips narrow to the Compact pitch so that `count` strips and the Master fit `available`.
inline int fitPitch(int mode, int count, int available) {
  const int p = pulse::strip::pitchFor(mode);
  if (mode == 0 || count <= 0) return p;
  const int fixed = 5 + (int)L::bank::masterExtra - 2 * stripGap() + masterGap();   // bank inset, Master extra width, last strip gap, gap before Master
  if ((count + 1) * p + fixed <= available) return p;
  return std::max(pulse::strip::pitchFor(0), (available - fixed) / (count + 1));
}

// Strip chrome: panel, top tonal surface, channel colour bar. The panel (with its shadows) comes from the chrome cache.
inline void paintStrip(juce::Graphics& g, const StripGeometry& s, juce::Rectangle<int> bounds, juce::Colour channel, bool selected, bool master) {
  paintCached(g, S::stripPanel, bounds, {}, selected ? token(Tok::accent).brighter(.15f) : juce::Colour());
  paintStyle(g, S::stripTop, s.top.toFloat());
  paintStyle(g, master ? S::masterBar : S::colourBar, s.a.bar.toFloat(), master ? juce::Colour() : channel);
  juce::ignoreUnused(master);
}
inline void paintPanLabels(juce::Graphics& g, const StripGeometry& s) {
  if (s.panL.isEmpty()) return;
  drawText(g, "L", T::panLabel, s.panL.toFloat());
  drawText(g, "R", T::panLabel, s.panR.toFloat());
}

// ---------------------------------------------------------------- meters

inline int litFor(float peak) {
  const float safe = std::isfinite(peak) ? peak : 0.f;
  const float n = juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(safe, -60.f) + 60.f) / 60.f);
  return (int)std::ceil(n * (float)L::meterRule::segments);
}
inline juce::Rectangle<float> segmentRect(juce::Rectangle<int> trough, int k) {
  const float y = (float)trough.getBottom() - L::meterRule::bottomInset - L::meterRule::segmentHeight - (float)k * L::meterRule::segmentPitch;
  return {(float)trough.getX() + L::meterRule::segmentInsetX, y, L::meterRule::segmentWidth, L::meterRule::segmentHeight};
}
// One column: lit and unlit columns are rendered once (per height and theme) and copied, the lit one clipped to the level.
inline void paintMeterColumn(juce::Graphics& g, juce::Rectangle<int> trough, int lit, bool clip) {
  if (trough.isEmpty() || !g.getClipBounds().intersects(trough.expanded(2))) return;
  const float sc = pulse::chrome::scaleOf(g);
  auto column = [&](bool on) -> pulse::chrome::Cache::Entry& {
    const pulse::chrome::Cache::Key key{kMeterColumn, (std::uint32_t)themeSerial(), on ? 1u : 0u, 0u, trough.getWidth(), trough.getHeight(), (int)(sc * 100)};
    const int m = 2;
    return pulse::chrome::cache().get(key, (int)std::ceil((trough.getWidth() + 2 * m) * sc), (int)std::ceil((trough.getHeight() + 2 * m) * sc), [&](juce::Graphics& ig) {
      ig.addTransform(juce::AffineTransform::scale(sc));
      const juce::Rectangle<int> t(m, m, trough.getWidth(), trough.getHeight());
      paintStyle(ig, S::meterTrough, t.toFloat());
      for (int k = 0; k < L::meterRule::segments; ++k) paintStyle(ig, on ? S::meterLit[k] : S::meterOff, segmentRect(t, k));
    });
  };
  const auto place = juce::AffineTransform::scale(1.f / sc).translated((float)(trough.getX() - 2), (float)(trough.getY() - 2));
  // Each part of the column is drawn once (unlit above, lit below): stacking the two would lighten the gaps.
  const auto area = trough.expanded(2);
  if (lit <= 0) g.drawImageTransformed(column(false).image, place);
  else {
    const auto topOf = segmentRect(trough, std::min(lit, L::meterRule::segments) - 1).getY();
    const int top = (int)std::floor(topOf);   // the row holding the segment's top edge, not the gap row above it
    { juce::Graphics::ScopedSaveState keep(g); if (g.reduceClipRegion(area.withBottom(top))) g.drawImageTransformed(column(false).image, place); }
    { juce::Graphics::ScopedSaveState keep(g); if (g.reduceClipRegion(area.withTop(top))) g.drawImageTransformed(column(true).image, place); }
  }
  if (clip) { g.setColour(token(Tok::red)); g.fillRect(segmentRect(trough, L::meterRule::segments - 1)); }   // clip latch: top segment red until clicked
}
inline void paintMeters(juce::Graphics& g, const StripGeometry& s, float left, float right, bool clip) {
  paintMeterColumn(g, s.meterL, litFor(left), clip);
  paintMeterColumn(g, s.meterR, litFor(right), clip);
}
// Everything paintMeters shows; equal values draw identical pixels.
inline void signMeters(pulse::DisplaySignature& sig, const StripGeometry& s, float left, float right, bool clip) {
  sig.integer(s.meterL.getHeight()).integer(litFor(left)).integer(litFor(right)).flag(clip);
}

// ---------------------------------------------------------------- controls (called from ConsoleLook for "pulseFigma")

// Fader position law taken from the caps of Figma 4:60 (owner 2026-12-18: caps exactly where Figma draws them).
// Monotone cubic (PCHIP) through one knot per design cap: dB -> share of the travel from the bottom (cap centre at
// fader.y + (1 - share) * fader.h). Figma draws -5.2 and -5.8 dB (Snare, Pastor) at the same height, and -6.0 and
// -6.1 (Kick, Lead) too; a fader must rise with its value, so those pairs are split by 0.4 and 0.05 px.
// tools/design-bridge/fader-law.py derives the knots from the snapshot. Only the cap position changes: the slider
// value, and so the engine gain, stays in dB.
namespace faderLaw {
inline constexpr int n = 15;
inline constexpr double db[n] = {-60.0, -12.0, -9.6, -9.4, -8.8, -8.1, -7.3, -6.5, -6.1, -6.0, -5.8, -5.2, -4.2, -4.0, 3.52};
inline constexpr double share[n] = {0.0, 0.35111, 0.38222, 0.39111, 0.44, 0.49778, 0.54222, 0.55556, 0.56867, 0.56911, 0.6293, 0.6329, 0.72444, 0.73778, 1.0};
inline double slopeAt(int i) {
  auto d = [](int k) { return (share[k + 1] - share[k]) / (db[k + 1] - db[k]); };
  if (i == 0) return d(0);
  if (i == n - 1) return d(n - 2);
  const double a = d(i - 1), b = d(i), h0 = db[i] - db[i - 1], h1 = db[i + 1] - db[i];
  if (a * b <= 0.0) return 0.0;
  const double w1 = 2.0 * h1 + h0, w2 = h1 + 2.0 * h0;
  return (w1 + w2) / (w1 / a + w2 / b);
}
inline double toShare(double v) {
  if (v <= db[0]) return 0.0;
  if (v >= db[n - 1]) return 1.0;
  int i = 0; while (i < n - 2 && v > db[i + 1]) ++i;
  const double h = db[i + 1] - db[i], t = (v - db[i]) / h, t2 = t * t, t3 = t2 * t;
  return (2 * t3 - 3 * t2 + 1) * share[i] + (t3 - 2 * t2 + t) * h * slopeAt(i) + (-2 * t3 + 3 * t2) * share[i + 1] + (t3 - t2) * h * slopeAt(i + 1);
}
inline double fromShare(double p) {   // inverse by bisection (toShare is strictly increasing)
  double lo = db[0], hi = db[n - 1];
  for (int k = 0; k < 48; ++k) { const double mid = .5 * (lo + hi); (toShare(mid) < p ? lo : hi) = mid; }
  return .5 * (lo + hi);
}
} // namespace faderLaw
// Gives a dB fader the Figma position law over its own range (idempotent). Channel and bus faders use the law as it
// is (their range is -60 .. +3.52 dB, the knots' range). The Master fader stops at 0 dB, so its law is the same curve
// pinned to the Master's own design cap: anchorDb at anchorShare (Figma 4:1023, -4.2 dB), bottom at 0, top at 1.
inline void applyFaderLaw(juce::Slider& s, double anchorDb = std::numeric_limits<double>::quiet_NaN(), double anchorShare = 0.0) {
  const double lo = s.getMinimum(), hi = s.getMaximum(), step = s.getInterval();
  const juce::String key = juce::String(lo) + "/" + juce::String(hi) + "/" + juce::String(step) + "/" + juce::String(anchorDb) + "/" + juce::String(anchorShare);
  if (s.getProperties()["pulseFigmaLaw"].toString() == key) return;
  const double tl = faderLaw::toShare(lo), th = faderLaw::toShare(hi);
  if (!(th > tl)) return;
  const bool pinned = std::isfinite(anchorDb) && anchorDb > lo && anchorDb < hi && anchorShare > 0.0 && anchorShare < 1.0;
  const double ta = pinned ? faderLaw::toShare(anchorDb) : 0.0;
  auto to01 = [=](double v) {
    const double t = faderLaw::toShare(juce::jlimit(lo, hi, v));
    if (!pinned) return (t - tl) / (th - tl);
    return t <= ta ? anchorShare * (t - tl) / (ta - tl) : anchorShare + (1.0 - anchorShare) * (t - ta) / (th - ta);
  };
  auto from01 = [=](double p) {
    p = juce::jlimit(0.0, 1.0, p);
    const double t = !pinned ? tl + p * (th - tl)
                   : p <= anchorShare ? tl + p / anchorShare * (ta - tl) : ta + (p - anchorShare) / (1.0 - anchorShare) * (th - ta);
    return juce::jlimit(lo, hi, faderLaw::fromShare(t));
  };
  juce::NormalisableRange<double> r(lo, hi,
      [from01](double, double, double p) { return from01(p); },
      [to01](double, double, double v) { return juce::jlimit(0.0, 1.0, to01(v)); },
      [lo, hi, step](double, double, double v) { v = juce::jlimit(lo, hi, v); return step > 0.0 ? lo + step * std::round((v - lo) / step) : v; });
  r.interval = step;
  const double keep = s.getValue();
  s.setNormalisableRange(r);
  s.setValue(keep, juce::dontSendNotification);
  s.getProperties().set("pulseFigmaLaw", key);
}
// The Master's design cap (Figma 4:1023 over fader 4:1014, readout 4:1072 "-4.2 dB").
inline constexpr double masterCapDb = -4.2;
inline double masterCapShare() { return 1.0 - ((double)L::master::faderCap.y + L::master::faderCap.h * .5 - L::master::fader.y) / L::master::fader.h; }
inline constexpr int faderThumbRadius() { return (int)(L::strip::faderCap.h * .5f); }

// Fader: (x, y, w, h) is the travel the slider maps its value over (the component minus the cap's half height above
// and below); `pos` is the cap centre the slider computed from the engine value.
inline void paintFader(juce::Graphics& g, int x, int y, int w, int h, float pos, bool focused) {
  const float span = faderSpanRight() - L::strip::fader.x;
  const float kx = (float)w / span;
  const auto slot = juce::Rectangle<float>((float)x + L::strip::faderSlot.x * kx, (float)y, L::strip::faderSlot.w, (float)h);
  paintCached(g, S::faderSlot, slot.toNearestInt());
  g.setColour(resolve(S::faderTick.fills[0]));
  for (int i = 0; i < L::faderRule::ticks; ++i)
    g.fillRect(juce::Rectangle<float>((float)x + L::faderRule::tickX * kx, (float)y + L::faderRule::tickY[i] * (float)h / L::strip::fader.h, L::faderRule::tickWidth * kx, 1.f));
  const float cw = L::strip::faderCap.w, ch = L::strip::faderCap.h;
  const float capX = slot.getCentreX() - cw * .5f, capY = pos - ch * .5f;
  // The cap and its centre line are one cached image, placed on whole physical pixels.
  const float sc = pulse::chrome::scaleOf(g);
  const pulse::chrome::Cache::Key key{kStack, (std::uint32_t)themeSerial(), 1u, 0u, (int)cw, (int)ch, (int)(sc * 100)};
  const int m = bleedOf(S::faderCap);
  auto& e = pulse::chrome::cache().get(key, (int)std::ceil((cw + 2 * m) * sc), (int)std::ceil((ch + 2 * m) * sc), [&](juce::Graphics& ig) {
    ig.addTransform(juce::AffineTransform::scale(sc));
    const juce::Rectangle<float> c((float)m, (float)m, cw, ch);
    paintStyle(ig, S::faderCap, c);
    paintStyle(ig, S::faderCapLine, L::strip::faderCapLine.f(c.getX(), c.getY()));
  });
  const float px = std::round((capX - (float)m) * sc) / sc, py = std::round((capY - (float)m) * sc) / sc;
  g.drawImageTransformed(e.image, juce::AffineTransform::scale(1.f / sc).translated(px, py));
  if (focused) { g.setColour(token(Tok::accent)); g.drawRoundedRectangle(juce::Rectangle<float>(capX, capY, cw, ch).expanded(2.f), 6.f, 1.2f); }
}

// Pan knob: cached machined body, pointer drawn live at the slider's angle (0 = centre, as drawn in the design).
inline void paintKnob(juce::Graphics& g, juce::Rectangle<float> area, float angle, bool focused, bool enabled) {
  const float d = std::min(L::strip::pan.w, std::min(area.getWidth(), area.getHeight()) - 12.f);
  if (d < 8.f) return;
  const auto body = juce::Rectangle<float>(d, d).withCentre(area.getCentre());
  if (onWholePixels(body)) paintCached(g, S::knobBody, body.toNearestInt());
  else paintStyle(g, S::knobBody, body, resolve(S::knobBody.fills[0]), resolve(S::knobBody.stroke));
  const float k = d / L::strip::pan.w;
  const auto& p = L::strip::panPointer;
  juce::Path ptr;
  ptr.addRoundedRectangle(body.getX() + p.x * k, body.getY() + p.y * k, p.w * k, p.h * k, S::knobPointer.radius * k);
  g.setColour(resolve(S::knobPointer.fills[0]).withMultipliedAlpha(enabled ? 1.f : .45f));
  g.fillPath(ptr, juce::AffineTransform::rotation(angle, body.getCentreX(), body.getCentreY()));
  if (focused) { g.setColour(token(Tok::accent)); g.drawEllipse(body.expanded(2.f), 1.2f); }
}

// M / S / R: off, lit solo (amber), lit record (red), lit mute (light neutral, dark label).
inline void paintStripButton(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool over, bool down, bool focused) {
  const Style& s = on && text == "S" ? S::stripButtonSolo : on && text == "R" ? S::stripButtonArm : S::stripButton;
  juce::Colour fill = on && text != "S" && text != "R" ? resolve(S::checkboxOn.fills[0].c) : resolve(s.fills[0]);
  if (over || down) fill = fill.brighter(down ? .12f : .07f);
  if (onWholePixels(r)) paintCached(g, s, r.toNearestInt(), fill);
  else paintStyle(g, s, r, fill, resolve(s.stroke));   // half-pixel Figma box: drawn in place (a cached image would be resampled)
  if (focused) { g.setColour(token(Tok::accent)); g.drawRoundedRectangle(r.reduced(.5f), s.radius, 1.2f); }
}
inline void paintStripButtonText(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool enabled) {
  const bool dark = on && text != "R";
  auto colour = dark ? resolve(T::buttonLabelSolo.c) : resolve(T::buttonLabel.c);
  drawText(g, text, T::buttonLabel, r, colour.withMultipliedAlpha(enabled ? 1.f : .4f));
}

// ---------------------------------------------------------------- header

inline bool headerFits(int width) { return width >= 1400; }
// Header boxes for a window `width` wide: left items keep their x, the transport cluster keeps its offset from the
// centre, the right cluster its distance from the right edge (bridge-map.json anchors).
struct HeaderGeometry { juce::Rectangle<int> logo, brand, project, stop, play, record, timecode, tempo, sections, gear, minimize, maximize, close; int separators[3]{}; };
inline HeaderGeometry headerLayout(int width) {
  namespace A = L::headerAnchor;
  const float cx = (float)width * .5f, right = (float)width;
  auto at = [](float x, const Box& b) { return juce::Rectangle<float>(x, b.y, b.w, b.h).toNearestInt(); };
  // Icon buttons are at least 40 x 40 around the design icon (hit target); the icon itself is drawn at design size.
  auto hit = [](juce::Rectangle<int> r) { return r.withSizeKeepingCentre(std::max(40, r.getWidth()), std::max(40, r.getHeight())); };
  HeaderGeometry h;
  h.logo = hit(at(A::logo_left, L::header::logo));
  h.brand = at(A::brand_left, L::header::brand);
  h.project = at(A::project_left, L::header::project).withRight(at(A::projectChevron_left, L::header::projectChevron).getRight()).withY(7).withHeight(40);
  h.stop = hit(at(cx + A::stop_centre, L::header::stop));
  h.play = hit(at(cx + A::play_centre, L::header::play));
  h.record = hit(at(cx + A::record_centre, L::header::record));
  h.timecode = at(cx + A::timecode_centre, L::header::timecode);
  h.tempo = at(cx + A::tempo_centre, L::header::tempo).withRight(at(cx + A::tempoChevron_centre, L::header::tempoChevron).getRight()).withY(7).withHeight(40);
  h.sections = at(right - A::sections_right, L::header::sections);
  h.gear = hit(at(right - A::gear_right, L::header::gear));
  // Window controls (Figma 8:1070-8:1073): drawn in the header; the main window reports them to the OS as its
  // minimise / maximise / close areas, so snapping and the maximise flyout keep working.
  h.minimize = at(right - A::minimize_right, L::header::minimize);
  h.maximize = at(right - A::maximize_right, L::header::maximize);
  h.close = at(right - A::close_right, L::header::close);
  h.separators[0] = (int)A::separatorBrand_left;
  h.separators[1] = (int)std::lround(cx + A::separatorTransport_centre);
  h.separators[2] = (int)std::lround(cx + A::separatorTempo_centre);
  return h;
}
// Figma 8:1070-8:1073. Also drawn by the narrower (fallback) header, because the main window has no OS title bar.
inline void paintWindowControls(juce::Graphics& g, const HeaderGeometry& h) {
  if (!h.minimize.isEmpty()) drawText(g, juce::String::fromUTF8("\xe2\x80\x93"), T::windowMinimize, h.minimize.toFloat());
  if (!h.maximize.isEmpty()) figma::icon::maximize(g, h.maximize.toFloat(), resolve(figma::icon::maximize_ink));
  if (!h.close.isEmpty()) figma::icon::close(g, h.close.toFloat(), resolve(figma::icon::close_ink));
}
inline void paintHeader(juce::Graphics& g, juce::Rectangle<int> b, const HeaderGeometry& h, const std::array<int, 4>& dividers) {
  paintStyle(g, S::headerBar, b.toFloat());
  paintStyle(g, S::headerRule, juce::Rectangle<float>(0.f, (float)b.getBottom() - 1.f, (float)b.getWidth(), 1.f));
  for (int x : dividers)
    if (x >= 0) paintStyle(g, S::separator, juce::Rectangle<float>((float)x, L::header::separatorBrand.y, 1.f, L::header::separatorBrand.h));
  if (!h.brand.isEmpty()) drawText(g, "Pulse Studio", T::brand, h.brand.toFloat());
  paintWindowControls(g, h);
}
// Hit areas of the header window controls: the full header height, centred on each glyph.
inline juce::Rectangle<int> windowControlArea(juce::Rectangle<int> glyph, int headerHeight) { return glyph.isEmpty() ? glyph : juce::Rectangle<int>(glyph.getCentreX() - 22, 0, 44, headerHeight); }
inline juce::Colour iconInk(bool hover, bool on) { return on ? token(Tok::text) : resolve(figma::icon::logo_ink).brighter(hover ? .15f : 0.f); }

// ---------------------------------------------------------------- navigation rail

inline juce::Rectangle<int> railCell(int i) {   // selection highlight box of icon i (rail coordinates)
  const auto& sel = L::rail::selected;   // relative to the mixer icon (index 4)
  const float y = L::railRule::firstIconY + (float)i * L::railRule::iconPitch + sel.y;
  return juce::Rectangle<float>(L::railRule::iconX + sel.x, y, sel.w, sel.h).toNearestInt();
}
inline void paintRail(juce::Graphics& g, juce::Rectangle<int> b) {
  paintStyle(g, S::railBar, b.toFloat());
  paintStyle(g, S::railRule, juce::Rectangle<float>((float)b.getRight() - 1.f, (float)b.getY(), 1.f, (float)b.getHeight()));
}
inline void paintRailIcon(juce::Graphics& g, int kind, juce::Rectangle<float> cell, bool on, bool hover, bool down, bool focused) {
  if (on || hover || down) paintStyle(g, S::railSelected, cell, on ? juce::Colour() : resolve(S::railSelected.fills[0]).withMultipliedAlpha(.5f));
  if (focused) { g.setColour(token(Tok::accent)); g.drawRoundedRectangle(cell.reduced(1.f), S::railSelected.radius, 1.2f); }
  const auto icon = juce::Rectangle<float>(L::railRule::iconSize, L::railRule::iconSize).withCentre(cell.getCentre());
  // Figma draws the selected icon in the same ink as the others; the selected box (4:105) alone marks it.
  const auto ink = resolve(figma::icon::home_ink).brighter(hover && !on ? .15f : 0.f);
  const auto knobFill = on ? resolve(S::railSelected.fills[0]) : token(Tok::toolbar);
  switch (kind) {
    case 0: figma::icon::home(g, icon, ink); break;
    case 1: figma::icon::waveform(g, icon, ink); break;
    case 2: figma::icon::music(g, icon, ink); break;
    case 3: figma::icon::grid(g, icon, ink); break;
    case 4: figma::icon::mixer(g, icon, ink, knobFill); break;
    case 5: figma::icon::bars(g, icon, ink); break;
    default: figma::icon::folder(g, icon, ink); break;
  }
}

// ---------------------------------------------------------------- Sections menu

inline constexpr int menuWidth() { return (int)L::sections::menu.w; }
inline constexpr int menuHeading() { return (int)L::menuRule::firstRowY; }
inline constexpr int menuRow() { return (int)L::menuRule::rowPitch; }
inline void paintMenuPanel(juce::Graphics& g, juce::Rectangle<int> r) { paintCached(g, S::menuPanel, r); }
inline void paintMenuHeading(juce::Graphics& g, const juce::String& heading, int width) {
  drawText(g, heading, T::menuHeading, L::sections::heading.f());
  paintStyle(g, S::menuDivider, juce::Rectangle<float>(0.f, L::sections::divider.y, (float)width, 1.f));
}
// A check row: Figma check box (unchecked / checked with the original check vector) and the label.
inline void paintMenuRow(juce::Graphics& g, juce::Rectangle<int> row, const juce::String& label, bool check, bool on, bool hover, bool down, bool focused) {
  if (hover || down || focused) { g.setColour(token(Tok::selection).withAlpha(down ? .9f : .6f)); g.fillRoundedRectangle(row.toFloat().reduced(6.f, 1.f), 5.f); }
  const auto& lab = L::sections::firstLabel;
  if (check) {
    const auto box = L::sections::checkbox.f((float)row.getX() + lab.x, (float)row.getY());
    paintStyle(g, on ? S::checkboxOn : S::checkboxOff, box);
    if (on) figma::icon::check(g, L::sections::check.f(box.getX(), box.getY()), resolve(figma::icon::check_ink));
  }
  const auto text = juce::Rectangle<float>((float)row.getX() + lab.x, (float)row.getY(), lab.w, (float)row.getHeight());
  drawText(g, label, T::menuRow, text, check ? juce::Colour() : token(Tok::muted));
}

} // namespace pulse::bridge
