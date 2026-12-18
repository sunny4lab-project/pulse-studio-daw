#pragma once
// Pulse Design Bridge runtime renderer (hand-maintained). Draws the generated Figma specs (Source/UI/Generated) with
// plain JUCE calls: solid and linear-gradient fills, inside / centre / outside strokes, drop and inner shadows, the
// original Figma vector icons and Inter text at Figma sizes. Static chrome is rendered once into the shared chrome
// cache (pulse::chrome, physical-pixel scale) and copied on later repaints; values that move (fader cap, knob pointer,
// meter levels, text) are drawn by the caller on top. Message thread only; nothing here runs on the audio thread.
#include "BridgeTypes.h"
#include "../AppFonts.h"
#include "../Appearance.h"
#include "../ChromeCache.h"
#include <cmath>

namespace pulse::bridge {

// ---------------------------------------------------------------- themes

// Set by FigmaTheme.h (generated themes). Index 0 is Graphite.
struct ThemeTable { const Theme* const* themes = nullptr; int count = 0; const Themed* themed = nullptr; int themedCount = 0; };
inline ThemeTable& themeTable() { static ThemeTable t; return t; }

// Off switch for A/B comparison and benchmarks (--design-bridge off). When off, callers draw their earlier approved chrome.
inline bool& enabledFlag() { static bool on = true; return on; }
inline bool enabled() { return enabledFlag(); }

// The token values in use: the generated Figma theme that matches the app's active appearance (Graphite when the app
// has not activated one, as in tests), or a custom palette's colours mapped onto the tokens.
struct ActiveTokens {
  std::uint32_t argb[tokenCount]{};
  juce::uint32 key[5]{};   // what the values were computed from
  int serial = 0;          // changes whenever the values change (part of cache keys)
  int themeIndex = -1;     // the named theme in use (index in ThemeTable), or -1 for a user palette
};
inline ActiveTokens& activeTokens() {
  static ActiveTokens t;
  const auto& s = pulse::look::state();
  const auto& p = s.active;
  const juce::uint32 key[5] = {s.legacy ? 1u : 0u, (juce::uint32)p.name.hashCode(), p.background.getARGB(), p.text.getARGB(), p.accent.getARGB()};
  if (t.serial != 0 && std::equal(std::begin(key), std::end(key), std::begin(t.key))) return t;
  std::copy(std::begin(key), std::end(key), std::begin(t.key));
  ++t.serial;
  const auto& table = themeTable();
  const Theme* theme = table.count > 0 ? table.themes[0] : nullptr;
  bool custom = !s.legacy;
  t.themeIndex = s.legacy && table.count > 0 ? 0 : -1;
  if (!s.legacy)
    for (int i = 0; i < table.count; ++i)
      if (p.name == table.themes[i]->name) { theme = table.themes[i]; custom = false; t.themeIndex = i; }
  if (theme != nullptr) std::copy(std::begin(theme->argb), std::end(theme->argb), std::begin(t.argb));
  if (custom) {   // a user palette: its own surfaces and text, the design's status colours
    auto set = [&](Tok k, juce::Colour c) { t.argb[(int)k] = c.getARGB(); };
    set(Tok::background, p.background); set(Tok::toolbar, p.toolbar); set(Tok::surface, p.panel);
    set(Tok::surfaceTop, p.panel.interpolatedWith(p.text, .04f)); set(Tok::border, p.border); set(Tok::text, p.text);
    set(Tok::muted, p.muted); set(Tok::track, p.background.interpolatedWith(juce::Colours::black, .35f)); set(Tok::control, p.knob);
    set(Tok::accent, p.accent); set(Tok::selection, p.selection); set(Tok::meterOff, p.background.interpolatedWith(p.panel, .5f));
  }
  return t;
}
inline juce::Colour token(Tok k) { return juce::Colour(activeTokens().argb[(int)k]); }
inline int themeSerial() { return activeTokens().serial; }

inline juce::Colour resolve(const Col& c) {
  if (c.themed >= 0) {
    const auto& t = activeTokens();
    const auto& table = themeTable();
    if (t.themeIndex >= 0 && t.themeIndex < 3 && c.themed < table.themedCount) return juce::Colour(table.themed[c.themed].argb[t.themeIndex]);
  }
  if (c.tok < 0) return juce::Colour(c.argb);
  auto a = juce::Colour(activeTokens().argb[c.tok]);
  if (c.mixTok >= 0) a = a.interpolatedWith(juce::Colour(activeTokens().argb[c.mixTok]), c.mix);
  return a.withMultipliedAlpha(c.alpha);
}
inline juce::Colour resolve(const Paint& p) { return resolve(p.c).withMultipliedAlpha(p.opacity); }

// ---------------------------------------------------------------- text

// Figma px -> JUCE font height (ascent + descent): set by the generated tokens (Inter: 1.21).
inline float& emToHeightRef() { static float f = 1.21f; return f; }
inline juce::Font font(const Text& t, float scale = 1.f) {
  return juce::Font(juce::FontOptions(pulse::fonts::sans(t.semibold)).withHeight(t.px * emToHeightRef() * scale));
}
inline juce::Justification justification(const Text& t) {
  return t.align == alignCentre ? juce::Justification::centred : t.align == alignRight ? juce::Justification::centredRight : juce::Justification::centredLeft;
}
// Labels drawn like drawText (ConsoleLook::drawLabel): set on the bridged strip, Master and header labels.
inline void markText(juce::Component& c, bool on) { if (on) c.getProperties().set("pulseFigmaText", true); else c.getProperties().remove("pulseFigmaText"); }
// Outline-filled text in an unrounded box (see drawText).
inline void fillText(juce::Graphics& g, const juce::String& s, const juce::Font& f, juce::Rectangle<float> box, juce::Justification j, float minScale = .8f) {
  juce::GlyphArrangement ga;
  ga.addFittedText(f, s, box.getX(), box.getY(), box.getWidth(), box.getHeight(), j, 1, minScale);
  if (ga.getNumGlyphs() == 0) return;
  // Figma rounds the baseline to a whole design pixel below the top of the text box (its glyph outlines confirm it for
  // every Main Mixer text style).
  const float base = ga.getGlyph(0).getBaselineY() - box.getY();
  juce::Path p; ga.createPath(p);
  g.fillPath(p, juce::AffineTransform::translation(0.f, std::round(base) - base));
}
// Text in its Figma box (vertically centred, as every text layer in the design is), fitted on one line.
inline void drawText(juce::Graphics& g, const juce::String& s, const Text& t, juce::Rectangle<float> box, juce::Colour colour = {}, float scale = 1.f) {
  g.setColour(colour.isTransparent() ? resolve(t.c) : colour);
  // Figma places text on fractional positions: lay the glyphs out in the unrounded box and fill their outlines (exact
  // area coverage at the fractional position), instead of the glyph cache's whole-pixel placement.
  fillText(g, s, font(t, scale), box, justification(t));
}

// ---------------------------------------------------------------- shapes

inline juce::Path shapeOf(const Style& s, juce::Rectangle<float> r, float inset = 0.f) {
  juce::Path p;
  auto b = r.reduced(inset);
  if (b.getWidth() <= 0 || b.getHeight() <= 0) return p;
  if (s.ellipse) p.addEllipse(b);
  else if (s.radius - inset > 0.01f) p.addRoundedRectangle(b, std::min(s.radius - inset, std::min(b.getWidth(), b.getHeight()) * .5f));
  else p.addRectangle(b);
  return p;
}

inline juce::FillType fillOf(const Paint& p, juce::Rectangle<float> r) {
  if (p.kind == paintLinear && p.n >= 2) {
    juce::ColourGradient grad(resolve(p.s[0].c).withMultipliedAlpha(p.opacity), r.getX() + p.x0 * r.getWidth(), r.getY() + p.y0 * r.getHeight(),
                              resolve(p.s[p.n - 1].c).withMultipliedAlpha(p.opacity), r.getX() + p.x1 * r.getWidth(), r.getY() + p.y1 * r.getHeight(), false);
    // JUCE keeps the first and last colours at 0 and 1; Figma stops inside that range are added in order.
    for (int i = 0; i < p.n; ++i) {
      const double at = juce::jlimit(0.0, 1.0, (double)p.s[i].pos);
      if ((i == 0 && at <= 0.0) || (i == p.n - 1 && at >= 1.0)) continue;
      grad.addColour(at, resolve(p.s[i].c).withMultipliedAlpha(p.opacity));
    }
    return juce::FillType(grad);
  }
  return juce::FillType(resolve(p));
}

// Figma blur radius -> JUCE shadow radius (JUCE's radius is the blur's reach; Figma's is close to it for small shadows).
inline int shadowRadius(float figmaRadius) { return std::max(1, juce::roundToInt(figmaRadius)); }

inline void dropShadow(juce::Graphics& g, const Effect& e, const juce::Path& shape) {
  // JUCE shadows take whole-pixel offsets; sub-pixel offsets are applied by moving the path.
  const auto ix = (int)std::floor(e.dx), iy = (int)std::floor(e.dy);
  juce::Path p(shape);
  p.applyTransform(juce::AffineTransform::translation(e.dx - (float)ix, e.dy - (float)iy));
  juce::DropShadow(juce::Colour(e.argb), shadowRadius(e.radius), {ix, iy}).drawForPath(g, p);
}

inline void innerShadow(juce::Graphics& g, const Effect& e, const juce::Path& shape) {
  const auto b = shape.getBounds().expanded(e.radius * 2.f + std::abs(e.dx) + std::abs(e.dy) + 4.f);
  juce::Path outside;
  outside.addRectangle(b);
  outside.addPath(shape);
  outside.setUsingNonZeroWinding(false);
  juce::Graphics::ScopedSaveState keep(g);
  g.reduceClipRegion(shape);
  dropShadow(g, e, outside);
}

// One Figma node: drop shadows, fills, inner shadows, stroke. `fill` replaces the first fill's colour (channel colours,
// lit button colours); `stroke` replaces the stroke colour.
inline void paintStyle(juce::Graphics& g, const Style& s, juce::Rectangle<float> r, juce::Colour fill = {}, juce::Colour stroke = {}) {
  const auto shape = shapeOf(s, r);
  for (int i = 0; i < s.nEffects; ++i)
    if (s.fx[i].kind == fxDrop) dropShadow(g, s.fx[i], shape);
  for (int i = 0; i < s.nFills; ++i) {
    if (i == 0 && !fill.isTransparent()) g.setColour(fill);
    else g.setFillType(fillOf(s.fills[i], r));
    g.fillPath(shape);
  }
  for (int i = 0; i < s.nEffects; ++i)
    if (s.fx[i].kind == fxInner) innerShadow(g, s.fx[i], shape);
  if (s.hasStroke && s.strokeWeight > 0.f) {
    const float w = s.strokeWeight;
    const float inset = s.strokeAlign == strokeInside ? w * .5f : s.strokeAlign == strokeOutside ? -w * .5f : 0.f;
    const auto line = shapeOf(s, r, inset);
    if (!stroke.isTransparent()) g.setColour(stroke);
    else g.setFillType(fillOf(s.stroke, r));
    g.strokePath(line, juce::PathStrokeType(w));
  }
}

// How far a style draws outside its box (shadows), so cached images keep the whole shadow.
inline int bleedOf(const Style& s) {
  float m = 0.f;
  for (int i = 0; i < s.nEffects; ++i)
    if (s.fx[i].kind == fxDrop) m = std::max(m, s.fx[i].radius + std::max(std::abs(s.fx[i].dx), std::abs(s.fx[i].dy)) + s.fx[i].spread);
  if (s.hasStroke && s.strokeAlign != strokeInside) m = std::max(m, s.strokeWeight);
  return (int)std::ceil(m) + 1;
}

// Cache kinds of the bridge (pulse::chrome kinds stay below 100).
enum CacheKind { kStyle = 200, kMeterColumn = 202, kStack = 203 };   // legacy chrome uses 1-6 and 101 (kPanel3 + 100)

// A style drawn into an integer box through the chrome cache: rendered once per style, size, colours, theme and
// display scale, then copied. `id` tells different styles apart (use the address of the generated Style).
inline void paintCached(juce::Graphics& g, const Style& s, juce::Rectangle<int> r, juce::Colour fill = {}, juce::Colour stroke = {}) {
  if (r.isEmpty() || !g.getClipBounds().intersects(r.expanded(bleedOf(s)))) return;
  const float sc = pulse::chrome::scaleOf(g);
  const int m = bleedOf(s);
  const auto id = (std::uint32_t)(reinterpret_cast<std::uintptr_t>(&s) & 0xffffffffu);
  // Flat-filled panels (strip, Master, Inspector, menu): one small nine-slice template fits every size, so the cache
  // holds a few kilobytes per style instead of a whole panel image per size and scale.
  const bool flat = !s.ellipse && s.nFills <= 1 && (s.nFills == 0 || s.fills[0].kind == paintSolid);
  const int cap = m + (int)std::ceil(s.radius) + 4;
  if (flat && r.getWidth() + 2 * m > 2 * cap + 8 && r.getHeight() + 2 * m > 2 * cap + 8) {
    const pulse::chrome::Cache::Key nineKey{kStyle, id ^ (std::uint32_t)themeSerial() * 2654435761u, fill.getARGB(), stroke.getARGB(), -cap, 0, 0};
    pulse::chrome::nine(g, r.expanded(m), nineKey, cap, [&](juce::Graphics& ig, juce::Rectangle<float> b) { paintStyle(ig, s, b.reduced((float)m), fill, stroke); });
    return;
  }
  pulse::chrome::Cache::Key key{kStyle, id ^ (std::uint32_t)themeSerial() * 2654435761u, fill.getARGB(), stroke.getARGB(), r.getWidth(), r.getHeight(), (int)(sc * 100)};
  const int w = r.getWidth() + 2 * m, h = r.getHeight() + 2 * m;
  auto& e = pulse::chrome::cache().get(key, (int)std::ceil(w * sc), (int)std::ceil(h * sc), [&](juce::Graphics& ig) {
    ig.addTransform(juce::AffineTransform::scale(sc));
    paintStyle(ig, s, juce::Rectangle<float>((float)m, (float)m, (float)r.getWidth(), (float)r.getHeight()), fill, stroke);
  });
  g.drawImageTransformed(e.image, juce::AffineTransform::scale(1.f / sc).translated((float)(r.getX() - m), (float)(r.getY() - m)));
}

// ---------------------------------------------------------------- icons

// Fits a w x h design icon into r (uniform scale, centred), as the Figma frame would be scaled.
inline juce::AffineTransform fitTransform(float w, float h, juce::Rectangle<float> r) {
  const float k = std::min(r.getWidth() / std::max(1.f, w), r.getHeight() / std::max(1.f, h));
  return juce::AffineTransform::scale(k).translated(r.getCentreX() - w * k * .5f, r.getCentreY() - h * k * .5f);
}
inline float scaleOfTransform(const juce::AffineTransform& t) { return std::sqrt(std::abs(t.getDeterminant())); }
inline void fillLayer(juce::Graphics& g, const juce::Path& p, const juce::AffineTransform& t, juce::Colour c) {
  g.setColour(c);
  g.fillPath(p, t);
}
// The stroke width scales with the icon (the path is transformed first so the stroke stays round).
inline void strokeLayer(juce::Graphics& g, const juce::Path& p, const juce::AffineTransform& t, float weight,
                        juce::PathStrokeType::JointStyle join, juce::PathStrokeType::EndCapStyle cap, juce::Colour c) {
  juce::Path q(p);
  q.applyTransform(t);
  g.setColour(c);
  g.strokePath(q, juce::PathStrokeType(weight * scaleOfTransform(t), join, cap));
}

} // namespace pulse::bridge
