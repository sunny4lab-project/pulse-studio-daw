#pragma once
#include "../UI/WorkspaceCards.h"

// Native workspace preferences. Callbacks delegate to the existing Main
// controls rather than maintaining a second source of truth.
class SettingsPage : public juce::Component {
 juce::ComboBox appearance,navigation,density,inspector,browser,mixMode;
 juce::TextButton toggleBrowser{"Toggle browser"},toggleInspector{"Toggle inspector"};
 juce::TextButton autosave{"Enable idle autosave"},recover{"Recover last snapshot"},save{"Save preferences"};
 juce::Label status;
 juce::Rectangle<int> preferencesPanel,safetyPanel,aboutPanel;
 bool syncing=false;
 static void choices(juce::ComboBox& box,std::initializer_list<std::pair<const char*,int>> values){
  for(auto [name,id]:values)box.addItem(name,id);
 }
public:
 std::function<void(int)> onAppearance,onNavigation,onDensity,onInspector,onBrowser,onMixMode;
 std::function<void(bool)> onAutosave;
 std::function<void()> onRecover;
 std::function<juce::String()> onSave;
 SettingsPage(){
  for(auto* c:std::array<juce::Component*,11>{&appearance,&navigation,&density,&inspector,&browser,&mixMode,&toggleBrowser,&toggleInspector,&autosave,&recover,&save})addAndMakeVisible(c);
  addAndMakeVisible(status);PulseTheme::style(status,11,false,PulseTheme::muted);
  choices(appearance,{{"3D console",1},{"Flat",2}});
  appearance.setSelectedId(1,juce::dontSendNotification);
  appearance.setTooltip("3D console draws bevels, shadows and knob/fader bodies from cached images, so it costs about the same CPU as Flat. Audio and metering are unchanged.");
  choices(navigation,{{"Compact - 56 px",1},{"Full labels",2},{"Hidden - Ctrl/Cmd+B",3}});
  choices(density,{{"Narrow - 58 px",3},{"Standard - 84 px",1},{"Detailed - 118 px",2}});
  choices(inspector,{{"Docked",1},{"Hidden",2}});
  choices(browser,{{"Expanded",1},{"Hidden",2}});
  choices(mixMode,{{"Manual",1},{"Assisted",2},{"Autonomous",3},{"Hybrid",4}});
  appearance.onChange=[this]{if(!syncing&&onAppearance)onAppearance(appearance.getSelectedId());};
  navigation.onChange=[this]{if(!syncing&&onNavigation)onNavigation(navigation.getSelectedId()==1?1:navigation.getSelectedId()==2?0:2);};
  density.onChange=[this]{if(!syncing&&onDensity)onDensity(density.getSelectedId());};
  inspector.onChange=[this]{if(!syncing&&onInspector)onInspector(inspector.getSelectedId());};
  browser.onChange=[this]{if(!syncing&&onBrowser)onBrowser(browser.getSelectedId());};
  mixMode.onChange=[this]{if(!syncing&&onMixMode)onMixMode(mixMode.getSelectedId());};
  toggleBrowser.onClick=[this]{if(onBrowser)onBrowser(browser.getSelectedId()==1?2:1);};
  toggleInspector.onClick=[this]{if(onInspector)onInspector(inspector.getSelectedId()==1?2:1);};
  autosave.setClickingTogglesState(true);
  autosave.onClick=[this]{if(onAutosave)onAutosave(autosave.getToggleState());};
  recover.onClick=[this]{if(onRecover)onRecover();};
  save.setColour(juce::TextButton::buttonColourId,PulseTheme::active);
  save.onClick=[this]{status.setText(onSave?onSave():"Preferences are not connected.",juce::dontSendNotification);};
 }
 void refresh(int rail,bool detailed,bool inspectorVisible,bool browserVisible,bool autosaveEnabled,int engineMode,bool lowGraphics,bool narrow=false){
  syncing=true;
  appearance.setSelectedId(lowGraphics?2:1,juce::dontSendNotification);
  navigation.setSelectedId(rail==1?1:rail==0?2:3,juce::dontSendNotification);
  density.setSelectedId(detailed?2:narrow?3:1,juce::dontSendNotification);
  inspector.setSelectedId(inspectorVisible?1:2,juce::dontSendNotification);
  browser.setSelectedId(browserVisible?1:2,juce::dontSendNotification);
  mixMode.setSelectedId(engineMode,juce::dontSendNotification);
  autosave.setToggleState(autosaveEnabled,juce::dontSendNotification);
  autosave.setButtonText(autosaveEnabled?"Idle autosave ON":"Enable idle autosave");
  syncing=false;
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(PulseTheme::bgPrimary);
  pulseui::card(g,preferencesPanel,"Workspace preferences");
  pulseui::card(g,safetyPanel,"Project / safety");
  pulseui::card(g,aboutPanel,"About Pulse Studio");
  auto row=[&](juce::Rectangle<int> b,const juce::String& name){g.setFont(PulseTheme::font(11));g.setColour(PulseTheme::muted);g.drawText(name,b,juce::Justification::centredLeft);};
  auto p=preferencesPanel.reduced(10).withTrimmedTop(37);
  for(auto* name:{"Appearance","Navigation","Channel density","Inspector","Asset browser"})row(p.removeFromTop(33).removeFromLeft(p.getWidth()*35/100),name);
  auto q=safetyPanel.reduced(10).withTrimmedTop(37);
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Idle autosave");
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Default mix mode");
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Project backup");
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(11));
  g.drawFittedText("Local recovery - save work before recalling.",safetyPanel.reduced(10).withTrimmedTop(134).removeFromTop(18),juce::Justification::centredLeft,1);
  auto a=aboutPanel.reduced(10).withTrimmedTop(36);
  g.setColour(PulseTheme::cyan.withAlpha(.09f));g.fillRoundedRectangle(a.removeFromTop(std::min(42,a.getHeight())).toFloat(),3);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(11));
  g.drawFittedText("Native JUCE audio workstation. Live input routing, plugin scanning and hardware setup require a connected device; the UI never simulates real audio activity.",aboutPanel.reduced(18).withTrimmedTop(39).removeFromTop(40),juce::Justification::centredLeft,2);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(4);const int gap=6;
  auto top=r.removeFromTop(std::min(282,std::max(238,r.getHeight()*55/100)));
  preferencesPanel=top.removeFromLeft((top.getWidth()-gap)/2);top.removeFromLeft(gap);safetyPanel=top;
  r.removeFromTop(std::min(gap,r.getHeight()));aboutPanel=r.removeFromTop(std::min(95,r.getHeight()));
  auto p=preferencesPanel.reduced(10).withTrimmedTop(35);
  auto setRow=[&](juce::ComboBox& box){auto cell=p.removeFromTop(33);cell.removeFromLeft(cell.getWidth()*35/100);box.setBounds(cell.reduced(2,3));};
  setRow(appearance);setRow(navigation);setRow(density);setRow(inspector);setRow(browser);
  auto buttons=p.removeFromTop(28);toggleBrowser.setBounds(buttons.removeFromLeft(buttons.getWidth()/2).reduced(2));toggleInspector.setBounds(buttons.reduced(2));
  auto q=safetyPanel.reduced(10).withTrimmedTop(35);
  auto autosaveRow=q.removeFromTop(33);autosaveRow.removeFromLeft(autosaveRow.getWidth()*35/100);autosave.setBounds(autosaveRow.reduced(2,3));
  auto modeRow=q.removeFromTop(33);modeRow.removeFromLeft(modeRow.getWidth()*35/100);mixMode.setBounds(modeRow.reduced(2,3));
  q.removeFromTop(33);q.removeFromTop(20);
  recover.setBounds(q.removeFromTop(28).reduced(2));save.setBounds(q.removeFromTop(28).reduced(2));
  status.setBounds(q.removeFromTop(20));
 }
};
