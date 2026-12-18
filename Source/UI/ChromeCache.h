#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Appearance.h"
#include <cstdint>
#include <list>
#include <map>
#include <tuple>

// Cached 3D chrome for the "3D console" appearance.
//
// Bevels, gradients, drop shadows, recessed wells, knob bodies and fader caps are
// rendered once into small images and reused, so a repaint copies pixels instead
// of building gradients, shadows and anti-aliased paths again. Values that change
// at runtime (meter bars, fader/knob position, readouts) are still drawn live by
// the caller, on top of the cached chrome.
//
// Short panels with a vertical gradient are cached as three horizontal slices at their
// exact height (left cap, a middle section tiled 1:1 sideways, right cap),
// so the gradient is never stretched vertically and shows no banding. Tall panels
// (channel strips) shade only their top and bottom bevels, and they and other panels
// with a flat interior use nine slices that fit any size from one small image.
// Images are rendered at the screen's physical scale and the cache is bounded.
// Message thread only.
namespace pulse::chrome {

struct Cache {
 using Key = std::tuple<int, std::uint32_t, std::uint32_t, std::uint32_t, int, int, int>; // kind, colours x3, w, h, scale%
 static constexpr std::size_t maxEntries = 160;
 // Byte bound as well (design bridge: whole strip and panel images are larger than nine-slice templates).
 static constexpr std::size_t maxBytes = 24u << 20;
 // One rendered template plus its slices, each cut out once as a standalone image.
 // (Graphics::drawImage with a source rectangle allocates a sub-image on every call;
 // pre-cut slices are drawn without any allocation.)
 struct Entry {
  juce::Image image;
  std::vector<std::pair<juce::Rectangle<int>, juce::Image>> slices;
  std::size_t bytes = 0;
  std::list<Key>::iterator position;
 };
 std::map<Key, Entry> entries;
 std::list<Key> order; // most recently used first
 std::size_t bytes = 0;
 static std::size_t sizeOf(const juce::Image& i) { return (std::size_t)i.getWidth() * (std::size_t)i.getHeight() * 4; }
 template <typename Render> Entry& get(const Key& key, int w, int h, Render&& render) {
  if (auto it = entries.find(key); it != entries.end()) {
   order.splice(order.begin(), order, it->second.position);
   return it->second;
  }
  const std::size_t need = (std::size_t)std::max(1, w) * (std::size_t)std::max(1, h) * 4;
  while ((entries.size() >= maxEntries || bytes + need > maxBytes) && !order.empty()) {
   auto old = entries.find(order.back());
   bytes -= old->second.bytes;
   entries.erase(old); order.pop_back();
  }
  juce::Image image(juce::Image::ARGB, std::max(1, w), std::max(1, h), true);
  { juce::Graphics g(image); render(g); }
  order.push_front(key);
  auto& e = entries[key]; e.image = image; e.position = order.begin(); e.bytes = sizeOf(image); bytes += e.bytes;
  return e;
 }
 const juce::Image& slice(Entry& e, juce::Rectangle<int> src) {
  for (auto& [r, img] : e.slices) if (r == src) return img;
  // A view onto the template's pixels: created once, no pixel copy, no per-draw allocation.
  e.slices.emplace_back(src, e.image.getClippedImage(src.getIntersection(e.image.getBounds())));
  return e.slices.back().second;
 }
 void clear() { entries.clear(); order.clear(); bytes = 0; }
};
inline Cache& cache() { static Cache c; return c; }
// Bytes currently held by cached chrome, for diagnostics and tests.
inline std::size_t cachedBytes() { return cache().bytes; }

inline float scaleOf(juce::Graphics& g) {
 const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
 return juce::jlimit(1.f, 4.f, std::isfinite(s) ? s : 1.f);
}

enum Kind { kPanel3 = 1, kWell9, kCard9, kCardHeader3, kKnob, kFaderCap };

// Draws one slice of a cached template (rendered at `scale`) into an integer destination
// rectangle. Slices outside the area being repainted are skipped entirely.
inline void blit(juce::Graphics& g, Cache::Entry& e, float scale, juce::Rectangle<int> clip, int dx, int dy, int dw, int dh, float sx, float sy, float sw, float sh) {
 if (dw <= 0 || dh <= 0 || !clip.intersects(juce::Rectangle<int>(dx, dy, dw, dh))) return;
 const juce::Rectangle<int> src(juce::roundToInt(sx * scale), juce::roundToInt(sy * scale),
                                std::max(1, juce::roundToInt(sw * scale)), std::max(1, juce::roundToInt(sh * scale)));
 const auto& img = cache().slice(e, src);
 if (img.isNull()) return;
 g.drawImageTransformed(img, juce::AffineTransform::scale((float)dw / (float)img.getWidth(), (float)dh / (float)img.getHeight()).translated((float)dx, (float)dy));
}

// Length of the repeating middle section in cached templates. Middle sections are uniform
// along their length, so they are covered by 1:1 tiles (JUCE's fast untransformed image path)
// instead of being stretched (its much slower per-pixel transformed path).
inline constexpr int tileLength = 32;
// Height-keyed panels: longer tiles for short panels (title bands, buttons) so wide panels need
// few copies, shorter tiles for tall ones (strips) so the template stays small. Template area is
// bounded to about 1024 logical pixels plus its caps.
inline int panelTile(int height) { return juce::jlimit(16, 48, 1024 / std::max(1, height)); }

// Covers `dest` with 1:1 copies of the template region starting at (sx, sy), repeating every
// tw x th logical pixels. A shorter final tile uses a correspondingly shorter source region.
inline void tiled(juce::Graphics& g, Cache::Entry& e, float s, juce::Rectangle<int> clip, juce::Rectangle<int> dest, int sx, int sy, int tw, int th) {
 if (dest.isEmpty() || tw <= 0 || th <= 0 || !clip.intersects(dest)) return;
 for (int oy = 0; oy < dest.getHeight(); oy += th)
  for (int ox = 0; ox < dest.getWidth(); ox += tw) {
   const int w = std::min(tw, dest.getWidth() - ox), h = std::min(th, dest.getHeight() - oy);
   blit(g, e, s, clip, dest.getX() + ox, dest.getY() + oy, w, h, (float)sx, (float)sy, (float)w, (float)h);
  }
}

// Generic nine-slice for chrome whose interior is a flat colour. One small template fits any
// size: corners are copied, edges are tiled 1:1, and the interior is a plain colour fill.
template <typename Render>
inline void nine(juce::Graphics& g, juce::Rectangle<int> r, const Cache::Key& keyNoScale, int capX, int capY, Render&& render) {
 if (r.getWidth() < 2 || r.getHeight() < 2) return;
 const float s = scaleOf(g);
 auto key = keyNoScale; std::get<6>(key) = (int)(s * 100);
 const int tx = capX * 2 + tileLength, ty = capY * 2 + tileLength;
 const auto clip = g.getClipBounds();
 if (!clip.intersects(r)) return;
 auto& img = cache().get(key, (int)std::ceil(tx * s), (int)std::ceil(ty * s), [&](juce::Graphics& ig) {
  ig.addTransform(juce::AffineTransform::scale(s)); render(ig, juce::Rectangle<float>(0.f, 0.f, (float)tx, (float)ty));
 });
 const auto centre = img.image.getPixelAt(img.image.getWidth() / 2, img.image.getHeight() / 2);
 const int x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
 const int cx = std::min(capX, w / 2), cy = std::min(capY, h / 2);
 const int xs[3] = {x, x + cx, x + w - cx}, ws[3] = {cx, w - 2 * cx, cx};
 const int ys[3] = {y, y + cy, y + h - cy}, hs[3] = {cy, h - 2 * cy, cy};
 const int sxs[3] = {0, capX, tx - cx}, tws[3] = {cx, tileLength, cx}; // source origin and tile size per column
 const int sys[3] = {0, capY, ty - cy}, ths[3] = {cy, tileLength, cy}; // ... and per row
 for (int row = 0; row < 3; ++row)
  for (int col = 0; col < 3; ++col) {
   if (row == 1 && col == 1) {
    if (ws[1] > 0 && hs[1] > 0 && clip.intersects(juce::Rectangle<int>(xs[1], ys[1], ws[1], hs[1]))) { g.setColour(centre); g.fillRect(xs[1], ys[1], ws[1], hs[1]); }
    continue;
   }
   tiled(g, img, s, clip, {xs[col], ys[row], ws[col], hs[row]}, sxs[col], sys[row], tws[col], ths[row]);
  }
}
template <typename Render>
inline void nine(juce::Graphics& g, juce::Rectangle<int> r, const Cache::Key& key, int cap, Render&& render) { nine(g, r, key, cap, cap, std::forward<Render>(render)); }

// Raised panel: drop shadow below, 1px edge, lit top line, `top` to `bottom` shading.
// Short panels (buttons, title bands) carry a full-height gradient, cached per height as three
// slices. Tall panels (channel strips) shade only their top and bottom bevels around a flat
// middle, so one small nine-slice template serves every height.
inline constexpr int tallBevel = 40;
inline void panel(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour top, juce::Colour bottom, juce::Colour edge, float radius = 5.f) {
 if (r.getWidth() < 4 || r.getHeight() < 4) return;
 if (r.getHeight() > tallBevel * 2 + tileLength) {
  const int cap = (int)std::ceil(radius) + 2;
  const auto mid = top.interpolatedWith(bottom, .5f);
  nine(g, r, {kPanel3 + 100, top.getARGB(), bottom.getARGB(), edge.getARGB(), (int)(radius * 10), 0, 0}, cap, tallBevel, [&](juce::Graphics& ig, juce::Rectangle<float> b) {
   const auto body = b.reduced(.5f).withTrimmedBottom(1.5f);
   juce::ColourGradient shade(top, 0.f, body.getY(), bottom, 0.f, body.getBottom(), false);
   shade.addColour((double)tallBevel / b.getHeight(), mid); shade.addColour(1.0 - (double)tallBevel / b.getHeight(), mid);
   ig.setColour(juce::Colours::black.withAlpha(.45f)); ig.fillRoundedRectangle(body.translated(0.f, 1.5f), radius);
   ig.setGradientFill(shade); ig.fillRoundedRectangle(body, radius);
   ig.setColour(juce::Colours::white.withAlpha(.08f)); ig.fillRect(body.getX() + radius * .6f, body.getY() + 1.f, body.getWidth() - radius * 1.2f, 1.f);
   ig.setColour(edge); ig.drawRoundedRectangle(body, radius, 1.f);
  });
  return;
 }
 const float s = scaleOf(g);
 const int cap = (int)std::ceil(radius) + 2, h = r.getHeight(), tile = panelTile(h), tw = cap * 2 + tile;
 const Cache::Key key{kPanel3, top.getARGB(), bottom.getARGB(), edge.getARGB(), (int)(radius * 10), h, (int)(s * 100)};
 const auto clip = g.getClipBounds();
 if (!clip.intersects(r)) return;
 auto& img = cache().get(key, (int)std::ceil(tw * s), (int)std::ceil(h * s), [&](juce::Graphics& ig) {
  ig.addTransform(juce::AffineTransform::scale(s));
  const auto body = juce::Rectangle<float>(0.f, 0.f, (float)tw, (float)h).reduced(.5f).withTrimmedBottom(1.5f);
  ig.setColour(juce::Colours::black.withAlpha(.45f)); ig.fillRoundedRectangle(body.translated(0.f, 1.5f), radius);
  ig.setGradientFill(juce::ColourGradient(top, 0.f, body.getY(), bottom, 0.f, body.getBottom(), false));
  ig.fillRoundedRectangle(body, radius);
  ig.setColour(juce::Colours::white.withAlpha(.08f)); ig.fillRect(body.getX() + radius * .6f, body.getY() + 1.f, body.getWidth() - radius * 1.2f, 1.f);
  ig.setColour(edge); ig.drawRoundedRectangle(body, radius, 1.f);
 });
 const int x = r.getX(), y = r.getY(), w = r.getWidth(), c = std::min(cap, w / 2);
 tiled(g, img, s, clip, {x, y, c, h}, 0, 0, c, h);
 tiled(g, img, s, clip, {x + c, y, w - 2 * c, h}, cap, 0, tile, h);
 tiled(g, img, s, clip, {x + w - c, y, c, h}, tw - c, 0, c, h);
}

// Recessed well (fader beds, meter wells, text fields): dark interior with an inner top shadow.
inline void well(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill = pulse::look::c(0xff0b0e11), float radius = 3.f) {
 const int cap = (int)std::ceil(radius) + 3;
 nine(g, r, {kWell9, fill.getARGB(), 0, 0, (int)(radius * 10), 0, 0}, cap, [&](juce::Graphics& ig, juce::Rectangle<float> b) {
  ig.setColour(fill); ig.fillRoundedRectangle(b, radius);
  for (int i = 0; i < 3; ++i) { // soft inner shadow from the top-left
   ig.setColour(juce::Colours::black.withAlpha(.34f - .1f * (float)i));
   ig.drawRoundedRectangle(b.reduced((float)i + .5f).withTrimmedBottom(1.f).translated(0.f, (float)i * .5f), juce::jmax(0.f, radius - (float)i), 1.f);
  }
  ig.setColour(juce::Colours::white.withAlpha(.06f)); ig.drawRoundedRectangle(b.reduced(.5f), radius, 1.f);
 });
}

// Workspace card: raised frame with a gradient title band.
inline void card(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, juce::Colour edge, int headerHeight = 29) {
 nine(g, r, {kCard9, fill.getARGB(), edge.getARGB(), 0, 50, 0, 0}, 8, [&](juce::Graphics& ig, juce::Rectangle<float> b) {
  const auto body = b.reduced(.5f).withTrimmedBottom(1.5f);
  ig.setColour(juce::Colours::black.withAlpha(.4f)); ig.fillRoundedRectangle(body.translated(0.f, 1.5f), 5.f);
  ig.setColour(fill); ig.fillRoundedRectangle(body, 5.f);
  ig.setColour(edge); ig.drawRoundedRectangle(body, 5.f, 1.f);
 });
 if (r.getHeight() > headerHeight + 6)
  panel(g, r.withHeight(headerHeight).reduced(1, 1), pulse::look::c(0xff283442), pulse::look::c(0xff151d27), pulse::look::c(0x00000000), 4.f);
}

// Rotary knob body (shadow, radial shading, rim, highlight ring). The pointer is drawn live.
inline void knob(juce::Graphics& g, juce::Rectangle<float> b) {
 const float s = scaleOf(g); const int d = juce::roundToInt(b.getWidth());
 if (d < 4) return;
 const int pad = 3, t = d + pad * 2;
 const Cache::Key key{kKnob, 0, 0, 0, 0, d, (int)(s * 100)};
 const auto& img = cache().get(key, (int)std::ceil(t * s), (int)std::ceil(t * s), [&](juce::Graphics& ig) {
  ig.addTransform(juce::AffineTransform::scale(s));
  const auto k = juce::Rectangle<float>((float)pad, (float)pad, (float)d, (float)d);
  ig.setColour(juce::Colours::black.withAlpha(.55f)); ig.fillEllipse(k.translated(0.f, 1.5f).expanded(.8f));
  ig.setGradientFill(juce::ColourGradient(pulse::look::c(0xff4a5a6a), k.getX() + d * .3f, k.getY() + d * .22f, pulse::look::c(0xff080c10), k.getRight(), k.getBottom(), true));
  ig.fillEllipse(k);
  ig.setColour(pulse::look::c(0xff32475e)); ig.drawEllipse(k, 1.4f);
  ig.setColour(juce::Colours::white.withAlpha(.16f)); ig.drawEllipse(k.reduced(2.f), .7f);
 });
 const auto dest = b.withSizeKeepingCentre((float)t, (float)t).toNearestInt();
 if (g.getClipBounds().intersects(dest)) g.drawImage(img.image, dest.toFloat(), juce::RectanglePlacement::stretchToFit);
}

// Fader cap with metallic shading and grip lines.
inline void faderCap(juce::Graphics& g, juce::Rectangle<float> cap, bool grips) {
 const float s = scaleOf(g); const int w = juce::roundToInt(cap.getWidth()), h = juce::roundToInt(cap.getHeight());
 if (w < 4 || h < 4) return;
 const int pad = 3, tw = w + pad * 2, th = h + pad * 2;
 const Cache::Key key{kFaderCap, grips ? 1u : 0u, 0, 0, 0, w * 1000 + h, (int)(s * 100)};
 const auto& img = cache().get(key, (int)std::ceil(tw * s), (int)std::ceil(th * s), [&](juce::Graphics& ig) {
  ig.addTransform(juce::AffineTransform::scale(s));
  const auto c = juce::Rectangle<float>((float)pad, (float)pad, (float)w, (float)h);
  ig.setColour(juce::Colours::black.withAlpha(.6f)); ig.fillRoundedRectangle(c.translated(0.f, 2.f), 3.f);
  ig.setGradientFill(juce::ColourGradient(pulse::look::c(0xfff8fafc), 0.f, c.getY(), pulse::look::c(0xff4a5563), 0.f, c.getBottom(), false));
  ig.fillRoundedRectangle(c, 3.f);
  ig.setColour(pulse::look::c(0xff2d343c)); ig.drawRoundedRectangle(c, 3.f, 1.f);
  ig.setColour(juce::Colours::white.withAlpha(.45f)); ig.fillRect(c.getX() + 3.f, c.getY() + 1.5f, c.getWidth() - 6.f, 1.f);
  if (grips) for (int i = -2; i <= 2; ++i) { ig.setColour(pulse::look::c(0xff56616a)); ig.fillRect(c.getX() + 4.f, c.getCentreY() + (float)i * 2.f, c.getWidth() - 8.f, 1.f); }
  ig.setColour(pulse::look::c(0xfff6f8fa)); ig.fillRect(c.getX() + 2.f, c.getCentreY(), c.getWidth() - 4.f, 1.f);
 });
 const auto dest = juce::Rectangle<int>(juce::roundToInt(cap.getX()) - pad, juce::roundToInt(cap.getY()) - pad, tw, th);
 if (g.getClipBounds().intersects(dest)) g.drawImage(img.image, dest.toFloat(), juce::RectanglePlacement::stretchToFit);
}

// Raised button body. `down` inverts the shading; `outlined` adds the focus/hover border.
inline void button(juce::Graphics& g, juce::Rectangle<int> r, juce::Colour base, bool down, bool outlined, juce::Colour outline, float radius = 5.f) {
 const auto top = down ? base.darker(.25f) : base.brighter(.14f), bottom = down ? base.brighter(.05f) : base.darker(.28f);
 panel(g, r, top, bottom, outlined ? outline : base.darker(.65f), radius);
}

} // namespace pulse::chrome
