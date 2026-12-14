#pragma once
#include "EnterpriseTheme.h"
#include "WorkspaceManager.h"
#include "WorkspaceIcons.h"
#include "ChromeCache.h"
class NavigationRail : public juce::Component {
 class CompactRailLook final : public juce::LookAndFeel_V4 {
 public:
  void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down)override{
   auto b=button.getLocalBounds().toFloat().reduced(.5f);const bool active=button.getToggleState();
   if(active&&!PulseTheme::lowGraphics)pulse::chrome::button(g,button.getLocalBounds(),PulseTheme::active,false,false,PulseTheme::active,5.f);// 3D: active item raised
   else{g.setColour(active?PulseTheme::active:hover||down?PulseTheme::railCard:PulseTheme::rail);g.fillRoundedRectangle(b,5.f);}
   if(active){g.setColour(PulseTheme::accent);g.fillRoundedRectangle(b.getRight()-3.f,b.getCentreY()-8.f,2.f,16.f,1.f);}
   if(button.hasKeyboardFocus(false)){g.setColour(PulseTheme::railCaption);g.drawRoundedRectangle(b.reduced(1.f),5.f,.8f);}
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool,bool)override{
   const int id=(int)button.getProperties().getWithDefault("workspaceId",-1);
   if(id>=0&&id<WorkspaceManager::count)pulseui::drawWorkspaceIcon(g,button.getLocalBounds().toFloat().withSizeKeepingCentre(19.f,19.f),static_cast<Workspace>(id),button.getToggleState()?PulseTheme::accent:PulseTheme::muted);
  }
  } compactLook;
 class FullRailLook final : public juce::LookAndFeel_V4 {
 public:
  void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down)override{
   auto b=button.getLocalBounds().toFloat().reduced(.5f);const bool active=button.getToggleState();
   if(active&&!PulseTheme::lowGraphics)pulse::chrome::button(g,button.getLocalBounds(),PulseTheme::active,false,false,PulseTheme::active,5.f);// 3D: active item raised
   else{g.setColour(active?PulseTheme::active:hover||down?juce::Colour(0xff293137):juce::Colour(0xff1b2025));g.fillRoundedRectangle(b,5.f);}
   if(active){g.setColour(PulseTheme::accent);g.fillRoundedRectangle(b.getRight()-3.f,b.getCentreY()-8,2.f,16.f,1.f);}
   if(button.hasKeyboardFocus(false)){g.setColour(PulseTheme::railCaption);g.drawRoundedRectangle(b.reduced(1.f),5.f,.8f);}
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool)override{
   auto r=b.getLocalBounds().reduced(10,0);const bool active=b.getToggleState();
   const int id=(int)b.getProperties().getWithDefault("workspaceId",-1);
   auto icon=r.removeFromLeft(18).toFloat().withSizeKeepingCentre(15.f,15.f);
   if(id>=0&&id<WorkspaceManager::count)pulseui::drawWorkspaceIcon(g,icon,static_cast<Workspace>(id),active?PulseTheme::accent:PulseTheme::muted);
   r.removeFromLeft(7);g.setColour(active?PulseTheme::railSelection:PulseTheme::text);
   g.setFont(PulseTheme::font(12,active));g.drawFittedText(b.getButtonText(),r,juce::Justification::centredLeft,1);
  }
 } fullLook;
 class GroupHeadingLook final : public juce::LookAndFeel_V4 {
 public:
  void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool hover,bool down)override{
   auto area=b.getLocalBounds().toFloat().reduced(1.f);
   if(hover||down){g.setColour(PulseTheme::railCard);g.fillRoundedRectangle(area,4.f);}
   if(b.hasKeyboardFocus(false)){g.setColour(PulseTheme::railCaption);g.drawRoundedRectangle(area,4.f,.8f);}
  }
  void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool)override{
   auto r=b.getLocalBounds().reduced(7,0);auto arrow=r.removeFromRight(12).toFloat().getCentre();const int group=(int)b.getProperties().getWithDefault("groupId",0);const Workspace icons[]={Workspace::Recording,Workspace::Broadcast,Workspace::Mixer,Workspace::Settings};auto icon=r.removeFromLeft(15).toFloat().withSizeKeepingCentre(12.f,12.f);pulseui::drawWorkspaceIcon(g,icon,icons[juce::jlimit(0,3,group)],PulseTheme::railCaption);r.removeFromLeft(3);
   const bool expanded=b.getToggleState();const bool containsActive=(bool)b.getProperties().getWithDefault("containsActive",false);
   g.setColour(containsActive?PulseTheme::railSelection:PulseTheme::railCaption);g.setFont(PulseTheme::font(10,true));
   g.drawFittedText(b.getButtonText(),r,juce::Justification::centredLeft,1);
   juce::Path p;if(expanded){p.startNewSubPath(arrow.x-3.f,arrow.y-1.5f);p.lineTo(arrow.x,arrow.y+1.5f);p.lineTo(arrow.x+3.f,arrow.y-1.5f);}
   else{p.startNewSubPath(arrow.x-1.5f,arrow.y-3.f);p.lineTo(arrow.x+1.5f,arrow.y);p.lineTo(arrow.x-1.5f,arrow.y+3.f);}
   g.strokePath(p,juce::PathStrokeType(1.3f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
  }
 } groupLook;
 // Visual grouping only: workspace IDs, routing and callbacks remain unchanged.
 // Entries after the grouped ones (Routing, Audio Devices, External Audio) are not shown on the rail;
 // they are categories of the Settings window (Phase 3) and light the Settings entry when active.
 inline static constexpr std::array<int,WorkspaceManager::count> order{0,7,2,14,15,1,6,9,10,13,8,12,11,3,4,5};
 inline static constexpr std::array<int,4> groupSizes{5,4,2,2}; inline static constexpr std::array<const char*,4> groupNames{"STUDIO","LIVE & BROADCAST","ENGINEERING","SYSTEM"};
 std::array<juce::TextButton,4> groupHeadings;
 unsigned expandedMask=15u;
 static int groupFor(int workspace){int index=0;for(size_t g=0;g<groupSizes.size();++g)for(int n=0;n<groupSizes[g];++n)if(order[(size_t)index++]==workspace)return (int)g;return -1;}
 bool expanded(size_t group)const{return (expandedMask&(1u<<group))!=0;}
 juce::String sessionName{"Untitled project"};
 std::array<juce::TextButton*,WorkspaceManager::count> items{};
 std::array<juce::TextButton*,4> actions{};
 int selected=0;
 struct GroupDeck final:juce::Component{
  std::array<juce::Rectangle<int>,4> cards{};
  void paint(juce::Graphics& g)override{for(auto b:cards)if(!b.isEmpty()){if(PulseTheme::lowGraphics){g.setColour(juce::Colour(0xff1b2025));g.fillRoundedRectangle(b.toFloat(),6.f);}
   else pulse::chrome::panel(g,b,juce::Colour(0xff20262c),juce::Colour(0xff181c21),juce::Colour(0xff0c0e10),6.f);}}// 3D: raised category cards
 } content;
 juce::Viewport scroll;
 bool audioOnline=false;
 int displayMode=1; // 0 = full, 1 = compact icon rail, 2 = hidden
 // Footer controls: collapse the expanded rail to icons, expand the icon rail, or hide it (Ctrl/Cmd+B).
 juce::TextButton collapseButton,expandButton,hideButton;
 static constexpr int footerFull=36,footerCompact=72;
public:
 std::function<void(int)> onModeRequest;
 std::function<void(unsigned)> onGroupsChanged;
 unsigned getExpandedGroups()const{return expandedMask;}
 void setExpandedGroups(unsigned mask){expandedMask=mask&15u;resized();repaint();}
 NavigationRail(){
  scroll.setViewedComponent(&content,false);scroll.setScrollBarsShown(true,false);scroll.setScrollBarThickness(5);
  scroll.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId,juce::Colour(0xff505962));
  scroll.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId,PulseTheme::rail);
  for(size_t i=0;i<groupHeadings.size();++i){auto& heading=groupHeadings[i];heading.setButtonText(groupNames[i]);heading.getProperties().set("groupId",(int)i);heading.setLookAndFeel(&groupLook);heading.setWantsKeyboardFocus(true);
   heading.onClick=[this,i]{expandedMask^=1u<<i;resized();repaint();if(onGroupsChanged)onGroupsChanged(expandedMask);};content.addAndMakeVisible(heading);}
  addAndMakeVisible(scroll);
  collapseButton.setButtonText(juce::String::fromUTF8("\xc2\xab  Collapse"));collapseButton.setTooltip("Collapse navigation to icons");
  expandButton.setButtonText(juce::String::fromUTF8("\xc2\xbb"));expandButton.setTooltip("Expand navigation");
  hideButton.setButtonText(juce::String::fromUTF8("\xc2\xab"));hideButton.setTooltip("Hide navigation (Ctrl/Cmd+B). Click the tab at the window edge to show it again.");
  collapseButton.onClick=[this]{if(onModeRequest)onModeRequest(1);};expandButton.onClick=[this]{if(onModeRequest)onModeRequest(0);};hideButton.onClick=[this]{if(onModeRequest)onModeRequest(2);};
  for(auto* b:{&collapseButton,&expandButton,&hideButton}){b->setColour(juce::TextButton::buttonColourId,PulseTheme::rail);b->setColour(juce::TextButton::textColourOffId,PulseTheme::muted);b->setWantsKeyboardFocus(true);addChildComponent(b);}
 }
 ~NavigationRail()override{for(auto& heading:groupHeadings)heading.setLookAndFeel(nullptr);for(auto* item:items)if(item)item->setLookAndFeel(nullptr);}
 void setDisplayMode(int mode){displayMode=juce::jlimit(0,2,mode);for(int i=0;i<WorkspaceManager::count;++i)if(items[i]){
  items[i]->setButtonText(WorkspaceManager::names[i]);
  items[i]->setLookAndFeel(displayMode==1?static_cast<juce::LookAndFeel*>(&compactLook):static_cast<juce::LookAndFeel*>(&fullLook));items[i]->setTooltip(WorkspaceManager::names[i]);}
  for(auto* action:actions)if(action)action->setVisible(false);// project actions live in the header's Project menu
  for(auto& heading:groupHeadings)heading.setVisible(displayMode==0);
  resized();revealSelection();repaint();}
 void bind(std::array<juce::TextButton,WorkspaceManager::count>& buttons,std::array<juce::TextButton*,4> extras){
  actions=extras;for(int i=0;i<WorkspaceManager::count;++i){items[i]=&buttons[i];items[i]->getProperties().set("workspaceId",i);items[i]->setTitle(WorkspaceManager::names[i]);items[i]->setButtonText(WorkspaceManager::names[i]);content.addAndMakeVisible(items[i]);}for(auto* b:actions)if(b)content.addChildComponent(b);setDisplayMode(displayMode);setSelected(0);
 }
 void setSession(const juce::String& name,bool online){if(sessionName!=name||audioOnline!=online){sessionName=name;audioOnline=online;repaint();}}
 void revealSelection(){if(displayMode==2||selected<0||selected>=WorkspaceManager::count||!items[selected]||!items[selected]->isVisible())return;const auto b=items[selected]->getBounds();const int top=scroll.getViewPositionY(),height=scroll.getViewHeight();if(height<=0)return;if(b.getY()<top)scroll.setViewPosition(0,b.getY());else if(b.getBottom()>top+height)scroll.setViewPosition(0,b.getBottom()-height);}
 void setSelected(int workspace){const int i=WorkspaceManager::railEntry(workspace);const bool changed=selected!=i;selected=i;for(int j=0;j<WorkspaceManager::count;++j)if(items[j]){items[j]->setToggleState(i==j,juce::dontSendNotification);items[j]->setColour(juce::TextButton::buttonColourId,i==j?PulseTheme::active:PulseTheme::panel);items[j]->setColour(juce::TextButton::textColourOffId,i==j?PulseTheme::cyan:PulseTheme::text);}if(changed){const int group=groupFor(i);if(displayMode==0&&group>=0&&!expanded((size_t)group)){expandedMask|=1u<<group;resized();if(onGroupsChanged)onGroupsChanged(expandedMask);}revealSelection();}for(size_t g=0;g<groupHeadings.size();++g){groupHeadings[g].getProperties().set("containsActive",groupFor(i)==(int)g);groupHeadings[g].repaint();}repaint();}
 void paint(juce::Graphics& g) override {
  g.fillAll(PulseTheme::rail);g.setColour(PulseTheme::railDivider);g.drawVerticalLine(getWidth()-1,0,(float)getHeight());
  if(!PulseTheme::lowGraphics){g.setColour(juce::Colours::black.withAlpha(.45f));g.drawVerticalLine(getWidth()-2,0,(float)getHeight());g.setColour(juce::Colours::white.withAlpha(.04f));g.drawVerticalLine(getWidth()-1,0,(float)getHeight());}// 3D: bevelled edge
  if(displayMode==0){
   const bool wide=getWidth()>=PulseTheme::wideRailWidth;
   auto r=getLocalBounds().reduced(wide?12:8,10);auto brand=r.removeFromTop(24);pulseui::drawWorkspaceIcon(g,brand.removeFromLeft(22).toFloat().withSizeKeepingCentre(18.f,18.f),Workspace::Recording,PulseTheme::accent);brand.removeFromLeft(4);g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(13,true));g.drawFittedText("PULSE STUDIO",brand,juce::Justification::centredLeft,1);
   r.removeFromTop(8);
   auto card=r.removeFromTop(66);g.setColour(PulseTheme::railCard);g.fillRoundedRectangle(card.toFloat(),6);auto body=card.reduced(9,6);
   g.setColour(PulseTheme::railCaption);g.setFont(PulseTheme::font(9,true));g.drawFittedText("ACTIVE SESSION",body.removeFromTop(14),juce::Justification::centredLeft,1);
   g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(12,true));g.drawFittedText(sessionName,body.removeFromTop(21),juce::Justification::centredLeft,1);
   auto dot=body.removeFromLeft(12).toFloat().withSizeKeepingCentre(5.f,5.f);g.setColour(audioOnline?PulseTheme::accent:PulseTheme::muted);g.fillEllipse(dot);
   g.setFont(PulseTheme::font(10));g.drawFittedText(audioOnline?"Audio engine online":"Audio engine offline",body,juce::Justification::centredLeft,1);
  }

 }
 // Exercises the same button callbacks used by the operator, without disk writes.
 bool exerciseGroupCollapse(){
  if(displayMode!=0||!items[0])return false;
  const unsigned original=expandedMask;
  auto callback=std::move(onGroupsChanged);onGroupsChanged=nullptr;
  setExpandedGroups(15u);bool ok=true;
  int offset=0;for(size_t g=0;g<groupSizes.size();++g){
   groupHeadings[g].onClick();
   ok=ok&&!expanded(g)&&!groupHeadings[g].getToggleState();
   for(int n=0;n<groupSizes[g];++n){auto* item=items[order[(size_t)(offset+n)]];ok=ok&&!item->isVisible()&&item->getBounds().isEmpty();}
   groupHeadings[g].onClick();
   ok=ok&&expanded(g)&&groupHeadings[g].getToggleState();
   for(int n=0;n<groupSizes[g];++n){auto* item=items[order[(size_t)(offset+n)]];ok=ok&&item->isVisible()&&!item->getBounds().isEmpty();}
   offset+=groupSizes[g];
  }
  setExpandedGroups(0);setDisplayMode(1);for(int i=0;i<WorkspaceManager::count;++i)ok=ok&&items[i]->isVisible()==!WorkspaceManager::isOffRail(i)&&items[i]->getButtonText()==WorkspaceManager::names[i]&&(int)items[i]->getProperties().getWithDefault("workspaceId",-1)==i;
  setDisplayMode(0);for(auto* item:items)ok=ok&&!item->isVisible();
  setExpandedGroups(original);onGroupsChanged=std::move(callback);return ok;
 }
 void resized()override{
  if(!items[0])return;auto r=getLocalBounds();const bool full=displayMode==0,wide=full&&getWidth()>=PulseTheme::wideRailWidth;
  collapseButton.setVisible(full);expandButton.setVisible(displayMode==1);hideButton.setVisible(displayMode==1);
  if(full){auto f=r.removeFromBottom(footerFull).reduced(wide?10:6,5);collapseButton.setBounds(f);}
  else if(displayMode==1){auto f=r.removeFromBottom(footerCompact).reduced(8,4);expandButton.setBounds(f.removeFromTop(f.getHeight()/2).reduced(0,2));hideButton.setBounds(f.reduced(0,2));}
  if(full)r.removeFromTop(118);scroll.setBounds(r);
  const int h=full?(wide?32:29):40,headingHeight=26,groupGap=6;
  int visibleCount=0;for(size_t g=0;g<groupSizes.size();++g)if(!full||expanded(g))visibleCount+=groupSizes[g];
  const int contentHeight=visibleCount*h+(full?(int)groupSizes.size()*(headingHeight+groupGap+4)+8:10);
  content.setSize(std::max(1,r.getWidth()-5),contentHeight);
  auto a=content.getLocalBounds().reduced(wide?10:4,5);int position=0;
  for(size_t group=0;group<groupSizes.size();++group){
   const int groupTop=a.getY();if(full)a.removeFromTop(2);
   auto& heading=groupHeadings[group];heading.setToggleState(expanded(group),juce::dontSendNotification);heading.setTooltip(juce::String(expanded(group)?"Collapse ":"Expand ")+groupNames[group]);heading.setVisible(full);
   if(full)heading.setBounds(a.removeFromTop(headingHeight));else heading.setBounds(0,0,0,0);
   const bool show=!full||expanded(group);
   for(int n=0;n<groupSizes[group];++n){auto* item=items[order[(size_t)position++]];item->setVisible(show);item->setBounds(show?a.removeFromTop(h).reduced(full?4:1,1):juce::Rectangle<int>());}
   if(full){a.removeFromTop(2);content.cards[group]={a.getX(),groupTop,a.getWidth(),a.getY()-groupTop};a.removeFromTop(groupGap);}else content.cards[group]={};
  }
  for(;position<WorkspaceManager::count;++position){auto* item=items[order[(size_t)position]];item->setVisible(false);item->setBounds({});}
  content.repaint();
  for(auto* action:actions)if(action){action->setVisible(false);action->setBounds({});}
 }
};
