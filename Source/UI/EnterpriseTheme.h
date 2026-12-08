#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
namespace PulseTheme {
 // Read and updated on the JUCE message thread only. This controls paint style,
 // never audio processing or meter data.
 inline bool lowGraphics=false;
 // Approved Figma shell and shared workspace surfaces.
 inline constexpr int studioBarHeight=58,transportHeight=78,statusHeight=32,wideRailWidth=220;
 inline const juce::Colour bgPrimary{0xff191b1f},accent{0xffc4f58a},cyan=accent,
  panel{0xff20262b},header{0xff202226},border{0xff34383f},text{0xffe2e9ef},
  muted{0xffa1aeb9},active{0xff2b3828},button{0xff2b2e34},
  rail{0xff101316},railDivider{0xff2c343b},railCard{0xff1f252a},
  railNumber{0xff546775},railSelection{0xffd1f5ad},railCaption{0xff81919e},
  transportDeck{0xff101215},statusSurface{0xff141619},librarySurface{0xff1b1d21},
  arrangementToolbar{0xff202328},trackHeading{0xff1d2025},trackSurface{0xff1c1f24},
  selectedTrack{0xff272b31},playhead{0xffd2f6a8};
 inline void controlSurface(juce::Graphics& g,juce::Rectangle<float> bounds,
                            juce::Colour fill,bool outlined,float radius=5.f){
  if(bounds.isEmpty())return;
  g.setColour(fill);
  g.fillRoundedRectangle(bounds,radius);
  if(outlined){g.setColour(border);g.drawRoundedRectangle(bounds,radius,1.f);}
 }
 // 10 px floor: smaller helper text was hard to read on stage and on laptop screens.
 inline juce::Font font(float size,bool bold=false){return juce::Font(std::max(size,10.f),bold?juce::Font::bold:juce::Font::plain);}
 inline void style(juce::Label& l,float size,bool bold=false,juce::Colour c=text){l.setFont(font(size,bold));l.setColour(juce::Label::textColourId,c);}
 inline void apply(juce::LookAndFeel& l){l.setColour(juce::Slider::thumbColourId,cyan);l.setColour(juce::TextButton::buttonColourId,button);l.setColour(juce::TextButton::textColourOffId,text);l.setColour(juce::TextButton::textColourOnId,text);l.setColour(juce::ComboBox::backgroundColourId,panel);l.setColour(juce::ComboBox::outlineColourId,border);l.setColour(juce::Label::textColourId,text);l.setColour(juce::ListBox::backgroundColourId,panel);l.setColour(juce::TextButton::buttonOnColourId,active);l.setColour(juce::TextButton::textColourOnId,cyan);l.setColour(juce::ComboBox::textColourId,text);l.setColour(juce::TextEditor::backgroundColourId,bgPrimary);l.setColour(juce::TextEditor::textColourId,text);l.setColour(juce::TextEditor::outlineColourId,border);l.setColour(juce::Slider::textBoxBackgroundColourId,bgPrimary);l.setColour(juce::Slider::textBoxTextColourId,text);l.setColour(juce::Slider::textBoxOutlineColourId,border);l.setColour(juce::Slider::trackColourId,cyan);l.setColour(juce::PopupMenu::backgroundColourId,panel);l.setColour(juce::PopupMenu::textColourId,text);}
}
