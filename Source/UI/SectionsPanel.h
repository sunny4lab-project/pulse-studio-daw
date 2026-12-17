#pragma once
// Approved "Sections" popup (design/approved-ui/main-mixer.png): a titled list of check boxes, plus the view actions
// that used to be permanent toolbar buttons. Section visibility is display only: the callbacks change layout state,
// never audio state (UI amendment "Sections").
#include "EnterpriseTheme.h"
namespace pulse::ui {
struct SectionItem {juce::String label;std::function<bool()> get;std::function<void(bool)> set;juce::String tooltip;};
struct SectionAction {juce::String label;std::function<void()> run;std::function<bool()> ticked;juce::String tooltip;};
class SectionsPanel final : public juce::Component {
 struct Row final : juce::Button {
  bool check=true;std::function<bool()> ticked;
  Row(const juce::String& n,bool isCheck):Button(n),check(isCheck){setTitle(n);setWantsKeyboardFocus(true);}
  void paintButton(juce::Graphics& g,bool hover,bool down)override{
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
 SectionsPanel(juce::String title,std::vector<SectionItem> sectionItems,std::vector<SectionAction> viewActions):heading(std::move(title)),items(std::move(sectionItems)),actions(std::move(viewActions)){
  setTitle(heading);setWantsKeyboardFocus(false);
  for(size_t i=0;i<items.size();++i){auto* r=rows.add(new Row(items[i].label,true));r->setClickingTogglesState(false);r->setToggleState(items[i].get&&items[i].get(),juce::dontSendNotification);r->setTooltip(items[i].tooltip);
   r->onClick=[this,i,r]{const bool v=!(items[i].get&&items[i].get());if(items[i].set)items[i].set(v);r->setToggleState(items[i].get&&items[i].get(),juce::dontSendNotification);repaint();};addAndMakeVisible(r);}
  firstAction=rows.size();
  // The design shows only the section check boxes. The view actions that used to be toolbar buttons (strip width,
  // bank, Add channel, Tracks, DCA, racks, ...) stay one click away in a "View options" menu row under them.
  if(!actions.empty()){auto* r=rows.add(new Row(juce::String::fromUTF8("View options\xe2\x80\xa6"),false));r->setTooltip("Strip width, bank, channels, tracks, groups and other view options");
   r->onClick=[this,r]{juce::PopupMenu m;for(size_t i=0;i<actions.size();++i)m.addItem((int)i+1,actions[i].label,true,actions[i].ticked&&actions[i].ticked());
    juce::Component::SafePointer<SectionsPanel> safe(this);auto acts=actions;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(r).withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::downwards),[safe,acts](int id){
     if(id<=0||id>(int)acts.size())return;auto run=acts[(size_t)id-1].run;if(safe!=nullptr)if(auto* box=safe->findParentComponentOfClass<juce::CallOutBox>())box->dismiss();if(run)run();});};
   addAndMakeVisible(r);}
  setSize(width,preferredHeight());
 }
 static constexpr int width=237;
 int preferredHeight()const{return headH+(int)items.size()*rowH+(actions.empty()?0:dividerGap*2+rowH)+10;}
 // Runs action k (index into the view actions) as its menu item would; tests use this.
 bool runActionForTest(int k){if(!juce::isPositiveAndBelow(k,(int)actions.size()))return false;if(actions[(size_t)k].run)actions[(size_t)k].run();return true;}
 int actionCountForTest()const{return (int)actions.size();}
 juce::String actionLabelForTest(int k)const{return juce::isPositiveAndBelow(k,(int)actions.size())?actions[(size_t)k].label:juce::String();}
 int rowCountForTest()const{return rows.size();}
 juce::Button* rowForTest(int i){return juce::isPositiveAndBelow(i,rows.size())?rows[i]:nullptr;}
 void paint(juce::Graphics& g)override{
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(21.f));g.drawFittedText(heading,getLocalBounds().removeFromTop(headH).reduced(19,0),juce::Justification::centredLeft,1);
  g.setColour(PulseTheme::border);g.drawHorizontalLine(headH-1,0.f,(float)getWidth());
  if(!actions.empty()&&firstAction<rows.size()){const int y=rows[firstAction]->getY()-dividerGap;g.drawHorizontalLine(y,12.f,(float)getWidth()-12.f);}
 }
 void resized()override{
  auto r=getLocalBounds();r.removeFromTop(headH+4);
  for(int i=0;i<rows.size();++i){if(i==firstAction&&!actions.empty())r.removeFromTop(dividerGap*2);rows[i]->setBounds(r.removeFromTop(rowH));}
 }
 // Shows the panel under the Sections button; only one at a time.
 static void show(juce::Component& anchor,std::unique_ptr<SectionsPanel> panel){
  auto* top=anchor.getTopLevelComponent();if(top==nullptr)return;
  auto area=top->getLocalArea(&anchor,anchor.getLocalBounds());
  auto& box=juce::CallOutBox::launchAsynchronously(std::move(panel),area,top);box.setArrowSize(0.f);box.setDismissalMouseClicksAreAlwaysConsumed(true);
 }
};
}
