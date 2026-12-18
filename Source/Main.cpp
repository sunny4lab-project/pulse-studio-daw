#include "MixerStrip.h"
#include "LegacySourceReview.h"
#include <limits>
#include "StemTests.h"
#include "OutputTests.h"
#include "ProductionTests.h"
#include "PluginProject.h"
#include "BroadcastProject.h"
#include "ProjectMedia.h"
#include "ProjectTests.h"
#include "DynamicMixerTests.h"
#include "DeviceTests.h"
#include "DeviceChannelTests.h"
#include "DeviceCountTests.h"
#include "OutputAssignmentTests.h"
#include "IndependentMixerTests.h"
#include "UniversalRoutingTests.h"
#include "BroadcastInventoryTests.h"
#include "DeviceProbe.h"
#include "ConsolidatedTests.h"
#include "PluginSafetyTests.h"
#include "PerformanceBench.h"
#include "PluginSandbox.h"
#include "PluginSandboxTests.h"
#include "PluginAutomationTests.h"
#include <iostream>
#include "TrackTests.h"
#include "TimelineTests.h"
#include "MusicTests.h"
#include "ProjectRecovery.h"
#include "ProductionUpgradeTests.h"
#include "InstrumentBounce.h"
#include "PluginScanHelper.h"
#include "ConsoleLook.h"
#include "UI/AppearanceRuntime.h"
#include "UI/SectionsPanel.h"
#include "ArrangementView.h"
#include "Pages/TimelineArrangementPage.h"
#include "MonitorPanel.h"
#include "BrowserPanel.h"
#include "SetlistPanel.h"
#include "BroadcastAutomationProject.h"
#include "LiveInstrumentTests.h"
#include "UpdateTests.h"
#include "TempoProject.h"
#include "InstrumentProject.h"
#include "PluginScanTests.h"
#include "AutoMixHost.h"
#include "ProMixHost.h"
#include "Pages/AutoMixPanel.h"
#include "AutoMixCompare.h"
#include "BroadcastOutputProject.h"
#include "RoutingProject.h"
#include "OutputProject.h"
#include "MonitorMixProject.h"
#include "BroadcastProgramTests.h"
#include "ControlRoomTests.h"
#include "AdvancedRoutingTests.h"
#include "BroadcastPdcTests.h"
#include "AudioEditingTests.h"
#include "MidiProductionTests.h"
#include "MidiCommands.h"
#include "MasterIsolationTests.h"
#include "UiProbe.h"
#include "SendCompensationTests.h"
#include "LiveAutomationTests.h"
#include "EnterprisePanels.h"
#include "Pages/DashboardPage.h"
#include "Pages/MixerPage.h"
#include "UI/ConsoleOutputStrip.h"
#include "Pages/ChannelInspector.h"
#include "Pages/TrackControlPanel.h"
#include "Pages/TimelineEditor.h"
#include "Pages/PluginRackPanel.h"
#include "Pages/MasteringPanel.h"
#include "Pages/ExternalAudioPage.h"
#include "Pages/RoutingPage.h"
#include "Pages/AudioDevicePage.h"
#include "UI/ArrangementDevicePanel.h"
#include "UI/MasterSpectrum.h"
#include "Pages/ArrangementMixer.h"
#include "Pages/DeviceConnectPanel.h"
#include "Pages/BroadcastPage.h"
#include "Pages/MainStereoMaster.h"
#include "Pages/AIEngineerPage.h"
#include "Pages/AnalyticsPage.h"
#include "Pages/SettingsPage.h"
#include "Pages/InstrumentsPage.h"
#include "Pages/NativeInstrumentEditor.h"
#include "NativeInstrumentTests.h"
#include "Phase1AuditTests.h"
#include "Phase2Tests.h"
#include "UI/HeaderBar.h"
#include "UI/NavigationRail.h"
#include "UI/StatusBar.h"
#include "UI/SettingsTabs.h"
#include "UI/SettingsNavigator.h"
#include "Pages/HardwareChannelsPage.h"
#include "Pages/ApprovedSettingsPages.h"
#include "UI/LiveBank.h"
#include "Pages/ApprovedAppearancePage.h"
#include "UI/ApprovedStyle.h"
#include "Pages/SettingsCategoryPages.h"
#include "Phase3Tests.h"
#include "Phase3AuditTests.h"
#include "UI/WorkspaceManager.h"
class Main : public Component, private Timer, private KeyListener, private ScrollBar::Listener {
 // PH12: vertical page scroll for short screens (see resized)
 static constexpr int pageMinHeight=500;int pageScrollY=0;ScrollBar pageScroll{true};
 void scrollBarMoved(ScrollBar*,double start)override{const int y=roundToInt(start);if(y!=pageScrollY){pageScrollY=y;resized();}}
 void scrollPageBy(int dy){if(pageScroll.isVisible()){pageScrollY=std::max(0,pageScrollY+dy);resized();}}
 void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w)override{scrollPageBy(roundToInt(-w.deltaY*120.f));}
 public: int pageScrollForTest()const{return pageScroll.isVisible()?pageScrollY:-1;} void scrollPageForTest(int dy){scrollPageBy(dy);} private:
 int speechHoldTicks=0;bool repeatPlayback=false,repeatStarted=false;String projectName{"Untitled project"};
 int sidebarMode=0,lastShownSidebarMode=0,monitorMode=1;bool assetsShown=true,assetsExplicit=false;TextButton instrumentEditor{"Open MIDI / instrument editor"};Label instrumentInfo;
 static File monitorPreferenceFile(){return Engine::deviceSettingsFile().getSiblingFile("monitor.state");}
 void setMonitorMode(int value,bool persist=true){monitorMode=jlimit(0,2,value);monitor.setCompact(monitorMode!=0);headerBar.setMonitorMode(monitorMode);if(persist){auto f=monitorPreferenceFile();if(f.getParentDirectory().createDirectory().wasOk())f.replaceWithText(String(monitorMode));}resized();}
 static File stripWidthPreferenceFile(){return Engine::deviceSettingsFile().getSiblingFile("mixer-strip-width.state");}
 // 4A.1 (owner, 2026-12-17): navigation starts collapsed to icons. A new file name lets that default apply once
 // to existing installs; the operator's later choice is remembered as before.
 static File sidebarPreferenceFile(){return Engine::deviceSettingsFile().getSiblingFile("navigation-layout-v2.state");}
 void wireRailControls(){navigationRail.onModeRequest=[this](int m){setSidebarMode(m);};railEdgeTab.onClick=[this]{setSidebarMode(lastShownSidebarMode);};addChildComponent(railEdgeTab);}
 void setSidebarMode(int mode,bool persist=true){sidebarMode=jlimit(0,2,mode);if(sidebarMode!=2)lastShownSidebarMode=sidebarMode;
  navigationRail.setDisplayMode(sidebarMode);navigationRail.setVisible(sidebarMode!=2);headerBar.setSidebarMode(sidebarMode);
  if(persist){auto f=sidebarPreferenceFile();if(f.getParentDirectory().createDirectory().wasOk())f.replaceWithText(String(sidebarMode));}
  resized();}
 void cycleMonitor(){setMonitorMode((monitorMode+1)%3);}
 void toggleAssetBrowser(){assetsShown=!browser.isVisible();assetsExplicit=assetsShown;resized();}
 void toggleSidebarVisibility(){setSidebarMode(sidebarMode==2?lastShownSidebarMode:2);}
 // Thin tab on the window's left edge while navigation is hidden; click to bring it back.
 struct RailEdgeTab final:Component,SettableTooltipClient{std::function<void()> onClick;RailEdgeTab(){setMouseCursor(MouseCursor::PointingHandCursor);setTooltip("Show navigation (Ctrl/Cmd+B)");setTitle("Show navigation");}
  void paint(Graphics& g)override{g.fillAll(isMouseOver()?PulseTheme::railCard:PulseTheme::rail);g.setColour(PulseTheme::railDivider);g.drawVerticalLine(getWidth()-1,0,(float)getHeight());
   auto c=getLocalBounds().toFloat().getCentre();Path p;p.startNewSubPath(c.x-2,c.y-5);p.lineTo(c.x+2,c.y);p.lineTo(c.x-2,c.y+5);g.setColour(isMouseOver()?PulseTheme::accent:PulseTheme::muted);g.strokePath(p,PathStrokeType(1.6f,PathStrokeType::curved,PathStrokeType::rounded));}
  void mouseEnter(const MouseEvent&)override{repaint();}void mouseExit(const MouseEvent&)override{repaint();}
  void mouseUp(const MouseEvent& e)override{if(contains(e.getPosition())&&onClick)onClick();}
 } railEdgeTab;
 Rectangle<int> arrangementHeader;
 SettingsPage settingsPage;bool settingsConnected=false;
 static File uiPreferenceFile(){return Engine::deviceSettingsFile().getSiblingFile("workspace-ui.xml");}
 String saveUiPreferences(){
  XmlElement xml("PulseStudioUI");
  xml.setAttribute("sidebar",sidebarMode);xml.setAttribute("browser",assetsShown);xml.setAttribute("inspector",inspectorShown);
  xml.setAttribute("detailed",details.getToggleState());xml.setAttribute("narrow",narrowStrips.getToggleState());xml.setAttribute("autosave",autosave.getToggleState());
  xml.setAttribute("lowGraphics",PulseTheme::lowGraphics);
  xml.setAttribute("updateCandidates",settingsPage.updateCandidatesEnabled());xml.setAttribute("updateAtStartup",settingsPage.updateAtStartupEnabled());
  xml.setAttribute("mixMode",mode.getSelectedId());auto file=uiPreferenceFile();
  if(file.getParentDirectory().createDirectory().failed())return "Could not create the preferences folder.";
  return file.replaceWithText(xml.toString())?"Preferences saved.":"Could not save preferences.";
 }
 void loadUiPreferences(){
  auto file=uiPreferenceFile();if(!file.existsAsFile()||file.getSize()>4096)return;
  auto xml=XmlDocument::parse(file);if(!xml||!xml->hasTagName("PulseStudioUI"))return;
  setSidebarMode(xml->getIntAttribute("sidebar",1),false);
  assetsShown=xml->getBoolAttribute("browser",true);assetsExplicit=assetsShown;
  inspectorShown=xml->getBoolAttribute("inspector",false);
  settingsPage.setUpdatePreferences(xml->getBoolAttribute("updateCandidates",false),xml->getBoolAttribute("updateAtStartup",false));
  if(settingsPage.updateAtStartupEnabled())Timer::callAfterDelay(10000,[safe=Component::SafePointer<Main>(this)]{if(safe)safe->settingsPage.checkForUpdatesQuietly();});
  PulseTheme::lowGraphics=xml->getBoolAttribute("lowGraphics",false);
  details.setToggleState(xml->getBoolAttribute("detailed",false),dontSendNotification);narrowStrips.setToggleState(xml->getBoolAttribute("narrow",false)&&!details.getToggleState(),dontSendNotification);
  autosave.setToggleState(xml->getBoolAttribute("autosave",false),dontSendNotification);
  int savedMode=xml->getIntAttribute("mixMode",1);if(savedMode>=1&&savedMode<=4)mode.setSelectedId(savedMode,sendNotificationSync);
 }
 void connectSettingsIfNeeded(){
  if(settingsConnected)return;settingsConnected=true;
  addAndMakeVisible(settingsPage);settingsPage.setVisible(false);
  settingsPage.onAppearance=[this](int value){PulseTheme::lowGraphics=value==2;if(PulseTheme::lowGraphics)pulse::chrome::cache().clear();if(auto* top=getTopLevelComponent())top->repaint();};
  settingsPage.onNavigation=[this](int value){setSidebarMode(value);};settingsPage.themeHeight=[this](int w){return approvedAppearance.preferredHeight(w);};
  settingsPage.onDensity=[this](int value){details.setToggleState(value==2,dontSendNotification);narrowStrips.setToggleState(value==3,dontSendNotification);resized();};
  settingsPage.onInspector=[this](int value){inspectorShown=value==1;resized();};
  settingsPage.onBrowser=[this](int value){assetsShown=value==1;assetsExplicit=assetsShown;resized();};
  settingsPage.onMixMode=[this](int value){mode.setSelectedId(value,sendNotificationSync);};
  settingsPage.onAutosave=[this](bool value){autosave.setToggleState(value,dontSendNotification);if(autosave.onClick)autosave.onClick();};
  settingsPage.onRecover=[this]{if(recover.onClick)recover.onClick();};
  settingsPage.onSave=[this]{return saveUiPreferences();};
  settingsPage.updater.safeToRun=[this]{return e.canChangeLatencyMode();};
  settingsPage.onUpdatePreferences=[this]{saveUiPreferences();};
  settingsPage.onQuitForUpdate=[]{if(auto* app=JUCEApplicationBase::getInstance())app->systemRequestedQuit();};
  analyticsPage.busName=[this](int i){return juce::isPositiveAndBelow(i,B)?customNames[(size_t)i]:String("Bus");};
  if(watchDevices)loadUiPreferences();
  if(watchDevices)e.latencyCache.setFile(Engine::deviceSettingsFile().getSiblingFile("plugin-latency.xml"));   /* P3A-11 */
  if(watchDevices){auto groupFile=Engine::deviceSettingsFile().getSiblingFile("navigation-groups.state");if(groupFile.existsAsFile()&&groupFile.getSize()<16){auto value=groupFile.loadFileAsString().trim();if(value.isNotEmpty()&&value.containsOnly("0123456789")&&value.getIntValue()<=15)navigationRail.setExpandedGroups((unsigned)value.getIntValue());}navigationRail.onGroupsChanged=[](unsigned mask){auto f=Engine::deviceSettingsFile().getSiblingFile("navigation-groups.state");if(f.getParentDirectory().createDirectory().wasOk())f.replaceWithText(String((int)mask));};}
 }
 // ---- Phase 3 centralized Settings ----
 static int workspaceForCategory(int c){using C=pulse::settings::Category;switch((C)c){case C::AudioDevices:return (int)Workspace::AudioDevices;case C::Routing:case C::MonitorMixes:return (int)Workspace::Routing;case C::Advanced:return (int)Workspace::SoundGrid;default:return (int)Workspace::Settings;}}
 int categoryForWorkspace(int w)const{using C=pulse::settings::Category;if(w==(int)Workspace::AudioDevices)return (int)C::AudioDevices;if(w==(int)Workspace::SoundGrid)return (int)C::Advanced;
  if(w==(int)Workspace::Routing)return matrix.currentTab()==4?(int)C::MonitorMixes:(int)C::Routing;return workspaceForCategory(settingsCategory)==(int)Workspace::Settings?settingsCategory:(int)C::General;}
 bool settingsOpen()const{return WorkspaceManager::isSettingsSection(workspaces.index());}
 void openSettings(int c){using C=pulse::settings::Category;c=jlimit(0,pulse::settings::categoryCount-1,c);
  if(settingsDetached){settingsCategory=c;if(c==(int)C::Routing)routingLegacyTab=-1;if(c==(int)C::MonitorMixes)matrix.showTab(4);else if(c==(int)C::Routing&&matrix.currentTab()==4)matrix.showTab(0);   /* P3A-08: the window shows it; the main workspace stays */
   layoutDetachedSettings();refreshSettingsPages(true);if(settingsWindow&&!settingsWindow->isVisible())settingsWindow->setVisible(true);return;}
  if(!settingsOpen())settingsReturn=workspaces.index();settingsCategory=c;if(c==(int)C::Routing)routingLegacyTab=-1;
  if(c==(int)C::MonitorMixes)matrix.showTab(4);else if(c==(int)C::Routing&&matrix.currentTab()==4)matrix.showTab(0);
  workspaces.select(workspaceForCategory(c));rackButton.setToggleState(false,dontSendNotification);resized();refreshSettingsPages(true);}
 void closeSettings(){if(settingsDetached){dockSettings(false);return;}int back=settingsReturn;if(WorkspaceManager::isSettingsSection(back))back=(int)Workspace::Mixer;workspaces.select(back);resized();}
 void toggleSettings(){if(settingsDetached){if(settingsWindow){settingsWindow->setVisible(true);settingsWindow->toFront(true);}return;}   /* P3A-08: gear / Ctrl+, raise the Settings window */if(settingsOpen())closeSettings();else openSettings(settingsCategory);}
 // ---- P3A-08: Settings in a separate, resizable, modeless window ----
 // The same navigator and the same page objects move into the window (no second configuration system, no copy of any
 // setting). The main window keeps its workspace, meters and transport, and stays fully usable. Detaching, resizing,
 // switching categories and closing are message-thread component moves only: the audio device is never touched.
 struct SettingsHost:Component{std::function<void()> onLayout;void resized()override{if(onLayout)onLayout();}
  void paint(Graphics& g)override{g.fillAll(pulse::look::c(0xff111317));}};
 struct SettingsWindow:DocumentWindow{std::function<void()> onCloseRequest;
  SettingsWindow():DocumentWindow("Pulse Studio Settings",pulse::look::c(0xff111317),DocumentWindow::closeButton|DocumentWindow::minimiseButton,true){setUsingNativeTitleBar(true);setResizable(true,false);setResizeLimits(minWidth,minHeight,8192,8192);}
  void closeButtonPressed()override{if(onCloseRequest)onCloseRequest();}
  static constexpr int minWidth=720,minHeight=460;};
 SettingsHost settingsHost;std::unique_ptr<SettingsWindow> settingsWindow;bool settingsDetached=false;Component* detachedPage=nullptr;Label detachedTitle,detachedDescription;
 // Checkpoint 10: workspaces and Settings pages without their own approved image keep their layout and functions and
 // share the approved palette, cards and control style (UI/ApprovedStyle.h). Display only.
 int approvedStyleApplied=-1;
 void applyApprovedStyle(){const bool a=stripStyle==4;pulseui::approvedCards()=a;
  const std::array<Component*,19> pages{{&settingsNav,&dashboard,&aiPage,&instrumentsPage,&mastering,&analyticsPage,&scenes,&setlist,&externalPage,&audioDevicePage,&matrix,&settingsPage,&inputConfig,&outputConfig,&midiPage,&pluginSettings,&recordingSettings,&performancePage,&shortcutsPage}};
  const bool changed=approvedStyleApplied!=(a?1:0);approvedStyleApplied=a?1:0;
  for(auto* p:pages)if(changed||(a&&p->isVisible()))pulse::approvedui::styleTree(*p,a);
  if(changed)for(auto* p:pages)p->repaint();}
 bool approvedRoutingShown()const{return stripStyle==4&&routingLegacyTab<0&&matrix.currentTab()!=4;}
 Component* pageForCategory(int c){using C=pulse::settings::Category;const bool a=stripStyle==4;switch((C)c){case C::General:case C::Appearance:return &settingsPage;case C::AudioDevices:return &audioDevicePage;case C::InputConfig:return a?(Component*)&approvedIo:&inputConfig;
   case C::OutputConfig:return a?(Component*)&approvedIo:&outputConfig;case C::Midi:return &midiPage;case C::Routing:return approvedRoutingShown()?(Component*)&approvedRouting:&matrix;case C::MonitorMixes:return &matrix;case C::Plugins:return &pluginSettings;case C::Recording:return &recordingSettings;
   case C::Performance:return &performancePage;case C::Shortcuts:return &shortcutsPage;case C::Advanced:return &externalPage;}return nullptr;}
 bool settingsWindowOpen()const{return settingsDetached&&settingsWindow!=nullptr&&settingsWindow->isVisible();}
 void detachSettings(){using C=pulse::settings::Category;if(settingsDetached){if(settingsWindow)settingsWindow->toFront(true);return;}
  const int c=settingsCategory;const bool wasOpen=settingsOpen();int back=wasOpen?settingsReturn:workspaces.index();if(WorkspaceManager::isSettingsSection(back))back=(int)Workspace::Mixer;
  settingsDetached=true;settingsNav.setDetached(true);detachedPage=nullptr;
  for(auto* l:{&detachedTitle,&detachedDescription})settingsHost.addAndMakeVisible(l);PulseTheme::style(detachedTitle,15,true);detachedDescription.setColour(Label::textColourId,PulseTheme::muted);
  settingsHost.onLayout=[this]{layoutDetachedSettings();};settingsHost.addAndMakeVisible(settingsNav);
  workspaces.select(back);   // the main window goes back to its production workspace at once
  if(!settingsWindow){settingsWindow=std::make_unique<SettingsWindow>();settingsWindow->onCloseRequest=[this]{dockSettings(false);};}
  settingsWindow->setContentNonOwned(&settingsHost,false);
  const auto area=getScreenBounds().isEmpty()?Rectangle<int>(80,80,1100,720):getScreenBounds().reduced(60).withSizeKeepingCentre(std::min(1100,std::max(SettingsWindow::minWidth,getWidth()-120)),std::min(760,std::max(SettingsWindow::minHeight,getHeight()-120)));
  settingsWindow->setBounds(area);settingsCategory=c;if(c==(int)C::MonitorMixes)matrix.showTab(4);
  settingsWindow->setVisible(true);resized();layoutDetachedSettings();refreshSettingsPages(true);}
 // Moves the navigator and the page back into the main window. reopen: show them there (the Dock button).
 void dockSettings(bool reopen){if(!settingsDetached)return;settingsDetached=false;settingsNav.setDetached(false);
  if(detachedPage){addChildComponent(detachedPage);detachedPage->setVisible(false);detachedPage=nullptr;}
  addChildComponent(settingsNav);settingsHost.onLayout=nullptr;
  if(settingsWindow){settingsWindow->setVisible(false);settingsWindow->clearContentComponent();}
  if(reopen)openSettings(settingsCategory);else resized();}
 void layoutDetachedSettings(){if(!settingsDetached)return;using C=pulse::settings::Category;auto r=settingsHost.getLocalBounds().reduced(8);if(r.isEmpty())return;
  settingsNav.setVisible(true);settingsNav.setActive(settingsCategory);settingsNav.setBounds(r.removeFromLeft(r.getWidth()>=1000?SettingsNavigator::preferredWidth:SettingsNavigator::narrowWidth));r.removeFromLeft(8);
  auto head=r.removeFromTop(30);detachedTitle.setText(pulse::settings::name(settingsCategory),dontSendNotification);detachedDescription.setText(pulse::settings::description(settingsCategory),dontSendNotification);
  detachedTitle.setBounds(head.removeFromLeft(std::min(head.getWidth(),220)));detachedDescription.setBounds(head);r.removeFromTop(4);
  auto* page=pageForCategory(settingsCategory);
  if(page!=detachedPage){if(detachedPage){addChildComponent(detachedPage);detachedPage->setVisible(false);}detachedPage=page;if(page)settingsHost.addAndMakeVisible(page);}
  if(!page)return;page->setVisible(true);page->setBounds(r);
  if(page==&settingsPage){approvedAppearance.persistEnabled=watchDevices;settingsPage.setThemePanel(stripStyle==4?&approvedAppearance:nullptr);settingsPage.setSection(settingsCategory==(int)C::Appearance?1:0);settingsPage.refresh(sidebarMode,details.getToggleState(),inspectorShown,assetsShown,autosave.getToggleState(),mode.getSelectedId(),PulseTheme::lowGraphics,narrowStrips.getToggleState());}
  if(page==&approvedIo||page==&approvedRouting)page->resized();
  if(page==&inputConfig||page==&outputConfig||page==&midiPage||page==&pluginSettings||page==&recordingSettings||page==&performancePage||page==&shortcutsPage)page->resized();}
 void refreshSettingsPages(bool force=false){if(!settingsOpen()&&!settingsDetached)return;if(inputConfig.isVisible())inputConfig.refresh(force);if(outputConfig.isVisible())outputConfig.refresh(force);if(approvedIo.isVisible())approvedIo.refresh();if(approvedRouting.isVisible())approvedRouting.refresh(force);
  if(force||++settingsTick%8==0){if(midiPage.isVisible())midiPage.refresh();if(pluginSettings.isVisible())pluginSettings.refresh();if(recordingSettings.isVisible())recordingSettings.refresh();if(performancePage.isVisible())performancePage.refresh();}}
 bool keyPressed(const KeyPress& key,Component*)override{if(key.getModifiers().isCommandDown()&&key.getKeyCode()==','){toggleSettings();return true;}if(key==KeyPress::escapeKey&&settingsOpen()&&dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent())==nullptr){closeSettings();return true;}if(key.getModifiers().isCommandDown()&&!key.getModifiers().isShiftDown()&&(key.getKeyCode()=='b'||key.getKeyCode()=='B')){toggleSidebarVisibility();return true;}if(key.getModifiers().isCommandDown()&&key.getModifiers().isShiftDown()&&(key.getKeyCode()=='m'||key.getKeyCode()=='M')){cycleMonitor();return true;}if(timelineArrangement.isShowing()&&dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent())==nullptr&&timelineArrangement.handleEditKey(key))return true;if(timelineArrangement.isShowing()&&dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent())==nullptr&&!key.getModifiers().isCommandDown()&&!key.getModifiers().isAltDown()){const auto c=key.getTextCharacter();if(c=='m'||c=='M'){timelineArrangement.addMarkerAtPlayhead();return true;}if(c=='['){timelineArrangement.gotoPreviousMarker();return true;}if(c==']'){timelineArrangement.gotoNextMarker();return true;}}if(!view.isShowing()||dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent())!=nullptr)return false;const bool cmd=key.getModifiers().isCommandDown();const int k=key.getKeyCode();if(cmd&&(k=='t'||k=='T')&&!key.getModifiers().isShiftDown()){addTrack.onClick();return true;}if(chosenStrip!=nullptr){if(cmd&&(k=='r'||k=='R')){chosenStrip->name.showEditor();return true;}if(cmd&&(k=='c'||k=='C')){clipboard=readSettings(*chosenStrip);return true;}if(cmd&&(k=='v'||k=='V')){pasteSettings(*chosenStrip);return true;}if(cmd&&(k=='d'||k=='D')){duplicateSettings(*chosenStrip);return true;}if(k==KeyPress::deleteKey){confirmDelete(*chosenStrip);return true;}}return false;}
 Engine e;pulse::aimix::Host aiMix{e};pulse::promix::Host proMix{e,aiMix};   /* Phase 5: modes, analysis, processing, quality (ProMixHost.h) */pulse::DeviceMonitor deviceMonitor{e};pulse::launch::CueLauncher launcher{e};bool watchDevices=true;Component::SafePointer<DialogWindow> deviceDialog; DashboardPage dashboard{e}; BrowserPanel browser; SetlistPanel setlist{e}; Label subtitle, deviceMetrics, workspaceDescription; MonitorPanel monitor{e}; Label sectionTitle, settingsText, masterLabel; TextButton firstBank{"<"}, nextBank{">"}; ArrangementView arrangement{e}; TextButton details{"Details"},trackMenu{"Tracks"},busToggle{"Buses"};bool busesExpanded=false,inspectorShown=false;   // PH12 unified mixer: the Inspector starts collapsed
int mixerBank=0;TextButton inputsBank{"Inputs"},busesBank{"Buses"},allBank{"All"},inspectorToggle{"Inspector ON"},channelAdd{"+ Channel"},dcaButton{"DCA"},narrowStrips{"Narrow"};Component::SafePointer<Strip> chosenStrip;struct TrackSettings {float gain=.25f,pan=0,hp=0,ratio=1,threshold=-18;int source=-1,right=-1,bus=3,role=1;std::uint32_t colour=0xffb6c8d9u;bool autoColour=true,valid=false;String name;};TrackSettings clipboard; Label transportTime; bool timelineMixAvailable=false; OwnedArray<Strip> strips; struct TrackBank:Component{std::function<void()> onContext;void mouseDown(const MouseEvent& ev)override{if(ev.mods.isPopupMenu()&&onContext)onContext();}} bank; Viewport view; Label workspaceInfo; std::array<TextButton,WorkspaceManager::count> tabs; WorkspaceManager workspaces; Label title,status,routeStatus; TextButton setup{"Device"},open{"Import"},play{"Play"},stop{"Stop"},rec{"Rec WAV"},end{"End rec"}; Slider master; int busPage=0; TextButton prevBus{"< Buses"},nextBus{"Buses >"}; Label busPageLabel; std::array<Slider,B> busSliders; std::array<Label,B> busLabels; std::array<String,B> customNames; TextButton renameBus{"Rename bus"}; ComboBox busChoice; TextButton saveProject{"Save"},loadProject{"Load"}; TextButton loadEffect{"Load FX"}, bypassEffect{"Bypass M1"}; ComboBox mode; Label modeLabel; std::unique_ptr<FileChooser> chooser; RoutingPage matrix{e,strips,customNames}; ScenePanel scenes; Label integrationInfo; HeaderBar headerBar; NavigationRail navigationRail; StatusBar statusBar; SettingsTabs settingsTabs; /* Phase 3 centralized Settings window */ SettingsNavigator settingsNav; HardwareChannelsPage inputConfig{e,true},outputConfig{e,false};ApprovedAppearancePage approvedAppearance; int approvedBankHeight=0;   /* approved compact bank height in the Mixer (0 = fills) */ApprovedIoPage approvedIo{e};ApprovedRoutingPage approvedRouting{e,strips};int routingLegacyTab=-1;   /* approved UI: Input / Output and Routing (checkpoint 7); a legacy routing tab is shown from Sections */ MidiDevicesPage midiPage{e}; PluginSettingsPage pluginSettings{e}; RecordingSettingsPage recordingSettings{e}; PerformancePage performancePage{e}; ShortcutsPage shortcutsPage; int settingsCategory=0,settingsReturn=2,shownLayoutSerial=-1,settingsTick=0; bool textEditorsNormalised=false; MixerPage mixerPage; AudioDevicePage audioDevicePage{e,deviceMonitor}; BroadcastPage broadcastPage{e}; AIEngineerPage aiPage{e,strips}; AnalyticsPage analyticsPage{e}; ChannelInspector inspector{strips,e};Viewport inspectorScroll; ExternalAudioPage externalPage{e}; PluginRackPanel rackPanel{e,strips,customNames};AutoMixPanel mixerAi{aiMix,{pulse::aimix::Target::FOH,pulse::aimix::Target::FohBuses}},broadcastAi{aiMix,{pulse::aimix::Target::Broadcast,pulse::aimix::Target::BroadcastBuses}},engineerAi{aiMix,{pulse::aimix::Target::Broadcast,pulse::aimix::Target::FOH,pulse::aimix::Target::BroadcastBuses,pulse::aimix::Target::FohBuses}};TextButton aiMixButton{"AI Mix"}; TextButton addTrack{"+ Audio channel"},deleteTrack{"Delete channel"},trackTools{"DCA / Tracks"};Component::SafePointer<DialogWindow> trackDialog,timelineDialog;TextButton timelineButton{"Timeline"},autosave{"Idle autosave"},recover{"Recover last snapshot"};Label recoveryStatus;double lastSnapshot=0;Label trackCount;TextButton rackButton{"Inserts"},backToMixer{"< Back to Mixer"},masteringButton{"Master FX"},recordInputs{"Record inputs"},stopInputs{"Stop inputs"}; Label recordInfo; MasteringPanel mastering{e,customNames};OwnedArray<ConsoleOutputStrip> outputStrips;
public:
 // Main window hit-testing for the Figma header window controls (Pulse Design Bridge).
 juce::Component::WindowControlKind windowControlAt(juce::Point<int> p)const{return headerBar.getBounds().contains(p)?headerBar.windowControlAt(p-headerBar.getPosition()):juce::Component::WindowControlKind::client;}
 InstrumentsPage instrumentsPage{e};bool instrumentsConnected=false;
 struct ArrangementDivider final:Component{std::function<void()> begin;std::function<void(int)> drag;std::function<void()> toggle;bool approved=false,collapsed=false,moved=false;   /* approved UI: the divider is the collapsible "Mixer" header (click toggles, drag resizes) */
  ArrangementDivider(){setMouseCursor(MouseCursor::UpDownResizeCursor);setWantsKeyboardFocus(true);setTitle("Mixer");setDescription("Show or hide the arrangement mixer; drag to resize");}
  bool keyPressed(const KeyPress& k)override{if(approved&&toggle&&(k==KeyPress::spaceKey||k==KeyPress::returnKey)){toggle();return true;}return false;}
  void mouseUp(const MouseEvent&)override{if(approved&&!moved&&toggle)toggle();moved=false;}
  void paint(Graphics& g)override{if(approved){g.fillAll(PulseTheme::bgPrimary);g.setColour(PulseTheme::border);g.drawHorizontalLine(0,0.f,(float)getWidth());if(hasKeyboardFocus(false)){g.setColour(PulseTheme::accent);g.drawRect(getLocalBounds(),1);}
   const float cx=26.f,cy=getHeight()/2.f;Path v;if(collapsed){v.startNewSubPath(cx-2.5f,cy-5.f);v.lineTo(cx+2.5f,cy);v.lineTo(cx-2.5f,cy+5.f);}else{v.startNewSubPath(cx-5.f,cy-2.5f);v.lineTo(cx,cy+2.5f);v.lineTo(cx+5.f,cy-2.5f);}
   g.setColour(PulseTheme::icon);g.strokePath(v,PathStrokeType(1.7f,PathStrokeType::curved,PathStrokeType::rounded));g.setColour(PulseTheme::text);g.setFont(PulseTheme::font(17.f));g.drawText("Mixer",52,0,200,getHeight(),Justification::centredLeft,false);return;}
   g.fillAll(pulse::look::c(0xff202328));g.setColour(pulse::look::c(0xff718490));g.fillRoundedRectangle(getLocalBounds().toFloat().withSizeKeepingCentre(42.f,2.f),1.f);}void mouseDown(const MouseEvent&)override{if(begin)begin();}void mouseDrag(const MouseEvent& ev)override{if(approved&&(collapsed||std::abs(ev.getDistanceFromDragStartY())<3)&&!moved)return;moved=true;if(drag)drag(ev.getDistanceFromDragStartY());}} arrangementDivider;double arrangementShare=.70,arrangementDragStart=.70;bool arrangementMasterShown=false;   /* approved Arrangement: Mixer header share; Master strip is a Section (off, as in the design) */int arrangementAvailable=1;
 ArrangementDevicePanel arrangementDevicePanel;
 MasterSpectrum masterSpectrum{e.masterSpectrum};MainStereoMaster mainMaster{e,master};
 TimelineArrangementPage timelineArrangement{e};
 ArrangementMixer arrangementMix{e,timelineArrangement};
 TextButton timelineMixToggle{"Timeline tracks"};
 bool mixerShowsTimeline=false,arrangementShowsTimeline=true;
 TextButton arrangementToggle{"Stem playback"},arrangementMixerToggle{"Hide mixer"};bool arrangementUiConnected=false,showAlignedStems=false,arrangementMixerHidden=false;
 ~Main()override{stopTimer();e.mainChannelName=nullptr;musicInstrumentLookup()=nullptr;musicAudition()=nullptr;musicTempo()=nullptr;if(watchDevices)pulse::pluginsafety::endSession();if(timelineDialog!=nullptr){if(auto* p=dynamic_cast<TimelineEditor*>(timelineDialog->getContentComponent()))p->shutdown();timelineDialog->exitModalState(0);}if(trackDialog!=nullptr){if(auto* p=dynamic_cast<TrackControlPanel*>(trackDialog->getContentComponent()))p->shutdown();trackDialog->exitModalState(0);}e.trackRecorder.stop();}
 // Sample inserts and two instrument channels for the strip-style captures (display only; nothing is processed).
 struct SampleInsert final:AudioPluginInstance{String n;explicit SampleInsert(String name):AudioPluginInstance(BusesProperties().withInput("In",AudioChannelSet::stereo()).withOutput("Out",AudioChannelSet::stereo())),n(std::move(name)){}
  const String getName()const override{return n;}void prepareToPlay(double,int)override{}void releaseResources()override{}void processBlock(AudioBuffer<float>&,MidiBuffer&)override{}double getTailLengthSeconds()const override{return 0;}
  bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool hasEditor()const override{return false;}AudioProcessorEditor* createEditor()override{return nullptr;}
  int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
  void getStateInformation(MemoryBlock&)override{}void setStateInformation(const void*,int)override{}void fillInPluginDescription(PluginDescription& d)const override{d.name=n;d.pluginFormatName="Sample";}};
 bool prepareStripStyleSample(){
  if(watchDevices||strips.size()<11)return false;
  auto put=[this](int ch,int slot,const char* n,bool bypassed){auto& x=e.channelInserts[(size_t)ch].slots[(size_t)slot];x.plugin=std::make_unique<SampleInsert>(n);x.bypass=bypassed;};
  put(0,0,"Gate",false);put(0,1,"EQ 4-band",false);put(1,0,"EQ 4-band",false);put(1,1,"Compressor",true);put(3,0,"Bass Amp",false);put(7,0,"De-esser",false);e.masterInserts.slots[0].plugin=std::make_unique<SampleInsert>("Bus Glue");e.masterInserts.slots[0].bypass=false;put(7,1,"Compressor",false);put(7,2,"Vocal Reverb Send",false);
  strips[4]->name.setText("Grand Piano",dontSendNotification);strips[4]->c.source=pulse::LiveInstrument::inputFor(0);strips[4]->c.rightSource=pulse::LiveInstrument::inputFor(0)+1;
  strips[5]->name.setText("Warm Pad",dontSendNotification);strips[5]->c.source=pulse::LiveInstrument::inputFor(1);strips[5]->c.rightSource=pulse::LiveInstrument::inputFor(1)+1;
  strips[10]->name.setText("Pastor Handheld Mic",dontSendNotification);for(int k:{4,5})strips[k]->instrumentName=[](int slot){return String(slot==0?"Grand Piano":"Warm Pad");};
  for(auto* s:strips)s->refreshInserts();return true;}
 void stripWidthForCapture(int w){narrowStrips.setToggleState(w==1,dontSendNotification);details.setToggleState(w==2,dontSendNotification);for(auto* s:strips)s->setDetailed(w==2);resized();}
 void narrowMixerForCapture(bool on){narrowStrips.setToggleState(on,dontSendNotification);if(on&&!strips.isEmpty())selectStrip(*strips[0]);resized();timerCallback();}
 void selectWorkspaceForCapture(int i){rackButton.setToggleState(false,dontSendNotification);masteringButton.setToggleState(false,dontSendNotification);workspaces.select(i==WorkspaceManager::count?13:i==WorkspaceManager::count+1?15:i);resized();timerCallback();}
 void reportLaunchSafety(const pulse::pluginsafety::LaunchReport& r){
  if(r.crashedPlugin.isEmpty()&&!r.previousRunEnded)return;
  String text;if(r.crashedPlugin.isNotEmpty())text<<r.crashedPlugin<<" stopped Pulse Studio while loading and has been quarantined. Projects that use it will open with that slot empty.\n\n";
  if(r.previousRunEnded)text<<"Pulse Studio did not close normally last time. The next project you open will load with every plugin bypassed (safe mode). Re-enable plugins one at a time in Plugin Manager.";
  MessageManager::callAsync([text]{AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Plugin safety",text.trim());});
 }
 void reportProjectSafety(){
  auto& n=pulse::pluginsafety::notices();const bool safe=pulse::pluginsafety::bypassOnNextLoad().exchange(false);
  if(e.skipsMasterDelay())n.add("Low latency skips delayed Main master effects in this project. Saved bypass settings are unchanged. Select Compensated to hear those effects and their delay.");
  if(safe)n.add("Safe mode: every plugin in this project was loaded bypassed after an unexpected exit. Re-enable them one at a time in Plugin Manager.");
  if(!n.isEmpty()&&watchDevices)AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"Project opened with plugin changes",n.joinIntoString("\n\n"));
  lastSafetyNotices=n;n.clear();
 }
 StringArray lastSafetyNotices;
 // AI Engineer per-channel FFT: captured one channel at a time by the audio callback,
 // analysed on the message thread, cached and fed into the suggestion rules.
 bool testAiSpectrum(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<2)return fail(__LINE__);
  for(int i=0;i<e.channelCount();++i){e.ch[(size_t)i].source=i<2?i:-1;e.ch[(size_t)i].rightSource=-1;e.ch[(size_t)i].mute=false;}
  e.analyzeMix=true;
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> a(256),b(256),l(256),r(256);const float* ins[2]{a.data(),b.data()};float* outs[2]{l.data(),r.data()};
  double phase=0;bool ok=true;
  auto block=[&]{for(int i=0;i<256;++i){a[(size_t)i]=.3f*(float)std::sin(6.283185307179586*100.0*(phase+i)/48000.0);b[(size_t)i]=.2f*(float)std::sin(6.283185307179586*6000.0*(phase+i)/48000.0);}
   phase+=256;e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});};
  int maxBusy=0;
  for(int k=0;k<200&&(!aiPage.spectrumForTest(0)||!aiPage.spectrumForTest(1));++k){block();aiPage.serviceSpectraForTest();maxBusy=std::max(maxBusy,e.channelCapture.busy()?1:0);}
  const auto* r0=aiPage.spectrumForTest(0);const auto* r1=aiPage.spectrumForTest(1);
  pulse::testLogLine("AI spectrum: ch0 "+String(r0?r0->share(1,1):-1.f,3)+" in 80-160 Hz, ch1 "+String(r1?r1->share(7,7):-1.f,3)+" in 5-10 kHz, analysed "+String((int)aiPage.spectraAnalysedForTest()));
  if(!r0||!r1||r0->share(1,1)<.9f||r1->share(7,7)<.9f)ok=false;
  // Only channels with signal are captured; results reach the engine bands and the rules' inputs.
  if(ok&&(aiPage.spectrumForTest(2)||e.ch[0].bandEnergy[0].load()<=e.ch[0].bandEnergy[2].load()||e.ch[1].bandEnergy[2].load()<=e.ch[1].bandEnergy[0].load()))ok=false;
  if(ok){const auto m=aiPage.measureForTest();if(m.size()<2||!m[0].hasSpectrum||!m[1].hasSpectrum||m.size()>2&&m[2].hasSpectrum)ok=false;}
  // Fresh results are reused: no new captures within the rest interval.
  if(ok){const auto before=aiPage.spectraAnalysedForTest();for(int k=0;k<10;++k){block();aiPage.serviceSpectraForTest();}if(aiPage.spectraAnalysedForTest()!=before)ok=false;}
  // Analysis off: nothing is captured.
  e.analyzeMix=false;aiPage.refresh(1);if(e.channelCapture.busy())ok=false;
  e.audioDeviceStopped();
  return ok||fail(__LINE__);
 }
 // AI Control Room: command -> plan (Preview) -> review (reject rows) -> Apply -> Undo; live approval; console changes.
 bool testAiControlRoom(){
  using namespace pulse::mixai;using namespace pulse::mixai::commands;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<4)return fail(__LINE__);
  auto& room=aiPage.controlRoom;
  for(int i=0;i<strips.size();++i){strips[i]->lock.setToggleState(false,dontSendNotification);strips[i]->hp.setValue(0,sendNotificationSync);strips[i]->ratio.setValue(1,sendNotificationSync);strips[i]->c.deessThreshold=-80.f;strips[i]->c.mute=false;strips[i]->name.setText("Ch "+String(i+1),dontSendNotification);strips[i]->role.setSelectedId(general,sendNotificationSync);}
  strips[0]->name.setText("Lead",dontSendNotification);strips[0]->role.setSelectedId(leadVocal,sendNotificationSync);
  strips[1]->name.setText("Bass",dontSendNotification);strips[1]->role.setSelectedId(bass,sendNotificationSync);
  room.measure=[&]{std::vector<ChannelMetrics> v;for(auto* st:strips){ChannelMetrics m;m.name=st->name.getText().toStdString();m.role=st->role.getSelectedId();m.peak=.5f;m.meanSquare=.01f;m.band={1,1,3};m.fader=st->c.gain.load();m.highPassHz=st->c.hp.load();m.deEssDb=st->c.deessThreshold.load();m.locked=st->lock.getToggleState();v.push_back(m);}return v;};
  room.processors=[]{return std::vector<Processor>{{"Pulse Master","Pulse","Mastering",false}};};
  e.enabled=false;e.transport.stop();e.limiterEnabled=false;const float hp0=strips[0]->c.hp.load(),ratio0=strips[0]->c.ratio.load();
  // Preview changes nothing.
  const auto& plan=room.previewCommand("tighten the vocals");
  if(plan.changes.size()<3||strips[0]->c.hp.load()!=hp0||strips[0]->c.ratio.load()!=ratio0)return fail(__LINE__);
  for(auto& c:plan.changes)if(c.channel!=0||c.target!="Lead")return fail(__LINE__);
  // Review: reject the de-esser; Apply makes only the accepted changes (through the strip controls).
  int deEss=-1;for(int i=0;i<(int)plan.changes.size();++i)if(plan.changes[(size_t)i].param==Param::deEssDb)deEss=i;if(deEss<0)return fail(__LINE__);
  room.toggle(deEss);const int accepted=room.currentPlan().acceptedCount();
  if(room.applyPlan(false)!=accepted||std::abs(strips[0]->c.hp.load()-90.f)>.5f||std::abs((float)strips[0]->hp.getValue()-90.f)>.5f||strips[0]->c.ratio.load()<2.9f||strips[0]->c.deessThreshold.load()!=-80.f)return fail(__LINE__);
  // Undo restores the previous values.
  if(!room.undo()||std::abs(strips[0]->c.hp.load()-hp0)>.01f||std::abs(strips[0]->c.ratio.load()-ratio0)>.01f||room.canUndo())return fail(__LINE__);
  // Live console: no change without approval; approved changes go through.
  e.enabled=true;room.previewCommand("compress the bass");
  if(room.applyPlan(false)!=0||strips[1]->c.ratio.load()!=1.f)return fail(__LINE__);
  if(room.applyPlan(true)<1||std::abs(strips[1]->c.ratio.load()-4.f)>.01f)return fail(__LINE__);
  room.undo();e.enabled=false;if(strips[1]->c.ratio.load()!=1.f)return fail(__LINE__);
  // The console changed after Preview (channel renamed): that change is skipped, not misapplied.
  room.previewCommand("compress the bass");strips[1]->name.setText("Synth",dontSendNotification);
  if(room.applyPlan(false)!=0||strips[1]->c.ratio.load()!=1.f)return fail(__LINE__);
  strips[1]->name.setText("Bass",dontSendNotification);
  // Locked channels are left alone.
  strips[0]->lock.setToggleState(true,dontSendNotification);if(!room.previewCommand("vocal processing").changes.empty())return fail(__LINE__);strips[0]->lock.setToggleState(false,dontSendNotification);
  // Mastering: limiter and ceiling; installed mastering plugin recommended, not loaded.
  const auto& m=room.previewCommand("master to -14 LUFS");
  bool recommended=false;for(auto& n:m.notes)recommended|=n.find("Pulse Master")!=std::string::npos;if(!recommended)return fail(__LINE__);
  if(room.applyPlan(false)<1||!e.limiterEnabled.load()||std::abs(e.limiterCeiling.load()+1.f)>.01f)return fail(__LINE__);
  room.undo();if(e.limiterEnabled.load())return fail(__LINE__);
  // Unrecognised request: explained, nothing to apply.
  if(room.previewCommand("hello").error.empty()||room.applyPlan(false)!=0)return fail(__LINE__);
  return true;
 }
 bool testAiEngineer(){
  using namespace pulse::mixai;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<8)return fail(__LINE__);
  auto metrics=[&]{std::vector<ChannelMetrics> v;for(auto* st:strips){ChannelMetrics m;m.name=st->name.getText().toStdString();m.role=st->role.getSelectedId();m.peak=.01f;m.band={1,1,1};m.fader=st->c.gain.load();m.highPassHz=st->c.hp.load();m.trimDb=st->c.trimDb.load();v.push_back(m);}return v;};
  auto v=metrics();v[0].peak=.98f;v[7].role=leadVocal;v[7].band={6,3,1};
  for(auto* st:strips)st->lock.setToggleState(false,dontSendNotification);
  const float trimBefore=strips[0]->c.trimDb.load(),hpBefore=(float)strips[7]->hp.getValue();
  MasterMetrics master;master.active=true;master.truePeakDb=0.f;master.limiterOn=false;e.limiterEnabled=false;
  aiPage.analyse(v,master,2.0);const auto list=aiPage.suggestions();
  auto find=[&](Action a,int ch)->const Suggestion*{for(auto& x:list)if(x.action==a&&x.channel==ch)return &x;return nullptr;};
  auto* clip=find(Action::setTrim,0);auto* hpf=find(Action::setHighPass,7);auto* lim=find(Action::enableLimiter,-1);
  if(!clip||!hpf||!lim)return fail(__LINE__);
  const auto clipCopy=*clip,hpfCopy=*hpf,limCopy=*lim;
  aiPage.setModeForTest(1);if(aiPage.applySuggestion(clipCopy)||strips[0]->c.trimDb.load()!=trimBefore)return fail(__LINE__);   // Manual: display only
  aiPage.setModeForTest(2);
  if(!aiPage.applySuggestion(clipCopy)||std::abs(strips[0]->c.trimDb.load()-clipCopy.value)>1e-4f)return fail(__LINE__);
  if(!aiPage.undoLast()||strips[0]->c.trimDb.load()!=trimBefore||aiPage.undoLast())return fail(__LINE__);                      // one-step undo
  if(!aiPage.applySuggestion(hpfCopy)||std::abs((float)strips[7]->hp.getValue()-hpfCopy.value)>1e-4f||std::abs(strips[7]->c.hp.load()-hpfCopy.value)>1e-4f)return fail(__LINE__);
  if(!aiPage.undoLast()||std::abs((float)strips[7]->hp.getValue()-hpBefore)>1e-4f)return fail(__LINE__);
  if(!aiPage.applySuggestion(limCopy)||!e.limiterEnabled.load()||!aiPage.undoLast()||e.limiterEnabled.load())return fail(__LINE__);
  strips[0]->lock.setToggleState(true,dontSendNotification);if(aiPage.applySuggestion(clipCopy))return fail(__LINE__);              // locked strip
  strips[0]->lock.setToggleState(false,dontSendNotification);
  auto stale=clipCopy;stale.channel=1;if(aiPage.applySuggestion(stale))return fail(__LINE__);                                        // target no longer matches
  auto noAction=clipCopy;noAction.action=Action::none;if(aiPage.applySuggestion(noAction))return fail(__LINE__);
  return true;
 }
 // Crash-safe hosting on Arrangement track racks: same output as in-process, a hung helper is
 // stopped after 8 late render blocks, export refuses to drop an effect, project round trip.
 bool testSandboxTimeline(){
  using pulse::sandbox::SandboxedPlugin;using pulse::sandbox::TestSandboxEffect;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  String error;
  auto session=[](std::unique_ptr<AudioPluginInstance> fx){pulse::TimelineSession m;pulse::TimelineTrack t;t.name="Synth";t.notes.push_back({0,48000*4,69,.8f});
   t.inserts=std::make_shared<pulse::InsertRack>();t.inserts->slots[0].plugin=std::move(fx);t.inserts->visibleSlots=1;m.tracks.push_back(t);return m;};
  auto render=[&](pulse::TimelineSource& src,int blocks){AudioBuffer<float> all(2,512*blocks),b(2,512);src.setNextReadPosition(0);
   for(int k=0;k<blocks;++k){b.clear();src.getNextAudioBlock({&b,0,512});for(int c=0;c<2;++c)all.copyFrom(c,k*512,b,c,0,512);}return all;};
  auto make=[&](std::unique_ptr<AudioPluginInstance> fx)->std::unique_ptr<pulse::TimelineSource>{
   auto src=pulse::TimelineSource::create(e.formats,session(std::move(fx)),error);if(!src)return nullptr;src->enableTrackEffects();src->prepareToPlay(512,pulse::timelineRate);return src;};
  // 1. Same result as the in-process effect.
  auto local=std::make_unique<TestSandboxEffect>("gain");local->getParameters()[0]->setValue(.75f);
  auto remote=SandboxedPlugin::create(TestSandboxEffect::description("gain"),pulse::timelineRate,512,error);if(!remote)return fail(__LINE__);
  remote->getParameters()[0]->setValue(.75f);auto* remoteRaw=remote.get();
  auto a=make(std::move(local)),b=make(std::move(remote));if(!a||!b)return fail(__LINE__);
  const auto ra=render(*a,20),rb=render(*b,20);
  for(int c=0;c<2;++c)for(int i=0;i<ra.getNumSamples();++i)if(std::abs(ra.getSample(c,i)-rb.getSample(c,i))>1e-6f)return fail(__LINE__);
  if(ra.getMagnitude(0,0,ra.getNumSamples())<.01f||remoteRaw->lateBlocks()!=0||remoteRaw->stopped())return fail(__LINE__);
  // 2. Export (offline policy) succeeds with a healthy helper.
  auto wav=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-sandbox-timeline.wav");wav.deleteFile();
  if(!pulse::renderTimelineWav(*b,wav,{},error)||!wav.existsAsFile())return fail(__LINE__);wav.deleteFile();
  // 3. A hung helper: late blocks pass audio through, and after 8 in a row the effect is stopped.
  auto hung=SandboxedPlugin::create(TestSandboxEffect::description("hang"),pulse::timelineRate,512,error);if(!hung)return fail(__LINE__);
  auto* hungRaw=hung.get();auto h=make(std::move(hung));auto dry=make(nullptr);if(!h||!dry)return fail(__LINE__);
  const auto t0=Time::getMillisecondCounterHiRes();const auto rh=render(*h,12);const double ms=Time::getMillisecondCounterHiRes()-t0;
  pulse::testLogLine("hung track effect: 12 blocks in "+String(ms,1)+" ms, late "+String((int)hungRaw->lateBlocks())+", stalled "+String(hungRaw->stalled()?"yes":"no"));
  if(!hungRaw->stalled()||hungRaw->crashed())return fail(__LINE__);
  const auto rd=render(*dry,12);
  for(int i=8*512;i<12*512;++i)if(std::abs(rh.getSample(0,i)-rd.getSample(0,i))>1e-6f)return fail(__LINE__);      // dry after the stop
  // 4. Export refuses a stopped effect instead of silently leaving it out.
  if(pulse::renderTimelineWav(*h,wav,{},error)||error.isEmpty()||wav.existsAsFile())return fail(__LINE__);
  // 5. Engine: crash-safe loading on a track rack, saved and restored with the project.
  pulse::TimelineSession m;pulse::TimelineTrack t;t.name="Synth";t.notes.push_back({0,48000,69,.8f});m.tracks.push_back(t);
  if(e.setTimeline(m,0).isNotEmpty())return fail(__LINE__);
  const int rack=e.timelineRackIndex(0);const auto desc=TestSandboxEffect::description("gain");
  if(const auto r=e.changeInsertDescription(rack,0,&desc,true);r.isNotEmpty()){pulse::testLogLine("track sandbox load: "+r);return fail(__LINE__);}
  if(!dynamic_cast<SandboxedPlugin*>(e.rackAt(rack).slots[0].plugin.get()))return fail(__LINE__);
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-sandbox-timeline.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return fail(__LINE__);
  {auto xml=XmlDocument::parse(file);bool flagged=false;if(xml)for(auto* x:xml->getChildIterator())if(auto* tr=x->getChildByName("TrackInserts"))(void)tr;
   const auto text=file.loadFileAsString();flagged=text.contains("<Effect")&&text.contains("sandbox=\"1\"");if(!flagged)return fail(__LINE__);}
  if(e.changeInsertDescription(rack,0,nullptr).isNotEmpty())return fail(__LINE__);
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty())return fail(__LINE__);
  if(!dynamic_cast<SandboxedPlugin*>(e.rackAt(e.timelineRackIndex(0)).slots[0].plugin.get()))return fail(__LINE__);
  file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
  return true;
 }
 bool testSandboxProject(){
  using pulse::sandbox::SandboxedPlugin;using pulse::sandbox::TestSandboxEffect;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  const int master=e.rackCount();const auto desc=TestSandboxEffect::description("gain");
  if(e.changeInsertDescription(master,0,&desc,true).isNotEmpty())return fail(__LINE__);
  auto* sb=dynamic_cast<SandboxedPlugin*>(e.rackAt(master).slots[0].plugin.get());if(!sb||sb->getParameters().size()!=1)return fail(__LINE__);
  sb->getParameters()[0]->setValue(.75f);
  // Push the parameter change through one processed block so the helper holds it, then save.
  {juce::AudioBuffer<float> b(2,256);b.clear();juce::MidiBuffer m;sb->prepareToPlay(48000,256);for(int i=0;i<5;++i)sb->processBlock(b,m);}
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-sandbox-test.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return fail(__LINE__);
  {auto xml=XmlDocument::parse(file);auto* plugins=xml?xml->getChildByName("Plugins"):nullptr;if(!plugins||!plugins->getChildElement(0)||!plugins->getChildElement(0)->getBoolAttribute("sandbox"))return fail(__LINE__);}
  if(e.changeInsertDescription(master,0,nullptr).isNotEmpty()||e.rackAt(master).slots[0].plugin)return fail(__LINE__);
  loadProjectFrom(file);
  auto* back=dynamic_cast<SandboxedPlugin*>(e.rackAt(e.rackCount()).slots[0].plugin.get());
  if(!back||lastLoadError.isNotEmpty())return fail(__LINE__);
  juce::MemoryBlock st;back->getStateInformation(st);float v=0;if(st.getSize()!=sizeof v)return fail(__LINE__);std::memcpy(&v,st.getData(),sizeof v);
  if(std::abs(v-.75f)>1e-6f)return fail(__LINE__);
  e.changeInsertDescription(e.rackCount(),0,nullptr);file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
  return true;
 }
 // Quantized cue launches: engine block split + jump, message-thread actions,
 // cancel on stop, and the Setlist stage "Start cue" path.
 // Quantized transitions across tempo and meter changes, the click, and project recall.
 bool testTempoTransitions(){
  using pulse::launch::Quantize;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-tempo-test.wav");file.deleteFile();
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-tempo-test.pulse");project.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(file.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*40);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> zero(256),l(256),r(256);const float* ins[2]{zero.data(),zero.data()};float* outs[2]{l.data(),r.data()};
  auto block=[&]{const double p=e.transport.getCurrentPosition();e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});if(e.transport.isPlaying()&&e.transport.getCurrentPosition()==p)Thread::sleep(2);};
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  [&]{
   if(!e.load(file))return (void)done(__LINE__);
   // 120 bpm 4/4 for bars 1-2 (4 s), 60 bpm 3/4 from bar 3 (3 s bars), 180 bpm 4/4 from bar 5.
   e.projectBpm=120;e.projectBeats=4;e.setTempoChanges({});
   if(!e.setTempoChange(3,60,3)||!e.setTempoChange(5,180,4)||e.setTempoChange(1,90,4)||e.setTempoChange(6,500,4))return (void)done(__LINE__);
   const auto map=e.tempo();
   if(std::abs(map.secondsAtBar(3)-4.0)>1e-12||std::abs(map.secondsAtBar(4)-7.0)>1e-12||std::abs(map.secondsAtBar(5)-10.0)>1e-12)return (void)done(__LINE__);
   // Constant-tempo behaviour before the first change is unchanged.
   if(std::abs(pulse::launch::boundaryAfter(3.1,map,Quantize::Bar)-pulse::launch::boundaryAfter(3.1,120.0,4,Quantize::Bar))>0)return (void)done(__LINE__);
   // Next bar from 4.5 s is bar 4 at 7.0 s (not 6.0 s at the old tempo); the jump lands on the exact sample.
   launcher.setQuantize(Quantize::Bar);e.transport.setPosition(4.5);e.transport.start();
   if(!launcher.launch({"Bridge",20.0,-1,nullptr})||std::abs(launcher.pendingTime()-7.0)>1e-9||launcher.pendingText()!="Bridge at bar 4")return (void)done(__LINE__);
   double before=0;for(int k=0;k<6000;++k){before=e.transport.getCurrentPosition();block();if(e.transport.getCurrentPosition()>=19.0)break;}
   const int split=(int)std::ceil((7.0-before)*48000-1e-6);const double after=e.transport.getCurrentPosition();
   if(before>7.0||after<20.0-1e-9||after>20.0+(256-split)/48000.0+1.5/48000)return (void)done(__LINE__);
   launcher.pollForTest();if(launcher.isPending())return (void)done(__LINE__);
   // Beats follow each segment; a tempo change is itself a boundary.
   launcher.setQuantize(Quantize::Beat);e.transport.stop();e.transport.setPosition(9.9);e.transport.start();
   if(!launcher.launch({"Hit",-1,-1,nullptr})||std::abs(launcher.pendingTime()-10.0)>1e-9)return (void)done(__LINE__);
   launcher.cancel();e.transport.stop();e.transport.setPosition(10.1);e.transport.start();
   if(!launcher.launch({"Hit",-1,-1,nullptr})||std::abs(launcher.pendingTime()-(10.0+1.0/3.0))>1e-9)return (void)done(__LINE__);
   launcher.cancel();e.transport.stop();
   // Click: beats at 60 bpm in bar 3 (4.0, 5.0 ...), nothing at 4.5 s where the old tempo had a beat.
   e.playbackClick=true;e.transport.setPosition(4.4);e.transport.start();double at45=0,at50=0;
   for(int k=0;k<2000&&e.transport.getCurrentPosition()<5.2;++k){const double p=e.transport.getCurrentPosition();block();if(e.transport.getCurrentPosition()==p)continue;
    for(int i=0;i<256;++i){const double t=p+i/48000.0;if(t>=4.5&&t<4.516)at45=std::max(at45,(double)std::abs(l[(size_t)i]));if(t>=5.0&&t<5.016)at50=std::max(at50,(double)std::abs(l[(size_t)i]));}}
   e.transport.stop();e.playbackClick=false;
   pulse::testLogLine("tempo map click: peak at 4.5 s "+String(at45,6)+", at 5.0 s "+String(at50,6));
   if(at45>1e-6||at50<1e-4)return (void)done(__LINE__);
   // Project: version 16 with a TempoMap; reopening restores it; a project without one is constant.
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   {auto x=XmlDocument::parse(project);if(!x||x->getIntAttribute("version")!=16||!x->getChildByName("TempoMap"))return (void)done(__LINE__);}
   e.setTempoChanges({});loadProjectFrom(project);
   if(!(e.tempo()==map))return (void)done(__LINE__);
   {auto x=XmlDocument::parse(project);x->removeChildElement(x->getChildByName("TempoMap"),true);x->setAttribute("version",15);if(!x->writeTo(project))return (void)done(__LINE__);}
   loadProjectFrom(project);if(e.tempoChanges.count!=0)return (void)done(__LINE__);
   // A malformed tempo map rejects the project instead of loading wrong timing.
   if(!e.setTempoChange(3,60,3)||saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   {auto x=XmlDocument::parse(project);x->getChildByName("TempoMap")->getChildElement(0)->setAttribute("bpm",9999);if(!x->writeTo(project))return (void)done(__LINE__);}
   e.setTempoChanges({});loadProjectFrom(project);if(e.tempoChanges.count!=0)return (void)done(__LINE__);
  }();
  e.transport.stop();e.setTempoChanges({});e.setTransportSource(nullptr);e.audioDeviceStopped();file.deleteFile();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 bool testCueLaunch(){
  using pulse::launch::Quantize;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-cue-test.wav");file.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(file.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*40);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> zero(256),l(256),r(256);const float* ins[2]{zero.data(),zero.data()};float* outs[2]{l.data(),r.data()};
  // Blocks run faster than real time; when the read-ahead thread has not caught up the
  // transport holds still, so give it a moment instead of spinning.
  auto block=[&]{const double p=e.transport.getCurrentPosition();e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});if(e.transport.isPlaying()&&e.transport.getCurrentPosition()==p)Thread::sleep(2);};
  auto playUntil=[&](double t){for(int k=0;k<48000*120/256&&e.transport.getCurrentPosition()<t;++k)block();};
  e.projectBpm=120;e.projectBeats=4;bool ok=true;
  auto done=[&](int line){ok=false;return fail(line);};
  [&]{
   if(!e.load(file))return (void)done(__LINE__);
   // Stopped: launch acts now, nothing pending.
   launcher.setQuantize(Quantize::Bar);
   if(launcher.launch({"Verse",10.0,-1,nullptr})||launcher.isPending()||std::abs(e.transport.getCurrentPosition()-10.0)>1e-3)return (void)done(__LINE__);
   // Playing, next bar: boundary 4.0 s; the block that crosses it jumps at the exact sample.
   e.transport.setPosition(3.1);e.transport.start();
   if(!launcher.launch({"Chorus",20.0,-1,nullptr})||!launcher.isPending()||std::abs(launcher.pendingTime()-4.0)>1e-9)return (void)done(__LINE__);
   if(launcher.pendingText()!="Chorus at bar 3")return (void)done(__LINE__);
   double before=0;for(int k=0;k<4000;++k){before=e.transport.getCurrentPosition();block();if(e.transport.getCurrentPosition()>=19.0)break;}
   const int split=(int)std::ceil((4.0-before)*48000-1e-6);
   const double expected=20.0+(256-split)/48000.0;
   // The transport is at the target the moment the block ends. Audio resumes once the
   // read-ahead thread has the new position (usually the next block); until then the
   // transport waits rather than skipping ahead. Count that refill in real-time steps.
   const double after=e.transport.getCurrentPosition();
   if(before>4.0||after<20.0-1e-9||after>expected+1.5/48000)return (void)done(__LINE__);
   int refill=0;while(refill<50&&e.transport.getCurrentPosition()<=after+1e-9){Thread::sleep(5);block();++refill;}
   pulse::testLogLine("cue jump at "+String(before,4)+" s: landed "+String(after,6)+" s, audio resumed after "+String(refill)+" block(s)");
   if(refill>=50)return (void)done(__LINE__);
   launcher.pollForTest();if(launcher.isPending()||e.launchCue.armed())return (void)done(__LINE__);
   // Action only (scene recall style): no jump, the action waits for the beat and the poll.
   launcher.setQuantize(Quantize::Beat);bool fired=false;
   const double t0=e.transport.getCurrentPosition();
   if(!launcher.launch({"Scene 1",-1,-1,[&]{fired=true;}}))return (void)done(__LINE__);
   const double beat=launcher.pendingTime();if(beat<=t0||beat-t0>0.5+1e-9)return (void)done(__LINE__);
   launcher.pollForTest();if(fired)return (void)done(__LINE__);
   playUntil(beat+0.001);launcher.pollForTest();
   if(!fired||launcher.isPending()||e.transport.getCurrentPosition()<beat)return (void)done(__LINE__);
   // End of section: uses the given section end; then Stop cancels it.
   launcher.setQuantize(Quantize::Section);fired=false;
   const double end=e.transport.getCurrentPosition()+3.0;
   if(!launcher.launch({"Outro",30.0,end,[&]{fired=true;}})||std::abs(launcher.pendingTime()-end)>1e-9)return (void)done(__LINE__);
   e.transport.stop();launcher.pollForTest();
   if(launcher.isPending()||e.launchCue.armed()||fired)return (void)done(__LINE__);
   // A new launch replaces the queued one; only the latest fires.
   e.transport.start();launcher.setQuantize(Quantize::Bar);bool first=false,second=false;
   launcher.launch({"A",-1,-1,[&]{first=true;}});launcher.launch({"B",-1,-1,[&]{second=true;}});
   playUntil(launcher.pendingTime()+0.001);launcher.pollForTest();
   if(first||!second)return (void)done(__LINE__);
   e.transport.stop();
   // Setlist stage: the first Start cue loads and starts; a second cue on the
   // same song is queued to the next bar and jumps there.
   setlist.addSongForTest(file,{{"Intro",1},{"Chorus",9}});setlist.setStage(true);
   setlist.selectSongForTest(0,0);setlist.startCueForTest();
   if(!e.transport.isPlaying()||e.transport.getCurrentPosition()>0.1)return (void)done(__LINE__);
   e.transport.setPosition(5.0);setlist.selectSongForTest(0,1);setlist.startCueForTest();
   if(!launcher.isPending()||std::abs(launcher.pendingTime()-6.0)>1e-9||launcher.pendingLabel()!="Chorus")return (void)done(__LINE__);
   playUntil(16.0);launcher.pollForTest();
   if(launcher.isPending()||e.transport.getCurrentPosition()<16.0||e.transport.getCurrentPosition()>16.5)return (void)done(__LINE__);
   // Immediate timing on the same song jumps at once.
   launcher.setQuantize(Quantize::Immediate);setlist.selectSongForTest(0,0);setlist.startCueForTest();
   if(launcher.isPending()||e.transport.getCurrentPosition()>0.01)return (void)done(__LINE__);
  }();
  launcher.cancel();e.transport.stop();e.setTransportSource(nullptr);e.audioDeviceStopped();e.launchQuantize=0;file.deleteFile();
  return ok;
 }
 // Broadcast timeline automation: Write/Touch/Read through the page tick, project
 // round trip and validation, and undoing automatic rides.
 // Tempo-relative Broadcast lanes: recording in Write mode, playback after tempo and meter changes,
 // transport jumps, scene recall in Read mode, the lane editor toggle, project round trip and
 // refusal of a bad flag; time-based lanes are unchanged by tempo changes.
 bool testTempoBroadcastAutomation(){
  using pulse::bcauto::Mode;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture())return fail(__LINE__);
  auto wavFile=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-bctempo-test.wav");wavFile.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(wavFile.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*40);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-bctempo-test.pulse");project.deleteFile();
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto gainDb=[&](int i){return Decibels::gainToDecibels(e.broadcastChannel(i).broadcastGain.load(),-60.f);};
  auto setDb=[&](int i,float db){e.broadcastChannel(i).broadcastGain=Decibels::decibelsToGain(db,-60.f);};
  auto& A=e.broadcastAutomation;
  [&]{
   if(!e.load(wavFile))return (void)done(__LINE__);
   e.projectBpm=120;e.projectBeats=4;e.setTempoChanges({});broadcastPage.tickForTest();if(e.broadcastChannelCount()<2)return (void)done(__LINE__);
   A.clearAll();e.broadcastMixAutomation.clearAll();
   // Channel 1 follows tempo (set from the lane editor), channel 2 stays time-based.
   {AutomationLaneEditor editor(e,[](int i){return "CH "+String(i+1);});editor.setSize(800,400);editor.selectTarget(1);if(!editor.setFollowTempo(true)||!A.tempoRelative(0)||A.tempoRelative(1))return (void)done(__LINE__);}
   // Write a ride over bars 3-5 (4..8 s at 120 bpm) on both channels; a jump back to 2 s mid-way starts a new pass.
   e.broadcastAutomationMode=(int)Mode::Write;e.transport.start();
   for(int k=0;k<=40;++k){const double t=4.0+k*0.1;e.transport.setPosition(t);setDb(0,-30.f+20.f*k/40.f);setDb(1,-30.f+20.f*k/40.f);broadcastPage.tickForTest();}
   e.transport.setPosition(2.0);setDb(0,-40.f);setDb(1,-40.f);broadcastPage.tickForTest();
   e.broadcastAutomationMode=(int)Mode::Read;broadcastPage.tickForTest();
   if(A.writing(0)||!A.has(0)||std::abs(A.lane(0)->points.back().t-4.0)>1e-6)return (void)done(__LINE__);    /* stored in bars */
   float db;bool mute;if(!A.valueAt(0,6.0,db,mute)||std::abs(db+20.f)>.05f)return (void)done(__LINE__);      /* the jump did not erase the ride */
   // Tempo change from bar 2 to 60 bpm: bar 4 (the middle of the ride) is now at 10 s.
   if(!e.setTempoChange(2,60.0,4))return (void)done(__LINE__);
   setDb(0,0.f);setDb(1,0.f);e.transport.setPosition(10.0);broadcastPage.tickForTest();
   if(std::abs(gainDb(0)+20.f)>.2f||std::abs(gainDb(1)+10.f)>.2f)return (void)done(__LINE__);   /* channel 2 holds its last time-based value */
   e.transport.setPosition(6.0);broadcastPage.tickForTest();if(std::abs(gainDb(0)+30.f)>.2f||std::abs(gainDb(1)+20.f)>.2f)return (void)done(__LINE__);
   // Meter change at bar 4 (3/4): bar 5 (end of the ride) at 13 s.
   if(!e.setTempoChange(4,60.0,3))return (void)done(__LINE__);
   e.transport.setPosition(13.0);broadcastPage.tickForTest();if(std::abs(gainDb(0)+10.f)>.2f)return (void)done(__LINE__);
   // Transport jumps land on the right bar at once.
   e.transport.setPosition(10.0);broadcastPage.tickForTest();if(std::abs(gainDb(0)+20.f)>.2f)return (void)done(__LINE__);
   // Scene recall in Read: the scene sets the fader, the lane takes over at the next step.
   setDb(0,-3.f);broadcastPage.captureSceneForTest(3);setDb(0,-50.f);broadcastPage.recallSceneForTest(3);
   if(std::abs(gainDb(0)+3.f)>.2f)return (void)done(__LINE__);
   broadcastPage.tickForTest();if(std::abs(gainDb(0)+20.f)>.2f)return (void)done(__LINE__);
   e.transport.stop();
   // Project round trip keeps the flag, the bar positions and the tempo map.
   const auto stored=A.lane(0)->points;
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   {auto x=XmlDocument::parse(project);auto* sec=x?x->getChildByName("BroadcastAutomation"):nullptr;bool flag=false;if(sec)for(auto* y:sec->getChildIterator())flag|=y->getIntAttribute("channel",-1)==0&&y->getIntAttribute("tempo")==1;if(!flag)return (void)done(__LINE__);}
   A.clearAll();A.setTempoRelative(0,false);e.setTempoChanges({});loadProjectFrom(project);broadcastPage.tickForTest();
   if(!A.tempoRelative(0)||A.tempoRelative(1)||A.lane(0)->points!=stored||e.tempo().count!=2)return (void)done(__LINE__);
   e.broadcastAutomationMode=(int)Mode::Read;e.transport.start();e.transport.setPosition(10.0);broadcastPage.tickForTest();if(std::abs(gainDb(0)+20.f)>.2f)return (void)done(__LINE__);
   e.transport.stop();
   // A malformed flag is refused.
   {auto x=XmlDocument::parse(project);for(auto* y:x->getChildByName("BroadcastAutomation")->getChildIterator())if(y->hasAttribute("tempo"))y->setAttribute("tempo","yes");x->writeTo(project);}
   lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty()||!A.tempoRelative(0))return (void)done(__LINE__);
  }();
  e.transport.stop();A.clearAll();A.setTempoRelative(0,false);e.broadcastAutomationMode=0;e.setTempoChanges({});
  e.setTransportSource(nullptr);wavFile.deleteFile();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 // Broadcast bus compressor: page controls -> engine -> broadcast output and readout; saved with the project;
// old projects (no attributes) load with it off; the FOH mix is untouched.
 void captureRoutingFlow(bool& ok){
  // Approval screenshots of Routing > Buses & flow (no device, so the warnings say so): a subgroup, a direct-only bus,
  // a mono direct output, pre-fader sends and two stored presets.
  e.busOutput[0]=1;e.busOutput[5]=pulse::routing::toNone;e.busDirect[5].first=8;e.busDirect[2].first=10;e.busDirect[2].mono=true;
  e.auxSendPre[(size_t)(1*pulse::auxMixCount+1)]=true;e.auxSendPre[(size_t)(1*pulse::auxMixCount+2)]=true;e.fxSendPre[2]=true;
  e.storeRoutingPreset(0,"Sunday service");e.storeRoutingPreset(1,"Broadcast only");PNGImageFormat png;
  for(auto [w,h]:std::array<std::pair<int,int>,2>{{{1700,1000},{1360,800}}}){setSize(w,h);selectWorkspaceForCapture(3);matrix.showTab(3);resized();timerCallback();
   auto img=createComponentSnapshot(getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Routing-Flow-"+String(w)+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}
  matrix.showTab(0);}
 void captureMainMaster(){
  // Approval screenshots of the Main Stereo Master (no device): representative FOH meter and loudness values, limiter engaged.
  e.loudness.reset(48000.0);{std::vector<float> l(4800),r(4800);double ph=0;for(int k=0;k<300;++k){const float a=k%30<15?.18f:.3f;for(int i=0;i<4800;++i){l[(size_t)i]=a*(float)std::sin(ph);r[(size_t)i]=.92f*l[(size_t)i];ph+=2*MathConstants<double>::pi*180/48000.0;}e.loudness.process(l.data(),r.data(),4800);}}
  e.momentaryLufs=e.loudness.getMomentary();e.shortLufs=e.loudness.getShortTerm();e.integratedLufs=e.loudness.getIntegrated();e.estimatedTruePeak=.84f;
  e.limiterEnabled=true;e.limiterCeiling=-1.f;e.limiterReduction=2.2f;mainMaster.captureSample=true;
  for(auto [w,h]:std::array<std::pair<int,int>,2>{{{1700,1000},{1360,800}}}){setSize(w,h);selectWorkspaceForCapture(2);resized();
   for(int k=0;k<20;++k){e.masterLeft=.62f;e.masterRight=.55f;e.enabled=true;mainMaster.update();}
   auto img=createComponentSnapshot(getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-MainMaster-"+String(w)+".png");f.deleteFile();
   if(auto stream=f.createOutputStream())PNGImageFormat().writeImageToStream(img,*stream);}
  mainMaster.captureSample=false;e.enabled=false;e.masterLeft=0;e.masterRight=0;e.limiterEnabled=false;e.limiterReduction=0;
 }
 void captureBroadcastSetup(){selectWorkspaceForCapture((int)Workspace::Broadcast);
  // Representative on-air values for approval screenshots only (no device): the broadcast meters and loudness are fed
  // a synthetic programme through the real loudness meter; destination and monitor state are set as an operator would.
  const bool wasEnabled=e.enabled.load(),wasAvail=e.broadcastAvailable.load();const int wasPair=e.broadcastPair.load();
  e.broadcastLoudness.reset(48000.0);{std::vector<float> l(4800),r(4800);double ph=0;for(int k=0;k<300;++k){const float a=k%40<20?.12f:.25f;for(int i=0;i<4800;++i){l[(size_t)i]=a*(float)std::sin(ph);r[(size_t)i]=.9f*l[(size_t)i];ph+=2*MathConstants<double>::pi*220/48000.0;}e.broadcastLoudness.process(l.data(),r.data(),4800);}}
  e.broadcastShortLufs=e.broadcastLoudness.getShortTerm();e.broadcastIntegratedLufs=e.broadcastLoudness.getIntegrated();e.broadcastMomentaryLufs=e.broadcastLoudness.getMomentary();
  e.broadcastLeftPeak=.56f;e.broadcastRightPeak=.5f;e.broadcastTruePeakEstimate=.79f;e.broadcastLimiterReductionDb=1.8f;e.broadcastProgramPeakL=.56f;e.broadcastProgramPeakR=.5f;
  e.broadcastPair=1;e.broadcastAvailable=true;e.enabled=true;e.destinations[0].active=true;e.destinations[0].peakL=.5f;e.destinations[0].peakR=.45f;e.destinations[1].mute=true;
  e.destinations[0].name="Main stream encoder";e.destinations[1].name="Overflow room";e.destinations[2].name="Recorder";
  e.broadcastDynamicsEnabled=true;e.broadcastEqEnabled=true;e.broadcastGlueCurrentDb=2.4f;
  for(int k=0;k<20;++k)broadcastPage.refresh();
  auto shot=[this](const String& name){broadcastPage.refresh();auto img=createComponentSnapshot(getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Broadcast-"+name+".png");f.deleteFile();FileOutputStream o(f);PNGImageFormat().writeImageToStream(img,o);};
  const char* names[]={"Outputs","ControlRoom","Processing","SignalFlow","Diagnostics"};
  for(int sz=0;sz<2;++sz){setSize(sz?1360:1700,sz?800:1000);resized();
   for(int k=0;k<5;++k){broadcastPage.dockForTest().show((BroadcastDock::Section)k);resized();shot(String(names[k])+(sz?"-1360":"-1700"));}}
  e.enabled=wasEnabled;e.broadcastAvailable=wasAvail;e.broadcastPair=wasPair;e.destinations[0].active=false;e.destinations[1].mute=false;e.broadcastDynamicsEnabled=false;e.broadcastEqEnabled=false;
  for(int d=0;d<Engine::destinationCount;++d)e.destinations[(size_t)d].name=Engine::defaultDestinationName(d);e.broadcastLoudness.reset(48000.0);
  e.broadcastShortLufs=-100;e.broadcastIntegratedLufs=-100;e.broadcastMomentaryLufs=-100;e.broadcastLeftPeak=0;e.broadcastRightPeak=0;e.broadcastTruePeakEstimate=0;e.broadcastLimiterReductionDb=0;}
 // Program Master, Output Manager, Control Room and Processing controls -> engine; project save / recall;
 // AI loudness coordination with the Program Master output gain and the limiter.
// PH12 unified mixer: one strip geometry on both mixers, compact masters, collapsible Inspector; layout only.
bool testUnifiedMixer(){
  auto fail=[](int line){pulse::testLogLine("Assertion failed: Main.cpp:"+String(line));return false;};
  if(!growMixerForCapture(24))return fail(__LINE__);
  e.busOutput[1]=pulse::routing::toNone;
  for(auto* s:strips){s->c.gain=.3f;s->c.pan=-.25f;}
  const float g0=strips[3]->c.gain.load(),p0=strips[3]->c.pan.load();const int src0=strips[3]->c.source.load();
  for(int mode=0;mode<3;++mode){setMixerWidth(mode,false);setSize(1920,1009);selectSidebarForCapture(0);selectMonitorForCapture(2);selectWorkspaceForCapture(2);
   // Approved UI reflow (contract change, docs/APPROVED_UI_IMPLEMENTATION.md): Standard / Expanded strips narrow to fit the
   // bank beside the master, never below Compact; Compact keeps its pitch.
   const int pitch=stripStyle==4?approvedPitchNow:pulse::strip::pitchFor(mode);const int stripGap=stripStyle==4&&pulse::bridge::on()?pulse::bridge::stripGap():pulse::strip::gap;   /* design bridge: Figma 116 px strip on a 118 px pitch */
   if(mainStripWidthForTest()!=pitch-stripGap)return fail(__LINE__);
   if(pitch>pulse::strip::pitchFor(mode)||pitch<pulse::strip::pitchFor(0))return fail(__LINE__);
   // Every Main strip and bus strip: same fader and meter size.
   const auto f0=strips[0]->gain.getBounds(),m0=strips[0]->meterArea();
   for(auto* s:strips)if(s->gain.getBounds().getHeight()!=f0.getHeight()||s->gain.getY()!=f0.getY()||s->meterArea().getHeight()!=m0.getHeight()||s->meterArea().getWidth()!=m0.getWidth())return fail(__LINE__);
   mixerBank=2;resized();const int pitch2=stripStyle==4?approvedPitchNow:pitch;if(mainStripWidthForTest()!=pitch2-stripGap)return fail(__LINE__);for(int b=0;b<B;++b){auto* o=outputStrips[b];if(!o->isVisible())continue;if(o->getWidth()!=pitch2-stripGap||o->faderBoundsForTest().getHeight()!=f0.getHeight()||o->meterArea().getHeight()!=m0.getHeight())return fail(__LINE__);}
   mixerBank=0;resized();
   selectWorkspaceForCapture(6);const int bp=broadcastPage.approvedStripsForTest()?broadcastPage.approvedPitch:pitch;if(broadcastRowWidthForTest()!=bp-pulse::strip::gap)return fail(__LINE__);
   if(bp>pulse::strip::pitchFor(mode)||bp<pulse::strip::pitchFor(0))return fail(__LINE__);
   {const auto bf=broadcastPage.rowFaderForTest(0),bm=broadcastPage.rowMeterForTest(0);
    for(int i=1;i<std::min(20,e.broadcastChannelCount());++i)if(broadcastPage.rowFaderForTest(i).getHeight()!=bf.getHeight()||broadcastPage.rowMeterForTest(i).getHeight()!=bm.getHeight())return fail(__LINE__);
    // The same strip on both mixers: fader width and meter width match; the meter keeps the same offset from the fader.
    // Design bridge checkpoint (docs/DESIGN_BRIDGE.md): only the Main Mixer is converted; the Broadcast mixer keeps the
    // earlier approved strip until the owner accepts the bridge, so the two strips are compared only with it off.
    const bool sameStrip=!(stripStyle==4&&pulse::bridge::on());if(!sameStrip)pulse::testLogLine("unified: design bridge on, Broadcast keeps the earlier approved strip (Main Mixer checkpoint)");
    if(sameStrip&&(bp==pitch&&(bf.getWidth()!=f0.getWidth()||bm.getWidth()!=m0.getWidth())||bm.getY()-bf.getY()!=m0.getY()-f0.getY()||(bf.getHeight()-bm.getHeight())!=(f0.getHeight()-m0.getHeight())))return fail(__LINE__);
    pulse::testLogLine("unified "+String(pulse::strip::widthName(mode))+": strip "+String(pitch-stripGap)+" px, Main fader "+String(f0.getHeight())+" px, Broadcast fader "+String(bf.getHeight())+" px, visible Main "+String(fullyVisibleMainStripsForTest())+" / Broadcast "+String(broadcastVisibleForTest()));}
   broadcastPage.showBusesForTest(true);if(!(stripStyle==4&&pulse::bridge::on())&&broadcastPage.approvedPitch==pitch&&broadcastPage.busFaderForTest(0).getWidth()!=f0.getWidth())return fail(__LINE__);broadcastPage.showBusesForTest(false);}
  // Width is layout only: channel settings unchanged.
  if(strips[3]->c.gain.load()!=g0||strips[3]->c.pan.load()!=p0||strips[3]->c.source.load()!=src0)return fail(__LINE__);
  setMixerWidth(0,false);selectWorkspaceForCapture(2);
  // Masters: compact by default (136 px column since Phase 4A.1, owner 2026-12-17; was 170), More widens to about
  // 300 px; Inspector collapsed to 32 px by default.
  // Approved UI: the Master card is the strip width plus masterExtra (design/approved-ui/main-mixer.png; contract change).
  if(mainMaster.isExpanded()||!mainMaster.isVisible()||(stripStyle==4?mainMaster.getWidth()!=(pulse::bridge::on()?pulse::bridge::masterWidthFor(approvedPitchNow):approvedPitchNow-pulse::strip::gap+pulse::strip::masterExtra):(mainMaster.getWidth()<126||mainMaster.getWidth()>136)))return fail(__LINE__);
  // Approved UI: no collapsed Inspector tab (Sections > Inspector opens it; contract change), so the rail takes no width.
  if(inspectorShown||inspectorRailWidth!=(stripStyle==4?0:32)||mainMaster.getWidth()+inspectorRailWidth>204)return fail(__LINE__);
  const int before=fullyVisibleMainStripsForTest();
  /* approved: the Inspector panel is 28 % of the work area, 340-470 px (455 px at 1672 x 941, design/approved-ui/inspector.png; contract change) */
  inspectorShown=true;resized();if(inspectorRailWidth<(stripStyle==4?346:266)||inspectorRailWidth>(stripStyle==4?476:326)||fullyVisibleMainStripsForTest()>=before)return fail(__LINE__);
  inspectorShown=false;resized();if(fullyVisibleMainStripsForTest()!=before)return fail(__LINE__);   // space comes straight back
  mainMaster.onExpand();if(!mainMaster.isExpanded()||mainMaster.getWidth()<280||mainMaster.getWidth()>300)return fail(__LINE__);mainMaster.onExpand();if(mainMaster.isExpanded())return fail(__LINE__);
  selectWorkspaceForCapture(6);if(broadcastPage.approvedStripsForTest()?broadcastPage.programMasterWidthForTest()!=broadcastPage.approvedPitch-pulse::strip::gap+pulse::strip::masterExtra:(broadcastPage.programMasterWidthForTest()<160||broadcastPage.programMasterWidthForTest()>170))return fail(__LINE__);
  broadcastPage.expandProgramMasterForTest(true);if(broadcastPage.programMasterWidthForTest()<280||broadcastPage.programMasterWidthForTest()>300)return fail(__LINE__);broadcastPage.expandProgramMasterForTest(false);
  // Insert block: one toggle closes it on every strip of both mixers, and every fader stays the same length.
  // Approved UI: the insert block is a Section (off by default); show it on both mixers for this check.
  const auto sec0=mainSections,bsec0=broadcastSections;persistSections=false;mainSections.inserts=broadcastSections.inserts=true;applyStripSections();
  selectWorkspaceForCapture(2);const int openFader=strips[0]->gain.getHeight();
  strips[0]->inserts.onToggleAll(false);if(insertsOpen||strips[5]->inserts.open||broadcastPage.rowInsertsOpenForTest(0)||strips[0]->gain.getHeight()<(stripStyle==4?openFader:openFader+1)||strips[0]->gain.getHeight()!=strips[7]->gain.getHeight())return fail(__LINE__);   /* approved compact mixer (owner brief 2026-12-17): the bank shrinks instead, so the fader keeps its compact length (never shorter) */
  setInsertsOpen(true);if(strips[0]->gain.getHeight()!=openFader)return fail(__LINE__);
  mainSections=sec0;broadcastSections=bsec0;applyStripSections();persistSections=true;
  // Bus source line names the destination; a direct-out-only bus says so.
  if(outputStrips[1]->destinationText()!="Direct out only"||!outputStrips[0]->destinationText().contains("Main"))return fail(__LINE__);
  // Chips: physical source, mono; instrument and stereo are recognised.
  if(strips[0]->sourceKind()!=pulse::strip::SourceKind::Physical||strips[0]->isStereo())return fail(__LINE__);
  strips[1]->c.source=pulse::LiveInstrument::inputIndex;strips[1]->c.rightSource=pulse::LiveInstrument::inputIndex+1;if(strips[1]->sourceKind()!=pulse::strip::SourceKind::Instrument||!strips[1]->isStereo())return fail(__LINE__);
  // Inspector sections collapse individually and give back their height.
  /* the collapsible sections belong to the previous Inspector layout (other strip styles); the approved layout is covered by testApprovedUi */
  {const bool ap=inspector.approved;inspector.setApproved(false);const int h=inspector.layout(false);inspector.setSectionOpenForTest(2,false);const int h2=inspector.layout(false);inspector.setSectionOpenForTest(2,true);inspector.setApproved(ap);if(h2>=h)return fail(__LINE__);}
  return true;
}
bool testMainStereoMaster(){
  auto fail=[](int line){pulse::testLogLine("Assertion failed: Main.cpp:"+String(line));return false;};
  // Layout: visible at compact and expanded sizes beside the unchanged, pinned master strip; strips keep their place.
  // Layout 0 (previous design) keeps the master strip beside the section; layout 1 (default) shows the section alone.
  for(int layout:{0,1})for(auto [w,h]:std::array<std::pair<int,int>,2>{{{1360,800},{1700,1000}}}){rackButton.setToggleState(false,dontSendNotification);mixerLayout=layout;setSize(w,h);workspaces.select(Workspace::Mixer);resized();
   if(layout==1){const auto sec=mainMaster.getBounds();if(!mainMaster.isVisible()||outputStrips[B]->isVisible()||sec.getHeight()<400||view.getBounds().intersects(sec)||sec.getX()<view.getRight())return fail(__LINE__);
    nextBank.onClick();resized();if(mainMaster.getBounds()!=sec)return fail(__LINE__);firstBank.onClick();resized();pulse::testLogLine("main stereo master (layout 1): "+String(w)+"x"+String(h)+" section "+sec.toString());continue;}
   const auto strip=outputStrips[B]->getBounds();
   if(!mainMaster.isVisible()||mainMaster.getParentComponent()!=&mixerPage||strip.isEmpty()||strip.intersects(mainMaster.getBounds())||mainMaster.getX()<strip.getRight())return fail(__LINE__);
   if(mainMaster.getHeight()<400||view.getBounds().intersects(mainMaster.getBounds()))return fail(__LINE__);
   nextBank.onClick();resized();if(outputStrips[B]->getBounds()!=strip)return fail(__LINE__);firstBank.onClick();resized();
   pulse::testLogLine("main stereo master: "+String(w)+"x"+String(h)+" section "+mainMaster.getBounds().toString()+", master strip "+strip.toString());}
  const float bcGain=e.broadcastMasterGain.load(),bcCeiling=e.broadcastCeilingDb.load(),bcInput=e.broadcastInputGainDb.load();
  // Fader is the same control as the master strip fader, in both directions.
  mainMaster.setFaderForTest(-6.f);if(std::abs(master.getValue()-(-6.0))>.05)return fail(__LINE__);
  master.setValue(-12.0,sendNotificationSync);mainMaster.update();if(std::abs(mainMaster.faderForTest()-(-12.0))>.05)return fail(__LINE__);master.setValue(0,sendNotificationSync);mainMaster.update();
  // Mute, limiter and its ceiling/release write the existing Main master engine state; the strip mute stays in step.
  mainMaster.setMuteForTest(true);if(!e.masterMute.load())return fail(__LINE__);outputStrips[B]->update("Master");mainMaster.setMuteForTest(false);if(e.masterMute.load())return fail(__LINE__);
  mainMaster.setLimiterForTest(true,-2.f,200);if(!e.limiterEnabled.load()||std::abs(e.limiterCeiling.load()+2.f)>.01f||std::abs(e.limiterRelease.load()-200.f)>.5f)return fail(__LINE__);
  mainMaster.setLimiterForTest(false,-1.f,100);if(e.limiterEnabled.load()||std::abs(e.limiterCeiling.load()+1.f)>.01f)return fail(__LINE__);
  // Broadcast Master state is untouched by all of the above.
  if(e.broadcastMasterGain.load()!=bcGain||e.broadcastCeilingDb.load()!=bcCeiling||e.broadcastInputGainDb.load()!=bcInput)return fail(__LINE__);
  // Output assignment: refused without a device or with the routing lock on (Phase 12: no LIVE); Main pair unchanged.
  const int pair=e.masterPair.load();mainMaster.setOutputForTest(pair+3);mainMaster.update();if(e.masterPair.load()!=pair)return fail(__LINE__);{e.routingLock=true;mainMaster.setOutputForTest(-1);const bool refused=e.masterPair.load()==pair&&mainMaster.outputNoteForTest().contains("Routing is locked");e.routingLock=false;mainMaster.update();if(!refused||!mainMaster.outputItemsForTest().contains("No output (internal only)"))return fail(__LINE__);}
  if(!mainMaster.infoForTest().contains("Processing")||!mainMaster.infoForTest().contains("Limiter"))return fail(__LINE__);
  // Program Master (Phase 1): no arming. Its output selector refuses Main's pair and a pair not on the device; the status
  // says what Broadcast is doing (OFFLINE without an engine, INTERNAL with No output).
  auto& pm=broadcastPage.programMasterForTest();e.enabled=false;pm.update();if(pm.statusForTest()!="OFFLINE")return fail(__LINE__);
  {const int was=e.broadcastPair.load();pm.setRouteForTest(e.masterPair.load()>=0?e.masterPair.load():0);if(e.broadcastPair.load()!=was)return fail(__LINE__);}
  e.enabled=true;e.broadcastPair=-1;pm.update();if(pm.statusForTest()!="INTERNAL")return fail(__LINE__);e.enabled=false;pm.update();
  if(!pm.infoForTest().contains("Comp"))return fail(__LINE__);
  {const auto t0=Time::getHighResolutionTicks();for(int k=0;k<1000;++k){e.masterLeft=(k%10)/10.f;mainMaster.update();}
   const double us=Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks()-t0)*1e3;
   pulse::testLogLine("main stereo master: update() "+String(us,1)+" us per refresh (message thread), section size "+String((int)sizeof(MainStereoMaster))+" bytes");}
  return true;
 }
  bool testBroadcastProgramMaster(){
  auto fail=[](int line){pulse::testLogLine("Assertion failed: Main.cpp:"+String(line));return false;};
  auto& pm=broadcastPage.programMasterForTest();auto& dock=broadcastPage.dockForTest();
  pm.setOutputForTest(-6.f);if(std::abs(Decibels::gainToDecibels(e.broadcastMasterGain.load())+6.f)>.05f)return fail(__LINE__);
  pm.setInputForTest(3.f);pm.setCeilingForTest(-2.f);pm.setTargetForTest(-23);
  if(e.broadcastInputGainDb.load()!=3.f||std::abs(e.broadcastCeilingDb.load()+2.f)>1e-4f||e.broadcastLoudnessTargetLufs.load()!=-23.f)return fail(__LINE__);
  pm.setMuteForTest(true);if(!e.broadcastMasterMute.load()||e.masterMute.load())return fail(__LINE__);pm.setMuteForTest(false);if(e.broadcastMasterMute.load()||std::abs(Decibels::gainToDecibels(e.broadcastMasterGain.load())+6.f)>.05f)return fail(__LINE__);   // Phase 1: a mute flag; the fader keeps its value; Main untouched
  e.destinations[0].clip=true;pm.resetForTest();if(e.destinations[0].clip.load()||!e.resetBroadcastMeters.load())return fail(__LINE__);
  // Destinations.
  auto& row=dock.destinationRow(1);row.setNameForTest("Overflow room");row.setTrimForTest(-12.f);row.setMonoForTest(true);row.setMuteForTest(true);
  if(e.destinations[1].name!="Overflow room"||std::abs(Decibels::gainToDecibels(e.broadcastCopyGain[0].load())+12.f)>.05f||!e.destinations[1].mono.load()||!e.destinations[1].mute.load())return fail(__LINE__);
  dock.destinationRow(0).setTrimForTest(-3.f);if(std::abs(Decibels::gainToDecibels(e.destinations[0].trim.load())+3.f)>.05f)return fail(__LINE__);
  {const int was=e.broadcastPair.load();dock.destinationRow(0).setRouteForTest(2);if(e.broadcastPair.load()!=was)return fail(__LINE__);}   // no device: an output is refused
  dock.refresh();if(!dock.destinationRow(0).statusForTest().startsWith("Audio device unavailable"))return fail(__LINE__);
  // Control Room: monitoring settings reach the engine; a pair cannot be chosen without a device.
  const bool addedChannel=e.channelCount()==0;if(addedChannel&&!e.addChannel())return fail(__LINE__);broadcastPage.refresh();
  auto& room=dock.monitorPanel();room.setSourceForTest(Engine::monitorPreMaster);room.setLevelForTest(-10.f);room.setDimMonoMuteForTest(true,true,false);room.setCueForTest(0,true);
  if(e.monitorSource.load()!=Engine::monitorPreMaster||std::abs(Decibels::gainToDecibels(e.monitorLevel.load())+10.f)>.05f||!e.monitorDim.load()||!e.monitorMono.load()||e.cueTarget.load()!=0||!e.cueAfl.load())return fail(__LINE__);
  room.setOutputForTest(3);if(e.monitorPair.load()!=-1)return fail(__LINE__);
  room.setCueForTest(-1,false);
  // Phase 3 Control Room controls reach the engine; without a device no pair can be chosen and the route says so.
  room.selectSpeakerForTest(2);if(e.activeSpeaker.load()!=2)return fail(__LINE__);room.selectSpeakerForTest(-1);if(e.activeSpeaker.load()!=-1)return fail(__LINE__);room.selectSpeakerForTest(0);
  room.setPhonesForTest(-6.f,true);if(std::abs(Decibels::gainToDecibels(e.headphoneLevel.load())+6.f)>.05f||!e.headphoneMute.load())return fail(__LINE__);room.setPhonesForTest(-6.f,false);
  room.setDimDepthForTest(-30);if(e.monitorDimDb.load()!=-30.f)return fail(__LINE__);
  room.setCueToSpeakersForTest(false);if(e.cueToSpeakers.load())return fail(__LINE__);room.setCueToSpeakersForTest(true);
  room.refresh();if(!room.cueItemForTest(Engine::cueMainChannelBase).startsWith("Main: ")||!room.cueItemForTest(Engine::cueMainBusBase).startsWith("Main bus: "))return fail(__LINE__);
  room.setCueForTest(Engine::cueMainChannelBase,false);if(e.cueTarget.load()!=Engine::cueMainChannelBase||e.cueAfl.load())return fail(__LINE__);
  room.clearCueForTest();if(e.cueTarget.load()!=-1)return fail(__LINE__);
  room.setLevelForTest(-14.f);room.referenceForTest(true);room.setLevelForTest(-3.f);room.referenceForTest(false);if(std::abs(e.monitorLevelDb()+14.f)>.05f||std::abs(e.monitorReferenceDb.load()+14.f)>.05f)return fail(__LINE__);
  room.storePresetForTest(0);if(!e.monitorPresets[0].used)return fail(__LINE__);room.selectSpeakerForTest(1);room.recallPresetForTest(0);if(e.activeSpeaker.load()!=0)return fail(__LINE__);
  room.setSlotOutputForTest(pulse::cr::headphones,4);if(e.headphonePair.load()!=-1)return fail(__LINE__);
  e.headphonePair=4;room.refresh();if(room.routeForTest(pulse::cr::headphones)!="No device"||room.routeForTest(pulse::cr::speakerB)!="-")return fail(__LINE__);
  room.setDimMonoMuteForTest(true,true,false);
  if(addedChannel&&!e.removeChannel(0))return fail(__LINE__);broadcastPage.refresh();   // added without a mixer strip, for the cue list only
  // Processing mode: quality mode changes with audio stopped; diagnostics report the missing device.
  dock.setQualityForTest(true);if(!e.broadcastQualityMode.load())return fail(__LINE__);
  dock.refresh();{bool found=false;for(const auto& it:dock.diagnosticsState().items)found|=it.text.contains("No audio device");if(!found)return fail(__LINE__);}
  // Save and recall; output assignments are saved; out-of-range values are clamped; a colliding monitor pair is dropped.
  e.monitorPair=6;e.returnLeft=-1;
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-broadcast-program.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return fail(__LINE__);
  e.broadcastInputGainDb=0.f;e.broadcastCeilingDb=-1.f;e.broadcastQualityMode=false;e.destinations[1].name="x";e.destinations[1].mono=false;e.monitorPair=-1;e.monitorDim=false;
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty()){pulse::testLogLine("load: "+lastLoadError);if(auto x=XmlDocument::parse(file)){String n;for(auto* c:x->getChildIterator())n<<c->getTagName()<<" ";pulse::testLogLine("children: "+n+" channels="+x->getStringAttribute("channels"));}return fail(__LINE__);}
  if(e.broadcastInputGainDb.load()!=3.f||std::abs(e.broadcastCeilingDb.load()+2.f)>1e-4f||!e.broadcastQualityMode.load()||e.broadcastLoudnessTargetLufs.load()!=-23.f)return fail(__LINE__);
  if(e.destinations[1].name!="Overflow room"||!e.destinations[1].mono.load()||!e.destinations[1].mute.load()||e.monitorPair.load()!=6||!e.monitorDim.load()||e.broadcastPair.load()!=-1)return fail(__LINE__);
  if(e.headphonePair.load()!=4||!e.monitorPresets[0].used||std::abs(e.monitorReferenceDb.load()+14.f)>.05f||e.monitorDimDb.load()!=-30.f||e.cueTarget.load()!=-1)return fail(__LINE__);
  {auto x=XmlDocument::parse(file);x->setAttribute("bcInputGain",99.0);x->setAttribute("bcCeiling","nan");x->setAttribute("bcMonitorPair",e.masterPair.load());x->setAttribute("bcDestName0","   ");x->removeAttribute("bcQualityMode");if(!x->writeTo(file))return fail(__LINE__);}
  loadProjectFrom(file);
  if(e.broadcastInputGainDb.load()!=Engine::maxBroadcastInputDb||e.broadcastCeilingDb.load()!=-1.f||e.monitorPair.load()!=-1||e.destinations[0].name!="Broadcast Master"||e.broadcastQualityMode.load())return fail(__LINE__);
  file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
  // AI loudness: the output gain is removed from the measurement, so lowering the output does not make the AI push.
  proMix.setMode(pulse::promix::Mix::Broadcast,pulse::promix::OpMode::Autonomous);   // Phase 5: Live needs Autonomous or Hybrid (new sessions start in Assisted)
  {using namespace pulse::aimix;auto& g=aiMix.engine(Target::Broadcast);g.settings.maintainLoudness=true;g.settings.targetLufs=-23.f;
   if(aiMix.start(Target::Broadcast,Mode::Live).isNotEmpty())return fail(__LINE__);
   auto rise=[&](float outGain,float measured,float limiterDb){const float c0=g.commonOffsetDb();e.broadcastMasterGain=outGain;for(int k=0;k<45;++k){e.broadcastShortLufs=measured;e.broadcastLimiterCurrentDb=limiterDb;aiMix.tickForTest();}return g.commonOffsetDb()-c0;};
   if(rise(1.f,-26.f,0.f)<.3f)return fail(__LINE__);                // 3 LU under target: the AI raises its loudness share
   if(rise(.25f,-26.f,0.f)>.01f)return fail(__LINE__);              // same reading with the output 12 dB down: really -14 LUFS, no raise
   if(rise(1.f,-26.f,5.f)>.01f)return fail(__LINE__);               // limiter already reducing 5 dB: no raise
   pulse::testLogLine("ai mix broadcast loudness: raises when under target, holds when the output gain explains the level or the limiter is working");
   aiMix.stop(Target::Broadcast);g.settings.maintainLoudness=false;e.broadcastShortLufs=-100;e.broadcastLimiterCurrentDb=0;e.broadcastMasterGain=1.f;}
  return true;
 }
 bool testBroadcastCompressor(){
  auto fail=[](int line){pulse::testLogLine("Assertion failed: Main.cpp:"+String(line));return false;};
  {float lo=0;if(e.broadcastDynamicsEnabled.load()||broadcastPage.compressorShownForTest(lo))return fail(__LINE__);}
  // Page controls drive the engine (allowed during LIVE: no canEditInserts gate).
  broadcastPage.setCompressorForTest(true,-24.f,-20.f,3.f);
  if(!e.broadcastDynamicsEnabled.load()||e.broadcastDynamicsLowThresholdDb.load()!=-24.f||e.broadcastDynamicsGlueThresholdDb.load()!=-20.f||e.broadcastDynamicsMakeupDb.load()!=3.f)return fail(__LINE__);
  // Audio: a hot 60 Hz + 1 kHz feed through the broadcast path shows low-band reduction; FOH output is identical on or off.
  Engine dual;if(!dual.addChannel())return fail(__LINE__);constexpr int samples=256;dual.playback.setSize(2,samples);for(auto& b:dual.buses)b.setSize(2,samples);
  auto& d=dual.ch[0];d.source=0;d.rightSource=1;d.bus=3;d.gain=1;d.mute=false;d.broadcastGain=1.f;dual.master=.5f;dual.broadcastPair=1;dual.enabled=true;
  dual.broadcastLimiter.prepare();juce::AudioBuffer<float> out(pulse::defaultOutputChannels,samples);float* outs[pulse::defaultOutputChannels];for(int c=0;c<pulse::defaultOutputChannels;++c)outs[c]=out.getWritePointer(c);
  std::vector<float> inL(samples),inR(samples);const float* ins[2]={inL.data(),inR.data()};AudioIODeviceCallbackContext context;double ph=0;
  auto block=[&]{for(int i=0;i<samples;++i){inL[(size_t)i]=inR[(size_t)i]=(float)(1.5*std::sin(ph*60)+.3*std::sin(ph*1000));ph+=2*MathConstants<double>::pi/48000.0;}dual.audioDeviceIOCallbackWithContext(ins,2,outs,pulse::defaultOutputChannels,samples,context);};
  for(int k=0;k<100;++k)block();const float fohOff=out.getSample(0,samples-1);
  dual.setBroadcastDynamics(true,-24.f,-20.f,0.f);ph=0;dual.ch[0].dsp.reset();for(int k=0;k<200;++k)block();
  if(dual.broadcastDynamicsLowReductionDb.load()<3.f)return fail(__LINE__);
  pulse::testLogLine("broadcast compressor: low band "+String(dual.broadcastDynamicsLowReductionDb.load(),1)+" dB, glue "+String(dual.broadcastDynamicsGlueReductionDb.load(),1)+" dB reduction reported");
  ph=0;dual.ch[0].dsp.reset();for(int k=0;k<100;++k)block();if(std::abs(out.getSample(0,samples-1)-fohOff)>1.e-4f)return fail(__LINE__);
  // Saved with the project and restored; a project without the attributes loads with it off.
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-broadcast-compressor.pulse");file.deleteFile();
  if(saveProjectTo(file).isNotEmpty())return fail(__LINE__);
  {auto x=XmlDocument::parse(file);if(!x||!x->getBoolAttribute("broadcastCompressor",false)||x->getDoubleAttribute("broadcastCompressorLowThreshold")!=-24.0||x->getIntAttribute("version")!=16)return fail(__LINE__);}
  e.setBroadcastDynamics(false,-18.f,-18.f,0.f);lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty())return fail(__LINE__);
  if(!e.broadcastDynamicsEnabled.load()||e.broadcastDynamicsLowThresholdDb.load()!=-24.f||e.broadcastDynamicsGlueThresholdDb.load()!=-20.f||e.broadcastDynamicsMakeupDb.load()!=3.f)return fail(__LINE__);
  broadcastPage.refresh();{float lo=0;if(!broadcastPage.compressorShownForTest(lo)||lo!=-24.f)return fail(__LINE__);}
  {auto x=XmlDocument::parse(file);for(auto a:{"broadcastCompressor","broadcastCompressorLowThreshold","broadcastCompressorGlueThreshold","broadcastCompressorMakeup"})x->removeAttribute(a);x->setAttribute("broadcastCompressorMakeup","nan");
   if(!x->writeTo(file))return fail(__LINE__);}
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty()||e.broadcastDynamicsEnabled.load()||e.broadcastDynamicsMakeupDb.load()!=0.f||e.broadcastDynamicsLowThresholdDb.load()!=-18.f)return fail(__LINE__);
  file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
  return true;
 }
 bool testBroadcastAutomation(){
  using pulse::bcauto::Mode;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture())return fail(__LINE__);
  auto wavFile=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-bcauto-test.wav");wavFile.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(wavFile.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*20);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-bcauto-test.pulse");project.deleteFile();
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto gainDb=[&](int i){return Decibels::gainToDecibels(e.broadcastChannel(i).broadcastGain.load(),-60.f);};
  auto setDb=[&](int i,float db){e.broadcastChannel(i).broadcastGain=Decibels::decibelsToGain(db,-60.f);};
  [&]{
   if(!e.load(wavFile))return (void)done(__LINE__);
   broadcastPage.tickForTest();if(e.broadcastChannelCount()<2||e.broadcastAutomation.size()!=e.broadcastChannelCount())return (void)done(__LINE__);
   // Write: every channel is recorded while playing; channel 0 ramps -30 -> -10 dB, mutes at 2.5 s.
   e.broadcastAutomationMode=(int)Mode::Write;e.transport.start();
   for(int k=0;k<=30;++k){const double t=1.0+k*0.1;e.transport.setPosition(t);setDb(0,-30.f+20.f*k/30.f);e.broadcastChannel(0).broadcastMute=t>=2.5;setDb(1,-12.f);broadcastPage.tickForTest();}
   if(!e.broadcastAutomation.has(0)||!e.broadcastAutomation.has(1)||!e.broadcastAutomation.writing(0))return (void)done(__LINE__);
   // Read: lanes play back and override the faders.
   e.broadcastAutomationMode=(int)Mode::Read;broadcastPage.tickForTest();if(e.broadcastAutomation.writing(0))return (void)done(__LINE__);
   setDb(0,0.f);e.broadcastChannel(0).broadcastMute=false;e.transport.setPosition(2.0);broadcastPage.tickForTest();
   if(std::abs(gainDb(0)+23.333f)>.2f||e.broadcastChannel(0).broadcastMute.load()||!broadcastPage.rowReadsAutomation(0))return (void)done(__LINE__);
   e.transport.setPosition(3.5);broadcastPage.tickForTest();
   if(std::abs(gainDb(0)+13.333f)>.2f||!e.broadcastChannel(0).broadcastMute.load())return (void)done(__LINE__);
   // Off: lanes are kept but ignored. Stopped: nothing is applied.
   e.broadcastAutomationMode=(int)Mode::Off;setDb(0,-6.f);e.transport.setPosition(2.0);broadcastPage.tickForTest();
   if(std::abs(gainDb(0)+6.f)>.01f||broadcastPage.rowReadsAutomation(0)||!e.broadcastAutomation.has(0))return (void)done(__LINE__);
   e.broadcastAutomationMode=(int)Mode::Read;e.transport.stop();broadcastPage.tickForTest();
   if(std::abs(gainDb(0)+6.f)>.01f)return (void)done(__LINE__);
   // Project round trip (format 15), then a bad lane and a format-14 file are refused.
   const auto before=std::vector<pulse::bcauto::Point>(e.broadcastAutomation.lane(0)->points);
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   {auto xml=XmlDocument::parse(project);if(!xml||xml->getIntAttribute("version")!=16||!xml->getChildByName("BroadcastAutomation"))return (void)done(__LINE__);}
   e.broadcastAutomation.clearAll();e.broadcastAutomationMode=0;loadProjectFrom(project);broadcastPage.tickForTest();
   if(e.broadcastAutomationMode!=(int)Mode::Read||!e.broadcastAutomation.has(0)||e.broadcastAutomation.lane(0)->points.size()!=before.size())return (void)done(__LINE__);
   {auto xml=XmlDocument::parse(project);xml->getChildByName("BroadcastAutomation")->getChildElement(0)->setAttribute("points","2:0:0 1:0:0");xml->writeTo(project);
    lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty()||!e.broadcastAutomation.has(0))return (void)done(__LINE__);}
   {auto xml=XmlDocument::parse(project);xml->getChildByName("BroadcastAutomation")->getChildElement(0)->setAttribute("points","1:0:0");xml->setAttribute("version",14);xml->writeTo(project);
    lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return (void)done(__LINE__);}
   // Undo rides: unlocked channels go back, a locked one keeps its level, mode becomes Manual.
   e.broadcastAutomation.clearAll();setDb(0,-12.f);setDb(1,-12.f);broadcastPage.setModeForTest(3);
   broadcastPage.touchJournalForTest(1000.0,true);
   setDb(0,-3.f);setDb(1,-4.f);e.broadcastChannel(1).broadcastLock=true;broadcastPage.touchJournalForTest(1010.0,false);
   if(broadcastPage.undoRidesForTest(120.0,1012.0))return (void)done(__LINE__);                 // journal does not reach back 2 minutes
   if(!broadcastPage.undoRidesForTest(-1.0,1012.0))return (void)done(__LINE__);
   if(std::abs(gainDb(0)+12.f)>.01f||std::abs(gainDb(1)+4.f)>.01f)return (void)done(__LINE__);
   if(!broadcastPage.undoRidesForTest(5.0,1012.0))return (void)done(__LINE__);                  // 1007 s -> the start snapshot
   e.broadcastChannel(1).broadcastLock=false;
   // Format 16: channel pan, broadcast buses and the broadcast master.
   broadcastPage.setModeForTest(1);e.broadcastAutomation.clearAll();e.broadcastMixAutomation.clearAll();
   e.broadcastChannel(0).broadcastPan=.3f;e.broadcastAutomation.setLane(0,"",{{0.5,-12.f,false,0.f},{4.0,-12.f,false,0.f}});   // a lane without pan
   e.broadcastAutomationMode=(int)Mode::Read;e.transport.start();e.transport.setPosition(1.0);broadcastPage.tickForTest();
   if(std::abs(e.broadcastChannel(0).broadcastPan.load()-.3f)>1e-6f)return (void)done(__LINE__);                      // old lanes leave pan alone
   e.broadcastAutomation.clearAll();e.broadcastAutomationMode=(int)Mode::Write;
   for(int k=0;k<=30;++k){const double t=1.0+k*0.1;e.transport.setPosition(t);e.broadcastChannel(0).broadcastPan=-1.f+2.f*k/30.f;
    e.broadcastBusGain[2]=Decibels::decibelsToGain(-20.f+10.f*k/30.f);e.broadcastBusMute[2]=t>=3.5;e.broadcastMasterGain=Decibels::decibelsToGain(-6.f-6.f*k/30.f);broadcastPage.tickForTest();}
   if(!e.broadcastMixAutomation.has(2)||!e.broadcastMixAutomation.has(B)||!e.broadcastMixAutomation.has(3))return (void)done(__LINE__);   /* Write records every bus and the master */
   e.broadcastAutomationMode=(int)Mode::Read;broadcastPage.tickForTest();
   e.broadcastChannel(0).broadcastPan=0.f;e.broadcastBusGain[2]=1.f;e.broadcastBusMute[2]=false;e.broadcastMasterGain=1.f;
   e.transport.setPosition(2.5);broadcastPage.tickForTest();
   if(std::abs(e.broadcastChannel(0).broadcastPan.load())>.02f)return (void)done(__LINE__);                             // pan halfway: centre
   if(std::abs(Decibels::gainToDecibels(e.broadcastBusGain[2].load())+15.f)>.2f||e.broadcastBusMute[2].load())return (void)done(__LINE__);
   if(std::abs(Decibels::gainToDecibels(e.broadcastMasterGain.load())+9.f)>.2f)return (void)done(__LINE__);
   e.transport.setPosition(3.9);broadcastPage.tickForTest();if(!e.broadcastBusMute[2].load()||e.broadcastChannel(0).broadcastPan.load()<.9f)return (void)done(__LINE__);
   // Touch on a bus: holding nothing plays back; Off ignores the lanes.
   e.broadcastAutomationMode=(int)Mode::Off;e.broadcastBusGain[2]=1.f;e.transport.setPosition(2.5);broadcastPage.tickForTest();if(e.broadcastBusGain[2].load()!=1.f)return (void)done(__LINE__);
   e.transport.stop();
   // Lane editor: add, move and delete points on bus 3; pan lane of channel 0.
   {AutomationLaneEditor editor(e,[](int i){return "CH "+String(i+1);});editor.setSize(800,400);
    e.broadcastMixAutomation.clear(3);editor.selectTarget(AutomationLaneEditor::busTarget+3);if(editor.lanes()!=&e.broadcastMixAutomation||editor.lane()!=3)return (void)done(__LINE__);
    if(!editor.addPointAt(5.0,-18.f)||!editor.addPointAt(8.0,-6.f)||e.broadcastMixAutomation.lane(3)->points.size()!=2)return (void)done(__LINE__);
    if(!editor.moveSelected(7.0,-9.f)||std::abs(e.broadcastMixAutomation.lane(3)->points[1].t-7.0)>1e-9||e.broadcastMixAutomation.lane(3)->points[1].db!=-9.f)return (void)done(__LINE__);
    if(!editor.deleteSelected()||e.broadcastMixAutomation.lane(3)->points.size()!=1)return (void)done(__LINE__);
    editor.selectTarget(1);editor.selectParameter(true);if(!editor.panLane()||!editor.addPointAt(12.0,.75f))return (void)done(__LINE__);
    float db,pan;bool mute;if(!e.broadcastAutomation.valueAt(0,12.0,db,mute,pan)||std::abs(pan-.75f)>1e-6f||!e.broadcastAutomation.panAutomated(0))return (void)done(__LINE__);}
   // Project round trip of pan, bus and master lanes.
   const auto busPoints=e.broadcastMixAutomation.lane(2)->points;const auto masterPoints=e.broadcastMixAutomation.lane(B)->points;
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   e.broadcastAutomation.clearAll();e.broadcastMixAutomation.clearAll();loadProjectFrom(project);
   if(!e.broadcastAutomation.panAutomated(0)||e.broadcastMixAutomation.lane(2)->points.size()!=busPoints.size()||e.broadcastMixAutomation.lane(B)->points.size()!=masterPoints.size()||e.broadcastMixAutomation.lane(3)->points.size()!=1)return (void)done(__LINE__);
   {auto xml=XmlDocument::parse(project);bool found=false;for(auto* y:xml->getChildByName("BroadcastAutomation")->getChildIterator())if(y->hasTagName("MixLane")&&y->getBoolAttribute("master"))found=true;if(!found)return (void)done(__LINE__);}
  }();
  e.transport.stop();e.setTransportSource(nullptr);e.broadcastAutomation.clearAll();e.broadcastMixAutomation.clearAll();e.broadcastAutomationMode=0;wavFile.deleteFile();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 // Arrangement context menus (Ableton-style): clip, track-header and lane menus, edit shortcuts, undo/redo.
 #include "Phase4ATests.h"
 #include "UiAudit.h"
 #include "UiCorrectionTests.h"
 #include "ApprovedUiTests.h"
 bool testArrangementContextMenus(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto wavFile=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-context-test.wav");wavFile.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(wavFile.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*4);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto& a=timelineArrangement;
  [&]{
   if(!e.load(wavFile))return (void)done(__LINE__);
   pulse::TimelineSession s;pulse::TimelineTrack t;t.name="Drums";pulse::AudioClip c;c.file=wavFile;c.start=48000;c.length=96000;t.clips.push_back(c);s.tracks.push_back(t);
   if(e.setTimeline(s,0).isNotEmpty())return (void)done(__LINE__);a.refresh(true);
   auto has=[](const StringArray& l,const String& x){return l.contains(x);};
   auto clipMenu=a.contextMenuLabels(0,0,false);
   for(auto x:{"Cut","Copy","Duplicate","Delete","Split here","Split at playhead","*Paste","*Undo"})if(!has(clipMenu,x))return (void)done(__LINE__);
   auto headerMenu=a.contextMenuLabels(0,-1,true);
   for(auto x:{"Mute track","Solo track","Rename...","Duplicate track","Delete track","Insert audio track","Insert MIDI track"})if(!has(headerMenu,x))return (void)done(__LINE__);
   if(!has(a.contextMenuLabels(0,-1,false),"*Paste here")||!has(a.contextMenuLabels(-1,-1,false),"Add marker here"))return (void)done(__LINE__);
   // Clip editing: copy, paste at 4 s, duplicate, split here, cut, delete.
   if(!a.perform(4+1,0,0,1.5)||!a.hasClipboard())return (void)done(__LINE__);   /* ctxCopy */
   auto clips=[&]{return e.timelineSession().tracks[0].clips;};
   if(!a.perform(6,0,-1,4.0)||clips().size()!=2||clips()[1].start!=4*48000||!a.canUndo())return (void)done(__LINE__);   /* ctxPaste (snap: bar 3 = 4 s at 120 bpm) */
   if(!a.perform(7,0,0,0)||clips().size()!=3||clips()[1].start!=48000+96000)return (void)done(__LINE__);   /* ctxDuplicateClip */
   if(!a.perform(8,0,0,2.0)||clips().size()!=4||clips()[0].length!=48000||clips()[1].start!=96000)return (void)done(__LINE__);   /* ctxSplitHere at bar 2 */
   if(!a.perform(4,0,1,0)||clips().size()!=3)return (void)done(__LINE__);   /* ctxCut */
   if(!a.perform(10,0,0,0)||clips().size()!=2)return (void)done(__LINE__);   /* ctxDeleteClip */
   // Undo walks back each edit; redo re-applies.
   for(int i=0;i<5;++i)if(!a.perform(16,0,-1,0))return (void)done(__LINE__);
   if(clips().size()!=1||a.canUndo()||!a.canRedo())return (void)done(__LINE__);
   if(!a.perform(17,0,-1,0)||clips().size()!=2)return (void)done(__LINE__);
   // Tracks: insert audio and MIDI (Instrument 2) tracks after the selected one, rename, duplicate, delete.
   if(!a.perform(14,0,-1,0)||e.timelineSession().tracks.size()!=2||e.timelineSession().tracks[1].clips.size()!=0)return (void)done(__LINE__);
   if(!a.perform(100+pulse::liveInstrumentVoice+1,1,-1,0)||e.timelineSession().tracks.size()!=3||e.timelineSession().tracks[2].instrument!=pulse::liveInstrumentVoice+1)return (void)done(__LINE__);
   if(!a.setTrackName(2,"Pads")||e.timelineSession().tracks[2].name!="Pads")return (void)done(__LINE__);
   if(!a.perform(12,0,-1,0)||e.timelineSession().tracks.size()!=4||e.timelineSession().tracks[1].name!="Drums Copy"||e.timelineSession().tracks[1].clips.size()!=2)return (void)done(__LINE__);
   if(!a.perform(13,1,-1,0)||e.timelineSession().tracks.size()!=3||e.timelineSession().tracks[1].name.startsWith("Drums"))return (void)done(__LINE__);
   // Mute from the header menu works while playing; structural edits are refused then.
   e.transport.start();
   if(!a.perform(1,0,-1,0)||!e.timelineSession().tracks[0].mute)return (void)done(__LINE__);
   if(!has(a.contextMenuLabels(0,0,false),"*Cut"))return (void)done(__LINE__);
   e.transport.stop();a.perform(1,0,-1,0);
   // Keyboard shortcuts: select, Cmd+D duplicates, Delete removes, Cmd+Z restores.
   a.selectClip(0,0);const auto n=clips().size();
   if(!a.handleEditKey(KeyPress('d',ModifierKeys::commandModifier,0))||clips().size()!=n+1)return (void)done(__LINE__);
   a.selectClip(0,1);if(!a.handleEditKey(KeyPress(KeyPress::deleteKey))||clips().size()!=n)return (void)done(__LINE__);
   if(!a.handleEditKey(KeyPress('z',ModifierKeys::commandModifier,0))||clips().size()!=n+1)return (void)done(__LINE__);
  }();
  e.transport.stop();e.setTransportSource(nullptr);wavFile.deleteFile();
  return ok;
 }
 // Instrument rack: independent instruments with their own MIDI assignment, mixer channel,
 // Arrangement track (notes, gain, pan, mute, solo, automation of the instrument's parameters),
 // overdub, crash isolation and project recall.
 // House controls (MIX-01), from each control's handler to the audio output: channel fader, pan,
 // bus assignment, mute, solo; bus fader, pan, mute, solo; master fader and mute; insert slot ->
 // rack selection and bypass; master strip pinned while the bank scrolls; project recall.
 // Arrangement controls (UI-02): clip selection by mouse, selection shown in the Arrangement mixer,
 // Split and Delete enabled only for a selected clip while stopped, Split at the playhead, confirmed
 // Delete (and a stale confirmation ignored), Snap, zoom, ruler locate, markers, empty-lane deselect.
 // MIDI input latency meter (MIDI-01): probes through the real MIDI router with a simulated cable
 // (a thread that delivers each probe after 3 ms); probes never reach an instrument; results and
 // the key-to-sound estimate; nothing returned is reported.
 // DEV-02: Hardware channel assignment lists every enabled input (with or without a mixer channel)
 // and flags strips whose hardware input was switched off.
 bool testHardwareAssignment(){
  auto fail=[](int l){return pulse::testFailure(__FILE__,l);};
  auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-hw-assignment","");dir.createDirectory();
  e.devicePreferences.setFile(dir.getChildFile("prefs.xml"));
  e.devices.addAudioDeviceType(std::make_unique<pulse::devtest::VirtualType>(pulse::devtest::separateType,true,std::vector<pulse::devtest::Spec>{{"Stage Box",8,8,{}}}));
  e.devices.addAudioCallback(&e);
  auto done=[&](bool r){e.devices.closeAudioDevice();e.devices.removeAudioCallback(&e);dir.deleteRecursively();return r;};
  pulse::devcfg::Request r;r.type=pulse::devtest::separateType;r.inputDevice=r.outputDevice="Stage Box";r.inputs=pulse::devtest::bits({0,1});r.outputs=pulse::devtest::bits({0,1});
  if(e.openDevice(r).isNotEmpty())return done(fail(__LINE__));
  deviceMonitor.tick(false);audioDevicePage.selectTabForTest(0);audioDevicePage.refresh();
  auto rows=audioDevicePage.rowsForTest();
  if(rows.size()!=2||!rows[0].startsWith("1 | Mic 1  |  No mixer channel")||!rows[1].startsWith("2 | Mic 2  |  No mixer channel")||audioDevicePage.tipForTest().contains("No channels"))return done(fail(__LINE__));
  if(deviceMonitor.requiresReview())return done(fail(__LINE__));
  const int before=e.channelCount();addHardwareInputs();if(e.channelCount()!=before+2)return done(fail(__LINE__));
  audioDevicePage.refresh();rows=audioDevicePage.rowsForTest();
  if(rows.size()!=2||!rows[0].contains("1 | Mic 1 (mono)")||!rows[0].endsWith("Assigned")||!audioDevicePage.columnsForTest().contains("2 inputs enabled: 1-2"))return done(fail(__LINE__));
  // Switch input 1 off: its strip keeps the route and is flagged; input 2 is still listed.
  if(e.applyChannelSelection(pulse::devtest::bits({1}),pulse::devtest::bits({0,1})).isNotEmpty()||e.broadcastPair.load()!=-1)return done(fail(__LINE__));
  audioDevicePage.refresh();rows=audioDevicePage.rowsForTest();
  if(rows.size()!=2||!rows[0].startsWith("2 | Mic 2")||!rows[1].startsWith("Input 1  |  1 | Mic 1")||!rows[1].contains("Hardware channel disabled")||strips[before]->c.source.load()!=0)return done(fail(__LINE__));
  pulse::testLogLine("device channels: Hardware channel assignment lists enabled inputs without mixer channels, assignments, and strips on disabled inputs");
  return done(true);
 }
 bool testMidiLatency(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  using namespace pulse::midilatency;
  {auto st=summarise({4.0,2.0,3.0,10.0},20);if(st.received!=4||st.medianMs!=3.5||st.minMs!=2.0||st.maxMs!=10.0||st.jitterMs!=8.0||std::abs(playingLatencyMs(st,256,32,48000)-(1.75+1000.0*288/48000))>1e-9)return fail(__LINE__);}
  auto synth=std::make_unique<pulse::TestSynth>();auto* sp=synth.get();PluginDescription d;sp->fillInPluginDescription(d);
  if(e.instrumentSlot(0).adopt(std::move(synth),d).isNotEmpty())return fail(__LINE__);e.instrumentSlot(0).setMidiInput({},0);   // all channels
  bool ok=true;
  struct Cable final:Thread{Engine& e;std::mutex m;std::vector<std::pair<double,MidiMessage>> q;Cable(Engine& x):Thread("cable"),e(x){}
   void run()override{while(!threadShouldExit()){std::vector<MidiMessage> due;{std::lock_guard<std::mutex> l(m);const double now=Time::getMillisecondCounterHiRes();
     for(auto it=q.begin();it!=q.end();){if(it->first<=now){due.push_back(it->second);it=q.erase(it);}else ++it;}}
     for(auto& x:due)e.midiRouter.handleIncomingMidiMessage(nullptr,x);Thread::sleep(1);}}} cable(e);
  cable.startThread();
  std::optional<Stats> finished;e.midiLatency.onFinished=[&](const Stats& s){finished=s;};
  if(!e.midiLatency.start([&](const MidiMessage& m){std::lock_guard<std::mutex> l(cable.m);cable.q.push_back({Time::getMillisecondCounterHiRes()+3.0,m});}))ok=false;
  // Pump the meter's timer by hand (no message loop in the test runner).
  const double end=Time::getMillisecondCounterHiRes()+10000;
  while(ok&&!finished&&Time::getMillisecondCounterHiRes()<end){Thread::sleep(Meter::intervalMs);e.midiLatency.tickForTest();}
  cable.stopThread(1000);
  if(ok&&(!finished||finished->received!=Meter::probes||finished->medianMs<2.9||finished->medianMs>20.0))ok=fail(__LINE__);
  if(ok&&!sp->events.empty())ok=fail(__LINE__);   // probes never played the instrument
  if(ok)pulse::testLogLine("midi latency: median "+String(finished->medianMs,2)+" ms, jitter "+String(finished->jitterMs,2)+" ms with a 3 ms simulated cable");
  // Nothing comes back: reported as such.
  finished.reset();
  if(ok&&!e.midiLatency.start([](const MidiMessage&){}))ok=fail(__LINE__);
  for(double stop=Time::getMillisecondCounterHiRes()+10000;ok&&!finished&&Time::getMillisecondCounterHiRes()<stop;){Thread::sleep(Meter::intervalMs);e.midiLatency.tickForTest();}
  if(ok&&(!finished||finished->valid()||finished->sent!=Meter::probes||!instrumentsPage.latencyText(*finished).startsWith("No probe notes came back")))ok=fail(__LINE__);
  // While measuring, only probes are consumed: ordinary notes (and channel-16 notes with other velocities) pass.
  if(ok&&e.midiLatency.start([](const MidiMessage&){})){
   if(e.midiLatency.received(MidiMessage::noteOn(1,60,.5f),0)||e.midiLatency.received(MidiMessage::noteOn(16,3,(uint8)90),0)||!e.midiLatency.received(MidiMessage::noteOn(16,3,(uint8)1),0))ok=fail(__LINE__);}
  e.midiLatency.cancel();e.midiLatency.onFinished=nullptr;e.instrumentSlot(0).unload();
  return ok;
 }
 bool testArrangementControls(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto wav=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-arrangement-controls.wav");wav.deleteFile();
  {WavAudioFormat f;std::unique_ptr<OutputStream> os(wav.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(f.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*20);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};auto& a=timelineArrangement;
  [&]{
   if(!e.load(wav))return (void)done(__LINE__);
   pulse::TimelineSession s;for(auto name:{"Drums","Keys"}){pulse::TimelineTrack t;t.name=name;pulse::AudioClip c;c.file=wav;c.start=2*48000;c.length=6*48000;t.clips.push_back(c);s.tracks.push_back(t);}
   s.tracks[1].clips[0].start=10*48000;
   if(e.setTimeline(s,0).isNotEmpty())return (void)done(__LINE__);
   setSize(1360,800);workspaces.select(Workspace::Recording);resized();a.refresh(true);
   if(a.splitEnabledForTest()||a.deleteEnabledForTest())return (void)done(__LINE__);   // nothing selected
   // Click the Keys clip: it is selected, the Arrangement mixer follows, Split/Delete enable.
   a.clickForTest(a.clipCentreForTest(1,0));
   if(a.selectedTrackIndex()!=1||a.selectedClipIndex()!=0||!a.splitEnabledForTest()||!a.deleteEnabledForTest()||a.mixerSelection()!=1)return (void)done(__LINE__);
   // Clicking a clip also locates the playhead there (snapped to a bar with Snap on).
   const double at=e.transport.getCurrentPosition();if(at<10.0-1e-6||at>16.0+1e-6||std::fmod(at,2.0)>1e-6)return (void)done(__LINE__);
   // Snap toggles; zoom in/out change the visible span.
   a.pressForTest(2);if(a.snapForTest())return (void)done(__LINE__);a.pressForTest(2);if(!a.snapForTest())return (void)done(__LINE__);
   const double span=a.visibleSecondsForTest();a.pressForTest(3);if(!(a.visibleSecondsForTest()<span))return (void)done(__LINE__);a.pressForTest(4);if(std::abs(a.visibleSecondsForTest()-span)>1e-9)return (void)done(__LINE__);
   // Split at the playhead (12 s, inside the clip).
   e.transport.setPosition(12.0);a.pressForTest(0);
   {auto t=e.timelineSession().tracks[1].clips;if(t.size()!=2||t[0].length!=2*48000||t[1].start!=12*48000)return (void)done(__LINE__);}
   // Split refused with the playhead outside the selected clip (nothing changes).
   a.clickForTest(a.clipCentreForTest(0,0));e.transport.setPosition(19.0);
   // (a warning dialog would open; call the guarded path directly instead of the button)
   {auto next=e.timelineSession();if(next.split(0,0,(pulse::Frame)(19*48000)))return (void)done(__LINE__);}
   // Disabled while playing.
   e.transport.start();a.refresh();if(a.splitEnabledForTest()||a.deleteEnabledForTest())return (void)done(__LINE__);e.transport.stop();a.refresh();
   // Confirmed Delete removes the selected clip; a confirmation for an arrangement that changed meanwhile is ignored.
   a.clickForTest(a.clipCentreForTest(1,1));if(a.selectedTrackIndex()!=1||a.selectedClipIndex()!=1)return (void)done(__LINE__);
   const auto revision=a.revisionForTest();
   if(!a.confirmDelete(1,1,revision)||e.timelineSession().tracks[1].clips.size()!=1)return (void)done(__LINE__);
   if(a.confirmDelete(1,0,revision)||e.timelineSession().tracks[1].clips.size()!=1)return (void)done(__LINE__);
   // Clicking empty lane space clears the clip selection (Split/Delete disable).
   a.clickForTest(a.clipCentreForTest(0,0));{auto p=a.clipCentreForTest(0,0);p.x=a.rulerPointForTest(19.5).x;a.clickForTest(p);}
   if(a.selectedClipIndex()!=-1||a.splitEnabledForTest())return (void)done(__LINE__);
   // Ruler click locates (snapped); + Marker adds one at the playhead; marker buttons move between markers.
   a.clickForTest(a.rulerPointForTest(6.9));if(std::abs(e.transport.getCurrentPosition()-6.0)>1e-6)return (void)done(__LINE__);
   const int markers=e.markers.size();a.pressForTest(5);if(e.markers.size()!=markers+1)return (void)done(__LINE__);
   e.transport.setPosition(0);a.pressForTest(7);if(std::abs(e.transport.getCurrentPosition()-6.0)>1e-6)return (void)done(__LINE__);
   // Keyboard-only ruler: bar steps (following a tempo change at bar 5: 60 bpm, 4 s bars), Home/End,
   // marker jumps, moving the marker at the playhead, and F2/Shift+F10 only act where they apply.
   if(!e.setTempoChange(5,60.0,4))return (void)done(__LINE__);
   auto key=[&](int code,ModifierKeys m={}){return a.handleEditKey(KeyPress(code,m,0));};
   auto pos=[&]{return e.transport.getCurrentPosition();};
   key(KeyPress::homeKey);if(pos()!=0.0)return (void)done(__LINE__);
   for(int i=0;i<4;++i)key(KeyPress::rightKey);if(std::abs(pos()-8.0)>1e-6)return (void)done(__LINE__);   /* bar 5 */
   key(KeyPress::rightKey);if(std::abs(pos()-12.0)>1e-6)return (void)done(__LINE__);                       /* bar 6 at 60 bpm */
   e.transport.setPosition(13.0);key(KeyPress::leftKey);if(std::abs(pos()-12.0)>1e-6)return (void)done(__LINE__);
   key(KeyPress::leftKey);if(std::abs(pos()-8.0)>1e-6)return (void)done(__LINE__);
   key(KeyPress::endKey);if(std::abs(pos()-e.transport.getLengthInSeconds())>1e-6)return (void)done(__LINE__);
   key(KeyPress::leftKey,ModifierKeys::shiftModifier);if(std::abs(pos()-6.0)>1e-6)return (void)done(__LINE__);   /* previous marker */
   if(!key(KeyPress::rightKey,ModifierKeys::altModifier)||std::abs(pos()-8.0)>1e-6||e.markers.at(0)->seconds!=8.0)return (void)done(__LINE__);
   e.transport.setPosition(1.0);if(key(KeyPress::rightKey,ModifierKeys::altModifier)||key(KeyPress::F2Key))return (void)done(__LINE__);   /* no marker at the playhead */
   e.removeTempoChange(5);
  }();
  e.transport.stop();e.setTransportSource(nullptr);wav.deleteFile();
  return ok;
 }
 bool testMixerControls(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<2||outputStrips.size()!=B+1)return fail(__LINE__);
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-mixer-controls.pulse");project.deleteFile();
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> in(256,.2f),l(256),r(256);const float* ins[2]{in.data(),in.data()};float* outs[2]{l.data(),r.data()};
  auto measure=[&](int blocks=40){for(int k=0;k<blocks;++k)e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});return std::pair<float,float>{l[255],r[255]};};
  auto near=[](float a,float b,float tol){return std::abs(a-b)<=tol;};
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto* s0=strips[0];auto* s1=strips[1];
  [&]{
   for(auto* st:strips){st->c.source=-1;st->c.rightSource=-1;st->mute.setToggleState(false,dontSendNotification);st->mute.onClick();st->solo.setToggleState(false,dontSendNotification);st->solo.onClick();}
   s0->c.source=0;s0->gain.setValue(0,sendNotificationSync);s0->pan.setValue(0,sendNotificationSync);s0->group.setSelectedId(2,sendNotificationSync);   // bus 2 (index 1)
   for(auto& b:busSliders)b.setValue(0,sendNotificationSync);master.setValue(0,sendNotificationSync);
   e.enabled=true;
   const auto base=measure();if(base.first<.01f||!near(base.first,base.second,1e-4f)||e.busLeft[1].load()<.01f)return (void)done(__LINE__);
   pulse::testLogLine("mixer controls: base output "+String(base.first,4));
   // Channel fader -6.02 dB halves the output.
   s0->gain.setValue(-6.0206,sendNotificationSync);if(!near(measure().first,base.first*.5f,base.first*.02f))return (void)done(__LINE__);
   s0->gain.setValue(0,sendNotificationSync);
   // Pan hard left: right side silent.
   s0->pan.setValue(-1,sendNotificationSync);{auto o=measure();if(o.second>1e-4f||o.first<.01f)return (void)done(__LINE__);}
   s0->pan.setValue(0,sendNotificationSync);
   // Bus assignment while the routing lock is on is refused: selector reverts, route unchanged. (Phase 12: no LIVE mode.)
   {String refused;s0->onRouteRefused=[&](const String& m){refused=m;};e.routingLock=true;s0->group.setSelectedId(4,sendNotificationSync);e.routingLock=false;s0->onRouteRefused=nullptr;
    if(refused.isEmpty()||s0->c.bus.load()!=1||s0->group.getSelectedId()!=2)return (void)done(__LINE__);}
   // Unlocked while audio runs: bus 2 -> 4 applies at once and the signal follows.
   s0->group.setSelectedId(4,sendNotificationSync);measure();if(s0->c.bus.load()!=3||e.busLeft[3].load()<.01f||e.busLeft[1].load()>1e-4f)return (void)done(__LINE__);
   // Channel mute and solo (another channel soloed silences this one).
   s0->mute.setToggleState(true,dontSendNotification);s0->mute.onClick();if(measure().first>1e-4f)return (void)done(__LINE__);
   s0->mute.setToggleState(false,dontSendNotification);s0->mute.onClick();
   s1->solo.setToggleState(true,dontSendNotification);s1->solo.onClick();if(measure().first>1e-4f)return (void)done(__LINE__);
   s1->solo.setToggleState(false,dontSendNotification);s1->solo.onClick();if(measure().first<.01f)return (void)done(__LINE__);
   // Bus 4 strip: fader, pan, mute; soloing another bus silences it.
   auto& bus=*outputStrips[3];
   busSliders[3].setValue(-6.0206,sendNotificationSync);if(!near(measure().first,base.first*.5f,base.first*.02f))return (void)done(__LINE__);
   busSliders[3].setValue(0,sendNotificationSync);
   bus.setPanForTest(1.f);{auto o=measure();if(o.first>1e-4f||o.second<.01f)return (void)done(__LINE__);}bus.setPanForTest(0.f);
   bus.setMuteForTest(true);if(measure().first>1e-4f)return (void)done(__LINE__);bus.setMuteForTest(false);
   outputStrips[5]->setSoloForTest(true);if(measure().first>1e-4f)return (void)done(__LINE__);outputStrips[5]->setSoloForTest(false);
   if(!near(measure().first,base.first,base.first*.02f))return (void)done(__LINE__);
   // Master fader and mute.
   master.setValue(-6.0206,sendNotificationSync);if(!near(measure().first,base.first*.5f,base.first*.02f))return (void)done(__LINE__);master.setValue(0,sendNotificationSync);
   outputStrips[B]->setMuteForTest(true);if(measure().first>1e-4f)return (void)done(__LINE__);outputStrips[B]->setMuteForTest(false);
   // Insert: a crash-safe gain effect (x0.5) on channel 1; its insert button selects that rack; bypass restores.
   e.enabled=false;{auto d=pulse::sandbox::TestSandboxEffect::description("gain");if(e.changeInsertDescription(0,0,&d,true).isNotEmpty())return (void)done(__LINE__);}
   e.enabled=true;{bool half=false;for(int k=0;k<20&&!half;++k)half=near(measure(10).first,base.first*.5f,base.first*.02f);if(!half)return (void)done(__LINE__);}
   s0->onFX(*s0);if(!workspaces.is(Workspace::Mixer)||!rackButton.getToggleState()||rackPanel.selectedRackIndex()!=0)return (void)done(__LINE__);
   e.enabled=false;if(!rackPanel.setBypassForTest(true)||!e.rackAt(0).slots[0].bypass.load())return (void)done(__LINE__);
   e.enabled=true;if(!near(measure().first,base.first,base.first*.02f))return (void)done(__LINE__);
   e.enabled=false;rackPanel.setBypassForTest(false);e.enabled=true;{bool half=false;for(int k=0;k<20&&!half;++k)half=near(measure(10).first,base.first*.5f,base.first*.02f);if(!half)return (void)done(__LINE__);}
   bus.clickInsertForTest();if(rackPanel.selectedRackIndex()!=e.channelCount()+3)return (void)done(__LINE__);
   e.enabled=false;
   // Master pinning: the master strip keeps its place at the right while the channel bank scrolls.
   rackButton.setToggleState(false,dontSendNotification);setSize(1360,800);workspaces.select(Workspace::Mixer);resized();
   // Layout 1 (owner-approved default): the Main Stereo Master is the single, pinned master section and the old strip is hidden.
   {const auto pinned=mainMaster.getBounds();if(mixerLayout!=1||pinned.isEmpty()||!mainMaster.isVisible()||outputStrips[B]->isVisible()||pinned.intersects(view.getBounds()))return (void)done(__LINE__);
    nextBank.onClick();resized();if(mainMaster.getBounds()!=pinned)return (void)done(__LINE__);firstBank.onClick();resized();}
   // Previous layout 0 stays available: its master strip is pinned too.
   mixerLayout=0;resized();
   {const auto pinned=outputStrips[B]->getBounds();if(pinned.isEmpty()||!outputStrips[B]->isVisible()||outputStrips[B]->getParentComponent()==&bank){mixerLayout=1;resized();return (void)done(__LINE__);}
    nextBank.onClick();resized();const bool kept=outputStrips[B]->getBounds()==pinned;firstBank.onClick();mixerLayout=1;resized();if(!kept)return (void)done(__LINE__);}
   // Recall: save, change everything, reopen.
   s0->gain.setValue(-3,sendNotificationSync);s0->pan.setValue(.4,sendNotificationSync);s0->group.setSelectedId(6,sendNotificationSync);s1->mute.setToggleState(true,dontSendNotification);s1->mute.onClick();
   busSliders[5].setValue(-9,sendNotificationSync);master.setValue(-4,sendNotificationSync);
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   s0->gain.setValue(0,sendNotificationSync);s0->pan.setValue(0,sendNotificationSync);s0->group.setSelectedId(1,sendNotificationSync);s1->mute.setToggleState(false,dontSendNotification);s1->mute.onClick();
   busSliders[5].setValue(0,sendNotificationSync);master.setValue(0,sendNotificationSync);e.rackAt(0).slots[0].bypass=true;
   lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isNotEmpty())return (void)done(__LINE__);
   auto* r0=strips[0];auto* r1=strips[1];
   if(!near((float)r0->gain.getValue(),-3.f,.05f)||!near(r0->c.pan.load(),.4f,.01f)||r0->c.bus.load()!=5||!r1->c.mute.load()||!r1->mute.getToggleState())return (void)done(__LINE__);
   if(!near((float)busSliders[5].getValue(),-9.f,.05f)||!near((float)master.getValue(),-4.f,.05f)||!e.rackAt(0).slots[0].plugin||e.rackAt(0).slots[0].bypass.load())return (void)done(__LINE__);
  }();
  // PH12 strip alternatives: every style shows the loaded insert by name with its bypass state, and a click on the
  // light bypasses it through the rack panel; style 0 (approved) keeps the insert buttons.
  if(ok&&!strips.isEmpty()){auto& rack=e.channelInserts[0];auto& x=rack.slots[2];x.plugin=std::make_unique<SampleInsert>("Strip Test EQ");x.bypass=false;
   for(int st=1;st<=3;++st){setStripStyleForCapture(st);auto* s=strips[0];s->refreshInserts();s->inserts.open=true;s->inserts.refresh();
    if(!s->inserts.isVisible()||s->fx.isVisible()||s->inserts.rows.size()<3||s->inserts.rows[2].name!="Strip Test EQ"||s->inserts.rows[2].state!=1){ok=fail(__LINE__);break;}}
   if(ok){strips[0]->inserts.onBypass(2);if(!x.bypass.load()||(strips[0]->inserts.refresh(),strips[0]->inserts.rows[2].state!=2))ok=fail(__LINE__);}
   setStripStyleForCapture(0);if(ok&&(strips[0]->inserts.isVisible()||!strips[0]->fx.isVisible()))ok=fail(__LINE__);
   setStripStyleForCapture(3);if(ok&&(mixerLayout!=1||!strips[0]->inserts.isVisible()||strips[0]->fx.isVisible()))ok=fail(__LINE__); // Design C (candidate, Phase 4A.1) keeps layout 1 and the insert list
   setStripStyleForCapture(1);if(ok&&(mixerLayout!=1||!strips[0]->inserts.isVisible()))ok=fail(__LINE__); // owner-approved default: layout 1 + strip A
   rackPanel.closeEditor();x.plugin.reset();x.bypass=false;}
  e.enabled=false;e.audioDeviceStopped();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 pulse::SpectrumCapture& spectrumSourceForCapture(){return e.masterSpectrum;}
 // RC2-compatible copy of a project file: everything except the AI Mix section, written to a new
 // file; the original is not touched. Refuses formats newer than RC2 reads (16).
 static String stripAiMixSection(const File& source,const File& destination){
  if(source==destination)return "Choose a new file name; the original project is kept unchanged.";
  if(!source.existsAsFile()||source.getSize()>64*1024*1024)return "Project not found.";
  auto root=XmlDocument::parse(source);if(!root||!root->hasTagName("PulseProject"))return "Not a Pulse project.";
  if(root->getIntAttribute("version")>16)return "This project uses a format newer than 0.29.0-rc2 reads.";
  while(auto* x=root->getChildByName("AIMix"))root->removeChildElement(x,true);
  while(auto* x=root->getChildByName("AIPro"))root->removeChildElement(x,true);   // Phase 5 section (rc2 does not know it either)
  TemporaryFile temp(destination);if(!root->writeTo(temp.getFile())||!temp.overwriteTargetFileWithTemporary())return "Could not write "+destination.getFullPathName()+".";
  auto check=XmlDocument::parse(destination);if(!check||check->getChildByName("AIMix")||check->getChildByName("AIPro"))return "The copy could not be verified.";
  return {};
 }
 void rc2Dialog(bool fromFile){
  auto done=[this](const String& error,const File& f){AlertWindow::showMessageBoxAsync(error.isEmpty()?MessageBoxIconType::InfoIcon:MessageBoxIconType::WarningIcon,error.isEmpty()?"RC2-compatible copy saved":"Copy not saved",error.isEmpty()?"Saved "+f.getFullPathName()+" without AI Mix settings. The original project is unchanged.":error);};
  if(!fromFile){chooser=std::make_unique<FileChooser>("Export RC2-compatible copy",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Project (RC2).pulse"),"*.pulse");
   chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[this,done](const FileChooser& f){auto file=f.getResult();if(file==File{})return;file=file.withFileExtension("pulse");done(saveProjectTo(file,false),file);});return;}
  chooser=std::make_unique<FileChooser>("Project to copy for RC2",File::getSpecialLocation(File::userDocumentsDirectory),"*.pulse");
  chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[this,done](const FileChooser& f){auto source=f.getResult();if(source==File{})return;
   const auto target=source.getSiblingFile(source.getFileNameWithoutExtension()+" (RC2).pulse").getNonexistentSibling(false);done(stripAiMixSection(source,target),target);});
 }
 // Per-channel AI Mix controls (strip and broadcast-row indicators).
 void showAiChannelMenu(pulse::aimix::Target t,int i){
  auto& g=aiMix.engine(t);if(i<0||i>=g.size())return;const auto& k=g.config[(size_t)i];const auto& st=g.states()[(size_t)i];
  PopupMenu m;m.addSectionHeader(String(pulse::aimix::targetName(t))+": "+String(aiMix.names(t)[(size_t)i]));
  m.addItem(1,"AI on this channel",true,!k.excluded);m.addItem(2,"Lock (AI leaves it alone)",true,k.locked);
  m.addItem(3,"Manual override (hold until released)",true,st.owner==pulse::aimix::Owner::Manual);
  m.addSeparator();m.addItem(4,"Show AI Mix Assistant");
  m.addSectionHeader(String::formatted("AI %+.1f dB, %s, %s %.0f%%",aiMix.appliedChannelDb(t,i),pulse::aimix::ownerName(st.owner),pulse::aimix::contentName(st.content),st.confidence*100.f));
  Component::SafePointer<Main> self(this);
  m.showMenuAsync({},[self,t,i](int id){if(!self||id<=0)return;auto& h=self->aiMix;auto& eng=h.engine(t);if(i>=eng.size())return;
   if(id==1)h.setChannelEnabled(t,i,eng.config[(size_t)i].excluded);
   else if(id==2)h.setChannelLocked(t,i,!eng.config[(size_t)i].locked);
   else if(id==3)h.setChannelManual(t,i,eng.states()[(size_t)i].owner!=pulse::aimix::Owner::Manual);
   else if(id==4){if(pulse::aimix::Host::isFoh(t)){self->workspaces.select(Workspace::Mixer);self->aiMixButton.setToggleState(true,dontSendNotification);self->mixerAi.selectTarget(t);}else{self->workspaces.select(6);self->broadcastPage.showAiPanelForTest(true);self->broadcastAi.selectTarget(t);}self->resized();}
   h.tickForTest(0.0);});
 }
 // UI capture: the AI Mix Assistant open in the Mixer, Broadcast and AI Engineer workspaces.
 void captureAiMixPanels(){PNGImageFormat png;prepareMixerSampleForCapture();setSize(1700,1000);
  auto shot=[&](const String& name){resized();auto img=createComponentSnapshot(getLocalBounds(),true,1.f);auto f=File::getCurrentWorkingDirectory().getChildFile(name);f.deleteFile();if(auto st=f.createOutputStream())png.writeImageToStream(img,*st);};
  for(int k=0;k<3;++k)aiMix.tickForTest();
  workspaces.select(Workspace::Mixer);aiMixButton.setToggleState(true,dontSendNotification);shot("PulseStudio-UI-AIMix-Mixer.png");aiMixButton.setToggleState(false,dontSendNotification);
  /* Strip indicators while the AI is adjusting: offsets on most channels, one locked, one in manual override, one excluded. */
  {using pulse::aimix::Target;using pulse::aimix::Mode;aiMix.setFohAllowed(true);aiMix.start(Target::FOH,Mode::Live);auto& f=aiMix.engine(Target::FOH);std::vector<float> o((size_t)f.size(),0.f);const float v[]={-2.5f,-1.f,0.f,-4.f,1.5f,-3.f,0.f,0.f,2.f,1.f,-1.5f};for(size_t i=0;i<o.size()&&i<11;++i)o[i]=v[i];f.setOffsetsForTest(o);
   aiMix.setChannelLocked(Target::FOH,2,true);aiMix.setChannelManual(Target::FOH,3,true);aiMix.setChannelEnabled(Target::FOH,6,false);
   for(int k=0;k<3;++k){aiMix.tickForTest();f.setOffsetsForTest(o);aiMix.tickForTest(0.0);for(auto* st:strips)st->updateAuto(1,true,1,false);}
   shot("PulseStudio-UI-AIMix-Strips.png");
   aiMix.setChannelLocked(Target::FOH,2,false);aiMix.setChannelManual(Target::FOH,3,false);aiMix.setChannelEnabled(Target::FOH,6,true);f.setOffsetsForTest(std::vector<float>((size_t)f.size(),0.f));aiMix.stop(Target::FOH);aiMix.setFohAllowed(false);aiMix.tickForTest(0.0);}
  workspaces.select(6);resized();broadcastPage.showAiPanelForTest(true);shot("PulseStudio-UI-AIMix-Broadcast.png");broadcastPage.showAiPanelForTest(false);
  workspaces.select(8);resized();aiPage.showAiPanelForTest(true);shot("PulseStudio-UI-AIMix-Engineer.png");aiPage.showAiPanelForTest(false);}
 // Phase 5 (AI-P5-01): operating modes, Main/Broadcast isolation, operator controls (approval,
 // undo, bypass, restore, locking, limits, Hybrid hand-over), processing glides, projects, no
 // arming or LIVE changes, audio stability and tick cost. Synthetic signals only.
 bool testProMix(){
  using pulse::aimix::Target;using pulse::aimix::Mode;using pulse::aimix::Owner;using namespace pulse::promix;
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<3)return fail(__LINE__);
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-promix-test.pulse");project.deleteFile();
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> v(256),k(256),l(256),r(256);const float* ins[2]{v.data(),k.data()};float* outs[2]{l.data(),r.data()};double phase=0;
  double clock=5000.0;aiMix.clockForTest=clock;proMix.clockForTest=clock;bool finite=true;float maxTrimStep=0.f,lastTrim=0.f;
  auto run=[&](double seconds,float vocal,float keys){for(double t=0;t<seconds;t+=1.0/15.0){for(int b=0;b<12;++b){for(int i=0;i<256;++i){const float s=(float)std::sin(phase);phase+=2*MathConstants<double>::pi*220/48000;v[(size_t)i]=vocal*s;k[(size_t)i]=keys*s;}
     e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});for(int i=0;i<256;++i)finite=finite&&std::isfinite(l[(size_t)i])&&std::isfinite(r[(size_t)i]);}
     clock+=1.0/15.0;aiMix.clockForTest=clock;proMix.clockForTest=clock;aiMix.tickForTest();proMix.tickForTest();
     const float tr=e.ch[0].trimDb.load();maxTrimStep=std::max(maxTrimStep,std::abs(tr-lastTrim));lastTrim=tr;}};
  for(int i=0;i<strips.size();++i){strips[i]->c.source=-1;strips[i]->c.rightSource=-1;strips[i]->name.setText("CH "+String(i+1),dontSendNotification);strips[i]->role.setSelectedId(1,sendNotificationSync);strips[i]->c.broadcastSource=-2;strips[i]->c.broadcastGain=.5f;}
  strips[0]->c.source=0;strips[0]->name.setText("Lead",dontSendNotification);strips[0]->role.setSelectedId(2,sendNotificationSync);
  strips[1]->c.source=1;strips[1]->name.setText("Keys",dontSendNotification);strips[1]->role.setSelectedId(7,sendNotificationSync);
  for(int i=0;i<2;++i){e.ch[(size_t)i].mute=false;e.ch[(size_t)i].broadcastMute=false;}
  e.enabled=true;mode.setSelectedId(1,sendNotificationSync);broadcastPage.setModeForTest(1);
  // Output assignments, record arming and the engine state are recorded here and must be identical at the end.
  const bool liveBefore=e.enabled.load();
  auto armedNow=[&]{int n=e.broadcastPair.load()*7+e.masterPair.load()*3;for(auto& a:e.auxPair)n+=a.load()*11;for(auto& c:e.broadcastCopyPair)n+=c.load()*13;for(auto& d:e.busDirect)n+=d.first.load()*17;for(int i=0;i<e.channelCount();++i)n+=e.ch[(size_t)i].recordArm.load();return n;};
  const int armedBefore=armedNow();
  // A. Defaults: Assisted on both mixes (owner decision), processing never automatic, nothing running.
  // Assisted: automatic level moves refused with a reason; Suggest allowed.
  if(defaultMode!=OpMode::Assisted||proMix.state(Mix::Main).mode!=OpMode::Assisted||proMix.state(Mix::Broadcast).mode!=OpMode::Assisted||proMix.state(Mix::Main).limits.allowProcessing)return fail(__LINE__);
  for(int t=0;t<pulse::aimix::targetCount;++t)if(aiMix.engine((Target)t).settings.mode!=Mode::Off)return fail(__LINE__);
  proMix.setMode(Mix::Main,OpMode::Assisted);proMix.setMode(Mix::Broadcast,OpMode::Assisted);
  if(aiMix.start(Target::Broadcast,Mode::Live).isEmpty()||aiMix.engine(Target::Broadcast).settings.mode==Mode::Live)return fail(__LINE__);
  if(aiMix.start(Target::Broadcast,Mode::LearnBalance).isEmpty())return fail(__LINE__);
  if(aiMix.start(Target::Broadcast,Mode::Suggest).isNotEmpty())return fail(__LINE__);
  aiMix.stop(Target::Broadcast);
  // B. Manual: recommendations only. Apply and approvals refused, nothing in the queue.
  proMix.setMode(Mix::Main,OpMode::Manual);run(4,.99f,.05f);
  if(!proMix.state(Mix::Main).queue.pending().empty()||aiMix.applySuggestions(Target::FOH)!=0)return fail(__LINE__);
  {bool trimRec=false;for(auto& x:proMix.state(Mix::Main).analysis.recommendations)trimRec|=x.key=="0:trim";if(!trimRec)return fail(__LINE__);}   // the hot input is analysed
  if(proMix.approve(Mix::Main,1).isEmpty()||std::abs(e.ch[0].trimDb.load())>1e-6f)return fail(__LINE__);
  // C. Assisted: the hot lead vocal input gets a gain-staging proposal; approval glides the trim
  // smoothly (0.1 dB per tick) and says Broadcast hears it (shared strip); Undo restores.
  proMix.setMode(Mix::Main,OpMode::Assisted);run(1,.99f,.05f);
  std::uint64_t trimId=0;Recommendation trimRec;for(auto& [id,x]:proMix.state(Mix::Main).queue.pending())if(x.key=="0:trim"){trimId=id;trimRec=x;}
  if(!trimId||trimRec.to>=0.f||trimRec.to<-proMix.state(Mix::Main).limits.maxTrimStepDb-1e-4f||!trimRec.sharedWithBroadcast)return fail(__LINE__);
  if(!proMix.approve(Mix::Main,trimId).contains("Broadcast"))return fail(__LINE__);
  maxTrimStep=0.f;lastTrim=e.ch[0].trimDb.load();run(3,.99f,.05f);
  if(std::abs(e.ch[0].trimDb.load()-trimRec.to)>1e-3f||maxTrimStep>.1f+1e-4f)return fail(__LINE__);
  if(!proMix.undo(Mix::Main)||std::abs(e.ch[0].trimDb.load())>1e-4f)return fail(__LINE__);
  // D. Broadcast isolation: its analysis never proposes strip processing; its level, mode and bypass
  // never reach Main.
  proMix.setMode(Mix::Broadcast,OpMode::Autonomous);run(1,.99f,.05f);
  for(auto& x:proMix.state(Mix::Broadcast).analysis.recommendations)if(x.appliable())return fail(__LINE__);
  if(!proMix.state(Mix::Broadcast).queue.pending().empty()||proMix.state(Mix::Main).mode!=OpMode::Assisted)return fail(__LINE__);
  if(aiMix.start(Target::FOH,Mode::Live).isEmpty())return fail(__LINE__);   // Main still Assisted (and FOH not allowed)
  if(aiMix.start(Target::Broadcast,Mode::Live).isNotEmpty())return fail(__LINE__);
  run(20,.05f,.6f);
  {const float bcOffset=aiMix.engine(Target::Broadcast).states()[1].offsetDb;if(bcOffset>-.5f||std::abs(e.ch[1].aiGain.load()-1.f)>1e-6f||e.ch[1].aiBroadcastGain.load()>.95f)return fail(__LINE__);
   proMix.setBypass(Mix::Broadcast,true);if(e.ch[1].aiBroadcastGain.load()!=1.f||aiMix.engine(Target::Broadcast).states()[1].offsetDb!=bcOffset||e.ch[1].aiGain.load()!=1.f)return fail(__LINE__);
   if(aiMix.start(Target::Broadcast,Mode::Live).isEmpty())return fail(__LINE__);   // no Start while bypassed
   proMix.setBypass(Mix::Broadcast,false);run(.2,.05f,.6f);if(e.ch[1].aiBroadcastGain.load()>.95f)return fail(__LINE__);}
  // E. Mode change holds a running engine; operator limits bound the offsets and their speed.
  proMix.setMode(Mix::Broadcast,OpMode::Assisted);if(aiMix.engine(Target::Broadcast).settings.mode!=Mode::Hold)return fail(__LINE__);
  proMix.setMode(Mix::Broadcast,OpMode::Autonomous);{Limits lim;lim.maxGainChangeDb=2.f;lim.maxGainRateDbPerSec=.5f;proMix.setLimits(Mix::Broadcast,lim);}
  aiMix.engine(Target::Broadcast).setOffsetsForTest(std::vector<float>((size_t)e.broadcastChannelCount(),0.f));
  if(aiMix.start(Target::Broadcast,Mode::Live).isNotEmpty())return fail(__LINE__);
  {float prev=0.f,step=0.f,lowest=0.f;for(int t=0;t<15*20;++t){run(1.0/15.0,.05f,.6f);const float o=aiMix.engine(Target::Broadcast).states()[1].offsetDb;step=std::max(step,std::abs(o-prev));prev=o;lowest=std::min(lowest,o);}
   if(lowest<-2.05f||lowest>-1.f||step>.5f/15.f+1e-3f)return fail(__LINE__);
   pulse::testLogLine("promix: Broadcast keys offset "+String(lowest,2)+" dB within the 2 dB limit, fastest step "+String(step*15.f,2)+" dB/s (limit 0.5)");}
  aiMix.stop(Target::Broadcast);proMix.setLimits(Mix::Broadcast,Limits{});
  // F. Hybrid on Main: only the channel handed to the AI moves; the engineer's channel stays at 0 dB.
  aiMix.setFohAllowed(true);proMix.setMode(Mix::Main,OpMode::Hybrid);proMix.setManaged(Mix::Main,1,true);
  if(!proMix.isManaged(Mix::Main,1)||proMix.isManaged(Mix::Main,0))return fail(__LINE__);
  if(aiMix.start(Target::FOH,Mode::Live).isNotEmpty())return fail(__LINE__);
  run(20,.05f,.6f);
  {const auto& st=aiMix.engine(Target::FOH).states();if(st[0].owner!=Owner::Engineer||std::abs(st[0].offsetDb)>.05f||st[1].owner!=Owner::AI||st[1].offsetDb>-.5f)return fail(__LINE__);
   if(aiMix.indicator(Target::FOH,0)!=6)return fail(__LINE__);}
  aiMix.stop(Target::FOH);
  // G. Autonomous processing: only with "allow processing", never on a channel that feeds Broadcast,
  // never on a locked channel; bypass parks it, release returns it, Restore undoes it.
  proMix.setMode(Mix::Main,OpMode::Autonomous);run(1,.99f,.05f);
  if(std::abs(e.ch[0].trimDb.load())>1e-4f)return fail(__LINE__);   // processing not allowed yet
  {Limits lim;lim.allowProcessing=true;proMix.setLimits(Mix::Main,lim);}run(2,.99f,.05f);
  if(std::abs(e.ch[0].trimDb.load())>1e-4f)return fail(__LINE__);   // shared with Broadcast: never automatic
  strips[0]->c.broadcastSource=-1;aiMix.engine(Target::FOH).config[0].locked=true;run(2,.99f,.05f);
  if(std::abs(e.ch[0].trimDb.load())>1e-4f)return fail(__LINE__);   // locked: never automatic
  aiMix.engine(Target::FOH).config[0].locked=false;maxTrimStep=0.f;lastTrim=0.f;run(4,.99f,.05f);
  const float autoTrim=e.ch[0].trimDb.load();if(autoTrim>-.5f||maxTrimStep>.1f+1e-4f)return fail(__LINE__);
  proMix.setBypass(Mix::Main,true);if(std::abs(e.ch[0].trimDb.load())>1e-4f||e.ch[0].aiGain.load()!=1.f)return fail(__LINE__);
  run(1,.99f,.05f);if(std::abs(e.ch[0].trimDb.load())>1e-4f)return fail(__LINE__);   // nothing new while bypassed
  proMix.setBypass(Mix::Main,false);if(std::abs(e.ch[0].trimDb.load()-autoTrim)>1e-3f)return fail(__LINE__);
  // Operator override: a trim the operator sets is kept by Restore.
  e.ch[1].hp=45.f;proMix.restore(Mix::Main);if(std::abs(e.ch[0].trimDb.load())>1e-4f||e.ch[1].hp.load()!=45.f)return fail(__LINE__);
  {Limits off;proMix.setLimits(Mix::Main,off);}e.ch[1].hp=0.f;strips[0]->c.broadcastSource=-2;
  // H. Quality, clarity, reference: a loud accompaniment lowers the score and the clarity.
  proMix.setMode(Mix::Main,OpMode::Assisted);
  run(12,.3f,.02f);const auto goodQ=proMix.state(Mix::Main).quality;
  run(12,.05f,.9f);const auto badQ=proMix.state(Mix::Main).quality;
  if(!goodQ.valid||!badQ.valid||badQ.score>=goodQ.score)return fail(__LINE__);
  {Reference ref;ref.valid=true;ref.integratedLufs=-16.f;for(int b=0;b<bandCount;++b)ref.tonal[(size_t)b]=b>=6?12.f:-6.f;proMix.setReferenceForTest(Mix::Main,ref);run(1,.05f,.9f);
   if(proMix.referenceRecommendations(Mix::Main).empty())return fail(__LINE__);proMix.clearReference(Mix::Main);}
  pulse::testLogLine("promix: quality "+String(juce::roundToInt(goodQ.score))+" (clarity "+String(goodQ.clarity,2)+") with the vocal ahead, "+String(juce::roundToInt(badQ.score))+" (clarity "+String(badQ.clarity,2)+") with the keys on top (synthetic sines)");
  // I. Profiles set the balance profile and the loudness target of their own mix only.
  proMix.setProfile(Mix::Broadcast,5);if(aiMix.engine(Target::Broadcast).settings.profile!=1||aiMix.engine(Target::Broadcast).settings.targetLufs!=profile(5).broadcastLufs||aiMix.engine(Target::FOH).settings.profile!=0)return fail(__LINE__);
  // J. Nothing armed, LIVE unchanged, audio finite throughout.
  if(armedNow()!=armedBefore||e.enabled.load()!=liveBefore||!finite)return fail(__LINE__);
  // K. Projects: defaults write no section; settings come back; load never starts anything;
  // a malformed section refuses the project; RC2 copies drop it.
  e.enabled=false;e.audioDeviceStopped();
  {proMix.setMode(Mix::Main,defaultMode);proMix.setMode(Mix::Broadcast,defaultMode);proMix.setProfile(Mix::Broadcast,0);proMix.setManaged(Mix::Main,1,false);
   if(saveProjectTo(project).isNotEmpty())return fail(__LINE__);auto x=XmlDocument::parse(project);if(!x||x->getChildByName("AIPro"))return fail(__LINE__);}
  proMix.setMode(Mix::Main,OpMode::Hybrid);proMix.setManaged(Mix::Main,1,true);proMix.setProfile(Mix::Broadcast,6);{Limits lim;lim.maxGainChangeDb=3.f;lim.allowProcessing=true;proMix.setLimits(Mix::Main,lim);}
  if(saveProjectTo(project).isNotEmpty())return fail(__LINE__);
  proMix.setMode(Mix::Main,OpMode::Manual);proMix.setManaged(Mix::Main,1,false);proMix.setProfile(Mix::Broadcast,0);proMix.setLimits(Mix::Main,Limits{});
  lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isNotEmpty())return fail(__LINE__);
  {const auto& m=proMix.state(Mix::Main);if(m.mode!=OpMode::Hybrid||!proMix.isManaged(Mix::Main,1)||m.limits.maxGainChangeDb!=3.f||!m.limits.allowProcessing||proMix.state(Mix::Broadcast).profile!=6)return fail(__LINE__);}
  for(int t=0;t<pulse::aimix::targetCount;++t)if(aiMix.engine((Target)t).settings.mode!=Mode::Off)return fail(__LINE__);
  {auto rc2=project.getSiblingFile("pulse-promix-test (RC2).pulse");rc2.deleteFile();if(stripAiMixSection(project,rc2).isNotEmpty())return fail(__LINE__);auto x=XmlDocument::parse(rc2);if(!x||x->getChildByName("AIPro"))return fail(__LINE__);rc2.deleteFile();}
  {auto x=XmlDocument::parse(project);x->getChildByName("AIPro")->getChildElement(0)->setAttribute("mode",9);x->writeTo(project);lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return fail(__LINE__);
   if(proMix.state(Mix::Main).mode!=OpMode::Hybrid)return fail(__LINE__);}   // refused: nothing changed
  {auto x=XmlDocument::parse(project);x->getChildByName("AIPro")->getChildElement(0)->setAttribute("mode",2);x->getChildByName("AIPro")->getChildElement(0)->setAttribute("maxGain",50);x->writeTo(project);lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return fail(__LINE__);}
  // L. Cost of one Phase 5 tick on this console.
  {double worst=0,sum=0;for(int t=0;t<60;++t){proMix.tickForTest();sum+=proMix.lastTickMicros();worst=std::max(worst,proMix.lastTickMicros());}
   pulse::testLogLine("promix: tick "+String(sum/60.0,1)+" us mean, "+String(worst,1)+" us max for "+String(e.channelCount())+" Main + "+String(e.broadcastChannelCount())+" Broadcast channels (message thread)");}
  proMix.setMode(Mix::Main,defaultMode);proMix.setMode(Mix::Broadcast,defaultMode);proMix.setLimits(Mix::Main,Limits{});proMix.setLimits(Mix::Broadcast,Limits{});
  aiMix.clockForTest=-1;proMix.clockForTest=-1;project.deleteFile();
  return true;
 }
 // AI Mix: offsets in the existing gain stages (no added latency, FOH and Broadcast isolated),
 // ownership (manual, automation, lock), defaults and refusals, Control Room commands with
 // Review/Apply/Undo, panels in Mixer/Broadcast/AI Engineer, save and reopen, and tick cost.
 bool testAiAutoMix(){
   // Phase 5: new sessions start in Assisted (no automatic moves). This verified group exercises Live, so both mixes run in Autonomous; the default is restored before its save/reopen part.
   proMix.setMode(pulse::promix::Mix::Main,pulse::promix::OpMode::Autonomous);proMix.setMode(pulse::promix::Mix::Broadcast,pulse::promix::OpMode::Autonomous);
  using pulse::aimix::Target;using pulse::aimix::Mode;using pulse::aimix::Owner;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  // A. Audio path: a FOH offset changes only FOH, a Broadcast offset only Broadcast; no added latency.
  {Engine dual;if(!dual.addChannel())return fail(__LINE__);const int n=256;dual.playback.setSize(2,n);for(auto& b:dual.buses)b.setSize(2,n);
   auto& d=dual.ch[0];d.source=0;d.rightSource=1;d.bus=3;d.gain=1;d.mute=false;d.broadcastGain=.5f;dual.master=.5f;dual.broadcastPair=1;dual.enabled=true;dual.broadcastLimiter.prepare();
   std::vector<float> a(n,.2f);const float* ins[2]{a.data(),a.data()};AudioBuffer<float> out(pulse::defaultOutputChannels,n);float* outs[pulse::defaultOutputChannels];for(int c=0;c<pulse::defaultOutputChannels;++c)outs[c]=out.getWritePointer(c);
   auto settle=[&]{for(int k=0;k<40;++k)dual.audioDeviceIOCallbackWithContext(ins,2,outs,pulse::defaultOutputChannels,n,{});return std::pair<float,float>{out.getSample(0,n-1),out.getSample(2,n-1)};};
   const auto base=settle();if(base.first<.01f||base.second<.005f)return fail(__LINE__);
   d.aiBroadcastGain=.5f;auto x=settle();if(std::abs(x.first-base.first)>1e-5f||std::abs(x.second-base.second*.5f)>base.second*.02f)return fail(__LINE__);
   d.aiBroadcastGain=1.f;d.aiGain=.5f;x=settle();if(std::abs(x.first-base.first*.5f)>base.first*.02f||std::abs(x.second-base.second)>base.second*.02f)return fail(__LINE__);
   // Latency: an impulse comes out at the same sample with and without an AI offset.
   auto firstSample=[&](float ai){d.aiGain=ai;std::vector<float> z(n,0.f);const float* zin[2]{z.data(),z.data()};for(int k=0;k<60;++k)dual.audioDeviceIOCallbackWithContext(zin,2,outs,pulse::defaultOutputChannels,n,{});
    z[17]=1.f;dual.audioDeviceIOCallbackWithContext(zin,2,outs,pulse::defaultOutputChannels,n,{});for(int i=0;i<n;++i)if(std::abs(out.getSample(0,i))>1e-6f)return i;return -1;};
   const int i1=firstSample(1.f),i2=firstSample(.5f);if(i1<0||i1!=i2)return fail(__LINE__);
   pulse::testLogLine("ai mix: impulse at sample "+String(i1)+" with and without an AI offset (no added latency)");}
  if(!prepareMixerSampleForCapture()||strips.size()<3)return fail(__LINE__);
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-aimix-test.pulse");project.deleteFile();
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> v(256),k(256),l(256),r(256);const float* ins[2]{v.data(),k.data()};float* outs[2]{l.data(),r.data()};double phase=0;
  double clock=1000.0;aiMix.clockForTest=clock;
  auto run=[&](double seconds,float vocal,float keys){for(double t=0;t<seconds;t+=1.0/15.0){for(int b=0;b<12;++b){for(int i=0;i<256;++i){const float s=(float)std::sin(phase);phase+=2*MathConstants<double>::pi*220/48000;v[(size_t)i]=vocal*s;k[(size_t)i]=keys*s;}
     e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});}clock+=1.0/15.0;aiMix.clockForTest=clock;aiMix.tickForTest();}};
  [&]{
   for(int i=0;i<strips.size();++i){strips[i]->c.source=-1;strips[i]->c.rightSource=-1;strips[i]->name.setText("CH "+String(i+1),dontSendNotification);strips[i]->role.setSelectedId(1,sendNotificationSync);strips[i]->c.broadcastSource=-2;strips[i]->c.broadcastGain=.5f;}
   strips[0]->c.source=0;strips[0]->name.setText("Lead",dontSendNotification);strips[0]->role.setSelectedId(2,sendNotificationSync);
   strips[1]->c.source=1;strips[1]->name.setText("Keys",dontSendNotification);strips[1]->role.setSelectedId(7,sendNotificationSync);
   e.enabled=true;mode.setSelectedId(1,sendNotificationSync);broadcastPage.setModeForTest(1);
   // B. Defaults: everything off; FOH control refused until allowed; legacy riding blocks Live.
   aiMix.load(XmlElement("PulseProject"));run(2,.05f,.5f);
   for(int t=0;t<pulse::aimix::targetCount;++t)if(aiMix.engine((Target)t).settings.mode!=Mode::Off)return (void)done(__LINE__);
   if(aiMix.fohAllowed()||aiMix.start(Target::FOH,Mode::Live).isEmpty()||aiMix.engine(Target::FOH).settings.mode!=Mode::Off)return (void)done(__LINE__);
   broadcastPage.setModeForTest(3);if(aiMix.start(Target::Broadcast,Mode::Live).isEmpty())return (void)done(__LINE__);broadcastPage.setModeForTest(1);
   // C. Broadcast Live: the loud keys come down on Broadcast only; faders and FOH untouched.
   const float fohFader=strips[1]->c.gain.load(),bcFader=e.broadcastChannel(1).broadcastGain.load();
   if(aiMix.start(Target::Broadcast,Mode::Live).isNotEmpty())return (void)done(__LINE__);
   run(30,.05f,.5f);
   const auto& st=aiMix.engine(Target::Broadcast).states();
   if(st.size()<2||st[1].offsetDb>-2.f||st[1].balanceDb<-aiMix.engine(Target::Broadcast).settings.maxMove()-.01f||st[1].duckDb<-aiMix.engine(Target::Broadcast).settings.duckLimit()-.01f||st[1].owner!=Owner::AI||st[0].content!=pulse::aimix::Content::Singing)return (void)done(__LINE__);
   if(e.broadcastChannel(1).aiBroadcastGain.load()>.8f||e.ch[1].aiGain.load()!=1.f||e.ch[0].aiGain.load()!=1.f)return (void)done(__LINE__);
   if(strips[1]->c.gain.load()!=fohFader||e.broadcastChannel(1).broadcastGain.load()!=bcFader)return (void)done(__LINE__);
   pulse::testLogLine("ai mix: broadcast keys "+String(st[1].offsetDb,2)+" dB after 30 s ("+String(st[1].reason)+"), FOH untouched");
   // D. Manual override: moving the broadcast fader freezes that channel's offset at once.
   const float frozen=st[1].offsetDb;e.broadcastChannel(1).broadcastGain=.4f;run(3,.05f,.9f);
   if(aiMix.engine(Target::Broadcast).states()[1].owner!=Owner::Manual||aiMix.engine(Target::Broadcast).states()[1].offsetDb!=frozen)return (void)done(__LINE__);
   run(9,.05f,.5f);if(aiMix.engine(Target::Broadcast).states()[1].owner!=Owner::AI)return (void)done(__LINE__);
   // E. Automation conflict: a Read lane on the keys owns that channel while playing.
   {auto wav=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-aimix.wav");wav.deleteFile();WavAudioFormat f;std::unique_ptr<OutputStream> os(wav.createOutputStream());if(!os)return (void)done(__LINE__);
    std::unique_ptr<AudioFormatWriter> w(f.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return (void)done(__LINE__);os.release();AudioBuffer<float> b(1,48000*30);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());w.reset();
    if(!e.load(wav))return (void)done(__LINE__);}
   e.broadcastAutomation.resize(e.broadcastChannelCount());e.broadcastAutomation.setLane(1,"Keys",{{0.0,-6.f,false,0.f},{60.0,-6.f,false,0.f}});e.broadcastAutomationMode=(int)pulse::bcauto::Mode::Read;e.transport.start();
   {const float before=aiMix.engine(Target::Broadcast).states()[1].offsetDb;run(3,.05f,.9f);if(aiMix.engine(Target::Broadcast).states()[1].owner!=Owner::Automation||aiMix.engine(Target::Broadcast).states()[1].offsetDb!=before)return (void)done(__LINE__);}
   e.transport.stop();e.broadcastAutomation.clearAll();e.broadcastAutomationMode=0;
   // F. Panel lock: the channel is left alone.
   broadcastAi.selectTarget(Target::Broadcast);broadcastAi.toggleLock(1);run(1,.05f,.5f);if(aiMix.engine(Target::Broadcast).states()[1].owner!=Owner::Locked)return (void)done(__LINE__);broadcastAi.toggleLock(1);
   // G. Control Room commands: review, approve while live, apply, undo.
   auto& room=aiPage.controlRoom;
   {const auto& p=room.previewCommand("balance the entire mix");bool found=false;for(auto& c:p.changes)found|=c.scope==pulse::mixai::commands::Scope::autoMix&&c.param==pulse::mixai::commands::Param::aiBalance&&c.band==0;if(!found||p.changes.empty())return (void)done(__LINE__);}
   aiMix.stop(Target::Broadcast);aiMix.engine(Target::Broadcast).setOffsetsForTest(std::vector<float>(64,0.f));run(5,.05f,.5f);   // fresh recommendations, nothing moving
   room.previewCommand("balance the entire mix");if(room.applyPlan(false)!=0)return (void)done(__LINE__);   // live: approval required
   if(room.applyPlan(true)<1)return (void)done(__LINE__);
   {const float o=aiMix.engine(Target::Broadcast).states()[1].offsetDb;if(o>-.5f||o<-3.01f)return (void)done(__LINE__);}
   if(!room.undo()||aiMix.engine(Target::Broadcast).states()[1].offsetDb!=0.f)return (void)done(__LINE__);
   room.previewCommand("lock keys");if(room.applyPlan(true)<1||!aiMix.engine(Target::Broadcast).config[1].locked)return (void)done(__LINE__);room.undo();if(aiMix.engine(Target::Broadcast).config[1].locked)return (void)done(__LINE__);
   room.previewCommand("maintain the selected broadcast loudness at -18 LUFS");if(room.applyPlan(true)<2||aiMix.engine(Target::Broadcast).settings.targetLufs!=-18.f||!aiMix.engine(Target::Broadcast).settings.maintainLoudness||aiMix.engine(Target::Broadcast).settings.mode!=Mode::Live)return (void)done(__LINE__);
   room.previewCommand("stop automatic adjustments");if(room.applyPlan(true)<1||aiMix.engine(Target::Broadcast).settings.mode!=Mode::Off)return (void)done(__LINE__);
   room.previewCommand("maintain my current mix");if(room.applyPlan(true)<1||aiMix.engine(Target::Broadcast).settings.mode!=Mode::Live||!aiMix.engine(Target::Broadcast).config[1].hasReference)return (void)done(__LINE__);
   {std::vector<bool> was;for(int i=0;i<e.channelCount();++i){was.push_back(e.ch[i].mute.load());e.ch[i].mute=true;}   // every FOH channel muted: nothing to balance (new channels no longer start muted)
    const auto& p=room.previewCommand("balance the entire FOH mix");const bool bad=!p.changes.empty()||p.notes.empty();for(int i=0;i<e.channelCount();++i)e.ch[i].mute=(bool)was[(size_t)i];if(bad)return (void)done(__LINE__);}
   for(auto cmd:{"improve vocal clarity","balance the choir","increase instrument presence"}){const auto& p=room.previewCommand(cmd);if(!p.error.empty()||(p.changes.empty()&&p.notes.empty()))return (void)done(__LINE__);}
   // H. Panels in the Mixer, Broadcast and AI Engineer workspaces.
   setSize(1360,800);workspaces.select(Workspace::Mixer);resized();aiMixButton.setToggleState(true,dontSendNotification);resized();if(!mixerAi.isVisible()||mixerAi.getHeight()<150)return (void)done(__LINE__);
   aiMixButton.setToggleState(false,dontSendNotification);resized();
   workspaces.select(6);resized();broadcastPage.showAiPanelForTest(true);if(!broadcastAi.isVisible())return (void)done(__LINE__);broadcastPage.showAiPanelForTest(false);
   workspaces.select(8);resized();aiPage.showAiPanelForTest(true);if(!engineerAi.isVisible())return (void)done(__LINE__);aiPage.showAiPanelForTest(false);
   // H2. Review corrections: recall and DCA ownership, cumulative channel+bus limit, per-channel controls, indicators.
   {auto& B2=aiMix.engine(Target::Broadcast);aiMix.stop(Target::Broadcast);B2.setOffsetsForTest(std::vector<float>(64,0.f));B2.config[1].locked=false;B2.config[1].manual=false;B2.releaseManual(1);
    if(aiMix.start(Target::Broadcast,Mode::Live).isNotEmpty())return (void)done(__LINE__);run(4,.05f,.5f);
    // Broadcast scene recall moves the keys fader: owned as automation, not manual.
    e.broadcastChannel(1).broadcastGain=.5f;broadcastPage.captureSceneForTest(2);e.broadcastChannel(1).broadcastGain=.3f;run(1,.05f,.5f);if(B2.states()[1].owner!=Owner::Manual)return (void)done(__LINE__);B2.releaseManual(1);run(.2,.05f,.5f);
    broadcastPage.recallSceneForTest(2);run(.5,.05f,.5f);if(B2.states()[1].owner!=Owner::Automation)return (void)done(__LINE__);
    // FOH: allow, start, then a FOH scene recall (LIVE off, as the console requires) and a DCA move.
    aiMix.setFohAllowed(true);if(aiMix.start(Target::FOH,Mode::Live).isNotEmpty())return (void)done(__LINE__);run(3,.05f,.5f);
    {auto scene=captureSceneXml();strips[1]->gain.setValue(-20,sendNotificationSync);run(.5,.05f,.5f);if(aiMix.engine(Target::FOH).states()[1].owner!=Owner::Manual)return (void)done(__LINE__);
     aiMix.engine(Target::FOH).releaseManual(1);run(.2,.05f,.5f);applySceneXml(*scene);e.enabled=true;run(.5,.05f,.5f);if(aiMix.engine(Target::FOH).states()[1].owner!=Owner::Automation)return (void)done(__LINE__);}
    run(9,.05f,.5f);strips[0]->c.dca=2;run(.2,.05f,.5f);e.dcaGain[2]=.5f;run(.5,.05f,.5f);if(aiMix.engine(Target::FOH).states()[0].owner!=Owner::Manual)return (void)done(__LINE__);
    e.dcaGain[2]=1.f;strips[0]->c.dca=-1;
    // Cumulative limit: +6 dB on the bus and +6 dB on the channel are applied as +6 dB in total.
    {auto& fb=aiMix.engine(Target::FohBuses);const int bus=juce::jlimit(0,B-1,e.ch[2].bus.load());std::vector<float> bo((size_t)B,0.f);bo[(size_t)bus]=6.f;fb.setOffsetsForTest(bo);
     auto& fg=aiMix.engine(Target::FOH);fg.config[2].locked=true;std::vector<float> co((size_t)fg.size(),0.f);co[2]=6.f;fg.setOffsetsForTest(co);aiMix.tickForTest(0.0);
     const float total=Decibels::gainToDecibels(e.ch[2].aiGain.load())+Decibels::gainToDecibels(e.busAiGain[(size_t)bus].load());
     if(std::abs(total-6.f)>.05f||!aiMix.limitedByBus(Target::FOH,2))return (void)done(__LINE__);
     pulse::testLogLine("ai mix: channel +6 dB on a bus at +6 dB applied as "+String(total,2)+" dB in total");
     bo[(size_t)bus]=0.f;fb.setOffsetsForTest(bo);fg.config[2].locked=false;co[2]=0.f;fg.setOffsetsForTest(co);}
    // Per-channel controls (strip and row menus) and the indicator state the strips draw.
    aiMix.setChannelLocked(Target::FOH,1,true);aiMix.tickForTest(0.0);if(e.ch[1].aiState.load()!=3)return (void)done(__LINE__);
    aiMix.setChannelLocked(Target::FOH,1,false);aiMix.setChannelManual(Target::FOH,1,true);aiMix.tickForTest(0.0);if(e.ch[1].aiState.load()!=4)return (void)done(__LINE__);
    aiMix.setChannelManual(Target::FOH,1,false);aiMix.setChannelEnabled(Target::FOH,1,false);aiMix.tickForTest(0.0);if(e.ch[1].aiState.load()!=6)return (void)done(__LINE__);
    aiMix.setChannelEnabled(Target::FOH,1,true);run(1,.05f,.5f);if(e.ch[1].aiState.load()!=1)return (void)done(__LINE__);
    workspaces.select(Workspace::Mixer);resized();for(int k=0;k<3;++k)strips[1]->updateAuto(1,true,1,false);if(!strips[1]->aiBadge.isVisible())return (void)done(__LINE__);
    aiMix.stop(Target::FOH);aiMix.setFohAllowed(false);}
   // I. Save and reopen: settings and channel choices come back, automatic control does not start.
   aiMix.engine(Target::Broadcast).config[0].priority=5;aiMix.engine(Target::Broadcast).settings.strength=pulse::aimix::Strength::Gentle;aiMix.setFohAllowed(true);
   for(auto m:{pulse::promix::Mix::Main,pulse::promix::Mix::Broadcast})proMix.state(m).mode=pulse::promix::defaultMode;   // Phase 5 default: no AIPro section in this project (RC2 copy checks below)
   e.enabled=false;e.audioDeviceStopped();
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   loadProjectFrom(project);
   const auto& g=aiMix.engine(Target::Broadcast);
   if(g.settings.mode!=Mode::Off||g.settings.strength!=pulse::aimix::Strength::Gentle||g.config.size()<2||g.config[0].priority!=5||!g.config[1].hasReference)return (void)done(__LINE__);
   if(aiMix.fohAllowed()||aiMix.restoredNoteText().isEmpty()||e.broadcastChannel(1).aiBroadcastGain.load()!=1.f)return (void)done(__LINE__);
   // RC2-compatible copies: the original stays byte-identical; only the AI Mix section is removed.
   {const auto before=project.loadFileAsString();auto keep=SystemStats::getEnvironmentVariable("PULSE_KEEP_EXPORTS",{});
    const File dir=keep.isNotEmpty()?File(keep):File::getSpecialLocation(File::tempDirectory);dir.createDirectory();
    const auto copy=dir.getChildFile("ai-project (RC2).pulse"),exported=dir.getChildFile("ai-session (RC2).pulse"),original=dir.getChildFile("ai-project.pulse");copy.deleteFile();exported.deleteFile();
    if(stripAiMixSection(project,project).isEmpty()||stripAiMixSection(project,copy).isNotEmpty()||project.loadFileAsString()!=before)return (void)done(__LINE__);
    auto a=XmlDocument::parse(project);auto b=XmlDocument::parse(copy);if(!a||!b||!a->getChildByName("AIMix")||b->getChildByName("AIMix"))return (void)done(__LINE__);
    a->removeChildElement(a->getChildByName("AIMix"),true);if(!a->isEquivalentTo(b.get(),false))return (void)done(__LINE__);
    if(saveProjectTo(exported,false).isNotEmpty())return (void)done(__LINE__);{auto x=XmlDocument::parse(exported);if(!x||x->getChildByName("AIMix")||x->getIntAttribute("version")!=16)return (void)done(__LINE__);}
    if(keep.isNotEmpty())project.copyFileTo(original);else{copy.deleteFile();exported.deleteFile();}}
   {auto x=XmlDocument::parse(project);x->getChildByName("AIMix")->setAttribute("fohAllowed",7);x->writeTo(project);lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return (void)done(__LINE__);}
   // J. Cost of one host tick (4 mixers), message thread.
   {const double t0=Time::getMillisecondCounterHiRes();for(int i=0;i<300;++i){clock+=1.0/15.0;aiMix.clockForTest=clock;aiMix.tickForTest();}
    pulse::testLogLine("ai mix: host tick "+String((Time::getMillisecondCounterHiRes()-t0)/300.0*1000.0,1)+" us for "+String(strips.size())+" channels x 2 mixers + 2 x "+String(B)+" buses");}
  }();
  aiMix.clockForTest=-1;e.enabled=false;e.transport.stop();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 bool testPluginScanning(){return pulse::testPluginScanning(e);}
 bool testInstrumentRack(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto wavFile=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-rack-test.wav");wavFile.deleteFile();
  auto project=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-rack-test.pulse");project.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(wavFile.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*10);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> zero(256),l(256),r(256);const float* ins[2]{zero.data(),zero.data()};float* outs[2]{l.data(),r.data()};
  auto block=[&]{const double p=e.transport.getCurrentPosition();e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});if(e.transport.isPlaying()&&e.transport.getCurrentPosition()==p)Thread::sleep(2);};
  auto now=[]{return Time::getMillisecondCounterHiRes()*0.001;};
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto ownedA=std::make_unique<pulse::TestSynth>();auto* a=ownedA.get();auto ownedB=std::make_unique<pulse::TestSynth>();auto* b=ownedB.get();
  auto& s0=e.instrumentSlot(0);auto& s2=e.instrumentSlot(2);auto& s3=e.instrumentSlot(3);
  [&]{
   PluginDescription d;a->fillInPluginDescription(d);
   if(s0.adopt(std::move(ownedA),d).isNotEmpty()||s2.adopt(std::move(ownedB),d).isNotEmpty())return (void)done(__LINE__);
   // MIDI assignment: slot 0 on channel 1, slot 2 on channel 2 (any input); slot 3 only from "dev-A".
   s0.setMidiInput({},1);s2.setMidiInput({},2);
   e.midiRouter.handleIncomingMidiMessage(nullptr,MidiMessage::noteOn(1,60,.8f).withTimeStamp(now()));
   e.midiRouter.handleIncomingMidiMessage(nullptr,MidiMessage::noteOn(2,62,.8f).withTimeStamp(now()));
   for(int k=0;k<4;++k)block();
   if(!a->held[60]||a->held[62]||!b->held[62]||b->held[60])return (void)done(__LINE__);
   // PH12-03: the Instruments page shows MIDI activity for the selected slot, and its MIDI input selector is a
   // labelled full-width row wide enough for a long device name at 1366x768 and 1700x1000 (no "...").
   if(s0.midiSeen.load()<1)return (void)done(__LINE__);
   instrumentsPage.selectSlotForTest(0);instrumentsPage.setMidiForTest({},1);instrumentsPage.pollForTest();
   e.midiRouter.handleIncomingMidiMessage(nullptr,MidiMessage::controllerEvent(1,1,64).withTimeStamp(now()));instrumentsPage.pollForTest();
   if(!instrumentsPage.midiLitForTest()||!instrumentsPage.midiActivityForTest().startsWith("1 MIDI message"))return (void)done(__LINE__);
   for(auto [w,h]:std::array<std::pair<int,int>,3>{{{1366,697},{1700,929},{800,529}}}){
    setSize(w,h);workspaces.select(Workspace::Instruments);resized();
    instrumentsPage.addMidiDeviceForTest("KL Essential 88 mk3 MIDI");const auto box=instrumentsPage.midiDeviceBoundsForTest(),rack=instrumentsPage.rackBoundsForTest();
    if(instrumentsPage.midiDeviceTextForTest()!="KL Essential 88 mk3 MIDI"||box.getWidth()<rack.getWidth()-40)return (void)done(__LINE__);
    if(GlyphArrangement::getStringWidth(instrumentsPage.midiDeviceFontForTest(),"KL Essential 88 mk3 MIDI")>box.getWidth()-box.getHeight()-10)return (void)done(__LINE__);}
   instrumentsPage.selectSlotForTest(0);
   s3.setMidiInput("dev-A",0);if(s3.acceptsMidi(0,MidiMessage::noteOn(1,60,.5f))||!s3.acceptsMidi(String("dev-A").hashCode64(),MidiMessage::noteOn(5,60,.5f)))return (void)done(__LINE__);
   // Each slot is its own pair of virtual inputs; a mixer channel created for slot 2 hears only slot 2.
   if(std::abs(s2.leftChannel()[10]-.25f)>1e-6f||std::abs(s0.leftChannel()[10]-.25f)>1e-6f)return (void)done(__LINE__);
   const auto created=createInstrumentChannel(2);auto& c=e.ch[(size_t)e.channelCount()-1];
   if(c.source.load()!=pulse::LiveInstrument::inputFor(2)||c.rightSource.load()!=pulse::LiveInstrument::inputFor(2)+1)return (void)done(__LINE__);
   // PH12-05: a second Mixer channel click selects the existing channel instead of adding another, and the strip
   // names the instrument instead of its internal input number.
   {const int count=e.channelCount();const auto again=createInstrumentChannel(2);
    if(e.channelCount()!=count||!again.contains("already plays instrument 3"))return (void)done(__LINE__);
    const auto route=strips.getLast()->routeText();if(route.contains("In 2")||!route.startsWith(e.instrumentSlot(2).name()))return (void)done(__LINE__);}
   for(int k=0;k<4;++k)block();if(c.peak.load()<.2f)return (void)done(__LINE__);
   e.midiRouter.handleIncomingMidiMessage(nullptr,MidiMessage::noteOff(2,62).withTimeStamp(now()));for(int k=0;k<6;++k)block();
   if(b->held.any()||!a->held[60]||c.peak.load()>.2f)return (void)done(__LINE__);
   e.midiRouter.handleIncomingMidiMessage(nullptr,MidiMessage::noteOff(1,60).withTimeStamp(now()));block();
   // Arrangement: track "Keys" plays slot 0, track "Pad" plays slot 2, each only through its own instrument.
   if(!e.load(wavFile))return (void)done(__LINE__);
   pulse::TimelineSession session=e.timelineSession();
   pulse::TimelineTrack keys;keys.name="Keys";keys.instrument=pulse::liveInstrumentVoice;keys.notes.push_back({48000,24000,67,.9f});
   pulse::TimelineTrack pad;pad.name="Pad";pad.instrument=pulse::liveInstrumentVoice+2;pad.notes.push_back({48000,96000,48,.9f});
   pulse::PluginAutomation level;level.slot=pulse::instrumentAutomationSlot;level.parameter=0;level.name="Level";level.points={{0,1.f},{120000,1.f},{120001,.5f}};pad.pluginAutomation.push_back(level);
   session.tracks.push_back(keys);session.tracks.push_back(pad);const int keysIndex=(int)session.tracks.size()-2,padIndex=keysIndex+1;
   if(e.setTimeline(session,0.9).isNotEmpty()||s0.playbackNoteCount()!=1||s2.playbackNoteCount()!=1||e.instrumentSlot(1).playbackNoteCount()!=0)return (void)done(__LINE__);
   a->events.clear();b->events.clear();e.transport.setPosition(0.9);e.transport.start();
   for(int k=0;k<4000&&e.transport.getCurrentPosition()<1.4;++k)block();
   if(a->events.empty()||a->events[0].pitch!=67||b->events.empty()||b->events[0].pitch!=48)return (void)done(__LINE__);
   if(std::abs(s2.leftChannel()[128]-.25f)>1e-6f)return (void)done(__LINE__);
   // Parameter automation of the Pad instrument: Level drops to half after 2.5 s.
   for(int k=0;k<4000&&e.transport.getCurrentPosition()<2.6;++k)block();
   if(std::abs(b->level->get()-.5f)>1e-4f||std::abs(s2.leftChannel()[128]-.125f)>1e-6f)return (void)done(__LINE__);
   // Track gain and pan of the Pad track (live, while playing): half gain, hard left.
   if(!e.timeline->setTrackMix((size_t)padIndex,{.5f,-1.f,false,false}))return (void)done(__LINE__);e.refreshInstrumentMix();block();block();
   if(std::abs(s2.leftChannel()[128]-.0625f)>1e-6f||std::abs(s2.rightChannel()[128])>1e-7f||!b->held[48])return (void)done(__LINE__);
   // Mute, and solo of another track, silence the slot; notes keep running (no re-trigger).
   e.timeline->setTrackMix((size_t)padIndex,{.5f,-1.f,true,false});e.refreshInstrumentMix();block();block();if(std::abs(s2.leftChannel()[128])>1e-7f||!b->held[48])return (void)done(__LINE__);
   e.timeline->setTrackMix((size_t)padIndex,{1.f,0.f,false,false});e.timeline->setTrackMix((size_t)keysIndex,{1.f,0.f,false,true});e.refreshInstrumentMix();block();block();
   if(std::abs(s2.leftChannel()[128])>1e-7f)return (void)done(__LINE__);
   e.timeline->setTrackMix((size_t)keysIndex,{1.f,0.f,false,false});e.refreshInstrumentMix();block();block();if(std::abs(s2.leftChannel()[128]-.125f)>1e-6f)return (void)done(__LINE__);
   e.transport.stop();block();if(b->held.any())return (void)done(__LINE__);
   // Overdub into the Pad track from slot 2: the take keeps the track on instrument 3.
   instrumentsPage.selectSlotForTest(2);instrumentsPage.selectTargetForTest(padIndex);instrumentsPage.armOverdubForTest(true);
   if(!s2.recording.load()||s0.recording.load())return (void)done(__LINE__);
   s2.outputLatency=0;e.transport.setPosition(4.0);e.transport.start();block();
   s2.collector.addMessageToQueue(MidiMessage::noteOn(1,72,.5f).withTimeStamp(now()));block();instrumentsPage.pollForTest();
   for(int k=0;k<40;++k)block();s2.collector.addMessageToQueue(MidiMessage::noteOff(1,72).withTimeStamp(now()));block();instrumentsPage.pollForTest();
   e.transport.stop();instrumentsPage.pollForTest();instrumentsPage.armOverdubForTest(false);
   {auto t=e.timelineSession().tracks[(size_t)padIndex];if(t.instrument!=pulse::liveInstrumentVoice+2||t.notes.size()!=2)return (void)done(__LINE__);}
   // Crash isolation: a crash-safe instrument in slot 3 dies; slots 0 and 2 keep playing.
   if(s3.load(e.pluginFormats,pulse::sandbox::TestSandboxEffect::description("synthcrash"),true).isNotEmpty())return (void)done(__LINE__);
   for(int k=0;k<5;++k){block();Thread::sleep(5);}
   s0.collector.addMessageToQueue(MidiMessage::noteOn(1,60,.8f).withTimeStamp(now()));s3.collector.addMessageToQueue(MidiMessage::noteOn(1,60,.8f).withTimeStamp(now()));
   int k=0;for(;k<300&&!s3.stopped();++k){block();Thread::sleep(5);}
   if(!s3.stopped()||std::abs(s0.leftChannel()[128]-.25f)>1e-6f||s3.leftChannel()[0]!=0.f)return (void)done(__LINE__);
   pulse::testLogLine("instrument rack: slot 4 helper stopped after "+String(k)+" blocks; slot 1 kept playing");
   s0.collector.addMessageToQueue(MidiMessage::noteOff(1,60).withTimeStamp(now()));block();
   // Project recall: a crash-safe instrument (state included) and every MIDI assignment come back;
   // the in-process test synths cannot be opened by a plugin format, so they are reported.
   if(s3.load(e.pluginFormats,pulse::sandbox::TestSandboxEffect::description("synth"),true).isNotEmpty())return (void)done(__LINE__);
   if(saveProjectTo(project).isNotEmpty())return (void)done(__LINE__);
   {auto x=XmlDocument::parse(project);auto* list=x?x->getChildByName("Instruments"):nullptr;if(!list||list->getNumChildElements()!=3)return (void)done(__LINE__);}
   for(int i=0;i<pulse::instrumentSlots;++i){e.instrumentSlot(i).unload();e.instrumentSlot(i).setMidiInput({},0);}
   pulse::pluginsafety::notices().clear();loadProjectFrom(project);
   if(!s3.loaded()||!s3.sandboxed()||s3.midiDevice!="dev-A"||s0.midiChannel.load()!=1||s2.midiChannel.load()!=2||s0.loaded()||s2.loaded())return (void)done(__LINE__);
   {bool reported=false;for(auto& n:lastSafetyNotices)reported|=n.contains("Instrument 1 (Test synth) was not restored");if(!reported)return (void)done(__LINE__);}
   {auto t=e.timelineSession().tracks;if((int)t.size()<=padIndex||t[(size_t)padIndex].instrument!=pulse::liveInstrumentVoice+2||t[(size_t)padIndex].pluginAutomation.size()!=1)return (void)done(__LINE__);}
   // A malformed rack section rejects the project.
   {auto x=XmlDocument::parse(project);x->getChildByName("Instruments")->getChildElement(0)->setAttribute("slot",9);x->writeTo(project);}
   lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return (void)done(__LINE__);
  }();
  e.transport.stop();for(int i=0;i<pulse::instrumentSlots;++i){e.instrumentSlot(i).unload();e.instrumentSlot(i).setMidiInput({},0);}
  e.setTransportSource(nullptr);e.audioDeviceStopped();wavFile.deleteFile();project.deleteFile();project.getSiblingFile(project.getFileName()+".bak").deleteFile();
  return ok;
 }
 // Live instrument: MIDI input, the virtual mixer input, Arrangement notes at the
 // right sample, stop/jump note-offs, invalid output, and overdub into a track.
 bool testLiveInstrument(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto wavFile=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-live-test.wav");wavFile.deleteFile();
  {WavAudioFormat wav;std::unique_ptr<OutputStream> os(wavFile.createOutputStream());if(!os)return fail(__LINE__);
   std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(os.get(),48000,1,16,{},0));if(!w)return fail(__LINE__);os.release();
   AudioBuffer<float> b(1,48000*10);b.clear();w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());}
  pulse::bench::SyntheticDevice device(48000,256,2,2);e.audioDeviceAboutToStart(&device);
  std::vector<float> zero(256),l(256),r(256);const float* ins[2]{zero.data(),zero.data()};float* outs[2]{l.data(),r.data()};
  auto block=[&]{const double p=e.transport.getCurrentPosition();e.audioDeviceIOCallbackWithContext(ins,2,outs,2,256,{});if(e.transport.isPlaying()&&e.transport.getCurrentPosition()==p)Thread::sleep(2);};
  auto playUntil=[&](double t){for(int k=0;k<48000*60/256&&e.transport.getCurrentPosition()<t;++k)block();};
  auto now=[]{return Time::getMillisecondCounterHiRes()*0.001;};
  bool ok=true;auto done=[&](int line){ok=false;return fail(line);};
  auto synthOwned=std::make_unique<pulse::TestSynth>();auto* synth=synthOwned.get();
  [&]{
   PluginDescription d;synth->fillInPluginDescription(d);
   if(e.instrument.adopt(std::move(synthOwned),d).isNotEmpty()||!e.instrument.loaded())return (void)done(__LINE__);
   // Live MIDI plays the instrument; a mixer channel patched to the virtual input sees it.
   if(!e.addChannel())return (void)done(__LINE__);rebuildStrips();
   auto& c=e.ch[(size_t)e.channelCount()-1];c.source=pulse::LiveInstrument::inputIndex;c.rightSource=pulse::LiveInstrument::inputIndex+1;
   e.instrument.collector.addMessageToQueue(MidiMessage::noteOn(1,60,.8f).withTimeStamp(now()));
   for(int k=0;k<4;++k)block();
   if(!synth->held[60]||e.instrument.peak.load()<.2f||std::abs(e.instrument.leftChannel()[10]-.25f)>1e-6f)return (void)done(__LINE__);
   if(c.peak.load()<.2f)return (void)done(__LINE__);
   e.instrument.collector.addMessageToQueue(MidiMessage::noteOff(1,60).withTimeStamp(now()));block();if(synth->held.any())return (void)done(__LINE__);
   // Arrangement: a track set to Live instrument plays through the plugin on the exact sample.
   if(!e.load(wavFile))return (void)done(__LINE__);
   auto session=e.timelineSession();if(session.tracks.empty())return (void)done(__LINE__);
   pulse::TimelineTrack midiTrack;midiTrack.name="Keys";midiTrack.instrument=pulse::liveInstrumentVoice;midiTrack.notes.push_back({48000,24000,67,.9f});
   session.tracks.push_back(midiTrack);if(e.setTimeline(session,0.9).isNotEmpty()||e.instrument.playbackNoteCount()!=1)return (void)done(__LINE__);
   synth->events.clear();e.transport.start();
   // Expected synth sample of the note boundaries; stalled blocks (read-ahead catching up) advance
   // the synth's clock but not the transport, so find the block that actually crosses each one.
   juce::int64 expectedOn=-1,expectedOff=-1;for(int k=0;k<4000&&e.transport.getCurrentPosition()<1.6;++k){const double p=e.transport.getCurrentPosition();const auto clock=synth->clock;
    block();if(e.transport.getCurrentPosition()==p)continue;
    if(expectedOn<0&&p<1.0&&p+256/48000.0>1.0)expectedOn=clock+(juce::int64)((1.0-p)*48000);
    if(expectedOff<0&&p<1.5&&p+256/48000.0>1.5)expectedOff=clock+(juce::int64)((1.5-p)*48000);}
   {String log;for(auto& ev:synth->events)log<<(ev.on?" on ":" off ")<<ev.pitch<<"@"<<String(ev.sample);pulse::testLogLine("live events:"+log+" expected "+String(expectedOn)+"/"+String(expectedOff));}
   if(synth->events.size()<2||!synth->events[0].on||synth->events[0].pitch!=67||synth->events[1].on)return (void)done(__LINE__);
   if(std::llabs(synth->events[0].sample-expectedOn)>1)return (void)done(__LINE__);
   if(std::llabs(synth->events[1].sample-expectedOff)>256)return (void)done(__LINE__);   // within one block (read-ahead timing in this headless test)
   // Stopping during a note releases it.
   e.transport.setPosition(1.1);synth->events.clear();block();synth->held.set(67);
   e.transport.setPosition(0.95);playUntil(1.1);if(!synth->held[67])return (void)done(__LINE__);
   e.transport.stop();block();if(synth->held[67])return (void)done(__LINE__);
   // Overdub: notes played while the transport runs are added to the chosen track on stop.
   const int keys=(int)e.timelineSession().tracks.size()-1;
   instrumentsPage.selectTargetForTest(keys);instrumentsPage.armOverdubForTest(true);if(!e.instrument.recording.load())return (void)done(__LINE__);
   e.instrument.outputLatency=0;e.transport.setPosition(2.0);e.transport.start();block();
   e.instrument.collector.addMessageToQueue(MidiMessage::noteOn(1,64,.5f).withTimeStamp(now()));block();
   const double pressed=e.transport.getCurrentPosition();instrumentsPage.pollForTest();
   playUntil(pressed+.25);e.instrument.collector.addMessageToQueue(MidiMessage::noteOff(1,64).withTimeStamp(now()));block();
   const double released=e.transport.getCurrentPosition();instrumentsPage.pollForTest();e.transport.stop();instrumentsPage.pollForTest();
   {auto after=e.timelineSession();if((int)after.tracks.size()<=keys)return (void)done(__LINE__);const auto& notes=after.tracks[(size_t)keys].notes;
    if(notes.size()!=2)return (void)done(__LINE__);
    const auto it=std::find_if(notes.begin(),notes.end(),[](const pulse::MidiNote& n){return n.pitch==64;});if(it==notes.end())return (void)done(__LINE__);
    const double startS=it->start/48000.0,endS=(it->start+it->length)/48000.0;
    pulse::testLogLine("overdub note "+String(startS,4)+"-"+String(endS,4)+" s (pressed by "+String(pressed,4)+", released by "+String(released,4)+")");
    // Blocks here run faster than real time, so the MIDI collector may deliver an event one block late.
    const double slack=256/48000.0+1e-6;
    if(startS<2.0-1e-6||startS>pressed+slack||endS>released+slack||endS<pressed+.2)return (void)done(__LINE__);}
   if(!instrumentsPage.undoOverdubForTest()||e.timelineSession().tracks[(size_t)keys].notes.size()!=1)return (void)done(__LINE__);
   // Controllers: sustain pedal and pitch bend are recorded with the take, saved, reopened and played back.
   {e.transport.setPosition(3.0);e.transport.start();block();
    e.instrument.collector.addMessageToQueue(MidiMessage::controllerEvent(1,64,127).withTimeStamp(now()));block();const double pedalDown=e.transport.getCurrentPosition();
    e.instrument.collector.addMessageToQueue(MidiMessage::pitchWheel(1,12000).withTimeStamp(now()));block();
    e.instrument.collector.addMessageToQueue(MidiMessage::controllerEvent(1,64,0).withTimeStamp(now()));block();instrumentsPage.pollForTest();
    e.transport.stop();instrumentsPage.pollForTest();
    auto c=e.timelineSession().tracks[(size_t)keys].controls;
    if(c.size()!=3||c[0].type!=0||c[0].number!=64||c[0].value!=127||c[1].type!=1||c[1].value!=12000||c[2].type!=0||c[2].value!=0)return (void)done(__LINE__);
    const double slack=256/48000.0+1e-6;
    if(c[0].frame/48000.0<3.0-1e-6||c[0].frame/48000.0>pedalDown+slack||c[1].frame<c[0].frame||c[2].frame<c[1].frame)return (void)done(__LINE__);
    if(e.timelineSession().tracks[(size_t)keys].notes.size()!=1)return (void)done(__LINE__);
    auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-controls-test.pulse");file.deleteFile();
    if(saveProjectTo(file).isNotEmpty())return (void)done(__LINE__);
    {pulse::TimelineSession empty;e.setTimeline(empty,0);}lastLoadError.clear();loadProjectFrom(file);file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
    if(lastLoadError.isNotEmpty()||(int)e.timelineSession().tracks.size()<=keys)return (void)done(__LINE__);
    /* The project's rack replaced the in-process test synth (it cannot be reopened by a plugin format): adopt a fresh one. */
    if(!e.instrument.loaded()){auto fresh=std::make_unique<pulse::TestSynth>();synth=fresh.get();PluginDescription d;synth->fillInPluginDescription(d);if(e.instrument.adopt(std::move(fresh),d).isNotEmpty())return (void)done(__LINE__);}
    auto reopened=e.timelineSession().tracks[(size_t)keys].controls;
    if(reopened.size()!=3||reopened[1].value!=12000||reopened[0].frame!=c[0].frame)return (void)done(__LINE__);
    if(e.instrument.playbackControlCount()!=3)return (void)done(__LINE__);
    synth->controls.clear();e.transport.setPosition(2.95);e.transport.start();playUntil(c[2].frame/48000.0+.05);e.transport.stop();block();
    String got;for(auto& x:synth->controls)got<<" "<<x.type<<"/"<<x.number<<"/"<<x.value;pulse::testLogLine("controller playback:"+got);
    auto has=[&](int type,int number,int value){return std::any_of(synth->controls.begin(),synth->controls.end(),[&](const pulse::TestSynth::Control& x){return x.type==type&&x.number==number&&x.value==value;});};
    if(!has(0,64,127)||!has(1,0,12000)||!has(0,64,0)||!has(1,0,8192))return (void)done(__LINE__);   // the last: pitch re-centred on stop
    if(!instrumentsPage.undoOverdubForTest())return (void)done(__LINE__);}
   instrumentsPage.armOverdubForTest(false);
   // Not armed: nothing is recorded.
   e.transport.start();e.instrument.collector.addMessageToQueue(MidiMessage::noteOn(1,65,.5f).withTimeStamp(now()));block();instrumentsPage.pollForTest();
   e.transport.stop();instrumentsPage.pollForTest();if(e.timelineSession().tracks[(size_t)keys].notes.size()!=1)return (void)done(__LINE__);
   // Invalid output is muted and flagged.
   synth->broken=true;block();if(!e.instrument.fault.load()||e.instrument.leftChannel()[0]!=0.f)return (void)done(__LINE__);synth->broken=false;block();if(e.instrument.fault.load())return (void)done(__LINE__);
  }();
  e.transport.stop();e.instrument.unload();e.setTransportSource(nullptr);e.audioDeviceStopped();wavFile.deleteFile();
  return ok&&!e.instrument.loaded();
 }
 bool testArrangementSends(const File& dir){const bool r=pulse::testArrangementSendCompensation(e,dir);e.setTransportSource(nullptr);return r;}
 // Recording round trip: record through the device callback (per-track takes and the raw
 // multichannel file), place the takes in the Arrangement, save, reopen, and check that the
 // reopened project plays back exactly what was recorded.
 bool testRecordingRoundTrip(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  auto root=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-record-roundtrip","");
  if(!root.createDirectory().wasOk())return fail(__LINE__);
  struct Cleanup{File f;~Cleanup(){f.deleteRecursively();}}cleanup{root};
  constexpr int block=256,blocks=200,frames=block*blocks;constexpr double rate=48000;
  auto signal=[&](int channel,int i){switch(channel){
   case 0:return .5f*(float)std::sin(6.283185307179586*440.0*i/rate);
   case 1:return .6f*((float)(i%1000)/1000.f-.5f);
   case 2:return .4f*(float)std::sin(6.283185307179586*220.0*i/rate);
   default:return .3f*(float)std::sin(6.283185307179586*1500.0*i/rate+1.0);}};
  pulse::bench::SyntheticDevice device(rate,block,4,2);e.audioDeviceAboutToStart(&device);
  const auto takes=root.getChildFile("takes"),raw=root.getChildFile("raw.wav");
  if(auto error=e.trackRecorder.start(takes,{{"Vocal",0,-1},{"Keys",2,3}},rate,4,block);error.isNotEmpty())return fail(__LINE__);
  if(!e.multitrack.start(raw,rate,4,block))return fail(__LINE__);
  std::vector<std::vector<float>> in(4,std::vector<float>(block));std::vector<float> l(block),r(block);float* outs[2]{l.data(),r.data()};
  for(int k=0;k<blocks;++k){const float* ins[4];for(int c=0;c<4;++c){for(int i=0;i<block;++i)in[(size_t)c][(size_t)i]=signal(c,k*block+i);ins[c]=in[(size_t)c].data();}
   e.audioDeviceIOCallbackWithContext(ins,4,outs,2,block,{});
   Thread::sleep(5);}   // real-time pace (5.3 ms blocks): the disk writer drains as it would with a device
  pulse::testLogLine("recorded: dropped "+String((int)e.trackRecorder.dropped.load())+" frames "+String((int64)e.trackRecorder.frames.load())+" active "+String((int)e.trackRecorder.active())+" multitrack missed "+String((int)e.multitrack.missedBlocks.load()));
  if(e.trackRecorder.dropped.load()!=0||e.trackRecorder.frames.load()!=frames||e.multitrack.missedBlocks.load()!=0)return fail(__LINE__);
  e.trackRecorder.stop();e.multitrack.stop();e.audioDeviceStopped();
  // 1. The files hold exactly the input (24-bit WAV).
  auto read=[&](const File& f,int channels)->std::unique_ptr<AudioBuffer<float>>{
   std::unique_ptr<AudioFormatReader> reader(e.formats.createReaderFor(f));
   if(!reader||(int)reader->numChannels!=channels||reader->lengthInSamples!=frames||reader->sampleRate!=rate)return nullptr;
   auto b=std::make_unique<AudioBuffer<float>>(channels,frames);if(!reader->read(b.get(),0,frames,0,true,true))return nullptr;return b;};
  const float lsb=2.f/8388608.f;
  auto matches=[&](const AudioBuffer<float>& b,int channel,int source){for(int i=0;i<frames;++i)if(std::abs(b.getSample(channel,i)-signal(source,i))>lsb)return false;return true;};
  const auto files=takes.findChildFiles(File::findFiles,false,"*.wav");if(files.size()!=2)return fail(__LINE__);
  File vocalFile,keysFile;for(auto& f:files)(f.getFileName().startsWith("1-")?vocalFile:keysFile)=f;
  {auto v=read(vocalFile,1),k=read(keysFile,2),m=read(raw,4);if(!v||!k||!m)return fail(__LINE__);
   if(!matches(*v,0,0)||!matches(*k,0,2)||!matches(*k,1,3))return fail(__LINE__);
   for(int c=0;c<4;++c)if(!matches(*m,c,c))return fail(__LINE__);}
  // 2. Takes in the Arrangement, saved and reopened.
  pulse::TimelineSession session;
  for(auto& [name,file]:std::vector<std::pair<String,File>>{{"Vocal",vocalFile},{"Keys",keysFile}}){pulse::TimelineTrack t;t.name=name;pulse::AudioClip c;c.file=file;c.length=frames;t.clips.push_back(c);session.tracks.push_back(t);}
  if(e.setTimeline(session,0).isNotEmpty())return fail(__LINE__);
  const auto project=root.getChildFile("roundtrip.pulse");
  if(saveProjectTo(project).isNotEmpty())return fail(__LINE__);
  {pulse::TimelineSession empty;e.setTimeline(empty,0);}
  lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isNotEmpty())return fail(__LINE__);
  auto reopened=e.timelineSession();if(reopened.tracks.size()!=2)return fail(__LINE__);
  for(int track=0;track<2;++track){
   auto solo=reopened;for(int i=0;i<2;++i)solo.tracks[(size_t)i].mute=i!=track;
   String error;auto src=pulse::TimelineSource::create(e.formats,solo,error);if(!src)return fail(__LINE__);
   src->prepareToPlay(block,pulse::timelineRate);AudioBuffer<float> outBuf(src->playbackChannelCount(),frames);outBuf.clear();src->setNextReadPosition(0);
   for(int k=0;k<blocks;++k){AudioSourceChannelInfo info(&outBuf,k*block,block);src->getNextAudioBlock(info);}
   src->releaseResources();
   const bool ok=track==0?matches(outBuf,0,0)&&matches(outBuf,1,0):matches(outBuf,0,2)&&matches(outBuf,1,3);
   if(!ok){pulse::testLogLine("roundtrip track "+String(track)+": first sample "+String(outBuf.getSample(0,100),6)+" expected "+String(signal(track==0?0:2,100),6));return fail(__LINE__);}
  }
  pulse::testLogLine("recording round trip: "+String(frames)+" frames x 2 takes + 4-channel raw file, bit-exact at 24-bit after save and reopen");
  {pulse::TimelineSession empty;e.setTimeline(empty,0);}
  return true;
 }
 // Scenes: full FOH mix snapshots (levels, processing, routing, DCA, buses, master), saved with
 // the project; broadcast settings are independent of FOH scene recall.
 // Phase 4: every advanced route survives a full project save and reopen; nothing is armed or LIVE afterwards.
 // Phase 7 recall test: save / load through the real project paths of this instance.
 pulse::RecallHost recallHostForTest(){return {&e,[this](const File& f){return saveProjectTo(f);},[this](const File& f){lastLoadError.clear();loadProjectFrom(f);return lastLoadError;}};}
 bool testRoutingRecall(const File& project){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<2)return fail(__LINE__);
  for(auto* s:strips)s->group.setSelectedId(s->c.bus.load()+1,dontSendNotification);   // the capture sample writes buses behind the strips' backs
  e.enabled=false;
  if(e.setBusOutput(0,1).isNotEmpty()||e.setBusOutput(5,pulse::routing::toNone).isNotEmpty()||!e.setAuxSendPre(2,1,true)||!e.setFxSendPre(3,true)||!e.setChannelKey(1,5))return fail(__LINE__);
  e.busDirect[4].first=12;e.busDirect[4].mono=true;   // no device in this preview: assigned as a loaded project would be
  if(!e.storeRoutingPreset(2,"Broadcast night"))return fail(__LINE__);
  const auto saved=e.captureRouting();
  if(saveProjectTo(project).isNotEmpty())return fail(__LINE__);
  {auto xml=XmlDocument::parse(project);if(!xml||xml->getIntAttribute("version")!=16||xml->getIntAttribute("rtBusOut0",-9)!=1||xml->hasAttribute("rtArmed4"))return fail(__LINE__);}
  e.setBusOutput(0,pulse::routing::toMain);e.setBusOutput(5,pulse::routing::toMain);e.setAuxSendPre(2,1,false);e.setFxSendPre(3,false);e.setChannelKey(1,-1);e.busDirect[4].first=-1;e.routingPresets[2]={};
  if(e.captureRouting()==saved)return fail(__LINE__);
  lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isNotEmpty())return fail(__LINE__);
  if(!(e.captureRouting()==saved))pulse::testLogLine("routing recall: saved "+String(pulse::routing::encode(saved,pulse::auxMixCount,Engine::broadcastCopyCount))+" loaded "+String(pulse::routing::encode(e.captureRouting(),pulse::auxMixCount,Engine::broadcastCopyCount))+" notes "+e.routingNotices.joinIntoString("; "));
  if(!(e.captureRouting()==saved)||!e.routingPresets[2].used||e.routingPresets[2].name!="Broadcast night"||!(e.routingPresets[2].routes==saved))return fail(__LINE__);
  if(e.enabled.load()||e.busDirect[4].first.load()!=12)return fail(__LINE__);
  return true;
 }
 bool testScenePersistence(const File& project){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  if(!prepareMixerSampleForCapture()||strips.size()<2)return fail(__LINE__);
  auto* s=strips[0];auto& c=s->c;
  auto set=[&](float gainDb,float eq,float gate,double hp,int bus,int dca,float dcaGain,double busDb,bool muted,float bcGain){
   s->gain.setValue(gainDb,sendNotificationSync);c.eqGain[3]=eq;c.gateThreshold=gate;s->hp.setValue(hp,sendNotificationSync);s->group.setSelectedId(bus,sendNotificationSync);
   c.dca=dca;e.dcaGain[2]=dcaGain;busSliders[4].setValue(busDb,sendNotificationSync);s->mute.setToggleState(muted,dontSendNotification);c.mute=muted;c.broadcastGain=bcGain;};
  set(-6.f,4.5f,-40.f,90.0,5,2,.5f,-3.0,false,.8f);
  scenes.onCapture(1);
  set(-20.f,-2.f,-80.f,0.0,2,-1,1.f,-12.0,true,.2f);
  scenes.onRecall(1);
  auto restored=[&]{return std::abs(Decibels::gainToDecibels(c.gain.load())+6.f)<.05f&&std::abs(c.eqGain[3].load()-4.5f)<1e-4f&&std::abs(c.gateThreshold.load()+40.f)<1e-4f
   &&std::abs(c.hp.load()-90.f)<.5f&&c.bus.load()==4&&c.dca.load()==2&&std::abs(e.dcaGain[2].load()-.5f)<1e-4f&&std::abs(busSliders[4].getValue()+3.0)<1e-3&&!c.mute.load();};
  if(!restored())return fail(__LINE__);
  if(std::abs(c.broadcastGain.load()-.2f)>1e-6f)return fail(__LINE__);      // FOH recall leaves broadcast alone
  e.broadcastCopyPair[0]=5;e.broadcastCopyGain[0]=.4f;   // extra broadcast destination is saved, never armed on load
  if(saveProjectTo(project).isNotEmpty())return fail(__LINE__);
  {auto xml=XmlDocument::parse(project);auto* sc=xml?xml->getChildByName("Scenes"):nullptr;if(!sc||sc->getNumChildElements()!=4||!sc->getChildElement(1)->getChildElement(0))return fail(__LINE__);}
  return true;
 }
 bool testSceneReopen(const File& project){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isNotEmpty()||strips.size()<2)return fail(__LINE__);
  if(!scenes.sceneData(1)||scenes.sceneData(0)||scenes.sceneName(1)!="Scene 2")return fail(__LINE__);
  if(e.broadcastCopyPair[0].load()!=5||std::abs(e.broadcastCopyGain[0].load()-.4f)>1e-6f||e.broadcastCopyPair[1].load()!=-1)return fail(__LINE__);
  auto* s=strips[0];auto& c=s->c;s->gain.setValue(-30.0,sendNotificationSync);c.eqGain[3]=0.f;busSliders[4].setValue(-20.0,sendNotificationSync);
  scenes.onRecall(1);
  if(std::abs(Decibels::gainToDecibels(c.gain.load())+6.f)>.05f||std::abs(c.eqGain[3].load()-4.5f)>1e-4f||std::abs(busSliders[4].getValue()+3.0)>1e-3)return fail(__LINE__);
  // A scene that does not match the channels is refused at load.
  {auto xml=XmlDocument::parse(project);xml->getChildByName("Scenes")->getChildElement(1)->getChildElement(0)->getChildElement(0)->deleteAllChildElements();
   auto* sc=xml->getChildByName("Scenes")->getChildElement(1)->getChildElement(0);sc->removeChildElement(sc->getChildElement(0),true);xml->writeTo(project);
   lastLoadError.clear();loadProjectFrom(project);if(lastLoadError.isEmpty())return fail(__LINE__);}
  return true;
 }
 bool testSessionMarkers(){
  using pulse::SessionMarkers;auto fail=[](int line){return pulse::testFailure(__FILE__,line);};
  {SessionMarkers m;const auto r0=m.revision();
   if(m.add(10.0,"Chorus")!=0||m.add(2.0,"  Verse\n")!=0||m.add(30.0)!=2||m.revision()==r0)return fail(__LINE__);
   if(m.at(0)->name!="Verse"||m.at(1)->name!="Chorus"||m.at(2)->name!="Marker 3")return fail(__LINE__);
   if(m.add(10.0005,"dup")!=1||m.size()!=3)return fail(__LINE__);                                   // same spot -> existing marker
   if(m.add(-1)!=-1||m.add(std::numeric_limits<double>::quiet_NaN())!=-1||m.add(SessionMarkers::maxSeconds+1)!=-1)return fail(__LINE__);
   if(m.rename(0,"   ")||!m.rename(0,String::repeatedString("x",100))||m.at(0)->name.length()!=SessionMarkers::maxNameLength)return fail(__LINE__);
   if(m.move(2,1.0)!=0||m.at(0)->name!="Marker 3"||m.move(0,10.0)!=-1)return fail(__LINE__);         // resort; refuse landing on another marker
   if(m.previous(10.0)!=1||m.previous(10.1,true)!=1||m.previous(2.1,true)!=0||m.previous(1.0)!=-1)return fail(__LINE__);
   if(m.next(0.0)!=0||m.next(10.0)!=-1||m.sectionAt(0.5)!=-1||m.sectionAt(5.0)!=1||m.sectionAt(10.0)!=2)return fail(__LINE__);
   if(std::abs(m.sectionLength(1,60.0)-8.0)>1e-9||std::abs(m.sectionLength(2,60.0)-50.0)>1e-9||m.sectionLength(2,5.0)!=0.0)return fail(__LINE__);
   if(!m.remove(0)||m.size()!=2||m.remove(7))return fail(__LINE__);
   SessionMarkers full;for(int i=0;i<SessionMarkers::maxMarkers;++i)if(full.add(i*1.0)<0)return fail(__LINE__);
   if(full.add(9999.0)!=-1)return fail(__LINE__);
   XmlElement root("PulseProject");m.save(root);SessionMarkers back;if(back.load(root).isNotEmpty()||back.all()!=m.all())return fail(__LINE__);
   auto* bad=root.getChildByName("Markers")->createNewChildElement("Marker");bad->setAttribute("name","Bad");bad->setAttribute("seconds",-4.0);
   if(back.load(root).isEmpty()||back.all()!=m.all())return fail(__LINE__);                          // rejected, unchanged
   bad->setAttribute("seconds",m.at(0)->seconds);if(back.load(root).isEmpty())return fail(__LINE__); // duplicate position rejected
   if(pulse::barBeatAt(0.0,120,4)!="1.1"||pulse::barBeatAt(2.5,120,4)!="2.2"||std::abs(pulse::barsIn(4.0,120,4)-2.0)>1e-9)return fail(__LINE__);}
  // Project round trip (format 13), and older formats.
  auto file=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-markers-test.pulse");file.deleteFile();
  e.markers.clear();e.markers.add(4.0,"Intro");e.markers.add(20.0,"Sermon");const auto saved=e.markers.all();
  if(saveProjectTo(file).isNotEmpty())return fail(__LINE__);
  {auto xml=XmlDocument::parse(file);if(!xml||xml->getIntAttribute("version")<13||!xml->getChildByName("Markers"))return fail(__LINE__);}
  e.markers.clear();loadProjectFrom(file);if(e.markers.all()!=saved)return fail(__LINE__);
  {auto xml=XmlDocument::parse(file);xml->setAttribute("version",12);if(auto* mk=xml->getChildByName("Markers"))xml->removeChildElement(mk,true);
   if(!xml->writeTo(file))return fail(__LINE__);loadProjectFrom(file);if(!e.markers.empty())return fail(__LINE__);}       // v12 project: no markers
  {e.markers.add(1.0,"Keep");auto xml=XmlDocument::parse(file);auto* mk=xml->createNewChildElement("Markers");auto* y=mk->createNewChildElement("Marker");y->setAttribute("name","X");y->setAttribute("seconds",3.0);
   if(!xml->writeTo(file))return fail(__LINE__);loadProjectFrom(file);if(e.markers.size()!=1||e.markers.at(0)->name!="Keep")return fail(__LINE__);} // v12 + markers: refused
  file.deleteFile();file.getSiblingFile(file.getFileName()+".bak").deleteFile();
  // Arrangement controls: snap to the bar grid, shortcuts on the same path.
  e.markers.clear();workspaces.select(Workspace::Recording);setSize(1700,1000);resized();
  const double bar=60.0/std::max(1,e.projectBpm.load())*std::max(1,e.projectBeats.load());
  const int i=timelineArrangement.addMarkerAt(bar*1.4);if(i!=0||std::abs(e.markers.at(0)->seconds-bar)>1e-9)return fail(__LINE__);
  if(timelineArrangement.addMarkerAtPlayhead()<0||e.markers.size()!=2)return fail(__LINE__);
  e.markers.clear();return true;
 }
 // Phase 3 native design previews: every Settings category on a virtual 32 x 32 interface (no real driver is opened and
 // no user preference file is written), plus the routing workflow views. --capture-settings
 bool captureSettingsForPreview(){
  const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-settings-preview","");dir.createDirectory();
  e.channelAliases.setFile(dir.getChildFile("aliases.xml"));e.devicePreferences.setFile(dir.getChildFile("prefs.xml"));
  e.devices.addAudioDeviceType(std::make_unique<pulse::devtest::VirtualType>("Virtual Audio (preview)",true,std::vector<pulse::devtest::Spec>{{"Stage Console 32",32,32,{}}}));
  pulse::devcfg::Request r;r.type="Virtual Audio (preview)";r.inputDevice="Stage Console 32";r.outputDevice="Stage Console 32";r.sampleRate=48000;r.bufferSize=128;r.inputs=pulse::devcfg::firstChannels(32);r.outputs=pulse::devcfg::firstChannels(32);
  if(e.openDevice(r).isNotEmpty())return false;
  for(auto [c,a]:std::array<std::pair<int,const char*>,6>{{{0,"Kick"},{1,"Snare"},{2,"Lead vocal"},{3,"Pastor"},{8,"Choir L"},{9,"Choir R"}}})e.setChannelAlias(true,c,a);
  e.setPairAlias(true,2,"Keys");e.setPairAlias(true,3,"Playback");e.setPairAlias(false,0,"PA");e.setPairAlias(false,1,"Stream");
  {auto l=e.channelLayout(true);for(int c=16;c<32;++c)l.monoOff.setBit(c);e.setChannelLayout(true,l);}
  while(strips.size()<6){if(!e.addChannel())return false;appendStrip(e.channelCount()-1);}
  const int routes[6][2]={{0,-1},{1,-1},{2,-1},{4,5},{6,7},{8,9}};const char* names[6]={"Kick","Snare","Vocal","Keys","Playback","Choir"};
  for(int i=0;i<6;++i){strips[i]->c.source=routes[i][0];strips[i]->c.rightSource=routes[i][1];strips[i]->name.setText(names[i],dontSendNotification);strips[i]->refreshInputs(activeInputs(),true);}
  e.setBroadcastPair(1);
  PNGImageFormat png;bool ok=true;
  auto shot=[&](const String& name){timerCallback();mainMaster.update();auto img=createComponentSnapshot(getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile(name+".png");f.deleteFile();auto st=f.createOutputStream();ok=st!=nullptr&&png.writeImageToStream(img,*st)&&ok;};
  for(auto size:std::array<Point<int>,3>{Point<int>(1360,800),Point<int>(1700,1000),Point<int>(864,648)}){setSize(size.x,size.y);setSidebarMode(size.x>=1360?1:1,false);
   for(int c=0;c<pulse::settings::categoryCount;++c){if(size.x==864&&c!=2&&c!=3&&c!=5)continue;openSettings(c);
    shot("PulseStudio-Settings-"+String(c+1).paddedLeft('0',2)+"-"+pulse::settings::name(c).removeCharacters(" ")+"-"+String(size.x));}}
  setSize(1360,800);
  // Routing workflow: input patch simple (Source list) and with Advanced, bus view simple and advanced, mixer with inspector.
  openSettings((int)pulse::settings::Category::Routing);matrix.showTab(1);resized();shot("PulseStudio-Routing-InputPatch-Simple-1360");
  matrix.inputPatchForCapture().setAdvancedForTest(true);shot("PulseStudio-Routing-InputPatch-Advanced-1360");matrix.inputPatchForCapture().setAdvancedForTest(false);
  matrix.showTab(3);resized();shot("PulseStudio-Routing-Buses-Simple-1360");matrix.flowForCapture().setAdvancedForTest(true);shot("PulseStudio-Routing-Buses-Advanced-1360");matrix.flowForCapture().setAdvancedForTest(false);
  matrix.showTab(0);closeSettings();workspaces.select(Workspace::Mixer);inspectorShown=true;resized();shot("PulseStudio-Mixer-Inspector-1360");inspectorShown=false;
  details.setToggleState(false,dontSendNotification);resized();shot("PulseStudio-Mixer-CompactStrips-1360");
  e.devices.closeAudioDevice();dir.deleteRecursively();return ok;
 }
 // P3A captures (--capture-phase3-audit): the detachable Settings window at several sizes next to the main window,
 // and instrument sources on Main and Broadcast channels (named, never raw numbers). Virtual 300-input device.
 bool capturePhase3Audit(){
  namespace S=pulse::src;using C=pulse::settings::Category;
  const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-p3a-preview","");dir.createDirectory();
  e.channelAliases.setFile(dir.getChildFile("aliases.xml"));e.devicePreferences.setFile(dir.getChildFile("prefs.xml"));
  e.devices.addAudioDeviceType(std::make_unique<pulse::devtest::VirtualType>("Virtual Audio (preview)",true,std::vector<pulse::devtest::Spec>{{"Stagebox 300",300,32,{}}}));
  pulse::devcfg::Request r;r.type="Virtual Audio (preview)";r.inputDevice="Stagebox 300";r.outputDevice="Stagebox 300";r.sampleRate=48000;r.bufferSize=128;r.inputs=pulse::devcfg::firstChannels(300);r.outputs=pulse::devcfg::firstChannels(32);
  if(e.openDevice(r).isNotEmpty())return false;
  for(auto [c,a]:std::array<std::pair<int,const char*>,4>{{{0,"Kick"},{1,"Snare"},{256,"Stage 257"},{257,"Stage 258"}}})e.setChannelAlias(true,c,a);
  e.setPairAlias(false,0,"PA");e.setPairAlias(false,1,"Stream");e.setBroadcastPair(1);
  while(strips.size()<5){if(!e.addChannel())return false;appendStrip(e.channelCount()-1);}
  const int routes[5][2]={{0,-1},{1,-1},{256,-1},{S::instrumentInput(0,0),S::instrumentInput(0,1)},{S::instrumentInput(2,0),S::instrumentInput(2,1)}};const char* names[5]={"Kick","Snare","Stage 257","Grand Piano","Pad"};
  for(int i=0;i<5;++i){strips[i]->c.source=routes[i][0];strips[i]->c.rightSource=routes[i][1];strips[i]->name.setText(names[i],dontSendNotification);strips[i]->refreshInputs(activeInputs(),true);}
  e.ch[4].broadcastSource=S::instrumentInput(2,0);e.ch[4].broadcastRightSource=S::instrumentInput(2,1);   // Broadcast counterpart on its own instrument tap
  {const int bc=e.addBroadcastChannel("Keys stream",.5f);if(bc>=0){auto& b=e.broadcastChannel(bc);b.broadcastSource=S::instrumentInput(1,0);b.broadcastRightSource=S::instrumentInput(1,1);}}
  topologyChanged();
  PNGImageFormat png;bool ok=true;
  auto write=[&](const Image& img,const String& name){auto f=File::getCurrentWorkingDirectory().getChildFile(name+".png");f.deleteFile();auto st=f.createOutputStream();ok=st!=nullptr&&png.writeImageToStream(img,*st)&&ok;};
  auto shot=[&](const String& name){timerCallback();mainMaster.update();write(createComponentSnapshot(getLocalBounds()),name);};
  setSize(1360,800);workspaces.select(Workspace::Mixer);resized();shot("PulseStudio-P3A-Mixer-InstrumentSources-1360");
  workspaces.select(Workspace::Broadcast);resized();shot("PulseStudio-P3A-Broadcast-InstrumentSources-1360");
  openSettings((int)C::InputConfig);shot("PulseStudio-P3A-Settings-Docked-InputConfig-1360");
  settingsNav.detachForTest().onClick();
  for(auto [cat,w,h]:std::array<std::tuple<C,int,int>,5>{{{C::InputConfig,1100,720},{C::InputConfig,760,480},{C::Routing,1100,720},{C::Performance,1100,720},{C::AudioDevices,1400,900}}}){
   openSettings((int)cat);settingsWindow->setSize(w,h);refreshSettingsPages(true);layoutDetachedSettings();
   write(settingsHost.createComponentSnapshot(settingsHost.getLocalBounds()),"PulseStudio-P3A-SettingsWindow-"+pulse::settings::name((int)cat).removeCharacters(" ")+"-"+String(w)+"x"+String(h));}
  workspaces.select(Workspace::Broadcast);resized();shot("PulseStudio-P3A-MainWindow-WhileSettingsDetached-1360");
  dockSettings(false);e.devices.closeAudioDevice();dir.deleteRecursively();return ok;
 }
 // Phase 3 centralized Settings window: one button, 13 categories, search, Esc / Ctrl+, , responsive layout, strip
 // shortcut, project save / recall of routes and legacy projects, and no device restart while browsing.
 // P3A-02: typed source ids in the project file. Main channel sources, Broadcast sources (Main counterparts and
 // Broadcast-only channels) and sidechain keys come back exactly; a legacy project (integers only) still loads.
 bool testP3AProjectSourceIds(){
  {
   XmlElement old("PulseProject");
   auto* a=old.createNewChildElement("Channel");a->setAttribute("input",258);
   auto* b=old.createNewChildElement("BroadcastTracks")->createNewChildElement("Track");b->setAttribute("input",256);
   old.setAttribute("rtKey0",257);
   const auto choices=pulse::src::legacyChoices(old);
   if(choices.size()!=3||choices[0].choose(0)||a->hasAttribute("inputId")||
      !choices[0].choose(2)||!choices[1].choose(1)||!choices[2].choose(2)||
      pulse::src::readAttribute(*a,"input",2,1)!=256||
      pulse::src::readAttribute(*b,"input",0,-1)!=pulse::src::instrumentInput(0)||
      pulse::src::readAttribute(old,"rtKey0",0,-1)!=257||!pulse::src::legacyChoices(old).empty())
     return pulse::testFailure(__FILE__,__LINE__);
  }
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};namespace S=pulse::src;
  while(strips.size()<4){if(!e.addChannel())return fail(__LINE__);rebuildStrips();}
  if(strips.size()<4||!e.canEditInserts())return fail(__LINE__);
  const int bc=e.addBroadcastChannel("Instrument stream",1.f);if(bc<0)return fail(__LINE__);
  auto set=[this,bc]{strips[0]->c.source=S::instrumentInput(1,0);strips[0]->c.rightSource=S::instrumentInput(1,1);strips[1]->c.source=260;strips[1]->c.rightSource=-1;
   strips[2]->c.source=3;strips[2]->c.rightSource=-1;strips[2]->c.broadcastSource=S::instrumentInput(2,0);strips[2]->c.broadcastRightSource=S::instrumentInput(2,1);
   strips[3]->c.broadcastSource=-2;e.ch[3].keySource=S::instrumentInput(0,0);
   auto& b=e.broadcastChannel(bc);b.broadcastSource=S::instrumentInput(3,0);b.broadcastRightSource=S::instrumentInput(3,1);};
  auto check=[this](bool legacy){const int bcIndex=e.broadcastChannelCount()-1;if(bcIndex<0)return false;const auto& b=e.broadcastChannel(bcIndex);
   return strips[0]->c.source.load()==S::instrumentInput(1,0)&&strips[0]->c.rightSource.load()==S::instrumentInput(1,1)
    &&strips[1]->c.source.load()==(legacy?S::instrumentInput(2,0):260)&&strips[1]->c.rightSource.load()==-1&&strips[2]->c.source.load()==3
    &&strips[2]->c.broadcastSource.load()==S::instrumentInput(2,0)&&strips[2]->c.broadcastRightSource.load()==S::instrumentInput(2,1)&&strips[3]->c.broadcastSource.load()==-2
    &&e.ch[3].keySource.load()==S::instrumentInput(0,0)&&b.broadcastSource.load()==S::instrumentInput(3,0)&&b.broadcastRightSource.load()==S::instrumentInput(3,1);};
  set();
  const auto file=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("p3a-source-ids",".pulse");
  if(auto error=saveProjectTo(file);error.isNotEmpty())return fail(__LINE__);
  {const auto text=file.loadFileAsString();
   for(auto* want:{"inputId=\"inst:1:L\"","rightInputId=\"inst:1:R\"","inputId=\"hw:260\"","broadcastSourceId=\"inst:2:L\"","broadcastSourceId=\"main\"","rtKey3Id=\"inst:0:L\"","inputId=\"inst:3:L\""})
    if(!text.contains(want)){pulse::testLogLine(String("missing ")+want);return fail(__LINE__);}
   if(!text.contains("input=\"260\""))return fail(__LINE__);}   // legacy integer for older builds: instrument 2 L = 256 + 2 + offset 2
  for(auto* x:strips){x->c.source=-1;x->c.rightSource=-1;x->c.broadcastSource=-1;}e.ch[3].keySource=-1;
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty()||!check(false))return fail(__LINE__);
  // Legacy file: drop every typed attribute. Instruments (256..271) come back as instruments; the documented
  // ambiguity is hardware 257..272, which an integer-only file cannot tell from an instrument (P3A-LIM-01).
  {auto x=XmlDocument::parse(file);if(!x)return fail(__LINE__);std::function<void(XmlElement&)> strip=[&](XmlElement& n){for(int i=n.getNumAttributes();--i>=0;)if(n.getAttributeName(i).endsWith("Id"))n.removeAttribute(n.getAttributeName(i));for(auto* c:n.getChildIterator())strip(*c);};strip(*x);
   if(x->toString().contains("inst:")||!x->writeTo(file))return fail(__LINE__);}
  for(auto* x:strips){x->c.source=-1;x->c.rightSource=-1;x->c.broadcastSource=-1;}e.ch[3].keySource=-1;
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty()||!check(true))return fail(__LINE__);
  file.deleteFile();
  pulse::testLogLine("p3a project source ids: Main inputs, Broadcast inputs (counterpart, Main shared, Broadcast-only) and sidechain keys saved as typed ids + legacy integers; recalled exactly; integer-only legacy file loads instruments as instruments");
  return true;
 }
 // P3A-08: Settings in its own resizable, modeless window. The main window keeps working; the audio callback keeps
 // running through detach, resize, category switches, dock and close (no gated block, no device stop).
 bool testP3ASettingsWindow(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};using C=pulse::settings::Category;
  setSize(1360,800);workspaces.select(Workspace::Mixer);resized();
  const unsigned stops=e.deviceStopSerial.load();const auto gated=e.gatedBlocks.load();
  pulse::bench::SyntheticDevice device(48000,128,2,2);e.audioDeviceAboutToStart(&device);e.enabled=true;
  std::atomic<bool> run{true};std::atomic<int> blocks{0};std::atomic<double> worst{0.0};
  std::thread audio([&]{std::vector<float> a(128),b(128),l(128),r(128);for(int i=0;i<128;++i)a[(size_t)i]=b[(size_t)i]=.2f*std::sin(.05f*(float)i);const float* in[2]{a.data(),b.data()};float* out[2]{l.data(),r.data()};
   while(run.load()){const auto t0=Time::getHighResolutionTicks();e.audioDeviceIOCallbackWithContext(in,2,out,2,128,{});const double us=Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks()-t0)*1e6;
    if(us>worst.load())worst=us;blocks.fetch_add(1);std::this_thread::sleep_for(std::chrono::microseconds(500));}});
  auto pumpUi=[](int ms){Thread::sleep(ms);};   /* message-thread operations below are synchronous; this only lets the audio thread run */
  bool ok=true;int line=0;auto expect=[&](bool c,int l){if(!c&&ok){ok=false;line=l;}};
  /* approved UI: Input / Output is one page (ApprovedIoPage) when the approved layout is active */auto& ioPage=*pageForCategory((int)C::InputConfig);openSettings((int)C::InputConfig);expect(settingsOpen()&&settingsNav.isVisible(),__LINE__);
  settingsNav.detachForTest().onClick();pumpUi(30);
  expect(settingsDetached&&settingsWindow&&settingsWindow->isVisible()&&settingsNav.isDetached(),__LINE__);
  expect(!settingsOpen()&&workspaces.is(Workspace::Mixer),__LINE__);   // main window back on its workspace, still usable
  expect(ioPage.getParentComponent()==&settingsHost&&settingsNav.getParentComponent()==&settingsHost&&ioPage.isVisible()&&!ioPage.getBounds().isEmpty(),__LINE__);
  expect(settingsWindow->isResizable()&&!settingsWindow->isCurrentlyModal()&&settingsWindow->getConstrainer()!=nullptr&&settingsWindow->getConstrainer()->getMinimumWidth()==SettingsWindow::minWidth,__LINE__);
  // The main window changes workspace while Settings stays open beside it.
  workspaces.select(Workspace::Broadcast);resized();expect(ioPage.isVisible()&&ioPage.getParentComponent()==&settingsHost&&!settingsNav.getBounds().isEmpty(),__LINE__);
  // Resizing re-lays the page out.
  for(auto [w,h]:std::array<std::pair<int,int>,3>{{{800,500},{1600,1000},{1100,720}}}){settingsWindow->setSize(w,h);pumpUi(10);
   expect(ioPage.getRight()<=settingsHost.getWidth()&&ioPage.getBottom()<=settingsHost.getHeight()&&ioPage.getWidth()>settingsHost.getWidth()/2&&!ioPage.getBounds().intersects(settingsNav.getBounds()),__LINE__);}
  // Every category opens in the window; the previous page goes back to the main window, hidden.
  Component* previous=&ioPage;
  for(int c=0;c<pulse::settings::categoryCount;++c){settingsNav.rowForTest(c).onClick();auto* page=pageForCategory(c);
   expect(page&&page->getParentComponent()==&settingsHost&&page->isVisible()&&!page->getBounds().isEmpty()&&settingsNav.activeCategory()==c&&detachedTitle.getText()==pulse::settings::name(c),__LINE__);
   if(previous!=page)expect(previous->getParentComponent()==this&&!previous->isVisible(),__LINE__);previous=page;
   expect(workspaces.is(Workspace::Broadcast),__LINE__);}
  // Gear / Ctrl+, raise the window instead of toggling the main-window panel.
  keyPressed(KeyPress(',',ModifierKeys::commandModifier,0),nullptr);expect(settingsDetached&&settingsWindow->isVisible()&&!settingsOpen(),__LINE__);
  // Dock: back inside the main window, at the same category.
  const int cat=settingsCategory;settingsNav.detachForTest().onClick();
  expect(!settingsDetached&&!settingsWindow->isVisible()&&settingsOpen()&&settingsNav.getParentComponent()==this&&pageForCategory(cat)->getParentComponent()==this&&pageForCategory(cat)->isVisible(),__LINE__);
  closeSettings();
  // Detach again and close with the window's close button: nothing stays in the window.
  openSettings((int)C::Routing);settingsNav.detachForTest().onClick();auto& routePage=*pageForCategory((int)C::Routing);expect(routePage.getParentComponent()==&settingsHost,__LINE__);
  settingsWindow->closeButtonPressed();pumpUi(10);
  expect(!settingsDetached&&!settingsWindow->isVisible()&&routePage.getParentComponent()==this&&settingsNav.getParentComponent()==this&&!settingsOpen()&&settingsHost.getNumChildComponents()==2,__LINE__);
  pumpUi(20);run=false;audio.join();
  const auto gatedNow=e.gatedBlocks.load();const unsigned stopsNow=e.deviceStopSerial.load();
  e.audioDeviceStopped();e.enabled=false;
  expect(blocks.load()>20&&gatedNow==gated&&stopsNow==stops,__LINE__);
  if(!ok)return fail(line);
  pulse::testLogLine("p3a settings window: detached, resizable (min "+String(SettingsWindow::minWidth)+"x"+String(SettingsWindow::minHeight)+"), modeless; main window switched workspace meanwhile; 13 categories; dock and close; "+String(blocks.load())+" audio blocks processed during the session, 0 gated, 0 device stops, worst block "+String(worst.load(),0)+" us");
  return true;
 }
 bool testPhase3Settings(){
  auto fail=[](int line){return pulse::testFailure(__FILE__,line);};using C=pulse::settings::Category;
  const unsigned stops=e.deviceStopSerial.load();const bool started=e.started;
  setSize(1360,800);workspaces.select(Workspace::Mixer);resized();
  headerBar.settingsButtonForTest().onClick();
  if(!settingsOpen()||!settingsNav.isVisible()||settingsReturn!=(int)Workspace::Mixer||!headerBar.settingsButtonForTest().getToggleState())return fail(__LINE__);
  if(!WorkspaceManager::isOffRail((int)Workspace::Routing))return fail(__LINE__);   // routing lives in Settings
  /* approved UI (checkpoint 7): Input and Output Configuration open the one Input / Output page, Routing opens the channel
     routing page (the legacy routing tabs are in Sections); every other category keeps its page */
  const bool ap=stripStyle==4;
  auto pageFor=[this,ap](int c)->Component*{switch((C)c){case C::General:case C::Appearance:return &settingsPage;case C::AudioDevices:return &audioDevicePage;case C::InputConfig:return ap?(Component*)&approvedIo:&inputConfig;
   case C::OutputConfig:return ap?(Component*)&approvedIo:&outputConfig;case C::Midi:return &midiPage;case C::Routing:return ap?(Component*)&approvedRouting:&matrix;case C::MonitorMixes:return &matrix;case C::Plugins:return &pluginSettings;case C::Recording:return &recordingSettings;
   case C::Performance:return &performancePage;case C::Shortcuts:return &shortcutsPage;case C::Advanced:return &externalPage;}return nullptr;};
  const std::array<Component*,14> all{&settingsPage,&audioDevicePage,&inputConfig,&outputConfig,&approvedIo,&approvedRouting,&midiPage,&matrix,&pluginSettings,&recordingSettings,&performancePage,&shortcutsPage,&externalPage,&mixerPage};
  for(auto size:std::array<Point<int>,3>{Point<int>(864,648),Point<int>(1360,800),Point<int>(1700,1000)}){setSize(size.x,size.y);
   for(int c=0;c<pulse::settings::categoryCount;++c){settingsNav.rowForTest(c).onClick();auto* page=pageFor(c);
    if(settingsNav.activeCategory()!=c||!page->isVisible()||page->getBounds().isEmpty()||page->getBounds().intersects(settingsNav.getBounds())||page->getRight()>getWidth())return fail(__LINE__);
    if(workspaceInfo.getText()!=pulse::settings::name(c)||!settingsNav.rowVisibleForTest(c))return fail(__LINE__);
    int shown=0;for(auto* x:all)shown+=x->isVisible()?1:0;if(shown!=1)return fail(__LINE__);
    if((c==(int)C::MonitorMixes)!=(matrix.currentTab()==4)&&(c==(int)C::MonitorMixes||(c==(int)C::Routing&&!ap)))return fail(__LINE__);
    if((c==(int)C::General||c==(int)C::Appearance)&&settingsPage.sectionForTest()!=(c==(int)C::Appearance?1:0))return fail(__LINE__);}}
  setSize(1360,800);
  // Search narrows the list; Enter opens the first match.
  settingsNav.setSearchForTest("buffer");if(settingsNav.visibleCountForTest()<2||settingsNav.rowVisibleForTest((int)C::Appearance))return fail(__LINE__);
  settingsNav.searchReturnForTest();if(settingsNav.activeCategory()!=(int)C::AudioDevices||!audioDevicePage.isVisible())return fail(__LINE__);
  settingsNav.setSearchForTest("");if(settingsNav.visibleCountForTest()!=pulse::settings::categoryCount-(ap?1:0))return fail(__LINE__);   /* approved: Input and Output share one entry */
  // Esc closes back to the workspace it came from; Ctrl/Cmd+, reopens the last category and closes again.
  keyPressed(KeyPress(KeyPress::escapeKey),nullptr);if(settingsOpen()||!workspaces.is(Workspace::Mixer)||settingsNav.isVisible()||headerBar.settingsButtonForTest().getToggleState())return fail(__LINE__);
  keyPressed(KeyPress(',',ModifierKeys::commandModifier,0),nullptr);if(!settingsOpen()||settingsNav.activeCategory()!=(int)C::AudioDevices)return fail(__LINE__);
  keyPressed(KeyPress(',',ModifierKeys::commandModifier,0),nullptr);if(settingsOpen()||!workspaces.is(Workspace::Mixer))return fail(__LINE__);
  // The rail's Settings entry and the close button behave the same way.
  workspaces.select(Workspace::Broadcast);resized();tabs[(int)Workspace::Settings].onClick();if(!settingsOpen())return fail(__LINE__);
  settingsNav.closeForTest().onClick();if(!workspaces.is(Workspace::Broadcast))return fail(__LINE__);
  // Strips use the simplified list and reach Routing settings directly.
  while(strips.size()<3){if(!e.addChannel())return fail(__LINE__);appendStrip(e.channelCount()-1);}
  for(auto* x:strips)if(!x->sourceChoices||!x->onRoutingSettings)return fail(__LINE__);
  workspaces.select(Workspace::Mixer);resized();strips[0]->onRoutingSettings();if(!settingsOpen()||settingsNav.activeCategory()!=(int)C::Routing||!pageForCategory((int)C::Routing)->isVisible())return fail(__LINE__);   /* approved UI: channel routing page */
  closeSettings();
  // Project save and recall keep every route exactly; Phase 3 adds nothing to the project file (layout is per device).
  const auto file=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("phase3-routes",".pulse");
  strips[0]->c.source=2;strips[0]->c.rightSource=3;strips[1]->c.source=1;strips[1]->c.rightSource=6;strips[2]->c.source=40;strips[2]->c.rightSource=-1;
  if(auto error=saveProjectTo(file);error.isNotEmpty())return fail(__LINE__);
  {const auto text=file.loadFileAsString();if(text.contains("monoOff")||text.contains("pairOff")||text.contains("InPair"))return fail(__LINE__);}
  for(auto* x:strips){x->c.source=-1;x->c.rightSource=-1;}
  lastLoadError.clear();loadProjectFrom(file);if(lastLoadError.isNotEmpty()||strips.size()<3)return fail(__LINE__);
  if(strips[0]->c.source.load()!=2||strips[0]->c.rightSource.load()!=3||strips[1]->c.source.load()!=1||strips[1]->c.rightSource.load()!=6||strips[2]->c.source.load()!=40||strips[2]->c.rightSource.load()!=-1)return fail(__LINE__);
  // Legacy project (older format number): same routes, nothing silently re-patched; a missing input stays assigned.
  {auto x=XmlDocument::parse(file);if(!x)return fail(__LINE__);x->setAttribute("version",15);if(!x->writeTo(file))return fail(__LINE__);}
  lastLoadError.clear();loadProjectFrom(file);
  if(lastLoadError.isNotEmpty()||strips[1]->c.source.load()!=1||strips[1]->c.rightSource.load()!=6||strips[2]->c.source.load()!=40)return fail(__LINE__);
  {const auto c=e.inputSourceChoices(40,-1);if(c.size()<2||c[1].section!=pulse::layout::Section::current)return fail(__LINE__);}
  file.deleteFile();
  if(e.deviceStopSerial.load()!=stops||e.started!=started)return fail(__LINE__);   // browsing Settings never stopped or started audio
  {// UI cost (message thread only; the audio callback is untouched): open / close every category, and the periodic refresh.
   using clock=std::chrono::steady_clock;auto ms=[](clock::time_point a,clock::time_point b){return std::chrono::duration<double,std::milli>(b-a).count();};
   const auto rss0=pulse::platform::residentKb();const auto t0=clock::now();int opens=0;
   for(int round=0;round<10;++round)for(int c=0;c<pulse::settings::categoryCount;++c){openSettings(c);++opens;}
   closeSettings();const auto t1=clock::now();const auto rss1=pulse::platform::residentKb();
   auto tick=[&](int n){const auto a=clock::now();for(int i=0;i<n;++i)timerCallback();return ms(a,clock::now())/n;};
   workspaces.select(Workspace::Mixer);resized();const double mixerTick=tick(100);
   openSettings((int)C::InputConfig);const double inputTick=tick(100);openSettings((int)C::Performance);const double perfTick=tick(100);closeSettings();
   pulse::testLogLine("phase 3 UI cost: "+String(ms(t0,t1)/opens,2)+" ms per category switch ("+String(opens)+" switches), resident memory "+String((juce::int64)rss0)+" -> "+String((juce::int64)rss1)+" kB; timer tick Mixer "+String(mixerTick,3)+" ms, Input Configuration "+String(inputTick,3)+" ms, Performance "+String(perfTick,3)+" ms");}
  pulse::testLogLine("phase 3 settings window: 13 categories at 864 / 1360 / 1700, search, Esc and Ctrl+, , rail entry, close, strip shortcut, project save / recall and legacy load keep routes, no device restart");
  return true;
 }
 bool testWorkspaceNavigation(){
  if(watchDevices)return pulse::testFailure(__FILE__,__LINE__);
  {// Rail footer buttons and the edge tab switch modes; the tab only shows while the rail is hidden.
   const int original=sidebarMode;setSize(1700,1000);const auto prefFile=sidebarPreferenceFile();const bool hadPref=prefFile.existsAsFile();const auto savedPref=prefFile.loadFileAsString();
   auto restorePref=[&]{if(hadPref)prefFile.replaceWithText(savedPref);else prefFile.deleteFile();};
   if(!navigationRail.onModeRequest||!railEdgeTab.onClick)return pulse::testFailure(__FILE__,__LINE__);
   navigationRail.onModeRequest(0);if(sidebarMode!=0||railEdgeTab.isVisible()){restorePref();return pulse::testFailure(__FILE__,__LINE__);}
   navigationRail.onModeRequest(1);if(sidebarMode!=1||railEdgeTab.isVisible()){restorePref();return pulse::testFailure(__FILE__,__LINE__);}
   navigationRail.onModeRequest(2);if(sidebarMode!=2||!railEdgeTab.isVisible()||railEdgeTab.getWidth()!=12||navigationRail.isVisible()){restorePref();return pulse::testFailure(__FILE__,__LINE__);}
   railEdgeTab.onClick();if(sidebarMode!=1||railEdgeTab.isVisible()||!navigationRail.isVisible()){restorePref();return pulse::testFailure(__FILE__,__LINE__);}
   setSidebarMode(original,false);restorePref();}
  // PH12: an 800x600 screen (maximized content 800x529) scrolls pages and keeps them at full height; 864x648 and up
  // never scroll, so their layout is unchanged.
  for(int w=0;w<WorkspaceManager::count;++w){workspaces.select(w);
   setSize(800,529);if(pageScrollForTest()!=0)return pulse::testFailure(__FILE__,__LINE__);
   scrollPageForTest(100000);const int end=pageScrollForTest();/* approved UI (APPROVED_UI_IMPLEMENTATION.md, contract change): the status bar is hidden by default; when shown it stays pinned at the bottom */if(end<=0||(statusShown?statusBar.getY()!=getHeight()-statusBar.getHeight():statusBar.isVisible()))return pulse::testFailure(__FILE__,__LINE__);
   scrollPageForTest(-100000);if(pageScrollForTest()!=0)return pulse::testFailure(__FILE__,__LINE__);
   setSize(864,648);if(pageScrollForTest()!=-1)return pulse::testFailure(__FILE__,__LINE__);}
  {const bool was=statusShown;statusShown=true;workspaces.select(2);setSize(800,529);scrollPageForTest(100000);const bool pinned=statusBar.isVisible()&&statusBar.getY()==getHeight()-statusBar.getHeight();scrollPageForTest(-100000);statusShown=was;setSize(864,648);if(!pinned)return pulse::testFailure(__FILE__,__LINE__);}
  workspaces.select(0);
  for(auto size:std::array<Point<int>,3>{Point<int>(864,648),Point<int>(1360,800),Point<int>(1700,1000)}){
   setSize(size.x,size.y);
   for(int sidebar=0;sidebar<3;++sidebar){
    setSidebarMode(sidebar,false);
    if(sidebar==0&&!navigationRail.exerciseGroupCollapse())return pulse::testFailure(__FILE__,__LINE__);
    if(size.x==1700&&sidebar==0&&(navigationRail.getWidth()!=220
       ||headerBar.getBounds()!=Rectangle<int>(0,0,1700,HeaderBar::rowHeight)   /* approved shell: header spans the window, rail below it */
       ||navigationRail.getBounds()!=Rectangle<int>(0,HeaderBar::rowHeight,220,1000-HeaderBar::rowHeight)
       ||(statusShown?statusBar.getBounds()!=Rectangle<int>(220,968,1480,32):statusBar.isVisible())))   /* approved: status bar hidden by default (contract change) */
     return pulse::testFailure(__FILE__,__LINE__);
    // Project actions live in the header's Project menu, not on the rail.
    if(saveProject.isVisible()||loadProject.isVisible()||loadEffect.isVisible()||bypassEffect.isVisible()||!headerBar.onBypassToggle||!headerBar.isMasterBypassed)
     return pulse::testFailure(__FILE__,__LINE__);
    {const bool before=headerBar.isMasterBypassed();headerBar.onBypassToggle();const bool flipped=headerBar.isMasterBypassed()!=before&&e.pluginBypass.load()!=before;headerBar.onBypassToggle();
     if(!flipped||headerBar.isMasterBypassed()!=before||e.pluginBypass.load()!=before)return pulse::testFailure(__FILE__,__LINE__);}
    for(int workspace=0;workspace<WorkspaceManager::count;++workspace){
     tabs[workspace].onClick();
     // Set-up pages are off the rail: their own button is hidden and Settings stays lit instead.
     const int railItem=WorkspaceManager::railEntry(workspace);const bool onRail=!WorkspaceManager::isOffRail(workspace);
     if(sidebar==0&&(tabs[workspace].getButtonText()!=WorkspaceManager::names[workspace]||tabs[railItem].getBounds().isEmpty()||!tabs[railItem].getToggleState()
        ||tabs[workspace].getBounds().isEmpty()==onRail))
      return pulse::testFailure(__FILE__,__LINE__);
     // Phase 3: set-up pages show the Settings window navigator (category list) instead of header tabs.
     if(settingsNav.isVisible()!=WorkspaceManager::isSettingsSection(workspace)||settingsTabs.isVisible()
        ||(settingsNav.isVisible()&&(settingsNav.getBounds().isEmpty()||workspaceForCategory(settingsNav.activeCategory())!=workspace)))
      return pulse::testFailure(__FILE__,__LINE__);
     if(workspaces.index()!=workspace||workspaceInfo.getText()!=(WorkspaceManager::isSettingsSection(workspace)?pulse::settings::name(settingsCategory):String(WorkspaceManager::names[workspace]))
        ||browser.isVisible()!=(workspace==7&&size.x>=1050&&stripStyle!=4))   /* approved Arrangement: the Browser is a Section, off by default (contract change) */
      return pulse::testFailure(__FILE__,__LINE__);
    }
   }
   // Settings tabs reach both set-up pages, and the status bar opens Audio devices.
   workspaces.select(Workspace::Settings);resized();
   settingsNav.rowForTest((int)pulse::settings::Category::Advanced).onClick();
   if(!workspaces.is(Workspace::SoundGrid)||!externalPage.isVisible()||!tabs[(int)Workspace::Settings].getToggleState())return pulse::testFailure(__FILE__,__LINE__);
   workspaces.select(Workspace::Mixer);resized();
   statusBar.onOpenAudio();
   if(!workspaces.is(Workspace::AudioDevices)||!audioDevicePage.isVisible()||!settingsNav.isVisible()||settingsNav.activeCategory()!=(int)pulse::settings::Category::AudioDevices)return pulse::testFailure(__FILE__,__LINE__);
   settingsNav.rowForTest((int)pulse::settings::Category::General).onClick();
   if(!workspaces.is(Workspace::Settings)||!settingsPage.isVisible())return pulse::testFailure(__FILE__,__LINE__);
   workspaces.select(Workspace::Broadcast);
   resized();
   broadcastPage.onBrowser();
   if(!browser.isVisible())return pulse::testFailure(__FILE__,__LINE__);
   headerBar.onFilesToggle();
   if(browser.isVisible())return pulse::testFailure(__FILE__,__LINE__);
   assetsShown=true;
   broadcastPage.onPatch();
   if(!workspaces.is(Workspace::Routing)||!pageForCategory((int)pulse::settings::Category::Routing)->isVisible())   /* approved UI: the channel routing page (matrix tabs in Sections) */
    return pulse::testFailure(__FILE__,__LINE__);
   workspaces.select(Workspace::Recording);
   details.setToggleState(true,dontSendNotification);
   resized();
   if(!timelineArrangement.isVisible()||timelineArrangement.getBounds().isEmpty()
       ||!mixerPage.isVisible()||mixerPage.getBounds().isEmpty())
    return pulse::testFailure(__FILE__,__LINE__);
   details.setToggleState(false,dontSendNotification);
   workspaces.select(Workspace::Mixer);
   for(int monitorLayout=0;monitorLayout<3;++monitorLayout){
    setMonitorMode(monitorLayout,false);
    const int width=monitorLayout==0?210:monitorLayout==1?48:0;
    if(monitor.isVisible()!=(width!=0)||monitor.getWidth()!=width)
     return pulse::testFailure(__FILE__,__LINE__);
   }
  }
  if(!prepareArrangementSampleForCapture())return pulse::testFailure(__FILE__,__LINE__);
  workspaces.select(Workspace::Recording);
  resized();
  if(!timelineArrangement.exerciseHeaderActions()||!arrangementMix.isVisible()||!arrangementMix.exerciseTrackControls())
   return pulse::testFailure(__FILE__,__LINE__);
  workspaces.select(Workspace::Mixer);
  resized();
  timelineMixToggle.onClick();
  if(!arrangementMix.isVisible()||timelineArrangement.mixerSelection()!=1)
   return pulse::testFailure(__FILE__,__LINE__);
  if(!arrangementMix.exerciseSelectedEffects()||!workspaces.is(Workspace::Plugins)
     ||rackPanel.selectedRackIndex()!=e.timelineRackIndex(1))
   return pulse::testFailure(__FILE__,__LINE__);
  workspaces.select(Workspace::Broadcast);
  resized();
  if(!broadcastPage.exerciseAddTrack())return pulse::testFailure(__FILE__,__LINE__);
  return true;
 }
 bool prepareArrangementSampleForCapture(){
  if(watchDevices)return false;
  {const double bar=60.0/std::max(1,e.projectBpm.load())*std::max(1,e.projectBeats.load());e.markers.clear();
   e.markers.add(0.0,"Intro");e.markers.add(bar*2,"Verse");e.markers.add(bar*4,"Chorus");e.markers.add(bar*6,"Outro");}
  pulse::TimelineSession sample;
  const char* names[]={"Keys","Bass","Lead","Harmony","Pad","Arpeggio"};
  for(int i=0;i<6;++i){
   pulse::TimelineTrack track;
   track.name=names[i];
   track.instrument=i%4;
   track.pan=(i-2)*.15f;
   for(int n=0;n<12;++n)
    track.notes.push_back({(pulse::Frame)(n*48000+i*6000),24000,48+i*3+n%5,.65f});
   sample.tracks.push_back(std::move(track));
  }
  return e.setTimeline(std::move(sample),0).isEmpty();
 }
 // Synthetic preview only. Never called from the normal application startup.
 // --ui-latency: responsiveness probe (see UiProbe.h). Runs on the normal message loop.
 struct UiProbeRun{pulse::uiprobe::LoopSampler sampler;std::unique_ptr<pulse::bench::SyntheticDevice> device;std::unique_ptr<pulse::uiprobe::PacedAudio> audio;
  struct Phase{String name;int sampler=-1;pulse::uiprobe::Stats repaint,timer,clicks;int mismatches=0,noEffect=0;};std::vector<Phase> phases;std::vector<std::function<void()>> steps;size_t next=0;File out;std::function<void(bool)> done;};
 std::unique_ptr<UiProbeRun> uiProbe;
 void startUiProbe(File out,std::function<void(bool)> done){
  using namespace pulse::uiprobe;auto P=std::make_unique<UiProbeRun>();auto& R=*P;R.out=out;R.done=std::move(done);
  if(!prepareMixerSampleForCapture()){R.done(false);return;}
  for(auto* s:strips){s->c.mute=false;s->mute.setToggleState(false,dontSendNotification);}
  workspaces.select(Workspace::Mixer);resized();
  auto phase=[this](const String& name,double seconds){auto& R=*uiProbe;R.steps.push_back([this,name]{auto& R=*uiProbe;R.phases.push_back({name});R.phases.back().sampler=R.sampler.begin();});
   // While a phase runs: every 250 ms time a full-window repaint and one console refresh tick.
   for(double t=0;t<seconds;t+=.25)R.steps.push_back([this]{auto& R=*uiProbe;auto& ph=R.phases.back();if(auto* peer=getPeer()){double t0=nowMs();getTopLevelComponent()->repaint();peer->performAnyPendingRepaintsNow();ph.repaint.add(nowMs()-t0);}
    double t1=nowMs();timerCallback();ph.timer.add(nowMs()-t1);});
   R.steps.push_back([this]{uiProbe->sampler.end();});};
  auto action=[this](std::function<void()> f){uiProbe->steps.push_back(std::move(f));};
  uiProbe=std::move(P);
  phase("Mixer, audio stopped",3);
  action([this]{auto& R=*uiProbe;int ins=16;R.device=std::make_unique<pulse::bench::SyntheticDevice>(48000,256,ins,pulse::defaultOutputChannels);e.audioDeviceAboutToStart(R.device.get());e.enabled=true;
   R.audio=std::make_unique<pulse::uiprobe::PacedAudio>(e,ins,pulse::defaultOutputChannels,256,48000.0);});
  phase("Mixer, audio running (48 kHz, 256)",3);
  action([this]{aiMix.setFohAllowed(true);aiMix.start(pulse::aimix::Target::FOH,pulse::aimix::Mode::Live);aiMix.start(pulse::aimix::Target::Broadcast,pulse::aimix::Mode::Live);});
  phase("Mixer, audio + AI Mix Live (FOH and Broadcast)",3);
  // Every page on the navigation rail, opened by clicking its rail button.
  action([this]{auto& R=*uiProbe;std::vector<Button*> rail;findButtons(navigationRail,rail);
   std::vector<std::function<void()>> more;
   for(auto* b:rail){const String name=b->getButtonText();if(name.isEmpty()||name.length()>24)continue;Component::SafePointer<Button> sp(b);
    more.push_back([this,sp,name]{auto& R=*uiProbe;R.phases.push_back({"Open page: "+name});auto& ph=R.phases.back();ph.sampler=R.sampler.begin();
     if(sp!=nullptr){const int before=workspaces.index();const bool rail=navigationRail.isVisible();const int railW=navigationRail.getWidth();ph.clicks.add(click(*sp,sp->getLocalBounds().getCentre()));if(workspaces.index()==before&&navigationRail.isVisible()==rail&&navigationRail.getWidth()==railW&&name!="Mixer")++ph.noEffect;}});
    for(double t=0;t<1.5;t+=.25)more.push_back([this]{auto& R=*uiProbe;auto& ph=R.phases.back();if(auto* peer=getPeer()){double t0=nowMs();getTopLevelComponent()->repaint();peer->performAnyPendingRepaintsNow();ph.repaint.add(nowMs()-t0);}double t1=nowMs();timerCallback();ph.timer.add(nowMs()-t1);});
    more.push_back([this]{uiProbe->sampler.end();});}
   R.steps.insert(R.steps.begin()+(long)R.next,more.begin(),more.end());});
  // Back to the mixer; click controls and check the engine agrees with the screen after each click.
  action([this]{workspaces.select(Workspace::Mixer);resized();auto& R=*uiProbe;R.phases.push_back({"Mixer clicks: mute, solo, fader (audio + AI Live), "+String((int)visibleStripsForProbe().size())+" of "+String(strips.size())+" strips in view"});R.phases.back().sampler=R.sampler.begin();});
  for(int k=0;k<40;++k)action([this,k]{auto& R=*uiProbe;auto& ph=R.phases.back();auto v=visibleStripsForProbe();if(v.empty())return;auto* s=v[(size_t)k%v.size()];auto& b=(k/(int)v.size())%2==0?s->mute:s->solo;
   const bool was=b.getToggleState();ph.clicks.add(click(b,b.getLocalBounds().getCentre()));if(b.getToggleState()==was)++ph.noEffect;
   if(s->mute.getToggleState()!=s->c.mute.load()||s->solo.getToggleState()!=s->c.solo.load())++ph.mismatches;});
  for(int k=0;k<20;++k)action([this,k]{auto& R=*uiProbe;auto& ph=R.phases.back();auto v=visibleStripsForProbe();if(v.empty())return;auto* s=v[(size_t)k%v.size()];auto& g=s->gain;
   const double was=g.getValue();ph.clicks.add(click(g,g.getLocalBounds().getCentre().translated(0,-20),{0,k%2?30:-30}));if(g.getValue()==was)++ph.noEffect;
   const float shown=(float)g.getValue(),engine=Decibels::gainToDecibels(s->c.gain.load(),-60.f);if(std::abs(shown-engine)>.05f&&shown>-59.f)++ph.mismatches;});
  for(double t=0;t<1;t+=.25)action([this]{auto& R=*uiProbe;auto& ph=R.phases.back();if(auto* peer=getPeer()){double t0=nowMs();getTopLevelComponent()->repaint();peer->performAnyPendingRepaintsNow();ph.repaint.add(nowMs()-t0);}double t1=nowMs();timerCallback();ph.timer.add(nowMs()-t1);});
  action([this]{uiProbe->sampler.end();});
  action([this]{finishUiProbe();});
  runUiProbeStep();
 }
 // Strips whose mute, solo and fader are really under the mouse (not scrolled behind the output section).
 std::vector<Strip*> visibleStripsForProbe(){std::vector<Strip*> v;auto* top=getTopLevelComponent();
  auto under=[top](Component& c){auto* hit=top->getComponentAt(top->getLocalPoint(&c,c.getLocalBounds().getCentre()));return hit==&c||(hit!=nullptr&&c.isParentOf(hit));};
  for(auto* s:strips)if(under(s->mute)&&under(s->solo)&&under(s->gain))v.push_back(s);return v;}
 void runUiProbeStep(){if(!uiProbe||uiProbe->next>=uiProbe->steps.size())return;auto f=uiProbe->steps[uiProbe->next++];f();if(uiProbe)Timer::callAfterDelay(250,[sp=Component::SafePointer<Main>(this)]{if(sp)sp->runUiProbeStep();});}
 void finishUiProbe(){using namespace pulse::uiprobe;auto& R=*uiProbe;R.audio.reset();e.audioDeviceStopped();aiMix.stop(pulse::aimix::Target::FOH);aiMix.stop(pulse::aimix::Target::Broadcast);aiMix.setFohAllowed(false);
  juce::Array<var> list;String text;int mismatches=0,noEffect=0;double worstWait=0,worstClick=0;
  for(auto& ph:R.phases){auto wait=R.sampler.get(ph.sampler);auto* o=new DynamicObject();o->setProperty("phase",ph.name);o->setProperty("messageLoopWait",wait.json());o->setProperty("fullWindowRepaint",ph.repaint.json());
   o->setProperty("consoleRefreshTick",ph.timer.json());if(!ph.clicks.v.empty())o->setProperty("clickToRepaintedWindow",ph.clicks.json());o->setProperty("screenEngineMismatches",ph.mismatches);o->setProperty("clicksWithoutEffect",ph.noEffect);list.add(var(o));
   mismatches+=ph.mismatches;worstWait=std::max(worstWait,wait.max());worstClick=std::max(worstClick,ph.clicks.max());
   text<<ph.name<<"\n  input wait: "<<wait.line()<<"\n  full repaint: "<<ph.repaint.line()<<"\n  console tick: "<<ph.timer.line()<<"\n";
   if(!ph.clicks.v.empty())text<<"  click to repainted window: "<<ph.clicks.line()<<"\n";if(ph.mismatches)text<<"  SCREEN/ENGINE MISMATCHES: "<<ph.mismatches<<"\n";if(ph.noEffect)text<<"  clicks without effect: "<<ph.noEffect<<"\n";noEffect+=ph.noEffect;}
  DynamicObject::Ptr root=new DynamicObject();root->setProperty("phases",list);root->setProperty("windowWidth",getTopLevelComponent()->getWidth());root->setProperty("windowHeight",getTopLevelComponent()->getHeight());
  root->setProperty("screenEngineMismatches",mismatches);root->setProperty("worstInputWaitMs",worstWait);root->setProperty("worstClickMs",worstClick);
  root->setProperty("clicksWithoutEffect",noEffect);R.out.replaceWithText(JSON::toString(var(root.get())));text<<"TOTAL screen/engine mismatches: "<<mismatches<<", clicks without effect "<<noEffect<<", worst input wait "<<String(worstWait,1)<<" ms, worst click "<<String(worstClick,1)<<" ms\n";
  std::cout<<text<<std::flush;R.out.withFileExtension(".txt").replaceWithText(text);auto done=R.done;Timer::callAfterDelay(50,[this,done]{uiProbe.reset();done(true);});}
 // PH12 Broadcast proposals: a Broadcast mixer showing every channel state (synced, linked, Broadcast-only, unlinked,
 // source missing) with plausible meters, for owner review of the strip and Program Master layouts.
 bool prepareBroadcastSampleForCapture(){
  if(!prepareMixerSampleForCapture())return false;
  for(int i=0;i<e.channelCount();++i)e.ch[i].source=i;
  e.setBroadcastSyncMode(pulse::bcinv::Mode::AutoSync);
  e.setCounterpartSynced(3,false);e.renameBroadcastChannel(3,"Bass DI (BC)");
  e.removeBroadcastChannel(2);
  if(e.unlinkBroadcastChannel(10)<0)return false;
  const int host=e.addBroadcastChannel("Stream host"),guest=e.addBroadcastChannel("Remote guest");if(host<0||guest<0)return false;
  e.broadcastChannel(host).broadcastSource=12;e.broadcastChannel(guest).broadcastOrphan=true;
  for(int i=0;i<e.broadcastChannelCount();++i){auto& c=e.broadcastChannel(i);c.broadcastMute=i==guest;c.broadcastGain=.5f;c.broadcastPostL=.06f+.02f*(i%6);c.broadcastPostR=.05f+.02f*(i%5);c.broadcastPeak=.1f+.03f*(i%5);}
  e.broadcastAvailable=true;e.enabled=true;
  e.broadcastShortLufs=-16.4f;e.broadcastMomentaryLufs=-15.8f;e.broadcastIntegratedLufs=-16.9f;e.broadcastTruePeakEstimate=juce::Decibels::decibelsToGain(-1.6f);e.broadcastLeftPeak=.42f;e.broadcastRightPeak=.38f;
  broadcastPage.refresh();return true;}
 // PH12 unified mixer: how many strips are fully on screen (Main bank and Broadcast bank) for a channel count.
 int fullyVisibleMainStripsForTest(){const auto area=view.getViewArea();int n=0;for(auto* s:strips)if(s->isVisible()&&area.contains(s->getBounds()))++n;return n;}
 void expandMastersForCapture(bool x){mainMaster.setExpanded(x);broadcastPage.expandProgramMasterForTest(x);resized();}
 void showInspectorForCapture(bool x){inspectorShown=x;if(x&&!strips.isEmpty())selectStrip(*strips[0]);resized();}
 int broadcastVisibleForTest(){return broadcastPage.fullyVisibleRowsForTest();} int broadcastRowWidthForTest(){return broadcastPage.rowWidthForTest();}
 int mainStripWidthForTest(){for(auto* s:strips)if(s->isVisible())return s->getWidth();return 0;}
 bool growMixerForCapture(int n){const char* labels[]={"Kick","Snare","Toms","Bass","Keys 1","Keys 2","Guitar","Lead","BGV 1","BGV 2","Pastor"};
  e.setBroadcastSyncMode(pulse::bcinv::Mode::AutoSync);const int old=e.channelCount();if(n>old){std::vector<int> src((size_t)(n-old),-1);if(!e.addChannels(src))return false;}
  rebuildStrips();for(int i=0;i<strips.size();++i){auto* s=strips[i];s->c.source=i;if(i<(int)e.broadcastChannelCount()){auto& bc=e.broadcastChannel(i);bc.broadcastSource=i;bc.broadcastPostL=.04f+.02f*(i%6);bc.broadcastPostR=.035f+.02f*(i%5);}if(i<11)s->name.setText(labels[i],dontSendNotification);else s->name.setText("Input "+String(i+1),dontSendNotification);s->c.postL=.05f+.02f*(i%7);s->c.postR=.04f+.02f*(i%6);}
  topologyChanged();broadcastPage.refresh();return e.channelCount()==n;}
 bool prepareMixerSampleForCapture(){
  if(watchDevices)return false;
  const char* labels[]={"Kick","Snare","Toms","Bass","Keys 1","Keys 2","Guitar","Lead","BGV 1","BGV 2","Pastor"};
  for(int i=0;i<11;++i){if(!e.addChannel())return false;}
  rebuildStrips();for(int i=0;i<11;++i){auto* s=strips[i];s->name.setText(labels[i],dontSendNotification);s->c.peak=.18f+.022f*i;s->c.postPeak=.09f+.013f*i;s->c.bus=i<3?0:i<7?1:2;}
  for(int i=0;i<B;++i)e.busPeak[i]=i<3?.18f+.04f*i:0.f;
  e.peak=.126f;e.shortLufs=-18.6f;topologyChanged();return true;
 }
 void selectMonitorForCapture(int state){if(!watchDevices)setMonitorMode(state,false);}
 void selectSidebarForCapture(int state){if(!watchDevices)setSidebarMode(state,false);}
 explicit Main(bool watch=true):watchDevices(watch){if(watch){e.broadcastSync.managed=true;e.broadcastSync.mode=pulse::bcinv::Mode::AutoSync;}   /* owner decisions 2026-12-12 and 2026-12-13 (Phase 1 corrective): new projects use Auto Sync; new Broadcast channels start unmuted at -12 dB; loaded legacy projects keep their behaviour */musicInstrumentLookup()=[this](int k)->AudioPluginInstance*{auto& slot=e.instrumentSlot(k);return slot.loaded()?slot.instance():nullptr;};
  musicAudition()=[this](int voice,int pitch,float velocity,bool on){if(pulse::isInstrumentVoice(voice))e.auditionNote(pulse::slotForVoice(voice),pitch,velocity,on);};musicTempo()=[this]{return e.tempo();};if(watch)reportLaunchSafety(pulse::pluginsafety::beginSession());addChildComponent(pageScroll);pageScroll.addListener(this);connectMixerLayouts();pageScroll.setAutoHide(false);pageScroll.setColour(ScrollBar::thumbColourId,PulseTheme::border);title.setText("PULSE STUDIO DAW",dontSendNotification);title.setFont(Font(17.f,Font::bold));addAndMakeVisible(title);for(int i=0;i<WorkspaceManager::count;++i){tabs[i].onClick=[this,i]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(i);resized();};}addAndMakeVisible(workspaceInfo);addAndMakeVisible(dashboard);dashboard.setActions([this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(7);resized();},[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(2);resized();});addAndMakeVisible(mixerPage);addAndMakeVisible(audioDevicePage);addAndMakeVisible(broadcastPage);broadcastPage.onPatch=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(Workspace::Routing);resized();};broadcastPage.onBrowser=[this]{toggleAssetBrowser();};broadcastPage.onEffects=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(13);rackPanel.selectRack(e.broadcastRackIndex());resized();};broadcastPage.onBusEffects=[this](int bus){rackButton.setToggleState(false,dontSendNotification);workspaces.select(Workspace::Plugins);rackPanel.selectRack(e.broadcastBusRackIndex(bus));resized();};broadcastPage.onTrackEffects=[this](int track){rackButton.setToggleState(false,dontSendNotification);workspaces.select(Workspace::Plugins);rackPanel.selectRack(e.broadcastTrackRackIndex(track));resized();};broadcastPage.channelName=[this](int i){return isPositiveAndBelow(i,strips.size())?strips[i]->name.getText():String("CH ")+String(i+1);};e.mainChannelName=broadcastPage.channelName;addAndMakeVisible(aiPage);aiPage.onMode=[this](int id){mode.setSelectedId(id,sendNotificationSync);};aiPage.onMasterStep=[this](float delta){master.setValue(jlimit(master.getMinimum(),master.getMaximum(),master.getValue()+delta),sendNotificationSync);};addAndMakeVisible(analyticsPage);inspectorScroll.setViewedComponent(&inspector,false);inspectorScroll.setScrollBarsShown(true,false);addAndMakeVisible(inspectorScroll);addAndMakeVisible(rackPanel);addAndMakeVisible(rackButton);addAndMakeVisible(backToMixer);backToMixer.setVisible(false);backToMixer.setTooltip("Return to the mixer without changing channel settings or plugins");backToMixer.onClick=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(2);resized();};addAndMakeVisible(addTrack);addAndMakeVisible(deleteTrack);addAndMakeVisible(trackTools);trackTools.onClick=[this]{if(trackDialog!=nullptr){trackDialog->toFront(true);return;}DialogWindow::LaunchOptions o;o.content.setOwned(new TrackControlPanel(e,strips));o.dialogTitle="DCA and track recording";o.dialogBackgroundColour=PulseTheme::panel;trackDialog=o.launchAsync();};addAndMakeVisible(trackCount);addAndMakeVisible(trackMenu);addAndMakeVisible(busToggle);trackMenu.onClick=[this]{openTrackMenu(chosenStrip.getComponent());};busToggle.onClick=[this]{busesExpanded=!busesExpanded;resized();};bank.onContext=[this]{openTrackMenu();};addTrack.onClick=[this]{if(!e.canEditInserts()){topologyWarning();return;}rackPanel.closeEditor();if(!e.addChannel()){structuralEditFailed("Channel not added","Unable to allocate another channel.");return;}appendStrip(e.channelCount()-1);topologyChanged();view.setViewPosition(std::max(0,bank.getWidth()-view.getWidth()),0);};deleteTrack.onClick=[this]{if(!e.canEditInserts()){topologyWarning();return;}PopupMenu menu;for(int i=0;i<strips.size();++i)menu.addItem(i+1,String(i+1)+" | "+strips[i]->name.getText());Component::SafePointer<Main> safe(this);menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&deleteTrack),[safe](int id){if(safe==nullptr||id<=0||id>safe->strips.size())return;if(!safe->e.canEditInserts()){safe->topologyWarning();return;}safe->deleteMixerChannel(id-1);});};addAndMakeVisible(mastering);mastering.onApplyMaster=[this](float delta){master.setValue(jlimit(master.getMinimum(),master.getMaximum(),master.getValue()+delta),sendNotificationSync);};addAndMakeVisible(masteringButton);addAndMakeVisible(autosave);addAndMakeVisible(recover);addAndMakeVisible(recoveryStatus);autosave.setClickingTogglesState(true);autosave.onClick=[this]{lastSnapshot=Time::getMillisecondCounterHiRes();recoveryStatus.setText(autosave.getToggleState()?"Idle autosave enabled (2 min).":"Idle autosave off.",dontSendNotification);};recover.onClick=[this]{if(!e.canEditInserts()){topologyWarning();return;}auto file=recoveryFile();if(!file.existsAsFile()){recoveryStatus.setText("No recovery snapshot exists.",dontSendNotification);return;}Component::SafePointer<Main> safe(this);AlertWindow::showOkCancelBox(AlertWindow::QuestionIcon,"Recover project?","Replace the current session with the last recovery snapshot? Save any work you want to keep first.","Recover","Cancel",this,ModalCallbackFunction::create([safe,file](int result){if(safe&&result&&safe->e.canEditInserts())safe->loadProjectFrom(file);}));};addAndMakeVisible(timelineButton);timelineButton.onClick=[this]{if(timelineDialog!=nullptr){timelineDialog->toFront(true);return;}DialogWindow::LaunchOptions o;o.content.setOwned(new TimelineEditor(e));o.dialogTitle="Pulse Studio — Timeline";o.dialogBackgroundColour=PulseTheme::panel;o.resizable=true;timelineDialog=o.launchAsync();};addAndMakeVisible(recordInputs);addAndMakeVisible(stopInputs);addAndMakeVisible(recordInfo);masteringButton.setClickingTogglesState(true);masteringButton.onClick=[this]{resized();};recordInputs.onClick=[this]{if(e.trackRecorder.active())return;chooser=std::make_unique<FileChooser>("Record all active inputs to one multichannel WAV",File::getSpecialLocation(File::userDocumentsDirectory).getNonexistentChildFile("Pulse inputs",".wav"),"*.wav");chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles,[this](const FileChooser& f){if(f.getResult()!=File{}&&!e.recordInputs(f.getResult().withFileExtension("wav")))AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Input recording failed","Configure active input channels and select a new file.");});};stopInputs.onClick=[this]{e.multitrack.stop();e.trackRecorder.stop();};rackButton.setClickingTogglesState(true);rackButton.onClick=[this]{resized();};aiMixButton.setClickingTogglesState(true);aiMixButton.setTooltip("AI Mix Assistant for the FOH mix (automatic control is off until you allow it)");aiMixButton.onClick=[this]{resized();};addChildComponent(aiMixButton);addChildComponent(mixerAi);
  broadcastPage.setAiPanel(&broadcastAi);
  // Program Master: AI effective gain on the broadcast mix, and the processed-programme recording.
  mixerPage.addAndMakeVisible(mainMaster);mainMaster.onExpand=[this]{mainMaster.setExpanded(!mainMaster.isExpanded());resized();};mainMaster.onRack=[this]{workspaces.select(2);rackButton.setToggleState(true,dontSendNotification);rackPanel.selectRack(e.channelCount()+B);resized();};mainMaster.onMastering=[this]{workspaces.select(Workspace::Mastering);resized();};
  mainMaster.aiSummary=[this]{const auto& g=aiMix.engine(pulse::aimix::Target::FOH);if(g.settings.mode==pulse::aimix::Mode::Off)return String();float sum=0.f;int n=0;for(const auto& st:g.states()){if(st.owner!=pulse::aimix::Owner::AI)continue;++n;sum+=st.offsetDb+st.commonDb;}return String("AI ")+pulse::aimix::modeName(g.settings.mode)+(n?" "+String(sum/n>=0?"+":"")+String(sum/n,1)+" dB":String());};
  broadcastPage.setAiSummary([this]{const auto& g=aiMix.engine(pulse::aimix::Target::Broadcast);if(g.settings.mode==pulse::aimix::Mode::Off)return String();
   int moving=0;float sum=0.f;int n=0;for(const auto& st:g.states()){if(st.owner!=pulse::aimix::Owner::AI)continue;++n;const float v=st.offsetDb+st.commonDb;sum+=v;if(std::abs(v)>.1f)++moving;}
   return String("AI Mix ")+pulse::aimix::modeName(g.settings.mode)+": "+(n?String(sum/n>=0?"+":"")+String(sum/n,1)+" dB avg, ":String())+String(moving)+" ch adjusting";});
  broadcastPage.onRecordProgram=[this]{if(e.broadcastRecorder.active()){e.stopBroadcastRecording();return;}
   auto start=File::getSpecialLocation(File::userMusicDirectory).getChildFile("Broadcast programme "+Time::getCurrentTime().formatted("%Y-%m-%d %H-%M")+".wav");
   chooser=std::make_unique<FileChooser>("Record the processed broadcast programme",start,"*.wav");
   chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles,[this](const FileChooser& f){auto file=f.getResult();if(file==File{})return;
    if(!e.startBroadcastRecording(file.withFileExtension("wav")))AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Programme recording","Start the audio device first. The recording takes the processed programme after the limiter.");});};aiPage.setAiPanel(&engineerAi);broadcastPage.onAiMenu=[this](int i){showAiChannelMenu(pulse::aimix::Target::Broadcast,i);};
  {auto& room=aiPage.controlRoom;using pulse::aimix::Target;using P=pulse::mixai::commands::Param;
   auto targetOf=[](const pulse::mixai::commands::Change& c){return c.band==1?Target::FOH:Target::Broadcast;};
   room.addAutoMixState=[this](pulse::mixai::commands::MixState& s){
    for(int m=0;m<2;++m){const auto t=m==1?Target::FOH:Target::Broadcast;auto& g=aiMix.engine(t);const auto names=aiMix.names(t);const auto& in=aiMix.inputs(t);auto& list=s.aiChannels[(size_t)m];list.clear();
     for(size_t i=0;i<names.size();++i){pulse::mixai::commands::MixState::AiChannel c;c.name=names[i];c.role=i<in.size()?in[i].role:1;if(i<g.config.size()){c.locked=g.config[i].locked;c.priority=g.config[i].priority;}list.push_back(c);}
     s.aiMode[(size_t)m]=(int)g.settings.mode;s.aiTargetLufs[(size_t)m]=g.settings.targetLufs;s.aiHoldLoudness[(size_t)m]=g.settings.maintainLoudness;}
    s.fohAiAllowed=aiMix.fohAllowed();s.broadcastIntegratedLufs=e.broadcastIntegratedLufs.load();};
   room.readAutoMix=[this,targetOf](const pulse::mixai::commands::Change& c)->float{auto& g=aiMix.engine(targetOf(c));const bool ch=c.channel>=0&&c.channel<g.size();
    switch(c.param){case P::aiMode:return (float)g.settings.mode;case P::aiPriority:return ch?(float)g.config[(size_t)c.channel].priority:c.previous;case P::aiLock:return ch&&g.config[(size_t)c.channel].locked?1.f:0.f;
     case P::aiHoldLoudness:return g.settings.maintainLoudness?1.f:0.f;case P::aiTargetLufs:return g.settings.targetLufs;default:return 0.f;}};
   room.writeAutoMix=[this,targetOf](const pulse::mixai::commands::Change& c,float v)->bool{const auto t=targetOf(c);auto& g=aiMix.engine(t);const bool ch=c.channel>=0&&c.channel<g.size();using M=pulse::aimix::Mode;
    switch(c.param){
     case P::aiMode:{const int m=juce::roundToInt(v);if(m==0){aiMix.stop(t);return true;}if(m==4){aiMix.hold(t);return true;}
      if(m==2){aiMix.learn(t);return aiMix.start(t,M::Live).isEmpty();}
      return aiMix.start(t,(M)juce::jlimit(0,pulse::aimix::modeCount-1,m)).isEmpty();}
     case P::aiPriority:if(!ch)return false;g.config[(size_t)c.channel].priority=juce::jlimit(1,5,juce::roundToInt(v));return true;
     case P::aiLock:if(!ch)return false;g.config[(size_t)c.channel].locked=v>.5f;return true;
     case P::aiHoldLoudness:g.settings.maintainLoudness=v>.5f;return true;
     case P::aiTargetLufs:g.settings.targetLufs=juce::jlimit(-30.f,-10.f,v);return true;
     case P::aiBalance:if(v>.5f){if(pulse::aimix::Host::isFoh(t)&&!aiMix.fohAllowed())return false;aiMix.applySuggestions(t,ch?std::vector<int>{c.channel}:std::vector<int>{});return true;}return aiMix.undo(t);
     default:return false;}};}
  aiMix.fohName=[this](int i){return i<strips.size()?strips[i]->name.getText():"IN "+String(i+1);};
  aiMix.broadcastName=[this](int i){String n=broadcastPage.channelName?broadcastPage.channelName(i):String();if(n.isEmpty())n=i<e.channelCount()&&i<strips.size()?strips[i]->name.getText():e.broadcastChannel(i).broadcastName;return n.isNotEmpty()?n:"BC "+String(i+1);};
  proMix.fftFor=[this](int c){return aiPage.spectrumFor(c);};proMix.engineerOwnsCapture=[this]{return aiPage.isVisible();};mixerAi.setProMix(&proMix);broadcastAi.setProMix(&proMix);aiMix.legacyRiding=[this](pulse::aimix::Target t){return t==pulse::aimix::Target::FOH?(mode.getSelectedId()==3||mode.getSelectedId()==4):t==pulse::aimix::Target::Broadcast?broadcastPage.legacyRiding():false;};
  addAndMakeVisible(externalPage);externalPage.onConfigure=[this]{setup.triggerClick();};externalPage.onEffect=[this]{loadEffect.triggerClick();};externalPage.onBypass=[this]{bypassEffect.triggerClick();};audioDevicePage.onConfigure=[this]{setup.triggerClick();};audioDevicePage.onBulkAdd=[this]{addHardwareInputs();};audioDevicePage.assignmentRows=[this]{/* one row per enabled hardware input, then strips whose input is switched off */StringArray a;auto ins=activeInputs();auto* d=e.devices.getCurrentAudioDevice();const auto mask=d?d->getActiveInputChannels():BigInteger{};for(int i=mask.findNextSetBit(0);i>=0&&i<ins.size();i=mask.findNextSetBit(i+1)){StringArray users,dest;for(auto* s:strips){int l=s->c.source.load(),rr=s->c.rightSource.load();if(l!=i&&rr!=i)continue;users.add(s->name.getText()+(rr<0?" (mono)":l==i?" (L)":" (R)"));dest.addIfNotAlreadyThere(customNames[jlimit(0,B-1,s->c.bus.load())]);}a.add(ins[i]+"  |  "+(users.isEmpty()?String("No mixer channel"):users.joinIntoString(", "))+"  |  "+(dest.isEmpty()?String("--"):dest.joinIntoString(", "))+"  |  "+(users.isEmpty()?"Available":"Assigned"));}for(auto* s:strips){int l=s->c.source.load(),rr=s->c.rightSource.load();bool off=false;for(int x:{l,rr})if(x>=0&&x<pulse::LiveInstrument::inputIndex&&!e.channelEnabled(true,x))off=true;if(off)a.add("Input "+String(l+1)+(rr>=0?" / "+String(rr+1):String())+"  |  "+s->name.getText()+"  |  "+customNames[jlimit(0,B-1,s->c.bus.load())]+"  |  Hardware channel disabled or missing (route kept, silent)");}return a;};audioDevicePage.onRouting=[this]{workspaces.select(3);resized();};addAndMakeVisible(matrix);addAndMakeVisible(scenes);addAndMakeVisible(integrationInfo);integrationInfo.setFont(Font(13.f));integrationInfo.setJustificationType(Justification::topLeft);scenes.onAutosave=[this]{autosave.setToggleState(!autosave.getToggleState(),dontSendNotification);if(autosave.onClick)autosave.onClick();};scenes.onRecover=[this]{if(recover.onClick)recover.onClick();};scenes.onCapture=[this](int i){scenes.store(i,captureSceneXml());};scenes.onRecall=[this](int i){if(!e.canEditInserts()){topologyWarning();return;}mode.setSelectedId(1,sendNotificationSync);{const auto* data=scenes.sceneData(i);scenes.recalled(i,data&&applySceneXml(*data));}for(auto* s:strips)s->refreshInputs(activeInputs(),true);};addAndMakeVisible(setlist);addAndMakeVisible(subtitle);addAndMakeVisible(deviceMetrics);subtitle.setText("Untitled project | Audio offline",dontSendNotification);subtitle.setFont(Font(10.f));subtitle.setColour(Label::textColourId,pulse::look::c(0xff91a7ba));deviceMetrics.setFont(Font(11.f));deviceMetrics.setColour(Label::textColourId,pulse::look::c(0xff34d7df));setlist.onOpen=[this](const File& f){if(e.load(f)){arrangement.openFile(f);return true;}AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Audio unavailable","Cannot open "+f.getFileName());return false;};setlist.setLauncher(&launcher);timelineArrangement.setLauncher(&launcher);broadcastPage.setLauncher(&launcher);launcher.onChange=[this]{setlist.refresh();timelineArrangement.repaint();};setlist.onArrangement=[this]{workspaces.select(7);resized();};setlist.onManage=[this]{workspaces.select(9);resized();};setlist.onRouting=[this]{workspaces.select(3);resized();};setlist.onMixer=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(2);resized();};setlist.onScenes=[this]{workspaces.select(10);resized();};setlist.onStop=[this]{if(stop.onClick)stop.onClick();};
  setlist.onPlay=[this]{if(play.onClick)play.onClick();};setlist.onPause=[this]{repeatStarted=false;e.transport.stop();};setlist.onLoop=[this]{headerBar.setLoopFromApp(!repeatPlayback);};setlist.isLooping=[this]{return repeatPlayback;};
  setlist.dcaShownFn=[this](int d){return ((liveDcaMask>>d)&1)!=0;};setlist.onDcaShown=[this](int d,bool on){liveDcaMask=on?(liveDcaMask|(1<<d)):(liveDcaMask&~(1<<d));if(liveBank)liveBank->setDcaShown(d,on);saveSectionPrefs();};
  pulse::look::addRoot(*this);   /* palette changes also reach this component when it has no window (capture / test modes) */
  addChildComponent(liveAnalysis);liveAnalysis.text="Analysis";liveAnalysis.showIcon=true;liveAnalysis.trailingChevron=true;liveAnalysis.trailing=pulse::icons::Kind::chevronRight;liveAnalysis.textSize=17.5f;liveAnalysis.setTooltip("Open Analytics (levels, loudness, spectrum and show history)");liveAnalysis.onClick=[this]{workspaces.select(12);resized();};addAndMakeVisible(browser);browser.onOpen=[this](const File& f){if(f.hasFileExtension("pulse")){loadProjectFrom(f);return;}if(e.load(f)){arrangement.openFile(f);workspaces.select(7);resized();}};browser.onClose=[this]{assetsShown=false;assetsExplicit=false;resized();};browser.onPlugin=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(13);resized();};browser.onInstrument=[this]{rackButton.setToggleState(false,dontSendNotification);workspaces.select(14);resized();};addAndMakeVisible(monitor);addAndMakeVisible(sectionTitle);addAndMakeVisible(settingsText);addAndMakeVisible(masterLabel);addAndMakeVisible(firstBank);addAndMakeVisible(nextBank);firstBank.onClick=[this]{view.setViewPosition(std::max(0,view.getViewPositionX()-view.getWidth()),0);};nextBank.onClick=[this]{view.setViewPosition(std::min(std::max(0,bank.getWidth()-view.getWidth()),view.getViewPositionX()+view.getWidth()),0);};settingsText.setText("AUDIO DEVICE & PROJECT SETTINGS",dontSendNotification);sectionTitle.setFont(Font(14.f,Font::bold));masterLabel.setText("MASTER",dontSendNotification);masterLabel.setJustificationType(Justification::centred);master.setSliderStyle(Slider::LinearVertical);master.setTextBoxStyle(Slider::TextBoxBelow,false,58,20);addAndMakeVisible(arrangement);addAndMakeVisible(transportTime);addAndMakeVisible(details);details.setClickingTogglesState(true);details.onClick=[this]{for(auto* s:strips)s->setDetailed(details.getToggleState());resized();};addAndMakeVisible(status);addAndMakeVisible(routeStatus);addAndMakeVisible(prevBus);addAndMakeVisible(nextBus);addAndMakeVisible(busPageLabel);addAndMakeVisible(renameBus);addAndMakeVisible(busChoice);for(int b=0;b<B;++b){customNames[b]=busName(b);busChoice.addItem(customNames[b],b+1);}busChoice.setSelectedId(1);renameBus.onClick=[this]{int b=busChoice.getSelectedId()-1;if(b<0||b>=B)return;auto* w=new AlertWindow("Rename bus","Enter a custom name",AlertWindow::NoIcon);w->addTextEditor("name",customNames[b]);w->addButton("Save",1);w->addButton("Cancel",0);Component::SafePointer<Main> safe(this);w->enterModalState(true,ModalCallbackFunction::create([safe,w,b](int result){if(safe!=nullptr && result==1){auto name=w->getTextEditorContents("name").trim().substring(0,40);if(name.isNotEmpty()){safe->customNames[b]=name;safe->refreshBusNames();}}}),true);};prevBus.onClick=[this]{busPage=std::max(0,busPage-1);resized();};nextBus.onClick=[this]{busPage=std::min((B-1)/4,busPage+1);resized();};addAndMakeVisible(saveProject);addAndMakeVisible(loadProject);saveProject.onClick=[this]{projectDialog(true);};loadProject.onClick=[this]{projectDialog(false);};for(int b=0;b<B;++b){auto& s=busSliders[b];s.setRange(-60,0,0.1);s.setValue(0);s.setTextValueSuffix(" dB");s.setTextBoxStyle(Slider::TextBoxRight,false,65,20);s.onValueChange=[this,b]{e.busGain[b]=Decibels::decibelsToGain((float)busSliders[b].getValue(),-60.f);};addAndMakeVisible(s);busLabels[b].setText(busName(b),dontSendNotification);addAndMakeVisible(busLabels[b]);} mode.addItem("Manual",1); mode.addItem("Assisted",2); mode.addItem("Autonomous",3);mode.addItem("Hybrid",4); mode.setSelectedId(1); addAndMakeVisible(mode); modeLabel.setText("Mode",dontSendNotification); addAndMakeVisible(modeLabel);addAndMakeVisible(loadEffect);addAndMakeVisible(bypassEffect);bypassEffect.setClickingTogglesState(true);bypassEffect.onClick=[this]{e.pluginBypass=bypassEffect.getToggleState();};loadEffect.onClick=[this]{workspaces.select(13);resized();rackPanel.openBrowserForMaster();};for(auto* b:{&setup,&open,&play,&stop,&rec,&end})addAndMakeVisible(b);setup.onClick=[this]{if(deviceDialog!=nullptr){deviceDialog->toFront(true);return;}if(!e.canChangeLatencyMode()){AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Audio device","Disarm the Broadcast output and stop playback and recording before changing the audio device.");return;}deviceMonitor.beginConfiguration();e.startAudio(); DialogWindow::LaunchOptions o;o.content.setOwned(new DeviceConnectPanel(e));o.dialogTitle="Audio device connection";o.dialogBackgroundColour=pulse::look::c(0xff202832);deviceDialog=o.launchAsync();};open.onClick=[this]{chooser=std::make_unique<FileChooser>("Open audio",File{},"*.wav;*.aiff;*.flac;*.mp3");chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[this](const FileChooser& f){if(f.getResult().existsAsFile() && e.load(f.getResult())){arrangement.openFile(f.getResult());}});};play.onClick=[this]{if(e.transport.getLengthInSeconds()>0){if(e.transport.hasStreamFinished())e.transport.setPosition(0);e.transport.start();repeatStarted=true;}};stop.onClick=[this]{repeatStarted=false;e.transport.stop();e.transport.setPosition(0);};rec.onClick=[this]{chooser=std::make_unique<FileChooser>("Record stereo WAV",File::getSpecialLocation(File::userDocumentsDirectory).getNonexistentChildFile("Pulse recording",".wav"),"*.wav");chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[this](const FileChooser& f){auto file=f.getResult();if(file!=File{} && !file.withFileExtension("wav").existsAsFile())e.record(file.withFileExtension("wav"));});};end.onClick=[this]{e.stopRecord();e.multitrack.stop();e.trackRecorder.stop();};master.setRange(-60,0,0.1);master.setSkewFactorFromMidPoint(-12);master.setTextValueSuffix(" dB");master.setValue(Decibels::gainToDecibels(0.5f));master.onValueChange=[this]{e.master=Decibels::decibelsToGain((float)master.getValue(),-60.f);};addAndMakeVisible(master);view.setViewedComponent(&bank,false);addAndMakeVisible(view);rebuildStrips();mixerPage.attach(view);for(int b=0;b<=B;++b){auto* s=outputStrips.add(new ConsoleOutputStrip(e,b==B?-1:b,b==B?master:busSliders[b]));s->setStyle(stripStyle);s->setSections(mainSections.io,mainSections.inserts,mainSections.sends,mainSections.faders,mainSections.meters);applyInsertBlock(s->inserts);if(b==B)mixerPage.addAndMakeVisible(s);else bank.addAndMakeVisible(s);s->onFX=[this,b]{workspaces.select(2);rackButton.setToggleState(true,dontSendNotification);rackPanel.selectRack(e.channelCount()+b);resized();};s->onRename=[this,b]{if(b<B){busChoice.setSelectedId(b+1,dontSendNotification);if(renameBus.onClick)renameBus.onClick();}};}for(auto* b:{&inputsBank,&busesBank,&allBank,&inspectorToggle,&channelAdd,&dcaButton,&narrowStrips})addAndMakeVisible(b);inputsBank.onClick=[this]{mixerBank=0;view.setViewPosition(0,0);resized();};busesBank.onClick=[this]{mixerBank=1;view.setViewPosition(0,0);resized();};allBank.onClick=[this]{mixerBank=2;view.setViewPosition(0,0);resized();};inspectorToggle.onClick=[this]{inspectorShown=!inspectorShown;resized();};channelAdd.onClick=[this]{if(addTrack.onClick)addTrack.onClick();};dcaButton.onClick=[this]{if(trackTools.onClick)trackTools.onClick();};narrowStrips.setClickingTogglesState(true);narrowStrips.setTooltip("Narrow channel strips: fit more channels on screen");narrowStrips.onClick=[this]{if(narrowStrips.getToggleState())details.setToggleState(false,dontSendNotification);resized();};headerBar.bind(title,subtitle,deviceMetrics,transportTime,{&setup,&open,&play,&stop,&rec,&end});headerBar.onWorkspace=[this](int w){workspaces.select(w);rackButton.setToggleState(false,dontSendNotification);resized();};headerBar.onReset=[this]{e.transport.setPosition(0);};headerBar.onTempo=[this](int n){e.projectBpm=n;};headerBar.onMeter=[this](int n){e.projectBeats=n;};headerBar.onLoop=[this](bool on){repeatPlayback=on;};headerBar.onClick=[this](bool on){e.playbackClick=on;};headerBar.onExportRc2=[this]{rc2Dialog(false);};headerBar.onConvertRc2=[this]{rc2Dialog(true);};headerBar.onSave=[this]{projectDialog(true);};headerBar.onLoad=[this]{projectDialog(false);};headerBar.onBypassToggle=[this]{bypassEffect.setToggleState(!bypassEffect.getToggleState(),dontSendNotification);if(bypassEffect.onClick)bypassEffect.onClick();};headerBar.isMasterBypassed=[this]{return bypassEffect.getToggleState();};headerBar.onMasterFX=[this]{workspaces.select(13);resized();rackPanel.openBrowserForMaster();};navigationRail.bind(tabs,{&saveProject,&loadProject,&loadEffect,&bypassEffect});wireRailControls();headerBar.onSidebarToggle=[this]{setSidebarMode((sidebarMode+1)%3);};headerBar.onMonitorToggle=[this]{cycleMonitor();};headerBar.onFilesToggle=[this]{toggleAssetBrowser();};addAndMakeVisible(instrumentEditor);instrumentEditor.onClick=[this]{timelineButton.triggerClick();};addAndMakeVisible(instrumentInfo);instrumentInfo.setText("MIDI / AUTOMATION · VSTi bounce\nSelect or add a timeline track, open MIDI / Automation, edit notes and render an instrument to audio.",dontSendNotification);instrumentInfo.setJustificationType(Justification::topLeft);PulseTheme::style(instrumentInfo,12);monitor.onToggle=[this]{setMonitorMode(monitorMode==0?1:0);};setWantsKeyboardFocus(true);addKeyListener(this);statusBar.bind(status,routeStatus);
  // Audio Devices and External Audio live under Settings: tabs in the Settings header, and the
  // status bar's engine/device text opens Settings > Audio devices.
  statusBar.onOpenAudio=[this]{workspaces.select(Workspace::AudioDevices);resized();};headerBar.onEngine=[this]{statusBar.onOpenAudio();};headerBar.statusLine=[this]{return status.getText()+(routeStatus.getText().isNotEmpty()?"\n"+routeStatus.getText():String());};dashboard.setOpenAudio(statusBar.onOpenAudio);dashboard.setLocate([this](double at){if(e.transport.getLengthInSeconds()>0)e.transport.setPosition(jlimit(0.0,e.transport.getLengthInSeconds(),at));});matrix.setOpenAudio(statusBar.onOpenAudio);
  settingsTabs.onSelect=[this](int w){workspaces.select(w);resized();};addChildComponent(settingsTabs);
  settingsNav.onSelect=[this](int c){openSettings(c);};settingsNav.onClose=[this]{closeSettings();};settingsNav.onDetach=[this]{if(settingsDetached)dockSettings(true);else detachSettings();};addChildComponent(settingsNav);headerBar.onSectionsMenu=[this](Component& a){showSectionsActions(a);};headerBar.onSettings=[this]{toggleSettings();};headerBar.onSections=[this](Component& a){showSections(a);};loadSectionPrefs();
  for(auto* c:std::array<Component*,10>{&inputConfig,&outputConfig,&approvedIo,&approvedRouting,&midiPage,&pluginSettings,&recordingSettings,&performancePage,&shortcutsPage,&settingsNav})addChildComponent(c);
  for(auto* bar:{&approvedIo.bar,&approvedRouting.bar}){bar->onConfigure=[this]{openSettings((int)pulse::settings::Category::AudioDevices);};bar->onInputOutput=[this]{openSettings((int)pulse::settings::Category::InputConfig);};
   bar->beforeRestart=[this]{deviceMonitor.beginConfiguration();e.startAudio();};bar->afterRestart=[this]{deviceMonitor.tick(false);resized();};}
  pluginSettings.onOpenManager=[this]{workspaces.select(Workspace::Plugins);resized();};performancePage.onOpenDevices=[this]{openSettings((int)pulse::settings::Category::AudioDevices);};addAndMakeVisible(headerBar);addAndMakeVisible(navigationRail);addAndMakeVisible(statusBar);PulseTheme::style(workspaceInfo,18,true);workspaceDescription.setFont(PulseTheme::font(11.5f));workspaceDescription.setColour(Label::textColourId,PulseTheme::muted);addAndMakeVisible(workspaceDescription);setSize(1360,800);{auto f=stripWidthPreferenceFile();setMixerWidth(watchDevices&&f.existsAsFile()&&f.getSize()<16?jlimit(0,2,f.loadFileAsString().getIntValue()):0,false);}{auto f=sidebarPreferenceFile();setSidebarMode(watchDevices&&f.existsAsFile()&&f.getSize()<16?jlimit(0,2,f.loadFileAsString().getIntValue()):1,false);}{auto f=monitorPreferenceFile();setMonitorMode(watchDevices&&f.existsAsFile()&&f.getSize()<16?jlimit(0,2,f.loadFileAsString().getIntValue()):1,false);}if(watch)enableProductionTracks();startTimerHz(15);}
 StringArray activeInputs(){return e.activeChannelNames(true);}
 void addHardwareInputs(){if(!e.canEditInserts()||deviceMonitor.requiresReview()||deviceDialog!=nullptr){topologyWarning();return;}auto names=activeInputs();std::vector<int> unused;for(int i=0;i<names.size()&&i<pulse::src::hardwareLimit;++i){if(!e.channelEnabled(true,i))continue;bool mapped=false;for(auto& c:e.ch)if(c.source.load()==i||c.rightSource.load()==i){mapped=true;break;}if(!mapped)unused.push_back(i);}if(unused.empty()){AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"Hardware inputs","All enabled inputs already have mixer channels, or no inputs are enabled.");return;}rackPanel.closeEditor();int first=e.channelCount();if(!e.addChannels(unused)){structuralEditFailed("Hardware inputs","Could not allocate input channels.");return;}for(int i=0;i<(int)unused.size();++i){appendStrip(first+i);strips[first+i]->name.setText(names[unused[(size_t)i]],dontSendNotification);}topologyChanged();workspaces.select(2);rackButton.setToggleState(false,dontSendNotification);resized();}

 // P1-AUD-06: a refused structural edit (audio driver not responding) reports why; otherwise the caller's fallback text.
 void structuralEditFailed(const String& title,const String& fallback){AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,title,e.structuralEditError.isNotEmpty()?e.structuralEditError:fallback);}
 void topologyWarning(){AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Stop audio first","Stop playback and recording before adding or deleting channels.");}
 TrackSettings readSettings(Strip& s){TrackSettings t;t.valid=true;t.name=s.name.getText();t.gain=s.c.gain.load();t.pan=s.c.pan.load();t.hp=s.c.hp.load();t.ratio=s.c.ratio.load();t.threshold=s.c.threshold.load();t.source=s.c.source.load();t.right=s.c.rightSource.load();t.bus=s.c.bus.load();t.role=s.c.mixRole.load();t.colour=s.c.customColour.load();t.autoColour=s.c.automaticColour.load();return t;}
 void selectStrip(Strip& s){if(chosenStrip!=nullptr){chosenStrip->selected=false;chosenStrip->repaint();}chosenStrip=&s;s.selected=true;s.repaint();inspector.selectChannel(strips.indexOf(&s));if(isShowing())grabKeyboardFocus();}
 void applySettings(Strip& s,const TrackSettings& t){s.mute.setToggleState(s.c.mute.load(),dontSendNotification);s.c.solo=false;   /* Phase 1 corrective: paste/duplicate keep the strip's mute (new channels start unmuted) */s.solo.setToggleState(false,dontSendNotification);s.c.gain=t.gain;s.gain.setValue(Decibels::gainToDecibels(t.gain,-60.f),dontSendNotification);s.anchor=t.gain;s.c.pan=t.pan;s.pan.setValue(t.pan,dontSendNotification);s.c.hp=t.hp;s.hp.setValue(t.hp,dontSendNotification);s.c.ratio=t.ratio;s.ratio.setValue(t.ratio,dontSendNotification);s.c.threshold=t.threshold;s.c.source=t.source;s.c.rightSource=t.right;s.refreshInputs(activeInputs(),true);s.c.bus=t.bus;s.group.setSelectedId(t.bus+1,dontSendNotification);s.c.mixRole=t.role;s.role.setSelectedId(t.role,dontSendNotification);s.c.customColour=t.colour;s.c.automaticColour=t.autoColour;s.repaint();}
 void pasteSettings(Strip& s){if(!clipboard.valid)return;if(!e.canEditInserts()){topologyWarning();return;}applySettings(s,clipboard);repaint();}
 void duplicateSettings(Strip& s){if(!e.canEditInserts()){topologyWarning();return;}auto t=readSettings(s);rackPanel.closeEditor();
  std::unique_ptr<pulse::InsertRack> rack;
  auto error=pulse::PluginProject::cloneChannel(e,strips.indexOf(&s),rack);
  if(error.isNotEmpty()){structuralEditFailed("Channel not duplicated",error);return;}
  if(!e.addChannels({-1},&rack)){structuralEditFailed("Channel not duplicated","Unable to allocate another channel.");return;}appendStrip(e.channelCount()-1);auto& dest=*strips.getLast();applySettings(dest,t);dest.name.setText(t.name+" Copy",dontSendNotification);selectStrip(dest);topologyChanged();view.setViewPosition(std::max(0,bank.getWidth()-view.getWidth()),0);}
 void confirmDelete(Strip& s){if(!e.canEditInserts()){topologyWarning();return;}Component::SafePointer<Main> self(this);Component::SafePointer<Strip> target(&s);AlertWindow::showOkCancelBox(AlertWindow::WarningIcon,"Delete mixer channel?","Remove "+s.name.getText()+" and its inserts?"+String(productionTracks?" Its Arrangement track goes too (a track with clips stays, as an Arrangement-only track; audio files stay on disk). Undo in the Arrangement brings back the channel settings and track; plugin instances are not restored.":" The action cannot be undone."),"Delete","Cancel",this,ModalCallbackFunction::create([self,target](int ok){if(!ok||!self||!target)return;if(!self->e.canEditInserts()){self->topologyWarning();return;}int index=self->strips.indexOf(target.getComponent());if(index<0)return;self->deleteMixerChannel(index);}));}
 void openTrackMenu(Strip* s=nullptr){
  if(s)selectStrip(*s);
  const bool idle=e.canEditInserts();PopupMenu m;
  if(s){
   m.addItem(1,"Copy channel settings  (Ctrl/Cmd+C)",true);m.addItem(2,"Paste channel settings  (Ctrl/Cmd+V)",idle&&clipboard.valid);m.addItem(3,"Duplicate channel settings  (Ctrl/Cmd+D)",idle);m.addItem(4,"Delete channel  (Del)",idle);{const int at=strips.indexOf(s);m.addItem(13,"Move channel left",idle&&at>0);m.addItem(14,"Move channel right",idle&&at>=0&&at+1<strips.size());}
   m.addSeparator();m.addItem(5,"Rename  (Ctrl/Cmd+R)");m.addItem(6,"Channel processing");m.addItem(7,"Plugin inserts");m.addItem(8,"Arm recording",idle,s->c.recordArm.load());m.addItem(9,"Mute",true,s->c.mute.load());m.addItem(10,"Solo",true,s->c.solo.load());m.addItem(11,"Lock automatic mixing",true,s->lock.getToggleState());m.addItem(12,"Apply AI suggestion",s->apply.isEnabled());
   PopupMenu ins,rights,bus,roles,colors;ins.addItem(1000,"No input",idle,s->c.source.load()<0);rights.addItem(6000,"Mono",idle,s->c.rightSource.load()<0);auto in=activeInputs();for(int i=0;i<in.size()&&i<pulse::src::hardwareLimit;++i){ins.addItem(1001+i,in[i],idle,s->c.source.load()==i);rights.addItem(6001+i,in[i],idle,s->c.rightSource.load()==i);}for(int b=0;b<B;++b)bus.addItem(11000+b,customNames[b],idle,s->c.bus.load()==b);for(int j=0;j<s->role.getNumItems();++j)roles.addItem(11100+j,s->role.getItemText(j),true,s->role.getSelectedId()==j+1);appendTrackColours(colors,s->c,12000);
   {/* Phase 3: Mono / Stereo / Instruments; the separate left / right lists are under Advanced */s->shownChoices=e.inputSourceChoices(s->c.source.load(),s->c.rightSource.load());PopupMenu src;pulse::srcui::addChoices(src,s->shownChoices,pulse::src::sourceMenuBase,s->c.source.load(),s->c.rightSource.load(),idle);
    PopupMenu adv;adv.addSubMenu("Left / mono input",ins,idle);adv.addSubMenu("Right input",rights,idle);src.addSeparator();src.addSubMenu("Advanced (custom pair)",adv,idle);src.addItem(pulse::src::sourceMenuAction,String::fromUTF8("Routing settings\xe2\x80\xa6"));m.addSubMenu("Input",src,true);}
   m.addSubMenu("Route to bus",bus,idle);m.addSubMenu("Channel role",roles);m.addSubMenu("Track colour",colors);m.addSeparator();
  }
  m.addItem(20,"Insert audio channel  (Ctrl/Cmd+T)",idle);m.addItem(21,"Create channels from hardware inputs",idle);m.addItem(22,"DCA / recording setup",idle);m.addItem(23,"Show bus bank");m.addItem(25,"Show input bank");m.addItem(26,"Show all channels and buses");m.addItem(27,details.getToggleState()?"Compact strips":"Show detailed strips");PopupMenu modes;for(int i=1;i<=mode.getNumItems();++i)modes.addItem(30+i,mode.getItemText(i-1),true,mode.getSelectedId()==i);m.addSubMenu("Mixing mode",modes);if(!s){m.addItem(24,"Delete a channel",idle&&!strips.isEmpty());}
  Component::SafePointer<Main> self(this);Component::SafePointer<Strip> target(s);
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(s?static_cast<Component*>(&s->name):static_cast<Component*>(&trackMenu)),[self,target](int id){
   if(!self||!id)return;if(id==20){self->addTrack.onClick();return;}if(id==21){self->addHardwareInputs();return;}if(id==22){self->trackTools.onClick();return;}if(id==23||id==25||id==26){self->workspaces.select(2);self->rackButton.setToggleState(false,dontSendNotification);self->mixerBank=id==23?1:id==25?0:2;self->view.setViewPosition(0,0);self->resized();return;}if(id==27){self->details.setToggleState(!self->details.getToggleState(),dontSendNotification);self->resized();return;}if(id>=31&&id<=34){self->mode.setSelectedId(id-30,sendNotificationSync);return;}if(id==24){self->deleteTrack.onClick();return;}if(!target)return;auto& t=*target;int idx=self->strips.indexOf(target.getComponent());if(idx<0)return;
   if(id==pulse::src::sourceMenuAction){self->openSettings((int)pulse::settings::Category::Routing);return;}if(id>=pulse::src::sourceMenuBase&&id<pulse::src::sourceMenuAction){const int k=id-pulse::src::sourceMenuBase;if(self->e.canEditInserts()&&k<(int)t.shownChoices.size())t.assignSource(t.shownChoices[(size_t)k].left,t.shownChoices[(size_t)k].right);return;}if(id==1)self->clipboard=self->readSettings(t);else if(id==2)self->pasteSettings(t);else if(id==3)self->duplicateSettings(t);else if(id==4)self->confirmDelete(t);else if(id==13||id==14)self->moveMixerChannel(idx,id==13?-1:1);else if(id==5)t.name.showEditor();else if(id==6){self->workspaces.select(2);self->rackButton.setToggleState(false,dontSendNotification);self->details.setToggleState(true,dontSendNotification);self->inspector.selectChannel(idx);self->resized();}else if(id==7){self->workspaces.select(2);self->rackButton.setToggleState(true,dontSendNotification);self->rackPanel.selectChannel(idx);self->resized();}else if(id==8&&self->e.canEditInserts())t.c.recordArm=!t.c.recordArm.load();else if(id==9){t.c.mute=!t.c.mute.load();t.mute.setToggleState(t.c.mute.load(),dontSendNotification);}else if(id==10){t.c.solo=!t.c.solo.load();t.solo.setToggleState(t.c.solo.load(),dontSendNotification);}else if(id==12){if(t.apply.isEnabled()&&t.apply.onClick)t.apply.onClick();}else if(id==11){t.lock.setToggleState(!t.lock.getToggleState(),dontSendNotification);if(t.lock.onClick)t.lock.onClick();}else if(id>=1000&&id<5097&&self->e.canEditInserts()){t.refreshInputs(self->activeInputs(),true);if(t.input.indexOfItemId(id-999)>=0)t.input.setSelectedId(id-999,sendNotificationSync);}else if(id>=6000&&id<10097&&self->e.canEditInserts()){t.refreshInputs(self->activeInputs(),true);if(t.rightInput.indexOfItemId(id-5999)>=0)t.rightInput.setSelectedId(id-5999,sendNotificationSync);}else if(id>=11000&&id<11000+B&&self->e.canEditInserts())t.group.setSelectedId(id-11000+1,sendNotificationSync);else if(id>=11100&&id<11100+t.role.getNumItems())t.role.setSelectedId(id-11100+1,sendNotificationSync);else applyTrackColour(t.c,id,12000);
   if(target)target->repaint();
  });
 }
 void appendStrip(int i){auto* s=strips.add(new Strip(e.ch[i],i));s->displayRack=&e.channelInserts[i];s->refreshInserts();bank.addAndMakeVisible(s);s->onSelect=[this](Strip& t){selectStrip(t);};s->onAiMenu=[this](Strip& t){showAiChannelMenu(pulse::aimix::Target::FOH,strips.indexOf(&t));};s->onContext=[this](Strip& t){openTrackMenu(&t);};s->onFX=[this](Strip& t){selectStrip(t);workspaces.select(2);rackButton.setToggleState(true,dontSendNotification);rackPanel.selectChannel(strips.indexOf(&t));resized();};s->refreshInputs(activeInputs());for(int b=0;b<B;++b)s->group.changeItemText(b+1,customNames[b]);s->canArm=[this]{return e.canEditInserts();};s->routeGuard=[this]{return e.stripRouteGuard();};s->busLabel=[this](int b){return b>=0&&b<B&&customNames[b].isNotEmpty()?customNames[b]:busName(b);};s->instrumentName=[this](int k){auto& slot=e.instrumentSlot(k);return slot.loaded()?slot.name():String();};s->sourceChoices=[this](int l,int r){return e.inputSourceChoices(l,r);};s->onRoutingSettings=[this]{openSettings((int)pulse::settings::Category::Routing);};s->refreshSource();
  s->onInsertOpen=[this](Strip& t,int){if(t.onFX)t.onFX(t);};
  s->onInsertBypass=[this](Strip& t,int k){rackPanel.toggleChannelBypass(strips.indexOf(&t),k);t.refreshInserts();};
  s->onInsertEditor=[this](Strip& t,int k){if(!rackPanel.openChannelEditor(strips.indexOf(&t),k))if(t.onFX)t.onFX(t);};
  s->updateRoute();s->setDetailed(details.getToggleState());s->setStyle(stripStyle);s->setSections(mainSections.io,mainSections.inserts,mainSections.sends,mainSections.faders,mainSections.meters);applyInsertBlock(s->inserts);s->resized();}
 int stripStyle=4;   // Approved UI (design/approved-ui/main-mixer.png) supersedes strip A / C (UI-025). Was 1. PH12-07/08: owner approved Mixer layout 1 (Right drawer) with strip A on 2026-12-12; 0 = previous design
 void setBroadcastProposalForCapture(int strip,int width,int master,bool expanded){broadcastPage.setProposalStyles(strip,width,master,expanded);timerCallback();}
 // PH12 Mixer layout alternatives (0 = approved layout). 1 Right drawer, 2 Inspector left, 3 Analysis rail.
 // All three: one master section (the pinned Master strip is folded into Main Stereo Master), spectrum collapsible,
 // inspector collapsible and resizable, Compact / Standard / Expanded widths, flat toolbar buttons.
 Label analysisNote;juce::Rectangle<int> analysisArea;int mixerLayout=1,inspectorWidth=300,railTab=0;bool spectrumOpen=true;
 struct DragEdge final:Component{std::function<void(int)> onDrag;int start=0;DragEdge(){setMouseCursor(MouseCursor::LeftRightResizeCursor);setTooltip("Drag to resize the inspector");}
  void paint(Graphics& g)override{g.setColour(PulseTheme::border.withAlpha(isMouseOverOrDragging()?.9f:.45f));g.fillRoundedRectangle(getLocalBounds().toFloat().withSizeKeepingCentre(3.f,40.f),1.5f);}
  void mouseDown(const MouseEvent&)override{start=0;}void mouseDrag(const MouseEvent& ev)override{if(onDrag){onDrag(ev.getDistanceFromDragStartX()-start);start=ev.getDistanceFromDragStartX();}}
  void setTooltip(const String&){} } inspectorEdge;
 TextButton widthCompact{"Compact"},widthStandard{"Standard"},widthExpanded{"Expanded"},railInspector{"Inspector"},railAnalysis{"Analysis"},spectrumToggle{"Spectrum"},inspectorTab{"<"};
 // PH12 unified mixer: one channel width for the Main and Broadcast mixers (Compact 84 / Standard 110 / Expanded 140 px),
 // saved as the operator's preference. Layout only: no audio or channel setting changes.
 int stripWidthMode=1,inspectorRailWidth=0;   /* approved UI: Standard (118 px pitch, design/approved-ui/main-mixer.png); was Compact */bool insertsOpen=true;
 // Approved UI Sections (design/approved-ui README amendment): display-only section state, independent for the Main
 // Mixer and the Broadcast console, persisted beside the other layout preferences. Never touches audio state.
 struct MixerSections{bool io=false,inserts=false,sends=false,faders=true,meters=true;
  int mask()const{return (io?1:0)|(inserts?2:0)|(sends?4:0)|(faders?8:0)|(meters?16:0);}
  void setMask(int m){io=m&1;inserts=m&2;sends=m&4;faders=m&8;meters=m&16;}};
 MixerSections mainSections,broadcastSections;int approvedPitchNow=pulse::strip::pitchStandard;
 File sectionsFileOverride;   // tests: never the user's preference file
 File sectionsPreferenceFile()const{return sectionsFileOverride!=File()?sectionsFileOverride:Engine::deviceSettingsFile().getSiblingFile("mixer-sections.state");}
 void loadSectionPrefs(){const auto t=sectionsPreferenceFile().loadFileAsString();
  auto read=[&](const char* key,MixerSections& s){const auto v=t.fromFirstOccurrenceOf(String(key)+"=",false,false).upToFirstOccurrenceOf(" ",false,false).trim();if(v.isNotEmpty()&&v.containsOnly("0123456789")&&v.getIntValue()<32)s.setMask(v.getIntValue());};
  read("main",mainSections);read("broadcast",broadcastSections);
  {const auto v=t.fromFirstOccurrenceOf("status=",false,false).upToFirstOccurrenceOf(" ",false,false).trim();if(v=="0"||v=="1")statusShown=v=="1";}
  {const auto v=t.fromFirstOccurrenceOf("live=",false,false).upToFirstOccurrenceOf(" ",false,false).trim();if(v.isNotEmpty()&&v.containsOnly("0123456789")&&v.getIntValue()<512){liveDcaMask=v.getIntValue()&255;liveBankShown=(v.getIntValue()&256)==0;if(liveBank)for(int d=0;d<Engine::dcaCount;++d)liveBank->setDcaShown(d,(liveDcaMask>>d)&1);}}}
 // Approved UI: the design has no status bar. Engine state, CPU and faults are on the header's engine dot (tooltip;
 // click opens Audio Devices); the bar stays available from Sections > Status bar on every workspace (display only).
 bool statusShown=false;
 // Approved Live Performance (design/approved-ui/live-performance.png): mixer bank below the setlist / now playing /
 // destinations row. The bank is created on first use (it copies the configured bus / master fader ranges). Which DCA
 // strips it shows and whether it is shown are display preferences (saved with the section preferences; never audio).
 std::unique_ptr<LiveBank> liveBank;int liveDcaMask=0x0f;bool liveBankShown=true;pulse::icons::Button liveAnalysis{pulse::icons::Kind::bars,"Analysis",true,18.f};
 void ensureLiveBank(){if(liveBank)return;liveBank=std::make_unique<LiveBank>(e,busSliders,master,outputStrips);liveBank->busLabel=[this](int b){return b>=0&&b<B&&customNames[b].isNotEmpty()?customNames[b]:busName(b);};
  for(int d=0;d<Engine::dcaCount;++d)liveBank->dcaShown[(size_t)d]=(liveDcaMask>>d)&1;addChildComponent(*liveBank);}
 bool persistSections=true;
 void saveSectionPrefs(){if(persistSections&&(watchDevices||sectionsFileOverride!=File()))sectionsPreferenceFile().replaceWithText("main="+String(mainSections.mask())+" broadcast="+String(broadcastSections.mask())+" status="+String(statusShown?1:0)+" live="+String(liveDcaMask|(liveBankShown?0:256)));}
 void sectionsChanged(){saveSectionPrefs();applyStripSections();resized();}
 void applyStripSections(){for(auto* s:strips)s->setSections(mainSections.io,mainSections.inserts,mainSections.sends,mainSections.faders,mainSections.meters);
  for(auto* o:outputStrips)o->setSections(mainSections.io,mainSections.inserts,mainSections.sends,mainSections.faders,mainSections.meters);
  broadcastPage.setSections(broadcastSections.io,broadcastSections.inserts,broadcastSections.sends,broadcastSections.faders,broadcastSections.meters);}
 std::unique_ptr<pulse::ui::SectionsPanel> makeSectionsPanel(){
  using pulse::ui::SectionItem;using pulse::ui::SectionAction;std::vector<SectionItem> items;std::vector<SectionAction> acts;String title;
  const int w=workspaces.index();
  auto flag=[this](const char* label,bool MixerSections::*f,bool broadcast,const char* tip){return SectionItem{label,[this,f,broadcast]{return (broadcast?broadcastSections:mainSections).*f;},[this,f,broadcast](bool v){(broadcast?broadcastSections:mainSections).*f=v;sectionsChanged();},tip};};
  auto browserItem=SectionItem{"Browser",[this]{return browser.isVisible();},[this](bool v){if(browser.isVisible()!=v)toggleAssetBrowser();},"Project file and media browser"};
  if(w==2&&!rackButton.getToggleState()){title="Mixer sections";
   items={flag("Input / Output",&MixerSections::io,false,"Input source and output bus on each strip"),flag("Inserts / FX",&MixerSections::inserts,false,"Insert slots on each strip"),flag("Sends",&MixerSections::sends,false,"Effect send controls on each strip"),
    SectionItem{"Returns",[this]{return mixerBank==2;},[this](bool v){mixerBank=v?2:0;view.setViewPosition(0,0);resized();},"Bus and FX return strips beside the channels"},
    SectionItem{"AI Mix",[this]{return aiMixButton.getToggleState();},[this](bool v){aiMixButton.setToggleState(v,dontSendNotification);resized();},"AI Mix assistant panel (display only; AI Mix stays as configured)"},
    flag("Faders",&MixerSections::faders,false,"Channel faders"),flag("Metering",&MixerSections::meters,false,"Channel meters"),
    SectionItem{"Inspector",[this]{return inspectorShown;},[this](bool v){if(inspectorShown!=v)inspectorToggle.onClick();},"Channel Inspector: EQ, dynamics, inserts and sends"},browserItem};
   acts={{"Compact strips",[this]{widthCompact.onClick();},[this]{return stripWidthMode==0;},"Narrow strips: more channels on screen"},{"Standard strips",[this]{widthStandard.onClick();},[this]{return stripWidthMode==1;},""},{"Expanded strips",[this]{widthExpanded.onClick();},[this]{return stripWidthMode==2;},""},
    {"Buses only",[this]{busesBank.onClick();},[this]{return mixerBank==1;},"Show only bus and FX return strips"},{String::fromUTF8("Add channel\xe2\x80\xa6"),[this]{channelAdd.onClick();},nullptr,""},{String::fromUTF8("Tracks\xe2\x80\xa6"),[this]{trackMenu.onClick();},nullptr,"Track list, colours, groups"},
    {String::fromUTF8("DCA groups\xe2\x80\xa6"),[this]{dcaButton.onClick();},nullptr,""},{"Plug-in racks",[this]{rackButton.setToggleState(true,dontSendNotification);rackButton.onClick();},nullptr,"Insert racks for every channel"}};
   if(timelineMixAvailable)acts.push_back({mixerShowsTimeline?"Hardware mixer":"Timeline mixer",[this]{timelineMixToggle.onClick();},nullptr,"Switch between the hardware console and the timeline mixer"});}
  else if(w==6){title="Broadcast sections";
   items={flag("Input / Output",&MixerSections::io,true,"Broadcast input and output on each strip"),flag("Inserts / FX",&MixerSections::inserts,true,"Broadcast insert slots"),flag("Sends",&MixerSections::sends,true,"Broadcast effect sends"),
    SectionItem{"Returns",[this]{return broadcastPage.returnsShown();},[this](bool v){broadcastPage.setReturnsShown(v);},"Broadcast bus strips beside the channels"}};
   if(broadcastPage.hasAi())items.push_back(SectionItem{"AI Mix",[this]{return broadcastPage.aiShown();},[this](bool v){broadcastPage.setAiShown(v);},"AI Mix assistant panel for Broadcast (display only)"});
   for(auto&& it:std::vector<SectionItem>{flag("Faders",&MixerSections::faders,true,"Broadcast faders"),flag("Metering",&MixerSections::meters,true,"Broadcast meters"),
    SectionItem{"Analysis",[this]{return broadcastPage.analysisShown();},[this](bool v){broadcastPage.setAnalysisShown(v);},"Outputs, Control Room, processing, signal flow and diagnostics (loudness and true peak are in the Program Master's More)"},browserItem})items.push_back(it);
   for(auto& a:broadcastPage.sectionActions())acts.push_back(a);}
  else if(w==7){title="Arrangement sections";
   items={SectionItem{"Mixer",[this]{return !arrangementMixerHidden;},[this](bool v){arrangementMixerHidden=!v;resized();},"Integrated mixer under the timeline"},
    SectionItem{"Master",[this]{return arrangementMasterShown;},[this](bool v){arrangementMasterShown=v;resized();},"Pinned Master strip beside the arrangement mixer (the Main Master is always on the Mixer)"},
    SectionItem{"Inspector",[this]{return inspectorShown;},[this](bool v){inspectorShown=v;resized();},"Channel Inspector"},browserItem};
   acts={{"Timeline editor",[this]{timelineButton.triggerClick();},nullptr,"Add and edit audio clips and MIDI parts"},{showAlignedStems?"Timeline tracks":"Stem playback",[this]{arrangementToggle.onClick();},nullptr,"Switch between timeline tracks and aligned stem playback"},
    {"Record inputs",[this]{recordInputs.triggerClick();},nullptr,"Start input capture (armed inputs)"},{"Stop inputs",[this]{stopInputs.triggerClick();},nullptr,"Stop input capture"}};
   if(timelineMixAvailable)acts.push_back({arrangementShowsTimeline?"Hardware mixer":"Timeline mixer",[this]{timelineMixToggle.onClick();},nullptr,"Switch the arrangement mixer between hardware channels and timeline tracks"});
   for(auto& a:timelineArrangement.sectionActions())acts.push_back(a);}
  else if(stripStyle==4&&(w==3||(w==11&&(settingsCategory==(int)pulse::settings::Category::InputConfig||settingsCategory==(int)pulse::settings::Category::OutputConfig)))){title=w==3?"Routing sections":"Input / Output sections";items={browserItem};
   if(w==3){acts.push_back({"Channel routing",[this]{routingLegacyTab=-1;if(matrix.currentTab()==4)matrix.showTab(0);resized();},[this]{return approvedRoutingShown();},"Source, format, bus and output of every channel; Main and Broadcast outputs"});
    const char* tabs[]={"Routing matrix","Input patch","Output patch","Buses & flow"};const char* tips[]={"Full routing matrix and output summary","Input patch for every channel","Output patch: Main, Broadcast, aux and monitor outputs","Bus outputs, bus direct outputs and signal flow"};
    for(int t=0;t<4;++t)acts.push_back({tabs[t],[this,t]{routingLegacyTab=t;matrix.showTab(t);resized();},[this,t]{return !approvedRoutingShown()&&matrix.currentTab()==t;},tips[t]});
    acts.push_back({"Monitor mixes",[this]{openSettings((int)pulse::settings::Category::MonitorMixes);},nullptr,"Musician monitor (IEM) mixes and their outputs"});}
   else{acts.push_back({String::fromUTF8("Driver channels (inputs)\xe2\x80\xa6"),[this]{inputConfig.openDriverChannels(&headerBar.sectionsButtonForTest());},nullptr,"Enable or disable input channels in the driver itself (reopens the device; asks nothing while audio is in use)"});
    acts.push_back({String::fromUTF8("Driver channels (outputs)\xe2\x80\xa6"),[this]{outputConfig.openDriverChannels(&headerBar.sectionsButtonForTest());},nullptr,"Enable or disable output channels in the driver itself"});}}
  else if(w==1&&stripStyle==4){title="Live sections";
   items={SectionItem{"Mixer bank",[this]{return liveBankShown;},[this](bool v){liveBankShown=v;saveSectionPrefs();resized();},"Bus, DCA and Master strips under the setlist"},browserItem};
   for(int d=0;d<Engine::dcaCount;++d)items.push_back(SectionItem{String("DCA ")+pulse::live::dcaLabel(d),[this,d]{return ((liveDcaMask>>d)&1)!=0;},[this,d](bool v){if(setlist.onDcaShown)setlist.onDcaShown(d,v);setlist.refresh();},"Show this DCA strip in the mixer bank (display only)"});
   acts={{String::fromUTF8("Setlist Manager\xe2\x80\xa6"),[this]{workspaces.select(9);resized();},nullptr,"Build the running order, keys, tempos and section markers"},{"Scenes & recall",[this]{workspaces.select(10);resized();},nullptr,"Scenes and snapshot recall"},
    {"Full mixer",[this]{if(setlist.onMixer)setlist.onMixer();},nullptr,"Main Mixer with every channel"},{"Routing",[this]{workspaces.select(3);resized();},nullptr,"FOH, Broadcast and monitor outputs"},{"Open arrangement",[this]{workspaces.select(7);resized();},nullptr,"Arrangement of the loaded song"}};}
  else if(w==13||(w==2&&rackButton.getToggleState())){title="Plugin Manager sections";items={browserItem};for(auto& a:rackPanel.sectionActions())acts.push_back(a);}
  else{title=String(WorkspaceManager::isSettingsSection(w)?"Settings":WorkspaceManager::names[w])+" sections";
   items={browserItem,SectionItem{"Monitor panel",[this]{return monitorMode!=2;},[this](bool v){if((monitorMode!=2)!=v&&headerBar.onMonitorToggle)headerBar.onMonitorToggle();},"Output monitor beside the page"}};}
  acts.push_back(SectionAction{"Status bar",[this]{statusShown=!statusShown;saveSectionPrefs();resized();},[this]{return statusShown;},"Engine, CPU, peak, write errors and routing summary at the bottom of the window"});
  acts.push_back(SectionAction{"Navigation labels",[this]{setSidebarMode(sidebarMode==0?1:0);},[this]{return sidebarMode==0;},"Show the navigation with labels and collapsible categories"});
  return std::make_unique<pulse::ui::SectionsPanel>(title,std::move(items),std::move(acts),w==2&&!rackButton.getToggleState());}   // Main Mixer: Figma 4:1074, no View options row
 void showSections(Component& anchor){pulse::ui::SectionsPanel::show(anchor,makeSectionsPanel());}
 // Right-click on Sections: the Main Mixer view actions (its Figma menu has no View options row); elsewhere the panel, as a click.
 void showSectionsActions(Component& anchor){auto p=makeSectionsPanel();if(p->actionsMenuOnly)pulse::ui::SectionsPanel::showActionsMenu(anchor,p->actionsForMenu());else pulse::ui::SectionsPanel::show(anchor,std::move(p));}
 void setMixerWidth(int w,bool persist=true){stripWidthMode=jlimit(0,2,w);narrowStrips.setToggleState(false,dontSendNotification);details.setToggleState(false,dontSendNotification);for(auto* s:strips)s->setDetailed(false);
  broadcastPage.setStripWidth(stripWidthMode);
  if(persist&&watchDevices){auto f=stripWidthPreferenceFile();if(f.getParentDirectory().createDirectory().wasOk())f.replaceWithText(String(stripWidthMode));}
  resized();}
 void setInsertsOpen(bool open){insertsOpen=open;for(auto* s:strips){s->inserts.open=open;s->inserts.repaint();s->resized();}for(auto* o:outputStrips){o->inserts.open=open;o->inserts.repaint();o->resized();}broadcastPage.setInsertsOpen(open);resized();}
 void applyInsertBlock(pulse::strip::InsertList& l){l.fixedRows=pulse::strip::insertRows;l.open=insertsOpen;l.onToggleAll=[this](bool o){setInsertsOpen(o);};}
 void spectrumForCapture(){masterSpectrum.setDeviceRate(48000);masterSpectrum.setLevelsForCapture([](float x){return .25f+.5f*std::exp(-std::pow((x-.12f)/.09f,2.f))+.3f*std::exp(-std::pow((x-.45f)/.12f,2.f))+.15f*std::exp(-std::pow((x-.85f)/.08f,2.f))-.15f*x;});}
 // variant 1 of each layout: layout 1 inspector collapsed, layout 2 compact strips, layout 3 Analysis tab.
 void mixerVariantForCapture(int l,int v){inspectorShown=true;railTab=0;spectrumOpen=true;spectrumToggle.setToggleState(true,dontSendNotification);setMixerWidth(1);
  if(v==1){if(l==1)inspectorShown=false;if(l==2)setMixerWidth(0);if(l==3)railTab=1;}resized();timerCallback();spectrumForCapture();resized();}
 void setMixerLayoutForCapture(int l){mixerLayout=l;setStripStyleForCapture(l==0?0:l);}
 void sizeInspector(){const int w=std::max(1,inspectorScroll.getWidth()-12);if(inspector.getWidth()!=w)inspector.setSize(w,std::max(1,inspector.getHeight()));inspector.setSize(w,std::max(inspector.layout(false),inspectorScroll.getHeight()));}
 void connectMixerLayouts(){
  inspector.onLayout=[this]{sizeInspector();};inspector.onAutomation=[this]{timelineButton.triggerClick();};
  broadcastPage.onInsertsToggle=[this](bool o){setInsertsOpen(o);};
  for(auto* b:{&widthCompact,&widthStandard,&widthExpanded,&railInspector,&railAnalysis,&spectrumToggle,&inspectorTab}){mixerPage.addChildComponent(*b);b->getProperties().set("pulseFlat",true);}
  addChildComponent(widthCompact);addChildComponent(widthStandard);addChildComponent(widthExpanded);
  widthCompact.onClick=[this]{setMixerWidth(0);};widthStandard.onClick=[this]{setMixerWidth(1);};widthExpanded.onClick=[this]{setMixerWidth(2);};
  widthCompact.setTooltip("Compact strips (84 px, default): the most channels on screen. Applies to the Main and Broadcast mixers.");widthStandard.setTooltip("Standard strips (110 px), Main and Broadcast");widthExpanded.setTooltip("Expanded strips (140 px): full names and insert names, Main and Broadcast. Detailed controls are in the Channel Inspector.");
  inspector.onChooseChannel=[this](int i){if(isPositiveAndBelow(i,strips.size()))selectStrip(*strips[i]);};addChildComponent(inspectorEdge);inspectorEdge.onDrag=[this](int dx){inspectorWidth=jlimit(260,460,inspectorWidth+(mixerLayout==2?dx:-dx));resized();};
  addChildComponent(railInspector);addChildComponent(railAnalysis);addChildComponent(inspectorTab);addChildComponent(analysisNote);PulseTheme::style(analysisNote,12,false,PulseTheme::muted);analysisNote.setJustificationType(Justification::topLeft);
  railInspector.onClick=[this]{railTab=0;inspectorShown=true;resized();};railAnalysis.onClick=[this]{railTab=1;inspectorShown=true;resized();};
  inspectorTab.onClick=[this]{inspectorShown=!inspectorShown;resized();};inspectorTab.setTooltip("Show or hide the channel inspector");
  spectrumToggle.setClickingTogglesState(true);spectrumToggle.setToggleState(true,dontSendNotification);spectrumToggle.onClick=[this]{spectrumOpen=spectrumToggle.getToggleState();resized();};spectrumToggle.setTooltip("Show or hide the output spectrum");}
 void setStripStyleForCapture(int st){stripStyle=st;for(auto* s:strips){s->setStyle(st);applyInsertBlock(s->inserts);}for(auto* o:outputStrips){o->setStyle(st);applyInsertBlock(o->inserts);o->resized();}resized();timerCallback();}
 void rebuildStrips(){strips.clear();for(int i=0;i<e.channelCount();++i)appendStrip(i);}
 void topologyChanged(){scenes.invalidate();inspector.refresh();rackPanel.refresh();resized();repaint();productionTopologyChanged();}
 // ---- Phase 4A unified production tracks (ProductionTracks.h, docs/PHASE4A_TRACKS.md) ----
 // Every Main channel has exactly one Arrangement track, linked by the channel's uid. Channel edits (add, delete,
 // duplicate, move, rename, colour) update the arrangement here; Arrangement edits of a linked track reach the channel
 // through timelineArrangement.production. Adding, deleting and moving are undo steps in the arrangement history;
 // undo / redo brings the channel back (from channelStash) or removes it again. The live app turns this on at start;
 // the regression harness turns it on only in the Phase 4A groups, so the earlier groups run exactly as before.
 bool productionTracks=false,productionBusy=false,productionPending=false;int productionCheck=0;std::size_t projectLoads=0;
 std::set<std::uint32_t> knownChannels,linkedKnown;
 struct StashedChannel{std::unique_ptr<pulse::InsertRack> rack;TrackSettings settings;std::unique_ptr<XmlElement> mix;};
 std::map<std::uint32_t,StashedChannel> channelStash;std::deque<std::uint32_t> stashOrder;
 static constexpr std::size_t stashLimit=256;
 String trackReport;   // last sync or migration summary (shown after a project load, kept for tests)
 void enableProductionTracks(){
  if(productionTracks)return;productionTracks=true;productionPending=true;
  auto& p=timelineArrangement.production;
  p.setMix=[this](std::uint32_t uid,const pulse::TimelineTrackMix& m){return setChannelMix(uid,m);};
  p.setArm=[this](std::uint32_t uid,bool on){return setChannelArm(uid,on);};
  p.rename=[this](std::uint32_t uid,const String& name){const int c=e.channelIndexOf(uid);if(c<0||c>=strips.size())return false;strips[c]->name.setText(name,sendNotificationSync);strips[c]->repaint();syncTracks();return true;};
  p.changed=[this]{for(auto* s:strips)s->repaint();syncTracks();};
  p.insert=[this](int at,int voice,const String& name){return insertProductionTrack(at,voice,name);};
  p.duplicate=[this](int track){return duplicateProductionTrack(track);};
  p.createChannel=[this](int track){return createChannelForTrack(track);};
  p.remove=[this](int track){return deleteProductionTrack(track);};
  p.move=[this](int track,int delta){return moveProductionTrack(track,delta);};
  p.select=[this](std::uint32_t uid){const int c=e.channelIndexOf(uid);if(c>=0&&c<strips.size()&&chosenStrip!=strips[c]){if(chosenStrip!=nullptr){chosenStrip->selected=false;chosenStrip->repaint();}chosenStrip=strips[c];strips[c]->selected=true;strips[c]->repaint();inspector.selectChannel(c);}};
  e.onTimelineChanged=[this]{productionTimelineChanged();};
 }
 bool productionReady(){return productionTracks&&!productionBusy&&e.canEditInserts()&&!e.clipLoop&&!(!e.timeline&&e.stemFiles.size()>0)&&strips.size()==e.channelCount();}
 int instrumentChannelOf(int k)const{for(int i=0;i<e.channelCount();++i)if(e.ch[i].source.load()==pulse::LiveInstrument::inputFor(k))return i;return -1;}
 std::vector<pulse::ptrack::ChannelInfo> productionChannels(){
  e.ensureUids();std::vector<pulse::ptrack::ChannelInfo> out;out.reserve((size_t)e.channelCount());
  for(int i=0;i<e.channelCount();++i){auto& c=e.ch[i];pulse::ptrack::ChannelInfo k;k.uid=c.uid;
   k.name=i<strips.size()&&strips[i]->name.getText().trim().isNotEmpty()?strips[i]->name.getText().trim().substring(0,64):"Channel "+String(i+1);
   k.colour=getChannelColour(c).getARGB();
   for(int s=0;s<pulse::instrumentSlots;++s)if(c.source.load()==pulse::LiveInstrument::inputFor(s)){k.instrumentSlot=s;break;}
   out.push_back(std::move(k));}
  return out;}
 void noteChannels(){knownChannels.clear();for(auto& c:e.ch)knownChannels.insert(c.uid);}
 void noteLinks(){linkedKnown=e.timeline?pulse::ptrack::linkedUids(e.timeline->session()):std::set<std::uint32_t>{};}
 // Applies an arrangement the production code built; `before` (with a label) makes it one undo step.
 bool commitProduction(pulse::TimelineSession next,const String& label,pulse::TimelineSession* before){
  String error;{const ScopedValueSetter<bool> busy(productionBusy,true);error=e.setTimeline(std::move(next),e.transport.getCurrentPosition());}
  if(error.isNotEmpty()){trackReport="Arrangement tracks not updated: "+error;return false;}
  if(before&&label.isNotEmpty())e.editHistory.push(label,std::move(*before));
  noteChannels();noteLinks();timelineArrangement.refresh(true);arrangementMix.refresh();return true;}
 // Full reconcile with the Mixer (ProductionTracks.h). `label` makes the change an undo step (channel added / deleted).
 pulse::ptrack::Report syncTracks(const String& label={}){
  pulse::ptrack::Report r;if(!productionTracks||productionBusy)return r;
  if(!productionReady()){productionPending=true;return r;}
  productionPending=false;auto next=e.timelineSession();auto before=next;
  r=pulse::ptrack::reconcile(productionChannels(),next);
  if(r.notes.size())trackReport=r.notes.joinIntoString("\n");
  if(r.changed()){if(!commitProduction(std::move(next),label,label.isNotEmpty()?&before:nullptr))productionPending=false;}
  else{noteChannels();noteLinks();}
  return r;}
 void productionTopologyChanged(){
  if(!productionTracks||productionBusy)return;e.ensureUids();std::set<std::uint32_t> now;for(auto& c:e.ch)now.insert(c.uid);
  bool added=false,removed=false;for(auto id:now)added|=!knownChannels.count(id);for(auto id:knownChannels)removed|=!now.count(id);
  syncTracks(added&&!removed?"Add channel":removed&&!added?"Delete channel":added?"Mixer channels":String());}
 // Cheap periodic check (UI timer): a linked name or colour that no longer matches its channel, or a channel without
 // a track, starts a sync. Nothing is copied unless something differs.
 bool productionStale(){
  if(!e.timeline)return e.channelCount()>0&&e.stemFiles.isEmpty();
  const auto& tracks=e.timeline->session().tracks;int linked=0;
  for(const auto& t:tracks){if(!t.linked())continue;++linked;const int c=e.channelIndexOf(t.channelUid);if(c<0||c>=strips.size())return true;
   if(t.colour!=getChannelColour(e.ch[c]).getARGB())return true;const auto name=strips[c]->name.getText().trim();if(name.isNotEmpty()&&t.name!=name.substring(0,64))return true;}
  return linked!=e.channelCount();}
 void productionTick(){if(!productionTracks||productionBusy)return;if(++productionCheck<8&&!productionPending)return;productionCheck=0;if(productionPending||productionStale())syncTracks();}
 // Phase 4A: Main channel uids are saved on each Channel node too, so a project without a Broadcast inventory (an
 // unmanaged earlier one, saved again) keeps its links. With an inventory both carry the same values.
 void restoreChannelUids(const XmlElement& root){
  if(!root.hasAttribute("bcSyncMode")){int k=0;
   for(auto* x:root.getChildWithTagNameIterator("Channel")){if(k>=e.channelCount())break;auto& c=e.ch[k++];const auto id=(std::uint32_t)std::max(0,x->getIntAttribute("uid",0));
    if(!id||id==c.uid)continue;const auto old=c.uid;c.uid=id;std::replace(e.broadcastOrder.begin(),e.broadcastOrder.end(),old,id);}}
  std::set<std::uint32_t> seen;for(auto& t:e.independentBroadcast)seen.insert(t.uid);for(auto& c:e.ch)if(c.uid>=e.nextBroadcastUid)e.nextBroadcastUid=c.uid+1;
  for(auto& t:e.independentBroadcast)if(t.uid>=e.nextBroadcastUid)e.nextBroadcastUid=t.uid+1;
  for(auto& c:e.ch)if(!c.uid||!seen.insert(c.uid).second){c.uid=e.issueUid();seen.insert(c.uid);}   // a damaged file: never two channels with one id
 }
 void stashChannel(int c){
  if(c<0||c>=strips.size()||c>=e.channelCount())return;const auto uid=e.ch[c].uid;if(!uid)return;
  StashedChannel s;s.settings=readSettings(*strips[c]);s.mix=std::make_unique<XmlElement>("Channel");writeChannelXml(*s.mix,strips[c]);
  channelStash[uid]=std::move(s);stashOrder.erase(std::remove(stashOrder.begin(),stashOrder.end(),uid),stashOrder.end());stashOrder.push_back(uid);
  while(stashOrder.size()>stashLimit){channelStash.erase(stashOrder.front());stashOrder.pop_front();}}
 // Deletes Main channel c (stashed first, so undo can bring it back). No sync: the caller decides the arrangement.
 bool deleteChannelNow(int c){
  if(c<0||c>=e.channelCount()||strips.size()!=e.channelCount()||!e.canEditInserts())return false;
  stashChannel(c);const auto uid=e.ch[c].uid;rackPanel.closeEditor();if(chosenStrip==strips[c])chosenStrip=nullptr;strips.remove(c,true);
  if(!e.removeChannel(c,uid?&channelStash.at(uid).rack:nullptr)){rebuildStrips();return false;}return true;}
 // Mixer delete paths (strip menu, Delete key, the delete-channel list): the channel goes; its track is removed when
 // empty, or kept as an Arrangement-only track with its clips; one undo step.
 void deleteMixerChannel(int index){
  if(!e.canEditInserts()){topologyWarning();return;}
  if(!deleteChannelNow(index)){if(strips.size()!=e.channelCount())rebuildStrips();structuralEditFailed("Channel not deleted","The channel could not be deleted.");}
  topologyChanged();}
 // Brings back a deleted channel (undo / redo) with its uid, settings, inputs, name and colour.
 bool restoreChannel(std::uint32_t uid){
  const auto it=channelStash.find(uid);if(it==channelStash.end()||e.channelIndexOf(uid)>=0||!e.addChannels({-1},&it->second.rack))return false;
  const int n=e.channelCount()-1;auto& c=e.ch[n];const auto fresh=c.uid;c.uid=uid;std::replace(e.broadcastOrder.begin(),e.broadcastOrder.end(),fresh,uid);
  appendStrip(n);auto& s=*strips.getLast();applySettings(s,it->second.settings);if(it->second.mix)applyChannelMix(*it->second.mix,&s);
  // A retained or manually unlinked Broadcast row already represents this uid.
  for(const auto& row:e.independentBroadcast)if(row.originUid==uid&&!row.broadcastRetiring.load()){
   c.broadcastPresent=false;c.broadcastSynced=false;c.broadcastSolo=false;c.broadcastExcluded=true;e.orderErase(uid);break;}
  s.name.setText(it->second.settings.name,dontSendNotification);c.recordArm=false;s.arm.setToggleState(false,dontSendNotification);   // never comes back armed
  return true;}
 // Puts the Main channels in `order` (order[p] = current index) and the strips with them.
 bool applyChannelOrder(const std::vector<int>& order){
  if(!e.reorderChannels(order))return false;
  for(int p=0;p<e.channelCount()&&p<strips.size();++p)for(int q=p;q<strips.size();++q)if(&strips[q]->c==&e.ch[p]){if(q!=p)strips.move(q,p);break;}
  resized();return true;}
 // The Mixer follows the arrangement's order of linked tracks (after undo / redo or an editor reorder).
 bool followArrangementOrder(const pulse::TimelineSession& s){
  std::vector<std::uint32_t> wanted;for(auto& t:s.tracks)if(t.linked()&&e.channelIndexOf(t.channelUid)>=0)wanted.push_back(t.channelUid);
  std::set<std::uint32_t> linked(wanted.begin(),wanted.end());if(linked.size()!=wanted.size())return false;   // a duplicate claim: reconcile reports it
  std::vector<int> order((size_t)e.channelCount());std::size_t k=0;bool same=true;
  for(int i=0;i<e.channelCount();++i){if(linked.count(e.ch[i].uid)){order[(size_t)i]=e.channelIndexOf(wanted[k++]);}else order[(size_t)i]=i;same&=order[(size_t)i]==i;}
  return !same&&applyChannelOrder(order);}
 void productionTimelineChanged(){
  if(!productionTracks||productionBusy||!e.timeline)return;   // opening stems clears the arrangement: channels stay
  bool topology=false;
  {const ScopedValueSetter<bool> busy(productionBusy,true);const auto& s=e.timeline->session();const auto links=pulse::ptrack::linkedUids(s);
   if(e.timelineFromHistory){
    for(auto uid:linkedKnown)if(!links.count(uid)){const int c=e.channelIndexOf(uid);if(c>=0&&deleteChannelNow(c))topology=true;}   // redo of a delete, undo of an add
    for(auto uid:links)if(e.channelIndexOf(uid)<0&&restoreChannel(uid))topology=true;}                                               // undo of a delete
   if(followArrangementOrder(e.timeline->session()))topology=true;
   if(topology)topologyChanged();}
  syncTracks();noteChannels();noteLinks();}
 bool setChannelMix(std::uint32_t uid,const pulse::TimelineTrackMix& m){
  const int c=e.channelIndexOf(uid);if(c<0||c>=strips.size())return false;auto& s=*strips[c];
  // The same controls the operator uses on the strip, so automix holds, anchors and meters behave as for a fader move.
  if(std::abs(s.c.gain.load()-m.gain)>1e-6f)s.gain.setValue(Decibels::gainToDecibels(jlimit(0.f,4.f,m.gain),-60.f),sendNotificationSync);
  if(std::abs(s.c.pan.load()-m.pan)>1e-6f)s.pan.setValue(jlimit(-1.f,1.f,m.pan),sendNotificationSync);
  if(s.c.mute.load()!=m.mute){s.c.mute=m.mute;s.mute.setToggleState(m.mute,dontSendNotification);}
  if(s.c.solo.load()!=m.solo){s.c.solo=m.solo;s.solo.setToggleState(m.solo,dontSendNotification);}
  s.repaint();return true;}
 bool setChannelArm(std::uint32_t uid,bool on){
  const int c=e.channelIndexOf(uid);if(c<0||c>=strips.size()||!e.canEditInserts())return false;   // the strip's own arm guard
  e.ch[c].recordArm=on;strips[c]->arm.setToggleState(on,dontSendNotification);strips[c]->repaint();return true;}
 // Linked tracks before arrangement position `at`: the Mixer position of a channel whose track goes there.
 int mixerPositionFor(const pulse::TimelineSession& s,int at)const{int p=0;for(int i=0;i<at&&i<(int)s.tracks.size();++i)if(s.tracks[(size_t)i].linked()&&e.channelIndexOf(s.tracks[(size_t)i].channelUid)>=0)++p;return p;}
 // New Main channel at Mixer position `position`; voice >= liveInstrumentVoice plays that instrument slot. Returns its uid.
 std::uint32_t newChannelAt(int position,int slot,const String& name,std::unique_ptr<pulse::InsertRack>* rack=nullptr){
  const ScopedValueSetter<bool> busy(productionBusy,true);
  if(!e.addChannels({-1},rack)){structuralEditFailed("Track not added","Unable to allocate another channel.");return 0;}
  const int n=e.channelCount()-1;auto& c=e.ch[n];e.ensureUids();
  if(slot>=0){c.source=pulse::LiveInstrument::inputFor(slot);c.rightSource=pulse::LiveInstrument::inputFor(slot)+1;}
  appendStrip(n);strips.getLast()->name.setText(slot>=0&&e.instrumentSlot(slot).loaded()?"Inst "+String(slot+1)+" "+e.instrumentSlot(slot).name().substring(0,24):name,dontSendNotification);
  if(slot>=0)strips.getLast()->refreshInputs(activeInputs(),true);
  const auto uid=c.uid;position=jlimit(0,n,position);
  if(position!=n){std::vector<int> order;for(int i=0;i<=n;++i)if(i!=n)order.push_back(i);order.insert(order.begin()+position,n);applyChannelOrder(order);}
  topologyChanged();return uid;}
 // Arrangement "Insert audio track" / "Insert MIDI track": a track with its Mixer channel, one undo step.
 // 1 done, 0 failed, -1 not handled (an instrument that already has its channel: a plain MIDI track layers on it).
 int insertProductionTrack(int at,int voice,const String& name){
  if(!productionReady()){topologyWarning();return 0;}
  const int slot=pulse::isInstrumentVoice(voice)?pulse::slotForVoice(voice):-1;
  if(slot>=0&&instrumentChannelOf(slot)>=0)return -1;
  auto before=e.timelineSession();at=jlimit(0,(int)before.tracks.size(),at);
  const auto uid=newChannelAt(mixerPositionFor(before,at),slot,name);if(!uid)return 0;
  auto next=before;pulse::ptrack::reconcile(productionChannels(),next);
  if(const int t=pulse::ptrack::trackOf(next,uid);t>=0){auto track=std::move(next.tracks[(size_t)t]);next.tracks.erase(next.tracks.begin()+t);
   if(slot<0&&voice>=0)track.instrument=voice;   // a built-in synth MIDI track: its notes render into the channel
   next.tracks.insert(next.tracks.begin()+std::min(at,(int)next.tracks.size()),std::move(track));}
  return commitProduction(std::move(next),voice>=0?"Insert MIDI track":"Insert track",&before)?1:0;}
 // Arrangement "Duplicate track" on a linked track: a copy of the channel's settings (plugins are not copied) next to
 // it, and a copy of the track's clips, notes and automation linked to the new channel.
 bool duplicateProductionTrack(int track){
  if(!productionReady()){topologyWarning();return false;}
  auto before=e.timelineSession();if(!isPositiveAndBelow(track,(int)before.tracks.size()))return false;
  const auto source=before.tracks[(size_t)track];const int c=e.channelIndexOf(source.channelUid);if(c<0)return false;
  const auto settings=readSettings(*strips[c]);XmlElement mix("Channel");writeChannelXml(mix,strips[c]);
  rackPanel.closeEditor();std::unique_ptr<pulse::InsertRack> rack;
  auto error=pulse::PluginProject::cloneChannel(e,c,rack);
  if(error.isNotEmpty()){structuralEditFailed("Track not duplicated",error);return false;}
  const auto uid=newChannelAt(c+1,-1,settings.name+" Copy",&rack);if(!uid)return false;
  {const int n=e.channelIndexOf(uid);auto& s=*strips[n];auto copy=settings;
   if(pulse::isInstrumentVoice(source.instrument)){copy.source=-1;copy.right=-1;}   // one channel per instrument (PH12-05): the copy starts with no input
   applySettings(s,copy);applyChannelMix(mix,&s);if(pulse::isInstrumentVoice(source.instrument)){e.ch[n].source=-1;e.ch[n].rightSource=-1;s.refreshInputs(activeInputs(),true);}
   s.name.setText(settings.name.substring(0,59)+" Copy",dontSendNotification);e.ch[n].recordArm=false;s.arm.setToggleState(false,dontSendNotification);}
  auto next=before;auto copy=source;copy.channelUid=uid;copy.inserts=std::make_shared<pulse::InsertRack>();
  if(pulse::isInstrumentVoice(copy.instrument))copy.instrument=pulse::liveInstrumentVoice;   // its notes play nowhere until an instrument is chosen
  next.tracks.insert(next.tracks.begin()+track+1,std::move(copy));pulse::ptrack::reconcile(productionChannels(),next);
  return commitProduction(std::move(next),"Duplicate track",&before);}
 // Arrangement-only track (an earlier project's, or one that lost its channel): give it a Mixer channel. Its own mix
 // moves to the channel, so it sounds the same.
 bool createChannelForTrack(int track){
  if(!productionReady()){topologyWarning();return false;}
  auto before=e.timelineSession();if(!isPositiveAndBelow(track,(int)before.tracks.size())||before.tracks[(size_t)track].linked())return false;
  const auto& t=before.tracks[(size_t)track];
  if(t.inserts)for(const auto& slot:t.inserts->slots)if(slot.plugin){AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Track has effects","Remove the track's effects first, then load them on its Mixer channel.");return false;}
  const int slot=pulse::isInstrumentVoice(t.instrument)?pulse::slotForVoice(t.instrument):-1;
  if(slot>=0&&instrumentChannelOf(slot)>=0){AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"Instrument already on the Mixer","Instrument "+String(slot+1)+" already plays on Mixer channel "+String(instrumentChannelOf(slot)+1)+".");return false;}
  const float gain=t.gain,pan=t.pan;const bool mute=t.mute;const auto name=t.name.isNotEmpty()?t.name:"Track "+String(track+1);
  const auto uid=newChannelAt(mixerPositionFor(before,track),slot,name);if(!uid)return false;
  {const int n=e.channelIndexOf(uid);auto& s=*strips[n];s.gain.setValue(Decibels::gainToDecibels(jlimit(0.f,4.f,gain),-60.f),sendNotificationSync);s.pan.setValue(pan,sendNotificationSync);e.ch[n].mute=mute;s.mute.setToggleState(mute,dontSendNotification);s.name.setText(name.substring(0,64),dontSendNotification);}
  auto next=before;next.tracks[(size_t)track].channelUid=uid;pulse::ptrack::reconcile(productionChannels(),next);
  return commitProduction(std::move(next),"Create Mixer channel",&before);}
 // Arrangement "Delete track" on a linked track: the track and its channel, one undo step. Audio files stay on disk.
 bool deleteProductionTrack(int track){
  if(!productionReady()){topologyWarning();return false;}
  auto before=e.timelineSession();if(!isPositiveAndBelow(track,(int)before.tracks.size()))return false;
  const int c=e.channelIndexOf(before.tracks[(size_t)track].channelUid);if(c<0)return false;
  bool ok;{const ScopedValueSetter<bool> busy(productionBusy,true);ok=deleteChannelNow(c);topologyChanged();}
  if(!ok){structuralEditFailed("Track not deleted","The channel could not be deleted.");return false;}
  auto next=before;next.tracks.erase(next.tracks.begin()+track);pulse::ptrack::reconcile(productionChannels(),next);
  return commitProduction(std::move(next),"Delete track",&before);}
 // Arrangement "Move track up / down": linked tracks move their channels with them; one undo step.
 bool moveProductionTrack(int track,int delta){
  if(!productionReady()){topologyWarning();return false;}
  auto before=e.timelineSession();const int to=track+delta;if(!isPositiveAndBelow(track,(int)before.tracks.size())||!isPositiveAndBelow(to,(int)before.tracks.size()))return false;
  auto next=before;std::swap(next.tracks[(size_t)track],next.tracks[(size_t)to]);
  {const ScopedValueSetter<bool> busy(productionBusy,true);if(followArrangementOrder(next))topologyChanged();}
  return commitProduction(std::move(next),"Move track",&before);}
 // Mixer "Move left / right": the channel and its track; one undo step.
 bool moveMixerChannel(int index,int delta){
  if(!e.canEditInserts()){topologyWarning();return false;}const int to=index+delta;if(!isPositiveAndBelow(index,e.channelCount())||!isPositiveAndBelow(to,e.channelCount()))return false;
  std::vector<int> order;for(int i=0;i<e.channelCount();++i)order.push_back(i);std::swap(order[(size_t)index],order[(size_t)to]);
  {const ScopedValueSetter<bool> busy(productionBusy,true);if(!applyChannelOrder(order))return false;topologyChanged();}
  if(productionTracks){if(!productionReady()){productionPending=true;return true;}auto before=e.timelineSession();auto next=before;
   if(pulse::ptrack::reconcile(productionChannels(),next).changed())commitProduction(std::move(next),"Move channel",&before);}
  return true;}
 void refreshBusNames(){for(int b=0;b<B;++b){busChoice.changeItemText(b+1,customNames[b]);for(auto* s:strips)s->group.changeItemText(b+1,customNames[b]);}}
 static File recoveryFile(){return Engine::deviceSettingsFile().getSiblingFile("last-recovery.pulse");}
 // One channel's settings as project XML (also used for scene snapshots).
 void writeChannelXml(XmlElement& node,Strip* s){auto* x=&node;x->setAttribute("name",s->name.getText());if(s->c.uid)x->setAttribute("uid",(int)s->c.uid);   /* Phase 4A: the identity its Arrangement track links to */x->setAttribute("gain",s->gain.getValue());x->setAttribute("pan",s->pan.getValue());x->setAttribute("hp",s->hp.getValue());x->setAttribute("ratio",s->ratio.getValue());x->setAttribute("threshold",(double)s->c.threshold.load());auto tone=s->c.toneSettings();for(int b=0;b<pulse::eqBandCount;++b){x->setAttribute("eqFreq"+String(b),(double)tone.frequency[b]);x->setAttribute("eqGain"+String(b),(double)tone.gain[b]);x->setAttribute("eqQ"+String(b),(double)tone.q[b]);}x->setAttribute("gate",(double)tone.gate);x->setAttribute("deess",(double)tone.deess);x->setAttribute("toneBypass",tone.bypass);x->setAttribute("trimDb",(double)s->c.trimDb.load());x->setAttribute("polarity",s->c.polarity.load());x->setAttribute("lowPass",(double)tone.lowPass);x->setAttribute("attackShape",(double)tone.attackShape);x->setAttribute("saturation",(double)tone.saturation);x->setAttribute("channelLimit",tone.limit);x->setAttribute("limitDb",(double)tone.limitDb);x->setAttribute("compAttack",(double)s->c.compAttack.load());x->setAttribute("compRelease",(double)s->c.compRelease.load());x->setAttribute("dca",s->c.dca.load());x->setAttribute("group",s->group.getSelectedId());pulse::src::writeAttribute(*x,"input",s->c.source.load(),2);pulse::src::writeAttribute(*x,"rightInput",s->c.rightSource.load(),2);   /* P3A-01: typed id + legacy integer */x->setAttribute("role",s->role.getSelectedId());x->setAttribute("broadcastBus",s->c.broadcastBus.load());pulse::src::writeAttribute(*x,"broadcastSource",s->c.broadcastSource.load(),0);pulse::src::writeAttribute(*x,"broadcastRightSource",s->c.broadcastRightSource.load(),0);x->setAttribute("broadcastGain",(double)s->c.broadcastGain.load());x->setAttribute("broadcastPan",(double)s->c.broadcastPan.load());x->setAttribute("broadcastMute",s->c.broadcastMute.load());x->setAttribute("broadcastLock",s->c.broadcastLock.load());x->setAttribute("channelColour",(int)s->c.customColour.load());x->setAttribute("automaticColour",s->c.automaticColour.load());x->setAttribute("mute",s->mute.getToggleState());x->setAttribute("lock",s->lock.getToggleState());}
 // Restores a channel's FOH mix: level, pan, processing, DCA, bus, inputs and mute. Used by project
 // load and scene recall; names, roles, colours, locks and broadcast settings are not touched.
 void applyChannelMix(const XmlElement& node,Strip* s){auto* x=&node;s->gain.setValue(x->getDoubleAttribute("gain",-12),sendNotificationSync);s->anchor=s->c.gain.load();s->pan.setValue(x->getDoubleAttribute("pan"),sendNotificationSync);s->hp.setValue(x->getDoubleAttribute("hp"),sendNotificationSync);s->ratio.setValue(x->getDoubleAttribute("ratio",1),sendNotificationSync);s->c.threshold=(float)jlimit(-60.0,0.0,x->getDoubleAttribute("threshold",-18));pulse::ToneSettings defaults;for(int b=0;b<pulse::eqBandCount;++b){s->c.eqFreq[b]=(float)jlimit(20.0,18000.0,x->getDoubleAttribute("eqFreq"+String(b),defaults.frequency[b]));s->c.eqGain[b]=(float)jlimit(-12.0,12.0,x->getDoubleAttribute("eqGain"+String(b),0));s->c.eqQ[b]=(float)jlimit(.3,8.0,x->getDoubleAttribute("eqQ"+String(b),defaults.q[b]));}s->c.gateThreshold=(float)jlimit(-80.0,-10.0,x->getDoubleAttribute("gate",-80));s->c.deessThreshold=(float)jlimit(-80.0,-6.0,x->getDoubleAttribute("deess",-80));s->c.toneBypass=x->getBoolAttribute("toneBypass",false);s->c.trimDb=(float)jlimit(-24.0,24.0,x->getDoubleAttribute("trimDb",0));s->c.polarity=x->getBoolAttribute("polarity",false);s->c.lowPass=(float)jlimit(0.0,20000.0,x->getDoubleAttribute("lowPass",0));s->c.attackShape=(float)jlimit(-.8,1.0,x->getDoubleAttribute("attackShape",0));s->c.saturation=(float)jlimit(0.0,1.0,x->getDoubleAttribute("saturation",0));s->c.channelLimit=x->getBoolAttribute("channelLimit",false);s->c.limitDb=(float)jlimit(-18.0,0.0,x->getDoubleAttribute("limitDb",0));s->c.compAttack=(float)jlimit(.1,100.0,x->getDoubleAttribute("compAttack",5.3));s->c.compRelease=(float)jlimit(10.0,1000.0,x->getDoubleAttribute("compRelease",79.6));s->c.dca=jlimit(-1,Engine::dcaCount-1,x->getIntAttribute("dca",-1));s->c.recordArm=false;s->group.setSelectedId(jlimit(1,B,x->getIntAttribute("group",4)),sendNotificationSync);s->c.source=pulse::src::readAttribute(*x,"input",2,1);s->c.rightSource=pulse::src::readAttribute(*x,"rightInput",2,1);   /* P3A-01: typed id, else legacy integer (256..271 = instrument) */s->refreshInputs(activeInputs(),true);s->mute.setToggleState(x->getBoolAttribute("mute",true),dontSendNotification);s->c.mute=s->mute.getToggleState();}
 // Scene snapshot: every channel's mix (as above) plus bus, DCA and master levels.
 std::unique_ptr<XmlElement> captureSceneXml(){auto scene=std::make_unique<XmlElement>("Scene");scene->setAttribute("master",(double)e.master.load());
  for(int b=0;b<B;++b){scene->setAttribute("bus"+String(b),busSliders[b].getValue());scene->setAttribute("busPan"+String(b),(double)e.busPan[b].load());scene->setAttribute("busMute"+String(b),e.busMute[b].load());}
  for(int i=0;i<Engine::dcaCount;++i){scene->setAttribute("dcaGain"+String(i),(double)e.dcaGain[i].load());scene->setAttribute("dcaMute"+String(i),e.dcaMute[i].load());}
  for(auto* s:strips)writeChannelXml(*scene->createNewChildElement("Channel"),s);return scene;}
 bool applySceneXml(const XmlElement& scene){++e.fohRecalls;
  if(scene.getNumChildElements()!=strips.size())return false;
  for(int i=0;i<strips.size();++i){auto* x=scene.getChildElement(i);if(!x||!x->hasTagName("Channel"))return false;}
  for(int i=0;i<strips.size();++i){applyChannelMix(*scene.getChildElement(i),strips[i]);strips[i]->solo.setToggleState(false,dontSendNotification);strips[i]->c.solo=false;}
  for(int b=0;b<B;++b){busSliders[b].setValue(scene.getDoubleAttribute("bus"+String(b),busSliders[b].getValue()),sendNotificationSync);e.busPan[b]=(float)jlimit(-1.0,1.0,scene.getDoubleAttribute("busPan"+String(b),0));e.busMute[b]=scene.getBoolAttribute("busMute"+String(b),false);}
  for(int i=0;i<Engine::dcaCount;++i){e.dcaGain[i]=(float)jlimit(0.0,2.0,scene.getDoubleAttribute("dcaGain"+String(i),1));e.dcaMute[i]=scene.getBoolAttribute("dcaMute"+String(i),false);}
  master.setValue(Decibels::gainToDecibels((float)jlimit(0.0,1.0,scene.getDoubleAttribute("master",.5)),-60.f),sendNotificationSync);return true;}
 // Adds a mixer channel patched to instrument slot k (its gain, pan, mute, solo, inserts, routing).
 String createInstrumentChannel(int k){
  if(!e.canEditInserts())return "Stop playback and recording to add a mixer channel.";
  if(!e.instrumentSlot(k).loaded())return "Load an instrument first.";
  // PH12-05: clicking Mixer channel again must not add a second channel for the same instrument.
  for(int i=0;i<e.channelCount();++i)if(e.ch[(size_t)i].source.load()==pulse::LiveInstrument::inputFor(k)){
   if(isPositiveAndBelow(i,strips.size()))selectStrip(*strips[i]);
   return "Mixer channel "+String(i+1)+" ("+(isPositiveAndBelow(i,strips.size())?strips[i]->name.getText():String())+") already plays instrument "+String(k+1)+".";}
  if(!e.addChannel())return e.structuralEditError.isNotEmpty()?e.structuralEditError:String("No more mixer channels available.");
  const int i=e.channelCount()-1;auto& c=e.ch[(size_t)i];c.source=pulse::LiveInstrument::inputFor(k);c.rightSource=pulse::LiveInstrument::inputFor(k)+1;
  appendStrip(i);strips.getLast()->name.setText("Inst "+String(k+1)+" "+e.instrumentSlot(k).name().substring(0,24),dontSendNotification);topologyChanged();
  return "Mixer channel "+String(i+1)+" plays instrument "+String(k+1)+".";
 }
 String saveProjectTo(const File& file,bool withAiMix=true){if(!e.canEditInserts())return "Stop audio first.";XmlElement root("PulseProject");root.setAttribute("version",16);root.setAttribute("tempo",e.projectBpm.load());root.setAttribute("beats",e.projectBeats.load());root.setAttribute("broadcastEqEnabled",e.broadcastEqEnabled.load());root.setAttribute("broadcastCompressor",e.broadcastDynamicsEnabled.load());root.setAttribute("broadcastCompressorLowThreshold",(double)e.broadcastDynamicsLowThresholdDb.load());root.setAttribute("broadcastCompressorGlueThreshold",(double)e.broadcastDynamicsGlueThresholdDb.load());root.setAttribute("broadcastCompressorMakeup",(double)e.broadcastDynamicsMakeupDb.load());pulse::BroadcastOutputProject::save(e,root);pulse::RoutingProject::save(e,root);for(int i=0;i<pulse::BroadcastEq::bands;++i)root.setAttribute("broadcastEqGain"+String(i),(double)e.broadcastEqGain[(size_t)i].load());for(int i=0;i<Engine::dcaCount;++i){root.setAttribute("dcaGain"+String(i),(double)e.dcaGain[i].load());root.setAttribute("dcaMute"+String(i),e.dcaMute[i].load());}root.setAttribute("compensated",e.compensated.load());e.saveOutputTargets(root);pulse::OutputProject::save(e,root);root.setAttribute("channelCount",e.channelCount());setlist.save(root);root.setAttribute("launchQuantize",e.launchQuantize.load());root.setAttribute("master",(double)e.master.load());root.setAttribute("masterMute",e.masterMute.load());for(int b=0;b<B;++b){root.setAttribute("bcBusGain"+String(b),(double)e.broadcastBusGain[b].load());root.setAttribute("bcBusMute"+String(b),e.broadcastBusMute[b].load());root.setAttribute("busPan"+String(b),(double)e.busPan[b].load());root.setAttribute("busMute"+String(b),e.busMute[b].load());}root.setAttribute("limiter",e.limiterEnabled.load());root.setAttribute("ceiling",(double)e.limiterCeiling.load());root.setAttribute("release",(double)e.limiterRelease.load());root.setAttribute("sendFX",e.sends.enabled.load());root.setAttribute("verbReturn",(double)e.sends.reverbReturn.load());root.setAttribute("delayReturn",(double)e.sends.delayReturn.load());root.setAttribute("delayMs",(double)e.sends.delayMs.load());root.setAttribute("feedback",(double)e.sends.feedback.load());for(int b=0;b<B;++b){root.setAttribute("verbSend"+String(b),(double)e.sends.reverbSend[b].load());root.setAttribute("delaySend"+String(b),(double)e.sends.delaySend[b].load());}for(int a=0;a<pulse::auxMixCount;++a){root.setAttribute("auxGain"+String(a),(double)e.auxGain[a].load());for(int b=0;b<B;++b)root.setAttribute("auxSend"+String(b)+"_"+String(a),(double)e.getAuxSend(b,a));}for(int b=0;b<B;++b){root.setAttribute("bus"+String(b),busSliders[b].getValue());root.setAttribute("busName"+String(b),customNames[b]);}for(auto* s:strips){writeChannelXml(*root.createNewChildElement("Channel"),s);}pulse::MonitorMixProject::save(e,root);pulse::BroadcastProject::save(e,root);const auto mediaError=pulse::ProjectMedia::save(e,root);if(mediaError.isNotEmpty())return mediaError;auto pluginError=pulse::PluginProject::save(e,root);if(pluginError.isNotEmpty())return pluginError;e.markers.save(root);pulse::bcauto::saveProject(root,e.broadcastAutomation,e.broadcastAutomationMode,&e.broadcastMixAutomation);scenes.save(root);pulse::saveTempoMap(root,e.tempoChanges);if(withAiMix){aiMix.save(root);proMix.save(root);}if(auto instrumentError=pulse::InstrumentProject::save(e,root);instrumentError.isNotEmpty())return instrumentError;return pulse::writeProjectSafely(root,file,true);}
 // Project-load problems: a dialog in the app; recorded only in tests and previews (no window to own it).
 String lastLoadError;void projectWarning(const String& title,const String& message){lastLoadError=message;if(watchDevices)AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,title,message);}
 struct SourceReview {
  std::unique_ptr<XmlElement> root;
  std::vector<pulse::src::LegacyChoice> choices;
  size_t next=0;
 };
 void reviewLegacySources(const File& file,std::shared_ptr<SourceReview> review){
  if(review->next==review->choices.size()){
   applyReviewedProject(file,std::move(review->root));return;
  }
  const auto& c=review->choices[review->next];
  const auto id=pulse::src::unpack(pulse::src::legacyToPacked(c.ordinal));
  const auto prompt=c.where+"\nThe old project used one number for both sources. Select the intended source. Cancel leaves the current project unchanged.";
  Component::SafePointer<Main> self(this);
  AlertWindow::showAsync(MessageBoxOptions().withTitle("Review legacy input "+String((int)review->next+1)+" of "+String((int)review->choices.size()))
   .withIconType(MessageBoxIconType::QuestionIcon).withMessage(prompt)
   .withButton("Instrument "+String(id.slot()+1)+(id.side()?" R":" L")).withButton("Input "+String(c.ordinal+1)).withButton("Cancel"),
   [self,file,review](int result){
    if(!self||!review->choices[review->next].choose(result))return;
    ++review->next;self->reviewLegacySources(file,review);
   });
 }
 void loadProjectFrom(const File& file){if(!e.canEditInserts()){topologyWarning();return;}auto root=file.getSize()<=64*1024*1024?XmlDocument::parse(file):nullptr;
  if(watchDevices&&root&&root->hasTagName("PulseProject")){
   auto review=std::make_shared<SourceReview>();
   review->root=std::move(root);review->choices=pulse::src::legacyChoices(*review->root);
   reviewLegacySources(file,review);return;
  }
  applyReviewedProject(file,std::move(root));
 }
 // Phase 4A: the loader runs with production sync held; afterwards the arrangement is reconciled with the loaded
 // channels (legacy migration) and the undo history starts afresh, so an undo never mixes two projects.
 void applyReviewedProject(const File& file,std::unique_ptr<XmlElement> root){
  const auto loads=projectLoads;{const ScopedValueSetter<bool> busy(productionBusy,true);applyReviewedProjectBody(file,std::move(root));}
  if(!productionTracks||projectLoads==loads)return;
  knownChannels.clear();linkedKnown.clear();channelStash.clear();stashOrder.clear();const auto legacyBefore=trackReport;
  const auto r=syncTracks();e.editHistory.clear();
  trackReport=r.summary()+(r.notes.isEmpty()?String():"\n"+r.notes.joinIntoString("\n"));
  if(watchDevices&&(r.notes.size()>0||(r.legacy>0&&r.created>0)))AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"Arrangement tracks",
   "Each Mixer channel now has its Arrangement track ("+trackReport+"). Arrangement-only tracks keep their clips; right-click one to give it a Mixer channel.");}
 void applyReviewedProjectBody(const File& file,std::unique_ptr<XmlElement> root){
  if(!e.canEditInserts()){topologyWarning();return;}
  int version=root?root->getIntAttribute("version"):0;int count=root?(version>=3?root->getIntAttribute("channelCount",-1):pulse::legacyChannelCount):-1;if(!root || !root->hasTagName("PulseProject") || (version<1||version>pulse::InstrumentProject::formatVersion) || count<0 || (version<13&&root->getChildByName("Markers")) || count!=root->getNumChildElements()-(version>=2?1:0)-(root->getChildByName("Timeline")?1:0)-(root->getChildByName("BroadcastTracks")?1:0)-(root->getChildByName("Markers")?1:0)-(root->getChildByName("BroadcastAutomation")?1:0)-(root->getChildByName("Scenes")?1:0)-(root->getChildByName("TempoMap")?1:0)-(root->getChildByName("Instruments")?1:0)-(root->getChildByName("AIMix")?1:0)-(root->getChildByName("AIPro")?1:0)){projectWarning("Invalid project","Unsupported project file.");return;}for(int i=0;i<count;++i){if(!root->getChildElement(i)->hasTagName("Channel")){projectWarning("Invalid project","Invalid channel section.");return;}}pulse::pluginsafety::notices().clear();pulse::SessionMarkers stagedMarkers;if(const auto markerError=stagedMarkers.load(*root);markerError.isNotEmpty()){projectWarning("Project not restored",markerError);return;}pulse::bcauto::Lanes stagedAutomation,stagedMixAutomation;int stagedAutomationMode=0;if(const auto automationError=pulse::bcauto::stageProject(*root,version,stagedAutomation,stagedAutomationMode,&stagedMixAutomation,B);automationError.isNotEmpty()){projectWarning("Project not restored",automationError);return;}pulse::aimix::Host::Staged stagedAiMix;if(const auto aiError=aiMix.stage(*root,stagedAiMix);aiError.isNotEmpty()){projectWarning("Project not restored",aiError);return;}pulse::promix::Host::Staged stagedProMix;if(const auto proError=proMix.stage(*root,stagedProMix);proError.isNotEmpty()){projectWarning("Project not restored",proError);return;}if(const auto sceneError=ScenePanel::validate(*root,count);sceneError.isNotEmpty()){projectWarning("Project not restored",sceneError);return;}pulse::launch::TempoMap stagedTempo;if(const auto tempoError=pulse::stageTempoMap(*root,version,stagedTempo);tempoError.isNotEmpty()){projectWarning("Project not restored",tempoError);return;}std::vector<pulse::InstrumentProject::Staged> stagedInstruments;pulse::InstrumentProject::StagedSets stagedSets;if(const auto instrumentError=pulse::InstrumentProject::stage(*root,version,stagedInstruments,stagedSets);instrumentError.isNotEmpty()){projectWarning("Project not restored",instrumentError);return;}pulse::ProjectMedia media;auto mediaError=media.stage(e,*root);if(mediaError.isNotEmpty()){projectWarning("Project not restored",mediaError);return;}pulse::BroadcastProject broadcastDoc;const auto broadcastError=broadcastDoc.stage(*root);if(broadcastError.isNotEmpty()){projectWarning("Project not restored",broadcastError);return;}rackPanel.closeEditor();auto pluginError=pulse::PluginProject::restore(e,*root,count,[this,&broadcastDoc]{strips.clear();broadcastDoc.apply(e);},broadcastDoc.trackCount());if(pluginError.isNotEmpty()){projectWarning("Project not restored",pluginError);return;}rebuildStrips();for(int i=0;i<Engine::dcaCount;++i){e.dcaGain[i]=(float)jlimit(0.0,2.0,root->getDoubleAttribute("dcaGain"+String(i),1));e.dcaMute[i]=root->getBoolAttribute("dcaMute"+String(i),false);}media.apply(e);repeatStarted=false;repeatPlayback=false;e.playbackClick=false;e.projectBpm=jlimit(40,240,root->getIntAttribute("tempo",120));e.projectBeats=jlimit(2,7,root->getIntAttribute("beats",4));e.setTempoChanges(stagedTempo);if(version>=16){instrumentsPage.closeAllEditors();pulse::InstrumentProject::apply(e,stagedInstruments,stagedSets);instrumentsPage.rackChanged();}   /* older projects leave the rack as it is */projectName=file.getFileNameWithoutExtension();arrangement.sync();bypassEffect.setToggleState(e.pluginBypass.load(),dontSendNotification);e.setCompensated(root->getBoolAttribute("compensated",false));e.loadOutputTargets(*root);const auto outputNotes=pulse::OutputProject::load(e,*root);   /* Phase 1: Main / Broadcast Master / AUX / copies, legacy AUX 1 Broadcast migrated */mode.setSelectedId(1);master.setValue(Decibels::gainToDecibels((float)jlimit(0.0,1.0,root->getDoubleAttribute("master",0.5)),-60.f),sendNotificationSync);e.masterMute=root->getBoolAttribute("masterMute",false);e.broadcastEqEnabled=root->getBoolAttribute("broadcastEqEnabled",false);e.setBroadcastDynamics(root->getBoolAttribute("broadcastCompressor",false),(float)root->getDoubleAttribute("broadcastCompressorLowThreshold",-18.0),(float)root->getDoubleAttribute("broadcastCompressorGlueThreshold",-18.0),(float)root->getDoubleAttribute("broadcastCompressorMakeup",0.0));pulse::BroadcastOutputProject::load(e,*root);e.routingNotices=pulse::RoutingProject::load(e,*root);e.routingNotices.addArray(outputNotes,0,-1);e.routingNotices.addArray(pulse::MonitorMixProject::load(e,*root,count));for(int i=0;i<pulse::BroadcastEq::bands;++i){const double db=root->getDoubleAttribute("broadcastEqGain"+String(i),0);e.broadcastEqGain[(size_t)i]=std::isfinite(db)?(float)jlimit(-12.0,12.0,db):0.f;}for(int b=0;b<B;++b){e.broadcastBusGain[b]=(float)jlimit(0.0,1.0,root->getDoubleAttribute("bcBusGain"+String(b),1));e.broadcastBusMute[b]=root->getBoolAttribute("bcBusMute"+String(b),false);e.broadcastBusSolo[b]=false;e.busPan[b]=(float)jlimit(-1.0,1.0,root->getDoubleAttribute("busPan"+String(b),0));e.busMute[b]=root->getBoolAttribute("busMute"+String(b),false);e.busSolo[b]=false;}for(int b=0;b<B;++b){busSliders[b].setValue(root->getDoubleAttribute("bus"+String(b),0),sendNotificationSync);customNames[b]=root->getStringAttribute("busName"+String(b),busName(b));}refreshBusNames();e.limiterEnabled=root->getBoolAttribute("limiter",false);e.limiterCeiling=(float)jlimit(-12.0,0.0,root->getDoubleAttribute("ceiling",-1));e.limiterRelease=(float)jlimit(10.0,500.0,root->getDoubleAttribute("release",100));e.sends.enabled=root->getBoolAttribute("sendFX",false);e.sends.reverbReturn=(float)jlimit(0.0,1.0,root->getDoubleAttribute("verbReturn",.25));e.sends.delayReturn=(float)jlimit(0.0,1.0,root->getDoubleAttribute("delayReturn",.25));e.sends.delayMs=(float)jlimit(20.0,1000.0,root->getDoubleAttribute("delayMs",280));e.sends.feedback=(float)jlimit(0.0,.65,root->getDoubleAttribute("feedback",.25));for(int b=0;b<B;++b){e.sends.reverbSend[b]=(float)jlimit(0.0,1.0,root->getDoubleAttribute("verbSend"+String(b),0));e.sends.delaySend[b]=(float)jlimit(0.0,1.0,root->getDoubleAttribute("delaySend"+String(b),0));}for(int a=0;a<pulse::auxMixCount;++a){e.auxGain[a]=(float)jlimit(0.0,1.0,root->getDoubleAttribute("auxGain"+String(a),0.25));for(int b=0;b<B;++b)e.auxSend[b*pulse::auxMixCount+a]=(float)jlimit(0.0,1.0,root->getDoubleAttribute("auxSend"+String(b)+"_"+String(a),0));}setlist.restore(*root);e.launchQuantize=jlimit(0,pulse::launch::quantizeCount-1,root->getIntAttribute("launchQuantize",0));for(int i=0;i<count;++i){auto* x=root->getChildElement(i);auto* s=strips[i];s->name.setText(x->getStringAttribute("name"),dontSendNotification);applyChannelMix(*x,s);s->role.setSelectedId(jlimit(1,7,x->getIntAttribute("role",1)),dontSendNotification);s->c.mixRole=s->role.getSelectedId();s->c.broadcastBus=jlimit(0,B-1,x->getIntAttribute("broadcastBus",9));s->c.broadcastSolo=false;s->c.broadcastSource=pulse::src::readAttribute(*x,"broadcastSource",0,-2,true);s->c.broadcastRightSource=pulse::src::readAttribute(*x,"broadcastRightSource",0,-1);s->c.broadcastGain=(float)jlimit(0.0,1.5,x->getDoubleAttribute("broadcastGain",0));s->c.broadcastPan=(float)jlimit(-1.0,1.0,x->getDoubleAttribute("broadcastPan",0));s->c.broadcastMute=x->getBoolAttribute("broadcastMute",false);s->c.broadcastLock=x->getBoolAttribute("broadcastLock",false);{auto restoredColour=(std::uint32_t)(std::uint32_t)x->getIntAttribute("channelColour",(int)0xffb6c8d9u);s->c.customColour=pulse::validChannelColour(restoredColour)?restoredColour:0xffb6c8d9u;}s->c.automaticColour=x->getBoolAttribute("automaticColour",true);s->solo.setToggleState(false,dontSendNotification);s->c.solo=false;s->lock.setToggleState(x->getBoolAttribute("lock"),dontSendNotification);}e.markers.adopt(std::move(stagedMarkers));e.broadcastAutomation=std::move(stagedAutomation);e.broadcastMixAutomation=std::move(stagedMixAutomation);e.broadcastAutomationMode=stagedAutomationMode;e.syncAutomationTempo();aiMix.commit(std::move(stagedAiMix));proMix.commit(std::move(stagedProMix));broadcastDoc.applyInventory(e);restoreChannelUids(*root);topologyChanged();++projectLoads;scenes.restore(*root);reportProjectSafety();if(version<3)AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"Legacy project migrated","Only buses 1–10 remain. Routes to higher buses were assigned to bus 10; higher bus settings were not restored.");}
 void projectDialog(bool save){chooser=std::make_unique<FileChooser>(save?"Save Pulse project":"Load Pulse project",File::getSpecialLocation(File::userDocumentsDirectory),"*.pulse");chooser->launchAsync(save?(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting):(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles),[this,save](const FileChooser& f){auto file=f.getResult();if(file==File{})return;if(save){auto error=saveProjectTo(file.withFileExtension("pulse"));if(error.isNotEmpty())AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Save failed",error);else projectName=file.getFileNameWithoutExtension();}else loadProjectFrom(file);});}
 void paint(Graphics& g) override {g.fillAll(PulseTheme::bgPrimary);}
 void resized() override {layoutMain();layoutDetachedSettings();}   /* P3A-08: a detached Settings page keeps its window layout */
 void layoutMain(){
  connectSettingsIfNeeded();
  if(!textEditorsNormalised){textEditorsNormalised=true;normaliseDefaultTextEditors(*this);}
  if(!instrumentsConnected){instrumentsConnected=true;addAndMakeVisible(instrumentsPage);instrumentsPage.onEdit=[this]{timelineButton.triggerClick();};instrumentsPage.onCreateChannel=[this](int k){return createInstrumentChannel(k);};}
  if(!arrangementUiConnected){arrangementUiConnected=true;
   addChildComponent(arrangementDevicePanel);
   mixerPage.addChildComponent(masterSpectrum);
   mixerPage.addChildComponent(arrangementMix);
   addChildComponent(timelineMixToggle);
   timelineMixToggle.onClick=[this]{
    auto& show=workspaces.is(Workspace::Recording)?arrangementShowsTimeline:mixerShowsTimeline;
    show=!show;resized();
   };
   arrangementMix.onEffects=[this](int rack){
    workspaces.select(Workspace::Plugins);
    rackButton.setToggleState(false,dontSendNotification);
    rackPanel.selectRack(rack);
    resized();
   };
   arrangementDevicePanel.setOpenAction([this]{workspaces.select(Workspace::AudioDevices);resized();});
   addAndMakeVisible(timelineArrangement);addAndMakeVisible(arrangementToggle);addAndMakeVisible(arrangementMixerToggle);addAndMakeVisible(arrangementDivider);arrangementDivider.begin=[this]{arrangementDragStart=arrangementShare;};arrangementDivider.drag=[this](int delta){arrangementShare=jlimit(.20,.85,arrangementDragStart+(double)delta/std::max(1,arrangementAvailable));resized();};arrangementMixerToggle.onClick=[this]{arrangementMixerHidden=!arrangementMixerHidden;resized();};arrangementDivider.toggle=arrangementMixerToggle.onClick;timelineArrangement.onOpenEditor=[this]{timelineButton.triggerClick();};arrangementToggle.onClick=[this]{showAlignedStems=!showAlignedStems;resized();};}
  auto r=getLocalBounds();/* approved shell: the header spans the window; the rail sits below it */headerBar.setBounds(r.removeFromTop(HeaderBar::preferredHeight(r.getWidth())));if(sidebarMode!=2)navigationRail.setBounds(r.removeFromLeft(sidebarMode==1?NavigationRail::compactWidth:getWidth()>=1600?PulseTheme::wideRailWidth:getWidth()>=1200?182:150));else navigationRail.setBounds(0,0,0,0);railEdgeTab.setVisible(sidebarMode==2);if(sidebarMode==2)railEdgeTab.setBounds(r.removeFromLeft(12));else railEdgeTab.setBounds(0,0,0,0);statusBar.setVisible(statusShown);statusBar.setBounds(statusShown?r.removeFromBottom(StatusBar::preferredHeight(r.getWidth())):Rectangle<int>());const int workspace=workspaces.index();navigationRail.setSelected(workspace);headerBar.setWorkspace(workspace);
  const bool showAssets=assetsShown&&(assetsExplicit||(stripStyle!=4&&workspace==7&&getWidth()>=1050));   /* approved Arrangement: Browser is a Section (off by default) */
  browser.setVisible(showAssets);headerBar.setFilesOpen(showAssets);
  arrangementDevicePanel.setVisible(showAssets&&workspace==7);
  if(showAssets){
   auto rail=r.removeFromLeft(getWidth()>=1600?220:getWidth()>=1200?190:160);
   if(arrangementDevicePanel.isVisible())arrangementDevicePanel.setBounds(rail.removeFromBottom(103).reduced(2));
   browser.setBounds(rail);
  }r=r.reduced(4);
  // PH12 GUI acceptance: on 800x600-class screens the work area is shorter than any page was laid out for, so pages
  // clipped or overlapped their own controls. Below pageMinHeight the page keeps that height and scrolls vertically
  // under the fixed header, rail and status bar. Larger windows (864x648 and up) are laid out exactly as before.
  {const int overflow=std::max(0,pageMinHeight-r.getHeight());pageScroll.setVisible(overflow>0);
   if(overflow>0){auto bar=r.removeFromRight(10);pageScroll.setBounds(bar.reduced(1,0));pageScrollY=jlimit(0,overflow,pageScrollY);
    pageScroll.setRangeLimits(0.0,(double)pageMinHeight,dontSendNotification);pageScroll.setCurrentRange((double)pageScrollY,(double)r.getHeight(),dontSendNotification);
    r=r.withHeight(pageMinHeight).translated(0,-pageScrollY);}
   else{pageScrollY=0;pageScroll.setBounds(0,0,0,0);}
   for(Component* c:std::array<Component*,4>{&headerBar,&statusBar,&navigationRail,&pageScroll})c->toFront(false);}
  const bool monitorWorkspace=workspaces.is(Workspace::Dashboard)||workspaces.is(Workspace::Live)||workspaces.is(Workspace::Mixer)||workspaces.is(Workspace::Broadcast)||workspaces.is(Workspace::Recording)||workspaces.is(Workspace::AI);monitor.setVisible(monitorWorkspace&&monitorMode!=2);if(monitor.isVisible()){monitor.setBounds(r.removeFromRight(monitorMode==0?210:48));r.removeFromRight(6);}else monitor.setBounds(0,0,0,0);
  {const bool open=WorkspaceManager::isSettingsSection(workspace);settingsNav.setVisible(open);headerBar.setSettingsOpen(open);if(!open)settingsReturn=workspace;
   settingsNav.setApproved(stripStyle==4);
   if(open){settingsCategory=categoryForWorkspace(workspace);settingsNav.setActive(settingsCategory);if(stripStyle==4){/* Figma 06 Input/Output: settings panels sit 39 px below the header and end 40 px above the window edge at 941 px */const int m=juce::jlimit(6,39,(getHeight()-648)/7);r.removeFromTop(m);r.removeFromBottom(std::max(0,m-6));r.removeFromLeft(14);}settingsNav.setBounds(r.removeFromLeft(stripStyle==4?(getWidth()>=1200?SettingsNavigator::approvedWidth:SettingsNavigator::preferredWidth):getWidth()>=1200?SettingsNavigator::preferredWidth:SettingsNavigator::narrowWidth).withTrimmedBottom(stripStyle==4?6:0));r.removeFromLeft(stripStyle==4?10:6);}
   else settingsNav.setBounds(0,0,0,0);}
  // Approved UI: no workspace title / description row (UI-008, UI-026, UI-073). Only the Arrangement tool row and the
  // Mixer's plug-in rack "back" row keep a strip of header space.
  const bool pluginView=workspace==13||(workspace==2&&rackButton.getToggleState());const bool fromMixer=workspace==2&&rackButton.getToggleState();backToMixer.setVisible(fromMixer);// the rail's Plugin Manager needs no "back"
  const bool approvedArrangement=workspace==7&&stripStyle==4;timelineArrangement.setApproved(stripStyle==4);
  auto pageHeader=r.removeFromTop(workspace==7?(approvedArrangement?0:32):fromMixer?30:0);
  const bool canSwitchMix=!pluginView&&(workspace==2||(workspace==7&&!arrangementMixerHidden));
  const bool showsTimeline=canSwitchMix&&e.timeline&&(workspace==7?arrangementShowsTimeline:mixerShowsTimeline);
  timelineMixAvailable=canSwitchMix&&e.timeline!=nullptr;timelineMixToggle.setVisible(timelineMixAvailable&&workspace==7);   // Mixer: Sections > Timeline mixer
  timelineMixToggle.setButtonText(showsTimeline?"Hardware mixer":"Timeline mixer");
  if(timelineMixToggle.isVisible())timelineMixToggle.setBounds(pageHeader.removeFromRight(std::min(122,pageHeader.getWidth())).reduced(1));
  if(fromMixer){backToMixer.setBounds(pageHeader.removeFromLeft(std::min(128,pageHeader.getWidth())).reduced(1));pageHeader.removeFromLeft(8);}settingsTabs.setVisible(false);   /* Phase 3: the Settings window navigator replaces the three header tabs */
  workspaceInfo.setText(pluginView?String("Plugin Manager"):WorkspaceManager::isSettingsSection(workspace)?pulse::settings::name(settingsCategory):String(WorkspaceManager::names[workspace]),dontSendNotification);
  workspaceInfo.setVisible(false);workspaceInfo.setBounds({});if(workspace==7)arrangementHeader=pageHeader.reduced(0,2);
  workspaceDescription.setText(workspace==7?String():pluginView?String(WorkspaceManager::descriptions[13]):WorkspaceManager::isSettingsSection(workspace)?pulse::settings::description(settingsCategory):String(WorkspaceManager::descriptions[workspace]),dontSendNotification);
  workspaceDescription.setVisible(false);workspaceDescription.setBounds({});setTitle("Pulse Studio - "+workspaceInfo.getText());headerBar.setSectionsTitle("Sections");
  dashboard.setVisible(workspace==0);if(workspace==0)dashboard.setBounds(r);
  bool mixing=workspace==2||(workspace==7&&!arrangementMixerHidden);bool showRacks=workspace==13||(workspace==2&&rackButton.getToggleState());bool showMastering=workspace==15;masteringButton.setVisible(false);mastering.setVisible(showMastering);rackButton.setVisible(workspace==2&&!showRacks&&!showsTimeline);rackPanel.setVisible(showRacks);
  for(auto* x:std::array<Component*,14>{&view,&sectionTitle,&modeLabel,&mode,&details,&master,&masterLabel,&prevBus,&nextBus,&busChoice,&renameBus,&busPageLabel,&firstBank,&nextBank})x->setVisible(mixing&&!showRacks);
  settingsText.setVisible(false);{const bool ar=workspace==3&&approvedRoutingShown();approvedRouting.setVisible(ar);matrix.setVisible(workspace==3&&!ar);if(workspace==3)(ar?(Component&)approvedRouting:(Component&)matrix).setBounds(ar?r.withTrimmedRight(6).withTrimmedBottom(6):r);}
  scenes.setVisible(workspace==10);if(workspace==10)scenes.setBounds(r);
  setlist.setVisible(workspace==9||workspace==1);
  {const bool live=workspace==1&&stripStyle==4;if(live)ensureLiveBank();if(liveBank)liveBank->setVisible(live&&liveBankShown);liveAnalysis.setVisible(live);setlist.setApproved(stripStyle==4);
   if(workspace==9||workspace==1){setlist.setStage(workspace==1);
    if(live){auto t=r.withTrimmedRight(6).withTrimmedBottom(6);liveAnalysis.setBounds(t.removeFromBottom(42));t.removeFromBottom(12);if(liveBankShown){const int topH=jlimit(290,420,t.getHeight()*37/100);setlist.setBounds(t.removeFromTop(topH));t.removeFromTop(12);liveBank->setBounds(t);}else setlist.setBounds(t);}
    else setlist.setBounds(r.reduced(2));}}
  instrumentEditor.setVisible(false);instrumentInfo.setVisible(false);instrumentsPage.setVisible(workspace==14);if(workspace==14){instrumentsPage.setBounds(r);instrumentsPage.refresh();}
  audioDevicePage.setVisible(workspace==4);if(workspace==4)audioDevicePage.setBounds(r);
  analyticsPage.setVisible(workspace==12);if(workspace==12)analyticsPage.setBounds(r);
  broadcastPage.setVisible(workspace==6);if(workspace==6)broadcastPage.setBounds(r);timelineButton.setVisible(workspace==7);arrangementToggle.setVisible(workspace==7);arrangementMixerToggle.setVisible(workspace==7);recordInputs.setVisible(workspace==7);stopInputs.setVisible(workspace==7);recordInfo.setVisible(workspace==7);if(workspace==7){auto recRow=arrangementHeader;arrangementMixerToggle.setButtonText(arrangementMixerHidden?"Show mixer":"Hide mixer");arrangementMixerToggle.setBounds(recRow.removeFromRight(std::min(100,recRow.getWidth()/4)).reduced(1));timelineButton.setBounds(recRow.removeFromLeft(82).reduced(1));arrangementToggle.setButtonText(showAlignedStems?"Timeline tracks":"Stem playback");arrangementToggle.setBounds(recRow.removeFromLeft(112).reduced(1));recordInputs.setBounds(recRow.removeFromLeft(108).reduced(1));stopInputs.setBounds(recRow.removeFromLeft(92).reduced(1));recordInfo.setBounds(recRow);}
  aiPage.setVisible(workspace==8);if(workspace==8)aiPage.setBounds(r);
  applyApprovedStyle();
  externalPage.setVisible(workspace==5);if(workspace==5)externalPage.setBounds(r);
  bool info=workspace==11;integrationInfo.setVisible(false);autosave.setVisible(false);recover.setVisible(false);recoveryStatus.setVisible(false);
  {using C=pulse::settings::Category;const int cat=info?settingsCategory:-1;
   const std::array<std::pair<Component*,C>,7> pages{{{&inputConfig,C::InputConfig},{&outputConfig,C::OutputConfig},{&midiPage,C::Midi},{&pluginSettings,C::Plugins},{&recordingSettings,C::Recording},{&performancePage,C::Performance},{&shortcutsPage,C::Shortcuts}}};
   const bool aio=stripStyle==4&&(cat==(int)C::InputConfig||cat==(int)C::OutputConfig);approvedIo.setVisible(aio);if(aio)approvedIo.setBounds(r.withTrimmedRight(6).withTrimmedBottom(6));
   for(auto [page,c]:pages){const bool on=cat==(int)c&&!(aio&&(page==&inputConfig||page==&outputConfig));page->setVisible(on);if(on)page->setBounds(r);}
   info=info&&(cat==(int)C::General||cat==(int)C::Appearance);if(info){approvedAppearance.persistEnabled=watchDevices;settingsPage.setThemePanel(stripStyle==4?&approvedAppearance:nullptr);settingsPage.setSection(cat==(int)C::Appearance?1:0);}}
  settingsPage.setVisible(info);if(info){settingsPage.setBounds(r);settingsPage.refresh(sidebarMode,details.getToggleState(),inspectorShown,assetsShown,autosave.getToggleState(),mode.getSelectedId(),PulseTheme::lowGraphics,narrowStrips.getToggleState());}
  bool detailMode=details.getToggleState()&&!(mixerLayout>0&&workspace==2);for(auto* s:strips)s->setDetailed(detailMode);
  if(approvedArrangement){// approved: the record / stem / timeline buttons are in Sections > View options; capture state is shown only when it matters
   for(auto* c:std::array<Component*,6>{&timelineButton,&arrangementToggle,&recordInputs,&stopInputs,&timelineMixToggle,&arrangementMixerToggle})c->setVisible(false);
   recordInfo.setVisible(!recordInfo.getText().startsWithIgnoreCase("Input capture idle | errors 0"));}
  bool showArrangement=workspace==7;arrangement.setVisible(showArrangement&&showAlignedStems);timelineArrangement.setVisible(showArrangement&&!showAlignedStems);
  arrangementDivider.setVisible(showArrangement&&!arrangementMixerHidden);if(showArrangement){arrangementAvailable=std::max(1,r.getHeight()-7);const int maxTimeline=std::max(0,arrangementAvailable-210),minTimeline=std::min(100,maxTimeline);const int headerH=approvedArrangement?40:7;arrangementDivider.approved=approvedArrangement;arrangementDivider.collapsed=arrangementMixerHidden;arrangementDivider.setVisible(true);if(!approvedArrangement)arrangementDivider.setVisible(!arrangementMixerHidden);
   if(approvedArrangement){arrangementAvailable=std::max(1,r.getHeight()-headerH);}int wanted=arrangementMixerHidden?r.getHeight()-(approvedArrangement?headerH:0):jlimit(minTimeline,maxTimeline,(int)std::lround(arrangementAvailable*arrangementShare));auto timelineBounds=r.removeFromTop(wanted).reduced(1,2);if(!arrangementMixerHidden||approvedArrangement)arrangementDivider.setBounds(r.removeFromTop(headerH));if(showAlignedStems)arrangement.setBounds(timelineBounds);else{timelineArrangement.setBounds(timelineBounds);timelineArrangement.refresh();}}
  bool showTrackTools=mixing&&!showRacks&&!showMastering&&!showsTimeline;
  for(auto* b:{&inputsBank,&busesBank,&allBank,&inspectorToggle,&channelAdd,&dcaButton,&narrowStrips})b->setVisible(showTrackTools&&workspace==2);inspectorToggle.setVisible(showTrackTools);
  for(auto* b:{&widthCompact,&widthStandard,&widthExpanded})b->setVisible(false);   // 4A.1: shown again below on the Mixer only (they stayed on other pages)
  addTrack.setVisible(false);deleteTrack.setVisible(false);trackTools.setVisible(false);trackCount.setVisible(false);trackMenu.setVisible(showTrackTools);busToggle.setVisible(false);modeLabel.setVisible(false);mode.setVisible(false);details.setVisible(false);firstBank.setVisible(false);nextBank.setVisible(false);masterLabel.setVisible(false);
  const bool approvedTools=mixing&&!showRacks&&workspace==2&&!showsTimeline&&stripStyle==4;
  if(approvedTools){// Approved Mixer: no toolbar row; bank, width, Inspector, DCA, racks, AI Mix and Add channel are in Sections.
   for(auto* b:std::array<Component*,14>{&sectionTitle,&inspectorToggle,&dcaButton,&rackButton,&aiMixButton,&channelAdd,&allBank,&busesBank,&inputsBank,&trackMenu,&widthCompact,&widthStandard,&widthExpanded,&narrowStrips})b->setVisible(false);
   const int w=stripWidthMode;widthCompact.setToggleState(w==0,dontSendNotification);widthStandard.setToggleState(w==1,dontSendNotification);widthExpanded.setToggleState(w==2,dontSendNotification);
   inspectorToggle.setButtonText(inspectorShown?"Inspector ON":"Inspector OFF");inspectorToggle.setToggleState(inspectorShown,dontSendNotification);inputsBank.setToggleState(mixerBank==0,dontSendNotification);busesBank.setToggleState(mixerBank==1,dontSendNotification);allBank.setToggleState(mixerBank==2,dontSendNotification);
   trackMenu.setButtonText("Tracks ("+String(strips.size())+")");}
  else if(approvedArrangement&&mixing){for(auto* b:std::array<Component*,14>{&sectionTitle,&inspectorToggle,&dcaButton,&rackButton,&aiMixButton,&channelAdd,&allBank,&busesBank,&inputsBank,&trackMenu,&widthCompact,&widthStandard,&widthExpanded,&narrowStrips})b->setVisible(false);}   /* approved Arrangement: no mixer toolbar (Sections) */
  else if(mixing&&!showRacks){auto row=r.removeFromTop(showsTimeline?25:30);sectionTitle.setText(showsTimeline?"Timeline Mixer":"Console Mixer",dontSendNotification);sectionTitle.setBounds(row.removeFromLeft(std::min(100,row.getWidth()/4)));if(!showsTimeline&&workspace==2){
   // 4A.1: a toolbar narrower than its buttons puts the bank and channel buttons on a second row (they used to
   // shrink to 1 px and disappear at 864 x 648 at 125 %).
   const bool wrapTools=row.getWidth()<std::min(100,row.getWidth()/4)+88+100+42+(mixerLayout>0?206:60)+54+58+76+36+50+52+8;
   juce::Rectangle<int> toolRow2=wrapTools?r.removeFromTop(28):juce::Rectangle<int>();
   auto take=[&](TextButton& b,int w){b.setBounds(row.removeFromRight(std::min(w,row.getWidth())).reduced(1,3));};
   auto takeTool=[&](TextButton& b,int w){if(wrapTools)b.setBounds(toolRow2.removeFromRight(std::min(w,toolRow2.getWidth())).reduced(1,3));else take(b,w);};
   take(inspectorToggle,100);take(dcaButton,42);
   {const bool alt=mixerLayout>0;narrowStrips.setVisible(!alt);for(auto* b:{&widthCompact,&widthStandard,&widthExpanded})b->setVisible(alt);
    if(alt){take(widthExpanded,70);take(widthStandard,70);take(widthCompact,66);const int w=stripWidthMode;widthCompact.setToggleState(w==0,dontSendNotification);widthStandard.setToggleState(w==1,dontSendNotification);widthExpanded.setToggleState(w==2,dontSendNotification);
     for(auto* b:std::array<Button*,9>{&inspectorToggle,&dcaButton,&rackButton,&aiMixButton,&channelAdd,&allBank,&busesBank,&inputsBank,&trackMenu})b->getProperties().set("pulseFlat",true);}
    else{take(narrowStrips,60);for(auto* b:std::array<Button*,9>{&inspectorToggle,&dcaButton,&rackButton,&aiMixButton,&channelAdd,&allBank,&busesBank,&inputsBank,&trackMenu})b->getProperties().remove("pulseFlat");}}takeTool(rackButton,54);takeTool(aiMixButton,58);takeTool(channelAdd,76);takeTool(allBank,36);takeTool(busesBank,50);takeTool(inputsBank,52);inspectorToggle.setButtonText(inspectorShown?"Inspector ON":"Inspector OFF");inspectorToggle.setToggleState(inspectorShown,dontSendNotification);inputsBank.setToggleState(mixerBank==0,dontSendNotification);busesBank.setToggleState(mixerBank==1,dontSendNotification);allBank.setToggleState(mixerBank==2,dontSendNotification);trackMenu.setBounds(row.removeFromLeft(std::min(88,row.getWidth())).reduced(1,3));}else if(!showsTimeline){inspectorToggle.setBounds(row.removeFromRight(std::min(108,row.getWidth())).reduced(1,3));inspectorToggle.setButtonText(inspectorShown?"Inspector ON":"Inspector OFF");inspectorToggle.setToggleState(inspectorShown,dontSendNotification);trackMenu.setBounds(row.removeFromLeft(std::min(88,row.getWidth())).reduced(1,3));mode.setVisible(true);mode.setBounds(row.removeFromLeft(std::min(85,row.getWidth())).reduced(1,3));details.setVisible(true);details.setBounds(row.removeFromLeft(std::min(60,row.getWidth())).reduced(1,3));}trackMenu.setButtonText("Tracks ("+String(strips.size())+")");}
  bool showBuses=false;for(auto* x:std::array<Component*,5>{&prevBus,&nextBus,&busPageLabel,&busChoice,&renameBus})x->setVisible(showBuses);
  if(showBuses){auto nav=r.removeFromTop(25);prevBus.setBounds(nav.removeFromLeft(52));busPageLabel.setBounds(nav.removeFromLeft(80));nextBus.setBounds(nav.removeFromLeft(52));busChoice.setBounds(nav.removeFromLeft(std::min(92,nav.getWidth()/2)));renameBus.setBounds(nav.removeFromLeft(std::min(90,nav.getWidth())).reduced(1));busPageLabel.setText("Buses "+String(busPage*4+1)+"-"+String(std::min(B,busPage*4+4))+"/"+String(B),dontSendNotification);prevBus.setEnabled(busPage>0);nextBus.setEnabled(busPage<(B-1)/4);}
  auto busRow=showBuses?r.removeFromTop(38):juce::Rectangle<int>();for(int b=0;b<B;++b){bool visible=showBuses&&b/4==busPage;busLabels[b].setVisible(visible);busSliders[b].setVisible(visible);if(visible){auto cell=busRow.removeFromLeft(busRow.getWidth()/(std::min(B,busPage*4+4)-b)).reduced(2);busLabels[b].setBounds(cell.removeFromTop(16));busSliders[b].setBounds(cell);}}
  const bool altMixer=mixerLayout>0&&workspace==2&&mixing&&!showRacks&&!showsTimeline;
  inspectorEdge.setVisible(false);inspectorTab.setVisible(false);analysisNote.setVisible(false);
  if(!(mixerLayout==3&&railTab==1)&&masterSpectrum.getParentComponent()!=&mixerPage)mixerPage.addChildComponent(masterSpectrum);railInspector.setVisible(false);railAnalysis.setVisible(false);
  if(altMixer){
   inspector.setApproved(stripStyle==4);const int w=stripStyle==4&&mixerLayout!=3?jlimit(340,470,r.getWidth()*28/100):std::min(inspectorWidth,r.getWidth()*2/5);   /* approved: 455 px at 1672 (design/approved-ui/inspector.png) */
   if(mixerLayout==3){auto rail=inspectorShown?r.removeFromRight(w):r.removeFromRight(30);railInspector.setVisible(true);railAnalysis.setVisible(true);inspectorTab.setVisible(true);
    if(inspectorShown){auto tabs=rail.removeFromTop(26);inspectorTab.setButtonText(">");inspectorTab.setBounds(tabs.removeFromRight(26).reduced(1,3));railInspector.setBounds(tabs.removeFromLeft(tabs.getWidth()/2).reduced(1,3));railAnalysis.setBounds(tabs.reduced(1,3));
     railInspector.setToggleState(railTab==0,dontSendNotification);railAnalysis.setToggleState(railTab==1,dontSendNotification);
     inspectorEdge.setVisible(true);inspectorEdge.setBounds(rail.getX()-6,rail.getY(),6,rail.getHeight());
     inspectorScroll.setVisible(railTab==0);if(railTab==0){inspectorScroll.setBounds(rail.reduced(2));sizeInspector();}
     analysisArea=railTab==1?rail.reduced(4):juce::Rectangle<int>();
     analysisNote.setVisible(railTab==1);if(railTab==1){auto a=analysisArea;if(masterSpectrum.getParentComponent()!=this)addChildComponent(masterSpectrum);
      if(masterSpectrum.isOnline()){masterSpectrum.setBounds(a.removeFromTop(140));masterSpectrum.setVisible(true);}
      analysisNote.setText(String(masterSpectrum.isOnline()?"":"Output spectrum appears here while audio is running.\n\n")+"Main loudness, limiter and output are in the master section. AI Mix opens from the toolbar.",dontSendNotification);analysisNote.setBounds(a.removeFromTop(120));}}
    else{inspectorTab.setButtonText("<");inspectorTab.setBounds(rail.removeFromTop(28).reduced(2));railInspector.setBounds(rail.removeFromTop(64).reduced(2));railAnalysis.setBounds(rail.removeFromTop(64).reduced(2));inspectorScroll.setVisible(false);analysisArea={};}
    r.removeFromRight(6);}
   else{const bool left=mixerLayout==2;inspectorTab.setVisible(true);analysisArea={};
    inspectorRailWidth=inspectorShown?w+6:32;
    if(inspectorShown&&approvedTools&&!left){auto pane=r.removeFromRight(w);inspectorRailWidth=w+6;inspectorTab.setVisible(false);inspectorScroll.setVisible(true);inspectorScroll.setBounds(pane.withTrimmedRight(8).withTrimmedTop(3).withTrimmedBottom(3));sizeInspector();   /* approved: floating panel, no tab row (Sections > Inspector closes it) */
     inspectorEdge.setVisible(true);inspectorEdge.setBounds(pane.getX()-6,pane.getY(),6,pane.getHeight());r.removeFromRight(6);}
    else if(inspectorShown){auto pane=left?r.removeFromLeft(w):r.removeFromRight(w);inspectorScroll.setVisible(true);auto head=pane.removeFromTop(24);inspectorTab.setButtonText(left?"<":">");inspectorTab.setBounds((left?head.removeFromRight(24):head.removeFromLeft(24)).reduced(1,2));
     inspectorScroll.setBounds(pane.reduced(2));sizeInspector();
     inspectorEdge.setVisible(true);inspectorEdge.setBounds(left?pane.getRight():pane.getX()-6,pane.getY(),6,pane.getHeight());if(left)r.removeFromLeft(6);else r.removeFromRight(6);}
    else if(approvedTools){inspectorScroll.setVisible(false);inspectorTab.setVisible(false);inspectorRailWidth=0;}   /* approved: no collapsed tab; Sections > Inspector opens it */
    else{inspectorScroll.setVisible(false);auto tab=left?r.removeFromLeft(32):r.removeFromRight(32);inspectorTab.setButtonText(left?">":"<");inspectorTab.setTooltip("Show the Channel Inspector (channel, routing, EQ, dynamics, inserts, sends, automation, AI)");inspectorTab.setBounds(tab.removeFromTop(72).reduced(2,2));}}
  }else inspectorScroll.setVisible(mixing&&inspectorShown&&!showRacks&&!showsTimeline&&r.getWidth()>=(workspace==2?410:690));
  if(!altMixer&&inspectorScroll.isVisible()){inspectorScroll.setBounds(r.removeFromRight(std::min(286,r.getWidth()*2/5)).reduced(2));sizeInspector();}
  {const bool aiShown=workspace==2&&!showRacks&&!showsTimeline&&aiMixButton.getToggleState();aiMixButton.setVisible(workspace==2&&!showRacks&&!showsTimeline&&!approvedTools);mixerAi.setVisible(aiShown);
   if(aiShown)mixerAi.setBounds(r.removeFromBottom(std::min(std::max(210,r.getHeight()*2/5),std::max(0,r.getHeight()-260))).reduced(2));}
  rackPanel.setApproved(stripStyle==4);if(showRacks)rackPanel.setBounds(r);if(showMastering)mastering.setBounds(r);mixerPage.setVisible(mixing&&!showRacks&&!showMastering);if(!(altMixer&&mixerLayout==3&&railTab==1&&inspectorShown))masterSpectrum.setVisible(false);arrangementMix.setVisible(false);if(mixing&&!showRacks&&!showMastering){mixerPage.setBounds(r);mixerPage.approved=stripStyle==4&&(!showsTimeline||approvedArrangement);r=mixerPage.approved?mixerPage.getLocalBounds().withTrimmedLeft(17).withTrimmedRight(12).withTrimmedTop(12).withTrimmedBottom(12):mixerPage.getLocalBounds().reduced(3);
   /* approved compact mixer (design/approved-ui/main-mixer.png): strips keep their compact height (483 px plus enabled sections) and sit at the bottom; the workspace above stays free instead of stretching the faders with the window height */
   if(mixerPage.approved&&workspace==2&&!showsTimeline&&!mainMaster.isExpanded()){int want=pulse::strip::approvedCompactHeight;for(auto* s:strips)want=std::max(want,s->approvedPreferredHeight());for(int i=0;i<B&&i<outputStrips.size();++i)want=std::max(want,outputStrips[i]->approvedPreferredHeight());approvedBankHeight=want;
    if(stripStyle==4&&pulse::bridge::on()){// Pulse Design Bridge (Figma 4:60): strips 18 px right of the rail and 47 px above the bottom, Master 11 px from the right edge
     namespace FB=pulse::figma::layout::bank;const auto page=mixerPage.getLocalBounds();
     const auto anchor=mixerPage.getLocalPoint(this,juce::Point<int>(navigationRail.getRight()+(int)FB::left,getHeight()-(int)FB::bottom));   /* measured from the rail and the window bottom, as in the frame */
     const int left=std::max(0,anchor.x-5),top=anchor.y-want-3,right=std::max(0,mixerPage.getLocalPoint(this,juce::Point<int>(getWidth()-(int)FB::right,0)).x);
     r=juce::Rectangle<int>(left,std::max(0,top),std::max(0,std::min(page.getWidth(),right)-left),std::min(page.getHeight(),want+20));}
    else{r.removeFromBottom(std::min(14,std::max(0,r.getHeight()-want-20)));r.setLeft(r.getX()-8);r=r.removeFromBottom(std::min(r.getHeight(),want+20));}}else approvedBankHeight=0;   /* design: strips 18 px from the rail and 48 px above the window bottom */
   // Main Stereo Master: the FOH master section at the far right of the Mixer; the pinned master strip is unchanged.
   mainMaster.setVisible(workspace==2&&r.getWidth()>=(altMixer?320:600)&&r.getHeight()>=(altMixer?300:420));
   spectrumToggle.setVisible(false);
   if(altMixer&&mainMaster.isVisible()){
    // One master section: Main Stereo Master carries the master fader, meter, mute, limiter, rack and output, so the
    // pinned Master strip is folded into it. The spectrum sits above it (collapsible), or in the Analysis rail (layout 3).
    // PH12 unified mixer: Option A console column, 170 px compact; More widens it to about 300 px with the spectrum.
    const bool approvedMaster=stripStyle==4;
    {int n=0;const bool ins=workspace!=2||mixerBank!=1,bus=workspace==2&&mixerBank!=0;if(ins)n+=strips.size();if(bus)for(int i=0;i<B&&i<outputStrips.size();++i)++n;
     approvedPitchNow=approvedMaster&&!(inspectorShown&&workspace==2)?(pulse::bridge::on()?pulse::bridge::fitPitch(stripWidthMode,n,r.getWidth()):pulse::strip::fitPitch(stripWidthMode,n,r.getWidth())):pulse::strip::pitchFor(stripWidthMode);}   /* with the Inspector open the bank keeps its width and scrolls (design/approved-ui/inspector.png) */
    const int approvedPitch=approvedPitchNow;if(mainMaster.approved!=approvedMaster||mainMaster.panSpaceHeight!=juce::jlimit(28,40,(approvedPitch-pulse::strip::gap)/3)+24)mainMaster.setApproved(approvedMaster,juce::jlimit(28,40,(approvedPitch-pulse::strip::gap)/3)+24);
     const bool figmaBank=approvedMaster&&pulse::bridge::on();auto column=r.removeFromRight(mainMaster.isExpanded()?std::min(300,r.getWidth()/2):figmaBank?pulse::bridge::masterWidthFor(approvedPitch):approvedMaster?approvedPitch-pulse::strip::gap+pulse::strip::masterExtra:136);   // approved UI: channel-width master (4A.1 compact was 136, earlier 170)
    if(mixerLayout!=3&&mainMaster.isExpanded()){spectrumToggle.setVisible(true);spectrumToggle.setBounds(column.removeFromTop(22).reduced(2,1));
     if(spectrumOpen&&masterSpectrum.isOnline()){masterSpectrum.setBounds(column.removeFromTop(96).reduced(2));masterSpectrum.setVisible(true);}}
    mainMaster.setBounds(approvedMaster&&!mainMaster.isExpanded()?column.withTrimmedTop(3).withHeight(std::max(230,column.getHeight()-20)):column.reduced(2,0));   /* approved: same top and height as the channel strips */r.removeFromRight(figmaBank?pulse::bridge::masterGap():approvedMaster?pulse::strip::masterGap:4);   /* approved: 32 px between the bank and Master (design bridge: 33 px, Figma 4:60) */
    outputStrips[B]->setVisible(false);outputStrips[B]->setBounds(0,0,0,0);
    view.setVisible(true);if(approvedMaster&&inspectorShown&&workspace==2&&approvedPitch>0&&r.getWidth()>approvedPitch)r.setWidth((r.getWidth()-5)/approvedPitch*approvedPitch+5);   /* Inspector open (design/approved-ui/inspector.png): whole strips only, the bank scrolls */
    view.setBounds(r);
   }else
   // The spectrum only has something to show with audio running; offline its space goes to the strips.
   if(mainMaster.isVisible())mainMaster.setBounds(r.removeFromRight(r.getWidth()>=1000?236:206).reduced(2,0));
   if(!altMixer&&masterSpectrum.isOnline()&&r.getWidth()>=380&&r.getHeight()>=100){
    masterSpectrum.setBounds(r.removeFromRight(std::min(150,r.getWidth()/4)).reduced(2,0));
    masterSpectrum.setVisible(true);
   }
   const bool arrangementMasterOff=approvedArrangement&&!arrangementMasterShown;if(arrangementMasterOff){outputStrips[B]->setVisible(false);view.setVisible(!showsTimeline);view.setBounds(r);}
   else if(!(altMixer&&mainMaster.isVisible())){auto* masterStrip=outputStrips[B];masterStrip->setVisible(true);auto pinned=r.removeFromRight(std::min(144,std::max(76,r.getWidth()/3)));masterStrip->setBounds(pinned.reduced(2,0));r.removeFromRight(std::min(4,r.getWidth()));view.setVisible(!showsTimeline);view.setBounds(r);}
   arrangementMix.setVisible(showsTimeline);
   if(showsTimeline){timelineArrangement.refresh();arrangementMix.setApproved(approvedArrangement);arrangementMix.setBounds(r);arrangementMix.refresh();}
   const bool showInputs=workspace!=2||mixerBank!=1,showBusStrips=workspace==2&&mixerBank!=0;const bool unified=altMixer&&workspace==2;int width=unified?(stripStyle==4?approvedPitchNow:pulse::strip::pitchFor(stripWidthMode)):approvedArrangement?196:detailMode?118:workspace==7?(getWidth()>=1600?136:getWidth()>=1200?108:86):narrowStrips.getToggleState()?58:84;int x=5;const int height=approvedArrangement?std::max(150,r.getHeight()-8):std::max(detailMode?375:230,r.getHeight()-20);const int stripInset=unified&&stripStyle==4&&pulse::bridge::on()?pulse::bridge::stripGap():4;   /* design bridge: 116 px strips on a 118 px pitch */for(auto* s:strips){s->setVisible(showInputs);if(showInputs){s->setBounds(x,3,approvedArrangement?width-16:width-stripInset,height);x+=width;}}for(int i=0;i<outputStrips.size();++i){auto* s=outputStrips[i];bool visible=i==B?!(altMixer&&mainMaster.isVisible())&&!arrangementMasterOff:showBusStrips;s->setVisible(visible);if(visible){if(i==B){master.setVisible(true);s->update("Master");}else{busSliders[i].setVisible(true);s->setBounds(x,3,unified?width-stripInset:66,height);s->update(customNames[i]);x+=unified?width:70;}}}bank.setSize(std::max(view.getWidth()-14,unified&&stripStyle==4?x-2:x+3),height+6);   /* approved: no scroll bar when every strip fits (the last strip ends 4 px before x) */mixerPage.setEmptyHint(strips.isEmpty()&&showInputs&&view.getParentComponent()==&mixerPage?view.getBounds().withRight(std::min(view.getRight(),master.isVisible()&&master.getParentComponent()==&mixerPage?master.getX()-8:view.getRight())):juce::Rectangle<int>());}
  repaint();
 }
 void timerCallback() override {e.pollCycle();e.refreshMidiTempo();productionTick();if(mainMaster.isShowing())mainMaster.update();if(watchDevices)deviceMonitor.tick(deviceDialog!=nullptr);if(e.clipLoop&&!e.transport.isPlaying())e.stopClipLoop();bool edit=e.canEditInserts();if(watchDevices&&edit&&autosave.getToggleState()&&deviceDialog==nullptr&&timelineDialog==nullptr&&Time::getMillisecondCounterHiRes()-lastSnapshot>=120000){lastSnapshot=Time::getMillisecondCounterHiRes();auto error=saveProjectTo(recoveryFile());recoveryStatus.setText(error.isEmpty()?"Recovery snapshot saved.":error,dontSendNotification);}addTrack.setEnabled(edit);deleteTrack.setEnabled(edit&&!strips.isEmpty());auto inputs=activeInputs();const bool relayout=shownLayoutSerial!=e.layoutSerial.load();shownLayoutSerial=e.layoutSerial.load();for(auto* s:strips)s->refreshInputs(inputs,relayout);refreshSettingsPages();if(dashboard.isVisible()){dashboard.setSession(projectName,mode.getText(),customNames);dashboard.refresh();}if(setlist.isVisible())setlist.refresh();if(matrix.isVisible())matrix.refresh();if(scenes.isVisible())scenes.refresh(e.enabled.load(),autosave.getToggleState(),recoveryStatus.getText());if(audioDevicePage.isVisible())audioDevicePage.refresh();if(externalPage.isVisible())externalPage.refresh();if(inspectorScroll.isShowing())inspector.refresh();if(bypassEffect.getToggleState()!=e.pluginBypass.load())bypassEffect.setToggleState(e.pluginBypass.load(),dontSendNotification);if(rackPanel.isVisible())rackPanel.refresh();if(mastering.isVisible())mastering.refresh();if(recordInfo.isVisible()){recordInfo.setText((e.trackRecorder.active()?String("Recording armed tracks"):e.multitrack.active()?String("Recording raw inputs"):String("Input capture idle"))+" | errors "+String((int)e.multitrack.missedBlocks.load()),dontSendNotification);recordInputs.setEnabled(!e.multitrack.active()&&!e.trackRecorder.active());}broadcastPage.tick();if(broadcastPage.isVisible())broadcastPage.refresh();if(aiPage.isVisible())aiPage.refresh(mode.getSelectedId());if(analyticsPage.isVisible())analyticsPage.refresh();monitor.mixMode=mode.getSelectedId();for(int b=0;b<B;++b)monitor.names[b]=customNames[b];if(monitor.isVisible())monitor.refresh();auto* device=e.devices.getCurrentAudioDevice();
  if(arrangementDevicePanel.isVisible())arrangementDevicePanel.refresh(device);
  if(arrangementMix.isVisible()){
   if(!e.timeline)resized();
   else{timelineArrangement.refresh();arrangementMix.refresh();}
  }else if(timelineMixAvailable!=(e.timeline!=nullptr&&(workspaces.is(Workspace::Mixer)&&!rackButton.getToggleState()||(workspaces.is(Workspace::Recording)&&!arrangementMixerHidden))))resized();
  {const bool wasOnline=masterSpectrum.isOnline();masterSpectrum.setDeviceRate(device&&device->isPlaying()&&!e.deviceFault.load()?device->getCurrentSampleRate():0.0);if(wasOnline!=masterSpectrum.isOnline()&&mixerPage.isVisible())resized();}
  deviceMetrics.setText(device?String(device->getCurrentSampleRate()/1000,1)+" kHz | CPU "+String(e.devices.getCpuUsage()*100,0)+"%":"Audio offline",dontSendNotification);if(repeatPlayback&&repeatStarted&&!e.clipLoop&&e.transport.hasStreamFinished()&&device&&device->isPlaying()){e.transport.setPosition(0);e.transport.start();}if(e.transport.isPlaying())repeatStarted=true;subtitle.setText(projectName+" | "+(device?String(device->getCurrentSampleRate()/1000,1)+" kHz":"Audio offline"),dontSendNotification);const auto engineState=e.engineStatus();headerBar.updateTransport(e.transport.isPlaying(),e.stereoRecording.load(),repeatPlayback||e.clipLoop!=nullptr,e.playbackClick.load(),engineState.text,engineState.all.joinIntoString(" | "),engineState.level==3?pulse::look::c(0xffff5d5d):engineState.level==2?pulse::look::c(0xffffb547):engineState.level==1?pulse::look::c(0xff53d69a):PulseTheme::muted,e.transport.getCurrentPosition(),e.projectBpm.load(),e.projectBeats.load(),e.peak.load());navigationRail.setSession(projectName,device&&device->isPlaying()&&!e.deviceFault.load());if(arrangement.isVisible())arrangement.refreshMode();bool active=e.enabled.load() && e.devices.getCurrentAudioDevice()!=nullptr && !e.deviceFault.load() && !e.alignmentFault.load() && e.peak.load()<0.9f && e.callbackDeadline.latestPermille.load()<900; bool anySolo=false; for(auto& c:e.ch) anySolo|=c.solo.load(); for(int i=0;i<outputStrips.size();++i)if(outputStrips[i]->isShowing()&&(i==B||outputStrips[i]->getBounds().intersects(view.getViewArea())))outputStrips[i]->update(i==B?String("Master"):customNames[i]);for(int b=0;b<B;++b)if(busLabels[b].isVisible())busLabels[b].setText(customNames[b]+"  "+String(Decibels::gainToDecibels(e.busPeak[b].load()),1)+" dBFS",dontSendNotification);bool speechNow=false;for(auto* s:strips)if(s->role.getSelectedId()==3&&!s->c.mute.load()&&s->c.peak.load()>.015f)speechNow=true;speechHoldTicks=active&&!anySolo?(speechNow?30:std::max(0,speechHoldTicks-1)):0;for(auto* s:strips){s->updateAuto(mode.getSelectedId(),active&&!anySolo,aiPage.getMixProfile(),speechHoldTicks>0);if(view.isShowing()&&s->getBounds().intersects(view.getViewArea())){s->refreshInserts();s->refreshDisplay();}}int unmuted=0; for(auto& c:e.ch) if(!c.mute.load()) ++unmuted; routeStatus.setText(!e.started?"Connect an audio interface to monitor":!e.enabled.load()?"Live inputs OFF":unmuted==0?"All channels muted - unmute one input":anySolo?"Auto paused: solo active":e.peak.load()>=0.9f?"Auto paused: high master peak":mode.getSelectedId()==1?"Manual mixing":"Auto ready | Stereo meter: post fader",dontSendNotification);statusBar.setDriver(device?device->getTypeName():String());/* offline is already stated on the left */status.setText((device&&device->isPlaying()?String("Connected | ")+String(device->getCurrentSampleRate()/1000,1)+" kHz / "+String(device->getCurrentBufferSizeSamples()):String("Audio offline"))+" | CPU "+String(e.devices.getCpuUsage()*100,1)+"% | Peak "+String(Decibels::gainToDecibels(e.peak.load(),-100.f),1)+" dBFS | Write errors "+String((int)e.missedWrites.load()),dontSendNotification);}
};
class App : public JUCEApplication {std::unique_ptr<DocumentWindow> window; ConsoleLook look; std::unique_ptr<pulse::sandbox::Worker> sandboxWorker; public: const String getApplicationName() override{return "Pulse Studio";} const String getApplicationVersion() override{return pulse::update::currentVersion();} void initialise(const String& args) override {if(args.contains("--design-bridge off")||args.contains("--design-bridge=off"))pulse::bridge::enabledFlag()=false;   /* A/B: earlier approved chrome instead of the Figma bridge */if(args.contains("--scan-plugin-helper")||args.contains("--render-instrument")||args.contains(pulse::sandbox::processId))pulse::platform::exitImmediatelyOnCrash();/* helper processes: a crash ends them at once (no OS crash reporter) */if((sandboxWorker=pulse::sandbox::startWorkerIfRequested(args)))return;/* plugin sandbox helper: no window, no audio device */PulseTheme::apply(look);LookAndFeel::setDefaultLookAndFeel(&look);pulse::look::startup(&look,args);/* approved UI: appearance palette */auto arguments=getCommandLineParameterArray();if(arguments.size()==2&&arguments[0]=="--scan-plugin-helper"){File req(arguments[1]);MessageManager::callAsync([this,req]{bool ok=pulse::runPluginScanRequest(req);setApplicationReturnValue(ok?0:1);quit();});return;}if(arguments.size()==2&&arguments[0]=="--render-instrument"){File req(arguments[1]);MessageManager::callAsync([this,req]{auto error=pulse::renderInstrumentRequest(req);req.getSiblingFile("result.txt").replaceWithText(error);setApplicationReturnValue(error.isEmpty()?0:1);quit();});return;}if(args.contains("--test-asio")){MessageManager::callAsync([this]{bool ok=false;
#if JUCE_WINDOWS && JUCE_ASIO
 AudioDeviceManager manager;for(auto* t:manager.getAvailableDeviceTypes())if(t->getTypeName().equalsIgnoreCase("ASIO"))ok=true;
#endif
 setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-broadcast-inventory")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();const bool ok=pulse::runNativeTest("testBroadcastInventory",pulse::testBroadcastInventory);setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase3-audit")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testP3ASourceIds",pulse::testP3ASourceIds)&&ok;ok=pulse::runNativeTest("testP3ALargeDeviceInstruments",pulse::testP3ALargeDeviceInstruments)&&ok;ok=pulse::runNativeTest("testP3AInstrumentBroadcast",pulse::testP3AInstrumentBroadcast)&&ok;ok=pulse::runNativeTest("testP3ADeviceChanges",pulse::testP3ADeviceChanges)&&ok;ok=pulse::runNativeTest("testP3AStageProfile",pulse::testP3AStageProfile)&&ok;ok=pulse::runNativeTest("testP3APluginLatency",pulse::testP3APluginLatency)&&ok;ok=pulse::runNativeTest("testP3AHelperBudget",pulse::testP3AHelperBudget)&&ok;ok=pulse::runNativeTest("testP3AProjectSourceIds",[]{auto preview=std::make_unique<Main>(false);return preview->testP3AProjectSourceIds();})&&ok;ok=pulse::runNativeTest("testP3ASettingsWindow",[]{auto preview=std::make_unique<Main>(false);return preview->testP3ASettingsWindow();})&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase3")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testPhase3ChannelLayout",pulse::testPhase3ChannelLayout)&&ok;ok=pulse::runNativeTest("testPhase3DeviceMatrix",pulse::testPhase3DeviceMatrix)&&ok;ok=pulse::runNativeTest("testPhase3StripRouting",pulse::testPhase3StripRouting)&&ok;ok=pulse::runNativeTest("testPhase3Outputs",pulse::testPhase3Outputs)&&ok;ok=pulse::runNativeTest("testPhase3BusDefaults",pulse::testPhase3BusDefaults)&&ok;ok=pulse::runNativeTest("testPhase3Settings",[]{auto preview=std::make_unique<Main>(false);return preview->testPhase3Settings();})&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase2")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testPhase2MainLatency",pulse::testPhase2MainLatency)&&ok;ok=pulse::runNativeTest("testPhase2MonitorLatency",pulse::testPhase2MonitorLatency)&&ok;ok=pulse::runNativeTest("testPhase2Isolation",pulse::testPhase2Isolation)&&ok;ok=pulse::runNativeTest("testPhase2PdcIsolation",pulse::testPhase2PdcIsolation)&&ok;ok=pulse::runNativeTest("testPhase2SmallBuffers",pulse::testPhase2SmallBuffers)&&ok;ok=pulse::runNativeTest("testPhase2CallbackDeadline",pulse::testPhase2CallbackDeadline)&&ok;ok=pulse::runNativeTest("testPhase2AllocationSafety",pulse::testPhase2AllocationSafety)&&ok;ok=pulse::runNativeTest("testPhase2Workload",pulse::testPhase2Workload)&&ok;ok=pulse::runNativeTest("testPhase2ChannelEdits",pulse::testPhase2ChannelEdits)&&ok;ok=pulse::runNativeTest("testPhase2DeviceRecovery",pulse::testPhase2DeviceRecovery)&&ok;ok=pulse::runNativeTest("testPhase2LatencyReport",pulse::testPhase2LatencyReport)&&ok;ok=pulse::runNativeTest("testPhase2MonitorPanel",pulse::testPhase2MonitorPanel)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase1-audit")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testPhase1Isolation",pulse::testPhase1Isolation)&&ok;ok=pulse::runNativeTest("testPhase1BroadcastPath",pulse::testPhase1BroadcastPath)&&ok;ok=pulse::runNativeTest("testPhase1Transients",pulse::testPhase1Transients)&&ok;ok=pulse::runNativeTest("testPhase1RealtimeSafety",pulse::testPhase1RealtimeSafety)&&ok;ok=pulse::runNativeTest("testPhase1Latency",pulse::testPhase1Latency)&&ok;ok=pulse::runNativeTest("testPhase1StructuralStall",pulse::testPhase1StructuralStall)&&ok;ok=pulse::runNativeTest("testPhase1StructuralRecovery",pulse::testPhase1StructuralRecovery)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-io")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testUniversalRouting",pulse::testUniversalRouting)&&ok;ok=pulse::runNativeTest("testDevicePolicy",pulse::testDevicePolicy)&&ok;ok=pulse::runNativeTest("testAudioDeviceChannels",pulse::testAudioDeviceChannels)&&ok;ok=pulse::runNativeTest("testChannelCountMatrix",pulse::testChannelCountMatrix)&&ok;ok=pulse::runNativeTest("testOutputAssignment",pulse::testOutputAssignment)&&ok;ok=pulse::runNativeTest("testIndependentMixers",pulse::testIndependentMixers)&&ok;ok=pulse::runNativeTest("testHardwareAssignment",[]{auto preview=std::make_unique<Main>(false);return preview->testHardwareAssignment();})&&ok;ok=pulse::runNativeTest("testControlRoom",[]{return pulse::testControlRoom();})&&ok;ok=pulse::runNativeTest("testRoutingGraph",pulse::testRoutingGraph)&&ok;ok=pulse::runNativeTest("testBusRouting",pulse::testBusRouting)&&ok;ok=pulse::runNativeTest("testRoutingFeedback",pulse::testRoutingFeedback)&&ok;ok=pulse::runNativeTest("testRoutingIsolation",pulse::testRoutingIsolation)&&ok;ok=pulse::runNativeTest("testRoutingPresets",pulse::testRoutingPresets)&&ok;ok=pulse::runNativeTest("testOutputMixes",pulse::testOutputMixes)&&ok;ok=pulse::runNativeTest("testBroadcastCopies",pulse::testBroadcastCopies)&&ok;ok=pulse::runNativeTest("testMasterOutputIsolation",[]{return pulse::testMasterOutputIsolation();})&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase6")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testBroadcastPdc",pulse::testBroadcastPdc)&&ok;ok=pulse::runNativeTest("testPdcIsolation",pulse::testPdcIsolation)&&ok;ok=pulse::runNativeTest("testPdcSendsSidechain",pulse::testPdcSendsSidechain)&&ok;ok=pulse::runNativeTest("testPdcCrashSafe",pulse::testPdcCrashSafe)&&ok;ok=pulse::runNativeTest("testHardwareInsert",pulse::testHardwareInsert)&&ok;ok=pulse::runNativeTest("testBroadcastAvSync",pulse::testBroadcastAvSync)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase7")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testEditStretch",pulse::testEditStretch)&&ok;ok=pulse::runNativeTest("testEditTransients",pulse::testEditTransients)&&ok;ok=pulse::runNativeTest("testEditClipOps",pulse::testEditClipOps)&&ok;ok=pulse::runNativeTest("testEditTakes",pulse::testEditTakes)&&ok;ok=pulse::runNativeTest("testEditSpectral",pulse::testEditSpectral)&&ok;ok=pulse::runNativeTest("testEditAudioToMidi",pulse::testEditAudioToMidi)&&ok;ok=pulse::runNativeTest("testEditWaveform",pulse::testEditWaveform)&&ok;ok=pulse::runNativeTest("testEditPlaybackSync",pulse::testEditPlaybackSync)&&ok;ok=pulse::runNativeTest("testEditRecall",[]{return pulse::testEditRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testEditUndo",pulse::testEditUndo)&&ok;ok=pulse::runNativeTest("testEditPerformance",pulse::testEditPerformance)&&ok;ok=pulse::runNativeTest("testEditIsolation",pulse::testEditIsolation)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase9")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testNativePlayback",pulse::testNativePlayback)&&ok;ok=pulse::runNativeTest("testNativePolyphony",pulse::testNativePolyphony)&&ok;ok=pulse::runNativeTest("testNativeExpression",pulse::testNativeExpression)&&ok;ok=pulse::runNativeTest("testNativeOrgan",pulse::testNativeOrgan)&&ok;ok=pulse::runNativeTest("testSamplerImport",pulse::testSamplerImport)&&ok;ok=pulse::runNativeTest("testSamplerMapping",pulse::testSamplerMapping)&&ok;ok=pulse::runNativeTest("testDrumSampler",pulse::testDrumSampler)&&ok;ok=pulse::runNativeTest("testSoundLibrary",pulse::testSoundLibrary)&&ok;ok=pulse::runNativeTest("testPresetSwitching",pulse::testPresetSwitching)&&ok;ok=pulse::runNativeTest("testKeyboardLayering",pulse::testKeyboardLayering)&&ok;ok=pulse::runNativeTest("testNativeRecall",[]{return pulse::testNativeRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testNativeCpuLoad",pulse::testNativeCpuLoad)&&ok;ok=pulse::runNativeTest("testNativeAudioSafety",pulse::testNativeAudioSafety)&&ok;ok=pulse::runNativeTest("testNativeIsolation",pulse::testNativeIsolation)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase8")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testMidiPianoRoll",pulse::testMidiPianoRoll)&&ok;ok=pulse::runNativeTest("testMidiQuantize",pulse::testMidiQuantize)&&ok;ok=pulse::runNativeTest("testMidiChordsScales",pulse::testMidiChordsScales)&&ok;ok=pulse::runNativeTest("testMidiEffects",pulse::testMidiEffects)&&ok;ok=pulse::runNativeTest("testMidiEffectsLive",pulse::testMidiEffectsLive)&&ok;ok=pulse::runNativeTest("testStepSequencer",pulse::testStepSequencer)&&ok;ok=pulse::runNativeTest("testMidiControllers",pulse::testMidiControllers)&&ok;ok=pulse::runNativeTest("testMidiRouting",pulse::testMidiRouting)&&ok;ok=pulse::runNativeTest("testMidiRecording",pulse::testMidiRecording)&&ok;ok=pulse::runNativeTest("testMidiFileIO",pulse::testMidiFileIO)&&ok;ok=pulse::runNativeTest("testMidiUndo",pulse::testMidiUndo)&&ok;ok=pulse::runNativeTest("testMidiRecall",[]{return pulse::testMidiRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testMidiStuckNotes",pulse::testMidiStuckNotes)&&ok;ok=pulse::runNativeTest("testMidiIsolation",pulse::testMidiIsolation)&&ok;ok=pulse::runNativeTest("testMidiPerformance",pulse::testMidiPerformance)&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-audit-repeat")){
 MessageManager::callAsync([this]{
  pulse::testLog().deleteFile();bool ok=true;
  for(int i=0;i<20;++i){
   ok=pulse::runNativeTest("testMidiRecording",pulse::testMidiRecording)&&ok;
   ok=pulse::runNativeTest("testSandboxProject",[]{auto m=std::make_unique<Main>(false);m->enableProductionTracks();m->syncTracks();return m->testSandboxProject();})&&ok;
  }
  setApplicationReturnValue(ok?0:1);quit();
 });return;}if(args.contains("--test-stems")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testStemSource",pulse::testStemSource)&&ok;ok=pulse::runNativeTest("testOutputMixes",pulse::testOutputMixes)&&ok;ok=pulse::runNativeTest("testBroadcastCopies",pulse::testBroadcastCopies)&&ok;ok=pulse::runNativeTest("testOnlineUpdate",pulse::testOnlineUpdate)&&ok;ok=pulse::runNativeTest("testProduction",pulse::testProduction)&&ok;ok=pulse::runNativeTest("testProjectRecall",pulse::testProjectRecall)&&ok;ok=pulse::runNativeTest("testDynamicMixer",pulse::testDynamicMixer)&&ok;ok=pulse::runNativeTest("testDevicePolicy",pulse::testDevicePolicy)&&ok;ok=pulse::runNativeTest("testAudioDeviceChannels",pulse::testAudioDeviceChannels)&&ok;ok=pulse::runNativeTest("testChannelCountMatrix",pulse::testChannelCountMatrix)&&ok;ok=pulse::runNativeTest("testOutputAssignment",pulse::testOutputAssignment)&&ok;ok=pulse::runNativeTest("testIndependentMixers",pulse::testIndependentMixers)&&ok;ok=pulse::runNativeTest("testPhase1Isolation",pulse::testPhase1Isolation)&&ok;ok=pulse::runNativeTest("testPhase1BroadcastPath",pulse::testPhase1BroadcastPath)&&ok;ok=pulse::runNativeTest("testPhase1Transients",pulse::testPhase1Transients)&&ok;ok=pulse::runNativeTest("testPhase1RealtimeSafety",pulse::testPhase1RealtimeSafety)&&ok;ok=pulse::runNativeTest("testPhase1Latency",pulse::testPhase1Latency)&&ok;ok=pulse::runNativeTest("testPhase1StructuralStall",pulse::testPhase1StructuralStall)&&ok;ok=pulse::runNativeTest("testPhase1StructuralRecovery",pulse::testPhase1StructuralRecovery)&&ok;ok=pulse::runNativeTest("testPhase2MainLatency",pulse::testPhase2MainLatency)&&ok;ok=pulse::runNativeTest("testPhase2MonitorLatency",pulse::testPhase2MonitorLatency)&&ok;ok=pulse::runNativeTest("testPhase2Isolation",pulse::testPhase2Isolation)&&ok;ok=pulse::runNativeTest("testPhase2PdcIsolation",pulse::testPhase2PdcIsolation)&&ok;ok=pulse::runNativeTest("testPhase2SmallBuffers",pulse::testPhase2SmallBuffers)&&ok;ok=pulse::runNativeTest("testPhase2CallbackDeadline",pulse::testPhase2CallbackDeadline)&&ok;ok=pulse::runNativeTest("testPhase2AllocationSafety",pulse::testPhase2AllocationSafety)&&ok;ok=pulse::runNativeTest("testPhase2Workload",pulse::testPhase2Workload)&&ok;ok=pulse::runNativeTest("testPhase2ChannelEdits",pulse::testPhase2ChannelEdits)&&ok;ok=pulse::runNativeTest("testPhase2DeviceRecovery",pulse::testPhase2DeviceRecovery)&&ok;ok=pulse::runNativeTest("testPhase2LatencyReport",pulse::testPhase2LatencyReport)&&ok;ok=pulse::runNativeTest("testPhase2MonitorPanel",pulse::testPhase2MonitorPanel)&&ok;ok=pulse::runNativeTest("testBroadcastInventory",pulse::testBroadcastInventory)&&ok;ok=pulse::runNativeTest("testUniversalRouting",pulse::testUniversalRouting)&&ok;ok=pulse::runNativeTest("testHardwareAssignment",[]{auto preview=std::make_unique<Main>(false);return preview->testHardwareAssignment();})&&ok;ok=pulse::runNativeTest("testConsolidated",pulse::testConsolidated)&&ok;ok=pulse::runNativeTest("testLiveAutomationEdit",pulse::testLiveAutomationEdit)&&ok;ok=pulse::runNativeTest("testSendCompensation",[]{if(!pulse::testSendCompensation())return false;auto preview=std::make_unique<Main>(false);auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-send-comp","");dir.createDirectory();const bool r=preview->testArrangementSends(dir);dir.deleteRecursively();return r;})&&ok;ok=pulse::runNativeTest("testTrackUpgrade",pulse::testTrackUpgrade)&&ok;ok=pulse::runNativeTest("testTimeline",pulse::testTimeline)&&ok;ok=pulse::runNativeTest("testMusic",pulse::testMusic)&&ok;ok=pulse::runNativeTest("testProductionUpgrade",pulse::testProductionUpgrade)&&ok;ok=pulse::runNativeTest("testMidiLatency",[]{auto preview=std::make_unique<Main>(false);return preview->testMidiLatency();})&&ok;ok=pulse::runNativeTest("testArrangementControls",[]{auto preview=std::make_unique<Main>(false);return preview->testArrangementControls();})&&ok;ok=pulse::runNativeTest("testMixerControls",[]{auto preview=std::make_unique<Main>(false);return preview->testMixerControls();})&&ok;ok=pulse::runNativeTest("testAiAutoMix",[]{auto preview=std::make_unique<Main>(false);return preview->testAiAutoMix();})&&ok;ok=pulse::runNativeTest("testProMix",[]{auto preview=std::make_unique<Main>(false);return preview->testProMix();})&&ok;ok=pulse::runNativeTest("testPluginScanning",[]{auto preview=std::make_unique<Main>(false);return preview->testPluginScanning();})&&ok;ok=pulse::runNativeTest("testPluginScanHelper",pulse::testPluginScanHelper)&&ok;ok=pulse::runNativeTest("testWorkspaceNavigation",[]{auto preview=std::make_unique<Main>(false);return preview->testWorkspaceNavigation();})&&ok;ok=pulse::runNativeTest("testPhase3ChannelLayout",pulse::testPhase3ChannelLayout)&&ok;ok=pulse::runNativeTest("testPhase3DeviceMatrix",pulse::testPhase3DeviceMatrix)&&ok;ok=pulse::runNativeTest("testPhase3StripRouting",pulse::testPhase3StripRouting)&&ok;ok=pulse::runNativeTest("testPhase3Outputs",pulse::testPhase3Outputs)&&ok;ok=pulse::runNativeTest("testPhase3BusDefaults",pulse::testPhase3BusDefaults)&&ok;ok=pulse::runNativeTest("testPhase3Settings",[]{auto preview=std::make_unique<Main>(false);return preview->testPhase3Settings();})&&ok;ok=pulse::runNativeTest("testP3ASourceIds",pulse::testP3ASourceIds)&&ok;ok=pulse::runNativeTest("testP3ALargeDeviceInstruments",pulse::testP3ALargeDeviceInstruments)&&ok;ok=pulse::runNativeTest("testP3AInstrumentBroadcast",pulse::testP3AInstrumentBroadcast)&&ok;ok=pulse::runNativeTest("testP3ADeviceChanges",pulse::testP3ADeviceChanges)&&ok;ok=pulse::runNativeTest("testP3AStageProfile",pulse::testP3AStageProfile)&&ok;ok=pulse::runNativeTest("testP3APluginLatency",pulse::testP3APluginLatency)&&ok;ok=pulse::runNativeTest("testP3AHelperBudget",pulse::testP3AHelperBudget)&&ok;ok=pulse::runNativeTest("testP3AProjectSourceIds",[]{auto preview=std::make_unique<Main>(false);return preview->testP3AProjectSourceIds();})&&ok;ok=pulse::runNativeTest("testP3ASettingsWindow",[]{auto preview=std::make_unique<Main>(false);return preview->testP3ASettingsWindow();})&&ok;ok=pulse::runNativeTest("testRecordingRoundTrip",[]{auto preview=std::make_unique<Main>(false);return preview->testRecordingRoundTrip();})&&ok;ok=pulse::runNativeTest("testScenePersistence",[]{auto f=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-scenes-test.pulse");f.deleteFile();bool r;{auto a=std::make_unique<Main>(false);r=a->testScenePersistence(f);}if(r){auto b=std::make_unique<Main>(false);r=b->testSceneReopen(f);}f.deleteFile();f.getSiblingFile(f.getFileName()+".bak").deleteFile();return r;})&&ok;ok=pulse::runNativeTest("testSessionMarkers",[]{auto preview=std::make_unique<Main>(false);return preview->testSessionMarkers();})&&ok;ok=pulse::runNativeTest("testCueLaunch",[]{auto preview=std::make_unique<Main>(false);return preview->testCueLaunch();})&&ok;ok=pulse::runNativeTest("testTempoTransitions",[]{auto preview=std::make_unique<Main>(false);return preview->testTempoTransitions();})&&ok;ok=pulse::runNativeTest("testTempoBroadcastAutomation",[]{auto preview=std::make_unique<Main>(false);return preview->testTempoBroadcastAutomation();})&&ok;ok=pulse::runNativeTest("testBroadcastAutomation",[]{auto preview=std::make_unique<Main>(false);return preview->testBroadcastAutomation();})&&ok;ok=pulse::runNativeTest("testBroadcastCompressor",[]{auto preview=std::make_unique<Main>(false);return preview->testBroadcastCompressor();})&&ok;ok=pulse::runNativeTest("testBroadcastProgramEngine",[]{return pulse::testBroadcastProgramEngine();})&&ok;ok=pulse::runNativeTest("testControlRoom",[]{return pulse::testControlRoom();})&&ok;ok=pulse::runNativeTest("testRoutingGraph",pulse::testRoutingGraph)&&ok;ok=pulse::runNativeTest("testBusRouting",pulse::testBusRouting)&&ok;ok=pulse::runNativeTest("testRoutingSends",pulse::testRoutingSends)&&ok;ok=pulse::runNativeTest("testRoutingSidechain",pulse::testRoutingSidechain)&&ok;ok=pulse::runNativeTest("testRoutingLatency",pulse::testRoutingLatency)&&ok;ok=pulse::runNativeTest("testRoutingFeedback",pulse::testRoutingFeedback)&&ok;ok=pulse::runNativeTest("testRoutingIsolation",pulse::testRoutingIsolation)&&ok;ok=pulse::runNativeTest("testRoutingPresets",pulse::testRoutingPresets)&&ok;ok=pulse::runNativeTest("testRoutingRecall",[]{auto f=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-routing-recall",".pulse");bool r;{auto a=std::make_unique<Main>(false);r=a->testRoutingRecall(f);}f.deleteFile();f.getSiblingFile(f.getFileName()+".bak").deleteFile();return r;})&&ok;ok=pulse::runNativeTest("testBroadcastPdc",pulse::testBroadcastPdc)&&ok;ok=pulse::runNativeTest("testPdcIsolation",pulse::testPdcIsolation)&&ok;ok=pulse::runNativeTest("testPdcSendsSidechain",pulse::testPdcSendsSidechain)&&ok;ok=pulse::runNativeTest("testPdcCrashSafe",pulse::testPdcCrashSafe)&&ok;ok=pulse::runNativeTest("testHardwareInsert",pulse::testHardwareInsert)&&ok;ok=pulse::runNativeTest("testBroadcastAvSync",pulse::testBroadcastAvSync)&&ok;ok=pulse::runNativeTest("testEditStretch",pulse::testEditStretch)&&ok;ok=pulse::runNativeTest("testEditTransients",pulse::testEditTransients)&&ok;ok=pulse::runNativeTest("testEditClipOps",pulse::testEditClipOps)&&ok;ok=pulse::runNativeTest("testEditTakes",pulse::testEditTakes)&&ok;ok=pulse::runNativeTest("testEditSpectral",pulse::testEditSpectral)&&ok;ok=pulse::runNativeTest("testEditAudioToMidi",pulse::testEditAudioToMidi)&&ok;ok=pulse::runNativeTest("testEditWaveform",pulse::testEditWaveform)&&ok;ok=pulse::runNativeTest("testEditPlaybackSync",pulse::testEditPlaybackSync)&&ok;ok=pulse::runNativeTest("testEditRecall",[]{return pulse::testEditRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testEditUndo",pulse::testEditUndo)&&ok;ok=pulse::runNativeTest("testEditPerformance",pulse::testEditPerformance)&&ok;ok=pulse::runNativeTest("testEditIsolation",pulse::testEditIsolation)&&ok;ok=pulse::runNativeTest("testMidiPianoRoll",pulse::testMidiPianoRoll)&&ok;ok=pulse::runNativeTest("testMidiQuantize",pulse::testMidiQuantize)&&ok;ok=pulse::runNativeTest("testMidiChordsScales",pulse::testMidiChordsScales)&&ok;ok=pulse::runNativeTest("testMidiEffects",pulse::testMidiEffects)&&ok;ok=pulse::runNativeTest("testMidiEffectsLive",pulse::testMidiEffectsLive)&&ok;ok=pulse::runNativeTest("testStepSequencer",pulse::testStepSequencer)&&ok;ok=pulse::runNativeTest("testMidiControllers",pulse::testMidiControllers)&&ok;ok=pulse::runNativeTest("testMidiRouting",pulse::testMidiRouting)&&ok;ok=pulse::runNativeTest("testMidiRecording",pulse::testMidiRecording)&&ok;ok=pulse::runNativeTest("testMidiFileIO",pulse::testMidiFileIO)&&ok;ok=pulse::runNativeTest("testMidiUndo",pulse::testMidiUndo)&&ok;ok=pulse::runNativeTest("testMidiRecall",[]{return pulse::testMidiRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testMidiStuckNotes",pulse::testMidiStuckNotes)&&ok;ok=pulse::runNativeTest("testMidiIsolation",pulse::testMidiIsolation)&&ok;ok=pulse::runNativeTest("testMidiPerformance",pulse::testMidiPerformance)&&ok;ok=pulse::runNativeTest("testNativePlayback",pulse::testNativePlayback)&&ok;ok=pulse::runNativeTest("testNativePolyphony",pulse::testNativePolyphony)&&ok;ok=pulse::runNativeTest("testNativeExpression",pulse::testNativeExpression)&&ok;ok=pulse::runNativeTest("testNativeOrgan",pulse::testNativeOrgan)&&ok;ok=pulse::runNativeTest("testSamplerImport",pulse::testSamplerImport)&&ok;ok=pulse::runNativeTest("testSamplerMapping",pulse::testSamplerMapping)&&ok;ok=pulse::runNativeTest("testDrumSampler",pulse::testDrumSampler)&&ok;ok=pulse::runNativeTest("testSoundLibrary",pulse::testSoundLibrary)&&ok;ok=pulse::runNativeTest("testPresetSwitching",pulse::testPresetSwitching)&&ok;ok=pulse::runNativeTest("testKeyboardLayering",pulse::testKeyboardLayering)&&ok;ok=pulse::runNativeTest("testNativeRecall",[]{return pulse::testNativeRecall([](const std::function<bool(pulse::RecallHost&)>& use){auto m=std::make_unique<Main>(false);auto host=m->recallHostForTest();return use(host);});})&&ok;ok=pulse::runNativeTest("testNativeCpuLoad",pulse::testNativeCpuLoad)&&ok;ok=pulse::runNativeTest("testNativeAudioSafety",pulse::testNativeAudioSafety)&&ok;ok=pulse::runNativeTest("testNativeIsolation",pulse::testNativeIsolation)&&ok;ok=pulse::runNativeTest("testMasterOutputIsolation",[]{return pulse::testMasterOutputIsolation();})&&ok;ok=pulse::runNativeTest("testMainStereoMaster",[]{auto preview=std::make_unique<Main>(false);return preview->testMainStereoMaster();})&&ok;ok=pulse::runNativeTest("testUnifiedMixer",[]{auto preview=std::make_unique<Main>(false);return preview->testUnifiedMixer();})&&ok;ok=pulse::runNativeTest("testBroadcastProgramMaster",[]{auto preview=std::make_unique<Main>(false);return preview->testBroadcastProgramMaster();})&&ok;ok=pulse::runNativeTest("testSandboxInstrument",pulse::testSandboxInstrument)&&ok;ok=pulse::runNativeTest("testLiveInstrument",[]{auto preview=std::make_unique<Main>(false);return preview->testLiveInstrument();})&&ok;ok=pulse::runNativeTest("testArrangementContextMenus",[]{auto preview=std::make_unique<Main>(false);return preview->testArrangementContextMenus();})&&ok;ok=pulse::runNativeTest("testInstrumentRack",[]{auto preview=std::make_unique<Main>(false);return preview->testInstrumentRack();})&&ok;ok=pulse::runNativeTest("testAiSpectrum",[]{auto preview=std::make_unique<Main>(false);return preview->testAiSpectrum();})&&ok;ok=pulse::runNativeTest("testAiControlRoom",[]{auto preview=std::make_unique<Main>(false);return preview->testAiControlRoom();})&&ok;ok=pulse::runNativeTest("testAiEngineer",[]{auto preview=std::make_unique<Main>(false);return preview->testAiEngineer();})&&ok;ok=pulse::runNativeTest("testPluginSafety",pulse::testPluginSafety)&&ok;ok=pulse::runNativeTest("testBenchmarkSmoke",pulse::bench::smokeTest)&&ok;ok=pulse::runNativeTest("testPluginSandbox",pulse::testPluginSandbox)&&ok;ok=pulse::runNativeTest("testPluginAutomation",pulse::testPluginAutomation)&&ok;ok=pulse::runNativeTest("testSandboxTimeline",[]{auto preview=std::make_unique<Main>(false);return preview->testSandboxTimeline();})&&ok;ok=pulse::runNativeTest("testSandboxProject",[]{auto preview=std::make_unique<Main>(false);return preview->testSandboxProject();})&&ok;ok=pulse::runNativeTest("testP4AMainToArrangement",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AMainToArrangement();})&&ok;ok=pulse::runNativeTest("testP4AArrangementToMain",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AArrangementToMain();})&&ok;ok=pulse::runNativeTest("testP4AInstrumentTracks",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AInstrumentTracks();})&&ok;ok=pulse::runNativeTest("testP4ANameColour",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ANameColour();})&&ok;ok=pulse::runNativeTest("testP4AReorderIdentity",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AReorderIdentity();})&&ok;ok=pulse::runNativeTest("testP4AArmSync",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AArmSync();})&&ok;ok=pulse::runNativeTest("testP4AMixConsistency",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AMixConsistency();})&&ok;ok=pulse::runNativeTest("testP4APluginAutomation",[]{auto preview=std::make_unique<Main>(false);return preview->testP4APluginAutomation();})&&ok;ok=pulse::runNativeTest("testP4ADeleteUndo",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ADeleteUndo();})&&ok;ok=pulse::runNativeTest("testP4ARackHistory",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ARackHistory();})&&ok;ok=pulse::runNativeTest("testUnifiedMixerSynced",[]{auto preview=std::make_unique<Main>(false);preview->enableProductionTracks();preview->syncTracks();return preview->testUnifiedMixer();})&&ok;ok=pulse::runNativeTest("testSandboxProjectSynced",[]{auto preview=std::make_unique<Main>(false);preview->enableProductionTracks();preview->syncTracks();return preview->testSandboxProject();})&&ok;ok=pulse::runNativeTest("testP4ASaveRecall",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ASaveRecall();})&&ok;ok=pulse::runNativeTest("testP4ALegacyMigration",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ALegacyMigration();})&&ok;ok=pulse::runNativeTest("testP4ABroadcastIndependence",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ABroadcastIndependence();})&&ok;ok=pulse::runNativeTest("testP4ABusMasterExclusion",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ABusMasterExclusion();})&&ok;ok=pulse::runNativeTest("testP4ANoDuplicateProcessing",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ANoDuplicateProcessing();})&&ok;ok=pulse::runNativeTest("testP4AAudioContinuity",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AAudioContinuity();})&&ok;ok=pulse::runNativeTest("testP4AScale",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AScale();})&&ok;ok=pulse::runNativeTest("testUiCorrection",[]{auto preview=std::make_unique<Main>(false);return preview->testUiCorrection();})&&ok;ok=pulse::runNativeTest("testApprovedUi",[]{auto preview=std::make_unique<Main>(false);return preview->testApprovedUi();})&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--test-phase4a")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();bool ok=true;ok=pulse::runNativeTest("testP4AMainToArrangement",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AMainToArrangement();})&&ok;ok=pulse::runNativeTest("testP4AArrangementToMain",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AArrangementToMain();})&&ok;ok=pulse::runNativeTest("testP4AInstrumentTracks",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AInstrumentTracks();})&&ok;ok=pulse::runNativeTest("testP4ANameColour",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ANameColour();})&&ok;ok=pulse::runNativeTest("testP4AReorderIdentity",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AReorderIdentity();})&&ok;ok=pulse::runNativeTest("testP4AArmSync",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AArmSync();})&&ok;ok=pulse::runNativeTest("testP4AMixConsistency",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AMixConsistency();})&&ok;ok=pulse::runNativeTest("testP4APluginAutomation",[]{auto preview=std::make_unique<Main>(false);return preview->testP4APluginAutomation();})&&ok;ok=pulse::runNativeTest("testP4ADeleteUndo",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ADeleteUndo();})&&ok;ok=pulse::runNativeTest("testP4ARackHistory",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ARackHistory();})&&ok;ok=pulse::runNativeTest("testUnifiedMixerSynced",[]{auto preview=std::make_unique<Main>(false);preview->enableProductionTracks();preview->syncTracks();return preview->testUnifiedMixer();})&&ok;ok=pulse::runNativeTest("testSandboxProjectSynced",[]{auto preview=std::make_unique<Main>(false);preview->enableProductionTracks();preview->syncTracks();return preview->testSandboxProject();})&&ok;ok=pulse::runNativeTest("testP4ASaveRecall",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ASaveRecall();})&&ok;ok=pulse::runNativeTest("testP4ALegacyMigration",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ALegacyMigration();})&&ok;ok=pulse::runNativeTest("testP4ABroadcastIndependence",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ABroadcastIndependence();})&&ok;ok=pulse::runNativeTest("testP4ABusMasterExclusion",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ABusMasterExclusion();})&&ok;ok=pulse::runNativeTest("testP4ANoDuplicateProcessing",[]{auto preview=std::make_unique<Main>(false);return preview->testP4ANoDuplicateProcessing();})&&ok;ok=pulse::runNativeTest("testP4AAudioContinuity",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AAudioContinuity();})&&ok;ok=pulse::runNativeTest("testP4AScale",[]{auto preview=std::make_unique<Main>(false);return preview->testP4AScale();})&&ok;setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--probe-channels")){MessageManager::callAsync([this,args]{
   // Real-driver channel probe: opens and closes each configuration, never starts audio.
   AudioDeviceManager manager;OwnedArray<AudioIODeviceType> types;manager.createAudioDeviceTypes(types);
   auto only=args.fromFirstOccurrenceOf("--probe-channels",false,false).trim().unquoted();
   auto file=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-channel-probe.txt");
   const bool hung=pulse::probeChannelConfigurations(types,file,only.startsWith("--")?String():only);
   std::cout<<file.loadFileAsString()<<std::flush;
   if(hung)std::_Exit(2); // a driver thread is stuck inside the driver: normal shutdown would wait on it forever
   setApplicationReturnValue(0);quit();});return;}if(args.contains("--list-devices")){MessageManager::callAsync([this]{
   // Driver discovery report for the show-PC check: every backend and the devices it exposes.
   AudioDeviceManager manager;OwnedArray<AudioIODeviceType> types;manager.createAudioDeviceTypes(types);
   auto* root=new DynamicObject();Array<var> list;
   for(auto* t:types){t->scanForDevices();auto* o=new DynamicObject();o->setProperty("backend",t->getTypeName());
    Array<var> ins,outs;for(auto& n:t->getDeviceNames(true))ins.add(n);for(auto& n:t->getDeviceNames(false))outs.add(n);
    o->setProperty("inputs",ins);o->setProperty("outputs",outs);list.add(var(o));}
   root->setProperty("backends",list);root->setProperty("platform",SystemStats::getOperatingSystemName());root->setProperty("cpu",SystemStats::getCpuModel());
   root->setProperty("logicalCores",SystemStats::getNumCpus());root->setProperty("memoryMb",SystemStats::getMemorySizeInMegabytes());
   const auto json=JSON::toString(var(root),false);File::getCurrentWorkingDirectory().getChildFile("PulseStudio-devices.json").replaceWithText(json);
   std::cout<<json<<std::endl;setApplicationReturnValue(0);quit();});return;}if(args.contains("--check-update")){MessageManager::callAsync([this,args]{/* report-only update check against the published releases; downloads nothing */
   auto u=std::make_unique<pulse::update::Updater>();u->includePrereleases=args.contains("--candidates");u->check();
   for(int i=0;i<3000&&u->busy();++i)Thread::sleep(10);const auto s=u->snapshot();
   std::cout<<"Installed "<<pulse::update::currentVersion()<<": "<<s.message<<std::endl;
   setApplicationReturnValue(s.state==pulse::update::Updater::State::Failed?1:0);quit();});return;}if(args.contains("--automix-compare")){MessageManager::callAsync([this,args]{const auto a=StringArray::fromTokens(args,true);const int k=a.indexOf("--automix-compare");
   const File in=k>=0&&k+1<a.size()?File::getCurrentWorkingDirectory().getChildFile(a[k+1].unquoted()):File{},outDir=k+2<a.size()&&!a[k+2].startsWith("--")?File::getCurrentWorkingDirectory().getChildFile(a[k+2].unquoted()):in.getChildFile("ai-mix-comparison");
   const auto r=in.isDirectory()?pulse::aimix::compare::run(in,outDir):pulse::aimix::compare::Report{{},"Usage: --automix-compare <stems folder> [output folder]",{}};
   std::cout<<(r.error.isNotEmpty()?r.error:r.text)<<std::endl;setApplicationReturnValue(r.error.isEmpty()?0:1);quit();});return;}
  if(args.contains("--ui-latency")){MessageManager::callAsync([this]{auto a=getCommandLineParameterArray();const int at=a.indexOf("--ui-latency");
    const File out=at>=0&&at+1<a.size()&&!a[at+1].startsWith("--")?File::getCurrentWorkingDirectory().getChildFile(a[at+1]):File::getCurrentWorkingDirectory().getChildFile("PulseStudio-ui-latency.json");
    auto* w=new DocumentWindow("Pulse Studio (responsiveness probe)",pulse::look::c(0xff131a22),0);auto* m=new Main(false);w->setContentOwned(m,false);{auto sz=StringArray::fromTokens(SystemStats::getEnvironmentVariable("PULSE_PROBE_SIZE","1360x800"),"x","");w->setSize(jlimit(864,3840,sz[0].getIntValue()),jlimit(600,2160,sz[1].getIntValue()));}w->setVisible(true);window.reset(w);
    Timer::callAfterDelay(1000,[this,m,out]{m->startUiProbe(out,[this](bool ok){setApplicationReturnValue(ok?0:1);quit();});});});return;}
  if(args.contains("--benchmark")){MessageManager::callAsync([this,args]{const auto r=pulse::bench::run(pulse::bench::parse(StringArray::fromTokens(args,true)));
   std::cout<<pulse::bench::summary(r)<<std::flush;File::getCurrentWorkingDirectory().getChildFile("PulseStudio-benchmark.json").replaceWithText(pulse::bench::toJson(r));
   setApplicationReturnValue(r.failures.isEmpty()&&r.callbacks>0?0:1);quit();});return;}if(args.contains("--capture-broadcast-proposals")){MessageManager::callAsync([this]{
   // PH12 Broadcast Mixer proposals for owner approval: approved design, refined strip at three widths, and the three
   // Program Master layouts (collapsed and expanded) at several window sizes. Nothing here changes the default.
   Main preview(false);PNGImageFormat png;bool ok=preview.prepareBroadcastSampleForCapture();
   struct Shot{const char* name;int strip,width,master;bool expanded;};
   const Shot shots[]={{"0-Previous",0,1,0,false},{"Strip-Refined-Compact",1,0,1,false},{"Strip-Refined-Standard",1,1,1,false},{"Strip-Refined-Expanded",1,2,1,false},
    {"Master-A-ConsoleColumn",1,1,1,false},{"Master-A-Expanded",1,1,1,true},{"Master-B-MeterFirst",1,1,2,false},{"Master-B-Expanded",1,1,2,true},{"Master-C-SectionRail",1,1,3,false},{"Master-C-Expanded",1,1,3,true}};
   const std::pair<int,int> sizes[]={{1360,800},{1920,1009},{1280,649}};
   for(auto [w,h]:sizes)for(const auto& shot:shots){if(!ok)break;preview.setSize(w,h);preview.selectSidebarForCapture(w>=1360?0:1);preview.selectWorkspaceForCapture(6);
    preview.setBroadcastProposalForCapture(shot.strip,shot.width,shot.master,shot.expanded);
    auto img=preview.createComponentSnapshot(preview.getLocalBounds());
    auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Broadcast-"+String(shot.name)+"-"+String(w)+"x"+String(h)+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}
   setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--capture-unified-mixer")){MessageManager::callAsync([this]{
   // PH12 unified mixer evidence: Main and Broadcast compact, widths, master and Inspector states, 32 / 64 channels, small screens.
   Main preview(false);PNGImageFormat png;bool ok=preview.growMixerForCapture(32);
   auto shot=[&](const String& name,int w,int h,int page){preview.setSize(w,h-71);preview.selectSidebarForCapture(w>=1360?0:1);preview.selectMonitorForCapture(2);preview.selectWorkspaceForCapture(page);preview.timerCallback();
    auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Unified-"+name+"-"+String(w)+"x"+String(h)+".png");f.deleteFile();auto st=f.createOutputStream();ok=st!=nullptr&&png.writeImageToStream(img,*st)&&ok;};
   for(auto [w,h]:std::array<std::pair<int,int>,6>{{{800,600},{1024,768},{1366,768},{1920,1080},{2560,1440},{3840,2160}}}){shot("Main-Compact-32ch",w,h,2);shot("Broadcast-Compact-32ch",w,h,6);}
   for(int mode=1;mode<3;++mode){preview.setMixerWidth(mode,false);shot(String("Main-")+pulse::strip::widthName(mode),1920,1080,2);shot(String("Broadcast-")+pulse::strip::widthName(mode),1920,1080,6);}
   preview.setMixerWidth(0,false);
   preview.expandMastersForCapture(true);shot("Main-MasterExpanded",1920,1080,2);shot("Broadcast-MasterExpanded",1920,1080,6);preview.expandMastersForCapture(false);
   preview.showInspectorForCapture(true);shot("Main-InspectorExpanded",1920,1080,2);shot("Main-InspectorExpanded",1366,768,2);preview.showInspectorForCapture(false);
   ok=preview.growMixerForCapture(64)&&ok;shot("Main-Compact-64ch",1920,1080,2);shot("Broadcast-Compact-64ch",1920,1080,6);shot("Main-Compact-64ch",3840,2160,2);
   setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--measure-mixer-paint")){MessageManager::callAsync([this]{
   // PH12 unified mixer: message-thread cost of the Mixer and Broadcast pages, previous layout vs unified, 64 channels.
   Main preview(false);bool ok=preview.growMixerForCapture(64);String out="layout,page,layout_ms,paint_ms\n";
   for(int unified=0;unified<2&&ok;++unified){preview.setMixerLayoutForCapture(unified?1:0);preview.setBroadcastProposalForCapture(unified?2:0,unified?0:1,1,false);if(unified)preview.setMixerWidth(0,false);
    for(int page:{2,6}){preview.setSize(1920,1009);preview.selectSidebarForCapture(0);preview.selectMonitorForCapture(2);preview.selectWorkspaceForCapture(page);
     double lay=0,pt=0;const int n=30;for(int k=0;k<n;++k){auto t0=Time::getMillisecondCounterHiRes();preview.setSize(1920,k%2?1008:1009);preview.timerCallback();auto t1=Time::getMillisecondCounterHiRes();
      auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto t2=Time::getMillisecondCounterHiRes();lay+=t1-t0;pt+=t2-t1;}
     out+=String(unified?"unified":"previous")+","+String(page==2?"Mixer":"Broadcast")+","+String(lay/n,2)+","+String(pt/n,2)+"\n";}}
   File::getCurrentWorkingDirectory().getChildFile("PulseStudio-mixer-paint.csv").replaceWithText(out);
   setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--measure-mixer-fit")){MessageManager::callAsync([this]{
   // PH12 unified mixer: fully visible Main and Broadcast strips per screen size and channel count (CSV + a few shots).
   Main preview(false);PNGImageFormat png;bool ok=true;String csv="screen,window,channels,main_visible,main_strip_px,broadcast_visible,broadcast_strip_px\n";
   const Point<int> screens[]={{800,600},{1024,768},{1366,768},{1920,1080},{2560,1440},{3840,2160}};
   for(int n:{8,16,32,64,128,256}){if(!preview.growMixerForCapture(n)){csv+="-,-,"+String(n)+",unsupported\n";break;}
    for(auto sc:screens){const int w=sc.x,h=sc.y-71;preview.setSize(w,h);preview.selectSidebarForCapture(w>=1360?0:1);preview.selectMonitorForCapture(2);
     preview.selectWorkspaceForCapture(2);const int mv=preview.fullyVisibleMainStripsForTest(),mw=preview.mainStripWidthForTest();
     auto shot=[&](const String& what){auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Fit-"+what+"-"+String(n)+"ch-"+String(sc.x)+"x"+String(sc.y)+".png");f.deleteFile();auto st=f.createOutputStream();ok=st!=nullptr&&png.writeImageToStream(img,*st)&&ok;};
     const bool keep=(n==32||n==64)&&(sc.x==1920||sc.x==1366||sc.x==800);if(keep)shot("Main");
     preview.selectWorkspaceForCapture(6);const int bv=preview.broadcastVisibleForTest(),bw=preview.broadcastRowWidthForTest();if(keep)shot("Broadcast");
     csv+=String(sc.x)+"x"+String(sc.y)+","+String(w)+"x"+String(h)+","+String(n)+","+String(mv)+","+String(mw)+","+String(bv)+","+String(bw)+"\n";}}
   File::getCurrentWorkingDirectory().getChildFile("PulseStudio-mixer-fit.csv").replaceWithText(csv);
   setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--capture-mixer-layouts")){MessageManager::callAsync([this]{
   // PH12: Mixer layout alternatives for owner approval (layout 0 = approved), with the matching strip style.
   Main preview(false);PNGImageFormat png;bool ok=preview.prepareMixerSampleForCapture()&&preview.prepareStripStyleSample();preview.spectrumForCapture();
   const Point<int> sizes[]={{1360,800},{1920,1009},{1366,697}};
   for(auto size:sizes)for(int l=0;l<=3&&ok;++l)for(int variant=0;variant<(l==0?1:2);++variant){preview.setSize(size.x,size.y);preview.selectSidebarForCapture(0);preview.selectWorkspaceForCapture(2);preview.selectMonitorForCapture(2);
    preview.setMixerLayoutForCapture(l);preview.mixerVariantForCapture(l,variant);
    auto img=preview.createComponentSnapshot(preview.getLocalBounds());const char* names[]={"Approved","1-RightDrawer","2-InspectorLeft","3-AnalysisRail"};
    auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-MixerLayout-"+String(names[l])+(variant?"-alt":"")+"-"+String(size.x)+"x"+String(size.y)+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}
   setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--capture-strip-styles")){MessageManager::callAsync([this]{
   // PH12: the three channel-strip alternatives (and the approved strip) on the same sample mixer for owner approval.
   Main preview(false);PNGImageFormat png;bool ok=preview.prepareMixerSampleForCapture()&&preview.prepareStripStyleSample();
   for(int width=0;width<3&&ok;++width)for(int st=0;st<=3;++st){preview.setSize(1360,800);preview.selectSidebarForCapture(0);preview.selectWorkspaceForCapture(2);preview.selectMonitorForCapture(1);
    preview.stripWidthForCapture(width);preview.setStripStyleForCapture(st);
    auto img=preview.createComponentSnapshot(preview.getLocalBounds());const char* w[]={"standard","compact","expanded"};
    auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Strip-"+String(st==0?"Approved":st==1?"A-Console":st==2?"B-StudioPlate":"C-Rail")+"-"+w[width]+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}
   setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--capture-phase3-audit")){MessageManager::callAsync([this]{auto preview=std::make_unique<Main>(false);const bool ok=preview->capturePhase3Audit();setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--capture-settings")){MessageManager::callAsync([this]{auto preview=std::make_unique<Main>(false);const bool ok=preview->captureSettingsForPreview();setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--capture-io")){MessageManager::callAsync([this]{const bool ok=pulse::captureUniversalRouting();setApplicationReturnValue(ok?0:1);quit();});return;}
 /* --build-info [file]: writes the source revision, build date and version as JSON (default PulseStudio-build-info.json) and prints it. No window, no audio device. */
 if(args.contains("--build-info")){MessageManager::callAsync([this]{auto a=getCommandLineParameterArray();const int at=a.indexOf("--build-info");const File out=at>=0&&at+1<a.size()&&!a[at+1].startsWith("--")?File::getCurrentWorkingDirectory().getChildFile(a[at+1].unquoted()):File::getCurrentWorkingDirectory().getChildFile("PulseStudio-build-info.json");const auto json=pulse::buildinfo::toJson();std::cout<<json<<std::endl;setApplicationReturnValue(out.replaceWithText(json+"\n")?0:1);quit();});return;}
 if(args.contains("--capture-ui-sizes")){MessageManager::callAsync([this,args]{
   // PH12 GUI acceptance: capture every workspace at operator screen sizes. The content area is the screen less a
   // 40 px taskbar and a 31 px native title bar (maximized window), e.g. --capture-ui-sizes 800x600,1366x768
   Main preview(false);PNGImageFormat png;bool ok=true;const auto list=StringArray::fromTokens(args.fromFirstOccurrenceOf("--capture-ui-sizes",false,false).trim().upToFirstOccurrenceOf(" ",false,false),",","");
   preview.prepareArrangementSampleForCapture();
   for(auto& item:list){auto wh=StringArray::fromTokens(item,"x","");if(wh.size()!=2)continue;const int sw=wh[0].getIntValue(),sh=wh[1].getIntValue();if(sw<320||sh<240)continue;
    preview.setSize(sw,sh-71);preview.selectSidebarForCapture(sw>=1360?0:1);
    for(int w=0;w<=WorkspaceManager::count+1;++w){preview.selectWorkspaceForCapture(w);auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Screen-"+item+"-"+String(w).paddedLeft('0',2)+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;
     if(preview.pageScrollForTest()>=0){preview.scrollPageForTest(10000);auto end=preview.createComponentSnapshot(preview.getLocalBounds());auto g=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-Screen-"+item+"-"+String(w).paddedLeft('0',2)+"-scrolled.png");g.deleteFile();auto st=g.createOutputStream();ok=st!=nullptr&&png.writeImageToStream(end,*st)&&ok;preview.scrollPageForTest(-10000);}}}
   setApplicationReturnValue(ok&&!list.isEmpty()?0:1);quit();});return;}
 if(args.contains("--capture-mixer-refinement")){MessageManager::callAsync([this,args]{   // Phase 4A.1: --capture-mixer-refinement <folder>
   auto after=args.fromFirstOccurrenceOf("--capture-mixer-refinement",false,false).trim();auto folder=File::getCurrentWorkingDirectory().getChildFile(after.upToFirstOccurrenceOf(" ",false,false).unquoted());
   auto preview=std::make_unique<Main>(false);const bool ok=preview->captureMixerRefinement(folder);preview=nullptr;setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--capture-approved")){MessageManager::callAsync([this,args]{   // approved UI: --capture-approved <folder>
   auto after=args.fromFirstOccurrenceOf("--capture-approved",false,false).trim();auto folder=File::getCurrentWorkingDirectory().getChildFile(after.upToFirstOccurrenceOf(" ",false,false).unquoted());
   auto preview=std::make_unique<Main>(false);preview->captureMatrix=args.contains("--matrix");const bool ok=preview->captureApproved(folder);preview=nullptr;setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--test-approved-ui")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();const bool ok=pulse::runNativeTest("testApprovedUi",[]{auto preview=std::make_unique<Main>(false);return preview->testApprovedUi();});JUCEApplication::getInstance()->setApplicationReturnValue(ok?0:1);JUCEApplication::quit();});return;}
 if(args.contains("--test-ui-correction")){MessageManager::callAsync([this]{pulse::testLog().deleteFile();const bool ok=pulse::runNativeTest("testUiCorrection",[]{auto preview=std::make_unique<Main>(false);return preview->testUiCorrection();});setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--audit-ui")){MessageManager::callAsync([this,args]{
   // Phase 4A.1: --audit-ui <folder> [--sizes 864x648,...] [--scales 100,125,150] [--callback]
   auto after=args.fromFirstOccurrenceOf("--audit-ui",false,false).trim();auto folder=File::getCurrentWorkingDirectory().getChildFile(after.upToFirstOccurrenceOf(" ",false,false).unquoted());
   auto value=[&](const String& key,const String& fallback){return args.contains(key)?args.fromFirstOccurrenceOf(key,false,false).trim().upToFirstOccurrenceOf(" ",false,false):fallback;};
   const auto sizes=StringArray::fromTokens(value("--sizes","864x648,1280x720,1366x768,1920x1080,2560x1440"),",","");
   Array<int> scales;for(auto& s:StringArray::fromTokens(value("--scales","100,125,150"),",",""))if(s.getIntValue()>=100&&s.getIntValue()<=300)scales.add(s.getIntValue());
   bool ok;{auto preview=std::make_unique<Main>(false);ok=preview->auditUi(folder,sizes,scales);}
   {auto& cc=pulse::chrome::cache();std::map<int,std::pair<int,size_t>> kinds;for(auto& [k,en]:cc.entries){auto& kk=kinds[std::get<0>(k)];++kk.first;kk.second+=en.bytes;}String t="chrome cache after the audit: "+String((int)cc.entries.size())+" entries, "+String((double)cc.bytes/1048576.0,2)+" MB\n";for(auto& [k,v]:kinds)t<<"kind "<<k<<": "<<v.first<<" entries, "<<String((double)v.second/1048576.0,2)<<" MB\n";folder.getChildFile("chrome-cache.txt").replaceWithText(t);}   /* diagnostic: image cache size per kind */
   if(args.contains("--callback")){String report;for(int block:{64,128,256}){auto preview=std::make_unique<Main>(false);report<<preview->auditCallbackUnderUi(32,block,10.0)<<"\n";}ok=folder.getChildFile("callback-under-ui.txt").replaceWithText(report)&&ok;}
   setApplicationReturnValue(ok?0:1);quit();});return;}
 if(args.contains("--capture-phase4a")){MessageManager::callAsync([this]{auto preview=std::make_unique<Main>(false);const bool ok=preview->captureP4A(File::getCurrentWorkingDirectory());setApplicationReturnValue(ok?0:1);quit();});return;}if(args.contains("--capture-ui")){MessageManager::callAsync([this]{Main preview(false);PNGImageFormat png;bool ok=true;{MasterSpectrum sp(preview.spectrumSourceForCapture());sp.setSize(240,92);sp.setDeviceRate(48000);sp.setLevelsForCapture([](float x){return .25f+.5f*std::exp(-std::pow((x-.12f)/.09f,2.f))+.3f*std::exp(-std::pow((x-.45f)/.12f,2.f))+.15f*std::exp(-std::pow((x-.85f)/.08f,2.f))-.15f*x;});
    preview.captureAiMixPanels();
    auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Spectrum.png");f.deleteFile();auto img=sp.createComponentSnapshot(sp.getLocalBounds(),true,2.f);if(auto st=f.createOutputStream())png.writeImageToStream(img,*st);}
   for(auto size:std::array<Point<int>,3>{Point<int>(864,648),Point<int>(1360,800),Point<int>(1700,1000)}){preview.setSize(size.x,size.y);preview.selectSidebarForCapture(size.x>=1360?0:1);for(int w=0;w<=WorkspaceManager::count+1;++w){preview.selectWorkspaceForCapture(w);auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-"+String(size.x)+(w==0?String():String("-")+String(w))+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr && png.writeImageToStream(img,*stream) && ok;}}
 if(preview.prepareMixerSampleForCapture()){preview.setSize(1700,1000);preview.captureBroadcastSetup();preview.captureMainMaster();preview.setSize(1360,800);preview.selectWorkspaceForCapture(2);for(int state=0;state<3;++state){preview.selectMonitorForCapture(state);auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Mixer-Sample-"+String(state==0?"expanded":state==1?"compact":"hidden")+".png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}preview.captureRoutingFlow(ok);preview.selectMonitorForCapture(1);preview.narrowMixerForCapture(true);{auto img=preview.createComponentSnapshot(preview.getLocalBounds());auto f=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Mixer-Sample-narrow.png");f.deleteFile();auto stream=f.createOutputStream();ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;}preview.narrowMixerForCapture(false);}else ok=false;
 if(preview.prepareArrangementSampleForCapture()){
  for(auto size:std::array<Point<int>,3>{Point<int>(864,648),Point<int>(1360,800),Point<int>(1700,1000)}){
   preview.setSize(size.x,size.y);preview.selectSidebarForCapture(size.x>=1360?0:1);
   preview.selectWorkspaceForCapture(7);
   const auto img=preview.createComponentSnapshot(preview.getLocalBounds());
   auto file=File::getCurrentWorkingDirectory().getChildFile("PulseStudio-UI-Arrangement-Sample-"+String(size.x)+".png");
   file.deleteFile();
   auto stream=file.createOutputStream();
   ok=stream!=nullptr&&png.writeImageToStream(img,*stream)&&ok;
  }
 }else ok=false;
 setApplicationReturnValue(ok?0:1);quit();});return;}struct W:DocumentWindow{
  // Pulse Design Bridge: the Figma header carries the window controls (8:1070-8:1073), so the window has no OS title
  // bar or frame; findControlAtPoint tells Windows where the caption, the buttons and the resize edges are, so moving,
  // Aero Snap, the maximise flyout and resizing stay native. With --design-bridge off the OS title bar is used.
  const bool figmaFrame=pulse::bridge::on();
  BorderSize<int> getBorderThickness()const override{return figmaFrame?BorderSize<int>():DocumentWindow::getBorderThickness();}
  BorderSize<int> getContentComponentBorder()const override{return figmaFrame?BorderSize<int>():DocumentWindow::getContentComponentBorder();}
  WindowControlKind findControlAtPoint(Point<float> pt)const override{
   if(!figmaFrame)return DocumentWindow::findControlAtPoint(pt);
   const auto p=pt.roundToInt();const int w=getWidth(),h=getHeight(),e=6;
   if(!isFullScreen()&&!isMinimised()&&!(getPeer()!=nullptr&&getPeer()->isFullScreen())){
    const bool l=p.x<e,r=p.x>=w-e,t=p.y<4,b=p.y>=h-e;
    if(t&&l)return WindowControlKind::sizeTopLeft;if(t&&r)return WindowControlKind::sizeTopRight;if(b&&l)return WindowControlKind::sizeBottomLeft;if(b&&r)return WindowControlKind::sizeBottomRight;
    if(t)return WindowControlKind::sizeTop;if(b)return WindowControlKind::sizeBottom;if(l)return WindowControlKind::sizeLeft;if(r)return WindowControlKind::sizeRight;}
   if(auto* m=dynamic_cast<Main*>(getContentComponent()))return m->windowControlAt(m->getLocalPoint(this,p));
   return WindowControlKind::client;}
  W():DocumentWindow("Pulse Studio",pulse::look::c(0xff131a22),allButtons){setUsingNativeTitleBar(!figmaFrame);if(figmaFrame)setTitleBarHeight(0);
  // Start as a normal, centred, resizable window. Leave room for the OS frame and taskbar even on small / high-DPI displays.
  auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay();
  const auto area=display!=nullptr?display->userArea:juce::Rectangle<int>(0,0,1280,800);
  const int availableW=std::max(1,area.getWidth()-64),availableH=std::max(1,area.getHeight()-64);
  const int minW=std::min(864,availableW),minH=std::min(648,availableH);
  const int initialW=jlimit(minW,availableW,std::min(1100,area.getWidth()*4/5));
  const int initialH=jlimit(minH,availableH,std::min(700,area.getHeight()*4/5));
  setContentOwned(new Main,false);setResizable(true,!figmaFrame);setResizeLimits(minW,minH,std::max(3840,minW),std::max(2160,minH));
  setFullScreen(false);setBounds(area.withSizeKeepingCentre(initialW,initialH));setVisible(true);
  if(isFullScreen()){setFullScreen(false);setBounds(area.withSizeKeepingCentre(initialW,initialH));}}void closeButtonPressed()override{JUCEApplication::getInstance()->systemRequestedQuit();}};window=std::make_unique<W>();}void shutdown()override{sandboxWorker.reset();window.reset();pulse::look::shutdown();LookAndFeel::setDefaultLookAndFeel(nullptr);}};
START_JUCE_APPLICATION(App)
