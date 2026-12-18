#pragma once
// Pulse Design Bridge runtime types (hand-maintained). The generated headers in Source/UI/Generated describe the approved
// Figma design with these plain constexpr structs; BridgeRender.h draws them with JUCE. Nothing here reads Figma, a file
// or the network: the design is compiled in. Visual code only: no audio, engine or routing state is touched.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdint>

namespace pulse::bridge {

// Theme tokens: the Figma "Pulse Studio / Appearance" variables, in the generator's fixed order.
enum class Tok : std::int8_t { background, toolbar, surface, surfaceTop, border, text, muted, track, control, accent, selection, meterOff, green, yellow, red, solo, count };
constexpr int tokenCount = (int)Tok::count;

// A colour in the design: a theme token, a fixed literal, or a mix of two tokens (a neutral literal colour that the
// generator matched to a blend of two Graphite tokens, so it follows the theme). Alpha comes from `argb`'s top byte for
// literals and from `alpha` for tokens.
struct Col {
  std::int8_t tok = -1;       // Tok index, or -1 for a literal
  std::int8_t mixTok = -1;    // second Tok for a blend, or -1
  float mix = 0.f;            // 0 = tok, 1 = mixTok
  std::uint32_t argb = 0;     // literal colour (Graphite value for tokens, kept for the manifest)
  float alpha = 1.f;
  std::int16_t themed = -1;   // literal of the Main Mixer frame: index of its per-theme values (Themed), or -1
};
// One literal colour of the design in each named theme, from the theme's own Figma frame (alpha included).
struct Themed { std::uint32_t argb[3]; };
struct Stop { float pos; Col c; };
enum PaintKind : std::uint8_t { paintNone = 0, paintSolid = 1, paintLinear = 2 };
// Linear gradients: start and end points as fractions of the shape's box (from Figma's gradient transform).
struct Paint { std::uint8_t kind = paintNone; Col c{}; float opacity = 1.f; float x0 = 0, y0 = 0, x1 = 0, y1 = 0; std::uint8_t n = 0; Stop s[8]{}; };
enum EffectKind : std::uint8_t { fxNone = 0, fxDrop = 1, fxInner = 2 };
struct Effect { std::uint8_t kind = fxNone; float radius = 0, dx = 0, dy = 0, spread = 0; std::uint32_t argb = 0; };
enum StrokeAlign : std::uint8_t { strokeInside = 0, strokeCentre = 1, strokeOutside = 2 };
struct Style {
  std::uint8_t nFills = 0; Paint fills[2]{};
  bool hasStroke = false; Paint stroke{}; float strokeWeight = 0.f; std::uint8_t strokeAlign = strokeInside;
  float radius = 0.f; bool ellipse = false;
  std::uint8_t nEffects = 0; Effect fx[3]{};
};
// A box in design pixels (1672 x 941 frame), relative to the node named in design/figma/bridge-map.json.
struct Box {
  float x = 0, y = 0, w = 0, h = 0;
  juce::Rectangle<float> f() const { return {x, y, w, h}; }
  juce::Rectangle<float> f(float ox, float oy) const { return {ox + x, oy + y, w, h}; }
  juce::Rectangle<int> i() const { return juce::Rectangle<float>(x, y, w, h).getSmallestIntegerContainer(); }
  juce::Rectangle<int> i(int ox, int oy) const { return i().translated(ox, oy); }
  float right() const { return x + w; }
  float bottom() const { return y + h; }
  float cx() const { return x + w * .5f; }
  float cy() const { return y + h * .5f; }
};
enum TextAlign : std::uint8_t { alignLeft = 0, alignCentre = 1, alignRight = 2 };
struct Text { float px = 12.f; bool semibold = false; std::uint8_t align = alignLeft; Col c{}; };
struct Theme { const char* name; std::uint32_t argb[tokenCount]; };

} // namespace pulse::bridge
