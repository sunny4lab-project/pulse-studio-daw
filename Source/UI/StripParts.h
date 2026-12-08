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
}
