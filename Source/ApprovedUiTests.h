// Approved UI implementation regression group (docs/APPROVED_UI_IMPLEMENTATION.md, design/approved-ui/README.md).
// Included inside class Main (Main.cpp) after UiCorrectionTests.h. Runs in --test-stems (testApprovedUi) and alone
// with --test-approved-ui. Every check drives the real handler and reads back engine state or visible state.
 bool auiFail(int line){return pulse::testFailure("ApprovedUiTests.h",line);}
 // Engine-facing channel state: Sections and other display choices must never change it (owner amendment).
 String engineFingerprintForTest(){String f;f<<e.channelCount()<<"|";
  for(int i=0;i<e.channelCount();++i){const auto& c=e.ch[i];f<<c.gain.load()<<","<<(int)c.mute.load()<<(int)c.solo.load()<<(int)c.recordArm.load()<<","<<c.bus.load()<<","<<c.source.load()<<","<<c.rightSource.load()<<","<<c.pan.load()<<";";}
  f<<"|"<<(int)e.enabled.load();return f;}
 bool testApprovedUi(){
  if(watchDevices)return auiFail(__LINE__);   // test instance only: never the user's preferences
  auto prefs=File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-approved-ui-sections.state");prefs.deleteFile();sectionsFileOverride=prefs;persistSections=true;
  while(e.channelCount()<6)if(!e.addChannel())return auiFail(__LINE__);rebuildStrips();setSize(1672,941);
  // ---- 1. Shared shell: one 54 px header, compact icon rail, Sections replaces the toolbar buttons ----
  if(stripStyle!=4)return auiFail(__LINE__);
  if(HeaderBar::preferredHeight(getWidth())!=54||headerBar.getHeight()!=54||headerBar.getY()!=0||headerBar.getWidth()!=getWidth())return auiFail(__LINE__);
  selectSidebarForCapture(1);if(navigationRail.getWidth()!=NavigationRail::compactWidth||navigationRail.getY()!=54)return auiFail(__LINE__);
  for(int k=0;k<7;++k){auto* icon=navigationRail.iconForTest(k);if(icon==nullptr||icon->getTitle().isEmpty()||!icon->getWantsKeyboardFocus())return auiFail(__LINE__);}
  for(int w:{2,6,7,13,4,1,0}){selectWorkspaceForCapture(w);resized();
   if(!(headerBar.sectionsButtonForTest().isVisible()&&!headerBar.sectionsButtonForTest().getBounds().isEmpty())||headerBar.sectionsButtonForTest().getTitle().isEmpty())return auiFail(__LINE__);
   if(!headerBar.settingsButtonForTest().isVisible()||headerBar.settingsButtonForTest().getBounds().isEmpty())return auiFail(__LINE__);
   if(headerBar.mixerMenuForTest().isVisible()!=(w==6))return auiFail(__LINE__);   // the Main / Broadcast switch is shown on Broadcast only
   auto panel=makeSectionsPanel();if(panel->rowCountForTest()<2)return auiFail(__LINE__);
   if(statusBar.isVisible()!=statusShown)return auiFail(__LINE__);}
  {timerCallback();const auto tip=headerBar.engineTooltipForTest();if(tip.isEmpty())return auiFail(__LINE__);}
  // ---- 2. Sections: display only, persisted, Main and Broadcast independent ----
  selectWorkspaceForCapture(2);resized();
  {const auto before=engineFingerprintForTest();const auto mainMask=mainSections.mask(),bcMask=broadcastSections.mask();
   auto panel=makeSectionsPanel();int inserts=-1;for(int i=0;i<panel->rowCountForTest();++i)if(panel->rowForTest(i)->getButtonText()=="Inserts / FX")inserts=i;if(inserts<0)return auiFail(__LINE__);
   panel->rowForTest(inserts)->onClick();if(mainSections.inserts==((mainMask&2)!=0))return auiFail(__LINE__);
   if(broadcastSections.mask()!=bcMask)return auiFail(__LINE__);   // Main's choice does not touch Broadcast
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);    // display only
   if(!prefs.existsAsFile()||!prefs.loadFileAsString().contains("main="+String(mainSections.mask())))return auiFail(__LINE__);
   const int saved=mainSections.mask();mainSections.setMask(mainMask);loadSectionPrefs();if(mainSections.mask()!=saved)return auiFail(__LINE__);   // restored from the file
   for(auto* s:strips)if(s->secInserts!=mainSections.inserts)return auiFail(__LINE__);
   panel->rowForTest(inserts)->onClick();if(mainSections.mask()!=mainMask)return auiFail(__LINE__);
   selectWorkspaceForCapture(6);resized();auto bp=makeSectionsPanel();int bIns=-1;for(int i=0;i<bp->rowCountForTest();++i)if(bp->rowForTest(i)->getButtonText()=="Inserts / FX")bIns=i;if(bIns<0)return auiFail(__LINE__);
   bp->rowForTest(bIns)->onClick();if(broadcastSections.mask()==bcMask||mainSections.mask()!=mainMask)return auiFail(__LINE__);bp->rowForTest(bIns)->onClick();if(broadcastSections.mask()!=bcMask)return auiFail(__LINE__);
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);}
  // ---- 4. Arrangement: approved tool row, Sections actions, collapsible Mixer header ----
  {selectWorkspaceForCapture(7);resized();if(!timelineArrangement.approved)return auiFail(__LINE__);
   for(auto* c:std::array<Component*,6>{&timelineButton,&arrangementToggle,&recordInputs,&stopInputs,&arrangementMixerToggle,&timelineMixToggle})if(c->isVisible())return auiFail(__LINE__);
   if(!arrangementDivider.isVisible()||!arrangementDivider.approved||arrangementDivider.getHeight()!=40)return auiFail(__LINE__);
   auto panel=makeSectionsPanel();if(panel->actionCountForTest()<10)return auiFail(__LINE__);   // timeline editor, stems, record / stop inputs, clip and marker actions, status bar, labels
   bool hasRecord=false;for(int k=0;k<panel->actionCountForTest();++k)hasRecord=hasRecord||panel->actionLabelForTest(k)=="Record inputs";if(!hasRecord)return auiFail(__LINE__);
   const bool hidden=arrangementMixerHidden;arrangementDivider.toggle();if(arrangementMixerHidden==hidden)return auiFail(__LINE__);if(!arrangementDivider.isVisible())return auiFail(__LINE__);   // the header stays to reopen it
   arrangementDivider.toggle();if(arrangementMixerHidden!=hidden)return auiFail(__LINE__);
   if(arrangementMasterShown||outputStrips[B]->isVisible())return auiFail(__LINE__);   // as in the design; Sections > Master shows it
   arrangementMasterShown=true;resized();if(!outputStrips[B]->isVisible())return auiFail(__LINE__);arrangementMasterShown=false;resized();}
  // ---- 5. Channel Inspector and EQ: every approved control writes the channel's state ----
  {selectWorkspaceForCapture(2);showInspectorForCapture(true);auto& s=*strips[1];selectStrip(s);resized();if(!inspector.approved||!inspectorScroll.isVisible())return auiFail(__LINE__);
   if(inspectorTab.isVisible())return auiFail(__LINE__);
   const float f0=s.c.eqFreq[0].load(),g0=s.c.eqGain[0].load();
   inspector.selectTabForTest(0);resized();inspector.bandButtonForTest(1).onClick();if(inspector.approvedTabForTest()!=0)return auiFail(__LINE__);
   if(!inspector.dragBandForTest(0,.5f,4.f))return auiFail(__LINE__);
   if(std::abs(s.c.eqGain[0].load()-4.f)>.11f||std::abs(s.c.eqFreq[0].load()-(float)(20.0*std::pow(1000.0,.5)))>3.f)return auiFail(__LINE__);
   inspector.bandButtonForTest(0).onClick();inspector.valueBoxForTest(1).setText("-3.5 dB",sendNotificationSync);if(std::abs(s.c.eqGain[0].load()+3.5f)>.06f)return auiFail(__LINE__);
   s.c.eqFreq[0]=f0;s.c.eqGain[0]=g0;
   inspector.selectTabForTest(1);resized();{const float t0=s.c.threshold.load();inspector.dynamicsKnobForTest(0).setValue(-24.0,sendNotificationSync);if(std::abs(s.c.threshold.load()+24.f)>.06f)return auiFail(__LINE__);s.c.threshold=t0;}
   inspector.selectTabForTest(3);resized();{const int b=jlimit(0,B-1,s.c.bus.load());const float r0=e.sends.reverbSend[b].load();inspector.sendKnobForTest(0).setValue(30.0,sendNotificationSync);if(std::abs(e.sends.reverbSend[b].load()-.3f)>.006f)return auiFail(__LINE__);e.sends.reverbSend[b]=r0;}
   inspector.selectTabForTest(2);resized();if(inspector.insertRowsForTest()!=0)return auiFail(__LINE__);   // only loaded plug-ins are listed (none here)
   inspector.selectTabForTest(0);showInspectorForCapture(false);}
  // ---- 6. Plugin Manager: categories, generated "Plugins" group, vendors, favourites, sort, rack and safeguards ----
  {selectWorkspaceForCapture(13);resized();if(!rackPanel.approved)return auiFail(__LINE__);auto* lib=rackPanel.libraryForTest();if(!lib||!lib->approved)return auiFail(__LINE__);
   const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("pulse-approved-plugins","");const auto before=engineFingerprintForTest();
   useSamplePluginLibrary(dir);struct Back{PluginBrowser* l;File d;~Back(){l->restoreUserLibrary();d.deleteRecursively();}} back{lib,dir};
   if(lib->navLabelForTest(0)!="All"||lib->navLabelForTest(1)!="Effects"||lib->navLabelForTest(2)!="Instruments"||lib->navLabelForTest(3)!="Favorites")return auiFail(__LINE__);
   if(lib->navLabelForTest(4)!="Plugins")return auiFail(__LINE__);   // owner amendment: the generated group is labelled "Plugins"
   bool vendor=false;for(int i=0;i<lib->navRowsForTest();++i)vendor=vendor||lib->navLabelForTest(i)=="Demo Works";if(!vendor)return auiFail(__LINE__);   // manufacturers come from the detected library
   if(lib->summaryRight().contains("AAX")||lib->summaryRight().contains("VST2")||!lib->summaryRight().contains("VST3: 15"))return auiFail(__LINE__);   // only formats this build hosts
   lib->selectNavForTest(1);for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Keys Player")return auiFail(__LINE__);if(lib->rowsForTest()!=13)return auiFail(__LINE__);
   lib->selectNavForTest(3);if(lib->rowsForTest()!=3)return auiFail(__LINE__);
   lib->selectNavForTest(0);const int all=lib->rowsForTest();if(all<15)return auiFail(__LINE__);
   const auto first=lib->rowNameForTest(0);lib->sortForTest(0);if(lib->rowNameForTest(0)==first||lib->rowNameForTest(all-1)!=first)return auiFail(__LINE__);lib->sortForTest(0);
   {int row=-1;for(int r=0;r<all;++r)if(lib->rowNameForTest(r)=="Bus Glue")row=r;if(row<0||lib->isFavoriteForTest(row)||!lib->toggleFavoriteForTest(row))return auiFail(__LINE__);
    for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Bus Glue")row=r;if(!lib->isFavoriteForTest(row))return auiFail(__LINE__);
    if(!dir.getChildFile("plugin-library.xml").loadFileAsString().contains("Favorite"))return auiFail(__LINE__);}   // persisted in the library's own folder
   {int row=-1;for(int r=0;r<lib->rowsForTest();++r)if(lib->rowNameForTest(r)=="Keys Player")row=r;if(row<0)return auiFail(__LINE__);
    rackPanel.selectChannel(0);lib->loadRowForTest(row);if(e.rackAt(0).slots[0].plugin!=nullptr||!lib->noticeForTest().contains("instrument"))return auiFail(__LINE__);}   // an instrument never goes in an effect slot
   if(rackPanel.shownRowsForTest()<8||rackPanel.rackStateForTest(0)!="Empty")return auiFail(__LINE__);
   rackPanel.stepDestinationForTest(1);if(rackPanel.selectedRackIndex()!=1)return auiFail(__LINE__);rackPanel.stepDestinationForTest(-1);if(rackPanel.selectedRackIndex()!=0)return auiFail(__LINE__);
   auto acts=rackPanel.sectionActions();if(acts.size()<4||acts[0].label!="Low latency mode"||acts[1].label!="Compensated mode")return auiFail(__LINE__);
   const bool sb=acts[2].ticked();acts[2].run();if(acts[2].ticked()==sb)return auiFail(__LINE__);acts[2].run();if(acts[2].ticked()!=sb)return auiFail(__LINE__);
   auto panel=makeSectionsPanel();bool comp=false;for(int k=0;k<panel->actionCountForTest();++k)comp=comp||panel->actionLabelForTest(k)=="Compensated mode";if(!comp)return auiFail(__LINE__);
   if(engineFingerprintForTest()!=before)return auiFail(__LINE__);}
  prefs.deleteFile();sectionsFileOverride=File();return true;}
