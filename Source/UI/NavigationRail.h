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
 class FullRailLook final : public juce::LookAndFeel_V4 {
 public:
  void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down)override{
   auto b=button.getLocalBounds().toFloat().reduced(.5f);const bool active=button.getToggleState();
   g.setColour(active?PulseTheme::active:hover||down?PulseTheme::railCard:PulseTheme::rail);g.fillRoundedRectangle(b,5.f);
   if(active){g.setColour(PulseTheme::accent);g.fillRoundedRectangle(b.getX(),b.getCentreY()-9,2.f,18.f,1.f);}
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool)override{
   auto r=b.getLocalBounds().reduced(10,0);auto caption=b.getButtonText();auto number=caption.upToFirstOccurrenceOf("\n",false,false);auto label=caption.fromFirstOccurrenceOf("\n",false,false);bool active=b.getToggleState();
   g.setFont(PulseTheme::font(10));g.setColour(active?PulseTheme::accent:PulseTheme::railNumber);g.drawFittedText(number,r.removeFromLeft(26),juce::Justification::centredLeft,1);
   g.setColour(active?PulseTheme::railSelection:PulseTheme::muted);g.setFont(PulseTheme::font(12,active));g.drawFittedText(label,r,juce::Justification::centredLeft,1);
  }
 } fullLook;
 inline static constexpr std::array<int,WorkspaceManager::count> order{7,1,13,8,6,3,4,5,9,10,15,11,0,2,14,12};
 static int displayNumber(int i){for(int n=0;n<WorkspaceManager::count;++n)if(order[(size_t)n]==i)return n+1;return i+1;}
 juce::String sessionName{"Untitled project"};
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
  items[i]->setButtonText(displayMode==1?juce::String(codes[i])+"\n"+subtitles[i]:juce::String(displayNumber(i)).paddedLeft('0',2)+"\n"+WorkspaceManager::names[i]);
  items[i]->setLookAndFeel(displayMode==1?static_cast<juce::LookAndFeel*>(&compactLook):static_cast<juce::LookAndFeel*>(&fullLook));items[i]->setTooltip(WorkspaceManager::names[i]);}
  for(auto* action:actions)if(action)action->setVisible(displayMode==0);
  resized();repaint();}
 void bind(std::array<juce::TextButton,WorkspaceManager::count>& buttons,std::array<juce::TextButton*,4> extras){
  actions=extras;for(int i=0;i<WorkspaceManager::count;++i){items[i]=&buttons[i];items[i]->setButtonText(WorkspaceManager::names[i]);content.addAndMakeVisible(items[i]);}for(auto* b:actions)content.addAndMakeVisible(b);setDisplayMode(displayMode);setSelected(0);
 }
 void setSession(const juce::String& name){if(sessionName!=name){sessionName=name;repaint();}}
 void setSelected(int i){selected=i;for(int j=0;j<WorkspaceManager::count;++j)if(items[j]){items[j]->setToggleState(i==j,juce::dontSendNotification);items[j]->setColour(juce::TextButton::buttonColourId,i==j?PulseTheme::active:PulseTheme::panel);items[j]->setColour(juce::TextButton::textColourOffId,i==j?PulseTheme::cyan:PulseTheme::text);}repaint();}
 void paint(juce::Graphics& g) override {
  g.fillAll(PulseTheme::rail);g.setColour(PulseTheme::railDivider);g.drawVerticalLine(getWidth()-1,0,(float)getHeight());if(displayMode==0){
   const bool wide=getWidth()>=PulseTheme::wideRailWidth;
   auto r=getLocalBounds().reduced(wide?20:12,wide?24:7);g.setColour(PulseTheme::accent);g.setFont(PulseTheme::font(10,true));g.drawText("STUDIO",r.removeFromTop(18),juce::Justification::centredLeft);
   if(wide){r.removeFromTop(41);g.setColour(PulseTheme::railDivider);g.drawHorizontalLine(r.getY(),(float)r.getX(),(float)r.getRight());r.removeFromTop(19);}
   auto card=r.removeFromTop(wide?52:40);g.setColour(PulseTheme::railCard);g.fillRoundedRectangle(card.toFloat(),5);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(12,true));g.drawFittedText(sessionName,card.reduced(9,4),juce::Justification::centredLeft,1);
   if(wide)r.removeFromTop(17);
   g.setColour(PulseTheme::railCaption);g.setFont(PulseTheme::font(10,true));g.drawText("WORKSPACES",r.removeFromTop(24),juce::Justification::centredLeft);
  }

 }
 void resized()override{if(!items[0])return;auto r=getLocalBounds();const bool wide=displayMode==0&&getWidth()>=PulseTheme::wideRailWidth;if(displayMode==0)r.removeFromTop(wide?195:93);scroll.setBounds(r);const int h=displayMode==1?43:wide?44:36;content.setSize(std::max(1,r.getWidth()-7),WorkspaceManager::count*h+(displayMode==0?4*23+14:10));auto a=content.getLocalBounds().reduced(wide?10:4,5);for(int i:order)items[i]->setBounds(a.removeFromTop(h).reduced(1,2));a.removeFromTop(4);for(int i=0;i<4;++i){actions[i]->setButtonText(displayMode==1?std::array<const char*,4>{"Save","Load","FX","Byp"}[i]:std::array<const char*,4>{"Save","Load","Load FX","Bypass M1"}[i]);actions[i]->setBounds(a.removeFromTop(23).reduced(1));}}
};
