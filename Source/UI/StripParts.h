#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
// Shared behaviour for every channel, bus, master and arrangement strip.
namespace pulse::strip {
// Fader readout without the " dB" suffix so it fits narrow strips ("-12.0", "+3.5", "-inf").
// Typing a value still works; any " dB" the operator types is ignored.
inline void styleFader(juce::Slider& s){
 s.getProperties().set("pulseCompactFader",true);s.setTextValueSuffix({});
 auto* p=&s;
 s.textFromValueFunction=[p](double v){if(v<=p->getMinimum()+.005)return juce::String("-inf");const auto t=juce::String(v,1);return v>=.05?"+"+t:t;};
 s.valueFromTextFunction=[p](const juce::String& t){if(t.trim().startsWithIgnoreCase("-inf"))return p->getMinimum();return t.retainCharacters("+-0123456789.").getDoubleValue();};
 s.setTooltip("Fader level in dB. Double-click to reset; click the readout to type a value.");
 s.updateText();
}
inline constexpr int readoutHeight=18;
// PH12 unified mixer (owner spec 2026-12-12): one strip geometry for the Main and Broadcast mixers and every channel
// type (audio, instrument, bus, AUX, FX return). Widths are the bank pitch including the gap between strips.
inline constexpr int pitchCompact=84,pitchStandard=110,pitchExpanded=140,gap=4;
inline int pitchFor(int mode){return mode==2?pitchExpanded:mode==1?pitchStandard:pitchCompact;}
inline const char* widthName(int mode){return mode==2?"Expanded":mode==1?"Standard":"Compact";}
// Header block, top to bottom: colour bar, name, source line, insert block; then pan; buttons at the bottom.
inline constexpr int topPad=4,nameHeight=19,sourceHeight=13,panHeight=32,panTextHeight=13,buttonHeight=21,meterColumn=18;
inline constexpr int insertRows=2;   // fixed insert block (header + rows when open), the same on every strip
// Meter beside the fader, identical on every strip: same offset from the fader top and the same length.
inline juce::Rectangle<int> meterFor(juce::Rectangle<int> fader,int stripWidth){return {stripWidth-19,fader.getY()+10,15,std::max(1,fader.getHeight()-37)};}
// Source kinds for the source chip: physical input, instrument (virtual), internal (bus / Main processed), none.
enum class SourceKind{None,Physical,Instrument,Internal,Virtual};
inline const char* sourceKindTag(SourceKind k){switch(k){case SourceKind::Physical:return "HW";case SourceKind::Instrument:return "INST";case SourceKind::Internal:return "INT";case SourceKind::Virtual:return "VIRT";default:return "--";}}
inline juce::Colour sourceKindColour(SourceKind k){switch(k){case SourceKind::Physical:return juce::Colour(0xff8fb3cf);case SourceKind::Instrument:return juce::Colour(0xffb59cf0);case SourceKind::Internal:return juce::Colour(0xffd9c27a);case SourceKind::Virtual:return juce::Colour(0xff7fd3c0);default:return juce::Colour(0xff6b7580);}}
inline const char* sourceKindText(SourceKind k){switch(k){case SourceKind::Physical:return "physical input";case SourceKind::Instrument:return "instrument (virtual input)";case SourceKind::Internal:return "internal source";case SourceKind::Virtual:return "virtual source";default:return "no source";}}
// Mono / stereo chip text.
inline const char* channelModeTag(bool stereo){return stereo?"ST":"MO";}
// Chip: rounded outline with a short tag, used for the source kind and mono / stereo on every strip.
inline void paintChip(juce::Graphics& g,juce::Rectangle<float> r,const juce::String& tag,juce::Colour tone){
 g.setColour(juce::Colour(0xff15181c));g.fillRoundedRectangle(r,2.f);g.setColour(tone.withAlpha(.85f));g.drawRoundedRectangle(r.reduced(.5f),2.f,.8f);
 g.setFont(juce::Font(juce::FontOptions(7.5f,juce::Font::bold)));g.drawText(tag,r,juce::Justification::centred,false);}
}
