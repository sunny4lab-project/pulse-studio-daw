#pragma once
// Approved "Sections" popup (design/approved-ui/main-mixer.png): a titled list of check boxes, plus the view actions
// that used to be permanent toolbar buttons. Section visibility is display only: the callbacks change layout state,
// never audio state (UI amendment "Sections").
#include "EnterpriseTheme.h"
#include "DesignBridge/FigmaParts.h"
namespace pulse::ui {
struct SectionItem {juce::String label;std::function<bool()> get;std::function<void(bool)> set;juce::String tooltip;};
struct SectionAction {juce::String label;std::function<void()> run;std::function<bool()> ticked;juce::String tooltip;};
class SectionsPanel final : public juce::Component {
 struct Row final : juce::Button {
  bool check=true;std::function<bool()> ticked;
  Row(const juce::String& n,bool isCheck):Button(n),check(isCheck){setTitle(n);setWantsKeyboardFocus(true);}
  void paintButton(juce::Graphics& g,bool hover,bool down)override{
   if(pulse::bridge::on()){pulse::bridge::paintMenuRow(g,getLocalBounds(),getButtonText(),check,ticked?ticked():getToggleState(),hover,down,hasKeyboardFocus(false));return;}   // Pulse Design Bridge (Figma 4:1078 ... 4:1089)
   auto b=getLocalBounds().toFloat();if(hover||down||hasKeyboardFocus(false)){g.setColour(PulseTheme::selection.withAlpha(down?.9f:.6f));g.fillRoundedRectangle(b.reduced(4.f,1.f),5.f);}
   const bool on=ticked?ticked():getToggleState();auto r=getLocalBounds().reduced(20,0);if(!check)r.removeFromLeft(38);
   if(check){auto box=r.removeFromLeft(20).toFloat().withSizeKeepingCentre(19.f,19.f);g.setColour(on?PulseTheme::text.withAlpha(.92f):PulseTheme::panel.darker(.15f));g.fillRoundedRectangle(box,3.5f);
    g.setColour(on?PulseTheme::text:PulseTheme::muted.withAlpha(.8f));g.drawRoundedRectangle(box,3.5f,1.2f);
    if(on){juce::Path t;t.startNewSubPath(box.getX()+4.f,box.getCentreY());t.lineTo(box.getX()+7.5f,box.getBottom()-4.5f);t.lineTo(box.getRight()-3.5f,box.getY()+4.5f);g.setColour(PulseTheme::panel);g.strokePath(t,juce::PathStrokeType(2.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}
    r.removeFromLeft(20);}
   g.setColour(check?PulseTheme::text:PulseTheme::muted);g.setFont(PulseTheme::font(19.5f));g.drawFittedText(getButtonText(),r,juce::Justification::centredLeft,1,.85f);
  }
 };
 juce::String heading;juce::OwnedArray<Row> rows;std::vector<SectionItem> items;std::vector<SectionAction> actions;int firstAction=0;
 static constexpr int rowH=33,headH=43,dividerGap=9;   // design/approved-ui/main-mixer.png: 33 px rows under a 43 px heading
public:
 // actionsInMenu: the Figma Main Mixer menu (4:1074) has no "View options" row; the actions then open from a right-click
 // on Sections (showActionsMenu). Other workspaces keep the row until their screens are converted.
 SectionsPanel(juce::String title,std::vector<SectionItem> sectionItems,std::vector<SectionAction> viewActions,bool actionsInMenu=false):heading(std::move(title)),items(std::move(sectionItems)),actions(std::move(viewActions)),actionsMenuOnly(actionsInMenu&&pulse::bridge::on()){
  setTitle(heading);setWantsKeyboardFocus(false);
  for(size_t i=0;i<items.size();++i){auto* r=rows.add(new Row(items[i].label,true));r->setClickingTogglesState(false);r->setToggleState(items[i].get&&items[i].get(),juce::dontSendNotification);r->setTooltip(items[i].tooltip);
   r->onClick=[this,i,r]{const bool v=!(items[i].get&&items[i].get());if(items[i].set)items[i].set(v);r->setToggleState(items[i].get&&items[i].get(),juce::dontSendNotification);repaint();};addAndMakeVisible(r);}
  firstAction=rows.size();
  // The design shows only the section check boxes. The view actions that used to be toolbar buttons (strip width,
  // bank, Add channel, Tracks, DCA, racks, ...) stay one click away in a "View options" menu row under them.
  if(!actions.empty()&&!actionsMenuOnly){auto* r=rows.add(new Row(juce::String::fromUTF8("View options\xe2\x80\xa6"),false));r->setTooltip("Strip width, bank, channels, tracks, groups and other view options");
   r->onClick=[this,r]{juce::PopupMenu m;for(size_t i=0;i<actions.size();++i)m.addItem((int)i+1,actions[i].label,true,actions[i].ticked&&actions[i].ticked());
    juce::Component::SafePointer<SectionsPanel> safe(this);auto acts=actions;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(r).withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::downwards),[safe,acts](int id){
     if(id<=0||id>(int)acts.size())return;auto run=acts[(size_t)id-1].run;if(safe!=nullptr)if(auto* box=safe->findParentComponentOfClass<juce::CallOutBox>())box->dismiss();if(run)run();});};
   addAndMakeVisible(r);}
  if(pulse::bridge::on())getProperties().set("pulseFigmaMenu",true);   // ConsoleLook draws the Figma menu panel behind it
  setSize(panelWidth(),preferredHeight());
 }
 static int panelWidth(){return pulse::bridge::on()?pulse::bridge::menuWidth():width;}
 static constexpr int width=237;
 bool actionsMenuOnly=false;
 bool hasActionsRow()const{return !actions.empty()&&!actionsMenuOnly;}
 // The view actions as a pop-up menu at target (bridge: right-click on Sections).
 static void showActionsMenu(juce::Component& target,std::vector<SectionAction> acts){if(acts.empty())return;juce::PopupMenu m;for(size_t i=0;i<acts.size();++i)m.addItem((int)i+1,acts[i].label,true,acts[i].ticked&&acts[i].ticked());
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),[acts](int id){if(id<=0||id>(int)acts.size())return;if(auto run=acts[(size_t)id-1].run)run();});}
 std::vector<SectionAction> actionsForMenu()const{return actions;}
 int preferredHeight()const{if(pulse::bridge::on())return pulse::bridge::menuHeading()+(int)items.size()*pulse::bridge::menuRow()+(hasActionsRow()?dividerGap*2+pulse::bridge::menuRow():0)+12;
  return headH+(int)items.size()*rowH+(actions.empty()?0:dividerGap*2+rowH)+10;}
 // Runs action k (index into the view actions) as its menu item would; tests use this.
 bool runActionForTest(int k){if(!juce::isPositiveAndBelow(k,(int)actions.size()))return false;if(actions[(size_t)k].run)actions[(size_t)k].run();return true;}
 int actionCountForTest()const{return (int)actions.size();}
 juce::String actionLabelForTest(int k)const{return juce::isPositiveAndBelow(k,(int)actions.size())?actions[(size_t)k].label:juce::String();}
 int rowCountForTest()const{return rows.size();}
 juce::Button* rowForTest(int i){return juce::isPositiveAndBelow(i,rows.size())?rows[i]:nullptr;}
 void paint(juce::Graphics& g)override{
  if(pulse::bridge::on()){pulse::bridge::paintMenuHeading(g,heading,getWidth());
   if(hasActionsRow()&&firstAction<rows.size()){const int y=rows[firstAction]->getY()-dividerGap;pulse::bridge::paintStyle(g,pulse::figma::style::menuDivider,juce::Rectangle<float>(12.f,(float)y,(float)getWidth()-24.f,1.f));}return;}
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(21.f));g.drawFittedText(heading,getLocalBounds().removeFromTop(headH).reduced(19,0),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::border);g.drawHorizontalLine(headH-1,0.f,(float)getWidth());
  if(hasActionsRow()&&firstAction<rows.size()){const int y=rows[firstAction]->getY()-dividerGap;g.drawHorizontalLine(y,12.f,(float)getWidth()-12.f);}
 }
 void resized()override{
  const bool fb=pulse::bridge::on();auto r=getLocalBounds();r.removeFromTop(fb?pulse::bridge::menuHeading():headH+4);const int h=fb?pulse::bridge::menuRow():rowH;
  for(int i=0;i<rows.size();++i){if(i==firstAction&&hasActionsRow())r.removeFromTop(dividerGap*2);rows[i]->setBounds(r.removeFromTop(h));}
 }
 // Shows the panel under the Sections button; only one at a time.
 static void show(juce::Component& anchor,std::unique_ptr<SectionsPanel> panel){
  auto* top=anchor.getTopLevelComponent();if(top==nullptr)return;
  auto area=top->getLocalArea(&anchor,anchor.getLocalBounds());
  auto* content=panel.get();auto& box=juce::CallOutBox::launchAsynchronously(std::move(panel),area,top);box.setArrowSize(0.f);box.setDismissalMouseClicksAreAlwaysConsumed(true);
  if(pulse::bridge::on()&&content!=nullptr){// Figma 4:1075: the menu's top-left is (button x - 35, button bottom + 10)
   namespace M=pulse::figma::layout::menuRule;const auto inBox=content->getPosition();
   auto pos=juce::Point<int>(area.getX()+(int)M::offsetX,area.getBottom()+(int)M::offsetY)-inBox;
   pos.x=juce::jlimit(0,std::max(0,top->getWidth()-box.getWidth()),pos.x);box.setTopLeftPosition(pos);}
 }
};
}
