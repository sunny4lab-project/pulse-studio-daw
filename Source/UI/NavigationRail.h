#pragma once
#include "EnterpriseTheme.h"
#include "WorkspaceManager.h"
class NavigationRail : public juce::Component {
 class CompactRailLook final : public juce::LookAndFeel_V4 {
 public:
  void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down)override{
   auto b=button.getLocalBounds().toFloat().reduced(.5f);const bool active=button.getToggleState();
   g.setColour(active?PulseTheme::active:PulseTheme::button);g.fillRoundedRectangle(b,4.f);
   g.setColour(active||hover||down?PulseTheme::cyan:PulseTheme::border);g.drawRoundedRectangle(b,4.f,1.f);
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool,bool)override{
   const auto caption=button.getButtonText();const auto first=caption.upToFirstOccurrenceOf("\n",false,false);
   const auto second=caption.fromFirstOccurrenceOf("\n",false,false);const bool active=button.getToggleState();
   auto b=button.getLocalBounds();g.setColour(active?PulseTheme::cyan:PulseTheme::muted);
   g.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),11.f,juce::Font::bold));
   g.drawFittedText(first,b.removeFromTop(19),juce::Justification::centred,1);
   g.setFont(PulseTheme::font(9));g.drawFittedText(second,b.removeFromTop(14),juce::Justification::centred,1);
  }
 } compactLook;
 std::array<juce::TextButton*,WorkspaceManager::count> items{};
 std::array<juce::TextButton*,4> actions{};
 int selected=0;juce::Component content;juce::Viewport scroll;
 int displayMode=1; // 0 = full, 1 = compact icon rail, 2 = hidden
inline static constexpr std::array<const char*,WorkspaceManager::count> codes{"Home","Live","Mix","Route","I/O","Ext","BC","Arr","AI","Set","Scene","Cfg","Stats","FX","Inst","Mstr"};
inline static constexpr std::array<const char*,WorkspaceManager::count> subtitles{"Overview","Session","Console","Patch","Device","External","Cast","Timeline","Engineer","Songs","Recall","Prefs","Stats","Plugin","MIDI","Master"};
public:
 NavigationRail(){scroll.setViewedComponent(&content,false);scroll.setScrollBarsShown(true,false);scroll.setScrollBarThickness(7);addAndMakeVisible(scroll);}
 ~NavigationRail()override{for(auto* item:items)if(item)item->setLookAndFeel(nullptr);}
 void setDisplayMode(int mode){displayMode=juce::jlimit(0,2,mode);for(int i=0;i<WorkspaceManager::count;++i)if(items[i]){
  items[i]->setButtonText(displayMode==1?juce::String(codes[i])+"\n"+subtitles[i]:WorkspaceManager::names[i]);
  items[i]->setLookAndFeel(displayMode==1?&compactLook:nullptr);items[i]->setTooltip(WorkspaceManager::names[i]);}
  for(auto* action:actions)if(action)action->setVisible(displayMode==0);
  resized();repaint();}
 void bind(std::array<juce::TextButton,WorkspaceManager::count>& buttons,std::array<juce::TextButton*,4> extras){
  actions=extras;for(int i=0;i<WorkspaceManager::count;++i){items[i]=&buttons[i];items[i]->setButtonText(WorkspaceManager::names[i]);content.addAndMakeVisible(items[i]);}for(auto* b:actions)content.addAndMakeVisible(b);setDisplayMode(displayMode);setSelected(0);
 }
 void setSelected(int i){selected=i;for(int j=0;j<WorkspaceManager::count;++j)if(items[j]){items[j]->setToggleState(i==j,juce::dontSendNotification);items[j]->setColour(juce::TextButton::buttonColourId,i==j?PulseTheme::active:PulseTheme::panel);items[j]->setColour(juce::TextButton::textColourOffId,i==j?PulseTheme::cyan:PulseTheme::text);}repaint();}
 void paint(juce::Graphics& g) override {
  g.fillAll(PulseTheme::header);g.setColour(PulseTheme::border);g.drawVerticalLine(getWidth()-1,0,(float)getHeight());g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(10,true));if(displayMode==0)g.drawText("WORKSPACES",12,4,getWidth()-24,19,juce::Justification::centredLeft);

 }
 void resized()override{if(!items[0])return;auto r=getLocalBounds();if(displayMode==0)r.removeFromTop(23);scroll.setBounds(r);const int h=displayMode==1?43:29;content.setSize(std::max(1,r.getWidth()-7),WorkspaceManager::count*h+(displayMode==0?4*23+14:10));auto a=content.getLocalBounds().reduced(4,5);for(int i:std::array<int,WorkspaceManager::count>{0,7,2,1,13,14,8,6,3,4,5,9,10,15,12,11})items[i]->setBounds(a.removeFromTop(h).reduced(1,2));a.removeFromTop(4);for(int i=0;i<4;++i){actions[i]->setButtonText(displayMode==1?std::array<const char*,4>{"Save","Load","FX","Byp"}[i]:std::array<const char*,4>{"Save","Load","Load FX","Bypass M1"}[i]);actions[i]->setBounds(a.removeFromTop(23).reduced(1));}}
};
