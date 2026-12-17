#pragma once
#include "../UI/WorkspaceCards.h"
#include "../OnlineUpdate.h"
#include "../BuildInfo.h"

// Native workspace preferences. Callbacks delegate to the existing Main
// controls rather than maintaining a second source of truth.
class SettingsPage : public juce::Component, private juce::Timer {
 juce::ComboBox appearance,navigation,density,inspector,browser,mixMode;
 juce::TextButton toggleBrowser{"Toggle browser"},toggleInspector{"Toggle inspector"};
 juce::TextButton autosave{"Enable idle autosave"},recover{"Recover last snapshot"},save{"Save preferences"};
 juce::Label status;
 // Online update (About card). Checks, downloads and installs only on request and never while audio is live.
 juce::TextButton checkUpdate{"Check for updates"},updateAction{"Download"};
 juce::ToggleButton updateCandidates{"Include release candidates"},updateAtStartup{"Check when Pulse Studio starts"};
 juce::Label updateStatus;
 void timerCallback()override{refreshUpdate();}
 juce::Rectangle<int> preferencesPanel,safetyPanel,aboutPanel;
 bool syncing=false;
 int section=-1;   // Phase 3 Settings window: -1 all cards (legacy), 0 General (safety + about), 1 Appearance
 static void choices(juce::ComboBox& box,std::initializer_list<std::pair<const char*,int>> values){
  for(auto [name,id]:values)box.addItem(name,id);
 }
public:
 void setSection(int s){if(section==s)return;section=s;
  for(auto* c:std::array<juce::Component*,8>{&appearance,&navigation,&density,&inspector,&browser,&toggleBrowser,&toggleInspector,&status})c->setVisible(section!=0);
  for(auto* c:std::array<juce::Component*,9>{&autosave,&recover,&save,&mixMode,&checkUpdate,&updateCandidates,&updateAtStartup,&updateStatus,&status})c->setVisible(section!=1||c==&status);
  if(section!=1)refreshUpdate();resized();repaint();}
 int sectionForTest()const{return section;}
 // Approved UI: the Theme / Custom theme panel (ApprovedAppearancePage) shown above the display preferences in the
 // Appearance section. The 3D console / Flat choice is labelled Rendering so it is not confused with the theme.
 juce::Component* themePanel=nullptr;
 std::function<int(int)> themeHeight;   // the panel's preferred height at a width; the panel scrolls when taller than the space
 juce::Viewport themeView;
 void setThemePanel(juce::Component* p){if(themePanel==p)return;themeView.setViewedComponent(nullptr,false);themePanel=p;if(p){themeView.setViewedComponent(p,false);themeView.setScrollBarsShown(true,false);if(themeView.getParentComponent()==nullptr)addChildComponent(themeView);}resized();}
 juce::Viewport& themeViewForTest(){return themeView;}
 std::function<void(int)> onAppearance,onNavigation,onDensity,onInspector,onBrowser,onMixMode;
 std::function<void(bool)> onAutosave;
 std::function<void()> onRecover;
 std::function<juce::String()> onSave;
 std::function<void()> onUpdatePreferences,onQuitForUpdate;
 pulse::update::Updater updater;
 bool updateCandidatesEnabled()const{return updateCandidates.getToggleState();}
 bool updateAtStartupEnabled()const{return updateAtStartup.getToggleState();}
 void setUpdatePreferences(bool candidates,bool atStartup){updateCandidates.setToggleState(candidates,juce::dontSendNotification);updateAtStartup.setToggleState(atStartup,juce::dontSendNotification);updater.includePrereleases=candidates;}
 // Startup check (opt-in): only reports; downloading and installing stay manual.
 void checkForUpdatesQuietly(){if(updateAtStartup.getToggleState()&&updater.check().isEmpty())startTimer(250);}
 void refreshUpdate(){
  using S=pulse::update::Updater::State;const auto u=updater.snapshot();
  juce::String text=u.message;if(u.state==S::Downloading)text<<" "<<juce::String(juce::roundToInt(u.progress*100))<<"%";
  updateStatus.setText(text.isEmpty()?"Installed: Pulse Studio "+pulse::update::currentVersion()+" (source "+pulse::buildinfo::shortSha()+(pulse::buildinfo::sourceModified()?", modified":"")+"). Updates are checked only when you ask.":text,juce::dontSendNotification);
  updateStatus.setTooltip(u.notes.isNotEmpty()?u.notes:u.page);
  updateAction.setVisible(u.state==S::Available||u.state==S::Downloading||u.state==S::Ready);
  updateAction.setButtonText(u.state==S::Downloading?"Cancel":u.state==S::Ready?"Install...":"Download");
  checkUpdate.setEnabled(!updater.busy());
  if(!updater.busy())stopTimer();
 }
 SettingsPage(){
  for(auto* c:std::array<juce::Component*,11>{&appearance,&navigation,&density,&inspector,&browser,&mixMode,&toggleBrowser,&toggleInspector,&autosave,&recover,&save})addAndMakeVisible(c);
  addAndMakeVisible(status);PulseTheme::style(status,11,false,PulseTheme::muted);
  choices(appearance,{{"3D console",1},{"Flat",2}});
  appearance.setSelectedId(1,juce::dontSendNotification);
  appearance.setTitle("Rendering");appearance.setTooltip("Rendering: 3D console draws bevels, shadows and knob/fader bodies from cached images, so it costs about the same CPU as Flat. Audio and metering are unchanged.");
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
  for(auto* c:std::array<juce::Component*,5>{&checkUpdate,&updateAction,&updateCandidates,&updateAtStartup,&updateStatus})addAndMakeVisible(c);
  PulseTheme::style(updateStatus,11,false,PulseTheme::muted);updateAction.setVisible(false);
  checkUpdate.setTooltip("Looks for a newer published release on GitHub. Not available while the Broadcast output is armed, audio is playing or recording.");
  updateCandidates.setTooltip("Also offer release candidates (pre-releases). Leave off on a show computer.");
  updateAtStartup.setTooltip("Check once at startup and report here. Nothing is downloaded or installed automatically.");
  checkUpdate.onClick=[this]{updater.includePrereleases=updateCandidates.getToggleState();const auto r=updater.check();if(r.isNotEmpty())updateStatus.setText(r,juce::dontSendNotification);else startTimer(250);refreshUpdate();};
  updateAction.onClick=[this]{
   using S=pulse::update::Updater::State;const auto st=updater.snapshot().state;
   if(st==S::Downloading){updater.cancel();return;}
   if(st==S::Available){const auto r=updater.download();if(r.isNotEmpty())updateStatus.setText(r,juce::dontSendNotification);else startTimer(250);refreshUpdate();return;}
   if(st==S::Ready){
    auto options=juce::MessageBoxOptions::makeOptionsOkCancel(juce::MessageBoxIconType::QuestionIcon,"Install update",
     "Install Pulse Studio "+updater.snapshot().version+" now?\n\nSave your project first. Projects saved by a newer version may not open in older versions.","Install","Cancel",this);
    juce::Component::SafePointer<SettingsPage> safe(this);   /* named first: MSVC mis-deduces `this` in a nested init-capture */
    juce::AlertWindow::showAsync(options,[safe](int result){
     if(!safe||result!=1)return;safe->updateStatus.setText(safe->updater.install(safe->onQuitForUpdate),juce::dontSendNotification);});
   }};
  updateCandidates.onClick=[this]{updater.includePrereleases=updateCandidates.getToggleState();if(onUpdatePreferences)onUpdatePreferences();};
  updateAtStartup.onClick=[this]{if(onUpdatePreferences)onUpdatePreferences();};
  refreshUpdate();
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
  if(!preferencesPanel.isEmpty())pulseui::card(g,preferencesPanel,"Workspace preferences");
  if(!safetyPanel.isEmpty())pulseui::card(g,safetyPanel,"Project / safety");
  if(!aboutPanel.isEmpty())pulseui::card(g,aboutPanel,"About Pulse Studio");
  auto row=[&](juce::Rectangle<int> b,const juce::String& name){g.setFont(PulseTheme::font(pulseui::approvedCards()?15.f:11));g.setColour(PulseTheme::muted);g.drawText(name,b,juce::Justification::centredLeft);};
  auto p=preferencesPanel.reduced(10).withTrimmedTop(37);
  if(!preferencesPanel.isEmpty())for(auto* name:{"Rendering","Navigation","Channel density","Inspector","Asset browser"})row(p.removeFromTop(33).removeFromLeft(p.getWidth()*35/100),name);
  auto q=safetyPanel.reduced(10).withTrimmedTop(37);
  if(safetyPanel.isEmpty())return;
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Idle autosave");
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Default mix mode");
  row(q.removeFromTop(33).removeFromLeft(q.getWidth()*35/100),"Project backup");
  g.setColour(PulseTheme::muted);g.setFont(PulseTheme::font(pulseui::approvedCards()?13.5f:11));
  g.drawFittedText("Local recovery - save work before recalling.",safetyPanel.reduced(10).withTrimmedTop(134).removeFromTop(18),juce::Justification::centredLeft,1);
  auto a=aboutPanel.reduced(10).withTrimmedTop(36);
  g.setColour(PulseTheme::cyan.withAlpha(.09f));g.fillRoundedRectangle(a.removeFromTop(std::min(42,a.getHeight())).toFloat(),3);
  g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(pulseui::approvedCards()?14.f:11));
  g.drawFittedText("Pulse Studio "+pulse::update::currentVersion()+". Native JUCE audio workstation. Live input routing, plugin scanning and hardware setup require a connected device; the UI never simulates real audio activity.",aboutPanel.reduced(18).withTrimmedTop(39).removeFromTop(40),juce::Justification::centredLeft,2);
 }
 void resized()override{
  auto r=getLocalBounds().reduced(4);const int gap=6;
  auto top=r.removeFromTop(std::min(282,std::max(238,r.getHeight()*55/100)));
  themeView.setVisible(themePanel!=nullptr&&section==1);if(themePanel)themePanel->setVisible(section==1);
  if(section==1&&themePanel){auto all=getLocalBounds().withTrimmedRight(6).withTrimmedBottom(6);safetyPanel={};aboutPanel={};
   auto place=[&](juce::Rectangle<int> a){themeView.setBounds(a);const int w=a.getWidth()-(themeHeight&&themeHeight(a.getWidth())>a.getHeight()?themeView.getScrollBarThickness()+4:0);themePanel->setSize(w,std::max(a.getHeight(),themeHeight?themeHeight(w):a.getHeight()));};
   if(all.getWidth()>=1240){preferencesPanel=all.removeFromRight(std::min(440,all.getWidth()/3)).withHeight(282);all.removeFromRight(14);place(all);}
   else{const int prefs=std::min(282,all.getHeight()/2);place(all.removeFromTop(all.getHeight()-prefs-14));all.removeFromTop(14);preferencesPanel=all.withWidth(std::min(all.getWidth(),640)).withHeight(prefs);}}
  else if(section==1){preferencesPanel=top.removeFromLeft(std::min(top.getWidth(),640));safetyPanel={};aboutPanel={};}
  else if(section==0){safetyPanel=top.removeFromLeft(std::min(top.getWidth(),640));preferencesPanel={};r.removeFromTop(std::min(gap,r.getHeight()));aboutPanel=r.removeFromTop(std::min(160,r.getHeight()));}
  else{preferencesPanel=top.removeFromLeft((top.getWidth()-gap)/2);top.removeFromLeft(gap);safetyPanel=top;
  r.removeFromTop(std::min(gap,r.getHeight()));aboutPanel=r.removeFromTop(std::min(160,r.getHeight()));}
  {auto u=aboutPanel.reduced(10).withTrimmedTop(92);auto row=u.removeFromTop(28);
   checkUpdate.setBounds(row.removeFromLeft(150).reduced(2));updateAction.setBounds(row.removeFromLeft(110).reduced(2));
   updateCandidates.setBounds(row.removeFromLeft(200).reduced(2));updateAtStartup.setBounds(row.removeFromLeft(230).reduced(2));
   updateStatus.setBounds(u.removeFromTop(22));}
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
