#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// The app's own typefaces, embedded so the UI looks the same on Windows, macOS and Linux:
// Inter for all text, JetBrains Mono for numeric readouts. Fonts that ask for JUCE's default
// sans-serif or monospaced typeface are resolved to these by ConsoleLook::getTypefaceForFont,
// so existing Font(size, style) calls pick them up without changes.
// Bold requests use Inter SemiBold, which reads better than Bold at the UI's small sizes.
// Inter is 3.19, the version the Figma design uses, embedded unmodified; JetBrains Mono is a subset (see
// Resources/Fonts/README.md). Installed copies of these fonts are never used. Characters neither font has (for
// example Chinese or emoji in a track name) fall back to the system font.
namespace pulse::fonts {

inline juce::Typeface::Ptr load(const char* data, int size) {
 return juce::Typeface::createSystemTypefaceFor(data, (size_t)size);
}
inline juce::Typeface::Ptr sans(bool bold) {
 static auto regular = load(BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize);
 static auto semibold = load(BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
 return bold ? semibold : regular;
}
inline juce::Typeface::Ptr mono(bool bold) {
 static auto medium = load(BinaryData::JetBrainsMonoMediumsubset_ttf, BinaryData::JetBrainsMonoMediumsubset_ttfSize);
 static auto heavy = load(BinaryData::JetBrainsMonoBoldsubset_ttf, BinaryData::JetBrainsMonoBoldsubset_ttfSize);
 return bold ? heavy : medium;
}
// Returns the bundled typeface for a font that uses a default family, or nullptr to keep the font's own.
inline juce::Typeface::Ptr resolve(const juce::Font& f) {
 const auto& name = f.getTypefaceName();
 if (name == juce::Font::getDefaultSansSerifFontName() || name == juce::Font::getDefaultSerifFontName()) return sans(f.isBold());
 if (name == juce::Font::getDefaultMonospacedFontName()) return mono(f.isBold());
 return nullptr;
}

} // namespace pulse::fonts
